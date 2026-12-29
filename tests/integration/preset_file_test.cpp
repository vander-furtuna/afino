#include "../../src/windows/preset_dialogs.h"
#include <catch2/catch_test_macros.hpp>
#include <filesystem>

TEST_CASE("a file from another program is read in any of the usual encodings") {
    CHECK(toUtf8("\xEF\xBB\xBF" "Ação") == "Ação");
    CHECK(toUtf8("Ação") == "Ação");
    CHECK(toUtf8("").empty());
    const wstring wideText = L"Ação";
    CHECK(toUtf8("\xFF\xFE" + std::string(reinterpret_cast<const char*>(wideText.data()), wideText.size() * 2)) == "Ação");
    if (GetACP() == 1252) CHECK(toUtf8("A\xE7\xE3o") == "Ação");
    CHECK(stemOf(L"C:\\pasta.com ponto\\Fone v1.2.txt") == L"Fone v1.2");
}

TEST_CASE("a preset goes to the disk and comes back, and what is not one is refused") {
    const auto folder = std::filesystem::temp_directory_path() / (L"afino-teste-" + std::to_wstring(GetCurrentProcessId()));
    std::filesystem::create_directory(folder);
    const wstring file = (folder / L"Ação.txt").wstring();
    CHECK(writeText(file, "Filter 1: ON PK Fc 100 Hz Gain 3 dB Q 1\r\n"));
    CHECK(readPresetFile(file) == "Filter 1: ON PK Fc 100 Hz Gain 3 dB Q 1\r\n");
    CHECK_FALSE(readPresetFile((folder / L"não existe.txt").wstring()));
    CHECK(writeText(file, std::string(kLongestPresetFile + 1, 'a')));
    CHECK_FALSE(readPresetFile(file));
    std::filesystem::remove_all(folder);
}
