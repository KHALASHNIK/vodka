/*
 * VODKA-CoreUltra.exe: starts VODKA tuned for Intel Core Ultra hybrid laptops.
 *
 * Keep it anywhere (beside vodka-launcher.exe, or in its own folder) and start VODKA with it. It:
 *  0. finds VODKA: its own folder, the one it remembered (VODKA-CoreUltra.ini), the folders around
 *     it, Downloads, Desktop, Documents and the usual Games folders; else it asks for
 *     vodka-launcher.exe. A folder counts only with both vodka-launcher.exe and vodka.exe in it;
 *  1. reads the processor's layout (topology.h): on a Core Ultra X9 388H, 4 P-cores and 8 E-cores
 *     under one L3, 4 LP E-cores on a low-power island;
 *  2. once, offers the laptop profile (Start-VODKA-CoreUltra.ps1 -ApplyLaptopProfile
 *     -BestPerformance -NoStart -Stability N): settings that keep the game's look and run steadily;
 *  3. after a run that ended in a GPU reset (crashes.log, 0x887A0005/6/7), offers the next step:
 *     Windows' GPU timeout raised from 2 s to 10 s (TdrDelay; administrator approval, then a
 *     restart), then stability level 1 (the title's compute work on the graphics queue,
 *     LARP_ONE_QUEUE=1; no visual change), then level 2 (Balanced upscaling, textures one level down);
 *     and the next run records where the GPU stopped (LARP_D3D12_DRED=hw);
 *  3b. heals: puts back each fix something undid since (the tuned vodka.exe after the launcher's Update
 *     button, ray tracing off, lazy pipelines, gamma, frame generation off, test switches for one start
 *     only); every repair is logged in %APPDATA%\app.skuza.vodka\logs\self-heal.log;
 *  4. starts vodka-launcher.exe suspended, restricts it to the P- and E-cores, sets LARP_CORES=free
 *     and LARP_THIN_THREADS for it, and lets it run: vodka.exe, started when you press Play,
 *     inherits all of it. On a processor with 8 or more P-core threads it changes nothing, and a
 *     vodka.exe built with the Core Ultra patches (which places its own threads, the background
 *     work on the LP E-cores included) is started as it is.
 *
 * Switches: --info (show the layout and what it would do, start nothing), --setup (offer the
 * laptop profile again), --no-profile (never offer it), --find (choose the VODKA folder again),
 * --gpu-timeout (offer the GPU timeout now), --undo-gpu-timeout (Windows' defaults again),
 * --restore (stability level 0: the full-quality profile again), --xess (the profile with XeSS and XeSS
 * frame generation, to try them; on the Arc B390 they ended every VODKA 0.6.3 run in a GPU reset) and
 * --fsr (back to FSR and FSR frame generation, the default).
 *
 * Plain C with no C runtime: kernel32, user32, comdlg32, advapi32 and shell32 only. Built by build.sh
 * with clang and lld-link.
 * GPL-3.0-or-later, like VODKA.
 */
#include <stddef.h>
#include "topology.h"
#include "selfheal.h"

typedef void *HANDLE;
typedef unsigned long DWORD; /* 32-bit on Windows (LLP64) */
typedef unsigned short WORD;
typedef int BOOL;
typedef unsigned long long ULONG_PTR;
#define WINAPI __stdcall
#define IMPORT __declspec(dllimport)

typedef struct {
    DWORD cb;
    wchar_t *lpReserved, *lpDesktop, *lpTitle;
    DWORD dwX, dwY, dwXSize, dwYSize, dwXCountChars, dwYCountChars, dwFillAttribute, dwFlags;
    WORD wShowWindow, cbReserved2;
    unsigned char *lpReserved2;
    HANDLE hStdInput, hStdOutput, hStdError;
} STARTUPINFOW;
typedef struct {
    HANDLE hProcess, hThread;
    DWORD dwProcessId, dwThreadId;
} PROCESS_INFORMATION;
typedef struct {
    unsigned char ACLineStatus, BatteryFlag, BatteryLifePercent, SystemStatusFlag;
    DWORD BatteryLifeTime, BatteryFullLifeTime;
} SYSTEM_POWER_STATUS;
typedef struct {
    DWORD low, high;
} FILETIME_;
typedef struct {
    DWORD dwFileAttributes;
    FILETIME_ ftCreationTime, ftLastAccessTime, ftLastWriteTime;
    DWORD nFileSizeHigh, nFileSizeLow, dwReserved0, dwReserved1;
    wchar_t cFileName[260];
    wchar_t cAlternateFileName[14];
} WIN32_FIND_DATAW;
typedef struct {
    DWORD lStructSize;
    HANDLE hwndOwner, hInstance;
    const wchar_t *lpstrFilter;
    wchar_t *lpstrCustomFilter;
    DWORD nMaxCustFilter, nFilterIndex;
    wchar_t *lpstrFile;
    DWORD nMaxFile;
    wchar_t *lpstrFileTitle;
    DWORD nMaxFileTitle;
    const wchar_t *lpstrInitialDir, *lpstrTitle;
    DWORD Flags;
    WORD nFileOffset, nFileExtension;
    const wchar_t *lpstrDefExt;
    ULONG_PTR lCustData;
    void *lpfnHook;
    const wchar_t *lpTemplateName;
    void *pvReserved;
    DWORD dwReserved, FlagsEx;
} OPENFILENAMEW;
typedef struct {
    DWORD dwSize, cntUsage, th32ProcessID;
    ULONG_PTR th32DefaultHeapID;
    DWORD th32ModuleID, cntThreads, th32ParentProcessID;
    long pcPriClassBase;
    DWORD dwFlags;
    wchar_t szExeFile[260];
} PROCESSENTRY32W;

_Static_assert(sizeof(wchar_t) == 2, "UTF-16 wchar_t");
_Static_assert(sizeof(DWORD) == 4, "DWORD");
_Static_assert(sizeof(STARTUPINFOW) == 104, "STARTUPINFOW");
_Static_assert(sizeof(PROCESS_INFORMATION) == 24, "PROCESS_INFORMATION");
_Static_assert(sizeof(SYSTEM_POWER_STATUS) == 12, "SYSTEM_POWER_STATUS");
_Static_assert(sizeof(PROCESSENTRY32W) == 568, "PROCESSENTRY32W");
_Static_assert(sizeof(WIN32_FIND_DATAW) == 592, "WIN32_FIND_DATAW");
typedef struct {
    DWORD cbSize;
    unsigned long fMask;
    HANDLE hwnd;
    const wchar_t *lpVerb, *lpFile, *lpParameters, *lpDirectory;
    int nShow;
    HANDLE hInstApp;
    void *lpIDList;
    const wchar_t *lpClass;
    HANDLE hkeyClass;
    DWORD dwHotKey;
    HANDLE hIconOrMonitor, hProcess;
} SHELLEXECUTEINFOW;
_Static_assert(sizeof(OPENFILENAMEW) == 152, "OPENFILENAMEW");
_Static_assert(sizeof(SHELLEXECUTEINFOW) == 112, "SHELLEXECUTEINFOW");
_Static_assert(offsetof(SHELLEXECUTEINFOW, hProcess) == 104, "SHELLEXECUTEINFOW.hProcess");

IMPORT DWORD WINAPI GetModuleFileNameW(HANDLE, wchar_t *, DWORD);
IMPORT BOOL WINAPI GetLogicalProcessorInformationEx(int, void *, DWORD *);
IMPORT BOOL WINAPI SetEnvironmentVariableW(const wchar_t *, const wchar_t *);
IMPORT BOOL WINAPI CreateProcessW(const wchar_t *, wchar_t *, void *, void *, BOOL, DWORD, void *, const wchar_t *,
                                  STARTUPINFOW *, PROCESS_INFORMATION *);
