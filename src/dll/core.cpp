// Kern: Einstieg, version.dll-Weiterleitung, Pfade, Protokoll, Einstellungen, SDL-Hooks, Takt.
#include "mod.h"

WCHAR g_gameDir[520];
WCHAR g_modDir[520];
WCHAR g_binDir[520];
HMODULE g_self;
uptr g_exeBase;
bool g_isGame;
bool g_knownExe;
HWND g_gameWnd;
DWORD g_mainThread;
volatile bool g_shutdown;
Settings S;

static const u32 EXPECTED_TIMESTAMP = 0x5C34D378;   // kofxiv.exe 1.26, Steam-Build 3452034

// ================================================================ version.dll-Weiterleitung
// SDL2.dll importiert VERSION.dll; die echte DLL liegt in System32.
static HMODULE g_real;
static FARPROC real_proc(const char* name) {
    if (!g_real) {
        WCHAR p[520]; GetSystemDirectoryW(p, 500); wcat(p, L"\\version.dll", 520);
        g_real = LoadLibraryW(p);
    }
    return g_real ? GetProcAddress(g_real, name) : 0;
}
typedef uptr (*Fwd8)(uptr, uptr, uptr, uptr, uptr, uptr, uptr, uptr);
// Alle Exporte haben hoechstens 8 Argumente; unter x64 werden ueberzaehlige Stapelplaetze nur gelesen.
#define FWD(name) \
    extern "C" uptr proxy_##name(uptr a, uptr b, uptr c, uptr d, uptr e, uptr f, uptr g, uptr h) { \
        static Fwd8 fn; if (!fn) fn = (Fwd8)real_proc(#name); \
        if (!fn) { SetLastError(ERROR_PROC_NOT_FOUND); return 0; } \
        return fn(a, b, c, d, e, f, g, h); }
FWD(GetFileVersionInfoA) FWD(GetFileVersionInfoByHandle) FWD(GetFileVersionInfoExA) FWD(GetFileVersionInfoExW)
FWD(GetFileVersionInfoSizeA) FWD(GetFileVersionInfoSizeExA) FWD(GetFileVersionInfoSizeExW) FWD(GetFileVersionInfoSizeW)
FWD(GetFileVersionInfoW) FWD(VerFindFileA) FWD(VerFindFileW) FWD(VerInstallFileA) FWD(VerInstallFileW)
FWD(VerLanguageNameA) FWD(VerLanguageNameW) FWD(VerQueryValueA) FWD(VerQueryValueW)

// ================================================================ Speicher sicher lesen
bool rd(void* dst, uptr src, size_t n) {
    if (src < 0x10000) { memset(dst, 0, n); return false; }
    SIZE_T got = 0;
    if (!ReadProcessMemory(GetCurrentProcess(), (const void*)src, dst, n, &got) || got != n) { memset(dst, 0, n); return false; }
    return true;
}
bool readable(uptr a, size_t n) { u8 b[16]; return rd(b, a, n < 16 ? n : 16) && (n <= 16 || rd(b, a + n - 1, 1)); }
u32 rdd(uptr a) { u32 v = 0; rd(&v, a, 4); return v; }
u64 rdq(uptr a) { u64 v = 0; rd(&v, a, 8); return v; }
u16 rdw(uptr a) { u16 v = 0; rd(&v, a, 2); return v; }
u8 rdb(uptr a) { u8 v = 0; rd(&v, a, 1); return v; }
float rdf(uptr a) { float v = 0; rd(&v, a, 4); return v; }

