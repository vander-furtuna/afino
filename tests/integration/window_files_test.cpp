#include "../../src/windows/cabinet.h"
#include <catch2/catch_test_macros.hpp>
#include <fstream>
#include <map>

namespace fs = std::filesystem;

namespace {

struct Folder {
    fs::path path = fs::temp_directory_path() / (L"afino test ção " + std::to_wstring(GetCurrentProcessId()));
    Folder() { fs::remove_all(path); fs::create_directories(path); }
    ~Folder() { std::error_code e; fs::remove_all(path, e); }
};

std::string bytes(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

std::map<std::wstring, size_t> contents(const fs::path& folder) {
    std::map<std::wstring, size_t> all;
    for (const auto& e : fs::recursive_directory_iterator(folder))
        if (e.is_regular_file()) all[upper(fs::relative(e.path(), folder).wstring())] = std::hash<std::string>{}(bytes(e.path()));
    return all;
}

}  // namespace

TEST_CASE("the installer unpacks every file of the window as it was") {
    const Folder temporary;
    REQUIRE(unpackCabinet(TEXT(AFINO_WINDOW_CABINET), temporary.path.wstring()));
    const auto expected = contents(TEXT(AFINO_WINDOW_PARTS));
    CHECK(expected.size() > 20);
    CHECK(expected.count(L"RESOURCES.PRI"));
    CHECK(expected.count(L"LICENCA-MICROSOFT.TXT"));
    CHECK(expected.count(L"PT-BR\\MICROSOFT.UI.XAML.DLL.MUI"));
    CHECK((contents(temporary.path) == expected));
}

TEST_CASE("a damaged or missing file is noticed") {
    const Folder temporary;
    const fs::path broken = temporary.path / L"broken.cab";
    std::string data = bytes(TEXT(AFINO_WINDOW_CABINET));
    REQUIRE(data.size() > 1000000);
    std::ofstream(broken, std::ios::binary).write(data.data(), static_cast<std::streamsize>(data.size() / 2));
    CHECK_FALSE(unpackCabinet(broken.wstring(), (temporary.path / L"out").wstring()));
    CHECK_FALSE(unpackCabinet((temporary.path / L"nothing.cab").wstring(), (temporary.path / L"out").wstring()));
}

TEST_CASE("removing a folder takes everything inside and does not follow links out of it") {
    const Folder temporary;
    const fs::path folder = temporary.path / L"janela", outside = temporary.path / L"outside";
    fs::create_directories(folder / L"pt-BR");
    fs::create_directories(outside);
    std::ofstream(folder / L"pt-BR" / L"a.mui") << "a";
    std::ofstream(outside / L"keep.txt") << "a";
    SetFileAttributesW((folder / L"pt-BR" / L"a.mui").c_str(), FILE_ATTRIBUTE_READONLY);
    // a junction needs no special permission, unlike a symbolic link
    REQUIRE(_wsystem((L"mklink /J \"" + (folder / L"link").wstring() + L"\" \"" + outside.wstring() + L"\" >nul").c_str()) == 0);
    CHECK(removeFolder(folder.wstring()));
    CHECK_FALSE(fs::exists(folder));
    CHECK(fs::exists(outside / L"keep.txt"));
    CHECK(removeFolder(folder.wstring()));
}

TEST_CASE("a file in use is reported, not forgotten") {
    const Folder temporary;
    const fs::path file = temporary.path / L"busy.dll";
    std::ofstream(file) << "a";
    const HANDLE held = CreateFileW(file.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    REQUIRE(held != INVALID_HANDLE_VALUE);
    CHECK_FALSE(removeFolder(temporary.path.wstring(), 2));
    CloseHandle(held);
    CHECK(removeFolder(temporary.path.wstring()));
}
