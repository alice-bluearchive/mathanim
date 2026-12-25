// mathanim MinGW-w64 SDK installer / uninstaller for Windows (x64 and x86).
//
// A single self-contained console-subsystem executable:
//   * Default mode: GUI wizard (Win32 dialog, simplified Chinese) when an
//     interactive desktop is available; otherwise text mode on the terminal.
//   * --console / --silent: pure terminal installation (works without a
//     desktop, e.g. Windows Server Core, SSH shells, automated scripts).
//   * Auto-detects MinGW-w64 root from environment variables, PATH, registry
//     and common directories; asks the user interactively when not found.
//   * Installs only the slim SDK payload (22 headers, libmathanim.a,
//     libmathanim.dll.a, libmathanim.dll) into <root> and records a manifest
//     plus an uninstaller; uninstall removes only files listed in the manifest.
//
// Compile with -DMATHANIM_UNINSTALLER to produce the small uninstaller that
// is embedded into setup.exe and installed to <root>\share\mathanim.

#define _WIN32_WINNT 0x0601
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#include <commctrl.h>
#include <objbase.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#ifndef MATHANIM_UNINSTALLER
#include <winver.h>
#endif

#define WIDEN2(x) L##x
#define WIDEN(x)  WIDEN2(x)

#if defined(_WIN64)
#define TARGET_TRIPLET_A  "x86_64-w64-mingw32"
#define MINGW_DIR         L"mingw64"
#define MSYSTEM_TARGET    L"MINGW64"
#define TARGET_EDITION    L""
#define UNINSTALL_KEY     L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\MathanimMingw64Sdk"
#else
#define TARGET_TRIPLET_A  "i686-w64-mingw32"
#define MINGW_DIR         L"mingw32"
#define MSYSTEM_TARGET    L"MINGW32"
#define TARGET_EDITION    L" (x86)"
#define UNINSTALL_KEY     L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\MathanimMingw32Sdk"
#endif
#define TRIPLET_W         WIDEN(TARGET_TRIPLET_A)
#define EXAMPLE_ROOT      L"C:\\msys64\\" MINGW_DIR

#define APP_VERSION      L"0.1.0"
#define APP_TITLE        L"mathanim MinGW-w64 SDK"
#define MANIFEST_REL     L"share\\mathanim\\mingw64-sdk.manifest"
#define UNINSTALLER_REL  L"share\\mathanim\\uninstall.exe"

#define RES_PAYLOAD      101
#define RES_UNINSTALLER  102

#define IDD_SETUP        1000
#define IDC_TITLE        1001
#define IDC_INTRO        1002
#define IDC_ROOTLABEL    1003
#define IDC_ROOTEDIT     1004
#define IDC_BROWSE       1005
#define IDC_HINT         1006
#define IDC_STATUS       1007
#define IDC_ARCH         1008
#define IDC_INSTALL      1009
#define IDC_EXIT         1010

#define MAXP 4096

#ifndef MATHANIM_UNINSTALLER
static HINSTANCE g_hinst;
static HFONT g_title_font;
static int g_busy;
static wchar_t g_gui_root[MAXP];
static wchar_t g_gui_source[128];
static int g_gui_found;
#endif

/* ------------------------------------------------------------------ */
/* Small wide string helpers                                          */
/* ------------------------------------------------------------------ */

static void wcopy(wchar_t* dst, size_t cap, const wchar_t* src) {
    if (!dst || cap == 0) return;
    if (!src) { dst[0] = 0; return; }
    size_t i = 0;
    while (src[i] && i + 1 < cap) { dst[i] = src[i]; ++i; }
    dst[i] = 0;
}

static void wcat(wchar_t* dst, size_t cap, const wchar_t* src) {
    if (!dst || !src || cap == 0) return;
    size_t len = wcslen(dst);
    if (len + 1 >= cap) return;
    size_t i = 0;
    while (src[i] && len + i + 1 < cap) { dst[len + i] = src[i]; ++i; }
    dst[len + i] = 0;
}

static void wcat_int(wchar_t* dst, size_t cap, int value) {
    wchar_t tmp[32];
    swprintf(tmp, 32, L"%d", value);
    wcat(dst, cap, tmp);
}

static void trim_w(wchar_t* s) {
    if (!s) return;
    wchar_t* p = s;
    while (*p && (*p == L' ' || *p == L'\t' || *p == L'\r' || *p == L'\n')) ++p;
    if (p != s) memmove(s, p, (wcslen(p) + 1) * sizeof(wchar_t));
    size_t n = wcslen(s);
    while (n > 0 && (s[n - 1] == L' ' || s[n - 1] == L'\t' || s[n - 1] == L'\r' || s[n - 1] == L'\n')) {
        s[--n] = 0;
    }
}

static BOOL ieq_w(const wchar_t* a, const wchar_t* b) {
    if (!a || !b) return FALSE;
    while (*a && *b) {
        wchar_t ca = *a, cb = *b;
        if (ca >= L'A' && ca <= L'Z') ca = (wchar_t)(ca - L'A' + L'a');
        if (cb >= L'A' && cb <= L'Z') cb = (wchar_t)(cb - L'A' + L'a');
        if (ca != cb) return FALSE;
        ++a; ++b;
    }
    return *a == 0 && *b == 0;
}

static BOOL ends_with_ci(const wchar_t* s, const wchar_t* suffix) {
    size_t ls = wcslen(s), lf = wcslen(suffix);
    if (lf > ls) return FALSE;
    return ieq_w(s + ls - lf, suffix);
}

static BOOL is_windows_abs(const wchar_t* p) {
    if (!p) return FALSE;
    if (((p[0] >= L'A' && p[0] <= L'Z') || (p[0] >= L'a' && p[0] <= L'z')) &&
        p[1] == L':' && (p[2] == L'\\' || p[2] == L'/')) return TRUE;
    if (p[0] == L'\\' && p[1] == L'\\') return TRUE;
    return FALSE;
}

