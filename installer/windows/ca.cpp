// mathanim MinGW-w64 installer custom actions (native x64 DLL, no extra runtime).
//
// Exported entry points (MSI custom action ABI):
//   DetectMingw64    - read environment / PATH / common locations, or previously
//                      recorded install location, and set MINGW64_ROOT.
//   BrowseMingw64    - show a folder picker and update MINGW64_ROOT.
//   ValidateTarget   - normalize + validate MINGW64_ROOT, set MINGW_VALID/MINGW_ERROR.
//   EnsureValidTarget- abort installation (1603) if the target is still invalid.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <msi.h>
#include <msiquery.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <objbase.h>

#include <algorithm>
#include <cwctype>
#include <string>
#include <vector>

namespace {

std::wstring trim(const std::wstring& in) {
    size_t b = 0;
    size_t e = in.size();
    while (b < e && iswspace(in[b])) ++b;
    while (e > b && iswspace(in[e - 1])) --e;
    return in.substr(b, e - b);
}

bool iequals(const std::wstring& a, const std::wstring& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (towlower(a[i]) != towlower(b[i])) return false;
    }
    return true;
}

bool ends_with_ci(const std::wstring& s, const std::wstring& suffix) {
    if (s.size() < suffix.size()) return false;
    return iequals(s.substr(s.size() - suffix.size()), suffix);
}

std::wstring lower(const std::wstring& s) {
    std::wstring out = s;
    for (auto& c : out) c = static_cast<wchar_t>(towlower(c));
    return out;
}

std::wstring get_env(const wchar_t* name) {
    DWORD n = GetEnvironmentVariableW(name, nullptr, 0);
    if (n == 0) return L"";
    std::wstring v(n, L'\0');
    DWORD got = GetEnvironmentVariableW(name, v.data(), n);
    if (got == 0) return L"";
    v.resize(got);
    return trim(v);
}

std::wstring normalize_path(std::wstring s) {
    s = trim(s);
    if (s.size() >= 2 && ((s.front() == L'"' && s.back() == L'"') ||
                          (s.front() == L'\'' && s.back() == L'\''))) {
        s = trim(s.substr(1, s.size() - 2));
    }
    if (!s.empty()) {
        DWORD need = ExpandEnvironmentStringsW(s.c_str(), nullptr, 0);
        if (need > 0) {
            std::wstring expanded(need, L'\0');
            DWORD got = ExpandEnvironmentStringsW(s.c_str(), expanded.data(), need);
            if (got > 0 && got <= need) {
                expanded.resize(got > 0 ? got - 1 : 0);
                s = trim(expanded);
            }
        }
    }
    for (auto& c : s) {
        if (c == L'/') c = L'\\';
    }
    while (s.size() > 3 && s.back() == L'\\') s.pop_back();
    if (s.size() == 2 && s[1] == L':') s += L'\\';
    return s;
}

