// installs, repairs and removes everything; the same program stays in the app folder as manutencao.exe
#include "../application/install_result.h"
#include "../windows/cabinet.h"
#include "../windows/destructive.h"
#include "../windows/windows_preferences.h"
#include "../windows/resources.h"
#include <commctrl.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <memory>
#include <thread>

namespace {

constexpr wchar_t kUninstall[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Afino";
constexpr wchar_t kSelf[] = L"manutencao.exe", kWindowParts[] = L"janela.cab";
constexpr UINT kTrayRefresh = WM_APP + 2;

HINSTANCE g_instance;
bool g_silent = false;
std::string g_log;

wstring ownPath() {
    wchar_t p[MAX_PATH];
    return wstring(p, GetModuleFileNameW(nullptr, p, MAX_PATH));
}
wstring inFolder(const wchar_t* name) { return place.folder + L"\\" + name; }
bool runsFromFolder() { return sameText(ownPath(), inFolder(kSelf)); }
bool notThere(DWORD e) { return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND; }

// ---- the person who is signed in, who may not be the administrator that gave permission
struct Person {
    HANDLE token = nullptr;
    Person() {
        DWORD pid = 0;
        GetWindowThreadProcessId(GetShellWindow(), &pid);
        HANDLE process = pid ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid) : nullptr, theirs = nullptr;
        if (process && OpenProcessToken(process, TOKEN_DUPLICATE | TOKEN_QUERY, &theirs)) {
            DuplicateTokenEx(theirs, TOKEN_QUERY | TOKEN_DUPLICATE | TOKEN_ASSIGN_PRIMARY | TOKEN_ADJUST_DEFAULT | TOKEN_ADJUST_SESSIONID | TOKEN_IMPERSONATE, nullptr, SecurityImpersonation, TokenPrimary, &token);
            CloseHandle(theirs);
        }
        if (process) CloseHandle(process);
    }
    ~Person() { if (token) CloseHandle(token); }

    // opens the app without administrator rights
    bool open(const wstring& program, const wchar_t* arguments = L"") const {
        STARTUPINFOW s{};
        s.cb = sizeof s;
        PROCESS_INFORMATION p{};
        wstring line = L"\"" + program + L"\"" + arguments;
        if (!token || !CreateProcessWithTokenW(token, 0, program.c_str(), line.data(), 0, nullptr, place.folder.c_str(), &s, &p)) return false;
        AllowSetForegroundWindow(p.dwProcessId);
        CloseHandle(p.hThread);
        CloseHandle(p.hProcess);
        return true;
    }

    // done with the rights of the person, so a trick inside their folder cannot reach anyone else's files
    bool forgetPreferences() const {
        if (!token || !ImpersonateLoggedOnUser(token)) return false;
        const wstring folder = userFolder(token);
        bool ok = !folder.empty();
        if (ok) {
            for (const wchar_t* file : {kPreferencesFile, kLibraryFile}) {
                DeleteFileW((folder + file + L".novo").c_str());
                ok = (DeleteFileW((folder + file).c_str()) || notThere(GetLastError())) && ok;
            }
            RemoveDirectoryW(folder.c_str());
        }
        RevertToSelf();
        return ok;
    }
};

// ---- pieces of the installation
bool closeProgram(const wstring& program, void (*ask)(DWORD pid)) {
    const wstring name = program.substr(program.find_last_of(L'\\') + 1);
    for (int round = 0; round < 50; ++round) {
        bool running = false;
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        PROCESSENTRY32W e{};
        e.dwSize = sizeof e;
        for (BOOL more = Process32FirstW(snap, &e); more; more = Process32NextW(snap, &e)) {
            if (!sameText(e.szExeFile, name.c_str())) continue;
            HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE, FALSE, e.th32ProcessID);
            wchar_t path[MAX_PATH];
            DWORD n = MAX_PATH;
            if (p && QueryFullProcessImageNameW(p, 0, path, &n) && sameText(path, program)) {
                running = true;
                if (!round) ask(e.th32ProcessID);
                // whatever is left belongs to other people signed in, or did not answer
                if (round > 20) TerminateProcess(p, 0);
            }
            if (p) CloseHandle(p);
        }
        CloseHandle(snap);
        if (!running) return true;
        Sleep(100);
    }
    place.say("O Afino continuou aberto.");
    return false;
}