static BOOL dir_exists(const wchar_t* p) {
    if (!p || !*p) return FALSE;
    DWORD a = GetFileAttributesW(p);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

static BOOL file_exists(const wchar_t* p) {
    if (!p || !*p) return FALSE;
    DWORD a = GetFileAttributesW(p);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

static BOOL join_path(const wchar_t* a, const wchar_t* b, wchar_t* out, size_t cap) {
    if (!out || cap == 0) return FALSE;
    out[0] = 0;
    if (!a || !*a) { wcopy(out, cap, b ? b : L""); return wcslen(out) < cap - 1 || (out[0] && wcslen(out) == cap - 1); }
    wcopy(out, cap, a);
    size_t la = wcslen(out);
    if (la == 0) return FALSE;
    if (out[la - 1] != L'\\' && out[la - 1] != L'/') wcat(out, cap, L"\\");
    wcat(out, cap, b ? b : L"");
    return TRUE;
}

static wchar_t* get_env_alloc(const wchar_t* name) {
    DWORD n = GetEnvironmentVariableW(name, NULL, 0);
    if (n == 0) return NULL;
    wchar_t* buf = (wchar_t*)malloc((size_t)n * sizeof(wchar_t));
    if (!buf) return NULL;
    DWORD got = GetEnvironmentVariableW(name, buf, n);
    if (got == 0 || got >= n) { free(buf); return NULL; }
    trim_w(buf);
    if (!buf[0]) { free(buf); return NULL; }
    return buf;
}

static BOOL normalize_path(const wchar_t* in, wchar_t* out, size_t cap) {
    if (!in || !out || cap < 8) return FALSE;
    wchar_t tmp[MAXP];
    wcopy(tmp, MAXP, in);
    trim_w(tmp);
    size_t len = wcslen(tmp);
    if (len >= 2 && ((tmp[0] == L'"' && tmp[len - 1] == L'"') ||
                     (tmp[0] == L'\'' && tmp[len - 1] == L'\''))) {
        tmp[len - 1] = 0;
        memmove(tmp, tmp + 1, wcslen(tmp) * sizeof(wchar_t));
        trim_w(tmp);
    }
    wchar_t expanded[MAXP];
    DWORD need = ExpandEnvironmentStringsW(tmp, expanded, MAXP);
    if (need == 0 || need > MAXP) wcopy(expanded, MAXP, tmp);
    for (wchar_t* p = expanded; *p; ++p) {
        if (*p == L'/') *p = L'\\';
    }
    trim_w(expanded);
    len = wcslen(expanded);
    while (len > 3 && expanded[len - 1] == L'\\') expanded[--len] = 0;
    if (len == 2 && expanded[1] == L':') {
        expanded[2] = L'\\';
        expanded[3] = 0;
    }
    if (wcslen(expanded) + 1 > cap) return FALSE;
    wcopy(out, cap, expanded);
    return TRUE;
}

static BOOL valid_root(const wchar_t* root) {
    if (!root || !*root || !dir_exists(root)) return FALSE;
    wchar_t inc[MAXP], lib[MAXP];
    join_path(root, L"include", inc, MAXP);
    join_path(root, L"lib", lib, MAXP);
    if (!dir_exists(inc) || !dir_exists(lib)) return FALSE;

    static const wchar_t* markers[] = {
        L"g++.exe", TRIPLET_W L"-g++.exe",
        L"gcc.exe", TRIPLET_W L"-gcc.exe",
        TRIPLET_W L"-clang++.exe", TRIPLET_W L"-clang.exe",
        L"ld.exe", TRIPLET_W L"-ld.exe",
    };
    wchar_t p[MAXP];
    for (size_t i = 0; i < sizeof(markers) / sizeof(markers[0]); ++i) {
        join_path(root, L"bin", p, MAXP);
        wcat(p, MAXP, L"\\");
        wcat(p, MAXP, markers[i]);
        if (file_exists(p)) return TRUE;
    }

    // llvm-mingw / sysroot layout: the compiler may live in the parent prefix's bin.
    wchar_t parent[MAXP];
    wcopy(parent, MAXP, root);
    size_t plen = wcslen(parent);
    while (plen > 0 && parent[plen - 1] != L'\\') --plen;
    if (plen > 0) {
        while (plen > 0 && parent[plen - 1] == L'\\') --plen;
        parent[plen] = 0;
    }
    if (plen > 0) {
        wchar_t bin[MAXP];
        join_path(parent, L"bin", bin, MAXP);
        static const wchar_t* pmarkers[] = {
            TRIPLET_W L"-g++.exe", TRIPLET_W L"-gcc.exe",
            TRIPLET_W L"-clang++.exe", TRIPLET_W L"-clang.exe",
        };
        for (size_t i = 0; i < sizeof(pmarkers) / sizeof(pmarkers[0]); ++i) {
            join_path(bin, pmarkers[i], p, MAXP);
            if (file_exists(p)) return TRUE;
        }
    }

    wchar_t t[MAXP];
    join_path(root, TRIPLET_W L"\\lib", t, MAXP);
    if (dir_exists(t)) return TRUE;
    join_path(root, TRIPLET_W L"\\include", t, MAXP);
    if (dir_exists(t)) return TRUE;
    return FALSE;
}

static BOOL resolve_root(const wchar_t* in, wchar_t* out, size_t cap) {
    wchar_t s[MAXP];
    if (!normalize_path(in, s, MAXP)) return FALSE;
    if (!s[0]) { out[0] = 0; return TRUE; }
    if (valid_root(s)) { wcopy(out, cap, s); return TRUE; }

    static const wchar_t* suffixes[] = {
        L"\\include\\mathanim", L"\\include", L"\\bin", L"\\lib",
    };
    for (size_t i = 0; i < sizeof(suffixes) / sizeof(suffixes[0]); ++i) {
        if (ends_with_ci(s, suffixes[i])) {
            size_t n = wcslen(s) - wcslen(suffixes[i]);
            wchar_t parent[MAXP];
            if (n >= MAXP) n = MAXP - 1;
            memcpy(parent, s, n * sizeof(wchar_t));
            parent[n] = 0;
            while (n > 3 && parent[n - 1] == L'\\') parent[--n] = 0;
            if (valid_root(parent)) { wcopy(out, cap, parent); return TRUE; }
        }
    }
    wcopy(out, cap, s);
    return TRUE;
}

static BOOL next_path_part(const wchar_t** cursor, wchar_t* out, size_t cap) {
    const wchar_t* p = *cursor;
    if (!p || !*p) return FALSE;
    const wchar_t* sep = wcschr(p, L';');
    size_t n = sep ? (size_t)(sep - p) : wcslen(p);
    if (n >= cap) n = cap - 1;
    memcpy(out, p, n * sizeof(wchar_t));
    out[n] = 0;
    *cursor = sep ? sep + 1 : p + wcslen(p);
    return TRUE;
}

static BOOL find_msys_root_hint(wchar_t* out, size_t cap);

static BOOL try_root_candidate(const wchar_t* raw_in, const wchar_t* src,
                               wchar_t* out, size_t cap,
                               wchar_t* src_out, size_t src_cap) {
    if (!raw_in) return FALSE;
    wchar_t raw[MAXP];
    wcopy(raw, MAXP, raw_in);
    trim_w(raw);
    if (!raw[0]) return FALSE;

    if (raw[0] == L'/') {
        // MSYS2-style POSIX value such as /mingw64 or /mingw32
        wchar_t msys[MAXP], rel[MAXP], cand[MAXP], r[MAXP];
        if (!find_msys_root_hint(msys, MAXP)) return FALSE;
        size_t n = 0;
        const wchar_t* p = raw;
        while (*p == L'/' && n + 1 < MAXP) rel[n++] = L'\\', ++p;
        while (*p && n + 1 < MAXP) {
            rel[n++] = (*p == L'/') ? L'\\' : *p;
            ++p;
        }
        rel[n] = 0;
        join_path(msys, rel, cand, MAXP);
        resolve_root(cand, r, MAXP);
        if (valid_root(r)) { wcopy(out, cap, r); if (src_out) wcopy(src_out, src_cap, src); return TRUE; }
        join_path(msys, MINGW_DIR, cand, MAXP);
        resolve_root(cand, r, MAXP);
        if (valid_root(r)) { wcopy(out, cap, r); if (src_out) wcopy(src_out, src_cap, src); return TRUE; }
        return FALSE;
    }

    wchar_t norm[MAXP];
    if (!normalize_path(raw, norm, MAXP)) return FALSE;
    if (!is_windows_abs(norm)) return FALSE;
    wchar_t r[MAXP];
    resolve_root(norm, r, MAXP);
    if (valid_root(r)) { wcopy(out, cap, r); if (src_out) wcopy(src_out, src_cap, src); return TRUE; }
    wchar_t sub[MAXP];
    join_path(norm, MINGW_DIR, sub, MAXP);
    resolve_root(sub, r, MAXP);
    if (valid_root(r)) { wcopy(out, cap, r); if (src_out) wcopy(src_out, src_cap, src); return TRUE; }
    return FALSE;
}

static BOOL find_msys_root_hint(wchar_t* out, size_t cap) {
    static const wchar_t* envs[] = {
        L"MSYS2_ROOT", L"MSYS2_HOME", L"MSYS2_DIR", L"MSYS_HOME", L"MSYS_ROOT",
    };
    for (size_t i = 0; i < sizeof(envs) / sizeof(envs[0]); ++i) {
        wchar_t* v = get_env_alloc(envs[i]);
        if (!v) continue;
        wchar_t n[MAXP];
        normalize_path(v, n, MAXP);
        free(v);
        wchar_t sub[MAXP];
        join_path(n, MINGW_DIR, sub, MAXP);
        if (dir_exists(sub)) { wcopy(out, cap, n); return TRUE; }
        if (dir_exists(n)) { wcopy(out, cap, n); return TRUE; }
    }

    wchar_t* path = get_env_alloc(L"PATH");
    if (path) {
        const wchar_t* cursor = path;
        wchar_t item[MAXP];
        while (next_path_part(&cursor, item, MAXP)) {
            trim_w(item);
            size_t len = wcslen(item);
            if (len >= 2 && item[0] == L'"' && item[len - 1] == L'"') {
                item[len - 1] = 0;
                memmove(item, item + 1, wcslen(item) * sizeof(wchar_t));
                trim_w(item);
            }
            for (wchar_t* p = item; *p; ++p) if (*p == L'/') *p = L'\\';
            while (wcslen(item) > 3 && item[wcslen(item) - 1] == L'\\') item[wcslen(item) - 1] = 0;
            static const wchar_t* tails[] = {
                L"\\usr\\bin", L"\\" MINGW_DIR L"\\bin",
                L"\\ucrt64\\bin", L"\\clang64\\bin",
            };
            for (size_t i = 0; i < sizeof(tails) / sizeof(tails[0]); ++i) {
                if (ends_with_ci(item, tails[i])) {
                    size_t n = wcslen(item) - wcslen(tails[i]);
                    wchar_t root[MAXP];
                    memcpy(root, item, n * sizeof(wchar_t));
                    root[n] = 0;
                    if (dir_exists(root)) { wcopy(out, cap, root); free(path); return TRUE; }
                }
            }
        }
        free(path);
    }

    DWORD need = GetLogicalDriveStringsW(0, NULL);
    if (need > 0) {
        wchar_t* drives = (wchar_t*)malloc((need + 2) * sizeof(wchar_t));
        if (drives && GetLogicalDriveStringsW(need, drives) > 0) {
            for (const wchar_t* d = drives; *d; d += wcslen(d) + 1) {
                wchar_t cand[MAXP], sub[MAXP];
                join_path(d, L"msys64", cand, MAXP);
                join_path(cand, MINGW_DIR, sub, MAXP);
                if (dir_exists(sub)) { wcopy(out, cap, cand); free(drives); return TRUE; }
                join_path(d, L"msys2", cand, MAXP);
                join_path(cand, MINGW_DIR, sub, MAXP);
                if (dir_exists(sub)) { wcopy(out, cap, cand); free(drives); return TRUE; }
                join_path(d, L"tools\\msys64", cand, MAXP);
                join_path(cand, MINGW_DIR, sub, MAXP);
                if (dir_exists(sub)) { wcopy(out, cap, cand); free(drives); return TRUE; }
            }
        }
        free(drives);
    }
    return FALSE;
}

static BOOL detect_root(const wchar_t* override, wchar_t* out, size_t cap,
                        wchar_t* src_out, size_t src_cap) {
    if (override && *override) {
        return try_root_candidate(override, L"参数 --root", out, cap, src_out, src_cap);
    }

    static const wchar_t* env_order[] = {
        L"MATHANIM_MINGW64_ROOT", L"MINGW64_ROOT", L"MINGW64_HOME", L"MINGW_HOME",
        L"MINGW_ROOT", L"MINGW64_PREFIX", L"MINGW_PREFIX", L"MSYSTEM_PREFIX",
        L"MSYS2_ROOT", L"MSYS2_HOME", L"MSYS2_DIR", L"MSYS_HOME", L"MSYS_ROOT",
    };
    for (size_t i = 0; i < sizeof(env_order) / sizeof(env_order[0]); ++i) {
        wchar_t* v = get_env_alloc(env_order[i]);
        if (!v) continue;
        BOOL ok = try_root_candidate(v, env_order[i], out, cap, src_out, src_cap);
        free(v);
        if (ok) return TRUE;
    }

    wchar_t* msystem = get_env_alloc(L"MSYSTEM");
    if (msystem) {
        BOOL is64 = ieq_w(msystem, MSYSTEM_TARGET);
        free(msystem);
        if (is64) {
            wchar_t msys[MAXP], cand[MAXP], r[MAXP];
            if (find_msys_root_hint(msys, MAXP)) {
                join_path(msys, MINGW_DIR, cand, MAXP);
                resolve_root(cand, r, MAXP);
                if (valid_root(r)) {
                    wcopy(out, cap, r);
                    if (src_out) wcopy(src_out, src_cap, L"MSYSTEM");
                    return TRUE;
                }
            }
        }
    }

    wchar_t* path = get_env_alloc(L"PATH");
    if (path) {
        const wchar_t* cursor = path;
        wchar_t item[MAXP];
        while (next_path_part(&cursor, item, MAXP)) {
            trim_w(item);
            size_t len = wcslen(item);
            if (len >= 2 && item[0] == L'"' && item[len - 1] == L'"') {
                item[len - 1] = 0;
                memmove(item, item + 1, wcslen(item) * sizeof(wchar_t));
                trim_w(item);
            }
            for (wchar_t* p = item; *p; ++p) if (*p == L'/') *p = L'\\';
            while (wcslen(item) > 3 && item[wcslen(item) - 1] == L'\\') item[wcslen(item) - 1] = 0;
            wchar_t root[MAXP], r[MAXP];
            BOOL got = FALSE;
            if (ends_with_ci(item, L"\\bin")) {
                size_t n = wcslen(item) - 4;
                if (n < MAXP) {
                    memcpy(root, item, n * sizeof(wchar_t));
                    root[n] = 0;
                    resolve_root(root, r, MAXP);
                    if (valid_root(r)) { wcopy(out, cap, r); got = TRUE; }
                }
            } else if (ends_with_ci(item, L"\\usr\\bin")) {
                size_t n = wcslen(item) - 8;
                if (n < MAXP) {
                    memcpy(root, item, n * sizeof(wchar_t));
                    root[n] = 0;
                    wchar_t cand[MAXP];
                    join_path(root, MINGW_DIR, cand, MAXP);
                    resolve_root(cand, r, MAXP);
                    if (valid_root(r)) { wcopy(out, cap, r); got = TRUE; }
                }
            }
            if (got) {
                if (src_out) wcopy(src_out, src_cap, L"PATH");
                free(path);
                return TRUE;
            }
        }
        free(path);
    }

    static const wchar_t* rels[] = {
        L"msys64\\" MINGW_DIR, L"msys2\\" MINGW_DIR, MINGW_DIR,
        L"tools\\msys64\\" MINGW_DIR, L"dev\\msys64\\" MINGW_DIR,
    };
    DWORD need = GetLogicalDriveStringsW(0, NULL);
    if (need > 0) {
        wchar_t* drives = (wchar_t*)malloc((need + 2) * sizeof(wchar_t));
        if (drives && GetLogicalDriveStringsW(need, drives) > 0) {
            for (const wchar_t* d = drives; *d; d += wcslen(d) + 1) {
                for (size_t i = 0; i < sizeof(rels) / sizeof(rels[0]); ++i) {
                    wchar_t cand[MAXP], r[MAXP];
                    join_path(d, rels[i], cand, MAXP);
                    resolve_root(cand, r, MAXP);
                    if (valid_root(r)) {
                        wcopy(out, cap, r);
                        if (src_out) wcopy(src_out, src_cap, L"常见目录");
                        free(drives);
                        return TRUE;
                    }
                }
            }
        }
        free(drives);
    }

    static const wchar_t* bases[] = {
        L"ProgramFiles", L"ProgramFiles(x86)", L"ProgramW6432",
        L"LOCALAPPDATA", L"USERPROFILE", L"SystemDrive",
    };
    static const wchar_t* subdirs[] = {
        L"msys64\\" MINGW_DIR, L"msys2\\" MINGW_DIR, MINGW_DIR,
        L"Programs\\msys64\\" MINGW_DIR, L"Programs\\" MINGW_DIR,
        L"msys64", L"msys2",
    };
    for (size_t i = 0; i < sizeof(bases) / sizeof(bases[0]); ++i) {
        wchar_t* base_raw = get_env_alloc(bases[i]);
        if (!base_raw) continue;
        wchar_t base[MAXP];
        normalize_path(base_raw, base, MAXP);
        free(base_raw);
        if (!base[0]) continue;
        for (size_t j = 0; j < sizeof(subdirs) / sizeof(subdirs[0]); ++j) {
            wchar_t cand[MAXP], r[MAXP];
            join_path(base, subdirs[j], cand, MAXP);
            resolve_root(cand, r, MAXP);
            if (valid_root(r)) {
                wcopy(out, cap, r);
                if (src_out) wcopy(src_out, src_cap, L"常见目录");
                return TRUE;
            }
            if (ieq_w(subdirs[j], L"msys64") || ieq_w(subdirs[j], L"msys2")) {
                join_path(cand, MINGW_DIR, cand, MAXP);
                resolve_root(cand, r, MAXP);
                if (valid_root(r)) {
                    wcopy(out, cap, r);
                    if (src_out) wcopy(src_out, src_cap, L"常见目录");
                    return TRUE;
                }
            }
        }
    }
    return FALSE;
}

/* ------------------------------------------------------------------ */
/* Registry helpers                                                   */
/* ------------------------------------------------------------------ */

static BOOL reg_read_str(HKEY root, const wchar_t* subkey, const wchar_t* name,
                         wchar_t* out, size_t cap) {
    HKEY hk = NULL;
    if (RegOpenKeyExW(root, subkey, 0, KEY_READ | KEY_WOW64_64KEY, &hk) != ERROR_SUCCESS) return FALSE;
    DWORD type = 0, size = (DWORD)(cap * sizeof(wchar_t));
    LONG rc = RegQueryValueExW(hk, name, NULL, &type, (LPBYTE)out, &size);
    RegCloseKey(hk);
    if (rc != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ)) return FALSE;
    out[cap - 1] = 0;
    size_t n = wcslen(out);
    while (n > 0 && (out[n - 1] == L'\r' || out[n - 1] == L'\n' || out[n - 1] == L' ')) out[--n] = 0;
    return TRUE;
}

static BOOL get_recorded_root(wchar_t* out, size_t cap) {
    wchar_t v[MAXP];
    for (int i = 0; i < 2; ++i) {
        HKEY root = i == 0 ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
        if (reg_read_str(root, UNINSTALL_KEY, L"InstallLocation", v, MAXP) && v[0]) {
            wchar_t r[MAXP];
            resolve_root(v, r, MAXP);
            if (valid_root(r)) { wcopy(out, cap, r); return TRUE; }
        }
    }
    return FALSE;
}

static void register_uninstall(const wchar_t* root) {
    wchar_t unins[MAXP];
    join_path(root, L"share\\mathanim\\uninstall.exe", unins, MAXP);
    HKEY hk = NULL;
    LONG rc = RegCreateKeyExW(HKEY_LOCAL_MACHINE, UNINSTALL_KEY, 0, NULL, 0,
                              KEY_WRITE | KEY_WOW64_64KEY, NULL, &hk, NULL);
    if (rc != ERROR_SUCCESS) {
        rc = RegCreateKeyExW(HKEY_CURRENT_USER, UNINSTALL_KEY, 0, NULL, 0,
                             KEY_WRITE, NULL, &hk, NULL);
    }
    if (rc != ERROR_SUCCESS || !hk) return;

    wchar_t display[MAXP];
    wcopy(display, MAXP, APP_TITLE L" " APP_VERSION TARGET_EDITION);
    wchar_t unins_cmd[MAXP];
    unins_cmd[0] = L'"';
    unins_cmd[1] = 0;
    wcat(unins_cmd, MAXP, unins);
    wcat(unins_cmd, MAXP, L"\"");
    const wchar_t* valstrs[][2] = {
        { L"DisplayName", display },
        { L"DisplayVersion", APP_VERSION },
        { L"Publisher", L"alice-bluearchive" },
        { L"InstallLocation", root },
        { L"UninstallString", unins_cmd },
        { L"DisplayIcon", unins },
    };
    for (size_t i = 0; i < sizeof(valstrs) / sizeof(valstrs[0]); ++i) {
        RegSetValueExW(hk, valstrs[i][0], 0, REG_SZ,
                       (const BYTE*)valstrs[i][1],
                       (DWORD)((wcslen(valstrs[i][1]) + 1) * sizeof(wchar_t)));
    }
    DWORD one = 1;
    RegSetValueExW(hk, L"NoModify", 0, REG_DWORD, (const BYTE*)&one, sizeof(one));
    RegSetValueExW(hk, L"NoRepair", 0, REG_DWORD, (const BYTE*)&one, sizeof(one));
    DWORD order = 0;
    RegSetValueExW(hk, L"InstallOrder", 0, REG_DWORD, (const BYTE*)&order, sizeof(order));
    RegCloseKey(hk);
}

static void unregister_uninstall(void) {
    RegDeleteTreeW(HKEY_LOCAL_MACHINE, UNINSTALL_KEY);
    RegDeleteKeyExW(HKEY_LOCAL_MACHINE, UNINSTALL_KEY, KEY_WOW64_64KEY, 0);
    RegDeleteTreeW(HKEY_CURRENT_USER, UNINSTALL_KEY);
    RegDeleteKeyExW(HKEY_CURRENT_USER, UNINSTALL_KEY, KEY_WOW64_64KEY, 0);
}

/* ------------------------------------------------------------------ */
/* Payload handling                                                   */
/* ------------------------------------------------------------------ */

typedef struct {
    const unsigned char* data;
    size_t len;
} Blob;

static BOOL load_resource_blob(int id, Blob* out) {
    out->data = NULL;
    out->len = 0;
    HRSRC res = FindResourceW(NULL, MAKEINTRESOURCEW(id), MAKEINTRESOURCEW(10));
    if (!res) return FALSE;
    HGLOBAL h = LoadResource(NULL, res);
    if (!h) return FALSE;
    void* p = LockResource(h);
    DWORD sz = SizeofResource(NULL, res);
    if (!p || sz == 0) return FALSE;
    out->data = (const unsigned char*)p;
    out->len = (size_t)sz;
    return TRUE;
}

static unsigned int rd_u16(const unsigned char* p) {
    return (unsigned int)p[0] | ((unsigned int)p[1] << 8);
}

static unsigned int rd_u32(const unsigned char* p) {
    return (unsigned int)p[0] | ((unsigned int)p[1] << 8) |
           ((unsigned int)p[2] << 16) | ((unsigned int)p[3] << 24);
}

typedef struct {
    wchar_t** items;
    size_t count;
    size_t cap;
} WList;

static void wlist_free(WList* l) {
    if (!l) return;
    for (size_t i = 0; i < l->count; ++i) free(l->items[i]);
    free(l->items);
    l->items = NULL;
    l->count = 0;
    l->cap = 0;
}

static BOOL wlist_add(WList* l, const wchar_t* s) {
    if (l->count == l->cap) {
        size_t ncap = l->cap ? l->cap * 2 : 32;
        wchar_t** ni = (wchar_t**)realloc(l->items, ncap * sizeof(wchar_t*));
        if (!ni) return FALSE;
        l->items = ni;
        l->cap = ncap;
    }
    size_t n = wcslen(s) + 1;
    wchar_t* cp = (wchar_t*)malloc(n * sizeof(wchar_t));
    if (!cp) return FALSE;
    memcpy(cp, s, n * sizeof(wchar_t));
    l->items[l->count++] = cp;
    return TRUE;
}

static BOOL write_file_bytes(const wchar_t* path, const void* data, size_t len) {
    if (file_exists(path)) SetFileAttributesW(path, FILE_ATTRIBUTE_NORMAL);
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return FALSE;
    const unsigned char* p = (const unsigned char*)data;
    BOOL ok = TRUE;
    while (len > 0) {
        DWORD chunk = len > 0x100000 ? 0x100000 : (DWORD)len;
        DWORD wrote = 0;
        if (!WriteFile(h, p, chunk, &wrote, NULL) || wrote != chunk) { ok = FALSE; break; }
        p += chunk;
        len -= chunk;
    }
    CloseHandle(h);
    return ok;
}

static BOOL ensure_parent_dirs(const wchar_t* root, const wchar_t* rel_backslash, wchar_t* full, size_t cap) {
    if (!join_path(root, rel_backslash, full, cap)) return FALSE;
    size_t root_len = wcslen(root);
    for (wchar_t* p = full + root_len; *p; ++p) {
        if (*p == L'\\') {
            *p = 0;
            if (!dir_exists(full)) {
                if (!CreateDirectoryW(full, NULL)) {
                    DWORD e = GetLastError();
                    if (e != ERROR_ALREADY_EXISTS) { *p = L'\\'; return FALSE; }
                }
            }
            *p = L'\\';
        }
    }
    return TRUE;
}

static BOOL validate_rel_path(const wchar_t* rel) {
    if (!rel || !*rel) return FALSE;
    if (rel[0] == L'\\' || rel[0] == L'/' || wcschr(rel, L':')) return FALSE;
    if (!(wcsncmp(rel, L"include/", 8) == 0 || wcsncmp(rel, L"lib/", 4) == 0 ||
          wcsncmp(rel, L"bin/", 4) == 0)) return FALSE;
    const wchar_t* p = rel;
    while (*p) {
        const wchar_t* slash = wcschr(p, L'/');
        size_t n = slash ? (size_t)(slash - p) : wcslen(p);
        if ((n == 2 && p[0] == L'.' && p[1] == L'.') || (n == 1 && p[0] == L'.') || n == 0) {
            return FALSE;
        }
        if (!slash) break;
        p = slash + 1;
    }
    return TRUE;
}

static BOOL utf8_to_wide(const unsigned char* s, int len, wchar_t* out, size_t cap) {
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char*)s, len, out, (int)cap - 1);
    if (n <= 0) {
        n = MultiByteToWideChar(CP_ACP, 0, (const char*)s, len, out, (int)cap - 1);
        if (n <= 0) return FALSE;
    }
    out[n] = 0;
    return TRUE;
}