IMPORT BOOL WINAPI SetProcessAffinityMask(HANDLE, ULONG_PTR);
IMPORT DWORD WINAPI ResumeThread(HANDLE);
IMPORT BOOL WINAPI CloseHandle(HANDLE);
IMPORT void WINAPI ExitProcess(unsigned int);
IMPORT DWORD WINAPI GetFileAttributesW(const wchar_t *);
IMPORT wchar_t *WINAPI GetCommandLineW(void);
IMPORT BOOL WINAPI GetSystemPowerStatus(SYSTEM_POWER_STATUS *);
IMPORT HANDLE WINAPI CreateToolhelp32Snapshot(DWORD, DWORD);
IMPORT BOOL WINAPI Process32FirstW(HANDLE, PROCESSENTRY32W *);
IMPORT BOOL WINAPI Process32NextW(HANDLE, PROCESSENTRY32W *);
IMPORT DWORD WINAPI WaitForSingleObject(HANDLE, DWORD);
IMPORT BOOL WINAPI GetExitCodeProcess(HANDLE, DWORD *);
IMPORT unsigned int WINAPI GetSystemDirectoryW(wchar_t *, unsigned int);
IMPORT HANDLE WINAPI CreateFileW(const wchar_t *, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
IMPORT unsigned int WINAPI SetErrorMode(unsigned int);
IMPORT BOOL WINAPI WriteFile(HANDLE, const void *, DWORD, DWORD *, void *);
IMPORT HANDLE WINAPI FindFirstFileW(const wchar_t *, WIN32_FIND_DATAW *);
IMPORT BOOL WINAPI FindNextFileW(HANDLE, WIN32_FIND_DATAW *);
IMPORT BOOL WINAPI FindClose(HANDLE);
IMPORT DWORD WINAPI GetEnvironmentVariableW(const wchar_t *, wchar_t *, DWORD);
IMPORT unsigned WINAPI GetPrivateProfileIntW(const wchar_t *, const wchar_t *, int, const wchar_t *);
IMPORT DWORD WINAPI GetPrivateProfileStringW(const wchar_t *, const wchar_t *, const wchar_t *, wchar_t *, DWORD,
                                             const wchar_t *);
IMPORT BOOL WINAPI WritePrivateProfileStringW(const wchar_t *, const wchar_t *, const wchar_t *, const wchar_t *);
IMPORT int WINAPI MessageBoxW(HANDLE, const wchar_t *, const wchar_t *, unsigned int);
IMPORT BOOL WINAPI GetOpenFileNameW(OPENFILENAMEW *);
IMPORT long WINAPI RegGetValueW(HANDLE, const wchar_t *, const wchar_t *, DWORD, DWORD *, void *, DWORD *);
IMPORT BOOL WINAPI ShellExecuteExW(SHELLEXECUTEINFOW *);
IMPORT BOOL WINAPI ReadFile(HANDLE, void *, DWORD, DWORD *, void *);
IMPORT BOOL WINAPI SetFilePointerEx(HANDLE, long long, long long *, DWORD);
IMPORT BOOL WINAPI GetFileSizeEx(HANDLE, long long *);
typedef struct {
    DWORD dwLength, dwMemoryLoad;
    u64 ullTotalPhys, ullAvailPhys, ullTotalPageFile, ullAvailPageFile, ullTotalVirtual, ullAvailVirtual,
        ullAvailExtendedVirtual;
} MEMORYSTATUSEX;
_Static_assert(sizeof(MEMORYSTATUSEX) == 64, "MEMORYSTATUSEX");
IMPORT BOOL WINAPI GlobalMemoryStatusEx(MEMORYSTATUSEX *);
IMPORT BOOL WINAPI GetDiskFreeSpaceExW(const wchar_t *, u64 *, u64 *, u64 *);
IMPORT void WINAPI GetSystemTimeAsFileTime(FILETIME_ *);
IMPORT DWORD WINAPI GetLastError(void);
IMPORT int WINAPI MultiByteToWideChar(unsigned, DWORD, const char *, int, wchar_t *, int);
typedef struct {
    DWORD cb, PageFaultCount;
    u64 PeakWorkingSetSize, WorkingSetSize, QuotaPeakPagedPoolUsage, QuotaPagedPoolUsage, QuotaPeakNonPagedPoolUsage,
        QuotaNonPagedPoolUsage, PagefileUsage, PeakPagefileUsage, PrivateUsage;
} PROCESS_MEMORY_COUNTERS_EX;
_Static_assert(sizeof(PROCESS_MEMORY_COUNTERS_EX) == 80, "PROCESS_MEMORY_COUNTERS_EX");
IMPORT HANDLE WINAPI OpenProcess(DWORD, BOOL, DWORD);
IMPORT BOOL WINAPI K32GetProcessMemoryInfo(HANDLE, PROCESS_MEMORY_COUNTERS_EX *, DWORD);
IMPORT BOOL WINAPI CopyFileW(const wchar_t *, const wchar_t *, BOOL);
IMPORT BOOL WINAPI MoveFileExW(const wchar_t *, const wchar_t *, DWORD);
IMPORT BOOL WINAPI CreateDirectoryW(const wchar_t *, void *);
typedef struct {
    WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds;
} SYSTEMTIME_;
IMPORT void WINAPI GetLocalTime(SYSTEMTIME_ *);
IMPORT int WINAPI WideCharToMultiByte(unsigned, DWORD, const wchar_t *, int, char *, int, const char *, BOOL *);

#define INVALID_HANDLE ((HANDLE)(long long)-1)
#define INVALID_ATTRIBUTES 0xFFFFFFFFu
#define CREATE_SUSPENDED 0x00000004u
#define CREATE_NO_WINDOW 0x08000000u
#define MB_OK 0x0u
#define MB_YESNO 0x4u
#define MB_YESNOCANCEL 0x3u
#define MB_ICONERROR 0x10u
#define MB_ICONQUESTION 0x20u
#define MB_ICONWARNING 0x30u
#define MB_ICONINFORMATION 0x40u
#define IDYES 6
#define IDCANCEL 2
#define IDNO 7

/* Without a C runtime the compiler may still call these for struct copies and zeroing. */
void *memset(void *d, int c, size_t n) {
    volatile unsigned char *p = (volatile unsigned char *)d;
    while (n--) *p++ = (unsigned char)c;
    return d;
}
void *memcpy(void *d, const void *s, size_t n) {
    volatile unsigned char *p = (volatile unsigned char *)d;
    const unsigned char *q = (const unsigned char *)s;
    while (n--) *p++ = *q++;
    return d;
}

static const wchar_t TITLE[] = L"VODKA \x00b7 Intel Core Ultra";

/* --- wide strings in fixed buffers (static: no stack probes, no heap) ------------------------ */

#define PATH_CHARS 1024
#define TEXT_CHARS 4096
static wchar_t self_dir[PATH_CHARS], vodka_dir[PATH_CHARS], ini_path[PATH_CHARS];
static wchar_t launcher_path[PATH_CHARS], script_path[PATH_CHARS];
static wchar_t marker_path[PATH_CHARS], log_path[PATH_CHARS], powershell_path[PATH_CHARS];
static wchar_t command[TEXT_CHARS], text[TEXT_CHARS];
static wchar_t crash_log[PATH_CHARS];
static int patched; /* vodka.exe has the Core Ultra patches (patched_build) */

static size_t wlen(const wchar_t *s) { size_t n = 0; while (s[n]) n++; return n; }

static void wset(wchar_t *d, size_t cap, const wchar_t *s) {
    size_t i = 0;
    while (s[i] && i + 1 < cap) { d[i] = s[i]; i++; }
    d[i] = 0;
}

static void wcat(wchar_t *d, size_t cap, const wchar_t *s) {
    size_t n = wlen(d), i = 0;
    while (s[i] && n + 1 < cap) d[n++] = s[i++];
    d[n] = 0;
}

static void wcat_uint(wchar_t *d, size_t cap, unsigned v) {
    wchar_t digits[12];
    int n = 0;
    do { digits[n++] = (wchar_t)(L'0' + v % 10); v /= 10; } while (v && n < 11);
    {
        wchar_t out[12];
        int i;
        for (i = 0; i < n; i++) out[i] = digits[n - 1 - i];
        out[n] = 0;
        wcat(d, cap, out);
    }
}

static void wcat_u64(wchar_t *d, size_t cap, u64 v) {
    wchar_t digits[24], out[24];
    int n = 0, i;
    do { digits[n++] = (wchar_t)(L'0' + v % 10); v /= 10; } while (v && n < 23);
    for (i = 0; i < n; i++) out[i] = digits[n - 1 - i];
    out[n] = 0;
    wcat(d, cap, out);
}

static u64 parse_u64(const wchar_t *s) {
    u64 v = 0;
    while (*s >= L'0' && *s <= L'9') v = v * 10 + (u64)(*s++ - L'0');
    return v;
}

/* "0-3", "4-11, 13" */
static void wcat_mask(wchar_t *d, size_t cap, u64 m) {
    int i = 0, first = 1;
    while (i < 64) {
        int start;
        if (!((m >> i) & 1)) { i++; continue; }
        start = i;
        while (i < 64 && ((m >> i) & 1)) i++;
        if (!first) wcat(d, cap, L", ");
        first = 0;
        wcat_uint(d, cap, (unsigned)start);
        if (i - 1 != start) { wcat(d, cap, L"-"); wcat_uint(d, cap, (unsigned)(i - 1)); }
    }
    if (first) wcat(d, cap, L"none");
}

static wchar_t lower(wchar_t c) { return (c >= L'A' && c <= L'Z') ? (wchar_t)(c + 32) : c; }

static int wsame_nocase(const wchar_t *a, const wchar_t *b) {
    while (*a && *b) { if (lower(*a) != lower(*b)) return 0; a++; b++; }
    return *a == *b;
}

static int has_arg(const wchar_t *line, const wchar_t *arg) {
    size_t n = wlen(arg), i;
    for (; *line; line++) {
        for (i = 0; i < n && line[i] == arg[i]; i++) {}
        if (i == n && (line[n] == 0 || line[n] == L' ' || line[n] == L'"')) return 1;
    }
    return 0;
}

static int exists(const wchar_t *path) { return GetFileAttributesW(path) != INVALID_ATTRIBUTES; }

static void fail(const wchar_t *message) {
    MessageBoxW(0, message, TITLE, MB_OK | MB_ICONERROR);
    ExitProcess(1);
}

/* --- finding VODKA ------------------------------------------------------------------------- */

#define ATTR_HIDDEN 0x2u
#define ATTR_SYSTEM 0x4u
#define ATTR_DIRECTORY 0x10u
#define ATTR_REPARSE 0x400u

static void with_slash(wchar_t *dir) {
    size_t n = wlen(dir);
    if (n > 0 && dir[n - 1] != L'\\' && n + 1 < PATH_CHARS) { dir[n] = L'\\'; dir[n + 1] = 0; }
}

/* A folder (ending in a backslash) with both vodka-launcher.exe and vodka.exe in it. */
static int is_vodka_dir(const wchar_t *dir) {
    wchar_t path[PATH_CHARS];
    wset(path, PATH_CHARS, dir);
    wcat(path, PATH_CHARS, L"vodka-launcher.exe");
    if (!exists(path)) return 0;
    wset(path, PATH_CHARS, dir);
    wcat(path, PATH_CHARS, L"vodka.exe");
    return exists(path);
}

/* Folders the search may still look at: a huge Downloads folder must not make it slow. */
static int search_budget = 3000;

/* Looks `depth` levels of folders under `base` (ending in a backslash) for VODKA; sets vodka_dir. */
static int search_under(const wchar_t *base, int depth) {
    wchar_t dir[PATH_CHARS];
    WIN32_FIND_DATAW entry;
    HANDLE find;
    int seen = 0, found = 0;
    if (!base[0]) return 0;
    wset(dir, PATH_CHARS, base);
    wcat(dir, PATH_CHARS, L"*");
    find = FindFirstFileW(dir, &entry);
    if (find == INVALID_HANDLE) return 0;
    do {
        const wchar_t *name = entry.cFileName;
        if (!(entry.dwFileAttributes & ATTR_DIRECTORY)) continue;
        if (entry.dwFileAttributes & (ATTR_HIDDEN | ATTR_SYSTEM)) continue;
        /* Junctions and symbolic links could loop; OneDrive's folders are reparse points too (cloud files), and
           those are searched. */
        if ((entry.dwFileAttributes & ATTR_REPARSE) &&
            (entry.dwReserved0 == 0xA0000003u /* MOUNT_POINT */ || entry.dwReserved0 == 0xA000000Cu /* SYMLINK */))
            continue;
        if (name[0] == L'.' && (name[1] == 0 || (name[1] == L'.' && name[2] == 0))) continue;
        wset(dir, PATH_CHARS, base);
        wcat(dir, PATH_CHARS, name);
        wcat(dir, PATH_CHARS, L"\\");
        if (--search_budget < 0) break;
        if (is_vodka_dir(dir)) { wset(vodka_dir, PATH_CHARS, dir); found = 1; break; }
        if (depth > 1 && search_under(dir, depth - 1)) { found = 1; break; }
    } while (++seen < 500 && FindNextFileW(find, &entry));
    FindClose(find);
    return found;
}

/* `%NAME%` + `rest`, ending in a backslash; empty when the variable is unset. */
static void from_env(wchar_t *d, const wchar_t *name, const wchar_t *rest) {
    DWORD got = GetEnvironmentVariableW(name, d, PATH_CHARS - 64);
    if (got == 0 || got >= PATH_CHARS - 64) { d[0] = 0; return; }
    with_slash(d);
    wcat(d, PATH_CHARS, rest);
    with_slash(d);
}

/* The folder of the vodka.exe the launcher last used: "larpExe" in %APPDATA%\app.skuza.vodka\launcher-config.json
   (UTF-8 JSON). Sets vodka_dir when that folder is a whole VODKA. */
static int from_launcher_config(void) {
    static char json[65536];
    static wchar_t path[PATH_CHARS];
    static char value[PATH_CHARS * 3];
    DWORD got = 0;
    size_t i, n = 0;
    HANDLE f;
    const char *key = "\"larpExe\"";
    from_env(path, L"APPDATA", L"app.skuza.vodka");
    if (!path[0]) return 0;
    wcat(path, PATH_CHARS, L"launcher-config.json");
    f = CreateFileW(path, 0x80000000u /* GENERIC_READ */, 7, 0, 3 /* OPEN_EXISTING */, 0x80, 0);
    if (f == INVALID_HANDLE) return 0;
    if (!ReadFile(f, json, sizeof json - 1, &got, 0)) got = 0;
    CloseHandle(f);
    json[got] = 0;
    for (i = 0; i + 9 <= got; i++) {
        size_t j;
        for (j = 0; key[j] && json[i + j] == key[j]; j++) {}
        if (key[j]) continue;
        i += j;
        while (i < got && (json[i] == ' ' || json[i] == ':' || json[i] == '\t' || json[i] == '\r' || json[i] == '\n')) i++;
        if (i >= got || json[i] != '"') return 0;
        for (i++; i < got && json[i] != '"' && n + 1 < sizeof value; i++) {
            char c = json[i];
            if (c == '\\' && i + 1 < got) {
                c = json[++i];
                if (c == 'u') return 0; /* \uXXXX escapes: not written for paths by the launcher */
            }
            value[n++] = c;
        }
        break;
    }
    if (!n) return 0;
    value[n] = 0;
    if (!MultiByteToWideChar(65001 /* CP_UTF8 */, 0, value, -1, path, PATH_CHARS)) return 0;
    n = wlen(path);
    while (n > 0 && path[n - 1] != L'\\') n--;
    path[n] = 0;
    if (!path[0] || !is_vodka_dir(path)) return 0;
    wset(vodka_dir, PATH_CHARS, path);
    return 1;
}

static int search_usual_places(void) {
    static const wchar_t *const under_profile[] = {L"Downloads", L"Desktop", L"OneDrive\\Desktop", L"Documents",
                                                   L"OneDrive\\Documents", L"Games"};
    static const wchar_t *const roots[] = {L"C:\\Games\\", L"D:\\Games\\", L"E:\\Games\\", L"D:\\", L"E:\\"};
    wchar_t place[PATH_CHARS];
    size_t i;
    /* The folder above this one, and the folders beside this one (VODKA next to it on the Desktop). */
    wset(place, PATH_CHARS, self_dir);
    {
        size_t n = wlen(place);
        if (n > 0) n--; /* past the trailing backslash */
        while (n > 0 && place[n - 1] != L'\\') n--;
        place[n] = 0;
    }
    if (place[0] && (is_vodka_dir(place) ? (wset(vodka_dir, PATH_CHARS, place), 1) : search_under(place, 2))) return 1;
    for (i = 0; i < sizeof under_profile / sizeof under_profile[0]; i++) {
        from_env(place, L"USERPROFILE", under_profile[i]);
        if (place[0] && exists(place) && search_under(place, 2)) return 1;
    }
    /* OneDrive's own folder ("OneDrive - Personal" and the like), wherever it is. */
    from_env(place, L"OneDrive", L"Desktop");
    if (place[0] && exists(place) && search_under(place, 2)) return 1;
    from_env(place, L"OneDrive", L"Documents");
    if (place[0] && exists(place) && search_under(place, 2)) return 1;
    for (i = 0; i < sizeof roots / sizeof roots[0]; i++)
        if (exists(roots[i]) && search_under(roots[i], roots[i][3] ? 2 : 1)) return 1;
    return 0;
}

/* Asks for vodka-launcher.exe with Windows' file picker; sets vodka_dir. */
static int pick_vodka(void) {
    static wchar_t picked[PATH_CHARS];
    OPENFILENAMEW ofn;
    size_t n;
    memset(&ofn, 0, sizeof ofn);
    picked[0] = 0;
    ofn.lStructSize = sizeof ofn;
    ofn.lpstrFilter = L"VODKA launcher (vodka-launcher.exe)\0vodka-launcher.exe\0\0";
    ofn.lpstrFile = picked;
    ofn.nMaxFile = PATH_CHARS;
    ofn.lpstrTitle = L"Where is VODKA? Choose vodka-launcher.exe";
    ofn.Flags = 0x00080000u /* EXPLORER */ | 0x1000u /* FILEMUSTEXIST */ | 0x800u /* PATHMUSTEXIST */ |
                0x8u /* NOCHANGEDIR */ | 0x4u /* HIDEREADONLY */;
    if (!GetOpenFileNameW(&ofn)) return 0;
    n = wlen(picked);
    while (n > 0 && picked[n - 1] != L'\\') n--;
    if (!wsame_nocase(picked + n, L"vodka-launcher.exe")) return 0;
    picked[n] = 0;
    if (!is_vodka_dir(picked)) {
        MessageBoxW(0, L"That folder has vodka-launcher.exe but no vodka.exe. Choose the vodka-launcher.exe in your "
                       L"complete VODKA folder (the one with vodka.exe and shader-replace).",
                    TITLE, MB_OK | MB_ICONWARNING);
        return 0;
    }
    wset(vodka_dir, PATH_CHARS, picked);
    return 1;
}

/* Remembers vodka_dir in VODKA-CoreUltra.ini, made UTF-16 first so any path is kept as it is. */
static void remember_vodka(void) {
    if (!exists(ini_path)) {
        static const unsigned char bom[2] = {0xFF, 0xFE};
        DWORD wrote = 0;
        HANDLE f = CreateFileW(ini_path, 0x40000000u, 0, 0, 1 /* CREATE_NEW */, 0x80, 0);
        if (f == INVALID_HANDLE) return;
        WriteFile(f, bom, 2, &wrote, 0);
        CloseHandle(f);
    }
    WritePrivateProfileStringW(L"VODKA", L"Folder", vodka_dir, ini_path);
}

/* Sets vodka_dir, or quits. */
static void find_vodka(int choose_again) {
    if (!choose_again) {
        if (is_vodka_dir(self_dir)) { wset(vodka_dir, PATH_CHARS, self_dir); return; }
        GetPrivateProfileStringW(L"VODKA", L"Folder", L"", vodka_dir, PATH_CHARS - 2, ini_path);
        with_slash(vodka_dir);
        if (vodka_dir[0] && is_vodka_dir(vodka_dir)) return;
        vodka_dir[0] = 0;
        if (from_launcher_config()) { remember_vodka(); return; }
        if (search_usual_places()) {
            wset(text, TEXT_CHARS, L"Found VODKA in:\n");
            wcat(text, TEXT_CHARS, vodka_dir);
            wcat(text, TEXT_CHARS, L"\n\nUse this copy? It is remembered for next time (VODKA-CoreUltra.exe --find "
                                   L"chooses again).\n\nNo: choose another vodka-launcher.exe.");
            if (MessageBoxW(0, text, TITLE, MB_YESNO | MB_ICONQUESTION) == IDYES) { remember_vodka(); return; }
        } else {
            if (MessageBoxW(0, L"VODKA itself isn't on this PC where this program can see it.\n\n"
                               L"This program only tunes VODKA: it needs VODKA's own folder, the one named \"vodka\" with "
                               L"vodka-launcher.exe, vodka.exe, D3D12, fsr and xess in it. Unzip the complete "
                               L"VODKA-CoreUltra package and keep its two folders, VODKA-CoreUltra and vodka, side by side; "
                               L"then start this again.\n\n"
                               L"Yes: choose vodka-launcher.exe yourself.   No: close.",
                            TITLE, MB_YESNO | MB_ICONINFORMATION) != IDYES)
                ExitProcess(0);
        }
    }
    if (pick_vodka()) { remember_vodka(); return; }
    ExitProcess(0);
}

/* --- the processor ------------------------------------------------------------------------- */

static u64 core_words[4096], cache_words[4096]; /* 32 KiB each, 8-byte aligned for the masks */

static Kinds read_kinds(void) {
    Topology t;
    DWORD core_len = sizeof core_words, cache_len = sizeof cache_words;
    Kinds none;
    memset(&none, 0, sizeof none);
    if (!GetLogicalProcessorInformationEx(0 /* RelationProcessorCore */, core_words, &core_len)) return none;
    topo_read_cores(&t, (const u8 *)core_words, (u32)core_len);
    t.l3s = 0;
    if (GetLogicalProcessorInformationEx(2 /* RelationCache */, cache_words, &cache_len))
        topo_read_l3(&t, (const u8 *)cache_words, (u32)cache_len);
    return topo_kinds(&t);
}

static void describe(wchar_t *d, const Kinds *k) {
    wset(d, TEXT_CHARS, L"Processor layout: ");
    wcat_uint(d, TEXT_CHARS, (unsigned)k->fastest_cores);
    wcat(d, TEXT_CHARS, L" P-cores (");
    wcat_mask(d, TEXT_CHARS, k->fastest);
    wcat(d, TEXT_CHARS, L"), ");
    wcat_uint(d, TEXT_CHARS, (unsigned)k->sharing_cores);
    wcat(d, TEXT_CHARS, L" E-cores sharing their L3 (");
    wcat_mask(d, TEXT_CHARS, k->sharing);
    wcat(d, TEXT_CHARS, L"), ");
    wcat_uint(d, TEXT_CHARS, (unsigned)k->island_cores);
    wcat(d, TEXT_CHARS, L" LP E-cores on the low-power island (");
    wcat_mask(d, TEXT_CHARS, k->island);
    wcat(d, TEXT_CHARS, L").\n\n");
    if (k->game && patched) {
        wcat(d, TEXT_CHARS, L"This VODKA is built with the Core Ultra patches: it places the game on the P- and E-cores and "
                            L"its background work on the LP E-cores itself, so it is started as it is.");
    } else if (k->game) {
        wcat(d, TEXT_CHARS, L"VODKA will run on the ");
        wcat_uint(d, TEXT_CHARS, (unsigned)topo_bits(k->game));
        wcat(d, TEXT_CHARS, L" P- and E-cores (processors ");
        wcat_mask(d, TEXT_CHARS, k->game);
        wcat(d, TEXT_CHARS, L"), off the low-power island, with LARP_CORES=free and ");
        wcat_uint(d, TEXT_CHARS, (unsigned)k->translators);
        wcat(d, TEXT_CHARS, L" command-list translators.");
    } else {
        wcat(d, TEXT_CHARS, L"VODKA's own core placement is already right for this processor; nothing is changed.");
    }
}

/* --- a VODKA built with the Core Ultra patches ---------------------------------------------- */

/* Whether vodka.exe in vodka_dir places its own threads on hybrid laptop chips (the Core Ultra
   patches: its text names LARP_CORES_MIN, which no upstream build has). Such a build is started
   as it is: restricting it from outside would take the low-power island from its background work. */
static int patched_build(void) {
    static char chunk[1 << 20];
    static const char needle[] = "LARP_CORES_MIN";
    const size_t m = sizeof needle - 1;
    wchar_t path[PATH_CHARS];
    size_t keep = 0;
    DWORD got = 0;
    int found = 0;
    HANDLE f;
    wset(path, PATH_CHARS, vodka_dir);
    wcat(path, PATH_CHARS, L"vodka.exe");
    f = CreateFileW(path, 0x80000000u /* GENERIC_READ */, 7, 0, 3 /* OPEN_EXISTING */, 0x08000000u /* SEQUENTIAL */, 0);
    if (f == INVALID_HANDLE) return 0;
    while (!found && ReadFile(f, chunk + keep, (DWORD)(sizeof chunk - keep), &got, 0) && got > 0) {
        size_t n = keep + got, i, j;
        for (i = 0; i + m <= n && !found; i++) {
            for (j = 0; j < m && chunk[i + j] == needle[j]; j++) {}
            found = j == m;
        }
        /* The last m - 1 bytes may start the needle: keep them for the next read. */
        keep = n < m - 1 ? n : m - 1;
        memcpy(chunk, chunk + n - keep, keep);
    }
    CloseHandle(f);
    return found;
}

/* --- running programs, power -------------------------------------------------------------- */

static int running(const wchar_t *exe) {
    PROCESSENTRY32W entry;
    HANDLE snap = CreateToolhelp32Snapshot(2 /* TH32CS_SNAPPROCESS */, 0);
    int found = 0;
    if (snap == INVALID_HANDLE) return 0;
    memset(&entry, 0, sizeof entry);
    entry.dwSize = sizeof entry;
    if (Process32FirstW(snap, &entry)) {
        do {
            if (wsame_nocase(entry.szExeFile, exe)) { found = 1; break; }
        } while (Process32NextW(snap, &entry));
    }
    CloseHandle(snap);
    return found;
}

static int on_battery(void) {
    SYSTEM_POWER_STATUS s;
    if (!GetSystemPowerStatus(&s)) return 0;
    if ((s.BatteryFlag & 128) || s.BatteryFlag == 255) return 0; /* no battery / unknown */
    return s.ACLineStatus == 0;
}

/* --- remembered state (VODKA-CoreUltra.ini) ------------------------------------------------ */

static u64 ini_u64(const wchar_t *section, const wchar_t *key) {
    wchar_t value[32];
    GetPrivateProfileStringW(section, key, L"", value, 32, ini_path);
    return parse_u64(value);
}

static void ini_set_u64(const wchar_t *section, const wchar_t *key, u64 v) {
    wchar_t value[32];
    value[0] = 0;
    wcat_u64(value, 32, v);
    WritePrivateProfileStringW(section, key, value, ini_path);
}

static u64 now_filetime(void) {
    FILETIME_ t;
    GetSystemTimeAsFileTime(&t);
    return ((u64)t.high << 32) | t.low;
}

#define FILETIME_DAY 864000000000ull

/* --- Windows' GPU timeout (TDR) ------------------------------------------------------------ */

#define HKLM ((HANDLE)(long long)(int)0x80000002)
#define GRAPHICS_DRIVERS L"SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers"
#define TDR_WANTED 10u

/* Seconds Windows lets one GPU job run before it resets the GPU (TdrDelay; 2 when unset). */
static DWORD tdr_delay(void) {
    DWORD value = 0, size = sizeof value;
    if (RegGetValueW(HKLM, GRAPHICS_DRIVERS, L"TdrDelay", 0x10 /* RRF_RT_REG_DWORD */, 0, &value, &size) != 0)
        return 2;
    return value;
}

/* Runs <program> <arguments> as administrator (Windows asks); 1 when it ran and succeeded. */
static int run_elevated_program(const wchar_t *program, const wchar_t *arguments) {
    SHELLEXECUTEINFOW info;
    static wchar_t cmd[PATH_CHARS];
    DWORD code = 1;
    if (!GetSystemDirectoryW(cmd, PATH_CHARS - 64)) return 0;
    wcat(cmd, PATH_CHARS, program);
    memset(&info, 0, sizeof info);
    info.cbSize = sizeof info;
    info.fMask = 0x40 /* SEE_MASK_NOCLOSEPROCESS */ | 0x100 /* SEE_MASK_NOASYNC */;
    info.lpVerb = L"runas";
    info.lpFile = cmd;
    info.lpParameters = arguments;
    info.nShow = 0; /* SW_HIDE */
    if (!ShellExecuteExW(&info) || !info.hProcess) return 0; /* declined (ERROR_CANCELLED) or failed */
    WaitForSingleObject(info.hProcess, 60000);
    if (!GetExitCodeProcess(info.hProcess, &code)) code = 1;
    CloseHandle(info.hProcess);
    return code == 0;
}

/* cmd.exe /c <arguments>, as administrator. */
static int run_elevated(const wchar_t *arguments) {
    return run_elevated_program(L"\\cmd.exe", arguments);
}

/* --- Windows' page file: how much memory Windows can promise (RAM + page file) --------------- */

#define GIB (1024ull * 1024 * 1024)
/* Sets the system drive's page file to 16-32 GB (Win32_PageFileSetting), as administrator. */
#define PAGEFILE_SET L"\\WindowsPowerShell\\v1.0\\powershell.exe", L"-NoProfile -NonInteractive -EncodedCommand JABFAHIAcgBvAHIAQQBjAHQAaQBvAG4AUAByAGUAZgBlAHIAZQBuAGMAZQA9ACcAUwB0AG8AcAAnAAoAJABuAGEAbQBlAD0AIgAkAGUAbgB2ADoAUwB5AHMAdABlAG0ARAByAGkAdgBlAFwAcABhAGcAZQBmAGkAbABlAC4AcwB5AHMAIgAKACQAYwBzAD0ARwBlAHQALQBDAGkAbQBJAG4AcwB0AGEAbgBjAGUAIABXAGkAbgAzADIAXwBDAG8AbQBwAHUAdABlAHIAUwB5AHMAdABlAG0ACgBpAGYAKAAkAGMAcwAuAEEAdQB0AG8AbQBhAHQAaQBjAE0AYQBuAGEAZwBlAGQAUABhAGcAZQBmAGkAbABlACkAewBTAGUAdAAtAEMAaQBtAEkAbgBzAHQAYQBuAGMAZQAgAC0ASQBuAHAAdQB0AE8AYgBqAGUAYwB0ACAAJABjAHMAIAAtAFAAcgBvAHAAZQByAHQAeQAgAEAAewBBAHUAdABvAG0AYQB0AGkAYwBNAGEAbgBhAGcAZQBkAFAAYQBnAGUAZgBpAGwAZQA9ACQAZgBhAGwAcwBlAH0AfQAKACQAcAA9AEcAZQB0AC0AQwBpAG0ASQBuAHMAdABhAG4AYwBlACAAVwBpAG4AMwAyAF8AUABhAGcAZQBGAGkAbABlAFMAZQB0AHQAaQBuAGcAIAB8ACAAVwBoAGUAcgBlAC0ATwBiAGoAZQBjAHQAIAB7ACAAJABfAC4ATgBhAG0AZQAgAC0AaQBlAHEAIAAkAG4AYQBtAGUAIAB9AAoAaQBmACgALQBuAG8AdAAgACQAcAApAHsATgBlAHcALQBDAGkAbQBJAG4AcwB0AGEAbgBjAGUAIAAtAEMAbABhAHMAcwBOAGEAbQBlACAAVwBpAG4AMwAyAF8AUABhAGcAZQBGAGkAbABlAFMAZQB0AHQAaQBuAGcAIAAtAFAAcgBvAHAAZQByAHQAeQAgAEAAewBOAGEAbQBlAD0AJABuAGEAbQBlAH0AfABPAHUAdAAtAE4AdQBsAGwAOwAgACQAcAA9AEcAZQB0AC0AQwBpAG0ASQBuAHMAdABhAG4AYwBlACAAVwBpAG4AMwAyAF8AUABhAGcAZQBGAGkAbABlAFMAZQB0AHQAaQBuAGcAIAB8ACAAVwBoAGUAcgBlAC0ATwBiAGoAZQBjAHQAIAB7ACAAJABfAC4ATgBhAG0AZQAgAC0AaQBlAHEAIAAkAG4AYQBtAGUAIAB9AH0ACgBTAGUAdAAtAEMAaQBtAEkAbgBzAHQAYQBuAGMAZQAgAC0ASQBuAHAAdQB0AE8AYgBqAGUAYwB0ACAAJABwACAALQBQAHIAbwBwAGUAcgB0AHkAIABAAHsASQBuAGkAdABpAGEAbABTAGkAegBlAD0AWwB1AGkAbgB0ADMAMgBdADEANgAzADgANAA7AE0AYQB4AGkAbQB1AG0AUwBpAHoAZQA9AFsAdQBpAG4AdAAzADIAXQAzADIANwA2ADgAfQAKAGUAeABpAHQAIAAwAA=="
/* Windows manages the page file again. */
#define PAGEFILE_UNDO L"\\WindowsPowerShell\\v1.0\\powershell.exe", L"-NoProfile -NonInteractive -EncodedCommand JABFAHIAcgBvAHIAQQBjAHQAaQBvAG4AUAByAGUAZgBlAHIAZQBuAGMAZQA9ACcAUwB0AG8AcAAnAAoAJABjAHMAPQBHAGUAdAAtAEMAaQBtAEkAbgBzAHQAYQBuAGMAZQAgAFcAaQBuADMAMgBfAEMAbwBtAHAAdQB0AGUAcgBTAHkAcwB0AGUAbQAKAFMAZQB0AC0AQwBpAG0ASQBuAHMAdABhAG4AYwBlACAALQBJAG4AcAB1AHQATwBiAGoAZQBjAHQAIAAkAGMAcwAgAC0AUAByAG8AcABlAHIAdAB5ACAAQAB7AEEAdQB0AG8AbQBhAHQAaQBjAE0AYQBuAGEAZwBlAGQAUABhAGcAZQBmAGkAbABlAD0AJAB0AHIAdQBlAH0ACgBlAHgAaQB0ACAAMAA="

/* Offers a 16-32 GB page file when RAM + page file leaves under 16 GB beyond RAM (the game, the GPU's share
   and Windows all draw on it on a laptop whose GPU has no memory of its own). 1: set, Windows must restart. */
static int offer_pagefile(int after_crash) {
    MEMORYSTATUSEX m;
    wchar_t drive[8];
    u64 avail = 0, total = 0, total_free = 0;
    int answer;
    memset(&m, 0, sizeof m);
    m.dwLength = sizeof m;
    if (!GlobalMemoryStatusEx(&m) || m.ullTotalPageFile >= m.ullTotalPhys + 16 * GIB) return 0;
    if (!GetEnvironmentVariableW(L"SystemDrive", drive, 4)) wset(drive, 8, L"C:");
    wcat(drive, 8, L"\\");
    GetDiskFreeSpaceExW(drive, &avail, &total, &total_free);
    wset(text, TEXT_CHARS, after_crash ? L"The last run stopped with the PC's memory full (VODKA's crash log).\n\n" : L"");
    wcat(text, TEXT_CHARS, L"Windows can promise programs ");
    wcat_uint(text, TEXT_CHARS, (unsigned)(m.ullTotalPageFile / GIB));
    wcat(text, TEXT_CHARS, L" GB: ");
    wcat_uint(text, TEXT_CHARS, (unsigned)((m.ullTotalPhys + GIB / 2) / GIB));
    wcat(text, TEXT_CHARS, L" GB of RAM plus its page file on the disk. On this laptop the game, the Arc GPU's memory and "
                           L"the Intel driver's compiled shaders all come out of that, and the game's first loads can use it up. ");
    if (avail < 24 * GIB) {
        wcat(text, TEXT_CHARS, L"\n\nThe page file can't grow: ");
        wcat(text, TEXT_CHARS, drive);
        wcat(text, TEXT_CHARS, L" has ");
        wcat_uint(text, TEXT_CHARS, (unsigned)(avail / GIB));
        wcat(text, TEXT_CHARS, L" GB free. Free up 24 GB or more there (Settings > System > Storage), then start this again.");
        MessageBoxW(0, text, TITLE, MB_OK | MB_ICONWARNING);
        return 0;
    }
    wcat(text, TEXT_CHARS, L"\n\nSet the page file on ");
    wcat(text, TEXT_CHARS, drive);
    wcat(text, TEXT_CHARS, L" to 16 GB, growing to 32 GB? (");
    wcat_uint(text, TEXT_CHARS, (unsigned)(avail / GIB));
    wcat(text, TEXT_CHARS, L" GB free there.) Windows asks for administrator approval; it applies after Windows restarts. "
                           L"Undo: VODKA-CoreUltra.exe --undo-pagefile.\n\n"
                           L"Yes: set it.   No: not now.   Cancel: quit.");
    answer = MessageBoxW(0, text, TITLE, MB_YESNOCANCEL | MB_ICONQUESTION);
    if (answer == IDCANCEL) ExitProcess(0);
    if (answer != IDYES) return 0;
    if (!run_elevated_program(PAGEFILE_SET)) {
        MessageBoxW(0, L"The page file was not changed (administrator approval declined, or Windows refused).", TITLE,
                    MB_OK | MB_ICONWARNING);
        return 0;
    }
    return 1;
}

static void undo_pagefile(void) {
    if (MessageBoxW(0, L"Let Windows manage the page file again? Administrator approval, then a restart.", TITLE,
                    MB_YESNO | MB_ICONQUESTION) != IDYES)
        return;
    MessageBoxW(0, run_elevated_program(PAGEFILE_UNDO) ? L"Done. Restart Windows for it to apply." : L"Nothing was changed.",
                TITLE, MB_OK | MB_ICONINFORMATION);
}

/* Offers the longer GPU timeout; returns 1 when it was raised (Windows must restart before it applies). */
static int offer_gpu_timeout(int after_crash) {
    DWORD now = tdr_delay();
    wset(text, TEXT_CHARS, after_crash ? L"The last run ended with a GPU reset (Device Removed / Device Hung).\n\n" : L"");
    wcat(text, TEXT_CHARS,
         L"Windows resets any GPU whose work takes longer than ");
    wcat_uint(text, TEXT_CHARS, (unsigned)now);
    wcat(text, TEXT_CHARS,
         L" seconds (TdrDelay). The Arc B390 shares the laptop's memory and power with the processor, and the "
         L"game's first frames in the world (ray tracing structures for the whole city, new mesh pipelines) can take "
         L"it longer than that: Windows then stops the game even though nothing is wrong.\n\n"
         L"Raise the limit to 10 seconds (TdrDelay) and 20 seconds (TdrDdiDelay)?\n"
         L"Windows asks for administrator approval; the change applies after Windows restarts. A real GPU fault is "
         L"still caught, only later. Undo any time: VODKA-CoreUltra.exe --undo-gpu-timeout.\n\n"
         L"Yes: raise it.   No: not now (asked again after the next GPU reset).   Cancel: quit.");
    {
        int answer = MessageBoxW(0, text, TITLE, MB_YESNOCANCEL | MB_ICONQUESTION);
        if (answer == IDCANCEL) ExitProcess(0);
        if (answer != IDYES) return 0;
    }
    if (!run_elevated(L"/c reg add \"HKLM\\" GRAPHICS_DRIVERS L"\" /v TdrDelay /t REG_DWORD /d 10 /f && "
                      L"reg add \"HKLM\\" GRAPHICS_DRIVERS L"\" /v TdrDdiDelay /t REG_DWORD /d 20 /f") ||
        tdr_delay() < TDR_WANTED) {
        MessageBoxW(0, L"The GPU timeout was not changed (administrator approval declined, or reg.exe failed).",
                    TITLE, MB_OK | MB_ICONWARNING);
        return 0;
    }
    return 1;
}

static void undo_gpu_timeout(void) {
    if (MessageBoxW(0, L"Put Windows' GPU timeout back to its defaults (2 s and 5 s)? Administrator approval, then a "
                       L"restart.", TITLE, MB_YESNO | MB_ICONQUESTION) != IDYES)
        return;
    if (run_elevated(L"/c reg delete \"HKLM\\" GRAPHICS_DRIVERS L"\" /v TdrDelay /f & "
                     L"reg delete \"HKLM\\" GRAPHICS_DRIVERS L"\" /v TdrDdiDelay /f & exit /b 0") &&
        tdr_delay() == 2)
        MessageBoxW(0, L"Done. Restart Windows for it to apply.", TITLE, MB_OK | MB_ICONINFORMATION);
    else
        MessageBoxW(0, L"Nothing was changed.", TITLE, MB_OK | MB_ICONWARNING);
}

/* --- battery or charger ------------------------------------------------------------------- */

/* Decided at each start. This laptop is played on battery (its graphics misbehave when it is plugged in at
   100 %), where Windows holds the Arc B390 far below its plugged-in clocks: there the game renders at half the
   output's width and height (upscaler_mode = performance: 960x600 for 1920x1200) with stronger sharpening; on the
   charger at two thirds (quality: 1280x800). VODKA reads these from settings.ini only (the launcher removes the
   setting's variables), so they are written into [picture] of every settings.ini under
   %APPDATA%\app.skuza.vodka\data\*\. [Tuning] BatteryMode / PluggedMode (an upscaler_mode choice, or "game" to
   leave the file alone) and BatterySharpening / PluggedSharpening (off, 0.1 ... 1) change them. */
static void power_picture(void) {
    static wchar_t base[PATH_CHARS], pattern[PATH_CHARS], path[PATH_CHARS], mode[24], sharp[8];
    static WIN32_FIND_DATAW dir, file;
    HANDLE dirs, one;
    DWORD got;
    int battery = on_battery();
    int lean = GetPrivateProfileIntW(L"Tuning", L"LeanEffects", 1, ini_path) != 0;
    GetPrivateProfileStringW(L"Tuning", battery ? L"BatteryMode" : L"PluggedMode", battery ? L"performance" : L"quality",
                             mode, 24, ini_path);
    GetPrivateProfileStringW(L"Tuning", battery ? L"BatterySharpening" : L"PluggedSharpening", battery ? L"0.5" : L"0.3",
                             sharp, 8, ini_path);
    WritePrivateProfileStringW(L"State", L"Power", battery ? L"battery" : L"charger", ini_path);
    got = GetEnvironmentVariableW(L"APPDATA", base, PATH_CHARS - 64);
    if (!got || got >= PATH_CHARS - 64) return;
    wcat(base, PATH_CHARS, L"\\app.skuza.vodka\\data\\");
    wset(pattern, PATH_CHARS, base);
    wcat(pattern, PATH_CHARS, L"*");
    dirs = FindFirstFileW(pattern, &dir);
    if (dirs == INVALID_HANDLE) return;
    do {
        if (!(dir.dwFileAttributes & ATTR_DIRECTORY) || dir.cFileName[0] == L'.') continue;
        wset(path, PATH_CHARS, base);
        wcat(path, PATH_CHARS, dir.cFileName);
        wcat(path, PATH_CHARS, L"\\settings.ini");
        one = FindFirstFileW(path, &file);
        if (one == INVALID_HANDLE) continue;
        FindClose(one);
        if (mode[0] && !wsame_nocase(mode, L"game")) WritePrivateProfileStringW(L"picture", L"upscaler_mode", mode, path);
        if (sharp[0] && !wsame_nocase(sharp, L"game"))
            WritePrivateProfileStringW(L"picture", L"upscaler_sharpening", sharp, path);
        /* [Tuning] LeanEffects=1 (the default): depth of field, motion blur and heat haze off. At 12 to 20 frames a
           second they smear the picture, and each costs GPU time. 0 leaves the file's own values. */
        if (lean) {
            WritePrivateProfileStringW(L"picture", L"depth_of_field", L"off", path);
            WritePrivateProfileStringW(L"picture", L"motion_blur", L"off", path);
            WritePrivateProfileStringW(L"picture", L"heat_haze", L"off", path);
        }
    } while (FindNextFileW(dirs, &dir));
    FindClose(dirs);
}

static int frame_generation_off(void); /* the profile's switches, further down */
static int profile_xess(void);

/* --- self-healing: the fixes stay fixed ----------------------------------------------------- */

/* Every start puts back what an earlier fix set and something since undid: the launcher's Update button,
   a reset in the launcher, a test switch left on, a profile script run after a crash. On this laptop each of
   these brought an old problem back once:
   - the launcher's Update button replaces vodka.exe with an upstream build, which has none of the Intel fixes
     (heal_build: the tuned build is kept in pinned\ beside this program and offered back);
   - ray tracing switched on hung the Arc B390 at the world's start, and the profile script of 2.10 switched it
     on after a crash (launcher-config.json "rt");
   - without lazy pipelines a shader rebuild held the game on its loading screen for an hour ("lazyPipelines");
   - async compute and GPU crash diagnostics cost frames and changed nothing for the crash ("asyncCompute",
     "gpuCrashDiagnostics": the Diagnose switch below asks for crash data for one start);
   - the D3D12 debug layer left on in [Tuning] Env made the next pipeline build six times slower (Env now holds
     for one start only: heal_env);
   - the picture: gamma back at the title's 15 made the interiors black, and frame generation ended runs in a
     GPU reset (heal_settings).
   [Tuning] SelfHeal=0 turns all of it off. Each repair is a line in %APPDATA%\app.skuza.vodka\logs\self-heal.log,
   and their count in [State] LastHeal. */

static wchar_t heal_dir[PATH_CHARS]; /* %APPDATA%\app.skuza.vodka\ */
static unsigned heals;

static int heal_on(void) { return GetPrivateProfileIntW(L"Tuning", L"SelfHeal", 1, ini_path) != 0; }

static int find_heal_dir(void) {
    DWORD got = GetEnvironmentVariableW(L"APPDATA", heal_dir, PATH_CHARS - 64);
    if (!got || got >= PATH_CHARS - 64) return 0;
    wcat(heal_dir, PATH_CHARS, L"\\app.skuza.vodka\\");
    return exists(heal_dir);
}

/* Plain ASCII text added to a wide string. */
static void wcat_ascii(wchar_t *d, size_t cap, const char *s) {
    size_t n = wlen(d);
    while (*s && n + 1 < cap) d[n++] = (wchar_t)(unsigned char)*s++;
    d[n] = 0;
}

static void wcat_2(wchar_t *d, size_t cap, unsigned v) {
    wchar_t two[3];
    two[0] = (wchar_t)(L'0' + v / 10 % 10);
    two[1] = (wchar_t)(L'0' + v % 10);
    two[2] = 0;
    wcat(d, cap, two);
}

/* One line in logs\self-heal.log: the time, then what was put back and why. */
static void heal_note(const wchar_t *what) {
    static wchar_t line[TEXT_CHARS], path[PATH_CHARS];
    static char bytes[3 * TEXT_CHARS];
    SYSTEMTIME_ t;
    HANDLE f;
    int n;
    DWORD put;
    heals++;
    if (!heal_dir[0]) return;
    GetLocalTime(&t);
    line[0] = 0;
    wcat_uint(line, TEXT_CHARS, t.wYear);
    wcat(line, TEXT_CHARS, L"-");
    wcat_2(line, TEXT_CHARS, t.wMonth);
    wcat(line, TEXT_CHARS, L"-");
    wcat_2(line, TEXT_CHARS, t.wDay);
    wcat(line, TEXT_CHARS, L" ");
    wcat_2(line, TEXT_CHARS, t.wHour);
    wcat(line, TEXT_CHARS, L":");
    wcat_2(line, TEXT_CHARS, t.wMinute);
    wcat(line, TEXT_CHARS, L"  ");
    wcat(line, TEXT_CHARS, what);
    wcat(line, TEXT_CHARS, L"\r\n");
    n = WideCharToMultiByte(65001 /* UTF-8 */, 0, line, -1, bytes, (int)sizeof bytes, 0, 0);
    if (n <= 1) return;
    wset(path, PATH_CHARS, heal_dir);
    wcat(path, PATH_CHARS, L"logs");
    CreateDirectoryW(path, 0);
    wcat(path, PATH_CHARS, L"\\self-heal.log");
    f = CreateFileW(path, 0x4u /* FILE_APPEND_DATA */, 3, 0, 4 /* OPEN_ALWAYS */, 0x80u, 0);
    if (f == INVALID_HANDLE) return;
    WriteFile(f, bytes, (DWORD)(n - 1), &put, 0);
    CloseHandle(f);
}

/* key in [picture] of the settings.ini at path set to want, unless it is so already. */
static void heal_picture(const wchar_t *path, const wchar_t *key, const wchar_t *want, const wchar_t *why) {
    wchar_t have[40];
    static wchar_t what[TEXT_CHARS];
    if (!want[0] || wsame_nocase(want, L"game")) return;
    GetPrivateProfileStringW(L"picture", key, L"", have, 40, path);
    if (wsame_nocase(have, want)) return;
    WritePrivateProfileStringW(L"picture", key, want, path);
    wset(what, TEXT_CHARS, L"settings.ini: ");
    wcat(what, TEXT_CHARS, key);
    wcat(what, TEXT_CHARS, L" ");
    wcat(what, TEXT_CHARS, have[0] ? have : L"(unset)");
    wcat(what, TEXT_CHARS, L" -> ");
    wcat(what, TEXT_CHARS, want);
    wcat(what, TEXT_CHARS, L": ");
    wcat(what, TEXT_CHARS, why);
    heal_note(what);
}

/* The picture: after power_picture, which chose the render scale for battery or charger. [Tuning] GammaFloor
   (17: the present's grade, LARP_GRADE, lifts the dark tones since 0.7.1, so a higher floor only washes out
   the sky), DrawScale (80%), CrowdDensity and TrafficDensity (75%); "game" leaves one alone. Gamma is a floor, so
   a brighter picture chosen in F10 stays. */
static void heal_settings(void) {
    static wchar_t base[PATH_CHARS], pattern[PATH_CHARS], path[PATH_CHARS], value[16];
    static WIN32_FIND_DATAW dir, file;
    HANDLE dirs, one;
    if (!heal_on() || !heal_dir[0]) return;
    wset(base, PATH_CHARS, heal_dir);
    wcat(base, PATH_CHARS, L"data\\");
    wset(pattern, PATH_CHARS, base);
    wcat(pattern, PATH_CHARS, L"*");
    dirs = FindFirstFileW(pattern, &dir);
    if (dirs == INVALID_HANDLE) return;
    do {
        unsigned floor, gamma;
        if (!(dir.dwFileAttributes & ATTR_DIRECTORY) || dir.cFileName[0] == L'.') continue;
        wset(path, PATH_CHARS, base);
        wcat(path, PATH_CHARS, dir.cFileName);
        wcat(path, PATH_CHARS, L"\\settings.ini");
        one = FindFirstFileW(path, &file);
        if (one == INVALID_HANDLE) continue;
        FindClose(one);
        floor = GetPrivateProfileIntW(L"Tuning", L"GammaFloor", 17, ini_path);
        gamma = GetPrivateProfileIntW(L"picture", L"gamma", 15, path);
        if (floor <= 30 && gamma < floor) {
            value[0] = 0;
            wcat_uint(value, 16, floor);
            heal_picture(path, L"gamma", value,
                         L"interiors are near black below it while ray tracing is off (raise it in F10, never lower)");
        }
        if (frame_generation_off())
            heal_picture(path, L"frame_generation", L"off", L"frame generation ended runs in a GPU reset on the Arc B390");
        heal_picture(path, L"upscaler", profile_xess() ? L"xess" : L"fsr", L"the laptop profile's upscaler");
        GetPrivateProfileStringW(L"Tuning", L"DrawScale", L"80%", value, 16, ini_path);
        heal_picture(path, L"draw_scale", value, L"fewer distant draws: the Arc B390 runs at 100% in the city");
        GetPrivateProfileStringW(L"Tuning", L"CrowdDensity", L"75%", value, 16, ini_path);
        heal_picture(path, L"crowd_density", value, L"fewer people to animate and draw");
        GetPrivateProfileStringW(L"Tuning", L"TrafficDensity", L"75%", value, 16, ini_path);
        heal_picture(path, L"traffic_density", value, L"fewer cars to simulate and draw");
    } while (FindNextFileW(dirs, &dir));
    FindClose(dirs);
}

/* launcher-config.json: the launcher's own settings. [Tuning] RayTracing=1 keeps "rt" at hardware (a number:
   "on" reads as 0),
   LazyPipelines=0 lets the full pipeline list load again. */
static void heal_launcher_config(void) {
    static char json[1 << 18], old[48];
    static wchar_t path[PATH_CHARS], temp[PATH_CHARS], keep[PATH_CHARS], what[TEXT_CHARS];
    static const struct {
        const char *key;
        const char *want;
        const wchar_t *why;
    } fixed[] = {
        {"rt", "\"off\"", L"ray tracing hung the Arc B390 at the world's start (RayTracing=1 keeps it)"},
        {"lazyPipelines", "true", L"without it a shader rebuild held the loading screen for an hour"},
        {"asyncCompute", "false", L"the title's async compute on its own queue: no gain on the Arc B390, more risk"},
        {"gpuCrashDiagnostics", "false", L"crash data costs frames; [State] Diagnose=2 asks for it for one start"},
    };
    HANDLE f;
    long long size = 0;
    DWORD got = 0, put = 0;
    size_t n, i;
    int changed = 0;
    if (!heal_on() || !heal_dir[0]) return;
    wset(path, PATH_CHARS, heal_dir);
    wcat(path, PATH_CHARS, L"launcher-config.json");
    f = CreateFileW(path, 0x80000000u, 1, 0, 3, 0, 0);
    if (f == INVALID_HANDLE) return;
    if (!GetFileSizeEx(f, &size) || size <= 0 || size > (long long)sizeof json / 2 ||
        !ReadFile(f, json, (DWORD)size, &got, 0) || got != (DWORD)size) {
        CloseHandle(f);
        return;
    }
    CloseHandle(f);
    n = got;
    for (i = 0; i < sizeof fixed / sizeof fixed[0]; i++) {
        const char *want = fixed[i].want;
        int r;
        if (i == 0 && GetPrivateProfileIntW(L"Tuning", L"RayTracing", 0, ini_path)) want = "\"hardware\"";
        if (i == 1 && !GetPrivateProfileIntW(L"Tuning", L"LazyPipelines", 1, ini_path)) continue;
        r = sh_json_set(json, &n, sizeof json, fixed[i].key, want, old, sizeof old);
        if (r != 1) continue;
        changed = 1;
        wset(what, TEXT_CHARS, L"launcher-config.json: ");
        wcat_ascii(what, TEXT_CHARS, fixed[i].key);
        wcat(what, TEXT_CHARS, L" ");
        wcat_ascii(what, TEXT_CHARS, old);
        wcat(what, TEXT_CHARS, L" -> ");
        wcat_ascii(what, TEXT_CHARS, want);
        wcat(what, TEXT_CHARS, L": ");
        wcat(what, TEXT_CHARS, fixed[i].why);
        heal_note(what);
    }
    if (!changed) return;
    /* Written beside it, then moved over it: a half-written settings file would lose every setting. */
    wset(temp, PATH_CHARS, path);
    wcat(temp, PATH_CHARS, L".heal-new");
    wset(keep, PATH_CHARS, path);
    wcat(keep, PATH_CHARS, L".before-heal");
    f = CreateFileW(temp, 0x40000000u /* GENERIC_WRITE */, 0, 0, 2 /* CREATE_ALWAYS */, 0x80u, 0);
    if (f == INVALID_HANDLE) return;
    if (!WriteFile(f, json, (DWORD)n, &put, 0) || put != (DWORD)n) {
        CloseHandle(f);
        return;
    }
    CloseHandle(f);
    CopyFileW(path, keep, 0);
    if (!MoveFileExW(temp, path, 1 /* REPLACE_EXISTING */)) heal_note(L"launcher-config.json: could not be replaced");
}

/* Whether a and b are the same file by size and last write (CopyFileW keeps the time). */
static int same_file(const wchar_t *a, const wchar_t *b) {
    static WIN32_FIND_DATAW x, y;
    HANDLE h = FindFirstFileW(a, &x);
    if (h == INVALID_HANDLE) return 0;
    FindClose(h);
    h = FindFirstFileW(b, &y);
    if (h == INVALID_HANDLE) return 0;
    FindClose(h);
    return x.nFileSizeLow == y.nFileSizeLow && x.nFileSizeHigh == y.nFileSizeHigh &&
           x.ftLastWriteTime.low == y.ftLastWriteTime.low && x.ftLastWriteTime.high == y.ftLastWriteTime.high;
}

/* The tuned vodka.exe (one with the Core Ultra patches) is kept in pinned\ beside this program, the newest
   one each start. When vodka.exe has lost the patches (the launcher's Update button, a fresh download), the
   pinned one is offered back; the other is kept as vodka.exe.upstream. */
static void heal_build(void) {
    static wchar_t exe[PATH_CHARS], dir[PATH_CHARS], pin[PATH_CHARS], other[PATH_CHARS];
    if (!heal_on()) return;
    wset(exe, PATH_CHARS, vodka_dir);
    wcat(exe, PATH_CHARS, L"vodka.exe");
    wset(dir, PATH_CHARS, self_dir);
    wcat(dir, PATH_CHARS, L"pinned");
    wset(pin, PATH_CHARS, dir);
    wcat(pin, PATH_CHARS, L"\\vodka.exe");
    if (patched) {
        if (same_file(exe, pin)) return;
        CreateDirectoryW(dir, 0);
        if (CopyFileW(exe, pin, 0)) heal_note(L"vodka.exe: this tuned build is now the one kept in pinned\\");
        return;
    }
    if (!exists(pin)) return;
    /* An upstream build kept once at your choice (the launcher's update to a newer VODKA, say) is not asked
       about again while vodka.exe stays that file ([State] KeptUpstream: its size and last write). */
    {
        static WIN32_FIND_DATAW now;
        static wchar_t sign[64], kept[64];
        HANDLE h = FindFirstFileW(exe, &now);
        sign[0] = 0;
        if (h != INVALID_HANDLE) {
            FindClose(h);
            wcat_u64(sign, 64, ((u64)now.nFileSizeHigh << 32) | now.nFileSizeLow);
            wcat(sign, 64, L":");
            wcat_u64(sign, 64, ((u64)now.ftLastWriteTime.high << 32) | now.ftLastWriteTime.low);
        }
        GetPrivateProfileStringW(L"State", L"KeptUpstream", L"", kept, 64, ini_path);
        if (sign[0] && wsame_nocase(sign, kept)) return;
        if (MessageBoxW(0,
                        L"vodka.exe no longer has the Intel Core Ultra fixes: the launcher's Update button (or a new "
                        L"download) replaced it with an upstream build.\n\n"
                        L"Yes: put the tuned build back (the other one is kept beside it as vodka.exe.upstream).\n"
                        L"No: keep this build. You will not be asked again about this file.",
                        TITLE, MB_YESNO | MB_ICONQUESTION) != IDYES) {
            WritePrivateProfileStringW(L"State", L"KeptUpstream", sign, ini_path);
            heal_note(L"vodka.exe: an upstream build, kept at your choice (not asked again for this file)");
            return;
        }
    }
    wset(other, PATH_CHARS, exe);
    wcat(other, PATH_CHARS, L".upstream");
    if (MoveFileExW(exe, other, 1) && CopyFileW(pin, exe, 0)) {
        patched = patched_build();
        heal_note(L"vodka.exe: the tuned build put back from pinned\\ (the upstream one is vodka.exe.upstream)");
    } else {
        heal_note(L"vodka.exe: could not put the tuned build back");
    }
}

/* --- GPU resets in VODKA's crash log ------------------------------------------------------- */

/* The newest crashes.log under %APPDATA%\app.skuza.vodka\data\*\ (or under LARP_DATA_DIR);
   its last write time, or 0. */
static u64 newest_crash_log(void) {
    static wchar_t base[PATH_CHARS], pattern[PATH_CHARS], path[PATH_CHARS];
    static WIN32_FIND_DATAW dir, file;
    HANDLE dirs, one;
    u64 newest = 0;
    int pass;
    crash_log[0] = 0;
    for (pass = 0; pass < 2; pass++) {
        DWORD got;
        if (pass == 0) {
            got = GetEnvironmentVariableW(L"LARP_DATA_DIR", base, PATH_CHARS - 64);
        } else {
            got = GetEnvironmentVariableW(L"APPDATA", base, PATH_CHARS - 64);
            if (got && got < PATH_CHARS - 64) wcat(base, PATH_CHARS, L"\\app.skuza.vodka\\data");
        }
        if (!got || got >= PATH_CHARS - 64) continue;
        with_slash(base);
        wset(pattern, PATH_CHARS, base);
        wcat(pattern, PATH_CHARS, L"*");
        dirs = FindFirstFileW(pattern, &dir);
        if (dirs == INVALID_HANDLE) continue;
        do {
            if (!(dir.dwFileAttributes & ATTR_DIRECTORY) || dir.cFileName[0] == L'.') continue;
            wset(path, PATH_CHARS, base);
            wcat(path, PATH_CHARS, dir.cFileName);
            wcat(path, PATH_CHARS, L"\\crashes.log");
            one = FindFirstFileW(path, &file);
            if (one == INVALID_HANDLE) continue;
            FindClose(one);
            {
                u64 t = ((u64)file.ftLastWriteTime.high << 32) | file.ftLastWriteTime.low;
                if (t > newest) { newest = t; wset(crash_log, PATH_CHARS, path); }
            }
        } while (FindNextFileW(dirs, &dir));
        FindClose(dirs);
    }
    return newest;
}

static int has_bytes(const char *hay, size_t n, const char *needle) {
    size_t m = 0, i, j;
    while (needle[m]) m++;
    for (i = 0; i + m <= n; i++) {
        for (j = 0; j < m; j++) {
            char a = hay[i + j], b = needle[j];
            if (a >= 'a' && a <= 'z') a = (char)(a - 32);
            if (a != b) break;
        }
        if (j == m) return 1;
    }
    return 0;
}

/* Whether the newest entry of crash_log is a GPU reset (0x887A0005 removed, 6 hung, 7 reset). */
#define CRASH_GPU_RESET 1
#define CRASH_FRAME_GENERATION 2
#define CRASH_OTHER 3

/* What the newest entry of crash_log is: a GPU reset (0x887A0005 removed, 6 hung, 7 reset), a fault inside
   FSR's or XeSS's frame generation, or another crash; 0 when it can't be read. */
static int last_crash_kind(void) {
    static char tail[8192];
    DWORD got = 0;
    long long size = 0;
    size_t start = 0, i;
    HANDLE f = CreateFileW(crash_log, 0x80000000u /* GENERIC_READ */, 7, 0, 3 /* OPEN_EXISTING */, 0x80, 0);
    if (f == INVALID_HANDLE) return 0;
    if (GetFileSizeEx(f, &size) && size > (long long)sizeof tail)
        SetFilePointerEx(f, -(long long)sizeof tail, 0, 2 /* FILE_END */);
    if (!ReadFile(f, tail, sizeof tail, &got, 0)) got = 0;
    CloseHandle(f);
    /* Entries start "unix time <seconds>, process <id>": look only at the last one. */
    for (i = 0; i + 10 <= got; i++)
        if (has_bytes(tail + i, 10, "UNIX TIME ")) start = i;
    if (!got) return 0;
    if (has_bytes(tail + start, got - start, "887A0005") || has_bytes(tail + start, got - start, "887A0006") ||
        has_bytes(tail + start, got - start, "887A0007"))
        return CRASH_GPU_RESET;
    if (has_bytes(tail + start, got - start, "FRAMEGENERATION_DX12.DLL") ||
        has_bytes(tail + start, got - start, "LIBXESS_FG.DLL") || has_bytes(tail + start, got - start, "LIBXELL.DLL"))
        return CRASH_FRAME_GENERATION;
    return CRASH_OTHER;
}

/* A crash logged after the last start through this program (or, the first time, in the last week) that no
   dialog has dealt with yet; its kind in *kind. */
static u64 unseen_crash(int *kind) {
    u64 logged = newest_crash_log();
    u64 since = ini_u64(L"State", L"LastStart");
    u64 seen = ini_u64(L"State", L"CrashSeen");
    if (!since) since = now_filetime() - 7 * FILETIME_DAY;
    if (seen > since) since = seen;
    if (!logged || logged <= since || !(*kind = last_crash_kind())) return 0;
    return logged;
}

/* --- what is using the PC's memory before the game starts ---------------------------------- */

typedef struct {
    wchar_t name[64];
    u64 bytes; /* the larger of its private memory and its working set */
} Hog;

#define HOGS 8
static Hog hogs[HOGS];
static wchar_t report[TEXT_CHARS];

/* The programs using the most memory, summed by program name (a browser's many processes count once). */
static void find_hogs(void) {
    static Hog all[256];
    int used = 0, i, j;
    PROCESSENTRY32W entry;
    HANDLE snap = CreateToolhelp32Snapshot(2 /* TH32CS_SNAPPROCESS */, 0);
    memset(hogs, 0, sizeof hogs);
    if (snap == INVALID_HANDLE) return;
    entry.dwSize = sizeof entry;
    if (Process32FirstW(snap, &entry)) do {
        PROCESS_MEMORY_COUNTERS_EX m;
        u64 bytes = 0;
        HANDLE p = OpenProcess(0x1000 /* QUERY_LIMITED_INFORMATION */, 0, entry.th32ProcessID);
        if (!p) continue;
        memset(&m, 0, sizeof m);
        m.cb = sizeof m;
        if (K32GetProcessMemoryInfo(p, &m, sizeof m)) bytes = m.PrivateUsage > m.WorkingSetSize ? m.PrivateUsage : m.WorkingSetSize;
        CloseHandle(p);
        if (bytes < 64ull << 20) continue;
        for (i = 0; i < used && !wsame_nocase(all[i].name, entry.szExeFile); i++) {}
        if (i == used) {
            if (used == 256) continue;
            wset(all[used].name, 64, entry.szExeFile);
            all[used++].bytes = 0;
        }
        all[i].bytes += bytes;
    } while (Process32NextW(snap, &entry));
    CloseHandle(snap);
    for (j = 0; j < HOGS; j++) {
        int best = -1;
        for (i = 0; i < used; i++)
            if (all[i].bytes && (best < 0 || all[i].bytes > all[best].bytes)) best = i;
        if (best < 0) break;
        hogs[j] = all[best];
        all[best].bytes = 0;
    }
}

static void wcat_gb(wchar_t *d, size_t cap, u64 bytes) {
    u64 tenths = (bytes * 10 + GIB / 2) / GIB;
    wcat_uint(d, cap, (unsigned)(tenths / 10));
    wcat(d, cap, L".");
    wcat_uint(d, cap, (unsigned)(tenths % 10));
    wcat(d, cap, L" GB");
}

/* Writes report to %APPDATA%\app.skuza.vodka\logs\coreultra.log (UTF-16), beside VODKA's own logs. */
static void save_report(void) {
    static wchar_t path[PATH_CHARS];
    static const unsigned char bom[2] = {0xFF, 0xFE};
    DWORD wrote = 0;
    HANDLE f;
    from_env(path, L"APPDATA", L"app.skuza.vodka\\logs");
    if (!path[0] || !exists(path)) return;
    wcat(path, PATH_CHARS, L"coreultra.log");
    f = CreateFileW(path, 0x40000000u /* GENERIC_WRITE */, 1, 0, 2 /* CREATE_ALWAYS */, 0x80, 0);
    if (f == INVALID_HANDLE) return;
    WriteFile(f, bom, 2, &wrote, 0);
    WriteFile(f, report, (DWORD)(wlen(report) * sizeof(wchar_t)), &wrote, 0);
    CloseHandle(f);
}

/* Memory, page file, disk and GPU timeout, and the programs holding memory, into report (and the log). Before
   a start, when other programs hold over 9 GB of the RAM, names them and offers to look again once some are
   closed. Returns 0 to quit. */
static int check_memory(const Kinds *k, int ask) {
    MEMORYSTATUSEX m;
    wchar_t drive[8], paging[256];
    DWORD size = sizeof paging;
    u64 avail = 0, total = 0, total_free = 0, in_use;
    int i;
    for (;;) {
        memset(&m, 0, sizeof m);
        m.dwLength = sizeof m;
        if (!GlobalMemoryStatusEx(&m)) return 1;
        in_use = m.ullTotalPhys - m.ullAvailPhys;
        find_hogs();
        if (!GetEnvironmentVariableW(L"SystemDrive", drive, 4)) wset(drive, 8, L"C:");
        wcat(drive, 8, L"\\");
        GetDiskFreeSpaceExW(drive, &avail, &total, &total_free);
        paging[0] = 0;
        if (RegGetValueW(HKLM, L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Memory Management", L"PagingFiles",
                         0x20 /* RRF_RT_REG_MULTI_SZ */, 0, paging, &size) != 0)
            wset(paging, 256, L"(unread)");
        wset(report, TEXT_CHARS, L"VODKA-CoreUltra.exe 2.3 memory check\r\nRAM ");
        wcat_gb(report, TEXT_CHARS, m.ullTotalPhys);
        wcat(report, TEXT_CHARS, L", in use ");
        wcat_gb(report, TEXT_CHARS, in_use);
        wcat(report, TEXT_CHARS, L" (");
        wcat_uint(report, TEXT_CHARS, (unsigned)m.dwMemoryLoad);
        wcat(report, TEXT_CHARS, L" %)\r\nWindows can promise ");
        wcat_gb(report, TEXT_CHARS, m.ullTotalPageFile);
        wcat(report, TEXT_CHARS, L", still free ");
        wcat_gb(report, TEXT_CHARS, m.ullAvailPageFile);
        wcat(report, TEXT_CHARS, L"\r\nPage file setting: ");
        wcat(report, TEXT_CHARS, paging);
        wcat(report, TEXT_CHARS, L"\r\nFree on ");
        wcat(report, TEXT_CHARS, drive);
        wcat(report, TEXT_CHARS, L" ");
        wcat_gb(report, TEXT_CHARS, avail);
        wcat(report, TEXT_CHARS, L"\r\nGPU timeout (TdrDelay) ");
        wcat_uint(report, TEXT_CHARS, (unsigned)tdr_delay());
        wcat(report, TEXT_CHARS, L" s\r\nCore Ultra build: ");
        wcat(report, TEXT_CHARS, patched ? L"yes" : L"no");
        wcat(report, TEXT_CHARS, L"; hybrid laptop chip: ");
        wcat(report, TEXT_CHARS, k->island_cores ? L"yes" : L"no");
        wcat(report, TEXT_CHARS, L"\r\nPrograms using the most memory:\r\n");
        for (i = 0; i < HOGS && hogs[i].bytes; i++) {
            wcat(report, TEXT_CHARS, L"  ");
            wcat(report, TEXT_CHARS, hogs[i].name);
            wcat(report, TEXT_CHARS, L"  ");
            wcat_gb(report, TEXT_CHARS, hogs[i].bytes);
            wcat(report, TEXT_CHARS, L"\r\n");
        }
        save_report();
        if (!ask || in_use < 9 * GIB) return 1;
        wset(text, TEXT_CHARS, L"Other programs are using ");
        wcat_gb(text, TEXT_CHARS, in_use);
        wcat(text, TEXT_CHARS, L" of this laptop's ");
        wcat_gb(text, TEXT_CHARS, m.ullTotalPhys);
        wcat(text, TEXT_CHARS, L" of memory before the game starts. The game needs about 20 GB, and the Arc GPU has no "
                               L"memory of its own: it uses the same RAM. The last runs crashed with memory full.\n\n"
                               L"Using the most memory now:\n");
        for (i = 0; i < 6 && hogs[i].bytes; i++) {
            wcat(text, TEXT_CHARS, L"    ");
            wcat(text, TEXT_CHARS, hogs[i].name);
            wcat(text, TEXT_CHARS, L"  ");
            wcat_gb(text, TEXT_CHARS, hogs[i].bytes);
            wcat(text, TEXT_CHARS, L"\n");
        }
        wcat(text, TEXT_CHARS, L"\nClose what you don't need (browsers, other launchers, the Claude desktop app, "
                               L"anything in the taskbar's hidden icons), then press Yes to check again.\n\n"
                               L"Yes: check again.   No: start anyway.   Cancel: quit.");
        {
            int answer = MessageBoxW(0, text, TITLE, MB_YESNOCANCEL | MB_ICONWARNING);
            if (answer == IDCANCEL) return 0;
            if (answer == IDNO) return 1;
        }
    }
}

/* --- the laptop profile (Start-VODKA-CoreUltra.ps1) ---------------------------------------- */

static unsigned stability_level(void) {
    u64 level = ini_u64(L"Tuning", L"Stability");
    return level > 2 ? 2u : (unsigned)level;
}

/* Frame generation turned off for this laptop ([Tuning] FrameGeneration=off; --fg-off, --fg-on). */
static int frame_generation_off(void) {
    wchar_t value[8];
    /* Off unless turned on: on a Core Ultra X9 388H's Arc B390, XeSS's and FSR's frame generation each ended every
       VODKA 0.6.3 run that reached the world (XeSS: GPU reset; FSR: an exception thrown inside its library). */
    GetPrivateProfileStringW(L"Tuning", L"FrameGeneration", L"off", value, 8, ini_path);
    return value[0] == L'o' && value[1] == L'f';
}

/* "xess" or "fsr" (the default): the laptop profile's upscaler and frame generation. */
static int profile_xess(void) {
    wchar_t value[8];
    GetPrivateProfileStringW(L"Tuning", L"Upscaler", L"fsr", value, 8, ini_path);
    return value[0] == L'x' || value[0] == L'X';
}

static int apply_profile(unsigned level) {
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    DWORD code = 1;
    memset(&si, 0, sizeof si);
    si.cb = sizeof si;
    wset(command, TEXT_CHARS, L"\"");
    wcat(command, TEXT_CHARS, powershell_path);
    wcat(command, TEXT_CHARS, L"\" -NoProfile -ExecutionPolicy Bypass -File \"");
    wcat(command, TEXT_CHARS, script_path);
    wcat(command, TEXT_CHARS, L"\" -LauncherPath \"");
    wcat(command, TEXT_CHARS, launcher_path);
    wcat(command, TEXT_CHARS, L"\" -ApplyLaptopProfile -BestPerformance -NoStart -Stability ");
    wcat_uint(command, TEXT_CHARS, level);
    wcat(command, TEXT_CHARS, profile_xess() ? L" -Upscaler Xess" : L" -Upscaler Fsr");
    wcat(command, TEXT_CHARS, frame_generation_off() ? L" -FrameGeneration Off" : L" -FrameGeneration On");
    wcat(command, TEXT_CHARS, L" -LogPath \"");
    wcat(command, TEXT_CHARS, log_path);
    wcat(command, TEXT_CHARS, L"\"");
    if (!CreateProcessW(powershell_path, command, 0, 0, 0, CREATE_NO_WINDOW, 0, self_dir, &si, &pi)) return 0;
    WaitForSingleObject(pi.hProcess, 0xFFFFFFFFu);
    if (!GetExitCodeProcess(pi.hProcess, &code)) code = 1;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return code == 0;
}

static void write_marker(void) {
    HANDLE f = CreateFileW(marker_path, 0x40000000u /* GENERIC_WRITE */, 0, 0, 2 /* CREATE_ALWAYS */, 0x80, 0);
    if (f != INVALID_HANDLE) CloseHandle(f);
}

#define UPDATE_TEXT \
    L"Apply the updated laptop profile?\n\n"\
                 L"New in it: FSR Quality and FSR frame generation 2\x00d7 in place of XeSS. On this laptop every VODKA "\
                 L"run with XeSS (upscaling or frame generation) ended in a GPU reset seconds after XeSS started: "\
                 L"VODKA's XeSS support is built off Intel cards, and the Arc runs Intel's own XMX path. FSR looks "\
                 L"close to XeSS at Quality and runs on any GPU. Also: async compute, MFG-Unlocker and HDR off. As "\
                 L"before: Series S detail, ray tracing, full draw distance and crowds, full textures with 32 GB, "\
                 L"a 30 fps base doubled to 60, Best performance power mode.\n\n"\
                 L"settings.ini and launcher-config.json are backed up first. (VODKA-CoreUltra.exe --xess: the "\
                 L"same with XeSS, to try it.)\n\n"\
                 L"Yes: apply it.   No: keep your settings (not asked again).   Cancel: quit."
#define FIRST_FSR \
    L"Apply the laptop profile now?\n\n"\
                 L"It keeps the game's look and makes it run steadily on this laptop: Series S detail, ray tracing, "\
                 L"full draw distance and crowds, full textures with 32 GB of memory; output matched to a 16:10 "\
                 L"screen; "L"FSR Quality with matched texture sharpness; FSR frame generation 2\x00d7 on a 30 fps base "\
                 L"(a locked 60); async compute, MFG-Unlocker and HDR off for the Arc GPU; and Windows' Best "\
                 L"performance power mode.\n\n"\
                 L"settings.ini and launcher-config.json are backed up first.\n\n"\
                 L"Yes: apply it, then start VODKA.   No: just start VODKA (not asked again).   Cancel: quit.\n"\
                 L"(Run VODKA-CoreUltra.exe --setup to be asked again; --xess for XeSS in place of FSR.)"
#define FIRST_XESS \
    L"Apply the laptop profile now?\n\n"\
                 L"It keeps the game's look and makes it run steadily on this laptop: Series S detail, ray tracing, "\
                 L"full draw distance and crowds, full textures with 32 GB of memory; output matched to a 16:10 "\
                 L"screen; "L"XeSS Quality with matched texture sharpness; XeSS frame generation 2\x00d7 on a 30 fps base "\
                 L"(a locked 60); async compute, MFG-Unlocker and HDR off for the Arc GPU; and Windows' Best "\
                 L"performance power mode.\n\n"\
                 L"settings.ini and launcher-config.json are backed up first.\n\n"\
                 L"Yes: apply it, then start VODKA.   No: just start VODKA (not asked again).   Cancel: quit.\n"\
                 L"(Run VODKA-CoreUltra.exe --setup to be asked again; --xess for XeSS in place of FSR.)"

static void offer_profile(int update) {
    int answer = MessageBoxW(
        0,
        update ? UPDATE_TEXT
               : profile_xess() ? FIRST_XESS : FIRST_FSR,
        TITLE, MB_YESNOCANCEL | MB_ICONQUESTION);
    if (answer == IDCANCEL) ExitProcess(0);
    if (answer == IDYES) {
        if (apply_profile(stability_level())) {
            write_marker();
            MessageBoxW(0, L"Laptop profile applied. Backups were saved beside settings.ini and launcher-config.json.",
                        TITLE, MB_OK | MB_ICONINFORMATION);
        } else {
            wset(text, TEXT_CHARS, L"The laptop profile was not applied; VODKA starts with its current settings.\n\nWhat happened is in:\n");
            wcat(text, TEXT_CHARS, log_path);
            MessageBoxW(0, text, TITLE, MB_OK | MB_ICONWARNING);
        }
    } else {
        write_marker();
    }
}

/* --- start ------------------------------------------------------------------------------- */

static void start_launcher(const Kinds *k) {
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof si);
    si.cb = sizeof si;
    if (k->game && !patched) {
        wchar_t count[12];
        count[0] = 0;
        wcat_uint(count, 12, (unsigned)k->translators);
        SetEnvironmentVariableW(L"LARP_CORES", L"free");
        SetEnvironmentVariableW(L"LARP_THIN_THREADS", count);
    }
    /* Neither is one of the launcher's own LARP_ keys, so both reach vodka.exe. */
    if (stability_level() >= 1) SetEnvironmentVariableW(L"LARP_ONE_QUEUE", L"1");
    if (k->island_cores) {
        /* A hybrid laptop chip: its GPU shares the PC's memory. VODKA keeps every pipeline of earlier runs it
           has a use for in memory from the start (12,700 here) and makes them 8 at a time; with the Intel
           driver's shader compiler beside them that filled 32 GB. Keep the ones the game has drawn. Neither is one of the launcher's own LARP_ keys, and a value already set wins. */
        wchar_t value[16];
        if (!GetEnvironmentVariableW(L"LARP_PRELOAD_NO_DEPTH", value, 16))
            SetEnvironmentVariableW(L"LARP_PRELOAD_NO_DEPTH", L"drawn");
        /* Pipeline workers: as many as the free memory carries while the game is held at its start screen
           making pipelines (1.5 GB each, 6 GB left over, 4 to 12; it was 4, which made a full rebuild take an
           hour), and 4 once the world runs (LARP_IN_WORLD_PIPELINE_WORKERS). The start-screen workers run
           unbound at normal priority; in the world they go to the low-power cores. */
        if (!GetEnvironmentVariableW(L"LARP_PIPELINE_WORKERS", value, 16)) {
            MEMORYSTATUSEX m;
            unsigned n = 4;
            memset(&m, 0, sizeof m);
            m.dwLength = sizeof m;
            if (GlobalMemoryStatusEx(&m) && m.ullAvailPhys > 6 * GIB)
                n = (unsigned)((m.ullAvailPhys - 6 * GIB) / (3 * GIB / 2));
            if (n < 4) n = 4;
            if (n > 12) n = 12;
            value[0] = 0;
            wcat_uint(value, 16, n);
            SetEnvironmentVariableW(L"LARP_PIPELINE_WORKERS", value);
            WritePrivateProfileStringW(L"State", L"PipelineWorkers", value, ini_path);
        }
        if (!GetEnvironmentVariableW(L"LARP_IN_WORLD_PIPELINE_WORKERS", value, 16))
            SetEnvironmentVariableW(L"LARP_IN_WORLD_PIPELINE_WORKERS", L"4");
        /* The Core Ultra build's switch (an upstream build ignores it): the title's programs that walk console
           ray-tracing structures nothing builds are not dispatched; the Arc B390 hung for good right after them. */
        if (!GetEnvironmentVariableW(L"LARP_RT_UNBUILT", value, 16))
            SetEnvironmentVariableW(L"LARP_RT_UNBUILT", L"skip");
        /* VODKA 0.7.0's guard, and this build's (on by default for Intel there): a dispatch that traces a
           ray-tracing structure nothing has built yet is dropped. Upstream turns it on for Radeon only; on the
           Arc B390 the GPU stopped inside Primary_GatherVBuffer_WithFar's span, as on Radeon. */
        if (!GetEnvironmentVariableW(L"LARP_DROP_UNBUILT_RT", value, 16))
            SetEnvironmentVariableW(L"LARP_DROP_UNBUILT_RT", L"1");
        /* Whole buffers in place of tiled (reserved) ones for streamed geometry and ray tracing's memory. On the Arc
           B390 the game's indirect mesh draws faulted at GPU addresses 0x8000'0xxx'x000 in no allocation, a different
           mesh program each time (9f1f95875944d82a, then 94d3b7adff156e18), in the first cutscene of a run; with
           whole buffers the same cutscene played through (2026-12-13). Costs about 1 GB of memory at once. */
        if (!GetEnvironmentVariableW(L"LARP_WINE_NO_SPARSE", value, 16))
            SetEnvironmentVariableW(L"LARP_WINE_NO_SPARSE", L"1");
        /* Two of the translator's forms for AMD's driver, on for Intel's too (VODKA turns them on for AMD only):
           LARP_HEAP_FIRST_LANE reads a pixel program's uniform descriptor index from the first lane before its
           clamp (AMD's compiler otherwise made an address outside the view heap and lost the device), and
           LARP_COHERENT_VIEWS makes the views of a compute program that hands data between its threads over
           group barriers globally coherent. The Arc B390 lost the device in indirect mesh draws at addresses in
           no allocation. Both forms are the same work done more strictly. Changing either re-translates
           shaders once. */
        if (!GetEnvironmentVariableW(L"LARP_HEAP_FIRST_LANE", value, 16))
            SetEnvironmentVariableW(L"LARP_HEAP_FIRST_LANE", L"1");
        if (!GetEnvironmentVariableW(L"LARP_COHERENT_VIEWS", value, 16))
            SetEnvironmentVariableW(L"LARP_COHERENT_VIEWS", L"1");
        /* No merging of global barriers. VODKA 0.7.0's merge counts ACCESS_COMMON (0: every access) as covered by
           any access (a & 0 == 0), so a barrier that flushes everything could be dropped beside a narrower one with
           a wider sync; VODKA 0.7.1 fixes that test (#1320). Off, only exact duplicates go: the same barriers the
           game asked for, a little more GPU work. A runtime switch: no shader or pipeline is made again. The game's
           lists around the Arc B390's crash hold the same three compute programs (9146291b38ea9ce1, 764ca63daec9c616,
           87bf9e3f2bf2f052) beside the indirect mesh draws in every run (2026-12-14). */
        if (!GetEnvironmentVariableW(L"LARP_BARRIER_MERGE", value, 16))
            SetEnvironmentVariableW(L"LARP_BARRIER_MERGE", L"0");
    }
    /* Diagnose=1: hardware breadcrumbs and page faults (LARP_D3D12_DRED=hw). Diagnose=2: also the program of each
       draw and dispatch, so the report names the one the GPU stopped in (LARP_D3D12_DRED=1, slower). */
    {
        u64 diagnose = ini_u64(L"State", L"Diagnose");
        if (diagnose) SetEnvironmentVariableW(L"LARP_D3D12_DRED", diagnose >= 2 ? L"1" : L"hw");
    }
    power_picture();
    heal_settings();
    /* [Tuning] Env=LARP_A=1;LARP_B=x: extra VODKA switches for a test run (LARP_CARD_TIMES=1 sums the GPU's time by
       program). Only names that start with LARP_ are set; the launcher still decides its own keys. They hold for
       this start only (moved to [State] LastEnv), unless [Tuning] KeepEnv=1: a test switch left on is how the
       debug layer stayed on and slowed a pipeline build six times. */
    {
        static wchar_t extra[1024], copy[1024];
        DWORD n = GetPrivateProfileStringW(L"Tuning", L"Env", L"", extra, 1024, ini_path);
        if (n && heal_on() && !GetPrivateProfileIntW(L"Tuning", L"KeepEnv", 0, ini_path)) {
            wset(copy, 1024, extra);
            WritePrivateProfileStringW(L"State", L"LastEnv", copy, ini_path);
            WritePrivateProfileStringW(L"Tuning", L"Env", L"", ini_path);
            wset(text, TEXT_CHARS, L"helper: test switches used for this start only: ");
            wcat(text, TEXT_CHARS, copy);
            heal_note(text);
        }
        wchar_t *p = extra;
        while (n && *p) {
            wchar_t *end = p, *eq, saved;
            while (*end && *end != L';') end++;
            saved = *end;
            *end = 0;
            while (*p == L' ') p++;
            eq = p;
            while (*eq && *eq != L'=') eq++;
            if (*eq == L'=' && eq - p > 5 && p[0] == L'L' && p[1] == L'A' && p[2] == L'R' && p[3] == L'P' && p[4] == L'_') {
                *eq = 0;
                SetEnvironmentVariableW(p, eq + 1);
                *eq = L'=';
            }
            if (!saved) break;
            p = end + 1;
        }
    }
    wset(command, TEXT_CHARS, L"\"");
    wcat(command, TEXT_CHARS, launcher_path);
    wcat(command, TEXT_CHARS, L"\"");
    if (!CreateProcessW(launcher_path, command, 0, 0, 0, (k->game && !patched) ? CREATE_SUSPENDED : 0, 0, vodka_dir, &si, &pi))
        fail(L"vodka-launcher.exe would not start.");
    if (k->game && !patched) {
        /* Before its first instruction: the launcher, its WebView and vodka.exe all inherit it. */
        SetProcessAffinityMask(pi.hProcess, (ULONG_PTR)k->game);
        ResumeThread(pi.hThread);
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    ini_set_u64(L"State", L"LastStart", now_filetime());
    WritePrivateProfileStringW(L"State", L"Diagnose", L"0", ini_path);
    ini_set_u64(L"State", L"LastHeal", heals);
}

static void set_level(unsigned level) {
    if (!apply_profile(level)) {
        wset(text, TEXT_CHARS, L"The settings were not changed; VODKA starts with its current settings.\n\nWhat happened is in:\n");
        wcat(text, TEXT_CHARS, log_path);
        MessageBoxW(0, text, TITLE, MB_OK | MB_ICONWARNING);
        return;
    }
    ini_set_u64(L"Tuning", L"Stability", level);
    write_marker();
}

static const wchar_t *const LEVEL_TEXT[3] = {
    L"Level 0: the full-quality laptop profile.",
    L"Level 1: the full-quality profile, with the game's compute work run on the graphics queue "
    L"(LARP_ONE_QUEUE=1): no change to the picture, a little less speed in busy scenes.",
    L"Level 2: level 1 plus Balanced upscaling (a lower internal resolution, sharpened back up) and textures one "
    L"level down: a lighter load on the shared memory and GPU.",
};

/* After a GPU reset: the next step that is not taken yet. Returns 1 when Windows must restart first. */
/* After a crash: the next step that is not taken yet. Returns 1 when Windows must restart first. */
static int after_crash(u64 logged, int kind, int profile_ready) {
    unsigned level = stability_level();
    int restart;
    ini_set_u64(L"State", L"CrashSeen", logged);
    /* DRED's breadcrumbs say where a GPU stopped: worth a run only after a GPU reset. */
    if (kind == CRASH_GPU_RESET) WritePrivateProfileStringW(L"State", L"Diagnose", L"1", ini_path);
    /* Any crash: too little memory Windows can promise is the first thing to fix (it fails allocations
       anywhere, here inside FSR frame generation at 99 % memory load). */
    restart = offer_pagefile(1);
    if (kind == CRASH_FRAME_GENERATION) {
        if (profile_ready && !frame_generation_off()) {
            int answer = MessageBoxW(
                0,
                L"The last run crashed inside frame generation (FSR's or XeSS's library).\n\n"
                L"It can be a symptom of the PC's memory running out, which this program now guards against (fewer "
                L"pipelines kept in memory, 4 compiles at a time); or the frame generator itself on this GPU.\n\n"
                L"Turn frame generation off? The game then runs at a steady 30 fps; everything else stays as it is. "
                L"VODKA-CoreUltra.exe --fg-on turns it back on.\n\n"
                L"Yes: turn it off.   No: keep it and try again.   Cancel: quit.",
                TITLE, MB_YESNOCANCEL | MB_ICONQUESTION);
            if (answer == IDCANCEL) ExitProcess(0);
            if (answer == IDYES) {
                WritePrivateProfileStringW(L"Tuning", L"FrameGeneration", L"off", ini_path);
                set_level(level);
            }
        }
        return restart;
    }
    if (kind != CRASH_GPU_RESET) return restart;
    if (tdr_delay() < TDR_WANTED) {
        restart |= offer_gpu_timeout(1);
    } else if (restart) {
        /* The page file first; a GPU reset after the restart steps down then. */
    } else if (!profile_ready) {
        /* The updated profile is offered first (offer_profile). */
    } else if (level < 2) {
        wset(text, TEXT_CHARS,
             L"The last run ended with a GPU reset, with the GPU timeout already raised.\n\nTry the next stability level?\n\n");
        wcat(text, TEXT_CHARS, LEVEL_TEXT[level + 1]);
        wcat(text, TEXT_CHARS,
             L"\n\nThe next run also records where the GPU stopped (DRED) in crashes.log, so a fault can be found; "
             L"it may build more shaders while it loads.\n\n"
             L"VODKA-CoreUltra.exe --restore goes back to level 0.\n\n"
             L"Yes: step down.   No: keep these settings.   Cancel: quit.");
        {
            int answer = MessageBoxW(0, text, TITLE, MB_YESNOCANCEL | MB_ICONQUESTION);
            if (answer == IDCANCEL) ExitProcess(0);
            if (answer == IDYES) set_level(level + 1);
        }
    } else {
        wset(text, TEXT_CHARS,
             L"The last run ended with a GPU reset at the steadiest level (2), with the GPU timeout raised.\n\n"
             L"That points at a fault in the GPU driver or in VODKA itself rather than at load: update the Intel "
             L"graphics driver (Intel Graphics Software, or intel.com/arc). Do not use the launcher's Update button: "
             L"it replaces this Core Ultra build with the plain one. "
             L"This run records where the GPU stopped (DRED) in:\n");
        wcat(text, TEXT_CHARS, crash_log);
        MessageBoxW(0, text, TITLE, MB_OK | MB_ICONINFORMATION);
    }
    return restart;
}

void WINAPI start(void) {
    const wchar_t *line = GetCommandLineW();
    Kinds k;
    size_t n;
    DWORD got;
    /* No "There is no disk in the drive" box while looking at empty card readers or disc drives. */
    SetErrorMode(0x0001u /* SEM_FAILCRITICALERRORS */ | 0x8000u /* SEM_NOOPENFILEERRORBOX */);
    got = GetModuleFileNameW(0, self_dir, PATH_CHARS);
    if (got == 0 || got >= PATH_CHARS) fail(L"Could not find this program's folder.");
    n = wlen(self_dir);
    while (n > 0 && self_dir[n - 1] != L'\\') n--;
    self_dir[n] = 0; /* "C:\...\VODKA\" */

    wset(ini_path, PATH_CHARS, self_dir); wcat(ini_path, PATH_CHARS, L"VODKA-CoreUltra.ini");
    wset(script_path, PATH_CHARS, self_dir); wcat(script_path, PATH_CHARS, L"Start-VODKA-CoreUltra.ps1");
    wset(marker_path, PATH_CHARS, self_dir); wcat(marker_path, PATH_CHARS, L"VODKA-CoreUltra.profile-v3");
    wset(log_path, PATH_CHARS, self_dir); wcat(log_path, PATH_CHARS, L"VODKA-CoreUltra-profile.log");
    if (!GetSystemDirectoryW(powershell_path, PATH_CHARS - 64)) powershell_path[0] = 0;
    wcat(powershell_path, PATH_CHARS, L"\\WindowsPowerShell\\v1.0\\powershell.exe");

    k = read_kinds();

    if (has_arg(line, L"--undo-gpu-timeout")) {
        undo_gpu_timeout();
        ExitProcess(0);
    }
    if (has_arg(line, L"--undo-pagefile")) {
        undo_pagefile();
        ExitProcess(0);
    }
    if (has_arg(line, L"--info")) {
        find_vodka(0);
        patched = patched_build();
        describe(text, &k);
        wcat(text, TEXT_CHARS, heal_on() ? L"\n\nSelf-healing: on. Repairs at the last start: "
                                         : L"\n\nSelf-healing: off ([Tuning] SelfHeal=0). Repairs at the last start: ");
        wcat_uint(text, TEXT_CHARS, (unsigned)ini_u64(L"State", L"LastHeal"));
        wcat(text, TEXT_CHARS, L" (logs\\self-heal.log under %APPDATA%\\app.skuza.vodka).");
        MessageBoxW(0, text, TITLE, MB_OK | MB_ICONINFORMATION);
        ExitProcess(0);
    }
    find_vodka(has_arg(line, L"--find"));
    patched = patched_build();
    find_heal_dir();
    wset(launcher_path, PATH_CHARS, vodka_dir);
    wcat(launcher_path, PATH_CHARS, L"vodka-launcher.exe");
    if (running(L"vodka-launcher.exe") || running(L"vodka.exe"))
        fail(L"VODKA is already running. Close the launcher and the game, then start VODKA-CoreUltra.exe again, "
             L"so the tuning applies.");
    {
        int can_profile = exists(script_path) && exists(powershell_path);
        int restart = 0, offered = 0;
        int kind = 0;
        u64 logged = unseen_crash(&kind);
        if (can_profile && has_arg(line, L"--restore")) {
            set_level(0);
            MessageBoxW(0, LEVEL_TEXT[0], TITLE, MB_OK | MB_ICONINFORMATION);
        }
        int switched = has_arg(line, L"--xess") || has_arg(line, L"--fsr") || has_arg(line, L"--fg-on") ||
                       has_arg(line, L"--fg-off");
        if (has_arg(line, L"--xess") || has_arg(line, L"--fsr"))
            WritePrivateProfileStringW(L"Tuning", L"Upscaler", has_arg(line, L"--xess") ? L"xess" : L"fsr", ini_path);
        if (has_arg(line, L"--fg-on") || has_arg(line, L"--fg-off"))
            WritePrivateProfileStringW(L"Tuning", L"FrameGeneration", has_arg(line, L"--fg-off") ? L"off" : L"on", ini_path);
        if (can_profile && !has_arg(line, L"--no-profile") &&
            (switched || has_arg(line, L"--setup") || !exists(marker_path))) {
            static wchar_t old_marker[PATH_CHARS], older_marker[PATH_CHARS];
            wset(old_marker, PATH_CHARS, self_dir);
            wcat(old_marker, PATH_CHARS, L"VODKA-CoreUltra.profile-v2");
            wset(older_marker, PATH_CHARS, self_dir);
            wcat(older_marker, PATH_CHARS, L"VODKA-CoreUltra.profile-done");
            offer_profile(exists(old_marker) || exists(older_marker));
            offered = 1;
        }
        /* A profile offered just now has not been tried yet: no stepping down before it has. */
        if (logged) restart = after_crash(logged, kind, !offered && (exists(marker_path) || !can_profile));
        else if (has_arg(line, L"--gpu-timeout")) restart = offer_gpu_timeout(0);
        else if (has_arg(line, L"--pagefile")) restart = offer_pagefile(0);
        if (restart) {
            MessageBoxW(0, L"Done. Restart Windows for it to apply, then start VODKA with VODKA-CoreUltra.exe again.",
                        TITLE, MB_OK | MB_ICONINFORMATION);
            ExitProcess(0);
        }
    }

    if (!check_memory(&k, 1)) ExitProcess(0);
    /* After the profile and crash steps, which may have changed the launcher's settings: the fixes put back. */
    heal_build();
    heal_launcher_config();
    start_launcher(&k);
    ExitProcess(0);
}