// the window goes first, because it opens the tray when it does not find one
bool closePrograms() {
    const bool window = closeProgram(inFolder(kWindowFile), [](DWORD pid) {
        EnumWindows([](HWND w, LPARAM wanted) -> BOOL {
            DWORD owner = 0;
            GetWindowThreadProcessId(w, &owner);
            if (owner == static_cast<DWORD>(wanted) && IsWindowVisible(w)) PostMessageW(w, WM_CLOSE, 0, 0);
            return TRUE;
        }, static_cast<LPARAM>(pid));
    });
    // a tray that runs from another folder also holds the sound
    if (const HWND w = FindWindowW(kTrayClass, nullptr)) PostMessageW(w, WM_CLOSE, 0, 0);
    return closeProgram(inFolder(L"afino.exe"), [](DWORD) {}) && window;
}

bool writeFile(const wstring& path, const void* data, DWORD size) {
    for (int i = 0; i < 50; ++i) {
        HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f != INVALID_HANDLE_VALUE) {
            DWORD done = 0;
            const bool ok = WriteFile(f, data, size, &done, nullptr) && done == size;
            CloseHandle(f);
            return ok;
        }
        Sleep(200);  // the audio service lets go of the old engine a moment after it stops
    }
    return false;
}

bool unpack(int id, const wchar_t* name) {
    HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(id), MAKEINTRESOURCEW(10));  // raw data
    HGLOBAL h = r ? LoadResource(nullptr, r) : nullptr;
    const bool ok = h && writeFile(inFolder(name), LockResource(h), SizeofResource(nullptr, r));
    if (!ok) place.say("Não consegui gravar: " + utf8(inFolder(name)));
    return ok;
}

// starts from an empty folder, so nothing of an older version stays behind
bool writeWindow() {
    bool ok = CreateDirectoryW(place.folder.c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS;
    // the build with the address sanitizer has no window
    if (!ok || !FindResourceW(nullptr, MAKEINTRESOURCEW(IDR_WINDOW), MAKEINTRESOURCEW(10))) return ok;
    ok = removeFolder(inFolder(kWindowFolder)) && unpack(IDR_WINDOW_PARTS, kWindowParts) && unpackCabinet(inFolder(kWindowParts), inFolder(kWindowFolder)) && unpack(IDR_WINDOW, kWindowFile);
    DeleteFileW(inFolder(kWindowParts).c_str());
    return ok;
}
// for a first installation that stopped before touching the sound
void dropWindow() {
    removeFolder(inFolder(kWindowFolder));
    RemoveDirectoryW(place.folder.c_str());
}

bool writeFiles() {
    bool ok = unpack(IDR_ENGINE, L"motor.dll") && unpack(IDR_TRAY, L"afino.exe");
    if (ok && !runsFromFolder()) ok = CopyFileW(ownPath().c_str(), inFolder(kSelf).c_str(), FALSE);
    return ok;
}

wstring shortcutPath() {
    PWSTR p = nullptr;
    wstring s;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_CommonPrograms, 0, nullptr, &p)) && p) s = wstring(p) + L"\\Afino.lnk";
    CoTaskMemFree(p);
    return s;
}

