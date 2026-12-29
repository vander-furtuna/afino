// the window: a separate program that ends when it closes, so its memory goes back to windows
#include "../application/devices.h"
#include "../application/preset_details.h"
#include "../application/preset_groups.h"
#include "../application/simple_mode.h"
#include "../windows/window_link.h"
#include "../windows/windows_preferences.h"
#include "resources.h"
#include "version.h"
// the xaml headers have a method with the same name as this macro
#undef GetCurrentTime
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Foundation.Numerics.h>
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
#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// linking to it makes windows load the runtime that is in this folder before the first class is asked for
STDAPI WindowsAppRuntime_EnsureIsLoaded();

namespace mux = winrt::Microsoft::UI::Xaml;
namespace controls = winrt::Microsoft::UI::Xaml::Controls;

namespace {

constexpr int kWidth = 1200, kHeight = 760;
constexpr int kFailed = 1;
constexpr UINT kShowMessage = WM_APP + 1, kStatusMessage = WM_APP + 2;
constexpr wchar_t kCheck[] = L"/verificar ";
constexpr ULONGLONG kSettled = 400;  // ms without touching a slider
constexpr int kCheckTicks = 10, kSlowCheckTicks = 30;  // seconds, the longer one while a tray is answering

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
mux::Media::Geometry previewOf(const afino::Preset& preset, float wide) {
    constexpr float kTall = 28, kThick = 1.5f;
    constexpr int kPoints = afino::kPreviewPoints;
    const auto at = [&](int i, float side) {
        const float height = static_cast<float>(afino::previewLevel(preset, i / static_cast<double>(kPoints))) * (kTall - kThick) / 2;
        return winrt::Windows::Foundation::Point{wide * i / kPoints, kTall / 2 - height + side * kThick / 2};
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

enum class Screen { Equalizer, Presets, Devices, Settings };

struct App : mux::ApplicationT<App, mux::Markup::IXamlMetadataProvider> {
    mux::XamlTypeInfo::XamlControlsXamlMetaDataProvider types{nullptr};
    mux::Window window{nullptr};
    mux::DispatcherTimer timer{nullptr};
    mux::FrameworkElement root{nullptr};
    // each screen is made the first time it opens and then kept: making it again every time took more memory, not less
    mux::FrameworkElement page{nullptr};  // the one in use, where find looks
    mux::FrameworkElement pages[4] = {nullptr, nullptr, nullptr, nullptr};
    std::string tilesShown = "?", libraryShown = "?";  // the presets that each screen was made from
    Screen screen = Screen::Equalizer;
    controls::ToggleSwitch onSwitch{nullptr};
    controls::Button compare{nullptr};
    controls::NavigationView menu{nullptr};
    controls::ToggleSwitch startUp{nullptr};
    controls::ComboBox shortcut{nullptr};
    controls::TextBlock shortcutHelp{nullptr};
    struct PresetRow { std::string name, origin; controls::ListView list; int place; controls::TextBlock note; };
    std::vector<PresetRow> presetRows;
    std::string picked;  // the preset that the details are about
    struct DeviceRow { std::string id; controls::TextBlock state; controls::ComboBox preset; controls::ToggleSwitch on; };
    std::vector<afino::Device> devices;
    std::vector<DeviceRow> deviceRows;
    std::string deviceRowsShown;  // what the rows were made from, because making them again closes an open list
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
    std::string arrived, arrivedLibrary, arrivedDevices, listed;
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
        setUpMenu();
        onSwitch = root.FindName(L"OnSwitch").as<controls::ToggleSwitch>();
        onSwitch.Toggled([this](auto&&, auto&&) { if (!drawing) ask({afino::WindowRequest::Kind::Switch, "", onSwitch.IsOn()}); });
        root.FindName(L"NoticeButton").as<controls::Button>().Click([this](auto&&, auto&&) { solve(); });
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
        open(Screen::Equalizer);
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

    // ---- the menu and the settings
    void setUpMenu() {
        const auto title = root.FindName(L"TitleArea").as<controls::TitleBar>();
        menu = root.FindName(L"Menu").as<controls::NavigationView>();
        menu.SelectionChanged([this](auto&&, const controls::NavigationViewSelectionChangedEventArgs& e) {
            for (const auto [item, wanted] : {std::pair{L"EqualizerItem", Screen::Equalizer}, std::pair{L"PresetsItem", Screen::Presets}, std::pair{L"DevicesItem", Screen::Devices}, std::pair{L"SettingsItem", Screen::Settings}})
                if (e.SelectedItem() == root.FindName(item) && screen != wanted) { open(wanted); draw(); }
        });
        // in a narrow window the menu closes, and this button brings it back
        menu.DisplayModeChanged([title](auto&&, const controls::NavigationViewDisplayModeChangedEventArgs& e) {
            title.IsPaneToggleButtonVisible(e.DisplayMode() != controls::NavigationViewDisplayMode::Expanded);
        });
        title.PaneToggleRequested([this](auto&&, auto&&) { menu.IsPaneOpen(!menu.IsPaneOpen()); });
    }

    template <typename T>
    T find(const wchar_t* name) { return page.FindName(name).as<T>(); }

    void open(Screen wanted) {
        hold(false);
        screen = wanted;
        auto& made = pages[static_cast<int>(wanted)];
        const bool fresh = !made;
        const wchar_t* key[] = {L"EqualizerPage", L"PresetsPage", L"DevicesPage", L"SettingsPage"};
        if (fresh) made = fromTemplate<mux::FrameworkElement>(root, key[static_cast<int>(wanted)]);
        page = made;
        if (fresh && wanted == Screen::Equalizer) setUpEqualizer();
        if (fresh && wanted == Screen::Presets) setUpLibrary();
        if (fresh && wanted == Screen::Devices) setUpTool(find<controls::Button>(L"PickOutputs"), L"/saidas");
        if (fresh && wanted == Screen::Settings) listSettings();
        root.FindName(L"Page").as<controls::Border>().Child(page);
    }

    void setUpEqualizer() {
        listDials();
        compare = find<controls::Button>(L"Compare");
        // being pressed covers mouse, touch and the space bar, and ends when the pointer leaves or the button is disabled
        compare.RegisterPropertyChangedCallback(controls::Primitives::ButtonBase::IsPressedProperty(), [this](const mux::DependencyObject& o, auto&&) { hold(o.as<controls::Button>().IsPressed()); });
        find<mux::FrameworkElement>(L"CurveArea").SizeChanged([this](auto&&, auto&&) { if (screen == Screen::Equalizer) drawCurve(); });
        find<controls::Button>(L"SavePreset").Click([this](auto&&, auto&&) { askName(false, library.find(status.preset) ? status.preset : ""); });
        find<controls::Button>(L"RenamePreset").Click([this](auto&&, auto&&) { askName(true, status.preset); });
        find<controls::Button>(L"RemovePreset").Click([this](auto&&, auto&&) { askRemove(status.preset); });
    }

    // ---- the presets page
    void setUpLibrary() {
        find<controls::SelectorBar>(L"Filter").SelectionChanged([this](auto&&, auto&&) { if (screen == Screen::Presets) { listLibrary(); draw(); } });
        find<controls::Button>(L"UsePicked").Click([this](auto&&, auto&&) { usePicked(); });
        find<controls::Button>(L"RenamePicked").Click([this](auto&&, auto&&) { askName(true, picked); });
        find<controls::Button>(L"RemovePicked").Click([this](auto&&, auto&&) { askRemove(picked); });
        find<mux::FrameworkElement>(L"PickedArea").SizeChanged([this](auto&&, auto&&) { if (screen == Screen::Presets) drawPicked(); });
        // without room for both, the details go above the list
        page.SizeChanged([this](auto&&, const mux::SizeChangedEventArgs& e) {
            if (screen != Screen::Presets) return;
            const bool narrow = e.NewSize().Width < 760;
            const auto details = find<mux::FrameworkElement>(L"Details");
            controls::Grid::SetRow(details, narrow ? 1 : 2);
            controls::Grid::SetColumn(details, narrow ? 0 : 1);
            details.HorizontalAlignment(narrow ? mux::HorizontalAlignment::Left : mux::HorizontalAlignment::Stretch);
            keepDetailsInView();
        });
        page.as<controls::ScrollViewer>().ViewChanged([this](auto&&, auto&&) { if (screen == Screen::Presets) keepDetailsInView(); });
    }

    // beside a long list, the details go down with it
    void keepDetailsInView() {
        constexpr double kMargin = 28;
        const auto details = find<mux::FrameworkElement>(L"Details");
        const double top = details.ActualOffset().y, room = find<mux::FrameworkElement>(L"Columns").ActualHeight() - kMargin - top - details.ActualHeight();
        const bool beside = controls::Grid::GetColumn(details) == 1;
        details.Translation({0, static_cast<float>(beside ? std::clamp(page.as<controls::ScrollViewer>().VerticalOffset() + kMargin - top, 0.0, (std::max)(0.0, room)) : 0), 0});
    }

    void listLibrary() {
        libraryShown = listed;
        const auto into = find<controls::StackPanel>(L"Library").Children();
        into.Clear();
        presetRows.clear();
        const auto filter = find<controls::SelectorBar>(L"Filter");
        const auto chosen = filter.SelectedItem();
        uint32_t which = 0;
        if (chosen) filter.Items().IndexOf(chosen, which);
        const afino::PresetKind kinds[] = {afino::PresetKind::Flat, afino::PresetKind::Own, afino::PresetKind::Quick, afino::PresetKind::Traditional, afino::PresetKind::Professional};
        const auto known = [&](const std::string& name) { return std::any_of(presets.begin(), presets.end(), [&](const auto& p) { return p.name == name; }); };
        if (!known(picked)) picked = known(status.preset) ? status.preset : presets[0].name;
        for (const auto& group : afino::presetGroups(presets)) {
            if (which && presets[group.presets[0]].kind != kinds[which]) continue;
            const auto title = fromTemplate<controls::TextBlock>(root, L"GroupTitle");
            title.Text(wide(group.name));
            title.Margin({12, 12, 0, 4});
            into.Append(title);
            const controls::ListView list;
            mux::Automation::AutomationProperties::SetName(list, wide(group.name));
            for (const size_t i : group.presets) {
                const auto& preset = presets[i];
                const auto line = fromTemplate<controls::Grid>(root, L"PresetRow");
                line.Children().GetAt(0).as<controls::PathIcon>().Data(previewOf(preset, 72));
                line.Children().GetAt(1).as<controls::TextBlock>().Text(wide(preset.name));
                const auto note = line.Children().GetAt(2).as<controls::TextBlock>();
                const controls::ListViewItem item;
                item.MinHeight(48);
                item.HorizontalContentAlignment(mux::HorizontalAlignment::Stretch);
                item.Content(line);
                list.Items().Append(item);
                presetRows.push_back({preset.name, afino::presetDetails(preset).origin, list, static_cast<int>(list.Items().Size()) - 1, note});
            }
            list.SelectionChanged([this](const winrt::Windows::Foundation::IInspectable& from, auto&&) {
                if (drawing) return;
                const auto source = from.as<controls::ListView>();
                for (const auto& row : presetRows) if (row.list == source && row.place == source.SelectedIndex()) picked = row.name;
                draw();
                const auto details = find<mux::FrameworkElement>(L"Details");
                if (controls::Grid::GetColumn(details) == 0) details.StartBringIntoView();
            });
            into.Append(list);
        }
        if (presetRows.empty()) {
            const controls::TextBlock none;
            none.Margin({12, 12, 0, 0});
            none.TextWrapping(mux::TextWrapping::Wrap);
            none.Text(L"Você ainda não salvou nenhum preset. Ajuste o som no Equalizador e clique em “Salvar como preset”.");
            into.Append(none);
        }
    }

    void drawLibrary() {
        if (libraryShown != listed) listLibrary();
        const bool connected = link == afino::TrayLink::Connected;
        for (const auto& row : presetRows) {
            const wstring note = connected && status.ready && row.name == status.preset ? L"Em uso" : wide(row.origin);
            row.note.Text(note);
            mux::Automation::AutomationProperties::SetName(row.list.Items().GetAt(row.place).as<controls::ListViewItem>(), wide(row.name) + L", " + note);
            // each group is its own list, and only one of them keeps the choice
            if (row.name == picked) row.list.SelectedIndex(row.place);
            else if (row.list.SelectedIndex() == row.place) row.list.SelectedIndex(-1);
        }
        drawPicked();
    }

    void drawPicked() {
        const afino::Preset* preset = afino::presetNamed(picked, presets);
        if (!preset) return;
        const bool ready = link == afino::TrayLink::Connected && status.ready, inUse = ready && status.on && picked == status.preset;
        find<controls::TextBlock>(L"PickedName").Text(wide(preset->name));
        find<controls::TextBlock>(L"PickedAbout").Text(wide(afino::presetDetails(*preset).about));
        find<controls::TextBlock>(L"PickedFilters").Text(wide(afino::filtersText(*preset)));
        const wstring use = inUse ? L"Em uso" : !status.output.empty() && ready ? L"Usar em " + wide(status.output) : L"Usar";
        const auto button = find<controls::Button>(L"UsePicked");
        button.IsEnabled(ready && !inUse);
        find<controls::TextBlock>(L"UsePickedText").Text(use);
        mux::Automation::AutomationProperties::SetName(button, use);
        const bool own = library.find(picked) != nullptr;
        find<mux::UIElement>(L"OwnTools").Visibility(own ? mux::Visibility::Visible : mux::Visibility::Collapsed);
        find<controls::Button>(L"RenamePicked").IsEnabled(link == afino::TrayLink::Connected);
        find<controls::Button>(L"RemovePicked").IsEnabled(link == afino::TrayLink::Connected);
        find<mux::UIElement>(L"FactoryHint").Visibility(own ? mux::Visibility::Collapsed : mux::Visibility::Visible);
        plot(afino::build(preset->bands, {}), L"PickedArea", L"PickedLine", L"PickedFill");
    }

    void usePicked() {
        touched = 0;
        if (picked == status.preset) ask({afino::WindowRequest::Kind::Switch, "", true});
        else ask({afino::WindowRequest::Kind::Choose, picked});
    }

    struct Card { controls::Border frame; controls::TextBlock help; };
    Card makeCard(const wchar_t* icon, const wstring& name, const wstring& text, const mux::FrameworkElement& control) {
        const auto made = fromTemplate<controls::Border>(root, L"Card");
        const auto parts = made.Child().as<controls::Grid>().Children();
        parts.GetAt(0).as<controls::FontIcon>().Glyph(icon);
        const auto texts = parts.GetAt(1).as<controls::StackPanel>().Children();
        texts.GetAt(0).as<controls::TextBlock>().Text(name);
        const auto help = texts.GetAt(1).as<controls::TextBlock>();
        help.Text(text);
        if (control) parts.GetAt(2).as<controls::ContentPresenter>().Content(control);
        return {made, help};
    }

    static controls::ToggleSwitch makeSwitch(const wstring& spoken) {
        const controls::ToggleSwitch made;
        made.MinWidth(0);
        made.Margin({0, 0, -12, 0});  // the room of the text that this one does not have
        made.OnContent(winrt::box_value(L""));
        made.OffContent(winrt::box_value(L""));
        mux::Automation::AutomationProperties::SetName(made, spoken);
        return made;
    }

    void setUpTool(const controls::Button& button, const wchar_t* what) {
        button.IsEnabled(GetFileAttributesW(maintenancePath().c_str()) != INVALID_FILE_ATTRIBUTES);
        button.Click([this, what](auto&&, auto&&) { maintenance(what); });
    }

    // ---- one row for each output that has the engine
    void listDevices() {
        std::string shown = listed;
        for (const auto& d : devices) shown += '\n' + d.id + '\t' + d.name + '\t' + std::to_string(static_cast<int>(d.shape));
        if (shown == deviceRowsShown) return;
        deviceRowsShown = shown;
        const auto into = find<controls::StackPanel>(L"Devices").Children();
        into.Clear();
        deviceRows.clear();
        for (const auto& d : devices) {
            const wstring name = wide(d.name);
            const controls::ComboBox preset;
            preset.Width(200);
            preset.VerticalAlignment(mux::VerticalAlignment::Center);
            mux::Automation::AutomationProperties::SetName(preset, L"Preset de " + name);
            for (const auto& p : presets) preset.Items().Append(winrt::box_value(wide(p.name)));
            preset.SelectionChanged([this, id = d.id, box = winrt::make_weak(preset)](auto&&, auto&&) {
                const auto b = box.get();
                const int picked = b ? b.SelectedIndex() : -1;
                if (drawing || picked < 0 || picked >= static_cast<int>(presets.size())) return;
                touched = 0;
                afino::WindowRequest request{afino::WindowRequest::Kind::ChooseAt, presets[picked].name};
                request.output = id;
                ask(request);
            });
            const auto on = makeSwitch(L"Equalizador em " + name);
            on.Toggled([this, id = d.id, key = winrt::make_weak(on)](auto&&, auto&&) {
                const auto k = key.get();
                if (drawing || !k) return;
                afino::WindowRequest request{afino::WindowRequest::Kind::SwitchAt, "", k.IsOn()};
                request.output = id;
                ask(request);
            });
            const controls::StackPanel both;
            both.Orientation(controls::Orientation::Horizontal);
            both.Spacing(16);
            both.Children().Append(preset);
            both.Children().Append(on);
            const wchar_t* icon = d.shape == afino::Device::Shape::Headphones ? L"\uE7F6" : d.shape == afino::Device::Shape::Display ? L"\uE7F4" : d.shape == afino::Device::Shape::Speakers ? L"\uE7F5" : L"\uE995";
            const auto card = makeCard(icon, name, L"", both);
            into.Append(card.frame);
            deviceRows.push_back({d.id, card.help, preset, on});
        }
    }

    void drawDevices() {
        const bool connected = link == afino::TrayLink::Connected;
        for (size_t i = 0; i < deviceRows.size() && i < devices.size(); ++i) {
            const auto& d = devices[i];
            const auto& row = deviceRows[i];
            const auto preset = std::find_if(presets.begin(), presets.end(), [&](const afino::Preset& p) { return p.name == d.preset; });
            row.state.Text(connected ? wide(afino::deviceState(d, status.everywhere)) : L"");
            row.preset.IsEnabled(connected);
            row.preset.SelectedIndex(preset == presets.end() ? -1 : static_cast<int>(preset - presets.begin()));
            row.on.IsEnabled(connected);
            row.on.IsOn(d.on);
        }
        find<mux::UIElement>(L"NoDevices").Visibility(connected && devices.empty() ? mux::Visibility::Visible : mux::Visibility::Collapsed);
    }

    void listSettings() {
        const auto into = find<controls::StackPanel>(L"Settings").Children();
        const auto group = [&](const wchar_t* name) {
            const auto title = fromTemplate<controls::TextBlock>(root, L"GroupTitle");
            title.Text(name);
            into.Append(title);
        };
        const auto card = [&](const wchar_t* icon, const wstring& name, const wstring& text, const mux::FrameworkElement& control) {
            const auto made = makeCard(icon, name, text, control);
            into.Append(made.frame);
            return made.help;
        };
        const auto tool = [&](const wchar_t* label, const wchar_t* spoken, const wchar_t* what) {
            const controls::Button button;
            mux::Automation::AutomationProperties::SetName(button, spoken);
            button.Content(winrt::box_value(label));
            setUpTool(button, what);
            return button;
        };

        group(L"Uso");
        startUp = makeSwitch(L"Iniciar com o Windows");
        startUp.Toggled([this](auto&&, auto&&) { if (!drawing && startUp.IsOn() != status.startUp) ask({afino::WindowRequest::Kind::StartUp, "", startUp.IsOn()}); });
        card(L"\uE7E8", L"Iniciar com o Windows", L"Abre só o ícone perto do relógio, sem a janela.", startUp);
        shortcut = controls::ComboBox();
        shortcut.MinWidth(160);
        mux::Automation::AutomationProperties::SetName(shortcut, L"Atalho para ligar e desligar");
        for (int i = 0; i < static_cast<int>(Shortcut::Count); ++i) shortcut.Items().Append(winrt::box_value(shortcutInfo(static_cast<Shortcut>(i)).text));
        shortcut.SelectionChanged([this](auto&&, auto&&) {
            const int picked = shortcut.SelectedIndex();
            if (!drawing && picked >= 0 && picked != static_cast<int>(status.shortcut)) ask({afino::WindowRequest::Kind::Keys, "", false, {}, "", static_cast<Shortcut>(picked)});
        });
        shortcutHelp = card(L"\uE765", L"Atalho para ligar e desligar", L"", shortcut);

        group(L"Motor de áudio");
        card(L"\uE90F", L"Reparar", L"Regrava os arquivos e recoloca o motor onde ele faltar. Esta janela fecha, e o som para por alguns segundos.", tool(L"Reparar", L"Reparar o motor de áudio", L"/reparar"));
        card(L"\uE74D", L"Desinstalar", L"Remove o Afino e devolve o som original. Você escolhe se guarda os presets.", tool(L"Desinstalar", L"Desinstalar o Afino", L"/desinstalar"));

        group(L"Sobre");
        card(L"\uE946", L"Afino " + wide(AFINO_VERSION_TEXT), L"Código aberto, com a licença Apache 2.0. Os presets tradicionais usam ganhos do Android Open Source Project. A janela usa partes do Windows App SDK, da Microsoft.", nullptr);
    }

    void solve() {
        switch (afino::noticeAction(link, status)) {
            case afino::NoticeAction::OpenTray: return openTray();
            case afino::NoticeAction::Repair: return maintenance(L"/reparar");
            case afino::NoticeAction::AddOutput: return maintenance(L"/saidas");
            case afino::NoticeAction::None: return;
        }
    }

    void listPresets() {
        tilesShown = listed;
        const auto list = find<controls::StackPanel>(L"Presets").Children();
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
                parts.GetAt(0).as<controls::PathIcon>().Data(previewOf(preset, 96));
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

    void askName(bool renaming, const std::string& now) {
        const auto dialog = fromTemplate<controls::ContentDialog>(root, L"NameDialog");
        const auto parts = dialog.Content().as<controls::StackPanel>().Children();
        const auto box = parts.GetAt(0).as<controls::TextBox>();
        const auto advice = parts.GetAt(1).as<controls::TextBlock>();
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
            if (renaming) {
                if (picked == now) picked = name;
                ask({afino::WindowRequest::Kind::Rename, now, false, {}, name});
            }
            else ask({afino::WindowRequest::Kind::Save, name});
        });
        show(dialog);
    }

    void askRemove(const std::string& name) {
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
        find<controls::ItemsRepeater>(L"Dials").ItemsSource(items);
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
            if (const auto devicesText = receivedText(b, kDevicesText)) {
                arrivedDevices = *devicesText;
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
            }
            devices = afino::parseDevices(arrivedDevices);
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

    // the other programs are one folder above
    static wstring appFolder() {
        const wstring own = ownFolder();
        return own.substr(0, own.find_last_of(L'\\'));
    }
    static wstring maintenancePath() { return appFolder() + L"\\manutencao.exe"; }

    // it asks for permission by itself, and closes this window when it needs to
    void maintenance(const wchar_t* what) { ShellExecuteW(handle, nullptr, maintenancePath().c_str(), what, nullptr, SW_SHOWNORMAL); }

    void openTray() {
        const wstring folder = appFolder();
        ShellExecuteW(handle, nullptr, (folder + L"\\afino.exe").c_str(), L"/bandeja", folder.c_str(), SW_SHOWNORMAL);
    }

    void tick() {
        if (g_check && ++ticks > (link == afino::TrayLink::Connected ? kSlowCheckTicks : kCheckTicks)) { g_exit = kFailed; Exit(); return; }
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
        onSwitch.IsEnabled(connected);
        onSwitch.IsOn(connected && status.on);
        root.FindName(L"StateText").as<controls::TextBlock>().Text(!connected ? L"Fechado" : status.on ? L"Ligado" : L"Desligado");
        const bool onlyHere = connected && !status.on && status.everywhere;
        const bool keys = connected && status.shortcut != Shortcut::None && status.shortcutWorks;
        const auto keysText = root.FindName(L"ShortcutText").as<controls::TextBlock>();
        keysText.Text(onlyHere ? L"Só nesta saída" : keys ? shortcutInfo(status.shortcut).text : L"");
        keysText.Visibility(onlyHere || keys ? mux::Visibility::Visible : mux::Visibility::Collapsed);
        if (screen == Screen::Equalizer) drawEqualizer();
        if (screen == Screen::Presets) drawLibrary();
        if (screen == Screen::Devices) { listDevices(); drawDevices(); }
        if (screen == Screen::Settings) drawSettings();
        const auto notice = root.FindName(L"Notice").as<controls::InfoBar>();
        const std::string text = afino::windowNotice(link, status);
        notice.Message(wide(text));
        notice.IsOpen(!text.empty());
        notice.Visibility(text.empty() ? mux::Visibility::Collapsed : mux::Visibility::Visible);  // closed, it would still keep its margin
        const auto way = afino::noticeAction(link, status);
        const auto button = root.FindName(L"NoticeButton").as<controls::Button>();
        button.Content(winrt::box_value(way == afino::NoticeAction::Repair ? L"Reparar" : way == afino::NoticeAction::AddOutput ? L"Adicionar" : L"Abrir o Afino"));
        button.Visibility(way == afino::NoticeAction::None ? mux::Visibility::Collapsed : mux::Visibility::Visible);
        drawing = false;
    }

    void drawEqualizer() {
        if (tilesShown != listed) listPresets();
        const bool connected = link == afino::TrayLink::Connected;
        for (const auto& [name, row] : rows) {
            row.IsEnabled(connected && status.ready);
            row.IsChecked(connected && status.ready && name == status.preset);
        }
        find<controls::TextBlock>(L"OutputName").Text(connected && !status.output.empty() ? wide(status.output) : L"Equalizador");
        for (const auto& d : dials) d.slider.IsEnabled(connected && status.ready && (d.what != &afino::Mix::strength || afino::strengthMatters(status, presets)));
        compare.IsEnabled(connected && status.ready && status.on);
        drawDials();
        drawCurve();
        drawSave();
    }

    void drawSettings() {
        const bool connected = link == afino::TrayLink::Connected;
        startUp.IsEnabled(connected);
        startUp.IsOn(connected && status.startUp);
        shortcut.IsEnabled(connected);
        shortcut.SelectedIndex(connected ? static_cast<int>(status.shortcut) : -1);
        shortcutHelp.Text(wide(afino::shortcutAdvice(status)));
    }

    void drawSave() {
        const bool connected = link == afino::TrayLink::Connected;
        find<controls::Button>(L"SavePreset").IsEnabled(connected && afino::canSave(status, presets));
        const auto own = connected && status.ready && library.find(status.preset) ? mux::Visibility::Visible : mux::Visibility::Collapsed;
        find<mux::UIElement>(L"RenamePreset").Visibility(own);
        find<mux::UIElement>(L"RemovePreset").Visibility(own);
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
        const afino::TrayStatus now = link == afino::TrayLink::Connected ? status : afino::TrayStatus{};
        const afino::Settings heard = afino::heardNow(now, presets);
        find<controls::TextBlock>(L"Phrase").Text(wide(afino::soundPhrase(now, heard)));
        plot(heard, L"CurveArea", L"CurveLine", L"CurveFill");
    }

    void plot(const afino::Settings& heard, const wchar_t* areaName, const wchar_t* lineName, const wchar_t* fillName) {
        constexpr int kPoints = 160;
        constexpr double kRange = 14, kEdge = 6;
        const auto area = find<mux::FrameworkElement>(areaName);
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
        find<mux::Shapes::Polyline>(lineName).Points(line);
        find<mux::Shapes::Polygon>(fillName).Points(fill);
    }

    // does what a person would in each screen, and only leaves well once the tray confirms it all
    void check() {
        const auto go = [this](const wchar_t* item) { menu.SelectedItem(root.FindName(item)); };
        if (!library.find("Teste & cia")) {
            if (status.preset != rows.back().first) rows.back().second.IsChecked(true);
            else if (status.mix.bass != 3) dials[0].slider.Value(3);
            else if (rows.back().second.IsChecked().Value() && dials[0].value.Text() == L"+3,0 dB") {
                // the dialogs cannot be shown here, but a mistake in their xaml would stop this
                fromTemplate<controls::ContentDialog>(root, L"NameDialog");
                fromTemplate<controls::ContentDialog>(root, L"RemoveDialog");
                touched = 0;
                ask({afino::WindowRequest::Kind::Save, "Teste & cia"});
            }
        } else if (screen == Screen::Equalizer) {
            // the presets of the person come right after the flat one
            if (status.preset != "Teste & cia" || rows[1].first != status.preset || !rows[1].second.IsChecked().Value() || dials[0].slider.Value() != 0) return;
            go(L"SettingsItem");
            if (screen == Screen::Settings) startUp.IsOn(true);
        } else if (screen == Screen::Settings) {
            if (!status.startUp || !startUp.IsOn()) return;
            if (status.shortcut != Shortcut::None) return shortcut.SelectedIndex(static_cast<int>(Shortcut::None));
            go(L"DevicesItem");
            if (deviceRows.size() == 2) deviceRows[1].on.IsOn(false);
        } else if (screen == Screen::Devices) {
            if (devices[1].on || deviceRows[1].on.IsOn()) return;
            if (devices[1].preset != "Plano") return deviceRows[1].preset.SelectedIndex(0);
            go(L"PresetsItem");
            for (const auto& row : presetRows) if (row.name == "Jazz") row.list.SelectedIndex(row.place);
            if (picked == "Jazz") usePicked();
        } else if (status.preset == "Jazz" && !find<controls::Button>(L"UsePicked").IsEnabled()) Exit();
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
    if (FAILED(WindowsAppRuntime_EnsureIsLoaded())) return kFailed;
    mux::Application::Start([](auto&&) { winrt::make<App>(); });
    return g_exit;
}