bool dir_exists(const std::wstring& p) {
    if (p.empty()) return false;
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

bool file_exists(const std::wstring& p) {
    if (p.empty()) return false;
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

// A MinGW-w64 root is usable when it has include/lib/bin and a compiler in bin
// (or the canonical x86_64-w64-mingw32 sysroot subtree).
bool valid_root(const std::wstring& root) {
    if (root.empty() || !dir_exists(root)) return false;
    if (!dir_exists(root + L"\\include") || !dir_exists(root + L"\\lib") ||
        !dir_exists(root + L"\\bin")) {
        return false;
    }
    static const wchar_t* compilers[] = {
        L"\\bin\\g++.exe",
        L"\\bin\\x86_64-w64-mingw32-g++.exe",
        L"\\bin\\gcc.exe",
        L"\\bin\\x86_64-w64-mingw32-gcc.exe",
    };
    for (auto* rel : compilers) {
        if (file_exists(root + rel)) return true;
    }
    if (dir_exists(root + L"\\x86_64-w64-mingw32\\lib") ||
        dir_exists(root + L"\\x86_64-w64-mingw32\\include")) {
        return true;
    }
    return false;
}

std::wstring resolve_root(std::wstring s) {
    s = normalize_path(std::move(s));
    if (s.empty() || valid_root(s)) return s;
    static const wchar_t* suffixes[] = {
        L"\\bin", L"\\include", L"\\lib", L"\\include\\mathanim",
    };
    for (auto* suf : suffixes) {
        if (ends_with_ci(s, suf)) {
            std::wstring parent = s.substr(0, s.size() - wcslen(suf));
            while (parent.size() > 3 && parent.back() == L'\\') parent.pop_back();
            if (valid_root(parent)) return parent;
        }
    }
    return s;
}

bool is_windows_abs(const std::wstring& p) {
    if (p.size() >= 3 && iswalpha(p[0]) && p[1] == L':' && p[2] == L'\\') return true;
    if (p.size() >= 2 && p[0] == L'\\' && p[1] == L'\\') return true;
    return false;
}

std::wstring prop_get(MSIHANDLE h, const wchar_t* name) {
    DWORD sz = 0;
    UINT rc = MsiGetPropertyW(h, name, nullptr, &sz);
    if (rc == ERROR_SUCCESS && sz == 0) return L"";
    if (rc != ERROR_MORE_DATA && rc != ERROR_SUCCESS) return L"";
    std::wstring buf(sz + 2, L'\0');
    DWORD len = static_cast<DWORD>(buf.size());
    rc = MsiGetPropertyW(h, name, buf.data(), &len);
    if (rc != ERROR_SUCCESS) return L"";
    buf.resize(len);
    return buf;
}

void prop_set(MSIHANDLE h, const wchar_t* name, const std::wstring& value) {
    MsiSetPropertyW(h, name, value.c_str());
}

void log_msg(MSIHANDLE h, const std::wstring& text) {
    MSIHANDLE rec = MsiCreateRecord(1);
    if (rec) {
        MsiRecordSetStringW(rec, 0, text.c_str());
        MsiProcessMessage(h, INSTALLMESSAGE_INFO, rec);
        MsiCloseHandle(rec);
    }
    OutputDebugStringW((L"[mathanim-setup] " + text + L"\n").c_str());
}

bool write_test_dir(const std::wstring& dir) {
    if (!dir_exists(dir)) return false;
    std::wstring probe = dir + L"\\.mathanim_write_test_" +
                         std::to_wstring(GetCurrentProcessId()) + L".tmp";
    HANDLE h = CreateFileW(probe.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_TEMPORARY, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    CloseHandle(h);
    DeleteFileW(probe.c_str());
    return true;
}

std::wstring msys_root_from_path() {
    std::wstring path = get_env(L"PATH");
    size_t start = 0;
    while (start <= path.size()) {
        size_t pos = path.find(L';', start);
        std::wstring item = (pos == std::wstring::npos) ? path.substr(start)
                                                         : path.substr(start, pos - start);
        item = trim(item);
        if (item.size() >= 2 && item.front() == L'"' && item.back() == L'"') {
            item = trim(item.substr(1, item.size() - 2));
        }
        if (!item.empty()) {
            for (auto& c : item) {
                if (c == L'/') c = L'\\';
            }
            while (item.size() > 3 && item.back() == L'\\') item.pop_back();
            if (ends_with_ci(item, L"\\usr\\bin")) {
                std::wstring root = item.substr(0, item.size() - wcslen(L"\\usr\\bin"));
                if (dir_exists(root)) return root;
            }
            if (ends_with_ci(item, L"\\mingw64\\bin")) {
                std::wstring root = item.substr(0, item.size() - wcslen(L"\\mingw64\\bin"));
                if (dir_exists(root)) return root;
            }
            if (ends_with_ci(item, L"\\ucrt64\\bin")) {
                std::wstring root = item.substr(0, item.size() - wcslen(L"\\ucrt64\\bin"));
                if (dir_exists(root)) return root;
            }
            if (ends_with_ci(item, L"\\clang64\\bin")) {
                std::wstring root = item.substr(0, item.size() - wcslen(L"\\clang64\\bin"));
                if (dir_exists(root)) return root;
            }
        }
        if (pos == std::wstring::npos) break;
        start = pos + 1;
    }
    return L"";
}

std::wstring find_msys_root_hint() {
    static const wchar_t* envs[] = {
        L"MSYS2_ROOT", L"MSYS2_HOME", L"MSYS2_DIR", L"MSYS_HOME", L"MSYS_ROOT",
    };
    for (auto* name : envs) {
        std::wstring v = get_env(name);
        if (v.empty()) continue;
        v = normalize_path(v);
        if (dir_exists(v) && dir_exists(v + L"\\mingw64")) return v;
        if (dir_exists(v)) return v;
    }
    std::wstring from_path = msys_root_from_path();
    if (!from_path.empty()) return from_path;

    std::wstring drives;
    DWORD need = GetLogicalDriveStringsW(0, nullptr);
    if (need > 0) {
        std::vector<wchar_t> buf(need + 2, L'\0');
        DWORD got = GetLogicalDriveStringsW(static_cast<DWORD>(buf.size()), buf.data());
        if (got > 0) {
            std::wstring all(buf.data(), got);
            size_t start = 0;
            while (start < all.size()) {
                size_t end = all.find(L'\0', start);
                if (end == std::wstring::npos) break;
                std::wstring drive = all.substr(start, end - start);
                if (!drive.empty()) drives += drive + L";";
                start = end + 1;
            }
        }
    }
    for (const wchar_t* name : {L"msys64", L"msys2", L"tools\\msys64"}) {
        if (!drives.empty()) {
            size_t start = 0;
            while (start < drives.size()) {
                size_t pos = drives.find(L';', start);
                std::wstring d = drives.substr(start, pos == std::wstring::npos ? std::wstring::npos : pos - start);
                if (!d.empty()) {
                    std::wstring cand = d + name;
                    if (dir_exists(cand + L"\\mingw64")) return cand;
                }
                if (pos == std::wstring::npos) break;
                start = pos + 1;
            }
        }
    }
    return L"";
}

std::wstring detect_root(std::wstring* source) {
    auto ok = [&](const std::wstring& cand, const wchar_t* src) -> std::wstring {
        if (valid_root(cand)) {
            if (source) *source = src;
            return cand;
        }
        return L"";
    };

    auto try_value = [&](const std::wstring& raw, const wchar_t* src) -> std::wstring {
        std::wstring v = trim(raw);
        if (v.empty()) return L"";
        if (v.front() == L'/') {
            // MSYS2 style POSIX path such as /mingw64
            std::wstring suffix = v;
            for (auto& c : suffix) {
                if (c == L'/') c = L'\\';
            }
            while (!suffix.empty() && suffix.front() == L'\\') suffix.erase(suffix.begin());
            std::wstring msys = find_msys_root_hint();
            if (!msys.empty()) {
                std::wstring cand = msys;
                if (!cand.empty() && cand.back() != L'\\') cand += L'\\';
                cand += suffix;
                std::wstring got = ok(resolve_root(cand), src);
                if (!got.empty()) return got;
                std::wstring sub = ok(resolve_root(msys + L"\\mingw64"), src);
                if (!sub.empty()) return sub;
            }
            return L"";
        }
        if (!is_windows_abs(v)) return L"";
        std::wstring r = resolve_root(v);
        std::wstring got = ok(r, src);
        if (!got.empty()) return got;
        // e.g. MSYS2_ROOT=C:\msys64 -> C:\msys64\mingw64
        std::wstring sub = ok(resolve_root(v + L"\\mingw64"), src);
        if (!sub.empty()) return sub;
        return L"";
    };

    static const wchar_t* env_order[] = {
        L"MATHANIM_MINGW64_ROOT", L"MINGW64_ROOT", L"MINGW64_HOME", L"MINGW_HOME",
        L"MINGW_ROOT", L"MINGW64_PREFIX", L"MINGW_PREFIX", L"MSYSTEM_PREFIX",
        L"MSYS2_ROOT", L"MSYS2_HOME", L"MSYS2_DIR", L"MSYS_HOME", L"MSYS_ROOT",
    };
    for (auto* name : env_order) {
        std::wstring v = get_env(name);
        if (v.empty()) continue;
        std::wstring got = try_value(v, name);
        if (!got.empty()) return got;
    }

    // MSYSTEM=MINGW64 with an MSYS2 root hint.
    if (iequals(get_env(L"MSYSTEM"), L"MINGW64")) {
        std::wstring msys = find_msys_root_hint();
        if (!msys.empty()) {
            std::wstring got = ok(resolve_root(msys + L"\\mingw64"), L"MSYSTEM");
            if (!got.empty()) return got;
        }
    }

    // PATH: <root>\bin or <msys64>\usr\bin / <msys64>\mingw64\bin
    {
        std::wstring path = get_env(L"PATH");
        size_t start = 0;
        while (start <= path.size()) {
            size_t pos = path.find(L';', start);
            std::wstring item = (pos == std::wstring::npos) ? path.substr(start)
                                                             : path.substr(start, pos - start);
            item = trim(item);
            if (item.size() >= 2 && item.front() == L'"' && item.back() == L'"') {
                item = trim(item.substr(1, item.size() - 2));
            }
            if (!item.empty()) {
                for (auto& c : item) {
                    if (c == L'/') c = L'\\';
                }
                while (item.size() > 3 && item.back() == L'\\') item.pop_back();
                if (ends_with_ci(item, L"\\bin")) {
                    std::wstring root = item.substr(0, item.size() - wcslen(L"\\bin"));
                    std::wstring got = ok(root, L"PATH");
                    if (!got.empty()) return got;
                }
                if (ends_with_ci(item, L"\\usr\\bin")) {
                    std::wstring root = item.substr(0, item.size() - wcslen(L"\\usr\\bin"));
                    std::wstring got = ok(root + L"\\mingw64", L"PATH(MSYS2)");
                    if (!got.empty()) return got;
                }
            }
            if (pos == std::wstring::npos) break;
            start = pos + 1;
        }
    }

    // Common default install locations on every fixed drive.
    std::wstring drives;
    DWORD need = GetLogicalDriveStringsW(0, nullptr);
    if (need > 0) {
        std::vector<wchar_t> buf(need + 2, L'\0');
        DWORD got = GetLogicalDriveStringsW(static_cast<DWORD>(buf.size()), buf.data());
        if (got > 0) {
            std::wstring all(buf.data(), got);
            size_t start = 0;
            while (start < all.size()) {
                size_t end = all.find(L'\0', start);
                if (end == std::wstring::npos) break;
                std::wstring drive = all.substr(start, end - start);
                if (!drive.empty()) drives += drive + L";";
                start = end + 1;
            }
        }
    }
    static const wchar_t* rels[] = {
        L"msys64\\mingw64", L"msys2\\mingw64", L"mingw64",
        L"tools\\msys64\\mingw64", L"dev\\msys64\\mingw64",
    };
    if (!drives.empty()) {
        size_t start = 0;
        while (start < drives.size()) {
            size_t pos = drives.find(L';', start);
            std::wstring d = drives.substr(start, pos == std::wstring::npos ? std::wstring::npos : pos - start);
            if (!d.empty()) {
                for (auto* rel : rels) {
                    std::wstring got = ok(d + rel, L"common-path");
                    if (!got.empty()) return got;
                }
            }
            if (pos == std::wstring::npos) break;
            start = pos + 1;
        }
    }

    static const wchar_t* bases[] = {
        L"ProgramFiles", L"ProgramFiles(x86)", L"ProgramW6432",
        L"LOCALAPPDATA", L"USERPROFILE", L"SystemDrive",
    };
    static const wchar_t* subdirs[] = {
        L"msys64\\mingw64", L"msys2\\mingw64", L"mingw64",
        L"Programs\\msys64\\mingw64", L"Programs\\mingw64",
        L"msys64", L"msys2",
    };
    for (auto* base_name : bases) {
        std::wstring base = normalize_path(get_env(base_name));
        if (base.empty()) continue;
        for (auto* sub : subdirs) {
            std::wstring cand = base + L"\\" + sub;
            std::wstring got = ok(cand, L"common-path");
            if (!got.empty()) return got;
            if (iequals(sub, L"msys64") || iequals(sub, L"msys2")) {
                got = ok(cand + L"\\mingw64", L"common-path");
                if (!got.empty()) return got;
            }
        }
    }
    return L"";
}

std::wstring read_reg_install_location(HKEY root, const std::wstring& product_code) {
    std::wstring key = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\" + product_code;
    HKEY hk = nullptr;
    if (RegOpenKeyExW(root, key.c_str(), 0, KEY_READ | KEY_WOW64_64KEY, &hk) != ERROR_SUCCESS) {
        return L"";
    }
    wchar_t buf[2048];
    DWORD type = 0;
    DWORD size = sizeof(buf);
    std::wstring out;
    if (RegQueryValueExW(hk, L"InstallLocation", nullptr, &type, reinterpret_cast<LPBYTE>(buf), &size) ==
            ERROR_SUCCESS &&
        (type == REG_SZ || type == REG_EXPAND_SZ)) {
        size_t n = size / sizeof(wchar_t);
        while (n > 0 && buf[n - 1] == L'\0') --n;
        out.assign(buf, n);
    }
    RegCloseKey(hk);
    return out;
}

std::wstring recorded_install_location(MSIHANDLE h) {
    std::wstring code = prop_get(h, L"ProductCode");
    if (code.empty()) return L"";
    std::wstring v = read_reg_install_location(HKEY_LOCAL_MACHINE, code);
    if (v.empty()) v = read_reg_install_location(HKEY_CURRENT_USER, code);
    return v;
}

bool pick_folder(const std::wstring& initial, std::wstring& out) {
    out.clear();
    HRESULT hr_init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    bool did_init = SUCCEEDED(hr_init);

    IFileOpenDialog* dlg = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_IFileOpenDialog, reinterpret_cast<void**>(&dlg));
    if (SUCCEEDED(hr) && dlg) {
        DWORD opts = 0;
        if (SUCCEEDED(dlg->GetOptions(&opts))) {
            dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
        }
        dlg->SetTitle(L"选择 MinGW-w64 根目录（包含 bin、include、lib）");
        if (!initial.empty()) {
            IShellItem* folder = nullptr;
            if (SUCCEEDED(SHCreateItemFromParsingName(initial.c_str(), nullptr, IID_IShellItem,
                                                      reinterpret_cast<void**>(&folder))) &&
                folder) {
                dlg->SetFolder(folder);
                folder->Release();
            }
        }
        if (SUCCEEDED(dlg->Show(GetActiveWindow()))) {
            IShellItem* result = nullptr;
            if (SUCCEEDED(dlg->GetResult(&result)) && result) {
                PWSTR path = nullptr;
                if (SUCCEEDED(result->GetDisplayName(SIGDN_FILESYSPATH, &path)) && path) {
                    out = path;
                    CoTaskMemFree(path);
                }
                result->Release();
            }
        }
        dlg->Release();
        if (did_init) CoUninitialize();
        return true;
    }

    // Fallback for systems where the Vista+ dialog is unavailable.
    wchar_t title[] = L"选择 MinGW-w64 根目录（包含 bin、include、lib）";
    wchar_t init_buf[2048];
    wcsncpy(init_buf, initial.c_str(), 2047);
    init_buf[2047] = L'\0';
    auto callback = [](HWND hwnd, UINT msg, LPARAM, LPARAM data) -> int {
        if (msg == BFFM_INITIALIZED && data != 0) {
            SendMessageW(hwnd, BFFM_SETSELECTIONW, TRUE, data);
        }
        return 0;
    };
    BROWSEINFOW bi = {};
    bi.hwndOwner = GetActiveWindow();
    bi.lpszTitle = title;
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_EDITBOX;
    bi.lpfn = callback;
    bi.lParam = reinterpret_cast<LPARAM>(init_buf);
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    if (pidl) {
        wchar_t path[MAX_PATH];
        if (SHGetPathFromIDListW(pidl, path)) out = path;
        CoTaskMemFree(pidl);
    }
    if (did_init) CoUninitialize();
    return true;
}

UINT do_detect(MSIHANDLE h) {
    std::wstring installed = prop_get(h, L"Installed");
    std::wstring remove = prop_get(h, L"REMOVE");
    bool maintenance = (installed == L"1" || !remove.empty());

    if (maintenance) {
        std::wstring rec = normalize_path(recorded_install_location(h));
        if (!rec.empty()) {
            prop_set(h, L"MINGW64_ROOT", rec);
            prop_set(h, L"MINGW_FOUND", L"1");
            prop_set(h, L"MINGW_VALID", L"1");
            prop_set(h, L"MINGW_ERROR", L"");
            log_msg(h, L"using recorded install location: " + rec);
            return ERROR_SUCCESS;
        }
    }

    std::wstring cur = prop_get(h, L"MINGW64_ROOT");
    if (!cur.empty()) {
        std::wstring resolved = resolve_root(cur);
        if (valid_root(resolved)) {
            prop_set(h, L"MINGW64_ROOT", resolved);
            prop_set(h, L"MINGW_FOUND", L"1");
            prop_set(h, L"MINGW_ERROR", L"");
            log_msg(h, L"using supplied MINGW64_ROOT: " + resolved);
            return ERROR_SUCCESS;
        }
    }

    std::wstring source;
    std::wstring root = detect_root(&source);
    if (!root.empty()) {
        prop_set(h, L"MINGW64_ROOT", root);
        prop_set(h, L"MINGW_FOUND", L"1");
        prop_set(h, L"MINGW_ERROR", L"");
        log_msg(h, L"detected MinGW-w64 root via " + source + L": " + root +
                   L" (MINGW_FOUND=" + prop_get(h, L"MINGW_FOUND") +
                   L", ROOT=" + prop_get(h, L"MINGW64_ROOT") + L")");
    } else {
        if (!cur.empty()) {
            prop_set(h, L"MINGW64_ROOT", normalize_path(cur));
        } else {
            prop_set(h, L"MINGW64_ROOT", L"");
        }
        prop_set(h, L"MINGW_FOUND", L"0");
        prop_set(h, L"MINGW_VALID", L"0");
        prop_set(h, L"MINGW_ERROR",
                 L"未自动检测到 MinGW-w64。请选择包含 bin\\g++.exe、include 和 lib 的目录（例如 C:\\msys64\\mingw64）。");
        log_msg(h, L"MinGW-w64 not found automatically");
    }
    return ERROR_SUCCESS;
}

}  // namespace

extern "C" __declspec(dllexport) UINT __stdcall DetectMingw64(MSIHANDLE hInstall) {
    return do_detect(hInstall);
}

extern "C" __declspec(dllexport) UINT __stdcall BrowseMingw64(MSIHANDLE hInstall) {
    std::wstring cur = resolve_root(prop_get(hInstall, L"MINGW64_ROOT"));
    std::wstring initial = valid_root(cur) ? cur : detect_root(nullptr);
    if (initial.empty()) {
        wchar_t win[MAX_PATH] = L"";
        if (GetWindowsDirectoryW(win, MAX_PATH) > 0) {
            initial = std::wstring(win).substr(0, 3);  // drive root, e.g. C:/
        }
    }
    std::wstring chosen;
    if (pick_folder(initial, chosen) && !chosen.empty()) {
        std::wstring root = resolve_root(chosen);
        if (valid_root(root)) {
            prop_set(hInstall, L"MINGW64_ROOT", root);
            prop_set(hInstall, L"MINGW_FOUND", L"1");
            prop_set(hInstall, L"MINGW_VALID", L"1");
            prop_set(hInstall, L"MINGW_ERROR", L"");
            log_msg(hInstall, L"selected MinGW-w64 root: " + root);
        } else {
            prop_set(hInstall, L"MINGW_ERROR",
                     L"所选目录不是有效的 MinGW-w64 根目录，请选择包含 bin\\g++.exe、include 和 lib 的目录。");
            MessageBoxW(GetActiveWindow(),
                        L"所选目录不是有效的 MinGW-w64 根目录。\n\n请选择包含 bin\\g++.exe、include 和 lib 的目录"
                        L"（例如 C:\\msys64\\mingw64）。",
                        L"mathanim 安装", MB_OK | MB_ICONWARNING);
        }
    }
    return ERROR_SUCCESS;
}

extern "C" __declspec(dllexport) UINT __stdcall ValidateTarget(MSIHANDLE hInstall) {
    std::wstring raw = prop_get(hInstall, L"MINGW64_ROOT");
    std::wstring root = resolve_root(raw);
    if (root.empty() || !valid_root(root)) {
        prop_set(hInstall, L"MINGW_VALID", L"0");
        prop_set(hInstall, L"MINGW_ERROR",
                 L"未找到有效的 MinGW-w64 目录。\n请选择包含 bin\\g++.exe、include 和 lib 的目录（例如 C:\\msys64\\mingw64）。");
        log_msg(hInstall, L"ValidateTarget failed for: " + normalize_path(raw));
        return ERROR_SUCCESS;
    }
    prop_set(hInstall, L"MINGW64_ROOT", root);
    prop_set(hInstall, L"MINGW_FOUND", L"1");
    prop_set(hInstall, L"MINGW_VALID", L"1");
    prop_set(hInstall, L"MINGW_ERROR", L"");
    prop_set(hInstall, L"ARPINSTALLLOCATION", root);
    log_msg(hInstall, L"target validated: " + root);
    return ERROR_SUCCESS;
}

extern "C" __declspec(dllexport) UINT __stdcall EnsureValidTarget(MSIHANDLE hInstall) {
    std::wstring valid = prop_get(hInstall, L"MINGW_VALID");
    std::wstring root = prop_get(hInstall, L"MINGW64_ROOT");
    if (valid == L"1" && !root.empty()) return ERROR_SUCCESS;
    std::wstring err = prop_get(hInstall, L"MINGW_ERROR");
    if (err.empty()) err = L"未找到有效的 MinGW-w64 目录。";
    log_msg(hInstall, L"aborting: " + err);
    return ERROR_INSTALL_FAILURE;
}