bool addToWindows() {
    Key k;
    const wstring tool = L"\"" + inFolder(kSelf) + L"\"";
    bool ok = k.write(kUninstall) == ERROR_SUCCESS;
    const std::pair<const wchar_t*, wstring> texts[] = {{L"DisplayName", L"Afino"}, {L"DisplayVersion", wide(AFINO_VERSION_TEXT)}, {L"Publisher", L"Afino"}, {L"DisplayIcon", inFolder(L"afino.exe")},
        {L"InstallLocation", place.folder}, {L"UninstallString", tool + L" /desinstalar"}, {L"QuietUninstallString", tool + L" /desinstalar /silencioso"}, {L"ModifyPath", tool}};
    for (const auto& t : texts) ok = ok && k.setText(t.first, t.second) == ERROR_SUCCESS;
    DWORD size = 0;
    std::error_code e;
    for (std::filesystem::recursive_directory_iterator file(place.folder, e), end; !e && file != end; file.increment(e)) {
        std::error_code skip;
        if (file->is_regular_file(skip)) size += static_cast<DWORD>(file->file_size(skip) / 1024);
    }
    ok = ok && k.setNumber(L"EstimatedSize", size) == ERROR_SUCCESS && k.setNumber(L"NoRepair", 1) == ERROR_SUCCESS;

    static const GUID linkClass = {0x00021401, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}}, linkIid = {0x000214F9, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}}, fileIid = {0x0000010B, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
    IShellLinkW* link = nullptr;
    IPersistFile* file = nullptr;
    if (SUCCEEDED(CoCreateInstance(linkClass, nullptr, CLSCTX_INPROC_SERVER, linkIid, reinterpret_cast<void**>(&link)))) {
        link->SetPath(inFolder(L"afino.exe").c_str());
        link->SetWorkingDirectory(place.folder.c_str());
        link->SetDescription(L"Equalizador de som");
        if (SUCCEEDED(link->QueryInterface(fileIid, reinterpret_cast<void**>(&file)))) { file->Save(shortcutPath().c_str(), TRUE); file->Release(); }
        link->Release();
    }
    return ok;
}