static BOOL write_test_dir(const wchar_t* dir) {
    if (!dir_exists(dir)) return FALSE;
    wchar_t probe[MAXP];
    swprintf(probe, MAXP, L"%ls\\.mathanim_write_test_%lu.tmp", dir, (unsigned long)GetCurrentProcessId());
    HANDLE h = CreateFileW(probe, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_TEMPORARY, NULL);
    if (h == INVALID_HANDLE_VALUE) return FALSE;
    CloseHandle(h);
    DeleteFileW(probe);
    return TRUE;
}

static BOOL do_install_files(const wchar_t* root, wchar_t* err, size_t errcap, int* count_out) {
    wchar_t inc[MAXP], lib[MAXP], bin[MAXP];
    join_path(root, L"include", inc, MAXP);
    join_path(root, L"lib", lib, MAXP);
    join_path(root, L"bin", bin, MAXP);
    BOOL writable = write_test_dir(inc) && write_test_dir(lib);
    if (dir_exists(bin)) writable = writable && write_test_dir(bin);
    else writable = writable && write_test_dir(root);
    if (!writable) {
        wcopy(err, errcap, L"没有写入目标目录的权限：");
        wcat(err, errcap, root);
        wcat(err, errcap, L"\n\n请以管理员身份运行本程序，或选择有写入权限的 MinGW-w64 根目录。");
        return FALSE;
    }

    Blob blob;
    if (!load_resource_blob(RES_PAYLOAD, &blob)) {
        wcopy(err, errcap, L"安装程序内部缺少载荷数据。");
        return FALSE;
    }
    if (blob.len < 12 || memcmp(blob.data, "MATHANIM", 8) != 0) {
        wcopy(err, errcap, L"安装载荷格式无效。");
        return FALSE;
    }
    unsigned int count = rd_u32(blob.data + 8);
    if (count == 0 || count > 1000) {
        wcopy(err, errcap, L"安装载荷文件数量无效。");
        return FALSE;
    }

    WList installed = {0};
    BOOL ok = TRUE;
    wchar_t fail_path[MAXP];
    fail_path[0] = 0;

    size_t pos = 12;
    for (unsigned int i = 0; i < count && ok; ++i) {
        if (pos + 2 > blob.len) { ok = FALSE; break; }
        unsigned int plen = rd_u16(blob.data + pos);
        pos += 2;
        if (pos + plen + 4 > blob.len) { ok = FALSE; break; }
        wchar_t rel[MAXP];
        if (!utf8_to_wide(blob.data + pos, (int)plen, rel, MAXP) || !validate_rel_path(rel)) {
            ok = FALSE;
            break;
        }
        pos += plen;
        unsigned int dlen = rd_u32(blob.data + pos);
        pos += 4;
        if (pos + dlen > blob.len) { ok = FALSE; break; }

        wchar_t rel_back[MAXP];
        wcopy(rel_back, MAXP, rel);
        for (wchar_t* p = rel_back; *p; ++p) if (*p == L'/') *p = L'\\';
        wchar_t full[MAXP];
        if (!ensure_parent_dirs(root, rel_back, full, MAXP) ||
            !write_file_bytes(full, blob.data + pos, dlen)) {
            wcopy(fail_path, MAXP, rel);
            ok = FALSE;
            break;
        }
        if (!wlist_add(&installed, rel)) { ok = FALSE; break; }
        pos += dlen;
    }

    if (ok) {
        Blob unins;
        if (!load_resource_blob(RES_UNINSTALLER, &unins)) {
            wcopy(err, errcap, L"安装程序内部缺少卸载程序。");
            ok = FALSE;
        } else {
            wchar_t full[MAXP];
            if (!ensure_parent_dirs(root, L"share\\mathanim\\uninstall.exe", full, MAXP) ||
                !write_file_bytes(full, unins.data, unins.len)) {
                wcopy(fail_path, MAXP, L"share\\mathanim\\uninstall.exe");
                ok = FALSE;
            }
        }
    }

    if (ok) {
        wchar_t manifest[MAXP];
        /* Build UTF-8 manifest content. */
        size_t cap = installed.count * 64 + 64;
        char* text = (char*)malloc(cap);
        size_t used = 0;
        if (!text) {
            ok = FALSE;
            wcopy(err, errcap, L"内存不足。");
        } else {
            text[0] = 0;
            for (size_t i = 0; i < installed.count; ++i) {
                int n = WideCharToMultiByte(CP_UTF8, 0, installed.items[i], -1, NULL, 0, NULL, NULL);
                if (n <= 1) continue;
                if (used + (size_t)n + 2 > cap) {
                    cap = (used + (size_t)n + 2) * 2;
                    char* nt = (char*)realloc(text, cap);
                    if (!nt) { free(text); text = NULL; ok = FALSE; break; }
                    text = nt;
                }
                WideCharToMultiByte(CP_UTF8, 0, installed.items[i], -1, text + used, (int)(cap - used), NULL, NULL);
                used += (size_t)n - 1;
                text[used++] = '\n';
                text[used] = 0;
            }
            if (ok) {
                if (!ensure_parent_dirs(root, MANIFEST_REL, manifest, MAXP) ||
                    !write_file_bytes(manifest, text, used)) {
                    ok = FALSE;
                    wcopy(fail_path, MAXP, MANIFEST_REL);
                }
            }
            free(text);
        }
    }

    if (ok) {
        register_uninstall(root);
        if (count_out) *count_out = (int)installed.count;
    } else {
        if (fail_path[0]) {
            wcopy(err, errcap, L"写入文件失败：");
            wcat(err, errcap, fail_path);
            wcat(err, errcap, L"\n\n请检查目录权限或使用管理员身份运行。");
        } else if (!err[0]) {
            wcopy(err, errcap, L"安装失败：载荷数据损坏或不完整。");
        }
    }
    wlist_free(&installed);
    return ok;
}

