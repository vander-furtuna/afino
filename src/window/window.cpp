// the window: a separate program that ends when it closes, so its memory goes back to windows
#include "../application/preset_groups.h"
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
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Markup.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>
#include <winrt/Microsoft.UI.Xaml.XamlTypeInfo.h>
#include <microsoft.ui.xaml.window.h>
#include <MddBootstrap.h>
#include <string>
#include <string_view>
#include <utility>

namespace mux = winrt::Microsoft::UI::Xaml;
namespace controls = winrt::Microsoft::UI::Xaml::Controls;

namespace {

constexpr int kWidth = 1200, kHeight = 760;
constexpr int kFailed = 1, kNoRuntime = 77;

bool g_check = false;  // build the screen and leave, without showing it: used by the tests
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

void showPresets(const mux::FrameworkElement& root) {
    const auto page = root.FindName(L"Page").as<controls::StackPanel>().Children();
    for (const auto& group : afino::presetGroups()) {
        const auto title = fromTemplate<controls::TextBlock>(root, L"GroupTitle");
        title.Text(wide(group.name));
        page.Append(title);
        for (const size_t i : group.presets) {
            const auto& preset = afino::factoryPresets()[i];
            const auto row = fromTemplate<controls::Grid>(root, L"PresetRow");
            row.Children().GetAt(0).as<controls::TextBlock>().Text(wide(preset.name));
            row.Children().GetAt(1).as<controls::TextBlock>().Text(wide(preset.use));
            page.Append(row);
        }
    }
}

struct App : mux::ApplicationT<App, mux::Markup::IXamlMetadataProvider> {
    mux::XamlTypeInfo::XamlControlsXamlMetaDataProvider types{nullptr};
    mux::Window window{nullptr};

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
            if (!g_check) MessageBoxW(nullptr, e.message().c_str(), L"O Afino não conseguiu abrir a janela", MB_ICONERROR);
            Exit();
            return;
        }
        if (g_check) Exit();
    }

    void open() {
        Resources().MergedDictionaries().Append(controls::XamlControlsResources());
        window = mux::Window();
        window.Title(L"Afino");
        window.SystemBackdrop(mux::Media::MicaBackdrop());
        const auto root = mux::Markup::XamlReader::Load(screenText()).as<mux::FrameworkElement>();
        showPresets(root);
        window.Content(root);
        window.ExtendsContentIntoTitleBar(true);
        window.SetTitleBar(root.FindName(L"TitleArea").as<mux::UIElement>());

        HWND handle = nullptr;
        winrt::check_hresult(window.as<IWindowNative>()->get_WindowHandle(&handle));
        const int dpi = static_cast<int>(GetDpiForWindow(handle));
        window.AppWindow().Resize({MulDiv(kWidth, dpi, 96), MulDiv(kHeight, dpi, 96)});
        for (const auto [use, metric] : {std::pair{ICON_SMALL, SM_CXSMICON}, std::pair{ICON_BIG, SM_CXICON}}) {
            const int size = GetSystemMetricsForDpi(metric, dpi);
            const HANDLE icon = LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_AFINO), IMAGE_ICON, size, size, LR_SHARED);
            SendMessageW(handle, WM_SETICON, use, reinterpret_cast<LPARAM>(icon));
        }
        if (!g_check) window.Activate();
    }
};

}  // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR line, int) {
    g_check = std::wstring_view(line) == L"/verificar";
    winrt::init_apartment(winrt::apartment_type::single_threaded);
    PACKAGE_VERSION least{};
    least.Version = AFINO_RUNTIME_VERSION;
    const auto missing = g_check ? MddBootstrapInitializeOptions_None : MddBootstrapInitializeOptions_OnNoMatch_ShowUI;
    if (FAILED(MddBootstrapInitialize2(AFINO_RUNTIME_MAJOR_MINOR, L"", least, missing))) return kNoRuntime;
    mux::Application::Start([](auto&&) { winrt::make<App>(); });
    MddBootstrapShutdown();
    return g_exit;
}
