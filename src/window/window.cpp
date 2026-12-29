// the window: a separate program that ends when it closes, so its memory goes back to windows
#include "../application/preset_groups.h"
#include "../application/window_messages.h"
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
mux::Media::Geometry previewOf(const std::vector<afino::Band>& bands) {
    constexpr float kLong = 96, kTall = 28, kThick = 1.5f, kRange = 10;
    constexpr int kPoints = 48;
    const auto at = [&](int i, float side) {
        const double db = afino::curveDb(bands.data(), bands.size(), 20 * std::pow(1000.0, i / static_cast<double>(kPoints)));
        const float height = std::clamp(static_cast<float>(db) / kRange, -1.0f, 1.0f) * (kTall - kThick) / 2;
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
    std::vector<std::pair<std::string, controls::RadioButton>> rows;
    HWND handle = nullptr, receiver = nullptr, tray = nullptr;
    afino::TrayLink link = afino::TrayLink::Missing;
    afino::TrayStatus status;
    std::string arrived;
    bool drawing = false;  // the changes on the screen come from the tray, not from the person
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
        onSwitch = root.FindName(L"OnSwitch").as<controls::ToggleSwitch>();
        onSwitch.Toggled([this](auto&&, auto&&) { if (!drawing) ask({afino::WindowRequest::Kind::Switch, "", onSwitch.IsOn()}); });
        root.FindName(L"OpenTray").as<controls::Button>().Click([this](auto&&, auto&&) { openTray(); });
        window.Content(root);
        window.ExtendsContentIntoTitleBar(true);
        window.SetTitleBar(root.FindName(L"TitleArea").as<mux::UIElement>());
        window.Closed([this](auto&&, auto&&) { timer.Stop(); DestroyWindow(receiver); });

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
        for (const auto& group : afino::presetGroups()) {
            const auto title = fromTemplate<controls::TextBlock>(root, L"GroupTitle");
            title.Text(wide(group.name));
            list.Append(title);
            const auto tiles = winrt::single_threaded_vector<winrt::Windows::Foundation::IInspectable>();
            for (const size_t i : group.presets) {
                const auto& preset = afino::factoryPresets()[i];
                const auto row = fromTemplate<controls::RadioButton>(root, L"PresetTile");
                const auto parts = row.Content().as<controls::StackPanel>().Children();
                parts.GetAt(0).as<controls::PathIcon>().Data(previewOf(preset.bands));
                parts.GetAt(1).as<controls::TextBlock>().Text(wide(preset.name));
                controls::ToolTipService::SetToolTip(row, winrt::box_value(wide(preset.name) + L": " + wide(preset.use)));
                mux::Automation::AutomationProperties::SetName(row, wide(preset.name) + L", " + wide(preset.use));
                row.Checked([this, name = std::string(preset.name)](auto&&, auto&&) { if (!drawing) ask({afino::WindowRequest::Kind::Choose, name}); });
                tiles.Append(row);
                rows.emplace_back(preset.name, row);
            }
            const auto grid = fromTemplate<controls::ItemsRepeater>(root, L"PresetGrid");
            grid.ItemsSource(tiles);
            list.Append(grid);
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
        SetWindowLongPtrW(receiver, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    }

    bool received(UINT message, LPARAM b) {
        if (message == kShowMessage) {
            if (IsIconic(handle)) ShowWindow(handle, SW_RESTORE);
            SetForegroundWindow(handle);
            return true;
        }
        if (message == WM_COPYDATA) {
            const auto text = receivedText(b, kStatusText);
            if (!text) return false;
            arrived = *text;
            // the tray waits for this answer, and it can come in the middle of a click
            PostMessageW(receiver, kStatusMessage, 0, 0);
            return true;
        }
        if (message != kStatusMessage) return false;
        if (const auto fresh = afino::parseStatus(arrived)) {
            status = *fresh;
            link = afino::TrayLink::Connected;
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
        if (link == afino::TrayLink::Connected && IsWindow(tray)) return;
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
        root.FindName(L"OutputName").as<controls::TextBlock>().Text(wide(connected ? status.output : ""));
        const auto notice = root.FindName(L"Notice").as<controls::InfoBar>();
        const std::string text = afino::windowNotice(link, status);
        notice.Message(wide(text));
        notice.IsOpen(!text.empty());
        root.FindName(L"OpenTray").as<mux::UIElement>().Visibility(link == afino::TrayLink::Missing ? mux::Visibility::Visible : mux::Visibility::Collapsed);
        drawing = false;
    }

    // picks the last preset as a person would and only leaves well once the tray confirms it
    void check() {
        if (status.preset == rows.back().first) {
            if (rows.back().second.IsChecked().Value()) Exit();
        } else rows.back().second.IsChecked(true);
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