/* ------------------------------------------------------------------ */
/* Uninstall                                                          */
/* ------------------------------------------------------------------ */

static void schedule_self_delete(const wchar_t* self) {
    // Copy ourselves to %TEMP% and let that helper wait for our process to
    // exit, then delete the installed uninstall.exe. This avoids relying on
    // cmd.exe/ping and works even when the install directory is read-only
    // while the uninstaller image is still mapped.
    wchar_t tmpdir[MAXP], tmppath[MAXP];
    if (GetTempPathW(MAXP, tmpdir) > 0) {
        swprintf(tmppath, MAXP, L"%lsmathanim-uninstall-%lu.exe", tmpdir, (unsigned long)GetCurrentProcessId());
        if (CopyFileW(self, tmppath, FALSE)) {
            wchar_t cmd[MAXP * 2];
            cmd[0] = L'"';
            cmd[1] = 0;
            wcat(cmd, MAXP * 2, tmppath);
            wcat(cmd, MAXP * 2, L"\" --delete-target \"");
            wcat(cmd, MAXP * 2, self);
            wcat(cmd, MAXP * 2, L"\"");
            STARTUPINFOW si;
            PROCESS_INFORMATION pi;
            ZeroMemory(&si, sizeof(si));
            si.cb = sizeof(si);
            si.dwFlags = STARTF_USESHOWWINDOW;
            si.wShowWindow = SW_HIDE;
            ZeroMemory(&pi, sizeof(pi));
            if (CreateProcessW(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
                CloseHandle(pi.hThread);
                CloseHandle(pi.hProcess);
                return;
            }
            DeleteFileW(tmppath);
        }
    }
    MoveFileExW(self, NULL, MOVEFILE_DELAY_UNTIL_REBOOT);
}

static int perform_uninstall(const wchar_t* root, wchar_t* err, size_t errcap,
                             int* removed_out, BOOL schedule_self) {
    wchar_t manifest[MAXP];
    join_path(root, MANIFEST_REL, manifest, MAXP);
    if (!file_exists(manifest)) {
        wcopy(err, errcap, L"找不到安装清单：");
        wcat(err, errcap, manifest);
        wcat(err, errcap, L"\n该目录可能没有通过本安装器安装。");
        return -1;
    }

    HANDLE h = CreateFileW(manifest, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        wcopy(err, errcap, L"无法读取安装清单：");
        wcat(err, errcap, manifest);
        return -1;
    }
    LARGE_INTEGER fsize;
    if (!GetFileSizeEx(h, &fsize) || fsize.QuadPart < 0 || fsize.QuadPart > 8 * 1024 * 1024) {
        CloseHandle(h);
        wcopy(err, errcap, L"安装清单大小异常。");
        return -1;
    }
    size_t sz = (size_t)fsize.QuadPart;
    char* buf = (char*)malloc(sz + 1);
    if (!buf) {
        CloseHandle(h);
        wcopy(err, errcap, L"内存不足。");
        return -1;
    }
    DWORD got = 0;
    BOOL read_ok = ReadFile(h, buf, (DWORD)sz, &got, NULL);
    CloseHandle(h);
    if (!read_ok) {
        free(buf);
        wcopy(err, errcap, L"读取安装清单失败。");
        return -1;
    }
    buf[got] = 0;

    int removed = 0;
    char* line = buf;
    while (line && *line) {
        char* nl = strchr(line, '\n');
        if (nl) *nl = 0;
        size_t ll = strlen(line);
        while (ll > 0 && (line[ll - 1] == '\r' || line[ll - 1] == ' ' || line[ll - 1] == '\t')) line[--ll] = 0;
        if (ll > 0) {
            wchar_t rel[MAXP];
            if (utf8_to_wide((const unsigned char*)line, (int)ll, rel, MAXP)) {
                for (wchar_t* p = rel; *p; ++p) if (*p == L'/') *p = L'\\';
                wchar_t full[MAXP];
                if (join_path(root, rel, full, MAXP)) {
                    if (file_exists(full)) {
                        SetFileAttributesW(full, FILE_ATTRIBUTE_NORMAL);
                        if (DeleteFileW(full)) ++removed;
                    }
                }
            }
        }
        line = nl ? nl + 1 : NULL;
    }
    free(buf);

    wchar_t unins[MAXP];
    join_path(root, UNINSTALLER_REL, unins, MAXP);
    wchar_t self[MAXP];
    GetModuleFileNameW(NULL, self, MAXP);
    BOOL self_is_uninstaller = ieq_w(self, unins);
    if (!self_is_uninstaller) {
        if (file_exists(unins)) {
            SetFileAttributesW(unins, FILE_ATTRIBUTE_NORMAL);
            if (DeleteFileW(unins)) ++removed;
        }
    }
    if (file_exists(manifest)) {
        DeleteFileW(manifest);
        ++removed;
    }

    wchar_t d[MAXP];
    join_path(root, L"include\\mathanim\\math", d, MAXP); RemoveDirectoryW(d);
    join_path(root, L"include\\mathanim", d, MAXP); RemoveDirectoryW(d);
    join_path(root, L"share\\mathanim", d, MAXP); RemoveDirectoryW(d);
    join_path(root, L"share", d, MAXP); RemoveDirectoryW(d);
    join_path(root, L"bin", d, MAXP); RemoveDirectoryW(d);

    unregister_uninstall();
    if (removed_out) *removed_out = removed;
    if (schedule_self && self_is_uninstaller) schedule_self_delete(self);
    return 0;
}

/* ------------------------------------------------------------------ */
/* Console I/O                                                        */
/* ------------------------------------------------------------------ */

static HANDLE g_in, g_out, g_err;
static BOOL g_out_con, g_err_con, g_in_con;

static void console_init(void) {
    if (!GetConsoleWindow()) {
        if (!AttachConsole(ATTACH_PARENT_PROCESS)) {
            /* No console; stdout/stderr may still be pipes. */
        }
    }
    g_in = GetStdHandle(STD_INPUT_HANDLE);
    g_out = GetStdHandle(STD_OUTPUT_HANDLE);
    g_err = GetStdHandle(STD_ERROR_HANDLE);
    DWORD mode = 0;
    g_out_con = (g_out && g_out != INVALID_HANDLE_VALUE && GetConsoleMode(g_out, &mode));
    g_err_con = (g_err && g_err != INVALID_HANDLE_VALUE && GetConsoleMode(g_err, &mode));
    g_in_con = (g_in && g_in != INVALID_HANDLE_VALUE && GetConsoleMode(g_in, &mode));
}

static void write_handle_text(HANDLE h, BOOL is_con, const wchar_t* s) {
    if (!h || h == INVALID_HANDLE_VALUE || !s || !*s) return;
    size_t len = wcslen(s);
    if (is_con) {
        DWORD total = 0;
        while (total < len) {
            DWORD wrote = 0;
            DWORD chunk = (DWORD)((len - total) > 16000 ? 16000 : (len - total));
            if (!WriteConsoleW(h, s + total, chunk, &wrote, NULL) || wrote == 0) break;
            total += wrote;
        }
        return;
    }
    int need = WideCharToMultiByte(CP_UTF8, 0, s, (int)len, NULL, 0, NULL, NULL);
    if (need <= 0) return;
    char* buf = (char*)malloc((size_t)need);
    if (!buf) return;
    WideCharToMultiByte(CP_UTF8, 0, s, (int)len, buf, need, NULL, NULL);
    DWORD total = 0, wrote = 0;
    size_t total_need = (size_t)need;
    while (total < total_need) {
        if (!WriteFile(h, buf + total, (DWORD)(total_need - total), &wrote, NULL) || wrote == 0) break;
        total += wrote;
    }
    free(buf);
}

static void con_out(const wchar_t* s) { write_handle_text(g_out, g_out_con, s); }
static void con_err(const wchar_t* s) { write_handle_text(g_err, g_err_con, s); }
static void con_out_line(const wchar_t* s) { con_out(s); con_out(L"\n"); }
static void con_err_line(const wchar_t* s) { con_err(s); con_err(L"\n"); }

static int console_readline(wchar_t* buf, size_t cap) {
    if (!buf || cap < 2) return 0;
    buf[0] = 0;
    if (!g_in || g_in == INVALID_HANDLE_VALUE) return 0;
    if (g_in_con) {
        DWORD n = 0;
        if (!ReadConsoleW(g_in, buf, (DWORD)(cap - 1), &n, NULL)) return 0;
        buf[n] = 0;
        size_t len = wcslen(buf);
        while (len > 0 && (buf[len - 1] == L'\n' || buf[len - 1] == L'\r')) buf[--len] = 0;
        return 1;
    }
    char raw[4096];
    size_t n = 0;
    BOOL saw_line = FALSE;
    while (n + 1 < sizeof(raw)) {
        char c = 0;
        DWORD got = 0;
        if (!ReadFile(g_in, &c, 1, &got, NULL) || got == 0) break;
        if (c == '\n') { saw_line = TRUE; break; }
        if (c == '\r') continue;
        raw[n++] = c;
    }
    raw[n] = 0;
    if (!saw_line && n == 0) return 0;
    int wlen = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, raw, (int)n, buf, (int)cap - 1);
    if (wlen <= 0) wlen = MultiByteToWideChar(CP_ACP, 0, raw, (int)n, buf, (int)cap - 1);
    if (wlen < 0) wlen = 0;
    buf[wlen] = 0;
    trim_w(buf);
    return 1;
}

