// the window: a separate program that ends when it closes, so its memory goes back to windows
#include "../application/preset_groups.h"
#include "../application/simple_mode.h"
#include "../windows/window_link.h"
#include "../windows/windows_preferences.h"
#include "resources.h"
// the xaml headers have a method with the same name as this macro
#undef GetCurrentTime
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Graphics.h>
#include <winrt/Windows.UI.Xaml.Interop.h>
#include <winrt/Microsoft.UI.Windowing.h>
#include <winrt/Microsoft.UI.Composition.h>
#include <winrt/Microsoft.UI.Composition.SystemBackdrops.h>
#include <winrt/Microsoft.UI.Xaml.h>
#include <winrt/Microsoft.UI.Xaml.Automation.h>
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Controls.Primitives.h>
#include <winrt/Microsoft.UI.Xaml.Markup.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>
#include <winrt/Microsoft.UI.Xaml.Shapes.h>
#include <winrt/Microsoft.UI.Xaml.XamlTypeInfo.h>
#include <microsoft.ui.xaml.window.h>
#include <MddBootstrap.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace mux = winrt::Microsoft::UI::Xaml;
namespace controls = winrt::Microsoft::UI::Xaml::Controls;

namespace {

constexpr int kWidth = 1200, kHeight = 760;
constexpr int kFailed = 1, kNoRuntime = 77;
constexpr UINT kShowMessage = WM_APP + 1, kStatusMessage = WM_APP + 2;
constexpr wchar_t kCheck[] = L"/verificar ";
constexpr ULONGLONG kSettled = 400;  // ms without touching a slider
constexpr int kCheckTicks = 10;  // seconds

// used by the tests: talks to a pretend tray, picks a preset and leaves, without showing the window
bool g_check = false;
wstring g_trayClass = kTrayClass;
int g_exit = 0;

winrt::hstring screenText() {
    const HRSRC found = FindResourceW(nullptr, MAKEINTRESOURCEW(IDR_WINDOW_XAML), RT_RCDATA);
    const HGLOBAL loaded = found ? LoadResource(nullptr, found) : nullptr;
    if (!loaded) winrt::throw_last_error();
    return winrt::to_hstring(std::string_view(static_cast<const char*>(LockResource(loaded)), SizeofResource(nullptr, found)));
}

template <typename T>
T fromTemplate(const mux::FrameworkElement& root, const wchar_t* key) {
    return root.Resources().Lookup(winrt::box_value(key)).as<mux::DataTemplate>().LoadContent().as<T>();
}

// the curve of a preset as a thin closed shape, because an icon takes the text color in every state of the button
mux::Media::Geometry previewOf(const afino::Preset& preset) {
    constexpr float kLong = 96, kTall = 28, kThick = 1.5f;
    constexpr int kPoints = afino::kPreviewPoints;
    const auto at = [&](int i, float side) {
        const float height = static_cast<float>(afino::previewLevel(preset, i / static_cast<double>(kPoints))) * (kTall - kThick) / 2;
        return winrt::Windows::Foundation::Point{kLong * i / kPoints, kTall / 2 - height + side * kThick / 2};
    };
    const mux::Media::PolyLineSegment line;
    for (int i = 0; i <= kPoints; ++i) line.Points().Append(at(i, -1));
    for (int i = kPoints; i >= 0; --i) line.Points().Append(at(i, 1));
    const mux::Media::PathFigure figure;
    figure.StartPoint(at(0, -1));
    figure.IsClosed(true);
    figure.Segments().Append(line);
    const mux::Media::PathGeometry shape;
    shape.Figures().Append(figure);
    return shape;
}

struct App : mux::ApplicationT<App, mux::Markup::IXamlMetadataProvider> {
    mux::XamlTypeInfo::XamlControlsXamlMetaDataProvider types{nullptr};
    mux::Window window{nullptr};
    mux::DispatcherTimer timer{nullptr};
    mux::FrameworkElement root{nullptr};
    controls::ToggleSwitch onSwitch{nullptr};
    controls::Button compare{nullptr};
    std::vector<std::pair<std::string, controls::RadioButton>> rows;
    struct Dial { controls::Slider slider; controls::TextBlock value; float afino::Mix::*what; };
    std::vector<Dial> dials;
    ULONGLONG touched = 0;
    bool late = false;  // an answer about the tone was put aside, so ask again later
    HWND handle = nullptr, receiver = nullptr, tray = nullptr;
    afino::TrayLink link = afino::TrayLink::Missing;
    afino::TrayStatus status;
    afino::Library library;
    std::vector<afino::Preset> presets = afino::factoryPresets();
    std::string arrived, arrivedLibrary, listed;
    bool drawing = false;  // the changes on the screen come from the tray, not from the person
    bool holding = false, asking = false;
    int ticks = 0;

