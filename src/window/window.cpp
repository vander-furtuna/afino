// the window: a separate program that ends when it closes, so its memory goes back to windows
#include "../application/band_editor.h"
#include "../application/devices.h"
#include "../application/preset_details.h"
#include "../application/preset_file.h"
#include "../application/preset_groups.h"
#include "../application/simple_mode.h"
#include "../application/ten_bands.h"
#include "../windows/preset_dialogs.h"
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
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.System.h>
#include <winrt/Windows.UI.Xaml.Interop.h>
#include <winrt/Microsoft.UI.Input.h>
#include <winrt/Microsoft.UI.Windowing.h>
#include <winrt/Microsoft.UI.Composition.h>
#include <winrt/Microsoft.UI.Composition.SystemBackdrops.h>
#include <winrt/Microsoft.UI.Xaml.h>
#include <winrt/Microsoft.UI.Xaml.Automation.h>
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Controls.Primitives.h>
#include <winrt/Microsoft.UI.Xaml.Input.h>
#include <winrt/Microsoft.UI.Xaml.Markup.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>
#include <winrt/Microsoft.UI.Xaml.Media.Imaging.h>
#include <winrt/Microsoft.UI.Xaml.Shapes.h>
#include <winrt/Microsoft.UI.Xaml.XamlTypeInfo.h>
#include <microsoft.ui.xaml.window.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

// linking to it makes windows load the runtime that is in this folder before the first class is asked for
STDAPI WindowsAppRuntime_EnsureIsLoaded();

namespace mux = winrt::Microsoft::UI::Xaml;
namespace controls = winrt::Microsoft::UI::Xaml::Controls;

namespace {

constexpr int kWidth = 1200, kHeight = 760;
constexpr int kFailed = 1;
constexpr UINT kShowMessage = WM_APP + 1, kStatusMessage = WM_APP + 2, kFileMessage = WM_APP + 3, kLevelsMessage = WM_APP + 4;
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

enum class Screen { Equalizer, Bands, Advanced, Presets, Devices, Settings };

struct App : mux::ApplicationT<App, mux::Markup::IXamlMetadataProvider> {
    mux::XamlTypeInfo::XamlControlsXamlMetaDataProvider types{nullptr};
    mux::Window window{nullptr};
    mux::DispatcherTimer timer{nullptr}, meterTimer{nullptr};
    mux::FrameworkElement root{nullptr};
    // each screen is made the first time it opens and then kept: making it again every time took more memory, not less
    mux::FrameworkElement page{nullptr};  // the one in use, where find looks
    mux::FrameworkElement pages[6] = {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
    std::string tilesShown = "?", libraryShown = "?", boxShown[3] = {"?", "?", "?"};  // the presets that each screen was made from
    Screen screen = Screen::Equalizer;
    controls::ToggleSwitch onSwitch{nullptr};
    controls::NavigationView menu{nullptr};
    controls::ToggleSwitch startUp{nullptr};
    controls::ComboBox shortcut{nullptr};
    controls::TextBlock shortcutHelp{nullptr};
    struct PresetRow { std::string name, origin; controls::ListView list; int place; controls::TextBlock note; };
    std::vector<PresetRow> presetRows;
    std::string picked;  // the preset that the details are about
    wstring chosenFile;  // written by the thread that asks, and read after its message
    bool savingFile = false;
    std::string exported;  // what goes in the file that the person is choosing
    std::string awaited;  // a copy that was asked for, to show as soon as it arrives
    struct DeviceRow { std::string id; controls::TextBlock state; controls::ComboBox preset; controls::ToggleSwitch on; };
    std::vector<afino::Device> devices;
    std::vector<DeviceRow> deviceRows;
    std::string deviceRowsShown;  // what the rows were made from, because making them again closes an open list
    std::vector<std::pair<std::string, controls::RadioButton>> rows;
    struct Dial { controls::Slider slider; controls::TextBlock value; float afino::Mix::*what; };
    std::vector<Dial> dials;
    // the mode with ten sliders
    struct TenSlider { controls::Slider slider; controls::TextBlock value; };
    std::vector<TenSlider> tenSliders;
    int tenMoved = -1;
    // the advanced mode
    Screen mode = Screen::Equalizer;  // the one that the equalizer opens in: the first three screens, in the order of the bar
    bool modePicked = false;
    afino::History history;
    struct BandRow { controls::CheckBox on; controls::TextBlock number, kind, hertz, gain, quality; };
    std::vector<BandRow> bandRows;
    int band = 0, grabbed = -1;  // the filter that is chosen, and the one that the pointer is moving
    double range = 12;
    afino::Meters meters;
    std::string arrivedLevels;
    ULONGLONG levelsAsked = 0, levelsSeen = 0;  // asked is zero when no answer is on its way
    struct Grid { winrt::Windows::Foundation::Size size{}; double range = 0; } grids[3];  // what the lines of each mode were made for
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
        // the window buttons follow the taller title bar
        window.AppWindow().TitleBar().PreferredHeightOption(winrt::Microsoft::UI::Windowing::TitleBarHeightOption::Tall);
        window.Closed([this](auto&&, auto&&) { hold(false); timer.Stop(); if (meterTimer) meterTimer.Stop(); DestroyWindow(receiver); });

        winrt::check_hresult(window.as<IWindowNative>()->get_WindowHandle(&handle));
        const int dpi = static_cast<int>(GetDpiForWindow(handle));
        window.AppWindow().Resize({MulDiv(kWidth, dpi, 96), MulDiv(kHeight, dpi, 96)});
        for (const auto [use, metric] : {std::pair{ICON_SMALL, SM_CXSMICON}, std::pair{ICON_BIG, SM_CXICON}}) {
            const int size = GetSystemMetricsForDpi(metric, dpi);
            const HANDLE icon = LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_AFINO), IMAGE_ICON, size, size, LR_SHARED);
            SendMessageW(handle, WM_SETICON, use, reinterpret_cast<LPARAM>(icon));
        }
        if (const auto picture = appIcon(MulDiv(28, dpi, 96))) root.FindName(L"AppIcon").as<controls::Image>().Source(picture);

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