static int console_confirm(const wchar_t* question, int default_yes) {
    con_out(question);
    wchar_t ans[64];
    if (!console_readline(ans, 64)) return -1;
    trim_w(ans);
    if (!ans[0]) return default_yes;
    if (ieq_w(ans, L"y") || ieq_w(ans, L"yes")) return 1;
    if (ieq_w(ans, L"n") || ieq_w(ans, L"no")) return 0;
    if (ieq_w(ans, L"q") || ieq_w(ans, L"quit") || ieq_w(ans, L"exit")) return -1;
    return default_yes;
}

/* ------------------------------------------------------------------ */
/* Platform info                                                      */
/* ------------------------------------------------------------------ */

static const wchar_t* installer_arch(void) {
#if defined(_WIN64)
    return L"x64";
#elif defined(_M_IX86) || defined(__i386__)
    return L"x86";
#else
    return L"unknown";
#endif
}

static const wchar_t* device_arch(void) {
    SYSTEM_INFO si;
    GetNativeSystemInfo(&si);
    switch (si.wProcessorArchitecture) {
        case PROCESSOR_ARCHITECTURE_AMD64: return L"x64";
        case PROCESSOR_ARCHITECTURE_INTEL: return L"x86";
        case PROCESSOR_ARCHITECTURE_ARM64: return L"ARM64";
        case PROCESSOR_ARCHITECTURE_ARM: return L"ARM";
        default: return L"unknown";
    }
}

static void arch_line(wchar_t* out, size_t cap) {
    wcopy(out, cap, L"安装器架构: ");
    wcat(out, cap, installer_arch());
    wcat(out, cap, L"    设备架构: ");
    wcat(out, cap, device_arch());
}

static BOOL interactive_desktop_available(void) {
    HWINSTA ws = GetProcessWindowStation();
    USEROBJECTFLAGS uof;
    DWORD n = 0;
    if (ws && GetUserObjectInformationW(ws, UOI_FLAGS, &uof, sizeof(uof), &n)) {
        if ((uof.dwFlags & WSF_VISIBLE) == 0) return FALSE;
    } else {
        return FALSE;
    }
    if (GetSystemMetrics(SM_CMONITORS) <= 0) return FALSE;
    return TRUE;
}