bool removeFromWindows() {
    const wstring link = shortcutPath();
    bool ok = link.empty() || DeleteFileW(link.c_str()) || notThere(GetLastError());
    // starting with windows is a choice of each person, so look at everyone who is signed in
    wchar_t sid[256];
    for (DWORD i = 0;; ++i) {
        DWORD n = 256;
        if (RegEnumKeyExW(HKEY_USERS, i, sid, &n, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
        wchar_t command[600];
        DWORD size = sizeof command;
        const wstring run = wstring(sid) + L"\\" + kRun;
        if (RegGetValueW(HKEY_USERS, run.c_str(), kAppName, RRF_RT_REG_SZ, nullptr, command, &size) != ERROR_SUCCESS || !wcsstr(upper(command).c_str(), upper(place.folder).c_str())) continue;
        ok = RegDeleteKeyValueW(HKEY_USERS, run.c_str(), kAppName) == ERROR_SUCCESS && ok;
        RegDeleteKeyValueW(HKEY_USERS, (wstring(sid) + L"\\" + kRunAllowed).c_str(), kAppName);
    }
    const LSTATUS e = RegDeleteTreeW(HKEY_LOCAL_MACHINE, kUninstall);
    return (e == ERROR_SUCCESS || e == ERROR_FILE_NOT_FOUND) && ok;
}

bool installed() { Key k; return k.read(kAppState); }

// the program cannot erase itself while it runs, so the command prompt finishes the job a second later
void eraseSelf() {
    if (!runsFromFolder()) {
        DeleteFileW(inFolder(kSelf).c_str());
        RemoveDirectoryW(place.folder.c_str());
        return;
    }
    wchar_t system[MAX_PATH];
    GetSystemDirectoryW(system, MAX_PATH);
    const wstring file = L"\"" + inFolder(kSelf) + L"\"", program = wstring(system) + L"\\cmd.exe";
    wstring line = L"\"" + program + L"\" /d /c \"for /l %i in (1,1,60) do @(del /f /q " + file + L" 2>nul & if not exist " + file + L" (rmdir \"" + place.folder + L"\" & exit) else ping -n 2 127.0.0.1 >nul)\"";
    STARTUPINFOW s{};
    s.cb = sizeof s;
    PROCESS_INFORMATION p{};
    if (CreateProcessW(program.c_str(), line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, system, &s, &p)) { CloseHandle(p.hThread); CloseHandle(p.hProcess); }
}

bool undoEverything(AudioServices& services) {
    services.stop();
    const bool ok = cleanUp();
    if (ok) removeFromWindows();
    services.start();
    if (ok) eraseSelf();
    return ok;
}

// ---- the jobs
// the services are stopped on arrival and running on departure
bool addOutput(const wstring& guid, AudioServices& services) {
    bool ok = true;
    detachAll(guid);
    forget(guid);
    const bool works = tryStages(guid, services, ok) != 0;
    if (!works) {
        services.stop();
        detachAll(guid);
        forget(guid);
    }
    services.start();
    return works;
}

using Result = afino::InstallResult;

Result install(const std::vector<wstring>& wanted) {
    Result r;
    const bool first = !installed();
    if (!closePrograms()) return r;
    // the slowest part, so the sound still plays
    if (!writeWindow()) {
        place.say("Não consegui gravar a janela do Afino. O som não foi alterado.");
        if (first) dropWindow();
        return r;
    }
    AudioServices services;
    if (!services.stop()) {
        services.start();
        place.say("Não consegui parar o serviço de som. O som não foi alterado.");
        if (first) dropWindow();
        return r;
    }
    if (!audioProtection().turnOff() || !writeFiles() || !registerEffect(inFolder(L"motor.dll"))) {
        place.say("Não consegui gravar os arquivos ou o registro.");
        if (first) undoEverything(services);
        return r;
    }
    // an update keeps the outputs that already work
    std::vector<wstring> guids;
    for (const auto& o : installedOutputs()) if (needsRepair(o.first, o.second)) guids.push_back(o.first);
    for (const auto& g : wanted) if (findSlot(g, 7) != Slot::Ours && !contains(guids, g)) guids.push_back(g);
    for (const auto& g : guids) {
        if (!services.stop()) { place.say("Não consegui parar o serviço de som."); ++r.failed; break; }
        if (!addOutput(g, services)) ++r.failed;
    }
    if (first && installedOutputs().empty()) {
        place.say("O Windows não aceitou o motor em nenhuma saída escolhida.");
        undoEverything(services);
        return r;
    }
    r.ok = addToWindows();
    r.ok = services.start() && r.ok;
    return r;
}

Result strict(Result r) { r.ok = r.complete(); return r; }

Result changeOutput(const wstring& guid, bool add) {
    if (add) return strict(install({guid}));
    Result r;
    AudioServices services;
    if (!services.stop()) { services.start(); place.say("Não consegui parar o serviço de som. Nada foi alterado."); return r; }
    r.ok = detachAll(guid);
    if (r.ok) forget(guid);
    r.ok = services.start() && r.ok;
    return r;
}

Result uninstall(bool forgetPerson) {
    Result r;
    if (!closePrograms()) return r;
    AudioServices services;
    if (!services.stop()) { services.start(); place.say("Não consegui parar o serviço de som. Nada foi alterado."); return r; }
    // while something is left, windows keeps listing the app, so it can be tried again
    r.ok = cleanUp() && removeFromWindows();
    if (!services.start()) place.say("O serviço de som não voltou sozinho. Reinicie o computador.");
    if (r.ok && forgetPerson && !Person().forgetPreferences()) place.say("Suas preferências e seus presets ficaram na pasta AppData\\Roaming\\Afino.");
    if (r.ok) eraseSelf();
    return r;
}

// ---- windows
HRESULT CALLBACK toFront(HWND w, UINT m, WPARAM, LPARAM, LONG_PTR) {
    static HICON bin = nullptr;  // the dialogs share it until the program ends
    if (m == TDN_CREATED || m == TDN_DIALOG_CONSTRUCTED) {
        if (!bin) bin = glyphIcon(kBinGlyph, GetSystemMetricsForDpi(SM_CXSMICON, GetDpiForWindow(w)), destructiveColor(false));
        if (bin) markDestructive(w, bin, L"Desinstalar");
    }
    if (m == TDN_CREATED) SetForegroundWindow(w);
    return S_OK;
}

TASKDIALOGCONFIG base(const wchar_t* title, const wchar_t* text) {
    TASKDIALOGCONFIG c{};
    c.cbSize = sizeof c;
    c.hInstance = g_instance;
    c.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION;
    c.pszWindowTitle = L"Afino";
    c.pszMainIcon = MAKEINTRESOURCEW(IDI_AFINO);
    c.pszMainInstruction = title;
    c.pszContent = text;
    c.pfCallback = toFront;
    return c;
}

void tell(const wchar_t* title, const wstring& text, bool details = false) {
    if (g_silent) return;
    TASKDIALOGCONFIG c = base(title, text.c_str());
    c.dwCommonButtons = TDCBF_OK_BUTTON;
    const wstring log = wide(g_log);
    if (details && !log.empty()) {
        c.pszExpandedInformation = log.c_str();
        c.pszExpandedControlText = L"Ocultar detalhes";
        c.pszCollapsedControlText = L"Ver detalhes";
        c.dwFlags |= TDF_EXPAND_FOOTER_AREA;
    }
    TaskDialogIndirect(&c, nullptr, nullptr, nullptr);
}

struct Work {
    std::function<Result()> job;
    Result result;
    std::thread thread;
    std::atomic<bool> done{false};
};

HRESULT CALLBACK working(HWND w, UINT m, WPARAM a, LPARAM, LONG_PTR data) {
    auto* work = reinterpret_cast<Work*>(data);
    if (m == TDN_CREATED) {
        SetForegroundWindow(w);
        SendMessageW(w, TDM_SET_PROGRESS_BAR_MARQUEE, TRUE, 0);
        SendMessageW(w, TDM_ENABLE_BUTTON, IDCANCEL, FALSE);
        work->thread = std::thread([work, w] {
            CoInitializeEx(nullptr, COINIT_MULTITHREADED);
            work->result = work->job();
            CoUninitialize();
            work->done = true;
            SendMessageW(w, TDM_ENABLE_BUTTON, IDCANCEL, TRUE);
            SendMessageW(w, TDM_CLICK_BUTTON, IDCANCEL, 0);
        });
    }
    // closing halfway would leave the sound stopped
    if (m == TDN_BUTTON_CLICKED && a == IDCANCEL && !work->done) return S_FALSE;
    return S_OK;
}

Result run(const wchar_t* title, std::function<Result()> job) {
    if (g_silent) return job();
    auto work = std::make_unique<Work>();
    work->job = std::move(job);
    TASKDIALOGCONFIG c = base(title, L"O som para algumas vezes, por até um minuto. Não desligue o computador.");
    c.dwFlags |= TDF_SHOW_MARQUEE_PROGRESS_BAR;
    c.dwCommonButtons = TDCBF_CANCEL_BUTTON;
    c.pfCallback = working;
    c.lpCallbackData = reinterpret_cast<LONG_PTR>(work.get());
    TaskDialogIndirect(&c, nullptr, nullptr, nullptr);
    if (!work->thread.joinable()) return work->job();
    work->thread.join();
    return work->result;
}

// says if it had to be opened; the sound comes back at once, before any question
bool openTray(const wchar_t* arguments) {
    if (g_silent) return false;
    if (const HWND w = FindWindowW(kTrayClass, nullptr)) PostMessageW(w, kTrayRefresh, 0, 0);
    else if (!Person().open(inFolder(L"afino.exe"), arguments)) tell(L"O Afino está pronto", L"Abra pelo menu Iniciar.");
    else return true;
    return false;
}
// the tray that is already open brings the window
void openWindow() { Person().open(inFolder(L"afino.exe")); }

const wchar_t* whyNot(Slot s) { return s == Slot::OldEffects ? L"o driver usa um formato antigo de efeitos" : L"o fabricante ocupa todos os lugares"; }

constexpr wchar_t kTwoEqualizers[] = L"O Equalizer APO está neste computador. Na mesma saída, os dois ajustes se somam, e o som pode ficar alto ou distorcido. Use só um deles em cada saída.";

wstring equalizerWarning() { return equalizerApoInstalled() ? wstring(L"\n\nAtenção: ") + kTwoEqualizers : wstring(); }
void warnQuietly() { if (equalizerApoInstalled()) place.say("Atenção: " + utf8(kTwoEqualizers)); }

int firstTime(const std::vector<wstring>& asked) {
    const auto all = outputs();
    std::vector<const Output*> good;
    wstring bad;
    for (const auto& o : all) {
        const Slot s = bestSlot(o.guid);
        if (s == Slot::Single || s == Slot::List) good.push_back(&o);
        else bad += L"\n" + o.name + L": " + whyNot(s) + L".";
    }
    if (good.empty()) {
        tell(L"Nenhuma saída de som pode receber o Afino", all.empty() ? wstring(L"Ligue um fone ou uma caixa e abra o instalador de novo.") : L"Nada foi alterado." + bad);
        return 1;
    }
    std::vector<wstring> chosen = asked;
    if (!g_silent) {
        std::vector<TASKDIALOG_BUTTON> choices;
        int standard = 1000;
        for (size_t i = 0; i < good.size(); ++i) {
            choices.push_back({static_cast<int>(1000 + i), good[i]->name.c_str()});
            if (good[i]->isDefault) standard = static_cast<int>(1000 + i);
        }
        if (good.size() > 1) choices.push_back({999, L"Todas as saídas acima"});
        const TASKDIALOG_BUTTON buttons[] = {{IDOK, L"Instalar"}};
        Key audio;
        DWORD off = 0;
        const bool already = audio.read(kAudio) && audio.number(kProtected, off) && off == 1;
        const wstring text = L"Esta é uma versão beta e pode ter falhas.\n\nEm qual saída de som o Afino deve funcionar? Dá para mudar depois.\n\nO som para algumas vezes durante a instalação. Pause a música antes." + (bad.empty() ? L"" : L"\n\nFicam de fora:" + bad) + equalizerWarning();
        const wstring more = wstring(L"O Afino grava os arquivos em ") + place.folder + L", liga o motor à saída escolhida e " +
            (already ? L"mantém a chave DisableProtectedAudioDG, que já estava ligada neste computador."
                     : L"liga a chave DisableProtectedAudioDG do Windows, porque o motor ainda não tem assinatura digital. Com ela ligada, programas com som protegido podem ficar sem som.") +
            L"\n\nA janela usa partes do Windows App SDK, da Microsoft, que não são de código aberto. A licença delas fica em " + inFolder(kWindowFolder) + L"\\licenca-microsoft.txt e em nuget.org/packages/Microsoft.WindowsAppSDK.Foundation. A Microsoft diz que elas podem coletar dados de uso. O código do Afino não acessa a internet." +
            L"\n\nPara desfazer tudo, desinstale o Afino em Configurações do Windows, Aplicativos.";
        TASKDIALOGCONFIG c = base(L"Instalar o Afino", text.c_str());
        c.dwCommonButtons = TDCBF_CANCEL_BUTTON;
        c.pButtons = buttons;
        c.cButtons = 1;
        c.nDefaultButton = IDOK;
        c.pRadioButtons = choices.data();
        c.cRadioButtons = static_cast<UINT>(choices.size());
        c.nDefaultRadioButton = standard;
        c.pszExpandedInformation = more.c_str();
        c.pszCollapsedControlText = L"O que muda no Windows";
        c.pszExpandedControlText = L"O que muda no Windows";
        c.pszFooter = L"Ao instalar, você aceita a licença das partes da Microsoft que a janela usa.";
        int button = 0, radio = 0;
        if (FAILED(TaskDialogIndirect(&c, &button, &radio, nullptr)) || button != IDOK) return 2;
        chosen.clear();
        for (size_t i = 0; i < good.size(); ++i) if (radio == 999 || radio == static_cast<int>(1000 + i)) chosen.push_back(good[i]->guid);
    }
    if (chosen.empty()) for (const auto* o : good) if (o->isDefault) chosen.push_back(o->guid);
    if (chosen.empty()) chosen.push_back(good[0]->guid);
    if (g_silent) warnQuietly();
    const Result r = run(L"Instalando o Afino", [&] { return install(chosen); });
    if (!r.ok) {
        if (installed()) tell(L"A instalação ficou incompleta", L"Abra o instalador de novo para reparar ou desinstalar. Se o som não voltar, reinicie o computador antes.", true);
        else tell(L"O Afino não foi instalado", L"O que já tinha mudado foi desfeito. Os detalhes dizem onde parou.", true);
        return 1;
    }
    if (r.failed && g_silent) place.say("Saídas que o Windows não aceitou: " + std::to_string(r.failed) + ".");
    if (r.failed) tell(L"O Afino está pronto, mas não em todas as saídas", L"Saídas que o Windows não aceitou: " + std::to_wstring(r.failed) + L". As outras funcionam.", true);
    openTray(L"");  // with the window, as any program that was just installed
    return afino::exitCode(r);
}

int report(const Result& r, const wchar_t* good, const wstring& text, const wchar_t* bad) {
    const bool reopened = openTray(L" /bandeja");
    if (r.ok) {
        tell(good, text);
        if (reopened) openWindow();
        return 0;
    }
    tell(bad, L"Os detalhes dizem onde parou. Se o som não voltar, reinicie o computador.", true);
    return 1;
}

int askRepair() {
    return report(run(L"Reparando o Afino", [] { return strict(install({})); }), L"Reparo concluído", L"O motor está de volta em todas as saídas do Afino.", L"O reparo não funcionou");
}

int askOutputs() {
    const auto all = outputs();
    const auto mine = installedOutputs();
    const auto has = [&](const Output& o) { for (const auto& m : mine) if (sameText(m.first, o.guid)) return true; return false; };
    std::vector<wstring> labels(all.size());
    std::vector<TASKDIALOG_BUTTON> choices;
    for (size_t i = 0; i < all.size(); ++i) {
        const Slot s = bestSlot(all[i].guid);
        if (has(all[i])) labels[i] = L"Tirar de: " + all[i].name + L"\nO som desta saída volta ao original";
        else if (s == Slot::Single || s == Slot::List) labels[i] = L"Usar em: " + all[i].name + L"\nO Afino passa a funcionar também nesta saída";
        else continue;
        choices.push_back({static_cast<int>(1000 + i), labels[i].c_str()});
    }
    if (choices.empty()) { tell(L"Nenhuma saída de som disponível", L"Ligue um fone ou uma caixa e tente de novo."); return 1; }
    const wstring text = L"Escolha onde o Afino funciona. O som para por alguns segundos." + equalizerWarning();
    TASKDIALOGCONFIG c = base(L"Saídas de som", text.c_str());
    c.dwFlags |= TDF_USE_COMMAND_LINKS;
    c.dwCommonButtons = TDCBF_CANCEL_BUTTON;
    c.pButtons = choices.data();
    c.cButtons = static_cast<UINT>(choices.size());
    int button = 0;
    if (FAILED(TaskDialogIndirect(&c, &button, nullptr, nullptr)) || button < 1000) return 2;
    const Output& o = all[button - 1000];
    if (has(o)) return report(run(L"Tirando o Afino da saída", [&] { return changeOutput(o.guid, false); }), L"Saída retirada", L"O som voltou ao original em: " + o.name, L"Não consegui tirar o Afino da saída");
    return report(run(L"Adicionando a saída", [&] { return changeOutput(o.guid, true); }), L"Saída adicionada", L"O Afino funciona agora em: " + o.name, L"Não consegui adicionar a saída");
}

int askUninstall() {
    BOOL forgetPerson = FALSE;
    if (!g_silent) {
        const TASKDIALOG_BUTTON buttons[] = {{IDOK, L"  Desinstalar "}};  // the spaces are the room between the icon and the text
        TASKDIALOGCONFIG c = base(L"Desinstalar o Afino?", L"O som volta ao original e o Afino sai do Windows. O som para por alguns segundos.");
        c.dwCommonButtons = TDCBF_CANCEL_BUTTON;
        c.pButtons = buttons;
        c.cButtons = 1;
        c.nDefaultButton = IDCANCEL;  // nobody uninstalls by pressing enter without reading
        c.pszVerificationText = L"Apagar também minhas preferências e meus presets";
        int button = 0;
        if (FAILED(TaskDialogIndirect(&c, &button, nullptr, &forgetPerson)) || button != IDOK) return 2;
    }
    const Result r = run(L"Desinstalando o Afino", [&] { return uninstall(forgetPerson); });
    if (r.ok) tell(L"O Afino foi desinstalado", g_log.empty() ? wstring(L"O som está como era antes.") : wide(g_log));
    else tell(L"A remoção ficou incompleta", L"Desinstale de novo pelas Configurações do Windows. Se o som não voltar, reinicie o computador antes.", true);
    return r.ok ? 0 : 1;
}

// the app is already here; whoever called only sees the number and the text
int silentChange(const std::vector<wstring>& asked) {
    if (!asked.empty()) warnQuietly();
    const Result r = install(asked);
    if (r.failed) place.say("Saídas que o Windows não aceitou: " + std::to_string(r.failed) + ".");
    return afino::exitCode(r);
}

int askMaintenance() {
    const TASKDIALOG_BUTTON choices[] = {{1001, L"Escolher saídas de som\nColocar ou tirar o Afino de um fone ou de uma caixa"}, {1003, L"Atualizar ou reparar\nGrava os arquivos desta versão e recoloca o motor onde ele faltar"}, {1004, L"Desinstalar\nDevolve o som original e remove tudo"}};
    TASKDIALOGCONFIG c = base(L"O Afino já está instalado", L"O que você quer fazer?");
    c.dwFlags |= TDF_USE_COMMAND_LINKS;
    c.dwCommonButtons = TDCBF_CLOSE_BUTTON;
    c.pButtons = choices;
    c.cButtons = 3;
    int button = 0;
    if (FAILED(TaskDialogIndirect(&c, &button, nullptr, nullptr))) return 1;
    if (button == 1001) return askOutputs();
    if (button == 1003) return askRepair();
    return button == 1004 ? askUninstall() : 2;
}

int start(int argc, wchar_t** argv) {
    place = {kAppState, programFiles() + L"\\Afino", {L"motor.dll", L"afino.exe", kWindowParts}, [](const std::string& text) { g_log += (g_log.empty() ? "" : "\n") + text; }, false, {kWindowFolder}};
    wstring what;
    std::vector<wstring> asked;
    for (int i = 1; i < argc; ++i) {
        const wstring a = argv[i];
        if (a == L"/silencioso") g_silent = true;
        else if (a == L"/saida" && i + 1 < argc) asked.push_back(argv[++i]);
        else if (a[0] == L'/') what = a;
    }
    HANDLE only = CreateMutexW(nullptr, FALSE, L"Global\\AfinoManutencao");
    if (GetLastError() == ERROR_ALREADY_EXISTS) { tell(L"O instalador já está aberto", L"Termine o que ele está fazendo e tente de novo."); return 1; }
    USHORT process = 0, machine = 0;
    if (IsWow64Process2(GetCurrentProcess(), &process, &machine) && machine != IMAGE_FILE_MACHINE_AMD64) { tell(L"Este computador não é compatível", L"Por enquanto o Afino só funciona em processadores Intel e AMD de 64 bits."); return 1; }
    if (!isAdmin() || !enablePrivilege(L"SeBackupPrivilege") || !enablePrivilege(L"SeRestorePrivilege")) { tell(L"Falta a permissão de administrador", L"Nada foi alterado."); return 1; }
    Key test, old;
    if (test.read(kTestState) || old.read(kOldState)) { tell(L"A versão de teste do motor ainda está instalada", L"Remova antes, com o comando remover da pasta dela. Nada foi alterado."); return 1; }
    int r = 0;
    if (!installed()) {
        if (what == L"/desinstalar") { removeFromWindows(); eraseSelf(); tell(L"O Afino já não está instalado", L"Nada mais precisa ser feito."); }
        else r = firstTime(asked);
    } else if (what == L"/desinstalar") r = askUninstall();
    else if (what == L"/reparar") r = askRepair();
    else if (what == L"/saidas" && !g_silent) r = askOutputs();
    else if (g_silent) r = silentChange(asked);
    else r = askMaintenance();
    CloseHandle(only);
    return r;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    g_instance = instance;
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    const int r = start(argc, argv);
    if (g_silent && !g_log.empty()) {
        // a quiet run still tells whoever is listening what happened
        DWORD done = 0;
        const std::string text = g_log + "\n";
        const HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
        if (out && out != INVALID_HANDLE_VALUE) WriteFile(out, text.data(), static_cast<DWORD>(text.size()), &done, nullptr);
    }
    return r;
}