    // without the xaml compiler, the types of the controls come from here
    const mux::XamlTypeInfo::XamlControlsXamlMetaDataProvider& known() {
        if (!types) types = mux::XamlTypeInfo::XamlControlsXamlMetaDataProvider();
        return types;
    }
    mux::Markup::IXamlType GetXamlType(const winrt::Windows::UI::Xaml::Interop::TypeName& type) { return known().GetXamlType(type); }
    mux::Markup::IXamlType GetXamlType(const winrt::hstring& name) { return known().GetXamlType(name); }
    winrt::com_array<mux::Markup::XmlnsDefinition> GetXmlnsDefinitions() { return known().GetXmlnsDefinitions(); }

    void OnLaunched(const mux::LaunchActivatedEventArgs&) {
        try {
            open();
        } catch (const winrt::hresult_error& e) {
            g_exit = kFailed;
            if (g_check) fputws(e.message().c_str(), stderr);
            else MessageBoxW(nullptr, e.message().c_str(), L"O Afino não conseguiu abrir a janela", MB_ICONERROR);
            Exit();
        }
    }

    void open() {
        Resources().MergedDictionaries().Append(controls::XamlControlsResources());
        window = mux::Window();
        window.Title(L"Afino");
        window.SystemBackdrop(mux::Media::MicaBackdrop());
        root = mux::Markup::XamlReader::Load(screenText()).as<mux::FrameworkElement>();
        listPresets();
        listDials();
        onSwitch = root.FindName(L"OnSwitch").as<controls::ToggleSwitch>();
        onSwitch.Toggled([this](auto&&, auto&&) { if (!drawing) ask({afino::WindowRequest::Kind::Switch, "", onSwitch.IsOn()}); });
        root.FindName(L"OpenTray").as<controls::Button>().Click([this](auto&&, auto&&) { openTray(); });
        compare = root.FindName(L"Compare").as<controls::Button>();
        // being pressed covers mouse, touch and the space bar, and ends when the pointer leaves or the button is disabled
        compare.RegisterPropertyChangedCallback(controls::Primitives::ButtonBase::IsPressedProperty(), [this](auto&&, auto&&) { hold(compare.IsPressed()); });
        root.FindName(L"CurveArea").as<mux::FrameworkElement>().SizeChanged([this](auto&&, auto&&) { drawCurve(); });
        root.FindName(L"SavePreset").as<controls::Button>().Click([this](auto&&, auto&&) { askName(false); });
        root.FindName(L"RenamePreset").as<controls::Button>().Click([this](auto&&, auto&&) { askName(true); });
        root.FindName(L"RemovePreset").as<controls::Button>().Click([this](auto&&, auto&&) { askRemove(); });
        window.Activated([this](auto&&, const mux::WindowActivatedEventArgs& e) {
            if (e.WindowActivationState() == mux::WindowActivationState::Deactivated) hold(false);
        });
        window.Content(root);
        window.ExtendsContentIntoTitleBar(true);
        window.SetTitleBar(root.FindName(L"TitleArea").as<mux::UIElement>());
        window.Closed([this](auto&&, auto&&) { hold(false); timer.Stop(); DestroyWindow(receiver); });

        winrt::check_hresult(window.as<IWindowNative>()->get_WindowHandle(&handle));
        const int dpi = static_cast<int>(GetDpiForWindow(handle));
        window.AppWindow().Resize({MulDiv(kWidth, dpi, 96), MulDiv(kHeight, dpi, 96)});
        for (const auto [use, metric] : {std::pair{ICON_SMALL, SM_CXSMICON}, std::pair{ICON_BIG, SM_CXICON}}) {
            const int size = GetSystemMetricsForDpi(metric, dpi);
            const HANDLE icon = LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_AFINO), IMAGE_ICON, size, size, LR_SHARED);
            SendMessageW(handle, WM_SETICON, use, reinterpret_cast<LPARAM>(icon));
        }