/* ------------------------------------------------------------------ */
/* GUI                                                                */
/* ------------------------------------------------------------------ */

#ifndef MATHANIM_UNINSTALLER
static int CALLBACK browse_cb(HWND hwnd, UINT msg, LPARAM lparam, LPARAM data);

static BOOL pick_folder(HWND owner, const wchar_t* initial, wchar_t* out, size_t cap) {
    out[0] = 0;
    static wchar_t init_buf[MAXP];
    wcopy(init_buf, MAXP, initial ? initial : L"");
    wchar_t title[] = L"选择 MinGW-w64 根目录（包含 bin、include 和 lib）";
    BROWSEINFOW bi;
    ZeroMemory(&bi, sizeof(bi));
    bi.hwndOwner = owner;
    bi.lpszTitle = title;
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_EDITBOX;
    bi.lpfn = browse_cb;
    bi.lParam = (LPARAM)init_buf;
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    if (!pidl) return FALSE;
    wchar_t path[MAXP];
    BOOL ok = SHGetPathFromIDListW(pidl, path);
    CoTaskMemFree(pidl);
    if (!ok) return FALSE;
    wcopy(out, cap, path);
    return TRUE;
}
#endif

static int CALLBACK browse_cb(HWND hwnd, UINT msg, LPARAM lparam, LPARAM data) {
    (void)lparam;
    if (msg == BFFM_INITIALIZED && data) {
        SendMessageW(hwnd, BFFM_SETSELECTIONW, TRUE, data);
    }
    return 0;
}

#ifndef MATHANIM_UNINSTALLER
static void gui_set_texts(HWND hwnd) {
    SetWindowTextW(hwnd, L"mathanim MinGW-w64 SDK 安装程序");
    SetDlgItemTextW(hwnd, IDC_TITLE, L"mathanim MinGW-w64 SDK 安装程序");
    SetDlgItemTextW(hwnd, IDC_ROOTLABEL, L"MinGW-w64 根目录（包含 bin\\g++.exe、include 和 lib）：");
    SetDlgItemTextW(hwnd, IDC_BROWSE, L"浏览(&B)...");
    SetDlgItemTextW(hwnd, IDC_INSTALL, L"安装(&I)");
    SetDlgItemTextW(hwnd, IDC_EXIT, L"退出(&X)");
    SetDlgItemTextW(hwnd, IDC_HINT,
        L"支持 MSYS2（通常为 " EXAMPLE_ROOT L"）和独立 MinGW-w64；也可通过环境变量 "
        L"MATHANIM_MINGW64_ROOT / MINGW64_ROOT 自动定位。安装只写入 include\\mathanim、lib、bin "
        L"和 share\\mathanim，不会修改工具链其他文件；卸载时会按清单只移除这些文件。");
}

static void gui_init(HWND hwnd) {
    gui_set_texts(hwnd);
    g_title_font = CreateFontW(-20, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET,
                               OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                               DEFAULT_PITCH, L"Microsoft YaHei UI");
    if (g_title_font) {
        SendDlgItemMessageW(hwnd, IDC_TITLE, WM_SETFONT, (WPARAM)g_title_font, TRUE);
    }

    wchar_t arch[256];
    arch_line(arch, 256);
    SetDlgItemTextW(hwnd, IDC_ARCH, arch);

    g_gui_found = detect_root(NULL, g_gui_root, MAXP, g_gui_source, 128);
    if (g_gui_found) {
        SetDlgItemTextW(hwnd, IDC_ROOTEDIT, g_gui_root);
        wchar_t intro[MAXP];
        wcopy(intro, MAXP, L"已自动检测到 MinGW-w64 根目录（来源：");
        wcat(intro, MAXP, g_gui_source);
        wcat(intro, MAXP, L"）。点击“安装”即可把 25 个头文件/库文件写入该目录，无需其他设置：");
        SetDlgItemTextW(hwnd, IDC_INTRO, intro);
        SetDlgItemTextW(hwnd, IDC_STATUS, L"已找到 MinGW-w64 根目录，准备就绪。");
    } else {
        SetDlgItemTextW(hwnd, IDC_INTRO,
            L"未自动检测到 MinGW-w64。请先指定它的根目录（包含 bin\\g++.exe、include 和 lib，"
            L"例如 " EXAMPLE_ROOT L"），或点击“浏览...”选择：");
        SetDlgItemTextW(hwnd, IDC_STATUS, L"等待选择 MinGW-w64 根目录。");
        SetFocus(GetDlgItem(hwnd, IDC_ROOTEDIT));
    }

    RECT rc, scr;
    GetWindowRect(hwnd, &rc);
    scr.left = 0; scr.top = 0;
    scr.right = GetSystemMetrics(SM_CXSCREEN);
    scr.bottom = GetSystemMetrics(SM_CYSCREEN);
    int w = rc.right - rc.left, h = rc.bottom - rc.top;
    int x = (scr.right - w) / 2, y = (scr.bottom - h) / 2;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    SetWindowPos(hwnd, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
}

static void gui_browse(HWND hwnd) {
    wchar_t cur[MAXP];
    GetDlgItemTextW(hwnd, IDC_ROOTEDIT, cur, MAXP);
    wchar_t resolved[MAXP];
    const wchar_t* initial = L"C:\\";
    if (cur[0] && resolve_root(cur, resolved, MAXP) && valid_root(resolved)) initial = resolved;
    else if (g_gui_found) initial = g_gui_root;
    wchar_t chosen[MAXP];
    if (pick_folder(hwnd, initial, chosen, MAXP) && chosen[0]) {
        SetDlgItemTextW(hwnd, IDC_ROOTEDIT, chosen);
        SetDlgItemTextW(hwnd, IDC_STATUS, L"已选择目录；点击“安装”继续。");
    }
}

static void gui_install(HWND hwnd) {
    if (g_busy) return;
    wchar_t raw[MAXP], root[MAXP];
    GetDlgItemTextW(hwnd, IDC_ROOTEDIT, raw, MAXP);
    if (!resolve_root(raw, root, MAXP) || !valid_root(root)) {
        MessageBoxW(hwnd,
            L"所选目录不是有效的 MinGW-w64 根目录。\n\n请选择包含 bin\\g++.exe、include 和 lib 的目录"
            L"（例如 " EXAMPLE_ROOT L"）。",
            L"mathanim 安装", MB_OK | MB_ICONWARNING);
        SetFocus(GetDlgItem(hwnd, IDC_ROOTEDIT));
        return;
    }

    g_busy = 1;
    EnableWindow(GetDlgItem(hwnd, IDC_ROOTEDIT), FALSE);
    EnableWindow(GetDlgItem(hwnd, IDC_BROWSE), FALSE);
    EnableWindow(GetDlgItem(hwnd, IDC_INSTALL), FALSE);
    EnableWindow(GetDlgItem(hwnd, IDC_EXIT), FALSE);
    SetDlgItemTextW(hwnd, IDC_STATUS, L"正在安装，请稍候...");
    UpdateWindow(hwnd);
    SetCursor(LoadCursorW(NULL, (LPCWSTR)IDC_WAIT));

    wchar_t err[MAXP];
    err[0] = 0;
    int count = 0;
    BOOL ok = do_install_files(root, err, MAXP, &count);
    SetCursor(LoadCursorW(NULL, (LPCWSTR)IDC_ARROW));
    g_busy = 0;

    if (ok) {
        wchar_t msg[MAXP * 2];
        wcopy(msg, MAXP * 2, L"mathanim 0.1.0 MinGW-w64 SDK 已成功安装到：\n\n");
        wcat(msg, MAXP * 2, root);
        wcat(msg, MAXP * 2, L"\n\n共写入 ");
        wcat_int(msg, MAXP * 2, count);
        wcat(msg, MAXP * 2,
             L" 个文件（头文件、静态库、导入库和 libmathanim.dll）。\n"
             L"现在可以在 C++ 中 #include <mathanim/mathanim.hpp> 并链接 -lmathanim。\n\n"
             L"卸载：在“应用和功能”中找到 mathanim MinGW-w64 SDK，或运行：\n");
        wcat(msg, MAXP * 2, root);
        wcat(msg, MAXP * 2, L"\\share\\mathanim\\uninstall.exe");
        MessageBoxW(hwnd, msg, L"安装完成", MB_OK | MB_ICONINFORMATION);
        EndDialog(hwnd, IDOK);
        return;
    }

    MessageBoxW(hwnd, err, L"安装失败", MB_OK | MB_ICONERROR);
    EnableWindow(GetDlgItem(hwnd, IDC_ROOTEDIT), TRUE);
    EnableWindow(GetDlgItem(hwnd, IDC_BROWSE), TRUE);
    EnableWindow(GetDlgItem(hwnd, IDC_INSTALL), TRUE);
    EnableWindow(GetDlgItem(hwnd, IDC_EXIT), TRUE);
    SetDlgItemTextW(hwnd, IDC_STATUS, L"安装失败，可修改目录后重试。");
}

static INT_PTR CALLBACK setup_dlg_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    switch (msg) {
        case WM_INITDIALOG:
            gui_init(hwnd);
            return TRUE;
        case WM_COMMAND:
            switch (LOWORD(wparam)) {
                case IDC_BROWSE: gui_browse(hwnd); return TRUE;
                case IDC_INSTALL: gui_install(hwnd); return TRUE;
                case IDC_EXIT:
                case IDCANCEL:
                    if (!g_busy) EndDialog(hwnd, IDCANCEL);
                    return TRUE;
            }
            return FALSE;
        case WM_CLOSE:
            if (!g_busy) EndDialog(hwnd, IDCANCEL);
            return TRUE;
        case WM_DESTROY:
            if (g_title_font) { DeleteObject(g_title_font); g_title_font = NULL; }
            return TRUE;
    }
    return FALSE;
}

static int run_gui_install(void) {
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    InitCommonControls();
    INT_PTR rc = DialogBoxParamW(g_hinst, MAKEINTRESOURCEW(IDD_SETUP), NULL, setup_dlg_proc, 0);
    CoUninitialize();
    return rc == IDOK ? 0 : 2;
}
#endif /* !MATHANIM_UNINSTALLER */