    // the icon of the program as a picture, already in the size it has on the screen
    static mux::Media::Imaging::WriteableBitmap appIcon(int size) {
        const auto icon = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_AFINO), IMAGE_ICON, size, size, 0));
        ICONINFO parts{};
        if (!icon || !GetIconInfo(icon, &parts)) return nullptr;
        BITMAPINFO info{};
        info.bmiHeader = {sizeof info.bmiHeader, size, -size, 1, 32, BI_RGB};
        mux::Media::Imaging::WriteableBitmap picture(size, size);
        uint8_t* const pixels = picture.PixelBuffer().data();
        const HDC screenDc = GetDC(nullptr);
        const bool ok = GetDIBits(screenDc, parts.hbmColor, 0, size, pixels, &info, DIB_RGB_COLORS) == size;
        ReleaseDC(nullptr, screenDc);
        DeleteObject(parts.hbmColor);
        DeleteObject(parts.hbmMask);
        DestroyIcon(icon);
        if (!ok) return nullptr;
        // the xaml wants the colors already multiplied by the transparency
        for (uint8_t* p = pixels; p != pixels + size * size * 4; p += 4)
            for (int c = 0; c < 3; ++c) p[c] = static_cast<uint8_t>(p[c] * p[3] / 255);
        picture.Invalidate();
        return picture;
    }

    // ---- the menu and the settings
    void setUpMenu() {
        const auto title = root.FindName(L"TitleArea").as<controls::TitleBar>();
        menu = root.FindName(L"Menu").as<controls::NavigationView>();
        menu.SelectionChanged([this](auto&&, const controls::NavigationViewSelectionChangedEventArgs& e) {
            for (const auto [item, wanted] : {std::pair{L"EqualizerItem", mode}, std::pair{L"PresetsItem", Screen::Presets}, std::pair{L"DevicesItem", Screen::Devices}, std::pair{L"SettingsItem", Screen::Settings}})
                if (e.SelectedItem() == root.FindName(item) && screen != wanted) { open(wanted); draw(); }
        });
        // in a narrow window the menu closes, and this button brings it back
        const auto icon = root.FindName(L"AppIcon").as<controls::Image>();
        menu.DisplayModeChanged([title, icon](auto&&, const controls::NavigationViewDisplayModeChangedEventArgs& e) {
            const bool narrow = e.DisplayMode() != controls::NavigationViewDisplayMode::Expanded;
            title.IsPaneToggleButtonVisible(narrow);
            // the title bar changes its own spaces with the button, and this keeps the icon at the same distance from the name
            icon.Margin(narrow ? mux::Thickness{0, 0, 6, 0} : mux::Thickness{12, 0, -6, 0});
        });
        title.PaneToggleRequested([this](auto&&, auto&&) { menu.IsPaneOpen(!menu.IsPaneOpen()); });
    }

    template <typename T>
    T find(const wchar_t* name) { return page.FindName(name).as<T>(); }

    void open(Screen wanted) {
        hold(false);
        if (screen == Screen::Advanced && page) { commitBoxes(); drop(); }
        screen = wanted;
        auto& made = pages[static_cast<int>(wanted)];
        const bool fresh = !made;
        const wchar_t* key[] = {L"EqualizerPage", L"BandsPage", L"AdvancedPage", L"PresetsPage", L"DevicesPage", L"SettingsPage"};
        if (fresh) made = fromTemplate<mux::FrameworkElement>(root, key[static_cast<int>(wanted)]);
        page = made;
        if (fresh && wanted == Screen::Equalizer) setUpEqualizer();
        if (fresh && wanted == Screen::Bands) setUpBands();
        if (fresh && wanted == Screen::Advanced) setUpAdvanced();
        if (fresh && wanted == Screen::Presets) setUpLibrary();
        if (fresh && wanted == Screen::Devices) setUpTool(find<controls::Button>(L"PickOutputs"), L"/saidas");
        if (fresh && wanted == Screen::Settings) listSettings();
        root.FindName(L"Page").as<controls::Border>().Child(page);
        // the meters only cost something while they are on the screen
        if (!meterTimer) return;
        if (wanted == Screen::Advanced) meterTimer.Start();
        else meterTimer.Stop();
    }

    // the three modes have the same top
    void setUpTop(Screen mine) {
        const auto compare = find<controls::Button>(L"Compare");
        // being pressed covers mouse, touch and the space bar, and ends when the pointer leaves or the button is disabled
        compare.RegisterPropertyChangedCallback(controls::Primitives::ButtonBase::IsPressedProperty(), [this](const mux::DependencyObject& o, auto&&) { hold(o.as<controls::Button>().IsPressed()); });
        find<controls::Button>(L"SavePreset").Click([this](auto&&, auto&&) { commitBoxes(); askName(Naming::Save, library.find(status.preset) ? status.preset : ""); });
        const auto choices = find<controls::SelectorBar>(L"Mode");
        const uint32_t own = static_cast<uint32_t>(mine);
        choices.SelectionChanged([this, own](const controls::SelectorBar& bar, auto&&) {
            const auto mineItem = bar.Items().GetAt(own);
            if (!bar.SelectedItem() || bar.SelectedItem() == mineItem) return;
            uint32_t chosen = own;
            bar.Items().IndexOf(bar.SelectedItem(), chosen);
            bar.SelectedItem(mineItem);  // this page is kept, and shows its own mode when it comes back
            mode = static_cast<Screen>(chosen);
            modePicked = true;
            open(mode);
            draw();
        });
        page.SizeChanged([this, mine](auto&&, const mux::SizeChangedEventArgs& e) { if (screen == mine) below(L"TopTools", e.NewSize().Width < kNarrow); });
        // the keyboard stays where it was
        choices.Loaded([this, own](const winrt::Windows::Foundation::IInspectable& bar, auto&&) {
            if (std::exchange(modePicked, false)) bar.as<controls::SelectorBar>().Items().GetAt(own).Focus(mux::FocusState::Programmatic);
        });
    }

    static constexpr double kNarrow = 760;
    // without room beside the first part of the line, the second goes under it
    void below(const wchar_t* name, bool narrow) {
        const auto part = find<mux::FrameworkElement>(name);
        controls::Grid::SetRow(part, narrow ? 1 : 0);
        controls::Grid::SetColumn(part, narrow ? 0 : 1);
    }

    void setUpEqualizer() {
        listDials();
        setUpTop(Screen::Equalizer);
        find<mux::FrameworkElement>(L"CurveArea").SizeChanged([this](auto&&, auto&&) { if (screen == Screen::Equalizer) drawCurve(); });
        find<controls::Button>(L"RenamePreset").Click([this](auto&&, auto&&) { askName(Naming::Rename, status.preset); });
        find<controls::Button>(L"RemovePreset").Click([this](auto&&, auto&&) { askRemove(status.preset); });
    }

    // what the two modes that change filters have in common
    void setUpEditing() {
        find<controls::ComboBox>(L"PresetBox").SelectionChanged([this](const winrt::Windows::Foundation::IInspectable& box, auto&&) {
            const int chosen = box.as<controls::ComboBox>().SelectedIndex();
            if (drawing || chosen < 0 || chosen >= static_cast<int>(presets.size())) return;
            touched = 0;
            ask({afino::WindowRequest::Kind::Choose, presets[chosen].name});
        });
        find<controls::Button>(L"Undo").Click([this](auto&&, auto&&) { travel(false); });
        find<controls::Button>(L"Redo").Click([this](auto&&, auto&&) { travel(true); });
        find<controls::Button>(L"DropDraft").Click([this](auto&&, auto&&) { apply({status.preset, status.mix, std::nullopt, status.preGain}); });
    }
    void drawEditing() {
        const bool ready = canEdit();
        const auto box = find<controls::ComboBox>(L"PresetBox");
        if (auto& shown = boxShown[static_cast<int>(screen)]; shown != listed) {
            shown = listed;
            box.Items().Clear();
            for (const auto& p : presets) box.Items().Append(winrt::box_value(wide(p.name)));
        }
        const auto preset = std::find_if(presets.begin(), presets.end(), [&](const afino::Preset& p) { return p.name == status.preset; });
        box.SelectedIndex(ready && preset != presets.end() ? static_cast<int>(preset - presets.begin()) : -1);
        box.IsEnabled(ready);
        find<controls::Button>(L"Undo").IsEnabled(ready && history.canUndo(status.output, afino::editOf(status)));
        find<controls::Button>(L"Redo").IsEnabled(ready && history.canRedo());
        find<mux::UIElement>(L"DropDraft").Visibility(ready && status.draft ? mux::Visibility::Visible : mux::Visibility::Collapsed);
    }

    // ---- the mode with ten sliders
    void setUpBands() {
        setUpTop(Screen::Bands);
        setUpEditing();
        const auto line = find<controls::Grid>(L"Sliders");
        for (size_t i = 0; i < afino::kTen; ++i) {
            line.ColumnDefinitions().Append(controls::ColumnDefinition());
            const auto made = fromTemplate<controls::StackPanel>(root, L"BandSlider");
            const auto slider = made.Children().GetAt(1).as<controls::Slider>();
            made.Children().GetAt(2).as<controls::TextBlock>().Text(wide(afino::tenBands()[i].label));
            mux::Automation::AutomationProperties::SetName(slider, wide(afino::tenBands()[i].spoken));
            slider.ValueChanged([this, i](auto&&, const controls::Primitives::RangeBaseValueChangedEventArgs& e) { if (!drawing) moveTen(static_cast<int>(i), e.NewValue()); });
            controls::Grid::SetColumn(made, static_cast<int>(i));
            line.Children().Append(made);
            tenSliders.push_back({slider, made.Children().GetAt(0).as<controls::TextBlock>()});
        }
        find<controls::Button>(L"ZeroBands").Click([this](auto&&, auto&&) {
            look();
            auto ten = afino::tenOf(status, presets);
            ten.gain = {};
            apply(afino::withTen(status, ten, presets));
        });
        find<mux::FrameworkElement>(L"CurveArea").SizeChanged([this](auto&&, auto&&) { if (screen == Screen::Bands) drawScaledCurve({}); });
        page.SizeChanged([this](auto&&, const mux::SizeChangedEventArgs& e) { if (screen == Screen::Bands) below(L"EditTools", e.NewSize().Width < kNarrow); });
    }
    void moveTen(int slot, double value) {
        if (!canEdit()) return;
        if (std::exchange(tenMoved, slot) != slot) look();  // each band is a step of its own, even when they move one right after the other
        auto ten = afino::tenOf(status, presets);
        ten.gain[slot] = static_cast<float>(std::round(value * 10) / 10);
        apply(afino::withTen(status, ten, presets));
    }
    void drawBands() {
        drawEditing();
        const bool ready = canEdit();
        const afino::Ten ten = ready ? afino::tenOf(status, presets) : afino::Ten{};
        for (size_t i = 0; i < tenSliders.size(); ++i) {
            const auto& [slider, value] = tenSliders[i];
            slider.IsEnabled(ready && ten.fits);
            if (std::fabs(slider.Value() - ten.gain[i]) > 0.01) slider.Value(ten.gain[i]);
            const std::string text = afino::decibels(ten.gain[i]);
            value.Text(wide(text.substr(0, text.size() - 3)));  // ten times "dB" would be noise
        }
        find<controls::Button>(L"ZeroBands").IsEnabled(ready && ten.fits && ten.gain != afino::TenGains{});
        const std::string note = ready ? afino::tenNote(status, ten) : "";
        const auto under = find<controls::TextBlock>(L"TenNote");
        under.Text(wide(note));
        under.Visibility(note.empty() ? mux::Visibility::Collapsed : mux::Visibility::Visible);
        drawScaledCurve({});
    }

    // ---- the advanced mode: a list of filters, the chosen one beside it, and its points on the curve
    void setUpAdvanced() {
        setUpTop(Screen::Advanced);
        setUpEditing();
        const auto kinds = find<controls::ComboBox>(L"BandKind");
        for (int i = 0; i < static_cast<int>(afino::Kind::Count); ++i) kinds.Items().Append(winrt::box_value(wide(afino::kindName(static_cast<afino::Kind>(i)))));
        kinds.SelectionChanged([this, box = winrt::make_weak(kinds)](auto&&, auto&&) {
            const auto b = box.get();
            if (drawing || !b || b.SelectedIndex() < 0) return;
            commitBoxes();
            changeBand([&](afino::Band& one) { one.kind = static_cast<afino::Kind>(b.SelectedIndex()); });
        });
        find<controls::Button>(L"AddBand").Click([this](auto&&, auto&&) { commitBoxes(); addBand(afino::freeSpot(bandsShown()), 0); });
        find<controls::Button>(L"RemoveBand").Click([this](auto&&, auto&&) { removeBand(); });
        find<controls::Button>(L"ToneToBands").Click([this](auto&&, auto&&) {
            commitBoxes();
            if (const auto e = afino::toneAsBands(status, presets)) apply(*e);
        });
        for (const wchar_t* name : {L"BandHertz", L"BandGain", L"BandQuality", L"PreGain"}) setUpBox(find<controls::TextBox>(name));
        // it starts from the automatic value, so the sound only changes when the number does
        find<controls::ToggleSwitch>(L"AutoPreGain").Toggled([this](const winrt::Windows::Foundation::IInspectable& from, auto&&) {
            if (drawing) return;
            const bool automatic = from.as<controls::ToggleSwitch>().IsOn();
            commitBoxes();
            changePreGain(automatic ? std::nullopt : std::optional(afino::automaticPreGain(status, presets)));
        });
        if (!g_check) {
            meterTimer = mux::DispatcherTimer();
            meterTimer.Interval(std::chrono::milliseconds(66));
            meterTimer.Tick([this](auto&&, auto&&) { askLevels(); });
        }

        const auto list = find<controls::ListView>(L"Bands");
        list.SelectionChanged([this](const winrt::Windows::Foundation::IInspectable& from, auto&&) {
            const int chosen = from.as<controls::ListView>().SelectedIndex();
            if (drawing || chosen < 0) return;
            pickBand(chosen);
        });
        list.KeyDown([this](auto&&, const mux::Input::KeyRoutedEventArgs& e) {
            if (e.Key() != winrt::Windows::System::VirtualKey::Delete) return;
            e.Handled(true);
            removeBand();
        });

        const auto area = find<mux::FrameworkElement>(L"CurveArea");
        area.SizeChanged([this](auto&&, auto&&) { if (screen == Screen::Advanced) drawAdvancedCurve(); });
        area.PointerPressed([this](const winrt::Windows::Foundation::IInspectable& from, const mux::Input::PointerRoutedEventArgs& e) {
            const auto on = from.as<mux::UIElement>();
            const auto at = e.GetCurrentPoint(on);
            if (!at.Properties().IsLeftButtonPressed() || !grab(at.Position())) return;
            on.CapturePointer(e.Pointer());
            e.Handled(true);
        });
        area.PointerMoved([this](const winrt::Windows::Foundation::IInspectable& from, const mux::Input::PointerRoutedEventArgs& e) { if (grabbed >= 0) drag(e.GetCurrentPoint(from.as<mux::UIElement>()).Position()); });
        area.PointerReleased([this](const winrt::Windows::Foundation::IInspectable& from, const mux::Input::PointerRoutedEventArgs& e) { from.as<mux::UIElement>().ReleasePointerCapture(e.Pointer()); drop(); });
        area.PointerCaptureLost([this](auto&&, auto&&) { drop(); });
        // the wheel alone goes on moving the page
        area.PointerWheelChanged([this](const winrt::Windows::Foundation::IInspectable& from, const mux::Input::PointerRoutedEventArgs& e) {
            if ((e.KeyModifiers() & winrt::Windows::System::VirtualKeyModifiers::Control) == winrt::Windows::System::VirtualKeyModifiers::None) return;
            e.Handled(true);
            const auto at = e.GetCurrentPoint(from.as<mux::UIElement>());
            commitBoxes();
            if (grabbed < 0) if (const int found = pointAt(at.Position()); found >= 0) pickBand(found);
            changeBand([&](afino::Band& one) { one.q = afino::stepQuality(one.q, at.Properties().MouseWheelDelta() > 0 ? 1 : -1); });
        });
        area.DoubleTapped([this](const winrt::Windows::Foundation::IInspectable& from, const mux::Input::DoubleTappedRoutedEventArgs& e) {
            const auto at = e.GetPosition(from.as<mux::UIElement>());
            if (pointAt(at) < 0) addBand(hertzAt(at.X), decibelsAt(at.Y));
        });
        page.SizeChanged([this](auto&&, const mux::SizeChangedEventArgs& e) {
            if (screen != Screen::Advanced) return;
            const bool narrow = e.NewSize().Width < kNarrow;
            const auto details = find<mux::FrameworkElement>(L"Details");
            below(L"EditTools", narrow);
            below(L"Meters", narrow);
            const auto bars = find<mux::FrameworkElement>(L"Meters");
            controls::Grid::SetColumnSpan(bars, narrow ? 2 : 1);
            bars.Margin({0, narrow ? 12.0 : 0.0, 0, 0});
            controls::Grid::SetRow(details, narrow ? 0 : 1);
            controls::Grid::SetColumn(details, narrow ? 0 : 1);
            details.HorizontalAlignment(narrow ? mux::HorizontalAlignment::Left : mux::HorizontalAlignment::Stretch);
        });
    }

    bool canEdit() const { return link == afino::TrayLink::Connected && status.ready; }
    afino::Draft bandsShown() const { return afino::shownBands(status, presets); }

    // the screen follows at once, and the tray gets the whole list, so nothing depends on what it had
    void apply(const afino::Edit& now) {
        if (!canEdit()) return;
        touched = GetTickCount64();
        status.preset = now.preset;
        status.mix = now.mix;
        status.draft = now.draft;
        status.preGain = now.preGain;
        status.on = status.everywhere = true;
        afino::WindowRequest request{afino::WindowRequest::Kind::Edit, now.preset};
        request.mix = now.mix;
        request.draft = now.draft;
        request.preGain = now.preGain;
        ask(request);
        draw();
    }
    void applyBands(const afino::Draft& now) { apply(afino::edited(status, now, presets)); }

    void changePreGain(const std::optional<float>& now) {
        auto e = afino::editOf(status);
        if (afino::samePreGain(e.preGain, now)) return;
        e.preGain = now;
        apply(e);
    }

    // ---- the meters
    void askLevels() {
        const ULONGLONG now = GetTickCount64();
        if (!canEdit() || !IsWindowVisible(handle) || IsIconic(handle) || (levelsAsked && now - levelsAsked < 1000)) return;
        levelsAsked = now;
        // a tray that does not answer is noticed by whoever asks for something that matters
        sendText(tray, receiver, kRequestText, afino::formatRequest({afino::WindowRequest::Kind::Levels}));
    }
    void drawLevels() {
        levelsAsked = 0;
        const ULONGLONG now = GetTickCount64();
        const auto levels = afino::parseLevels(arrivedLevels);
        if (!levels || screen != Screen::Advanced) return;
        meters.see(*levels, static_cast<double>(now - std::exchange(levelsSeen, now)) / 1000);
        const double room = find<mux::FrameworkElement>(L"MeterRoom").ActualWidth();
        find<mux::FrameworkElement>(L"LeftMeter").Width(room * meters.left());
        find<mux::FrameworkElement>(L"RightMeter").Width(room * meters.right());
        const auto text = find<controls::TextBlock>(L"MeterText");
        const wstring said = wide(afino::metersText(meters, status.on && !status.comparing));
        if (text.Text() != said) text.Text(said);
    }

    template <typename F>
    void changeBand(F change) {
        auto now = bandsShown();
        if (band < 0 || band >= static_cast<int>(now.size())) return;
        const std::string before = afino::formatBand(now[band].band);
        change(now[band].band);
        if (afino::formatBand(now[band].band) != before) applyBands(now);
    }
    void addBand(float hz, float gain) {
        auto now = bandsShown();
        if (!canEdit() || now.size() >= afino::kUserBands) return;
        now.push_back({{afino::Kind::Bell, hz, gain, 1}});
        band = static_cast<int>(now.size()) - 1;
        applyBands(now);
    }
    void removeBand() {
        auto now = bandsShown();
        if (band < 0 || band >= static_cast<int>(now.size())) return;
        now.erase(now.begin() + band);
        applyBands(now);
    }
    // what was being typed belongs to the filter that was chosen
    void pickBand(int chosen) {
        if (chosen == band) return;
        commitBoxes();
        band = chosen;
        draw();
    }
    void travel(bool forward) {
        commitBoxes();
        look();
        if (const auto to = forward ? history.redo() : history.undo()) apply(*to);
    }
    // the history only sees what stayed, not every place a point went through
    bool look() { return canEdit() && grabbed < 0 && history.see(status.output, afino::editOf(status)); }

    // ---- the boxes hold what the person types until it is ready; the tag has what was there before
    void setUpBox(const controls::TextBox& box) {
        box.Tag(winrt::box_value(L""));
        box.LostFocus([this](auto&&, auto&&) { if (screen == Screen::Advanced) commitBoxes(); });
        box.PreviewKeyDown([this, own = winrt::make_weak(box)](auto&&, const mux::Input::KeyRoutedEventArgs& e) {
            const auto b = own.get();
            if (!b) return;
            using winrt::Windows::System::VirtualKey;
            if (e.Key() == VirtualKey::Enter) commitBoxes();
            else if (e.Key() == VirtualKey::Escape) b.Text(winrt::unbox_value<winrt::hstring>(b.Tag()));
            else if (e.Key() == VirtualKey::Up || e.Key() == VirtualKey::Down) {
                commitBoxes();
                const int way = e.Key() == VirtualKey::Up ? 1 : -1;
                const auto name = b.Name();
                if (name == L"PreGain") { if (status.preGain) changePreGain(afino::stepPreGain(*status.preGain, way)); e.Handled(true); return; }
                changeBand([&](afino::Band& one) {
                    if (name == L"BandHertz") one.hz = afino::stepHertz(one.hz, way);
                    else if (name == L"BandGain") one.gainDb = afino::stepDecibels(one.gainDb, way);
                    else one.q = afino::stepQuality(one.q, way);
                });
            } else return;
            e.Handled(true);
        });
    }
    void setBox(const wchar_t* name, const std::string& text, bool enabled) {
        const auto box = find<controls::TextBox>(name);
        box.IsEnabled(enabled);
        if (winrt::unbox_value<winrt::hstring>(box.Tag()) == wide(text)) return;
        box.Tag(winrt::box_value(wide(text)));
        box.Text(wide(text));
    }
    // a text that is not a number goes back to what it was
    void commitBoxes() {
        if (screen != Screen::Advanced) return;
        for (const wchar_t* name : {L"BandHertz", L"BandGain", L"BandQuality", L"PreGain"}) {
            const auto box = find<controls::TextBox>(name);
            const auto before = winrt::unbox_value<winrt::hstring>(box.Tag());
            if (box.Text() == before) continue;
            const std::string typed = winrt::to_string(box.Text());
            const std::wstring_view which = name;
            if (which == L"PreGain") {
                box.Text(before);
                if (const auto gain = afino::readPreGain(typed); gain && status.preGain) changePreGain(gain);
                continue;
            }
            const auto value = which == L"BandHertz" ? afino::readHertz(typed) : which == L"BandGain" ? afino::readDecibels(typed) : afino::readQuality(typed);
            box.Text(before);
            if (value) changeBand([&](afino::Band& one) { (which == L"BandHertz" ? one.hz : which == L"BandGain" ? one.gainDb : one.q) = *value; });
        }
    }

    // ---- the points
    static constexpr double kEdge = 6;  // the line does not touch the border
    double high() { return find<mux::FrameworkElement>(L"CurveArea").ActualHeight(); }
    double wideness() { return find<mux::FrameworkElement>(L"CurveArea").ActualWidth(); }
    float hertzAt(double x) { return afino::roundHertz(20 * std::pow(1000.0, std::clamp(x / (std::max)(1.0, wideness()), 0.0, 1.0))); }
    float decibelsAt(double y) {
        const double db = (high() / 2 - y) / (std::max)(1.0, high() / 2 - kEdge) * range;
        return static_cast<float>(std::round(std::clamp(db, -range, range) * 10) / 10);
    }
    winrt::Windows::Foundation::Point placeOf(const afino::Band& b) {
        const double db = afino::usesGain(b.kind) ? std::clamp<double>(b.gainDb, -range, range) : 0;
        return {static_cast<float>(wideness() * std::log10(b.hz / 20) / 3), static_cast<float>(high() / 2 - db / range * (high() / 2 - kEdge))};
    }
    int pointAt(const winrt::Windows::Foundation::Point& at) {
        const auto now = bandsShown();
        int best = -1;
        double nearest = 20;
        for (int i = 0; i < static_cast<int>(now.size()); ++i) {
            const auto p = placeOf(now[i].band);
            const double distance = std::hypot(p.X - at.X, p.Y - at.Y) - (i == band ? 2 : 0);  // one over the other: the chosen one first
            if (distance < nearest) { nearest = distance; best = i; }
        }
        return best;
    }
    bool grab(const winrt::Windows::Foundation::Point& at) {
        const int found = canEdit() ? pointAt(at) : -1;
        if (found < 0) return false;
        pickBand(found);
        look();
        grabbed = found;
        return true;
    }
    void drag(const winrt::Windows::Foundation::Point& at) {
        if (grabbed != band) return drop();
        changeBand([&](afino::Band& one) {
            one.hz = hertzAt(at.X);
            if (afino::usesGain(one.kind)) one.gainDb = decibelsAt(at.Y);
        });
    }
    void drop() {
        if (std::exchange(grabbed, -1) < 0) return;
        if (screen == Screen::Advanced) draw();
    }

    void listBands(size_t count) {
        const auto list = find<controls::ListView>(L"Bands");
        const auto points = find<controls::Canvas>(L"Points").Children();
        list.Items().Clear();
        points.Clear();
        bandRows.clear();
        for (size_t i = 0; i < count; ++i) {
            const auto line = fromTemplate<controls::Grid>(root, L"BandRow");
            const auto part = [&](uint32_t n) { return line.Children().GetAt(n).as<controls::TextBlock>(); };
            const auto on = line.Children().GetAt(0).as<controls::CheckBox>();
            const wstring number = std::to_wstring(i + 1);
            on.Click([this, i, own = winrt::make_weak(on)](auto&&, auto&&) {
                const auto box = own.get();
                auto now = bandsShown();
                if (!box || i >= now.size()) return;
                commitBoxes();
                now = bandsShown();
                band = static_cast<int>(i);
                now[i].on = box.IsChecked().Value();
                applyBands(now);
            });
            mux::Automation::AutomationProperties::SetName(on, L"Filtro " + number);
            part(1).Text(number);
            const controls::ListViewItem item;
            item.HorizontalContentAlignment(mux::HorizontalAlignment::Stretch);
            item.Content(line);
            list.Items().Append(item);
            bandRows.push_back({on, part(1), part(2), part(3), part(4), part(5)});
            const auto point = fromTemplate<controls::Grid>(root, L"BandPoint");
            for (const uint32_t n : {2u, 3u}) point.Children().GetAt(n).as<controls::TextBlock>().Text(number);
            points.Append(point);
        }
    }

    void drawAdvanced() {
        const bool ready = canEdit();
        const auto now = bandsShown();
        const int count = static_cast<int>(now.size());
        if (bandRows.size() != now.size()) listBands(now.size());
        band = std::clamp(band, 0, (std::max)(0, count - 1));

        drawEditing();
        find<controls::Button>(L"AddBand").IsEnabled(ready && now.size() < afino::kUserBands);

        const auto automatic = find<controls::ToggleSwitch>(L"AutoPreGain");
        automatic.IsEnabled(ready);
        automatic.IsOn(!ready || !status.preGain);
        setBox(L"PreGain", ready ? afino::decibels(status.preGain.value_or(afino::automaticPreGain(status, presets))) : "", ready && status.preGain);
        const std::string advice = ready ? afino::preGainAdvice(status, presets) : "";
        const auto under = find<controls::TextBlock>(L"PreGainAdvice");
        under.Text(wide(advice));
        under.Visibility(advice.empty() ? mux::Visibility::Collapsed : mux::Visibility::Visible);
        if (!ready) {
            meters = {};
            find<mux::FrameworkElement>(L"LeftMeter").Width(0);
            find<mux::FrameworkElement>(L"RightMeter").Width(0);
            find<controls::TextBlock>(L"MeterText").Text(L"");
        }

        const auto list = find<controls::ListView>(L"Bands");
        list.IsEnabled(ready);
        for (int i = 0; i < count; ++i) {
            const auto& [b, on] = now[i];
            const auto& row = bandRows[i];
            const wstring kind = wide(afino::kindName(b.kind)), hz = wide(afino::hertz(b.hz)), gain = afino::usesGain(b.kind) ? wide(afino::decibels(b.gainDb)) : L"";
            row.on.IsChecked(on);
            row.kind.Text(kind);
            row.hertz.Text(hz);
            row.gain.Text(gain);
            row.quality.Text(wide(afino::quality(b.q)));
            for (const auto& text : {row.number, row.kind, row.hertz, row.gain, row.quality}) text.Opacity(on ? 1 : 0.5);
            mux::Automation::AutomationProperties::SetName(list.Items().GetAt(i).as<controls::ListViewItem>(),
                L"Filtro " + std::to_wstring(i + 1) + L", " + kind + L", " + hz + (gain.empty() ? L"" : L", " + gain) + (on ? L"" : L", desligado"));
        }
        list.SelectedIndex(count ? band : -1);
        const auto seen = [](bool yes) { return yes ? mux::Visibility::Visible : mux::Visibility::Collapsed; };
        find<mux::UIElement>(L"BandHeaders").Visibility(seen(count));
        find<mux::UIElement>(L"NoBands").Visibility(seen(!count && ready));
        find<mux::UIElement>(L"Details").Visibility(seen(count));
        if (count) {
            const afino::Band& b = now[band].band;
            find<controls::TextBlock>(L"BandTitle").Text(L"Filtro " + std::to_wstring(band + 1));
            const auto kinds = find<controls::ComboBox>(L"BandKind");
            kinds.SelectedIndex(static_cast<int>(b.kind));
            kinds.IsEnabled(ready);
            setBox(L"BandHertz", afino::hertz(b.hz), ready);
            setBox(L"BandGain", afino::usesGain(b.kind) ? afino::decibels(b.gainDb) : "", ready && afino::usesGain(b.kind));
            setBox(L"BandQuality", afino::quality(b.q), ready);
            find<controls::Button>(L"RemoveBand").IsEnabled(ready);
        }
        const std::string tone = ready ? afino::toneNote(status.mix) : "";
        find<mux::UIElement>(L"ToneArea").Visibility(seen(!tone.empty()));
        find<controls::TextBlock>(L"ToneText").Text(wide(tone));
        if (!tone.empty()) find<controls::Button>(L"ToneToBands").IsEnabled(afino::toneAsBands(status, presets).has_value());
        drawAdvancedCurve();
    }

    // the curve with numbers beside it
    void drawScaledCurve(const afino::Draft& now) {
        const afino::TrayStatus shown = canEdit() ? status : afino::TrayStatus{};
        const afino::Settings heard = afino::heardNow(shown, presets);
        // while a point moves, the scale stays, or it would run away from the pointer
        if (grabbed < 0) {
            double highest = 0;
            for (int i = 0; i <= 160; ++i) highest = (std::max)(highest, std::fabs(afino::curveDb(heard.bands, heard.count, 20 * std::pow(1000.0, i / 160.0))));
            range = afino::curveRange(now, highest);
        }
        find<controls::TextBlock>(L"Phrase").Text(wide(afino::soundPhrase(shown, heard, screen == Screen::Advanced)));
        plot(heard, L"CurveArea", L"CurveLine", L"CurveFill", range);
        if (wideness() > 0 && high() > 2 * kEdge) drawGrid();
    }

    void drawAdvancedCurve() {
        const auto now = bandsShown();
        drawScaledCurve(now);
        const auto points = find<controls::Canvas>(L"Points").Children();
        const auto one = find<mux::Shapes::Polyline>(L"OneLine");
        const bool room = wideness() > 0 && high() > 2 * kEdge;
        const bool alone = room && band < static_cast<int>(now.size());
        one.Visibility(alone ? mux::Visibility::Visible : mux::Visibility::Collapsed);
        if (alone) one.Points(lineOf(&now[band].band, 1, wideness(), high(), range));
        if (!room) return;
        for (uint32_t i = 0; i < points.Size() && i < now.size(); ++i) {
            const auto point = points.GetAt(i).as<controls::Grid>();
            const auto at = placeOf(now[i].band);
            controls::Canvas::SetLeft(point, at.X - 12);
            controls::Canvas::SetTop(point, at.Y - 12);
            const bool chosen = static_cast<int>(i) == band;
            controls::Canvas::SetZIndex(point, chosen);
            point.Opacity(now[i].on ? 1 : 0.5);
            for (uint32_t n = 0; n < 4; ++n) point.Children().GetAt(n).Visibility((n % 2 == 1) == chosen ? mux::Visibility::Visible : mux::Visibility::Collapsed);
        }
    }

    void drawGrid() {
        const winrt::Windows::Foundation::Size size{static_cast<float>(wideness()), static_cast<float>(high())};
        auto& made = grids[static_cast<int>(screen)];
        if (size == made.size && range == made.range) return;
        made = {size, range};
        const auto into = find<controls::Canvas>(L"CurveGrid").Children();
        into.Clear();
        const auto add = [&](double x, double y, double w, double h, const wstring& text, double textX, double textY) {
            const auto line = fromTemplate<controls::Border>(root, L"GridLine");
            line.Width(w);
            line.Height(h);
            controls::Canvas::SetLeft(line, x);
            controls::Canvas::SetTop(line, y);
            into.Append(line);
            const auto label = fromTemplate<controls::TextBlock>(root, L"GridText");
            label.Text(text);
            controls::Canvas::SetLeft(label, textX);
            controls::Canvas::SetTop(label, textY);
            into.Append(label);
        };
        for (const auto [hz, text] : {std::pair{50, L"50"}, std::pair{100, L"100"}, std::pair{200, L"200"}, std::pair{500, L"500"}, std::pair{1000, L"1k"}, std::pair{2000, L"2k"}, std::pair{5000, L"5k"}, std::pair{10000, L"10k"}}) {
            const double x = size.Width * std::log10(hz / 20.0) / 3;
            add(x, 0, 1, size.Height, text, x + 4, size.Height - 20);
        }
        for (const double part : {0.5, 0.0, -0.5}) {
            const double y = size.Height / 2 - part * (size.Height / 2 - kEdge);
            add(0, y, size.Width, 1, wide(part == 0 ? "0" : afino::shortNumber(std::fabs(part * range), 0).insert(0, part > 0 ? "+" : "−")) + L" dB", 6, y - 17);
        }
    }

    // ---- the presets page
    void setUpLibrary() {
        find<controls::SelectorBar>(L"Filter").SelectionChanged([this](auto&&, auto&&) { if (screen == Screen::Presets) { listLibrary(); draw(); } });
        find<controls::Button>(L"NewPreset").Click([this](auto&&, auto&&) { startPreset(); });
        find<controls::Button>(L"DuplicatePicked").Click([this](auto&&, auto&&) { askName(Naming::Duplicate, picked); });
        find<controls::Button>(L"ImportPreset").Click([this](auto&&, auto&&) { askFile(false, L""); });
        find<controls::Button>(L"ExportPicked").Click([this](auto&&, auto&&) {
            const afino::Preset* preset = afino::presetNamed(picked, presets);
            if (!preset) return;
            exported = afino::presetText(*preset);
            askFile(true, wide(afino::fileNameFor(preset->name)));
        });
        find<controls::Button>(L"UsePicked").Click([this](auto&&, auto&&) { usePicked(); });
        find<controls::Button>(L"RenamePicked").Click([this](auto&&, auto&&) { askName(Naming::Rename, picked); });
        find<controls::Button>(L"RemovePicked").Click([this](auto&&, auto&&) { askRemove(picked); });
        find<mux::FrameworkElement>(L"PickedArea").SizeChanged([this](auto&&, auto&&) { if (screen == Screen::Presets) drawPicked(); });
        // without room for both, the details go above the list
        page.SizeChanged([this](auto&&, const mux::SizeChangedEventArgs& e) {
            if (screen != Screen::Presets) return;
            const bool narrow = e.NewSize().Width < kNarrow;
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
        const auto filter = find<controls::SelectorBar>(L"Filter");
        const auto chosen = filter.SelectedItem();
        uint32_t which = 0;
        if (chosen) filter.Items().IndexOf(chosen, which);
        const afino::PresetKind kinds[] = {afino::PresetKind::Flat, afino::PresetKind::Own, afino::PresetKind::Quick, afino::PresetKind::Traditional, afino::PresetKind::Professional};
        const auto known = [&](const std::string& name) { return std::any_of(presets.begin(), presets.end(), [&](const auto& p) { return p.name == name; }); };
        const bool copied = known(awaited);
        if (copied) {
            picked = std::exchange(awaited, "");
            if (which && kinds[which] != afino::PresetKind::Own) filter.SelectedItem(filter.Items().GetAt(which = 1));
        }
        into.Clear();
        presetRows.clear();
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
                if (copied && preset.name == picked) item.Loaded([](const winrt::Windows::Foundation::IInspectable& made, auto&&) { made.as<controls::ListViewItem>().Focus(mux::FocusState::Programmatic); });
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
            none.Text(L"Você ainda não tem nenhum preset. Clique em “Novo preset” ou duplique um dos presets do Afino.");
            into.Append(none);
        }
    }

    void drawLibrary() {
        if (libraryShown != listed) listLibrary();
        const bool connected = link == afino::TrayLink::Connected;
        for (const auto& row : presetRows) {
            const wstring note = connected && status.ready && row.name == status.preset ? status.draft ? L"Em uso, com alterações" : L"Em uso" : wide(row.origin);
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
        const bool flat = preset->bands.empty();
        find<controls::Button>(L"NewPreset").IsEnabled(ready);
        find<controls::Button>(L"DuplicatePicked").IsEnabled(link == afino::TrayLink::Connected);
        find<controls::Button>(L"ImportPreset").IsEnabled(link == afino::TrayLink::Connected);
        find<mux::UIElement>(L"CopyTools").Visibility(flat ? mux::Visibility::Collapsed : mux::Visibility::Visible);
        const auto hint = find<controls::TextBlock>(L"FactoryHint");
        const bool left = ready && status.draft && picked == status.preset && !flat;
        hint.Visibility(own && !left ? mux::Visibility::Collapsed : mux::Visibility::Visible);
        hint.Text(left ? L"“Duplicar” e “Exportar” usam o preset como está salvo, sem as alterações de agora." : flat ? L"Para montar um som do zero, clique em “Novo preset”." : L"Os presets do Afino não mudam. Duplique para ter um que você possa mudar.");
        plot(afino::build(preset->bands, {}), L"PickedArea", L"PickedLine", L"PickedFill");
    }

    void usePicked() {
        touched = 0;
        if (picked == status.preset) ask({afino::WindowRequest::Kind::Switch, "", true});
        else ask({afino::WindowRequest::Kind::Choose, picked});
    }

    // it starts from the original sound, in the mode with ten sliders, and gets its name when it is saved
    void startPreset() {
        touched = 0;
        ask({afino::WindowRequest::Kind::Choose, presets[0].name});
        mode = Screen::Bands;
        menu.SelectedItem(root.FindName(L"EqualizerItem"));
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
        const auto uninstall = tool(L"Desinstalar", L"Desinstalar o Afino", L"/desinstalar");
        uninstall.Style(root.Resources().Lookup(winrt::box_value(L"DestructiveButton")).as<mux::Style>());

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
        card(L"\uE74D", L"Desinstalar", L"Remove o Afino e devolve o som original. Você escolhe se guarda os presets.", uninstall);

        group(L"Sobre");
        card(L"\uE946", L"Afino " + wide(AFINO_VERSION_TEXT), L"Versão beta: pode ter falhas. Código aberto, com a licença Apache 2.0. Os presets tradicionais usam ganhos do Android Open Source Project. A janela usa partes do Windows App SDK, da Microsoft.", nullptr);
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

    void tell(const wchar_t* title, const wchar_t* text) {
        const auto dialog = fromTemplate<controls::ContentDialog>(root, L"TellDialog");
        dialog.Title(winrt::box_value(title));
        dialog.Content().as<controls::TextBlock>().Text(text);
        show(dialog);
    }

    // the dialog of windows waits in its own thread, so this one keeps drawing and hearing the tray
    void askFile(bool saving, const wstring& name) {
        if (std::exchange(asking, true)) return;
        chosenFile.clear();
        savingFile = saving;
        std::thread([this, name] {
            chosenFile = askPresetFile(handle, savingFile, name).value_or(L"");
            PostMessageW(receiver, kFileMessage, 0, 0);
        }).detach();
    }
    void fileChosen() {
        asking = false;
        const wstring path = std::exchange(chosenFile, L"");
        if (path.empty()) return;
        if (savingFile) {
            if (!writeText(path, exported)) tell(L"Não consegui exportar", L"O arquivo não pôde ser gravado. Confira o espaço livre e a permissão da pasta, e tente de novo.");
            return;
        }
        const auto text = readPresetFile(path);
        if (!text) return tell(L"Não consegui importar", L"O arquivo não pôde ser lido, ou é grande demais para ser um preset.");
        const auto file = afino::readPreset(*text, winrt::to_string(stemOf(path)));
        if (file.bands.empty()) return tell(L"Nenhum filtro neste arquivo", L"O Afino importa filtros paramétricos em texto, como o arquivo “ParametricEQ” do AutoEq e os ajustes do Equalizer APO.");
        askName(Naming::Import, library.freeName(file.name), file);
    }

    enum class Naming { Save, Rename, Duplicate, Import };
    void askName(Naming why, const std::string& now, const afino::PresetFile& file = {}) {
        const bool renaming = why == Naming::Rename, copying = why == Naming::Duplicate, importing = why == Naming::Import;
        const auto dialog = fromTemplate<controls::ContentDialog>(root, L"NameDialog");
        const auto parts = dialog.Content().as<controls::StackPanel>().Children();
        const auto box = parts.GetAt(0).as<controls::TextBox>();
        const auto advice = parts.GetAt(1).as<controls::TextBlock>();
        dialog.Title(winrt::box_value(renaming ? L"Renomear preset" : copying ? L"Duplicar “" + wide(now) + L"”" : importing ? L"Importar preset" : L"Salvar como preset"));
        const auto look = [this, renaming, copying, importing, now, file, dialog = winrt::make_weak(dialog), box = winrt::make_weak(box), advice] {
            const auto d = dialog.get();
            const auto b = box.get();
            if (!d || !b) return;
            const auto problem = library.problem(winrt::to_string(b.Text()), renaming ? now : "");
            d.IsPrimaryButtonEnabled(afino::nameWorks(problem, renaming || copying || importing));
            d.PrimaryButtonText(renaming ? L"Renomear" : copying ? L"Duplicar" : importing ? L"Importar" : problem == afino::NameProblem::Taken ? L"Substituir" : L"Salvar");
            const std::string text = afino::nameAdvice(problem, renaming || copying || importing);
            if (importing && text.empty()) return advice.Text(wide(afino::importAdvice(file)));
            if (copying && text.empty()) return advice.Text(now == status.preset && status.draft ? L"Copia o preset como está salvo, sem as alterações de agora." : L"Cria um preset seu com o mesmo ajuste. O som não muda.");
            const bool left = status.draft && afino::playing(*status.draft).size() < status.draft->size();
            advice.Text(wide(text.empty() && !renaming ? "Guarda a curva que você está ouvindo, com o tom e a força." + std::string(left ? " Os filtros desmarcados ficam de fora." : "") : text));
        };
        box.Text(wide(copying ? library.copyName(now) : now));
        box.SelectAll();
        box.TextChanged([look](auto&&, auto&&) { look(); });
        look();
        dialog.PrimaryButtonClick([this, renaming, copying, importing, now, file, box = winrt::make_weak(box)](auto&&, auto&&) {
            const auto b = box.get();
            const std::string name = b ? afino::cleanName(winrt::to_string(b.Text())) : "";
            if (name.empty()) return;
            touched = 0;
            if (renaming) {
                if (picked == now) picked = name;
                ask({afino::WindowRequest::Kind::Rename, now, false, {}, name});
            }
            else if (copying) {
                awaited = name;
                ask({afino::WindowRequest::Kind::Duplicate, now, false, {}, name});
            }
            else if (importing) importPreset(name, file.bands);
            else ask({afino::WindowRequest::Kind::Save, name});
        });
        show(dialog);
    }

    void importPreset(const std::string& name, const std::vector<afino::Band>& bands) {
        awaited = name;
        afino::WindowRequest request{afino::WindowRequest::Kind::Import, name};
        request.draft.emplace();
        for (const auto& b : bands) request.draft->push_back({b});
        ask(request);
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
            if (const auto levelsText = receivedText(b, kLevelsText)) {
                arrivedLevels = *levelsText;
                PostMessageW(receiver, kLevelsMessage, 0, 0);
                return true;
            }
            const auto text = receivedText(b, kStatusText);
            if (!text) return false;
            arrived = *text;
            // the tray waits for this answer, and it can come in the middle of a click
            PostMessageW(receiver, kStatusMessage, 0, 0);
            return true;
        }
        if (message == kFileMessage) { fileChosen(); return true; }
        if (message == kLevelsMessage) { drawLevels(); return true; }
        if (message != kStatusMessage) return false;
        if (const auto fresh = afino::parseStatus(arrived)) {
            const auto mine = afino::editOf(status);
            status = *fresh;
            if (GetTickCount64() - touched < kSettled) {
                if (!afino::sameEdit(mine, afino::editOf(status))) late = true;
                status.preset = mine.preset;
                status.mix = mine.mix;
                status.draft = mine.draft;
                status.preGain = mine.preGain;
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
            if (GetTickCount64() - touched >= kSettled) {
                if (std::exchange(late, false)) ask({});
                else if (look()) draw();
            }
            return;
        }
        holding = false;
        const HWND now = FindWindowW(g_trayClass.c_str(), nullptr);
        if (link == afino::TrayLink::OtherVersion && now == tray) return;
        connect();
        draw();
    }

    void draw() {
        if (GetTickCount64() - touched >= kSettled || screen == Screen::Advanced) look();
        const bool wasDrawing = std::exchange(drawing, true);
        const bool connected = link == afino::TrayLink::Connected;
        onSwitch.IsEnabled(connected);
        onSwitch.IsOn(connected && status.on);
        root.FindName(L"StateText").as<controls::TextBlock>().Text(!connected ? L"Fechado" : status.on ? L"Ligado" : L"Desligado");
        const bool onlyHere = connected && !status.on && status.everywhere;
        const bool keys = connected && status.shortcut != Shortcut::None && status.shortcutWorks;
        const auto keysText = root.FindName(L"ShortcutText").as<controls::TextBlock>();
        keysText.Text(onlyHere ? L"Só nesta saída" : keys ? shortcutInfo(status.shortcut).text : L"");
        keysText.Visibility(onlyHere || keys ? mux::Visibility::Visible : mux::Visibility::Collapsed);
        if (screen <= Screen::Advanced) drawTop();
        if (screen == Screen::Equalizer) drawEqualizer();
        if (screen == Screen::Bands) drawBands();
        if (screen == Screen::Advanced) drawAdvanced();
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
        drawing = wasDrawing;
    }

    void drawTop() {
        const bool connected = link == afino::TrayLink::Connected;
        find<controls::TextBlock>(L"OutputName").Text(connected && !status.output.empty() ? wide(status.output) : L"Equalizador");
        find<controls::Button>(L"Compare").IsEnabled(connected && status.ready && status.on);
        drawSave();
    }

    void drawEqualizer() {
        if (tilesShown != listed) listPresets();
        const bool connected = link == afino::TrayLink::Connected;
        for (const auto& [name, row] : rows) {
            row.IsEnabled(connected && status.ready);
            row.IsChecked(connected && status.ready && name == status.preset);
        }
        for (const auto& d : dials) d.slider.IsEnabled(connected && status.ready && (d.what != &afino::Mix::strength || afino::strengthMatters(status, presets)));
        drawDials();
        drawCurve();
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
        find<mux::UIElement>(L"EditedNote").Visibility(connected && status.ready && status.draft ? mux::Visibility::Visible : mux::Visibility::Collapsed);
        if (screen != Screen::Equalizer) return;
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

    static mux::Media::PointCollection lineOf(const afino::Band* bands, size_t count, double wideness, double height, double scale) {
        constexpr int kPoints = 160;
        const mux::Media::PointCollection line;
        for (int i = 0; i <= kPoints; ++i) {
            const double db = std::clamp(afino::curveDb(bands, count, 20 * std::pow(1000.0, i / static_cast<double>(kPoints))), -scale, scale);
            line.Append({static_cast<float>(wideness * i / kPoints), static_cast<float>(height / 2 - db / scale * (height / 2 - kEdge))});
        }
        return line;
    }

    void plot(const afino::Settings& heard, const wchar_t* areaName, const wchar_t* lineName, const wchar_t* fillName, double scale = 14) {
        const auto area = find<mux::FrameworkElement>(areaName);
        const double length = area.ActualWidth(), height = area.ActualHeight();
        if (length <= 0 || height <= 2 * kEdge) return;
        const auto line = lineOf(heard.bands, heard.count, length, height, scale);
        const mux::Media::PointCollection fill;
        fill.Append({0, static_cast<float>(height / 2)});
        for (const auto& p : line) fill.Append(p);
        fill.Append({static_cast<float>(length), static_cast<float>(height / 2)});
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
                fromTemplate<controls::ContentDialog>(root, L"TellDialog");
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
        } else if (screen == Screen::Presets) {
            if (picked == "Importado") return startPreset();
            if (picked == "Jazz (cópia)" && awaited.empty()) return importPreset("Importado", {{afino::Kind::Bell, 3200, -2.5f, 2}});
            if (status.preset != "Jazz" || find<controls::Button>(L"UsePicked").IsEnabled() || !awaited.empty()) return;
            awaited = library.copyName("Jazz");
            ask({afino::WindowRequest::Kind::Duplicate, "Jazz", false, {}, awaited});
        }
        if (screen == Screen::Bands) {
            // one slider moves, everything goes back, and then the next mode
            if (status.preset != "Jazz") {
                if (status.preset == "Plano") ask({afino::WindowRequest::Kind::Choose, "Jazz"});
            } else if (status.draft) {
                if (status.draft->size() == afino::kTen && tenSliders[5].value.Text() == L"+3,0") travel(false);
            } else if (!history.canRedo()) tenSliders[5].slider.Value(3);
            else if (tenSliders[5].slider.Value() < 0) {
                const auto choices = find<controls::SelectorBar>(L"Mode");
                choices.SelectedItem(choices.Items().GetAt(2));
            }
            touched = 0;
        }
        if (screen == Screen::Advanced) {
            // one change for each answer: a new filter, its gain typed by hand, and then undone
            const auto gain = find<controls::TextBox>(L"BandGain");
            const auto volume = find<controls::TextBox>(L"PreGain");
            if (!status.draft) addBand(1000, 0);
            else if (status.preGain) {
                // the last step: the volume by hand, which was where the automatic one left it, is typed
                if (*status.preGain != -3) {
                    volume.Text(L"-3");
                    commitBoxes();
                } else if (volume.Text() == L"−3,0 dB") Exit();
            }
            else if (status.draft->size() == 6 && bandRows.size() == 6 && band == 5 && !history.canRedo()) {
                if (status.draft->back().band.gainDb == 0) {
                    gain.Text(L"-2,5");
                    commitBoxes();
                } else if (gain.Text() == L"−2,5 dB") travel(false);
            } else if (status.draft->size() == 6 && status.draft->back().band.gainDb == 0 && gain.Text() == L"0,0 dB") find<controls::ToggleSwitch>(L"AutoPreGain").IsOn(false);
            touched = 0;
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
    if (FAILED(WindowsAppRuntime_EnsureIsLoaded())) return kFailed;
    mux::Application::Start([](auto&&) { winrt::make<App>(); });
    return g_exit;
}