        listen();
        connect();
        draw();
        if (!g_check && link == afino::TrayLink::Missing) openTray();
        // the tray can close, come back or be replaced while the window is open
        timer = mux::DispatcherTimer();
        timer.Interval(std::chrono::seconds(1));
        timer.Tick([this](auto&&, auto&&) { tick(); });
        timer.Start();
        if (!g_check) window.Activate();
    }

    void listPresets() {
        const auto list = root.FindName(L"Presets").as<controls::StackPanel>().Children();
        list.Clear();
        rows.clear();
        for (const auto& group : afino::presetGroups(presets)) {
            const auto title = fromTemplate<controls::TextBlock>(root, L"GroupTitle");
            title.Text(wide(group.name));
            list.Append(title);
            const auto tiles = winrt::single_threaded_vector<winrt::Windows::Foundation::IInspectable>();
            for (const size_t i : group.presets) {
                const auto& preset = presets[i];
                const auto row = fromTemplate<controls::RadioButton>(root, L"PresetTile");
                const auto parts = row.Content().as<controls::StackPanel>().Children();
                parts.GetAt(0).as<controls::PathIcon>().Data(previewOf(preset));
                parts.GetAt(1).as<controls::TextBlock>().Text(wide(preset.name));
                controls::ToolTipService::SetToolTip(row, winrt::box_value(wide(preset.name) + L": " + wide(preset.use)));
                mux::Automation::AutomationProperties::SetName(row, wide(preset.name) + L", " + wide(preset.use));
                row.Checked([this, name = preset.name](auto&&, auto&&) { if (!drawing) { touched = 0; ask({afino::WindowRequest::Kind::Choose, name}); } });
                // the preset that is already marked does not change, but clicking it also turns the sound on
                row.Click([this](auto&&, auto&&) { if (!status.on) ask({afino::WindowRequest::Kind::Switch, "", true}); });
                tiles.Append(row);
                rows.emplace_back(preset.name, row);
            }
            const auto grid = fromTemplate<controls::ItemsRepeater>(root, L"PresetGrid");
            grid.ItemsSource(tiles);
            list.Append(grid);
        }
    }

    // ---- the presets of the person
    // only one at a time: a screen reader can still press the buttons behind it
    void show(const controls::ContentDialog& dialog) {
        if (std::exchange(asking, true)) return;
        dialog.Closed([this](auto&&, auto&&) { asking = false; });
        dialog.XamlRoot(root.XamlRoot());
        dialog.ShowAsync();
    }

    void askName(bool renaming) {
        const auto dialog = fromTemplate<controls::ContentDialog>(root, L"NameDialog");
        const auto parts = dialog.Content().as<controls::StackPanel>().Children();
        const auto box = parts.GetAt(0).as<controls::TextBox>();
        const auto advice = parts.GetAt(1).as<controls::TextBlock>();
        const bool own = library.find(status.preset) != nullptr;
        const std::string now = own ? status.preset : "";
        dialog.Title(winrt::box_value(renaming ? L"Renomear preset" : L"Salvar como preset"));
        const auto look = [this, renaming, now, dialog = winrt::make_weak(dialog), box = winrt::make_weak(box), advice] {
            const auto d = dialog.get();
            const auto b = box.get();
            if (!d || !b) return;
            const auto problem = library.problem(winrt::to_string(b.Text()), renaming ? now : "");
            d.IsPrimaryButtonEnabled(afino::nameWorks(problem, renaming));
            d.PrimaryButtonText(renaming ? L"Renomear" : problem == afino::NameProblem::Taken ? L"Substituir" : L"Salvar");
            const std::string text = afino::nameAdvice(problem, renaming);
            advice.Text(wide(text.empty() && !renaming ? "Guarda a curva que você está ouvindo, com o tom e a força." : text));
        };
        box.Text(wide(now));
        box.SelectAll();
        box.TextChanged([look](auto&&, auto&&) { look(); });
        look();
        dialog.PrimaryButtonClick([this, renaming, now, box = winrt::make_weak(box)](auto&&, auto&&) {
            const auto b = box.get();
            const std::string name = b ? afino::cleanName(winrt::to_string(b.Text())) : "";
            if (name.empty()) return;
            touched = 0;
            if (renaming) ask({afino::WindowRequest::Kind::Rename, now, false, {}, name});
            else ask({afino::WindowRequest::Kind::Save, name});
        });
        show(dialog);
    }

    void askRemove() {
        const std::string name = status.preset;
        const auto dialog = fromTemplate<controls::ContentDialog>(root, L"RemoveDialog");
        dialog.Title(winrt::box_value(L"Apagar “" + wide(name) + L"”?"));
        dialog.Content().as<controls::TextBlock>().Text(L"Não dá para desfazer. As saídas que usam este preset passam para o Plano.");
        dialog.PrimaryButtonClick([this, name](auto&&, auto&&) { touched = 0; ask({afino::WindowRequest::Kind::Remove, name}); });
        show(dialog);
    }

    void listDials() {
        const auto items = winrt::single_threaded_vector<winrt::Windows::Foundation::IInspectable>();
        const auto add = [&](const wchar_t* name, float afino::Mix::*what, double low, double high, double step) {
            const auto dial = fromTemplate<controls::Grid>(root, L"Dial");
            dial.Children().GetAt(0).as<controls::TextBlock>().Text(name);
            const auto slider = dial.Children().GetAt(2).as<controls::Slider>();
            slider.Minimum(low);
            slider.Maximum(high);
            slider.StepFrequency(step);
            slider.SmallChange(step);
            slider.LargeChange(step * 4);
            mux::Automation::AutomationProperties::SetName(slider, name);
            slider.ValueChanged([this](auto&&, auto&&) { if (!drawing) turned(); });
            dials.push_back({slider, dial.Children().GetAt(1).as<controls::TextBlock>(), what});
            items.Append(dial);
        };
        add(L"Graves", &afino::Mix::bass, -12, 12, 0.5);
        add(L"Médios", &afino::Mix::mid, -12, 12, 0.5);
        add(L"Agudos", &afino::Mix::treble, -12, 12, 0.5);
        add(L"Força do preset", &afino::Mix::strength, 0, 100, 5);
        root.FindName(L"Dials").as<controls::ItemsRepeater>().ItemsSource(items);
    }

    // the screen follows the finger at once; what the tray answers meanwhile is already old
    void turned() {
        touched = GetTickCount64();
        for (const auto& d : dials) status.mix.*d.what = static_cast<float>(d.slider.Value());
        drawDials();
        drawCurve();
        drawSave();
        ask({afino::WindowRequest::Kind::Change, "", false, status.mix});
    }

    void hold(bool now) {
        if (link == afino::TrayLink::Connected && now != holding) {
            holding = now;
            ask({afino::WindowRequest::Kind::Compare, "", now});
        }
    }

    // ---- talking to the tray
    void listen() {
        WNDCLASSW c{};
        c.hInstance = GetModuleHandleW(nullptr);
        c.lpszClassName = kReceiverClass;
        c.lpfnWndProc = [](HWND w, UINT m, WPARAM a, LPARAM b) -> LRESULT {
            const auto app = reinterpret_cast<App*>(GetWindowLongPtrW(w, GWLP_USERDATA));
            return app && app->received(m, b) ? 1 : DefWindowProcW(w, m, a, b);
        };
        RegisterClassW(&c);
        receiver = CreateWindowExW(0, kReceiverClass, nullptr, 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, c.hInstance, nullptr);
        winrt::check_pointer(receiver);
        hearEveryone(receiver);
        SetWindowLongPtrW(receiver, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    }

    bool received(UINT message, LPARAM b) {
        if (message == kShowMessage) {
            if (IsIconic(handle)) ShowWindow(handle, SW_RESTORE);
            SetForegroundWindow(handle);
            return true;
        }
        if (message == WM_COPYDATA) {
            if (const auto presetsText = receivedText(b, kLibraryText)) {
                arrivedLibrary = *presetsText;  // the status that comes next puts it on the screen
                return true;
            }
            const auto text = receivedText(b, kStatusText);
            if (!text) return false;
            arrived = *text;
            // the tray waits for this answer, and it can come in the middle of a click
            PostMessageW(receiver, kStatusMessage, 0, 0);
            return true;
        }
        if (message != kStatusMessage) return false;
        if (const auto fresh = afino::parseStatus(arrived)) {
            const auto mine = status.mix;
            status = *fresh;
            if (GetTickCount64() - touched < kSettled) {
                if (!afino::sameMix(mine, status.mix)) late = true;
                status.mix = mine;
            }
            link = afino::TrayLink::Connected;
            if (listed != arrivedLibrary) {
                listed = arrivedLibrary;
                library = afino::parseLibrary(listed);
                presets = library.all();
                listPresets();
            }
            draw();
            if (g_check) check();
        }
        return true;
    }

    void ask(const afino::WindowRequest& request) {
        const Sent sent = sendText(tray, receiver, kRequestText, afino::formatRequest(request));
        if (sent == Sent::Accepted) return;
        link = sent == Sent::Refused ? afino::TrayLink::OtherVersion : afino::TrayLink::Missing;
        draw();
    }

    void connect() {
        tray = FindWindowW(g_trayClass.c_str(), nullptr);
        link = tray ? afino::TrayLink::Connected : afino::TrayLink::Missing;
        status = {};
        if (tray) ask({});
    }

    void openTray() {
        wchar_t path[MAX_PATH];
        const wstring self(path, GetModuleFileNameW(nullptr, path, MAX_PATH)), folder = self.substr(0, self.find_last_of(L'\\'));
        ShellExecuteW(handle, nullptr, (folder + L"\\afino.exe").c_str(), L"/bandeja", folder.c_str(), SW_SHOWNORMAL);
    }

    void tick() {
        if (g_check && ++ticks > kCheckTicks) { g_exit = kFailed; Exit(); return; }
        if (link == afino::TrayLink::Connected && IsWindow(tray)) {
            if (late && GetTickCount64() - touched >= kSettled) { late = false; ask({}); }
            return;
        }
        holding = false;
        const HWND now = FindWindowW(g_trayClass.c_str(), nullptr);
        if (link == afino::TrayLink::OtherVersion && now == tray) return;
        connect();
        draw();
    }

    void draw() {
        drawing = true;
        const bool connected = link == afino::TrayLink::Connected;
        for (const auto& [name, row] : rows) {
            row.IsEnabled(connected && status.ready);
            row.IsChecked(connected && status.ready && name == status.preset);
        }
        onSwitch.IsEnabled(connected);
        onSwitch.IsOn(connected && status.on);
        root.FindName(L"OutputName").as<controls::TextBlock>().Text(connected && !status.output.empty() ? wide(status.output) : L"Equalizador");
        for (const auto& d : dials) d.slider.IsEnabled(connected && status.ready && (d.what != &afino::Mix::strength || afino::strengthMatters(status, presets)));
        compare.IsEnabled(connected && status.ready && status.on);
        drawDials();
        drawCurve();
        drawSave();
        const auto notice = root.FindName(L"Notice").as<controls::InfoBar>();
        const std::string text = afino::windowNotice(link, status);
        notice.Message(wide(text));
        notice.IsOpen(!text.empty());
        root.FindName(L"OpenTray").as<mux::UIElement>().Visibility(link == afino::TrayLink::Missing ? mux::Visibility::Visible : mux::Visibility::Collapsed);
        drawing = false;
    }

    void drawSave() {
        const bool connected = link == afino::TrayLink::Connected;
        root.FindName(L"SavePreset").as<controls::Button>().IsEnabled(connected && afino::canSave(status, presets));
        const auto own = connected && status.ready && library.find(status.preset) ? mux::Visibility::Visible : mux::Visibility::Collapsed;
        root.FindName(L"RenamePreset").as<mux::UIElement>().Visibility(own);
        root.FindName(L"RemovePreset").as<mux::UIElement>().Visibility(own);
    }

    void drawDials() {
        const bool before = std::exchange(drawing, true);
        for (const auto& d : dials) {
            const float v = status.mix.*d.what;
            if (d.slider.Value() != v) d.slider.Value(v);
            d.value.Text(wide(d.what == &afino::Mix::strength ? afino::strengthText(status, presets) : afino::decibels(v)));
        }
        drawing = before;
    }

    void drawCurve() {
        constexpr int kPoints = 160;
        constexpr double kRange = 14, kEdge = 6;
        const afino::TrayStatus now = link == afino::TrayLink::Connected ? status : afino::TrayStatus{};
        const afino::Settings heard = afino::heardNow(now, presets);
        root.FindName(L"Phrase").as<controls::TextBlock>().Text(wide(afino::soundPhrase(now, heard)));
        const auto area = root.FindName(L"CurveArea").as<mux::FrameworkElement>();
        const double wideness = area.ActualWidth(), middle = area.ActualHeight() / 2;
        if (wideness <= 0 || middle <= kEdge) return;
        const mux::Media::PointCollection line, fill;
        const auto point = [](double x, double y) { return winrt::Windows::Foundation::Point{static_cast<float>(x), static_cast<float>(y)}; };
        fill.Append(point(0, middle));
        for (int i = 0; i <= kPoints; ++i) {
            const double db = std::clamp(afino::curveDb(heard.bands, heard.count, 20 * std::pow(1000.0, i / static_cast<double>(kPoints))), -kRange, kRange);
            const auto p = point(wideness * i / kPoints, middle - db / kRange * (middle - kEdge));
            line.Append(p);
            fill.Append(p);
        }
        fill.Append(point(wideness, middle));
        root.FindName(L"CurveLine").as<mux::Shapes::Polyline>().Points(line);
        root.FindName(L"CurveFill").as<mux::Shapes::Polygon>().Points(fill);
    }

    // picks the last preset, turns the bass up and saves the result as a person would, and only leaves well once the tray confirms it all
    void check() {
        if (library.find("Teste & cia")) {
            // the presets of the person come right after the flat one
            if (status.preset == "Teste & cia" && rows[1].first == status.preset && rows[1].second.IsChecked().Value() && dials[0].slider.Value() == 0) Exit();
        } else if (status.preset != rows.back().first) rows.back().second.IsChecked(true);
        else if (status.mix.bass != 3) dials[0].slider.Value(3);
        else if (rows.back().second.IsChecked().Value() && dials[0].value.Text() == L"+3,0 dB") {
            // the dialogs cannot be shown here, but a mistake in their xaml would stop this
            fromTemplate<controls::ContentDialog>(root, L"NameDialog");
            fromTemplate<controls::ContentDialog>(root, L"RemoveDialog");
            touched = 0;
            ask({afino::WindowRequest::Kind::Save, "Teste & cia"});
        }
    }
};

}  // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR line, int) {
    if (std::wstring_view(line).starts_with(kCheck)) {
        g_check = true;
        g_trayClass = line + std::size(kCheck) - 1;
    }
    const HANDLE only = g_check ? nullptr : CreateMutexW(nullptr, FALSE, L"Local\\AfinoJanelaUnica");
    if (only && GetLastError() == ERROR_ALREADY_EXISTS) {
        if (const HWND running = FindWindowExW(HWND_MESSAGE, nullptr, kReceiverClass, nullptr)) {
            DWORD pid = 0;
            GetWindowThreadProcessId(running, &pid);
            AllowSetForegroundWindow(pid);
            PostMessageW(running, kShowMessage, 0, 0);
        }
        return 0;
    }
    winrt::init_apartment(winrt::apartment_type::single_threaded);
    PACKAGE_VERSION least{};
    least.Version = AFINO_RUNTIME_VERSION;
    const auto missing = g_check ? MddBootstrapInitializeOptions_None : MddBootstrapInitializeOptions_OnNoMatch_ShowUI;
    if (FAILED(MddBootstrapInitialize2(AFINO_RUNTIME_MAJOR_MINOR, L"", least, missing))) return kNoRuntime;
    mux::Application::Start([](auto&&) { winrt::make<App>(); });
    MddBootstrapShutdown();
    return g_exit;
}