/* ------------------------------------------------------------------ */
/* Console flows                                                      */
/* ------------------------------------------------------------------ */

typedef struct {
    int help;
    int version;
    int uninstall;
    int silent;
    int console;
    int gui;
    int yes;
    const wchar_t* root_arg;
    const wchar_t* delete_target;
} Options;

static void print_help_console(void) {
    con_out_line(L"mathanim MinGW-w64 SDK 安装程序 " APP_VERSION L"（Windows 版）");
    con_out_line(L"");
    con_out_line(L"用法: setup.exe [选项]");
    con_out_line(L"");
    con_out_line(L"选项:");
    con_out_line(L"  --root DIR       指定 MinGW-w64 根目录（优先于自动探测）");
    con_out_line(L"  --console        纯终端交互模式（无图形界面；找不到目录时在终端询问）");
    con_out_line(L"  --silent, --quiet, -q, /S  静默安装（不提示；依赖环境变量/自动探测或 --root）");
    con_out_line(L"  --uninstall      卸载（配合 --root 或自动定位已安装的根目录）");
    con_out_line(L"  --yes, -y        跳过确认提示");
    con_out_line(L"  --gui            强制图形界面");
    con_out_line(L"  --version, -V    显示版本");
    con_out_line(L"  --help, -h       显示本帮助");
    con_out_line(L"");
    con_out_line(L"自动探测顺序:");
    con_out_line(L"  1. 环境变量 MATHANIM_MINGW64_ROOT、MINGW64_ROOT、MINGW64_HOME、MINGW_HOME、");
    con_out_line(L"     MINGW_ROOT、MINGW64_PREFIX、MINGW_PREFIX、MSYSTEM_PREFIX、MSYS2_ROOT 等");
    con_out_line(L"  2. MSYSTEM=" MSYSTEM_TARGET L" 与 MSYS2 根目录、PATH 中的 <root>\\bin 或 <msys>\\" MINGW_DIR L"\\bin");
    con_out_line(L"  3. 各磁盘常见目录（msys64\\" MINGW_DIR L"、msys2\\" MINGW_DIR L"、" MINGW_DIR L" 等）");
    con_out_line(L"如果都找不到，交互模式会询问用户输入根目录；静默模式会报错并以非零退出码结束。");
}

static BOOL prompt_root_console(wchar_t* out, size_t cap, wchar_t* src_out, size_t src_cap) {
    for (;;) {
        con_out_line(L"");
        con_out_line(L"未自动检测到 MinGW-w64 工具链。");
        con_out_line(L"请指定 MinGW-w64 根目录（需包含 include、lib，以及 bin 下的编译器/工具，");
        con_out_line(L"例如 " EXAMPLE_ROOT L"）；输入 q 退出。");
        con_out(L"> ");
        wchar_t line[MAXP];
        if (!console_readline(line, MAXP)) {
            con_err_line(L"");
            con_err_line(L"错误: 未提供 MinGW-w64 根目录。请设置环境变量 MATHANIM_MINGW64_ROOT，或使用 --root DIR。");
            return FALSE;
        }
        trim_w(line);
        if (!line[0]) continue;
        if (ieq_w(line, L"q") || ieq_w(line, L"quit") || ieq_w(line, L"exit")) {
            con_err_line(L"已取消。");
            return FALSE;
        }
        wchar_t root[MAXP];
        if (resolve_root(line, root, MAXP) && valid_root(root)) {
            wcopy(out, cap, root);
            if (src_out) wcopy(src_out, src_cap, L"用户输入");
            return TRUE;
        }
        wchar_t msg[MAXP];
        wcopy(msg, MAXP, L"目录无效: ");
        wcat(msg, MAXP, line);
        wcat(msg, MAXP, L"\n  它需要包含 include\\、lib\\，以及 bin\\ 下的 MinGW-w64 编译器/工具（如 g++.exe）。请重试。");
        con_err_line(msg);
    }
}

static int run_console(const Options* opt) {
    console_init();
    con_out_line(L"mathanim MinGW-w64 SDK 安装程序 " APP_VERSION);
    wchar_t arch[256];
    arch_line(arch, 256);
    con_out_line(arch);

    wchar_t root[MAXP];
    wchar_t source[128];
    root[0] = 0;
    source[0] = 0;

    if (opt->root_arg) {
        if (!resolve_root(opt->root_arg, root, MAXP) || !valid_root(root)) {
            con_err_line(L"错误: --root 指定的目录不是有效的 MinGW-w64 根目录。");
            con_err(opt->root_arg);
            con_err(L"\n");
            return 2;
        }
        wcopy(source, 128, L"参数 --root");
    } else if (detect_root(NULL, root, MAXP, source, 128)) {
        wchar_t line[MAXP];
        wcopy(line, MAXP, L"已自动检测到 MinGW-w64 根目录（来源：");
        wcat(line, MAXP, source);
        wcat(line, MAXP, L"）：");
        con_out_line(line);
        con_out_line(root);
    } else {
        root[0] = 0;
    }

    if (opt->uninstall) {
        if (!root[0]) {
            if (get_recorded_root(root, MAXP)) {
                wcopy(source, 128, L"安装记录");
                wchar_t line[MAXP];
                wcopy(line, MAXP, L"使用已安装记录中的根目录：");
                con_out_line(line);
                con_out_line(root);
            }
        }
        if (!root[0]) {
            if (opt->silent) {
                con_err_line(L"错误: 未找到可卸载的 mathanim MinGW-w64 SDK 目录。请使用 --root DIR 指定。");
                return 2;
            }
            if (!prompt_root_console(root, MAXP, source, 128)) return 2;
        }
        if (!opt->yes && !opt->silent) {
            wchar_t q[MAXP];
            wcopy(q, MAXP, L"将从 ");
            wcat(q, MAXP, root);
            wcat(q, MAXP, L" 卸载 mathanim MinGW-w64 SDK，确认？[y/N] ");
            int c = console_confirm(q, 0);
            if (c <= 0) {
                if (c == 0) con_err_line(L"已取消。");
                return 2;
            }
        }
        wchar_t err[MAXP];
        err[0] = 0;
        int removed = 0;
        if (perform_uninstall(root, err, MAXP, &removed, TRUE) != 0) {
            con_err_line(err);
            return 1;
        }
        wchar_t line[MAXP];
        wcopy(line, MAXP, L"已从 ");
        wcat(line, MAXP, root);
        wcat(line, MAXP, L" 卸载 mathanim MinGW-w64 SDK（移除 ");
        wcat_int(line, MAXP, removed);
        wcat(line, MAXP, L" 个文件）。");
        con_out_line(line);
        return 0;
    }

    /* install flow */
    if (!opt->silent) {
        if (root[0] && !opt->root_arg && !opt->yes) {
            int c = console_confirm(L"使用该目录安装？[Y/n]（输入 n 可手动输入其他路径，输入 q 退出）：", 1);
            if (c < 0) { con_err_line(L"已取消。"); return 2; }
            if (c == 0) root[0] = 0;
            if (root[0]) {
                wchar_t msg[MAXP];
                wcopy(msg, MAXP, L"使用根目录：");
                con_out_line(msg);
                con_out_line(root);
            }
        }
        if (!root[0]) {
            if (!prompt_root_console(root, MAXP, source, 128)) return 2;
        }
        if (!opt->yes) {
            wchar_t line[MAXP];
            wcopy(line, MAXP, L"将安装 mathanim 0.1.0 MinGW-w64 SDK 到：");
            con_out_line(line);
            con_out_line(root);
            int c = console_confirm(L"按 Enter 开始安装，或输入 q 取消：", 1);
            if (c < 0) { con_err_line(L"已取消。"); return 2; }
        }
    } else {
        if (!root[0] || !valid_root(root)) {
            con_err_line(L"错误: 未自动检测到 MinGW-w64 根目录，静默安装无法继续。");
            con_err_line(L"请设置环境变量 MATHANIM_MINGW64_ROOT（或 MINGW64_ROOT），或使用 --root DIR。");
            return 2;
        }
    }

    if (!valid_root(root)) {
        con_err_line(L"错误: 目录不是有效的 MinGW-w64 根目录。");
        return 2;
    }

    wchar_t err[MAXP];
    err[0] = 0;
    int count = 0;
    if (!do_install_files(root, err, MAXP, &count)) {
        con_err_line(err);
        return 1;
    }

    wchar_t line[MAXP];
    wcopy(line, MAXP, L"已安装 ");
    wcat_int(line, MAXP, count);
    wcat(line, MAXP, L" 个文件到 ");
    wcat(line, MAXP, root);
    wcat(line, MAXP, L"：");
    con_out_line(line);
    wcopy(line, MAXP, L"  头文件: ");
    wcat(line, MAXP, root);
    wcat(line, MAXP, L"\\include\\mathanim\\");
    con_out_line(line);
    wcopy(line, MAXP, L"  静态库: ");
    wcat(line, MAXP, root);
    wcat(line, MAXP, L"\\lib\\libmathanim.a");
    con_out_line(line);
    wcopy(line, MAXP, L"  导入库: ");
    wcat(line, MAXP, root);
    wcat(line, MAXP, L"\\lib\\libmathanim.dll.a");
    con_out_line(line);
    wcopy(line, MAXP, L"  动态库: ");
    wcat(line, MAXP, root);
    wcat(line, MAXP, L"\\bin\\libmathanim.dll");
    con_out_line(line);
    wcopy(line, MAXP, L"卸载程序: ");
    wcat(line, MAXP, root);
    wcat(line, MAXP, L"\\share\\mathanim\\uninstall.exe");
    con_out_line(line);
    con_out_line(L"现在可以在 C++ 中 #include <mathanim/mathanim.hpp> 并链接 -lmathanim。");
    return 0;
}

/* ------------------------------------------------------------------ */
/* GUI uninstall helper                                               */
/* ------------------------------------------------------------------ */