// ================================================================ Pfade
static bool dir_writable(const WCHAR* dir) {
    CreateDirectoryW(dir, 0);
    WCHAR t[600]; wcopy(t, dir, 600); wcat(t, L"schreibtest.tmp", 600);
    HANDLE h = CreateFileW(t, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
    if (h == INVALID_HANDLE_VALUE) return false;
    CloseHandle(h); DeleteFileW(t);
    return true;
}
void paths_init() {
    GetModuleFileNameW(0, g_gameDir, 500);
    size_t n = wlen(g_gameDir);
    while (n && g_gameDir[n - 1] != L'\\' && g_gameDir[n - 1] != L'/') n--;
    g_gameDir[n] = 0;
    wcopy(g_binDir, g_gameDir, 520); wcat(g_binDir, L"KOFXIVAccess\\", 520);
    wcopy(g_modDir, g_binDir, 520);
    if (!dir_writable(g_modDir)) {
        WCHAR la[400];
        if (GetEnvironmentVariableW(L"LOCALAPPDATA", la, 390)) {
            wcopy(g_modDir, la, 520); wcat(g_modDir, L"\\KOFXIVAccess\\", 520);
            CreateDirectoryW(g_modDir, 0);
        }
    }
    WCHAR p[600]; wcopy(p, g_modDir, 600); wcat(p, L"Protokolle", 600); CreateDirectoryW(p, 0);
}

// ================================================================ Protokoll
static HANDLE g_log = INVALID_HANDLE_VALUE;
static CRITICAL_SECTION g_logCs;
static bool g_logCsInit;
static void file_append(HANDLE h, const char* s, int n) { DWORD w; WriteFile(h, s, n, &w, 0); }

void log_init() {
    InitializeCriticalSection(&g_logCs); g_logCsInit = true;
    WCHAR p[600], q[600];
    wcopy(p, g_modDir, 600); wcat(p, L"KOFXIVAccess.log", 600);
    wcopy(q, g_modDir, 600); wcat(q, L"KOFXIVAccess_vorher.log", 600);
    MoveFileExW(p, q, MOVEFILE_REPLACE_EXISTING);
    g_log = CreateFileW(p, GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
}
static void stamp(char* b, int cap) {
    SYSTEMTIME t; GetLocalTime(&t);
    fmt(b, cap, "%02u:%02u:%02u.%03u ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
}
void logf(const char* f, ...) {
    if (g_log == INVALID_HANDLE_VALUE) return;
    char buf[2048]; stamp(buf, 32); int k = (int)strlen(buf);
    va_list ap; va_start(ap, f); int r = fmt_v(buf + k, sizeof(buf) - k - 3, f, ap); va_end(ap);
    int n = k + r; if (n > (int)sizeof(buf) - 3) n = sizeof(buf) - 3;
    buf[n++] = '\r'; buf[n++] = '\n';
    if (g_logCsInit) EnterCriticalSection(&g_logCs);
    file_append(g_log, buf, n);
    if (g_logCsInit) LeaveCriticalSection(&g_logCs);
}
static void plog_flush_all();
void log_flush() { plog_flush_all(); if (g_log != INVALID_HANDLE_VALUE) FlushFileBuffers(g_log); }

// Protokolle gepuffert: Zeilen sammeln, alle 1,5 s (und beim Beenden) anhaengen
struct PBuf { char name[32]; Str data; };
static PBuf g_pbuf[16];
static int g_pbufN;
static u64 g_pbufFlushed;
static void plog_flush_all() {
    if (!g_logCsInit) return;
    EnterCriticalSection(&g_logCs);
    SYSTEMTIME t; GetLocalTime(&t);
    for (int i = 0; i < g_pbufN; i++) {
        PBuf& b = g_pbuf[i];
        if (!b.data.n) continue;
        char name[128]; fmt(name, sizeof(name), "Protokolle\\%s_%04u-%02u-%02u.txt", b.name, t.wYear, t.wMonth, t.wDay);
        WCHAR* wn = utf8_to_w(name);
        WCHAR p[700]; wcopy(p, g_modDir, 700); wcat(p, wn, 700); mem_free(wn);
        HANDLE h = CreateFileW(p, GENERIC_WRITE, FILE_SHARE_READ, 0, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
        if (h != INVALID_HANDLE_VALUE) { SetFilePointer(h, 0, 0, FILE_END); file_append(h, b.data.c(), b.data.n); CloseHandle(h); }
        b.data.clear();
    }
    g_pbufFlushed = now_ms();
    LeaveCriticalSection(&g_logCs);
}
void plog_tick() { if (now_ms() - g_pbufFlushed > 1500) plog_flush_all(); }
void plog_raw(const char* proto, const char* text) {
    if (!g_logCsInit) return;
    EnterCriticalSection(&g_logCs);
    PBuf* b = 0;
    for (int i = 0; i < g_pbufN; i++) if (str_cmp(g_pbuf[i].name, proto) == 0) { b = &g_pbuf[i]; break; }
    if (!b && g_pbufN < 16) { b = &g_pbuf[g_pbufN++]; b->data.init(); fmt(b->name, sizeof(b->name), "%s", proto); }
    if (b) {
        char st[32]; stamp(st, sizeof(st));
        b->data.add(st); b->data.add(text); b->data.add("\r\n");
    }
    bool big = b && b->data.n > 256 * 1024;
    LeaveCriticalSection(&g_logCs);
    if (big) plog_flush_all();
}
void plog(const char* proto, const char* f, ...) {
    char* buf = (char*)mem_alloc(8192);
    va_list ap; va_start(ap, f); fmt_v(buf, 8192, f, ap); va_end(ap);
    plog_raw(proto, buf);
    mem_free(buf);
}

// ================================================================ Einstellungen (INI)
void settings_defaults(Settings* s) {
    memset(s, 0, sizeof(*s));
    s->modLang = 0; s->rate = 0; s->volume = 100;
    s->duckSpeech = 1; s->duckTones = 0; s->duckLevel = 60;
    s->readTexts = 1; s->readDescNames = 1; s->readSubtitles = 1; s->readWinQuotes = 1;
    s->menuTones = 1; s->toneVolume = 70; s->navTone = 0;
    s->locator = 1; s->sideSwitch = 1; s->crouchTone = 1; s->startTone = 1; s->energyInfo = 1; s->mySide = 0; s->padL3Status = 1;
    s->padMenuButton = 1; s->padR3Repeat = 1;
    s->ctrlStops = 1; s->verbose = 1; s->menuEveryStart = 0;   // 0.1.x: ausfuehrliches Protokoll an (Entwicklung)
    s->firstStartDone = 0; s->menuVersion = 0; s->controlsVersion = 0;
    s->output = 0;
}
struct IniKey { const char* key; int* val; };
static IniKey* ini_keys(int* n) {
    static IniKey k[] = {
        {"ModLang", &S.modLang}, {"Rate", &S.rate}, {"Volume", &S.volume},
        {"DuckSpeech", &S.duckSpeech}, {"DuckTones", &S.duckTones}, {"DuckLevel", &S.duckLevel},
        {"ReadTexts", &S.readTexts}, {"ReadDescNames", &S.readDescNames}, {"ReadSubtitles", &S.readSubtitles},
        {"ReadWinQuotes", &S.readWinQuotes}, {"MenuTones", &S.menuTones}, {"ToneVolume", &S.toneVolume}, {"NavTone", &S.navTone},
        {"PadMenuButton", &S.padMenuButton}, {"PadR3Repeat", &S.padR3Repeat},
        {"CtrlStopsSpeech", &S.ctrlStops}, {"VerboseLog", &S.verbose},
        {"MenuEveryStart", &S.menuEveryStart}, {"FirstStartDone", &S.firstStartDone},
        {"MenuVersion", &S.menuVersion}, {"ControlsVersion", &S.controlsVersion},
        {"Output", &S.output},
        {"Locator", &S.locator}, {"SideSwitch", &S.sideSwitch}, {"CrouchTone", &S.crouchTone}, {"StartTone", &S.startTone}, {"EnergyInfo", &S.energyInfo},
        {"MySide", &S.mySide}, {"PadL3Status", &S.padL3Status},
    };
    *n = sizeof(k) / sizeof(k[0]);
    return k;
}
static void ini_path(WCHAR* p) { wcopy(p, g_modDir, 600); wcat(p, L"KOFXIVAccess.ini", 600); }

void settings_load() {
    settings_defaults(&S);
    WCHAR p[600]; ini_path(p);
    HANDLE h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
    if (h == INVALID_HANDLE_VALUE) { logf("Keine INI gefunden, Standardwerte."); return; }
    DWORD sz = GetFileSize(h, 0);
    if (sz > 200000) sz = 200000;
    char* buf = (char*)mem_alloc(sz + 2);
    DWORD rd_ = 0; ReadFile(h, buf, sz, &rd_, 0); CloseHandle(h);
    buf[rd_] = 0;
    char* s = buf;
    if ((u8)s[0] == 0xEF && (u8)s[1] == 0xBB && (u8)s[2] == 0xBF) s += 3;
    int nk; IniKey* keys = ini_keys(&nk);
    while (*s) {
        char* e = s; while (*e && *e != '\n' && *e != '\r') e++;
        char save = *e; *e = 0;
        char* eq = s; while (*eq && *eq != '=') eq++;
        if (*eq == '=' && *s != ';' && *s != '[') {
            *eq = 0; const char* k = s; const char* v = eq + 1;
            bool found = false;
            for (int i = 0; i < nk; i++) if (str_icmp(k, keys[i].key) == 0) { *keys[i].val = str_to_int(v, *keys[i].val); found = true; }
            if (!found) {
                char* dst = 0;
                if (str_icmp(k, "VoiceDe") == 0) dst = S.voiceDe;
                else if (str_icmp(k, "VoiceEn") == 0) dst = S.voiceEn;
                else if (str_icmp(k, "VoiceDeOneCore") == 0) dst = S.voiceDeOC;
                else if (str_icmp(k, "VoiceEnOneCore") == 0) dst = S.voiceEnOC;
                if (dst) { int i = 0; for (; v[i] && i < 159; i++) dst[i] = v[i]; dst[i] = 0; }
            }
        }
        *e = save;
        s = e; while (*s == '\r' || *s == '\n') s++;
    }
    mem_free(buf);
    S.rate = clampi(S.rate, -10, 10); S.volume = clampi(S.volume, 0, 100);
    S.duckLevel = clampi(S.duckLevel, 10, 90); S.toneVolume = clampi(S.toneVolume, 0, 100);
    S.modLang = clampi(S.modLang, 0, 2); S.padMenuButton = clampi(S.padMenuButton, 0, 2);
    S.output = clampi(S.output, 0, 2);
    if (S.controlsVersion < CONTROLS_VERSION) S.controlsVersion = CONTROLS_VERSION;
    logf("Einstellungen geladen.");
}
void settings_save() {
    Str o; o.init();
    o.add("; KOFXIVAccess Einstellungen\r\n[KOFXIVAccess]\r\n");
    int nk; IniKey* keys = ini_keys(&nk);
    for (int i = 0; i < nk; i++) o.addf("%s=%d\r\n", keys[i].key, *keys[i].val);
    o.addf("VoiceDe=%s\r\nVoiceEn=%s\r\nVoiceDeOneCore=%s\r\nVoiceEnOneCore=%s\r\n", S.voiceDe, S.voiceEn, S.voiceDeOC, S.voiceEnOC);
    WCHAR p[600]; ini_path(p);
    HANDLE h = CreateFileW(p, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
    if (h != INVALID_HANDLE_VALUE) { DWORD w; WriteFile(h, o.c(), o.n, &w, 0); CloseHandle(h); }
    else logf("INI konnte nicht geschrieben werden (Fehler %u).", (unsigned)GetLastError());
    o.free_();
}

// ================================================================ PE, RTTI, Vtables
bool pe_section(uptr base, const char* name, uptr* start, size_t* size) {
    uptr nt = base + *(u32*)(base + 0x3c);
    u16 nsec = *(u16*)(nt + 6), optSize = *(u16*)(nt + 20);
    IMAGE_SECTION_HEADER* sh = (IMAGE_SECTION_HEADER*)(nt + 24 + optSize);
    for (int i = 0; i < nsec; i++) {
        char nm[9]; memcpy(nm, sh[i].Name, 8); nm[8] = 0;
        if (str_cmp(nm, name) == 0) { *start = base + sh[i].VirtualAddress; *size = sh[i].Misc.VirtualSize; return true; }
    }
    return false;
}

uptr find_vtable(uptr base, const char* mangled) { return find_vtable_at(base, mangled, 0xFFFFFFFFu); }
uptr find_vtable_at(uptr base, const char* mangled, u32 offset) {
    uptr ds, rs; size_t dn, rn;
    if (!pe_section(base, ".data", &ds, &dn) || !pe_section(base, ".rdata", &rs, &rn)) return 0;
    size_t ml = strlen(mangled) + 1;
    uptr td = 0;
    for (uptr p = ds; p + ml <= ds + dn; p++) {
        if (*(const char*)p == '.' && memcmp((const void*)p, mangled, ml) == 0) { td = p - 16; break; }
    }
    if (!td) return 0;
    u32 tdRva = (u32)(td - base);
    for (uptr c = rs; c + 24 <= rs + rn; c += 4) {
        if (*(u32*)c != 1 || *(u32*)(c + 12) != tdRva || *(u32*)(c + 20) != (u32)(c - base)) continue;
        if (offset != 0xFFFFFFFFu && *(u32*)(c + 4) != offset) continue;
        u64 want = (u64)c;
        for (uptr v = rs; v + 8 <= rs + rn; v += 8)
            if (*(u64*)v == want) return v + 8;
    }
    return 0;
}

void* vtable_patch(uptr vt, int slot, void* repl) {
    void** e = (void**)(vt + 8 * slot);
    DWORD op;
    if (!VirtualProtect(e, 8, PAGE_READWRITE, &op)) return 0;
    void* old = *e; *e = repl;
    VirtualProtect(e, 8, op, &op);
    return old;
}

// ================================================================ IAT-Hooks (64 Bit)
static void* patch_iat(uptr base, const char* dll, const char* func, void* repl) {
    uptr nt = base + rdd(base + 0x3c);
    u32 impRva = rdd(nt + 24 + 112 + 8);   // OptionalHeader64: DataDirectory[1]
    if (!impRva) return 0;
    for (IMAGE_IMPORT_DESCRIPTOR* d = (IMAGE_IMPORT_DESCRIPTOR*)(base + impRva); d->Name; d++) {
        const char* name = (const char*)(base + d->Name);
        if (str_icmp(name, dll) != 0) continue;
        u64* thunk = (u64*)(base + d->FirstThunk);
        u64* orig = (u64*)(base + (d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk));
        for (int i = 0; orig[i]; i++) {
            if (orig[i] >> 63) continue;
            if (str_cmp((const char*)(base + (u32)orig[i] + 2), func) != 0) continue;
            void* old = (void*)thunk[i];
            DWORD op;
            VirtualProtect(&thunk[i], 8, PAGE_READWRITE, &op);
            thunk[i] = (u64)repl;
            VirtualProtect(&thunk[i], 8, op, &op);
            return old;
        }
    }
    return 0;
}

typedef void* (*SDL_CreateWindow_t)(const char*, int, int, int, int, u32);
typedef void (*SDL_Window_t)(void*);
typedef int (*SDL_WaitEvent_t)(u8*);
typedef u8 (*SDL_GetButton_t)(void*, int);
typedef short (*SDL_GetAxis_t)(void*, int);
static SDL_CreateWindow_t o_CreateWindow;
static SDL_Window_t o_SwapWindow, o_DestroyWindow;
static SDL_WaitEvent_t o_WaitEvent;
static SDL_GetButton_t o_GCGetButton, o_JGetButton;
static SDL_GetAxis_t o_GCGetAxis, o_JGetAxis;
static bool g_inTick;
static u64 g_lastTick;
static bool g_firstWindow;
static u64 g_gameWndAt;
static bool g_ticked;
static DWORD g_tickThread;
volatile u64 g_unblockAt;
extern HWND g_setupWnd;
void setup_window_destroy();

static void before_first_window() {
    speech_start();
    bool show = !S.firstStartDone || S.menuEveryStart || S.menuVersion < MENU_VERSION;
    logf("Erststart-Pruefung: FirstStartDone=%d MenuEveryStart=%d MenuVersion=%d -> %s",
         S.firstStartDone, S.menuEveryStart, S.menuVersion, show ? "Mod-Menue vor dem Spiel" : "direkt ins Spiel");
    if (show) modmenu_run(true);
}

static BOOL CALLBACK find_wnd(HWND h, LPARAM) {
    DWORD pid = 0; GetWindowThreadProcessId(h, &pid);
    if (pid != GetCurrentProcessId() || h == g_setupWnd || !IsWindowVisible(h)) return TRUE;
    if (GetWindowLongPtrW(h, GWL_STYLE) & WS_CHILD) return TRUE;
    g_gameWnd = h; return FALSE;
}

static void* hk_CreateWindow(const char* title, int x, int y, int w, int h, u32 flags) {
    if (!g_firstWindow && !g_shutdown) {
        g_firstWindow = true;
        before_first_window();
    }
    void* r = o_CreateWindow(title, x, y, w, h, flags);
    logf("SDL_CreateWindow(\"%s\", %dx%d, Flags %x) -> %p (Thread %u)", title ? title : "", w, h, flags, r, (unsigned)GetCurrentThreadId());
    if (r && !g_gameWnd) {
        EnumWindows(find_wnd, 0);
        g_gameWndAt = now_ms();
        if (g_gameWnd) {
            WCHAR cls[128]; GetClassNameW(g_gameWnd, cls, 120);
            char* c = w_to_utf8(cls); logf("Spielfenster %p, Klasse %s.", g_gameWnd, c); mem_free(c);
        }
        if (g_setupWnd) setup_window_destroy();
    }
    return r;
}

static void tick_now() {
    if (g_shutdown || g_inTick) return;
    u64 t = now_ms();
    if (t - g_lastTick < 10) return;
    g_lastTick = t; g_inTick = true;
    core_tick();
    g_inTick = false;
}

static void hk_SwapWindow(void* w) {
    if (!g_shutdown) {
        if (!g_tickThread) { g_tickThread = GetCurrentThreadId(); g_mainThread = g_tickThread; logf("Erster Mod-Takt (SDL_GL_SwapWindow) im Thread %u.", (unsigned)g_tickThread); g_ticked = true; }
        if (GetCurrentThreadId() == g_tickThread) tick_now();
    }
    o_SwapWindow(w);
}

static void hk_DestroyWindow(void* w) {
    logf("SDL_DestroyWindow(%p)", w);
    if (g_firstWindow && !g_shutdown) core_shutdown("SDL_DestroyWindow");
    o_DestroyWindow(w);
}

// SDL-Knoepfe des Controllers, die der Mod fuer sich nimmt
static bool sdl_button_masked(int b) {
    WORD m = g_padMask;
    if (b == 4 && (m & XINPUT_GAMEPAD_BACK)) return true;
    if (b == 7 && (m & XINPUT_GAMEPAD_LEFT_THUMB)) return true;
    if (b == 8 && (m & XINPUT_GAMEPAD_RIGHT_THUMB)) return true;
    return false;
}
static bool input_blocked() { return g_blockGamePad || now_ms() < g_unblockAt; }

static int hk_WaitEvent(u8* ev) {
    for (;;) {
        int r = o_WaitEvent(ev);
        if (!r || !ev || g_shutdown) return r;
        u32 type = *(u32*)ev;
        if (type == 0x100) { logf("SDL_QUIT empfangen."); return r; }
        bool blocked = input_blocked();
        if (type == 0x300 || type == 0x301) {                 // Tastatur
            int sc = *(int*)(ev + 16);
            if (blocked || (sc >= 58 && sc <= 69)) continue;   // F1-F12 gehoeren dem Mod
        }
        if (type == 0x303 && blocked) continue;               // Texteingabe
        if (((type >= 0x600 && type <= 0x606) || (type >= 0x650 && type <= 0x652)) && blocked) continue;
        if ((type == 0x651 || type == 0x652) && sdl_button_masked(ev[12])) continue;
        return r;
    }
}
static u8 hk_GCGetButton(void* c, int b) { if (input_blocked() || sdl_button_masked(b)) return 0; return o_GCGetButton(c, b); }
static short hk_GCGetAxis(void* c, int a) { if (input_blocked()) return 0; return o_GCGetAxis(c, a); }
static u8 hk_JGetButton(void* c, int b) { if (input_blocked()) return 0; return o_JGetButton(c, b); }
static short hk_JGetAxis(void* c, int a) { if (input_blocked()) return 0; return o_JGetAxis(c, a); }

DWORD real_xinput_get_state(DWORD idx, XINPUT_STATE* st) {
    typedef DWORD(WINAPI * XInputGetState_t)(DWORD, XINPUT_STATE*);
    static XInputGetState_t f;
    static bool tried;
    if (!tried) {
        tried = true;
        WCHAR p[520]; GetSystemDirectoryW(p, 500); size_t n = wlen(p);
        const WCHAR* names[] = {L"\\xinput1_4.dll", L"\\xinput1_3.dll", L"\\xinput9_1_0.dll"};
        for (int i = 0; i < 3 && !f; i++) {
            p[n] = 0; wcat(p, names[i], 520);
            HMODULE m = LoadLibraryW(p);
            if (m) f = (XInputGetState_t)GetProcAddress(m, "XInputGetState");
        }
        logf("XInput fuer den Mod: %s", f ? "geladen" : "nicht verfuegbar");
    }
    if (!f) return 1167;
    return f(idx, st);
}

static DWORD WINAPI fallback_tick_thread(void*) {
    // Kommt 6 s nach dem Spielfenster kein Takt ueber SDL_GL_SwapWindow, taktet dieser Thread.
    for (;;) {
        Sleep(500);
        if (g_shutdown) return 0;
        if (g_ticked) return 0;
        if (g_gameWndAt && now_ms() - g_gameWndAt > 6000) break;
    }
    logf("Kein Takt ueber SDL_GL_SwapWindow - Ersatztakt im eigenen Thread.");
    g_tickThread = GetCurrentThreadId(); g_mainThread = g_tickThread; g_ticked = true;
    while (!g_shutdown) { tick_now(); Sleep(15); }
    return 0;
}

static void install_hooks() {
    uptr b = g_exeBase;
    o_CreateWindow = (SDL_CreateWindow_t)patch_iat(b, "SDL2.dll", "SDL_CreateWindow", (void*)hk_CreateWindow);
    o_SwapWindow = (SDL_Window_t)patch_iat(b, "SDL2.dll", "SDL_GL_SwapWindow", (void*)hk_SwapWindow);
    o_DestroyWindow = (SDL_Window_t)patch_iat(b, "SDL2.dll", "SDL_DestroyWindow", (void*)hk_DestroyWindow);
    o_WaitEvent = (SDL_WaitEvent_t)patch_iat(b, "SDL2.dll", "SDL_WaitEvent", (void*)hk_WaitEvent);
    o_GCGetButton = (SDL_GetButton_t)patch_iat(b, "SDL2.dll", "SDL_GameControllerGetButton", (void*)hk_GCGetButton);
    o_GCGetAxis = (SDL_GetAxis_t)patch_iat(b, "SDL2.dll", "SDL_GameControllerGetAxis", (void*)hk_GCGetAxis);
    o_JGetButton = (SDL_GetButton_t)patch_iat(b, "SDL2.dll", "SDL_JoystickGetButton", (void*)hk_JGetButton);
    o_JGetAxis = (SDL_GetAxis_t)patch_iat(b, "SDL2.dll", "SDL_JoystickGetAxis", (void*)hk_JGetAxis);
    logf("SDL-Hooks: CreateWindow %s, GL_SwapWindow %s, DestroyWindow %s, WaitEvent %s, GC-Button %s, GC-Achse %s, Joy-Button %s, Joy-Achse %s",
         o_CreateWindow ? "ok" : "FEHLT", o_SwapWindow ? "ok" : "FEHLT", o_DestroyWindow ? "ok" : "FEHLT", o_WaitEvent ? "ok" : "FEHLT",
         o_GCGetButton ? "ok" : "FEHLT", o_GCGetAxis ? "ok" : "FEHLT", o_JGetButton ? "ok" : "FEHLT", o_JGetAxis ? "ok" : "FEHLT");
    if (!o_CreateWindow) {
        // Ohne Fenster-Hook: Erststart-Menue sofort aus einem eigenen Thread (Spiel laeuft dann parallel an)
        logf("WARNUNG: kein SDL_CreateWindow-Hook - Erststart-Menue im eigenen Thread.");
        g_firstWindow = true;
        CreateThread(0, 0, [](void*) -> DWORD { before_first_window(); return 0; }, 0, 0, 0);
        g_gameWndAt = now_ms();
    }
    CreateThread(0, 0, fallback_tick_thread, 0, 0, 0);
}

// ================================================================ Takt
static u64 g_backDown;
static bool g_backUsed;
static u64 g_r3Down;
static bool g_chordUsed;

static bool foreground_is_ours() {
    HWND f = GetForegroundWindow();
    if (!f) return false;
    DWORD pid = 0; GetWindowThreadProcessId(f, &pid);
    return pid == GetCurrentProcessId();
}

static void update_pad_mask() {
    WORD m = 0;
    if (S.padMenuButton == 2) m |= XINPUT_GAMEPAD_BACK;
    if (S.padR3Repeat || S.padMenuButton == 1) m |= XINPUT_GAMEPAD_RIGHT_THUMB;
    if (S.padL3Status) m |= XINPUT_GAMEPAD_LEFT_THUMB;
    g_padMask = m;
}

void core_tick() {
    if (g_shutdown) return;
    input_update();
    speech_poll();
    plog_tick();
    update_pad_mask();
    bool fg = foreground_is_ours();
    u64 t = now_ms();

    if (fg) {
        bool ctrl = ctrl_down(), shift = shift_down(), alt = alt_down();
        if (S.ctrlStops && key_pressed(VK_CONTROL) && !shift && !alt) speech_silence();
        if (key_pressed(VK_F11) && !ctrl && !alt) { modmenu_run(false); return; }
        if (key_pressed(VK_F9) && !alt) speech_repeat();
        if (key_pressed(VK_F10) && !alt) speech_silence();
        if (key_pressed(VK_F2) && !alt) game_read_screen();
        if (key_pressed(VK_F3) && !alt) game_repeat_menu();
        if (key_pressed(VK_F4) && !alt) game_keyhelp();            // nicht Alt+F4
        if (key_pressed(VK_F5) && !alt) game_status();
        if (key_pressed(VK_F12) && !alt) game_mark(ctrl);
        if (key_pressed(VK_F7) && !alt && !ctrl) {
            int r = S.rate + (shift ? -1 : 1);
            if (r >= -10 && r <= 10) { S.rate = r; speech_apply_settings(); settings_save(); }
            char b[64]; fmt(b, sizeof(b), "%s %d", tr("Tempo", "Rate"), S.rate); speak(b, true);
        }
    }

    if (!fg) {
        g_backDown = 0; g_r3Down = 0; g_chordUsed = false;
        game_tick();
        return;
    }
    WORD down = pad_buttons(), rel = pad_released();
    bool back = (down & XINPUT_GAMEPAD_BACK) != 0;
    bool r3 = (down & XINPUT_GAMEPAD_RIGHT_THUMB) != 0;

    if (S.padMenuButton == 1) {
        if (back && r3 && !g_chordUsed) { g_chordUsed = true; g_r3Down = 0; modmenu_run(false); return; }
    } else if (S.padMenuButton == 2) {
        if (back) {
            if (!g_backDown) { g_backDown = t; g_backUsed = false; }
            else if (!g_backUsed && t - g_backDown >= 700) { g_backUsed = true; modmenu_run(false); g_backDown = 0; return; }
        } else g_backDown = 0;
    }
    if (!r3 && !back) g_chordUsed = false;
    if (r3 && !g_r3Down && !g_chordUsed) g_r3Down = t;
    if ((rel & XINPUT_GAMEPAD_RIGHT_THUMB) && g_r3Down) { if (S.padR3Repeat && !g_chordUsed && !back) speech_repeat(); g_r3Down = 0; }
    if (g_chordUsed) g_r3Down = 0;
    if (S.padL3Status && (pad_pressed() & PB_L3)) game_status();

    game_tick();

    if (S.firstStartDone && S.menuVersion < MENU_VERSION && g_gameWnd) {
        static u64 shownAt;
        if (!shownAt) shownAt = t;
        else if (shownAt != ~0ull && t - shownAt > 4000 && !game_online()) { shownAt = ~0ull; modmenu_run(false); }
    }
}

void core_shutdown(const char* why) {
    if (g_shutdown) return;
    g_shutdown = true;
    logf("Spiel wird beendet (%s). Mod stoppt.", why);
    game_on_shutdown();
    duck_restore_all();
    speech_stop_server();
    log_flush();
}

// ================================================================ Einstieg
static bool is_game_process() {
    WCHAR p[520]; GetModuleFileNameW(0, p, 500);
    char* u = w_to_utf8(p);
    str_lower_ascii(u);
    bool r = str_ends(u, "\\kofxiv.exe") || str_ends(u, "/kofxiv.exe");
    mem_free(u);
    return r;
}

extern "C" BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, void*) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = (HMODULE)h;
        if (!is_game_process()) return 1;   // in fremden Prozessen passiv bleiben
        g_isGame = true;
        g_exeBase = (uptr)GetModuleHandleW(0);
        paths_init();
        log_init();
        SYSTEMTIME t; GetLocalTime(&t);
        logf("%s %s gestartet am %02u.%02u.%04u", MOD_NAME, MOD_VERSION, t.wDay, t.wMonth, t.wYear);
        u32 ts = rdd(g_exeBase + rdd(g_exeBase + 0x3c) + 8);
        g_knownExe = ts == EXPECTED_TIMESTAMP;
        logf("kofxiv.exe Basis %p, Zeitstempel %x (%s)", (void*)g_exeBase, ts,
             g_knownExe ? "bekannte Version 1.26" : "UNBEKANNTE Version - feste Adressen abgeschaltet");
        {
            char* d = w_to_utf8(g_modDir); logf("Datenordner: %s", d); mem_free(d);
        }
        settings_load();
        input_init();
        game_init();
        gfx_init();
        install_hooks();
    } else if (reason == DLL_PROCESS_DETACH) {
        if (g_isGame && !g_shutdown) {
            g_shutdown = true;
            logf("DLL wird entladen.");
            log_flush();
        }
    }
    return 1;
}