static int run_gui_uninstall(const wchar_t* root) {
    wchar_t msg[MAXP * 2];
    wcopy(msg, MAXP * 2, L"将从下列目录卸载 mathanim 0.1.0 MinGW-w64 SDK：\n\n");
    wcat(msg, MAXP * 2, root);
    wcat(msg, MAXP * 2, L"\n\n只移除本安装写入的文件，不会改动工具链其他文件。确认卸载？");
    int r = MessageBoxW(NULL, msg, L"mathanim 卸载", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2);
    if (r != IDYES) return 2;
    wchar_t err[MAXP];
    err[0] = 0;
    int removed = 0;
    if (perform_uninstall(root, err, MAXP, &removed, TRUE) != 0) {
        MessageBoxW(NULL, err, L"卸载失败", MB_OK | MB_ICONERROR);
        return 1;
    }
    wchar_t okmsg[MAXP];
    wcopy(okmsg, MAXP, L"已从 ");
    wcat(okmsg, MAXP, root);
    wcat(okmsg, MAXP, L" 卸载 mathanim MinGW-w64 SDK。");
    MessageBoxW(NULL, okmsg, L"卸载完成", MB_OK | MB_ICONINFORMATION);
    return 0;
}

/* ------------------------------------------------------------------ */
/* Main                                                               */
/* ------------------------------------------------------------------ */

static BOOL arg_is(const wchar_t* a, const wchar_t* s) {
    return ieq_w(a, s);
}

int main(void) {
    Options opt;
    ZeroMemory(&opt, sizeof(opt));
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return 1;

    for (int i = 1; i < argc; ++i) {
        const wchar_t* a = argv[i];
        if (arg_is(a, L"--help") || arg_is(a, L"-h") || arg_is(a, L"/?") || arg_is(a, L"/help") || arg_is(a, L"-?")) {
            opt.help = 1;
        } else if (arg_is(a, L"--version") || arg_is(a, L"-V") || arg_is(a, L"/version")) {
            opt.version = 1;
        } else if (arg_is(a, L"--console") || arg_is(a, L"/console") || arg_is(a, L"--terminal")) {
            opt.console = 1;
        } else if (arg_is(a, L"--silent") || arg_is(a, L"--quiet") || arg_is(a, L"-q") ||
                   arg_is(a, L"/S") || arg_is(a, L"/s") || arg_is(a, L"/qn") || arg_is(a, L"/quiet")) {
            opt.silent = 1;
            opt.console = 1;
        } else if (arg_is(a, L"--gui") || arg_is(a, L"/gui")) {
            opt.gui = 1;
        } else if (arg_is(a, L"--uninstall") || arg_is(a, L"/uninstall") || arg_is(a, L"-u")) {
            opt.uninstall = 1;
        } else if (arg_is(a, L"--yes") || arg_is(a, L"-y") || arg_is(a, L"/yes")) {
            opt.yes = 1;
        } else if (arg_is(a, L"--delete-target")) {
            if (i + 1 >= argc) {
                LocalFree(argv);
                return 2;
            }
            opt.delete_target = argv[++i];
        } else if (arg_is(a, L"--root")) {
            if (i + 1 >= argc) {
                console_init();
                con_err_line(L"错误: --root 需要一个目录参数。");
                LocalFree(argv);
                return 2;
            }
            opt.root_arg = argv[++i];
        } else if (wcsncmp(a, L"--root=", 7) == 0) {
            opt.root_arg = a + 7;
        } else if (wcsncmp(a, L"/root=", 6) == 0) {
            opt.root_arg = a + 6;
        } else if (arg_is(a, L"--")) {
            continue;
        } else {
            console_init();
            wchar_t msg[MAXP];
            wcopy(msg, MAXP, L"错误: 未知参数: ");
            wcat(msg, MAXP, a);
            con_err_line(msg);
            con_out_line(L"使用 --help 查看用法。");
            LocalFree(argv);
            return 2;
        }
    }

    if (opt.help) {
        console_init();
        print_help_console();
        LocalFree(argv);
        return 0;
    }
    if (opt.version) {
        console_init();
        con_out_line(L"mathanim MinGW-w64 SDK installer " APP_VERSION);
        LocalFree(argv);
        return 0;
    }

    if (opt.delete_target) {
        BOOL removed_target = FALSE;
        for (int i = 0; i < 80; ++i) {
            if (DeleteFileW(opt.delete_target)) { removed_target = TRUE; break; }
            if (GetLastError() == ERROR_FILE_NOT_FOUND) break;
            Sleep(100);
        }
        if (removed_target) {
            // Remove now-empty directories left behind because the running
            // uninstaller image could not be deleted during perform_uninstall.
            wchar_t rootbuf[MAXP];
            wcopy(rootbuf, MAXP, opt.delete_target);
            for (int k = 0; k < 3; ++k) {
                wchar_t* p = wcsrchr(rootbuf, L'\\');
                if (p) *p = 0;
            }
            if (rootbuf[0]) {
                wchar_t d[MAXP];
                join_path(rootbuf, L"share\\mathanim", d, MAXP); RemoveDirectoryW(d);
                join_path(rootbuf, L"share", d, MAXP); RemoveDirectoryW(d);
                join_path(rootbuf, L"include\\mathanim", d, MAXP); RemoveDirectoryW(d);
                join_path(rootbuf, L"bin", d, MAXP); RemoveDirectoryW(d);
            }
        }
        wchar_t self[MAXP];
        if (GetModuleFileNameW(NULL, self, MAXP) > 0) {
            MoveFileExW(self, NULL, MOVEFILE_DELAY_UNTIL_REBOOT);
        }
        LocalFree(argv);
        return 0;
    }

#ifdef MATHANIM_UNINSTALLER
    {
        wchar_t root[MAXP];
        root[0] = 0;
        if (opt.root_arg) {
            if (!resolve_root(opt.root_arg, root, MAXP) || !valid_root(root)) {
                if (opt.silent) {
                    MessageBoxW(NULL, L"指定的 MinGW-w64 根目录无效。", L"mathanim 卸载", MB_OK | MB_ICONERROR);
                    LocalFree(argv);
                    return 2;
                }
                console_init();
                con_err_line(L"错误: 指定的 MinGW-w64 根目录无效。");
                LocalFree(argv);
                return 2;
            }
        } else {
            wchar_t self[MAXP];
            GetModuleFileNameW(NULL, self, MAXP);
            // <root>\share\mathanim\uninstall.exe -> strip file and two dirs
            wchar_t* last = wcsrchr(self, L'\\');
            if (last) *last = 0; // ...\share\mathanim
            last = wcsrchr(self, L'\\');
            if (last) *last = 0; // ...\share
            last = wcsrchr(self, L'\\');
            if (last) *last = 0; // root
            if (resolve_root(self, root, MAXP) && !valid_root(root)) {
                // fall back to recorded install location
                wchar_t rec[MAXP];
                if (get_recorded_root(rec, MAXP)) wcopy(root, MAXP, rec);
            }
        }
        if (!root[0] || !valid_root(root)) {
            if (opt.silent) {
                MessageBoxW(NULL, L"找不到已安装的 mathanim MinGW-w64 SDK 目录。", L"mathanim 卸载", MB_OK | MB_ICONERROR);
            } else {
                console_init();
                con_err_line(L"错误: 找不到已安装的 mathanim MinGW-w64 SDK 目录。");
            }
            LocalFree(argv);
            return 2;
        }
        BOOL use_gui = !opt.console && !opt.silent && !opt.yes && interactive_desktop_available();
        if (use_gui) {
            LocalFree(argv);
            return run_gui_uninstall(root);
        }
        console_init();
        con_out_line(L"mathanim MinGW-w64 SDK 卸载程序 " APP_VERSION);
        wchar_t arch[256];
        arch_line(arch, 256);
        con_out_line(arch);
        con_out_line(root);
        if (!opt.yes && !opt.silent) {
            wchar_t q[MAXP];
            wcopy(q, MAXP, L"将从 ");
            wcat(q, MAXP, root);
            wcat(q, MAXP, L" 卸载 mathanim MinGW-w64 SDK，确认？[y/N] ");
            int c = console_confirm(q, 0);
            if (c <= 0) {
                if (c == 0) con_err_line(L"已取消。");
                LocalFree(argv);
                return 2;
            }
        }
        wchar_t err[MAXP];
        err[0] = 0;
        int removed = 0;
        if (perform_uninstall(root, err, MAXP, &removed, TRUE) != 0) {
            con_err_line(err);
            LocalFree(argv);
            return 1;
        }
        wchar_t line[MAXP];
        wcopy(line, MAXP, L"已从 ");
        wcat(line, MAXP, root);
        wcat(line, MAXP, L" 卸载 mathanim MinGW-w64 SDK（移除 ");
        wcat_int(line, MAXP, removed);
        wcat(line, MAXP, L" 个文件）。");
        con_out_line(line);
        LocalFree(argv);
        return 0;
    }
    return 0;
#else
    {
        int use_gui = opt.gui || (!opt.console && !opt.silent && !opt.yes && interactive_desktop_available());
        if (opt.uninstall) {
            wchar_t root[MAXP];
            root[0] = 0;
            if (opt.root_arg) {
                if (!resolve_root(opt.root_arg, root, MAXP) || !valid_root(root)) {
                    console_init();
                    con_err_line(L"错误: --root 指定的目录不是有效的 MinGW-w64 根目录。");
                    LocalFree(argv);
                    return 2;
                }
            } else if (!detect_root(NULL, root, MAXP, NULL, 0)) {
                if (!get_recorded_root(root, MAXP)) root[0] = 0;
            }
            if (!use_gui) {
                LocalFree(argv);
                return run_console(&opt);
            }
            if (!root[0]) {
                if (opt.silent) {
                    LocalFree(argv);
                    return 2;
                }
                // Ask for root in GUI via setup dialog? For simplicity error.
                MessageBoxW(NULL, L"未找到已安装的 mathanim MinGW-w64 SDK 目录。\n请使用 --root DIR 或 --console 指定。",
                            L"mathanim 卸载", MB_OK | MB_ICONWARNING);
                LocalFree(argv);
                return 2;
            }
            LocalFree(argv);
            return run_gui_uninstall(root);
        }

        if (use_gui) {
            if (GetConsoleWindow()) {
                DWORD pids[2];
                DWORD n = GetConsoleProcessList(pids, 2);
                if (n <= 1) ShowWindow(GetConsoleWindow(), SW_HIDE);
            }
            LocalFree(argv);
            return run_gui_install();
        }
        LocalFree(argv);
        return run_console(&opt);
    }
#endif
}
