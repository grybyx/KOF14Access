// Scaleform-Anbindung: Texte und Menues des Spiels mitlesen.
//
// Drei Stellen werden ueber ihre Vtables umgebogen (gefunden per MSVC-RTTI):
//  1. extension::gfxi_detail::TranslatorImpl::Translate (Slot 2) - jeder Text eines Textfelds
//     mit Schluessel (z. B. MAINMENU_MES_STORY), Feldname und uebersetztem Ergebnis.
//  2. extension::gfxi_detail::GameInterfaceImpl::Exi::Callback (Slot 1) - jeder Aufruf
//     ExternalInterface.call(name, ...) der Flash-Menues ans Spiel (GetText, PlaySoundSE, ...).
//  3. std::_Func_impl<Value(*)(GFXIMovieContext&, const Value*, unsigned)>::_Do_call (Slot 2) -
//     das Ergebnis dieser Aufrufe (z. B. der Text zu GetText).
// Dazu der FSCommand-Handler (nur Protokoll).
//
// GFx::Value (64 Bit, Scaleform 4): 0x30 Byte; +0x10 ObjectInterface*, +0x18 Typ, +0x20 Wert.
// Typ & 0x0F: 0 undef, 1 null, 2 bool, 3 int, 4 uint, 5 Zahl, 6 String, 7 WString, 8 Objekt,
// 9 Array, 10 DisplayObject, 11 Closure; Bit 0x40 = verwaltet (String: Zeiger auf Zeiger).
#include "mod.h"

static const int VALUE_SIZE = 0x30;

// ---------------------------------------------------------------- Ereignis-Warteschlange
enum { EV_TRANSLATE = 1, EV_CALL = 2, EV_FSC = 3 };
struct GEv {
    u64 t;
    int kind;
    DWORD tid;
    uptr movie;
    char name[64];     // Funktionsname bzw. Feldname
    char key[128];     // Schluessel bzw. erstes Argument
    char args[320];
    char text[700];    // Ergebnis
    bool hasResult;
    bool resultSet;
};
static const int QCAP = 2048;
static GEv* g_q;
static volatile int g_qHead, g_qTail;
static int g_qDropped;
static CRITICAL_SECTION g_qcs;
static bool g_ready;
static DWORD g_tls = TLS_OUT_OF_INDEXES;

bool gfx_ready() { return g_ready; }

static GEv* q_alloc() {
    EnterCriticalSection(&g_qcs);
    int next = (g_qTail + 1) % QCAP;
    if (next == g_qHead) { g_qDropped++; LeaveCriticalSection(&g_qcs); return 0; }
    GEv* e = &g_q[g_qTail];
    memset(e, 0, sizeof(*e));
    return e;   // Abschluss mit q_commit (CS bleibt gehalten)
}
static void q_commit() { g_qTail = (g_qTail + 1) % QCAP; LeaveCriticalSection(&g_qcs); }

// ---------------------------------------------------------------- Werte lesen
static void read_cstr(uptr p, char* out, int cap) {
    out[0] = 0;
    if (p < 0x10000) return;
    int n = 0;
    while (n < cap - 1) {
        char buf[64];
        int want = cap - 1 - n; if (want > 64) want = 64;
        // stueckweise lesen, damit ein Seitenende den Rest nicht verhindert
        if (!rd(buf, p + n, want)) {
            bool any = false;
            for (int i = 0; i < want; i++) { if (!rd(&buf[i], p + n + i, 1)) break; any = true; out[n++] = buf[i]; if (!buf[i]) return; }
            if (!any) break;
            continue;
        }
        for (int i = 0; i < want; i++) { out[n] = buf[i]; if (!buf[i]) return; n++; }
    }
    out[n] = 0;
}
static void read_wstr(uptr p, char* out, int cap) {
    out[0] = 0;
    if (p < 0x10000) return;
    WCHAR w[512]; int n = 0;
    while (n < 511) { u16 c; if (!rd(&c, p + n * 2, 2)) break; if (!c) break; w[n++] = c; }
    w[n] = 0;
    char* u = w_to_utf8(w);
    int i = 0; for (; u[i] && i < cap - 1; i++) out[i] = u[i]; out[i] = 0;
    mem_free(u);
}
static void val_str(uptr v, char* out, int cap) {
    out[0] = 0;
    u32 type = rdd(v + 0x18); u64 val = rdq(v + 0x20);
    switch (type & 0x0F) {
    case 0: fmt(out, cap, "undef"); break;
    case 1: fmt(out, cap, "null"); break;
    case 2: fmt(out, cap, "%s", (val & 0xff) ? "true" : "false"); break;
    case 3: fmt(out, cap, "%d", (int)(i32)(u32)val); break;
    case 4: fmt(out, cap, "%u", (unsigned)(u32)val); break;
    case 5: {
        double d; memcpy(&d, &val, 8);
        i64 ip = (i64)d; double fr = d - (double)ip; if (fr < 0) fr = -fr;
        int f2 = (int)(fr * 100 + 0.5);
        if (f2 == 0) fmt(out, cap, "%lld", (long long)ip); else fmt(out, cap, "%lld.%02d", (long long)ip, f2);
        break;
    }
    case 6: { uptr p = (type & 0x40) ? (uptr)rdq(val) : (uptr)val; read_cstr(p, out, cap); break; }
    case 7: { uptr p = (type & 0x40) ? (uptr)rdq(val) : (uptr)val; read_wstr(p, out, cap); break; }
    case 8: fmt(out, cap, "<Objekt>"); break;
    case 9: fmt(out, cap, "<Array>"); break;
    case 10: fmt(out, cap, "<Anzeigeobjekt>"); break;
    case 11: fmt(out, cap, "<Funktion>"); break;
    default: fmt(out, cap, "<Typ %x>", type); break;
    }
}
static bool val_is_string(uptr v) { u32 t = rdd(v + 0x18) & 0x0F; return t == 6 || t == 7; }

// ---------------------------------------------------------------- Hooks
typedef void (*Translate_t)(void*, u8*);
typedef void (*Callback_t)(void*, void*, const char*, const u8*, unsigned);
typedef void* (*DoCall_t)(void*, void*, void*, void*, void*);
typedef void (*Fsc_t)(void*, void*, const char*, const char*);
static Translate_t o_Translate;
static Callback_t o_Callback;
static DoCall_t o_DoCall;
static Fsc_t o_Fsc;

static void hk_Translate(void* self, u8* info) {
    o_Translate(self, info);
    if (g_shutdown || !info) return;
    GEv* e = q_alloc(); if (!e) return;
    e->t = now_ms(); e->kind = EV_TRANSLATE; e->tid = GetCurrentThreadId();
    read_wstr((uptr)rdq((uptr)info), e->key, sizeof(e->key));
    uptr res = (uptr)rdq((uptr)info + 8);
    if (res) read_wstr((uptr)rdq(res), e->text, sizeof(e->text));
    read_cstr((uptr)rdq((uptr)info + 0x10), e->name, sizeof(e->name));
    for (int i = 0; e->name[i]; i++) if ((u8)e->name[i] < 0x20 || (u8)e->name[i] > 0x7e) { e->name[0] = 0; break; }
    u8 flags = rdb((uptr)info + 0x18);
    e->resultSet = (flags & 1) != 0;
    e->hasResult = e->text[0] != 0;
    q_commit();
}

static void hk_Callback(void* self, void* movie, const char* name, const u8* args, unsigned argc) {
    GEv* cur = 0;
    if (!g_shutdown) {
        cur = (GEv*)mem_alloc(sizeof(GEv));
        cur->t = now_ms(); cur->kind = EV_CALL; cur->tid = GetCurrentThreadId(); cur->movie = (uptr)movie;
        read_cstr((uptr)name, cur->name, sizeof(cur->name));
        Str a; a.init();
        for (unsigned i = 0; i < argc && i < 8; i++) {
            char v[200]; val_str((uptr)args + i * VALUE_SIZE, v, sizeof(v));
            if (i == 0 && val_is_string((uptr)args)) { int k = 0; for (; v[k] && k < 127; k++) cur->key[k] = v[k]; cur->key[k] = 0; }
            if (i) a.add(", ");
            a.add(v);
        }
        if (argc > 8) a.add(", ...");
        int k = 0; for (; k < a.n && k < (int)sizeof(cur->args) - 1; k++) cur->args[k] = a.p[k]; cur->args[k] = 0;
        a.free_();
        if (g_tls != TLS_OUT_OF_INDEXES) TlsSetValue(g_tls, cur);
    }
    o_Callback(self, movie, name, args, argc);
    if (cur) {
        if (g_tls != TLS_OUT_OF_INDEXES) TlsSetValue(g_tls, 0);
        GEv* e = q_alloc();
        if (e) { memcpy(e, cur, sizeof(GEv)); q_commit(); }
        mem_free(cur);
    }
}

static void* hk_DoCall(void* self, void* ret, void* ctx, void* argsRef, void* nRef) {
    void* r = o_DoCall(self, ret, ctx, argsRef, nRef);
    if (g_tls != TLS_OUT_OF_INDEXES && ret) {
        GEv* cur = (GEv*)TlsGetValue(g_tls);
        if (cur && !cur->hasResult) {
            val_str((uptr)ret, cur->text, sizeof(cur->text));
            cur->hasResult = true;
        }
    }
    return r;
}

static void hk_Fsc(void* self, void* movie, const char* cmd, const char* args) {
    if (!g_shutdown) {
        GEv* e = q_alloc();
        if (e) {
            e->t = now_ms(); e->kind = EV_FSC; e->tid = GetCurrentThreadId(); e->movie = (uptr)movie;
            read_cstr((uptr)cmd, e->name, sizeof(e->name));
            read_cstr((uptr)args, e->args, sizeof(e->args));
            q_commit();
        }
    }
    o_Fsc(self, movie, cmd, args);
}

// ---------------------------------------------------------------- Texte des Spiels nachschlagen (GetText)
// Nur fuer kofxiv.exe 1.26: native Funktion GetText (RVA 0x25B850), globaler Spielzeiger (RVA 0xA97480).
typedef void* (*GetText_t)(void* ret, void* ctx, const void* args, unsigned n);
static GetText_t g_getText;
static uptr g_gameGlobal;
static char g_lookupBuf[700];

#ifdef GFX_TEST
const char* lookup_en(const char* key);
#endif
// Woerterbuch der gesehenen Schluessel (Schluessel -> Text), falls GetText nichts liefert
struct SeenKV { char key[96]; char text[160]; };
static SeenKV* g_seen;
static const int SEEN_CAP = 4096;
static u32 key_hash(const char* k) { u32 h = 2166136261u; for (; *k; k++) { h ^= (u8)*k; h *= 16777619u; } return h; }
static void seen_put(const char* key, const char* text) {
    if (!key[0] || !text[0] || strlen(key) >= 96) return;
    if (!g_seen) g_seen = (SeenKV*)mem_alloc(sizeof(SeenKV) * SEEN_CAP);
    u32 h = key_hash(key);
    for (int i = 0; i < 16; i++) {
        SeenKV& e = g_seen[(h + i) & (SEEN_CAP - 1)];
        if (!e.key[0] || str_cmp(e.key, key) == 0) { fmt(e.key, 96, "%s", key); fmt(e.text, 160, "%s", text); return; }
    }
}
static const char* seen_get(const char* key) {
    if (!g_seen) return 0;
    u32 h = key_hash(key);
    for (int i = 0; i < 16; i++) {
        SeenKV& e = g_seen[(h + i) & (SEEN_CAP - 1)];
        if (!e.key[0]) return 0;
        if (str_cmp(e.key, key) == 0) return e.text;
    }
    return 0;
}
static const char* lookup_raw(const char* key);
const char* gfx_lookup(const char* key) {
    if (!key || !*key) return 0;
    const char* r = lookup_raw(key);
    if (!r) { char k2[140]; fmt(k2, sizeof(k2), "$%s", key); r = lookup_raw(k2); }
    static int diag;
    if (diag < 6) { diag++; logf("GetText(%s) -> %s", key, r ? r : "(nichts)"); }
    return r;
}
static const char* lookup_raw(const char* key) {
#ifdef GFX_TEST
    return lookup_en(key);
#endif
    if (!g_getText || !key || !*key) return 0;
    if (!rdq(g_gameGlobal)) return 0;
    alignas(16) u8 ret[VALUE_SIZE]; alignas(16) u8 arg[VALUE_SIZE];
    memset(ret, 0, sizeof(ret)); memset(arg, 0, sizeof(arg));
    *(u64*)(arg + 0) = ~0ull; *(u64*)(arg + 8) = ~0ull;
    *(u32*)(arg + 0x18) = 6; *(const char**)(arg + 0x20) = key;
    g_getText(ret, 0, arg, 1);
    if ((*(u32*)(ret + 0x18) & 0x0F) != 6) return 0;
    uptr p = *(uptr*)(ret + 0x20);
    if (!p) return 0;
    read_cstr(p, g_lookupBuf, sizeof(g_lookupBuf));
    if (!g_lookupBuf[0] || str_cmp(g_lookupBuf, key) == 0) return 0;
    return g_lookupBuf;
}
int game_lang_index() {
    if (!g_knownExe) return -1;
    uptr o = (uptr)rdq(g_gameGlobal);
    if (!o) return -1;
    u32 v = 0;
    if (!rd(&v, o + 0x218788, 4)) return -1;
    return v <= 12 ? (int)v : -1;
}

// ---------------------------------------------------------------- Einrichtung
static const char* TD_TRANSLATOR = ".?AVTranslatorImpl@gfxi_detail@extension@@";
static const char* TD_EXI = ".?AVExi@GameInterfaceImpl@gfxi_detail@extension@@";
static const char* TD_FSC = ".?AVFsc@GameInterfaceImpl@gfxi_detail@extension@@";
static const char* TD_FUNC = ".?AV?$_Func_impl@P6A?AVValue@GFx@Scaleform@@AEAVGFXIMovieContext@extension@@PEBV123@I@ZV?$allocator@H@std@@V123@AEAV45@PEBV123@I@std@@";

void gfx_init() {
    InitializeCriticalSection(&g_qcs);
    g_q = (GEv*)mem_alloc(sizeof(GEv) * QCAP);
    g_tls = TlsAlloc();
    uptr b = g_exeBase;
    uptr vtT = find_vtable(b, TD_TRANSLATOR), vtE = find_vtable(b, TD_EXI), vtF = find_vtable(b, TD_FSC), vtD = find_vtable(b, TD_FUNC);
    logf("Scaleform-Vtables: Translator %p, Exi %p, Fsc %p, Func %p", (void*)(vtT ? vtT - b : 0), (void*)(vtE ? vtE - b : 0),
         (void*)(vtF ? vtF - b : 0), (void*)(vtD ? vtD - b : 0));
    if (g_knownExe) {
        // Erwartete Ziele der Slots in Version 1.26
        bool okT = vtT && rdq(vtT + 16) - b == 0x2747a0, okE = vtE && rdq(vtE + 8) - b == 0x278650, okD = vtD && rdq(vtD + 16) - b == 0x26ec70;
        logf("Slot-Pruefung 1.26: Translate %s, Callback %s, DoCall %s", okT ? "ok" : "ABWEICHEND", okE ? "ok" : "ABWEICHEND", okD ? "ok" : "ABWEICHEND");
    }
    if (vtT) o_Translate = (Translate_t)vtable_patch(vtT, 2, (void*)hk_Translate);
    if (vtE) o_Callback = (Callback_t)vtable_patch(vtE, 1, (void*)hk_Callback);
    if (vtD && vtE) o_DoCall = (DoCall_t)vtable_patch(vtD, 2, (void*)hk_DoCall);
    if (vtF) o_Fsc = (Fsc_t)vtable_patch(vtF, 1, (void*)hk_Fsc);
    logf("Scaleform-Hooks: Translate %s, Callback %s, Ergebnis %s, FSCommand %s", o_Translate ? "ok" : "FEHLT", o_Callback ? "ok" : "FEHLT",
         o_DoCall ? "ok" : "FEHLT", o_Fsc ? "ok" : "FEHLT");
    if (g_knownExe) {
        static const u8 pro[] = {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x48, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x30};
        if (memcmp((const void*)(b + 0x25b850), pro, sizeof(pro)) == 0) {
            g_getText = (GetText_t)(b + 0x25b850);
            g_gameGlobal = b + 0xA97480;
        }
        logf("GetText zum Nachschlagen: %s", g_getText ? "bereit" : "Bytes abweichend, abgeschaltet");
    }
    g_ready = o_Translate || o_Callback;
}

// ---------------------------------------------------------------- Auswertung im Takt
struct Cand { char key[128]; char field[64]; char text[700]; int cls; int seq; };
static int g_seq;
enum { C_MENU = 0, C_PLAIN, C_SUB, C_WIN };
static Vec<Cand> g_batch;
static u64 g_batchStart, g_batchLast;
static bool g_batchPopup;
static u64 g_lastCursorSE, g_lastPopup;
static Vec<Cand> g_screen;        // fuer F2: Texte des zuletzt gelesenen Bildschirms
static Str g_lastMenuSpeech;
static Str g_keybar;              // Tastenleiste des Spiels (F4)
static bool g_online;
static u64 g_customAt;            // Kostuem-/Farbfenster offen (Zeit des Titels)
static Str g_pauseText;           // Pausenmenue (wird beim Laden des Kampfs aufgebaut, angesagt beim Oeffnen)
static Str g_pauseFirst;

struct Spoken { char text[160]; u64 t; };
static Spoken g_spoken[32];
static int g_spokenN;

// Bekannte Listen je Gruppe (Feldname|Schluessel-Vorsatz), aus dem Bildschirmaufbau
struct KList { char group[96]; Vec<Str> items; u64 countSaid; };
static KList g_lists[48];
static int g_listsN;
// Was zuletzt als Auswahl angesagt wurde (wird beim naechsten Wechsel nicht wiederholt)
static Str g_prevFocus[8];
static int g_prevFocusN;

// Reihenfolge- und Kaempferwahl
static char g_orderNames[6][64];
static int g_orderNameN;
static int g_orderPlace[2][3];
static bool g_orderDone[2];
static char g_lastFullname[96];
static char g_charName[80][96];
// Controller-Auswahl: Feld left_cpu_text/right_cpu_text leer = dort steht dein Controller
static int g_ctrlLeftCpu = -1, g_ctrlRightCpu = -1;
static u64 g_ctrlChanged;

bool game_online() { return g_online; }

static bool has_letter(const char* s) {
    for (const u8* p = (const u8*)s; *p; p++) {
        u8 c = *p;
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) return true;
        if (c == 0xE3 && p[1] == 0x80 && p[2] == 0x80) { p += 2; continue; }   // U+3000 Leerzeichen
        if (c >= 0xC0) return true;
    }
    return false;
}
static bool starts(const char* s, const char* p) { return str_starts(s, p); }

// Schluessel aus dem Translate-Aufruf saeubern: HTML weg, erstes Stueck vor '|', fuehrendes '$' weg
static void norm_key(const char* in, char* out, int cap) {
    int n = 0; bool tag = false;
    for (const char* s = in; *s && n < cap - 1; s++) {
        if (*s == '<') { tag = true; continue; }
        if (tag) { if (*s == '>') tag = false; continue; }
        if (*s == '|') break;
        if (*s == ' ' && n == 0) continue;
        out[n++] = *s;
    }
    while (n && out[n - 1] == ' ') n--;
    out[n] = 0;
    if (out[0] == '$') memmove(out, out + 1, strlen(out));
}
static bool looks_like_key(const char* s) {
    bool us = false;
    if (!*s) return false;
    for (; *s; s++) { char c = *s; if (c == '_') us = true; else if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) return false; }
    return us;
}
static void key_prefix(const char* key, char* out, int cap) {
    // MEMBER_HANDICAP_01 -> MEMBER_HANDICAP, MAINMENU_STORY -> MAINMENU
    int L = (int)strlen(key), e = L;
    while (e > 0 && key[e - 1] >= '0' && key[e - 1] <= '9') e--;
    if (e < L && e > 1 && key[e - 1] == '_') {
        int n = e - 1 < cap - 1 ? e - 1 : cap - 1; memcpy(out, key, n); out[n] = 0; return;
    }
    int i = 0; for (; key[i] && key[i] != '_' && i < cap - 1; i++) out[i] = key[i]; out[i] = 0;
}

// Tastensymbole des Spiels (img src='btn_NN_m') in Namen
static const char* btn_name(int n) {
    switch (n) {
    case 0: return "X"; case 1: return "Y"; case 2: return "B"; case 3: return "A";
    case 16: return tr("Start", "Start");
    case 50: return tr("Steuerkreuz", "D-pad"); case 51: return tr("Hoch, runter", "Up, down"); case 52: return tr("Links, rechts", "Left, right");
    default: return 0;
    }
}

// Text fuer die Sprachausgabe saeubern: HTML-Tags (Tastensymbole als Namen), Umbrueche, Leerzeichen
static void clean_text(const char* in, char* out, int cap) {
    int n = 0; bool sp = false;
    for (const char* s = in; *s && n < cap - 1; s++) {
        char c = *s;
        if (c == '<') {
            const char* e = s; while (*e && *e != '>') e++;
            const char* b = str_find(s, "btn_");
            if (b && b < e && b[4] >= '0' && b[4] <= '9') {
                int num = (b[4] - '0') * 10 + ((b[5] >= '0' && b[5] <= '9') ? b[5] - '0' : 0);
                if (!(b[5] >= '0' && b[5] <= '9')) num = b[4] - '0';
                const char* nm = btn_name(num);
                char tmp[48]; if (nm) fmt(tmp, sizeof(tmp), "%s: ", nm); else fmt(tmp, sizeof(tmp), "%s %d: ", tr("Taste", "Button"), num);
                if (n && !sp) out[n++] = ' ';
                for (int i = 0; tmp[i] && n < cap - 1; i++) out[n++] = tmp[i];
                sp = true;
            } else if (n && !sp) { out[n++] = ' '; sp = true; }
            s = *e ? e : e - 1;
            continue;
        }
        if ((u8)c == 0xE3 && (u8)s[1] == 0x80 && (u8)s[2] == 0x80) { s += 2; c = ' '; }   // U+3000
        if (c == '\r' || c == '\n' || c == '\t') c = ' ';
        if (c == ' ') { if (sp || n == 0) continue; sp = true; out[n++] = ' '; continue; }
        sp = false;
        if (str_starts(s, "&amp;")) { out[n++] = '&'; s += 4; continue; }
        if (str_starts(s, "&lt;")) { out[n++] = '<'; s += 3; continue; }
        if (str_starts(s, "&gt;")) { out[n++] = '>'; s += 3; continue; }
        if (str_starts(s, "&quot;")) { out[n++] = '"'; s += 5; continue; }
        if (str_starts(s, "&nbsp;")) { if (!sp) { out[n++] = ' '; sp = true; } s += 5; continue; }
        out[n++] = c;
    }
    while (n && (out[n - 1] == ' ' || out[n - 1] == ':')) n--;
    out[n] = 0;
}

static bool placeholder(const char* t) {
    // WWWWWW, Platzhalter aus dem Editor
    int L = (int)strlen(t);
    if (L >= 5) { bool same = true; for (int i = 1; i < L; i++) if (t[i] != t[0]) { same = false; break; } if (same) return true; }
    static const char* const P[] = {"text body", "title", "text", "Loading", "Now Loading", "name", "dummy", 0};
    for (int i = 0; P[i]; i++) if (str_icmp(t, P[i]) == 0) return true;
    return false;
}
static bool skip_field(const char* f) {
    static const char* const F[] = {"side_text", "left_cpu_text", "right_cpu_text", "sub_text", "id_text", "bgm", 0};
    for (int i = 0; F[i]; i++) if (str_cmp(f, F[i]) == 0) return true;
    return false;
}

static bool recently_spoken(const char* t, u64 within) {
    u64 now = now_ms();
    for (int i = 0; i < g_spokenN; i++) if (now - g_spoken[i].t < within && strncmp(g_spoken[i].text, t, 159) == 0) return true;
    return false;
}
static void mark_spoken(const char* t) {
    int slot = g_spokenN < 32 ? g_spokenN++ : 0;
    if (g_spokenN >= 32) { u64 old = ~0ull; for (int i = 0; i < 32; i++) if (g_spoken[i].t < old) { old = g_spoken[i].t; slot = i; } }
    int i = 0; for (; t[i] && i < 159; i++) g_spoken[slot].text[i] = t[i]; g_spoken[slot].text[i] = 0;
    g_spoken[slot].t = now_ms();
}

static int classify(const char* key, bool isKey) {
    if (!isKey) return C_PLAIN;
    if (starts(key, "MOVIE_") || starts(key, "CROSSTALK_") || starts(key, "PROLOGUE_") || starts(key, "EPILOGUE_")) return C_SUB;
    if (starts(key, "WIN_")) return C_WIN;
    return C_MENU;
}
static bool skip_key(const char* key) {
    return starts(key, "HUD_") || starts(key, "BATTLE_BGM_") || starts(key, "ORDER_FINISH");
}

static void group_of(const Cand& c, char* g, int cap) {
    char pre[48]; key_prefix(c.key, pre, sizeof(pre));
    fmt(g, cap, "%s|%s", c.field, c.cls == C_PLAIN ? "-" : pre);
}
// Gruppen, die keine Liste im Sinne "Cursor auf Eintrag n" sind
static bool group_no_list(const char* g) {
    const char* b = g; for (const char* p = g; *p; p++) if (*p == '|') b = p + 1;
    return str_cmp(b, "FULLNAME") == 0 || str_cmp(b, "OPTION") == 0 || str_cmp(b, "MEMBER") == 0 || str_cmp(b, "-") == 0;
}
static KList* list_find(const char* group) {
    if (group_no_list(group)) return 0;
    for (int i = 0; i < g_listsN; i++) if (str_cmp(g_lists[i].group, group) == 0) return &g_lists[i];
    return 0;
}
static int list_index(KList* l, const char* text) {
    if (!l) return -1;
    for (int i = 0; i < l->items.n; i++) if (str_cmp(l->items[i].c(), text) == 0) return i;
    return -1;
}
// Listen aus einem Bildschirmaufbau merken (Gruppen mit mindestens 2 verschiedenen Texten)
static void lists_learn(Vec<Cand>& b) {
    for (int i = 0; i < b.n; i++) {
        if (b[i].cls != C_MENU) continue;
        char g[96]; group_of(b[i], g, sizeof(g));
        int cnt = 0;
        for (int j = 0; j < b.n; j++) { char g2[96]; group_of(b[j], g2, sizeof(g2)); if (str_cmp(g, g2) == 0) cnt++; }
        if (cnt < 2 || group_no_list(g)) continue;
        KList* l = list_find(g);
        bool fresh = false;
        if (!l) {
            if (g_listsN >= 48) { for (int k = 0; k < g_listsN; k++) for (int m = 0; m < g_lists[k].items.n; m++) g_lists[k].items[m].free_(); g_listsN = 0; }
            l = &g_lists[g_listsN++]; memset(l, 0, sizeof(*l)); fmt(l->group, sizeof(l->group), "%s", g); fresh = true;
        }
        // nur einmal je Aufbau neu fuellen: beim ersten Treffer dieser Gruppe
        bool firstInBatch = true;
        for (int j = 0; j < i; j++) { char g2[96]; group_of(b[j], g2, sizeof(g2)); if (str_cmp(g, g2) == 0) { firstInBatch = false; break; } }
        if (!firstInBatch) continue;
        if (!fresh) { for (int m = 0; m < l->items.n; m++) l->items[m].free_(); l->items.clear(); }
        for (int j = i; j < b.n; j++) {
            char g2[96]; group_of(b[j], g2, sizeof(g2));
            if (str_cmp(g, g2) != 0 || list_index(l, b[j].text) >= 0) continue;
            Str s; s.init(); s.set(b[j].text); l->items.push(s);
        }
        if (S.verbose) plog("lesen", "Liste %s: %d Eintraege", g, l->items.n);
    }
}
static void prev_focus_set(const char* a, const char* b2 = 0) {
    for (int i = 0; i < g_prevFocusN; i++) g_prevFocus[i].free_();
    g_prevFocusN = 0;
    if (a && *a) { g_prevFocus[g_prevFocusN].init(); g_prevFocus[g_prevFocusN++].set(a); }
    if (b2 && *b2) { g_prevFocus[g_prevFocusN].init(); g_prevFocus[g_prevFocusN++].set(b2); }
}
static void prev_focus_add(const char* a) {
    if (!a || !*a || g_prevFocusN >= 8) return;
    g_prevFocus[g_prevFocusN].init(); g_prevFocus[g_prevFocusN++].set(a);
}
static bool in_prev_focus(const char* t) {
    for (int i = 0; i < g_prevFocusN; i++) if (str_cmp(g_prevFocus[i].c(), t) == 0) return true;
    return false;
}

static void add_cand(const char* rawKey, const char* field, const char* text, bool fromGetText) {
    char key[128]; norm_key(rawKey, key, sizeof(key));
    bool isKey = looks_like_key(key);
    char c[700]; clean_text(text, c, sizeof(c));
    if (isKey && starts(key, "GUIDE_")) { if (c[0]) g_keybar.set(c); return; }   // Tastenleiste -> F4
    bool digitKey = isKey && starts(key, "COMMON_") && c[0] >= '0' && c[0] <= '9';
    if (isKey && c[0]) seen_put(key, c);
    // Kostuem- und Farbwahl: Zahl im Feld "text" ist die Farbe
    if (isKey && starts(key, "MEMBER_CUSTOM")) g_customAt = now_ms();
    if (!c[0] || (!has_letter(c) && !digitKey) || placeholder(c)) return;
    if (isKey && skip_key(key)) return;
    if (skip_field(field)) return;
    if (!isKey && !fromGetText && (str_cmp(field, "-") == 0 || !field[0])) return;   // freie Texte ohne Feldnamen (CPU-Kacheln)
    int cls = classify(key, isKey);
    if (cls == C_PLAIN && strlen(c) < 2) return;
    // Kaempferwahl: Name unter dem Cursor merken
    if (isKey && starts(key, "FULLNAME_")) fmt(g_lastFullname, sizeof(g_lastFullname), "%s", c);
    // Reihenfolge: Namen der Teams in Bildschirmreihenfolge (erst eigenes Team, dann Gegner)
    if (isKey && starts(key, "ORDER_TITLE")) { g_orderNameN = 0; memset(g_orderPlace, 0xff, sizeof(g_orderPlace)); g_orderDone[0] = g_orderDone[1] = false; }
    if (isKey && starts(key, "NAME_") && str_cmp(field, "name_text") == 0 && strlen(key) > 6 && str_cmp(key + strlen(key) - 2, "_E") == 0 && g_orderNameN < 6)
        fmt(g_orderNames[g_orderNameN++], 64, "%s", c);
    for (int i = 0; i < g_batch.n; i++) if (str_cmp(g_batch[i].text, c) == 0 && str_cmp(g_batch[i].field, field) == 0) {
        // gleicher Text erneut: zuletzt gesetzt merken, Reihenfolge bleibt
        g_batch[i].seq = ++g_seq;
        g_batchLast = now_ms();
        return;
    }
    Cand cd; memset(&cd, 0, sizeof(cd));
    fmt(cd.key, sizeof(cd.key), "%s", key);
    fmt(cd.field, sizeof(cd.field), "%s", field[0] ? field : "-");
    fmt(cd.text, sizeof(cd.text), "%s", c);
    cd.cls = cls;
    cd.seq = ++g_seq;
    u64 t = now_ms();
    if (!g_batch.n) { g_batchStart = t; g_batchPopup = false; }
    g_batchLast = t;
    g_batch.push(cd);
}

static void online_check_call(const GEv& e) {
    static const char* const ON[] = {"JoinRoom", "RoomSeatSit", "RoomSeatBattleReady", "AcceptRankMatchPlayer", "GetRoomInfo",
                                     "GetRoomInfoArray", "GetRoomMemberInfo", "RoomInviteFriend", 0};
    bool on = false;
    for (int i = 0; ON[i]; i++) if (str_cmp(e.name, ON[i]) == 0) on = true;
    if ((str_cmp(e.name, "IsRoomIn") == 0 || str_cmp(e.name, "IsEntryNow") == 0) && str_cmp(e.text, "true") == 0) on = true;
    if (on && !g_online) { g_online = true; logf("Online-Modus erkannt (%s) - Mod-Menue gesperrt.", e.name); }
}

static void desc_name(const char* key, char* out, int cap) {
    out[0] = 0;
    if (!str_find(key, "_MES_")) return;
    char nk[128]; int k = 0;
    for (const char* s = key; *s && k < 120; ) { if (str_starts(s, "_MES_")) { nk[k++] = '_'; s += 5; } else nk[k++] = *s++; }
    nk[k] = 0;
    const char* nm = seen_get(nk);
    if (!nm) nm = gfx_lookup(nk);
    if (nm) clean_text(nm, out, cap);
}

static void say_add(Str& o, const char* t) {
    o.add(t);
    int L = o.n; if (L && o.p[L - 1] != '.' && o.p[L - 1] != '!' && o.p[L - 1] != '?' && o.p[L - 1] != ':' && o.p[L - 1] != ',') o.add(".");
    o.add(" ");
}

static void flush_batch() {
    if (!g_batch.n) return;
    u64 nav = input_last_nav();
    // Navigation = Richtungseingabe oder Cursor-Ton des Spiels; Bestaetigen/Zurueck baut einen neuen Bildschirm auf
    bool byNav = (nav && nav + 900 >= g_batchStart && input_last_dir() != 0) || (g_lastCursorSE && g_lastCursorSE + 900 >= g_batchStart);
    bool popup = g_batchPopup || (g_lastPopup && g_lastPopup + 900 >= g_batchStart);
    int dir = input_last_dir();

    // Untertitel und Siegersprueche
    Vec<Cand> menu; menu.init();
    for (int i = 0; i < g_batch.n; i++) {
        Cand& c = g_batch[i];
        if (c.cls == C_SUB) { if (S.readSubtitles) { speak_game(c.text, false); mark_spoken(c.text); } continue; }
        if (c.cls == C_WIN) { if (S.readWinQuotes) { speak_game(c.text, false); mark_spoken(c.text); } continue; }
        menu.push(c);
    }
    g_batch.clear();
    if (!menu.n || !S.readTexts) { menu.free_(); return; }
    // Kostuem- und Farbwahl (nach dem Bestaetigen einer Figur): Zahl im Feld "text" ist die Farbe
    bool customBatch = false;
    for (int i = 0; i < menu.n; i++) {
        Cand& c = menu[i];
        if (starts(c.key, "MEMBER_CUSTOM")) customBatch = true;
        if (g_customAt && now_ms() - g_customAt < 60000 && starts(c.key, "COMMON_") && str_cmp(c.field, "text") == 0 && c.text[0] >= '0' && c.text[0] <= '9') {
            char b[64]; fmt(b, sizeof(b), tr("Farbe %s", "Color %s"), c.text); fmt(c.text, sizeof(c.text), "%s", b);
            customBatch = true;
        }
    }

    Str o; o.init();
    char posBuf[48]; posBuf[0] = 0;
    if (byNav && !popup) {
        // 1) was eben noch gewaehlt war, faellt weg (wenn danach noch etwas bleibt)
        int keep = 0; for (int i = 0; i < menu.n; i++) if (!in_prev_focus(menu[i].text)) keep++;
        if (keep > 0) { Vec<Cand> m2; m2.init(); for (int i = 0; i < menu.n; i++) if (!in_prev_focus(menu[i].text)) m2.push(menu[i]); menu.free_(); menu = m2; }
        // 2) mehrere Eintraege derselben bekannten Liste: nach Richtung den neuen waehlen
        for (int i = 0; i < menu.n; i++) {
            char g[96]; group_of(menu[i], g, sizeof(g));
            KList* l = list_find(g);
            if (!l || list_index(l, menu[i].text) < 0) continue;
            int lo = -1, hi = -1, cnt = 0, iLo = -1, iHi = -1, iLast = -1;
            for (int j = 0; j < menu.n; j++) {
                char g2[96]; group_of(menu[j], g2, sizeof(g2));
                if (str_cmp(g, g2) != 0) continue;
                int x = list_index(l, menu[j].text); if (x < 0) continue;
                cnt++; if (iLast < 0 || menu[j].seq > menu[iLast].seq) iLast = j;
                if (lo < 0 || x < lo) { lo = x; iLo = j; }
                if (hi < 0 || x > hi) { hi = x; iHi = j; }
            }
            if (cnt < 2) continue;
            int pick = iLast;
            if (cnt == 2 && dir) {
                bool wrap = lo == 0 && hi == l->items.n - 1 && l->items.n > 2;
                if (dir > 0) pick = wrap ? iLo : iHi; else pick = wrap ? iHi : iLo;
            }
            Vec<Cand> m2; m2.init();
            for (int j = 0; j < menu.n; j++) {
                char g2[96]; group_of(menu[j], g2, sizeof(g2));
                if (j != pick && str_cmp(g, g2) == 0 && list_index(l, menu[j].text) >= 0) continue;
                m2.push(menu[j]);
            }
            menu.free_(); menu = m2;
            break;
        }
        // 2b) Gruppe ohne bekannte Liste mit mehreren Eintraegen (alter und neuer): der zuletzt gesetzte gilt
        for (int i = 0; i < menu.n; i++) {
            if (menu[i].cls != C_MENU || str_find(menu[i].key, "_MES_")) continue;
            char g[96]; group_of(menu[i], g, sizeof(g));
            if (list_find(g) || str_find(g, "|-")) continue;
            int cnt = 0, iLast = -1;
            for (int j = 0; j < menu.n; j++) { char g2[96]; group_of(menu[j], g2, sizeof(g2)); if (str_cmp(g, g2) == 0 && !str_find(menu[j].key, "_MES_")) { cnt++; if (iLast < 0 || menu[j].seq > menu[iLast].seq) iLast = j; } }
            if (cnt != 2 || menu.n != 2) continue;   // nur das Paar alt/neu, keine Rueckfragen
            Vec<Cand> m2; m2.init();
            for (int j = 0; j < menu.n; j++) { char g2[96]; group_of(menu[j], g2, sizeof(g2)); if (j != iLast && str_cmp(g, g2) == 0 && !str_find(menu[j].key, "_MES_")) continue; m2.push(menu[j]); }
            menu.free_(); menu = m2;
            break;
        }
        // 3) Beschreibung: Name davor, doppelten Namen entfernen
        char dname[300] = "";
        for (int i = 0; i < menu.n; i++) if (str_find(menu[i].key, "_MES_")) { desc_name(menu[i].key, dname, sizeof(dname)); break; }
        prev_focus_set(0);
        int count = 0;
        for (int i = 0; i < menu.n && count < 5; i++) {
            Cand& c = menu[i];
            if (dname[0] && str_cmp(c.text, dname) == 0) continue;
            if (str_find(c.key, "_MES_")) {
                if (S.readDescNames && dname[0]) { say_add(o, dname); prev_focus_add(dname); }
                // Position des Namens in seiner Liste
                for (int k = 0; k < g_listsN && dname[0]; k++) { int x = list_index(&g_lists[k], dname); if (x >= 0 && g_lists[k].items.n >= 2 && g_lists[k].items.n <= 60) { fmt(posBuf, sizeof(posBuf), tr("%d von %d", "%d of %d"), x + 1, g_lists[k].items.n); break; } }
                if (posBuf[0]) { say_add(o, posBuf); posBuf[0] = 0; }
                say_add(o, c.text);
            } else {
                say_add(o, c.text);
                prev_focus_add(c.text);
                char g[96]; group_of(c, g, sizeof(g));
                KList* l = list_find(g); int x = list_index(l, c.text);
                bool hasDesc = false; for (int j = 0; j < menu.n; j++) if (str_find(menu[j].key, "_MES_")) hasDesc = true;
                if (l && x >= 0 && l->items.n >= 2 && l->items.n <= 60 && !hasDesc) { fmt(posBuf, sizeof(posBuf), tr("%d von %d", "%d of %d"), x + 1, l->items.n); say_add(o, posBuf); posBuf[0] = 0; }
            }
            mark_spoken(c.text);
            count++;
        }
    } else {
        // Bildschirmaufbau oder Meldung: Listen merken, kurze Listen ganz lesen, lange nur zaehlen
        lists_learn(menu);
        bool pauseOnly = true, custom = false;
        for (int i = 0; i < menu.n; i++) {
            if (!(starts(menu[i].key, "PAUSE_") || starts(menu[i].key, "MISSION_MENU"))) pauseOnly = false;
            if (starts(menu[i].key, "MEMBER_CUSTOM")) custom = true;
        }
        if (pauseOnly && !popup && !battle_paused()) {
            // wird beim Laden des Kampfs aufgebaut: erst beim Oeffnen ansagen
            g_pauseText.clear(); g_pauseFirst.clear();
            for (int i = 0; i < menu.n; i++) { say_add(g_pauseText, menu[i].text); if (!g_pauseFirst.n && starts(menu[i].key, "PAUSE_")) g_pauseFirst.set(menu[i].text); }
            if (S.verbose) plog("lesen", "[Pausenmenue gemerkt] %s", g_pauseText.c());
            menu.free_();
            o.free_();
            return;
        }
        g_screen.clear();
        for (int i = 0; i < menu.n; i++) g_screen.push(menu[i]);
        prev_focus_set(0);
        int count = 0;
        char dname[300] = "";
        for (int i = 0; i < menu.n; i++) if (str_find(menu[i].key, "_MES_")) { desc_name(menu[i].key, dname, sizeof(dname)); break; }
        Vec<Str> doneGroups; doneGroups.init();
        for (int i = 0; i < menu.n && count < 8; i++) {
            Cand& c = menu[i];
            if (!custom && !customBatch && recently_spoken(c.text, popup ? 600 : 6000)) continue;
            char g[96]; group_of(c, g, sizeof(g));
            KList* l = list_find(g);
            if (l && l->items.n > 5 && list_index(l, c.text) >= 0) {
                bool done = false; for (int k = 0; k < doneGroups.n; k++) if (str_cmp(doneGroups[k].c(), g) == 0) done = true;
                if (!done) {
                    Str s; s.init(); s.set(g); doneGroups.push(s);
                    bool quiet = (str_find(g, "|NAME") && l->items.n <= 6) || (l->countSaid && now_ms() - l->countSaid < 4000);
                    if (!quiet) { char b[64]; fmt(b, sizeof(b), tr("%d Einträge", "%d entries"), l->items.n); say_add(o, b); l->countSaid = now_ms(); count++; }
                }
                continue;
            }
            if (str_find(c.key, "_MES_")) {
                if (S.readDescNames && dname[0] && !str_find(o.c() ? o.c() : "", dname)) say_add(o, dname);
                if (dname[0]) prev_focus_add(dname);
            }
            say_add(o, c.text);
            mark_spoken(c.text);
            count++;
        }
        for (int k = 0; k < doneGroups.n; k++) doneGroups[k].free_();
        doneGroups.free_();
    }
    menu.free_();
    if (o.n) {
        speak_game(o.c(), byNav || popup);
        g_lastMenuSpeech.set(o.c());
        if (S.verbose) plog("lesen", "%s%s%s", byNav ? "[Navigation] " : "", popup ? "[Meldung] " : "", o.c());
    }
    o.free_();
}

// Protokoll-Drossel je Funktionsname: erste 5, dann hoechstens 8 je 2 s
struct Thr { char name[64]; int total; u64 winStart; int inWin; };
static Thr g_thr[400];
static int g_thrN;
static bool throttle_ok(const char* name) {
    if (!S.verbose) return false;
    u64 t = now_ms();
    Thr* th = 0;
    for (int i = 0; i < g_thrN; i++) if (str_cmp(g_thr[i].name, name) == 0) { th = &g_thr[i]; break; }
    if (!th) {
        if (g_thrN >= 400) return false;
        th = &g_thr[g_thrN++]; memset(th, 0, sizeof(*th));
        int i = 0; for (; name[i] && i < 63; i++) th->name[i] = name[i]; th->name[i] = 0;
    }
    th->total++;
    if (th->total <= 5) return true;
    if (t - th->winStart > 2000) { th->winStart = t; th->inWin = 0; }
    return ++th->inWin <= 8;
}

// Argumente "a, b, c" als Zahlen
static int parse_ints(const char* s, int* v, int max) {
    int n = 0;
    while (*s && n < max) {
        while (*s == ' ' || *s == ',') s++;
        if (!*s) break;
        v[n++] = str_to_int(s, -99);
        while (*s && *s != ',') s++;
    }
    return n;
}

static void order_call(const GEv& e) {
    int v[8]; int n = parse_ints(e.args, v, 8);
    if (n < 4 || v[0] < 0 || v[0] > 1) return;
    int side = v[0];
    Str o; o.init();
    for (int p = 0; p < 3; p++) {
        int m = v[1 + p];
        if (m < 0 || m > 2) continue;
        if (g_orderPlace[side][p] == m) continue;
        g_orderPlace[side][p] = m;
        if (side == 0) {
            const char* nm = (m < g_orderNameN) ? g_orderNames[m] : 0;
            char b[128]; if (nm) fmt(b, sizeof(b), tr("Platz %d: %s", "Place %d: %s"), p + 1, nm); else fmt(b, sizeof(b), tr("Platz %d: Mitglied %d", "Place %d: member %d"), p + 1, m + 1);
            say_add(o, b);
        }
    }
    bool full = g_orderPlace[side][0] >= 0 && g_orderPlace[side][1] >= 0 && g_orderPlace[side][2] >= 0;
    if (full && !g_orderDone[side]) {
        g_orderDone[side] = true;
        o.add(side == 0 ? tr("Deine Reihenfolge: ", "Your order: ") : tr("Reihenfolge des Gegners: ", "Opponent order: "));
        for (int p = 0; p < 3; p++) {
            int m = g_orderPlace[side][p] + side * 3;
            o.add(m < g_orderNameN ? g_orderNames[m] : "?");
            o.add(p < 2 ? ", " : ".");
        }
    }
    if (o.n) { speak_game(o.c(), side == 0); prev_focus_set(0); }
    o.free_();
}

static void order_intro() {
    if (g_orderNameN < 3) return;
    char b[400];
    fmt(b, sizeof(b), tr("Reihenfolge wählen. X: %s, Y: %s, A: %s.", "Choose the order. X: %s, Y: %s, A: %s."), g_orderNames[0], g_orderNames[1], g_orderNames[2]);
    Str o; o.init(); o.add(b);
    if (g_orderNameN >= 6) { fmt(b, sizeof(b), tr(" Gegner: %s, %s, %s.", " Opponents: %s, %s, %s."), g_orderNames[3], g_orderNames[4], g_orderNames[5]); o.add(b); }
    speak_game(o.c(), false);
    o.free_();
}

static void handle(const GEv& e) {
    if (e.kind == EV_TRANSLATE) {
        if (S.verbose && (e.resultSet || e.key[0] != '<')) {
            GEv* m = (GEv*)&e;
            for (char* p = m->key; *p; p++) if (*p == '\r' || *p == '\n') *p = ' ';
            for (char* p = m->text; *p; p++) if (*p == '\r' || *p == '\n') *p = ' ';
        }
        if (S.verbose && (e.resultSet || e.key[0] != '<')) plog("texte", "T%u Feld=%s Schluessel=%s Gesetzt=%d Text=%s", (unsigned)e.tid, e.name[0] ? e.name : "-", e.key, e.resultSet ? 1 : 0, e.resultSet ? e.text : "");
        if (!e.resultSet) return;   // ohne gesetztes Ergebnis steht im Puffer Altes
        char key[128]; norm_key(e.key, key, sizeof(key));
        if (starts(key, "MAINMENU_MES_") && !starts(key, "MAINMENU_MES_ONLINE") && g_online) { g_online = false; logf("Hauptmenue: Online-Sperre aufgehoben."); }
        if (str_cmp(e.name, "left_cpu_text") == 0 || str_cmp(e.name, "right_cpu_text") == 0) {
            char c[64]; clean_text(e.text, c, sizeof(c));
            int v = c[0] ? 1 : 0;
            int* dst = e.name[0] == 'l' ? &g_ctrlLeftCpu : &g_ctrlRightCpu;
            if (*dst != v) { *dst = v; g_ctrlChanged = now_ms(); }
            return;
        }
        add_cand(e.key, e.name, e.text, false);
        return;
    }
    if (e.kind == EV_FSC) {
        if (S.verbose) plog("schnittstelle", "FSCommand T%u %s(%s)", (unsigned)e.tid, e.name, e.args);
        return;
    }
    // Aufruf aus Flash
    if (throttle_ok(e.name)) plog("schnittstelle", "T%u M%p %s(%s) -> %s", (unsigned)e.tid, (void*)e.movie, e.name, e.args, e.hasResult ? e.text : "-");
    online_check_call(e);
    if (str_cmp(e.name, "GetText") == 0 && e.key[0] && e.hasResult) { add_cand(e.key, "GetText", e.text, true); return; }
    if (str_starts(e.name, "PlaySoundSE")) {
        // Cursor-Toene: "CURSOR", "カーソル" (Cursor)
        if (str_find(e.args, "CURSOR") || str_find(e.args, "\xE3\x82\xAB\xE3\x83\xBC\xE3\x82\xBD\xE3\x83\xAB") || str_find(e.args, "\xE9\x81\xB8\xE6\x8A\x9E")) { g_lastCursorSE = e.t; if (S.navTone) play(SND_NAV); }
        return;
    }
    if (str_cmp(e.name, "OpenSystemMessage") == 0) { g_lastPopup = e.t; g_batchPopup = true; play(SND_POPUP); return; }
    if (str_cmp(e.name, "SetTeamOrder") == 0) { flush_batch(); order_call(e); return; }
    if (str_cmp(e.name, "SetMyBustupCharacterNo") == 0) {
        // kommt beim Bestaetigen einer Figur, solange ihr Name noch angezeigt wird
        int v[4]; int n = parse_ints(e.args, v, 4);
        if (n >= 2 && str_find(e.args, "true")) g_customAt = e.t;   // Figur bestaetigt: Kostuem-/Farbfenster
        flush_batch();
        if (n >= 2 && v[1] >= 0 && v[1] < 80 && g_lastFullname[0]) fmt(g_charName[v[1]], 96, "%s", g_lastFullname);
        return;
    }
    if (str_cmp(e.name, "SetTeamMember") == 0) {
        int v[8]; int n = parse_ints(e.args, v, 8);
        const char* nm = (n >= 3 && v[2] >= 0 && v[2] < 80 && g_charName[v[2]][0]) ? g_charName[v[2]] : g_lastFullname;
        g_customAt = 0;
        if (n >= 2 && (v[0] == 0 || v[0] == 1) && nm[0]) {
            char b[160];
            if (v[0] == 0) fmt(b, sizeof(b), tr("%s gewählt, Platz %d.", "%s chosen, place %d."), nm, v[1] + 1);
            else fmt(b, sizeof(b), tr("Gegner: %s gewählt, Platz %d.", "Opponent: %s chosen, place %d."), nm, v[1] + 1);
            flush_batch();
            speak_game(b, true);
        }
        return;
    }
}

void gfx_tick() {
    if (!g_q) return;
    bool orderSeen = false;
    for (int guard = 0; guard < 600; guard++) {
        GEv e;
        EnterCriticalSection(&g_qcs);
        if (g_qHead == g_qTail) { LeaveCriticalSection(&g_qcs); break; }
        memcpy(&e, &g_q[g_qHead], sizeof(GEv));
        g_qHead = (g_qHead + 1) % QCAP;
        LeaveCriticalSection(&g_qcs);
        int before = g_orderNameN;
        handle(e);
        if (g_orderNameN == 6 && before == 5) orderSeen = true;
    }
    if (g_qDropped) { logf("Scaleform-Warteschlange voll: %d Ereignisse verworfen.", g_qDropped); g_qDropped = 0; }
    if (g_ctrlChanged && now_ms() - g_ctrlChanged > 150) {
        g_ctrlChanged = 0;
        u64 nav = input_last_nav();
        if (nav && now_ms() - nav < 1500) {
            const char* t;
            if (g_ctrlLeftCpu == 0 && g_ctrlRightCpu != 0) t = tr("Links: Spieler 1. Der Computer ist Spieler 2.", "Left: player 1. The computer is player 2.");
            else if (g_ctrlRightCpu == 0 && g_ctrlLeftCpu != 0) t = tr("Rechts: Spieler 2. Der Computer ist Spieler 1.", "Right: player 2. The computer is player 1.");
            else if (g_ctrlLeftCpu == 0 && g_ctrlRightCpu == 0) t = tr("Beide Seiten mit Controller.", "Both sides with a controller.");
            else t = tr("Mitte: keine Seite gewählt.", "Center: no side chosen.");
            speak(t, true);
            g_lastMenuSpeech.set(t);
        }
    }
    if (g_batch.n && now_ms() - g_batchLast > 150) {
        flush_batch();
        if (orderSeen) order_intro();
    } else if (orderSeen) order_intro();
}

void gfx_pause_opened() {
    if (!g_pauseText.n || !S.readTexts) return;
    Str o; o.init(); o.add(tr("Pause. ", "Pause. ")); o.add(g_pauseText.c());
    speak_game(o.c(), true);
    g_lastMenuSpeech.set(o.c());
    prev_focus_set(g_pauseFirst.n ? g_pauseFirst.c() : 0);
    if (S.verbose) plog("lesen", "[Pause] %s", o.c());
    o.free_();
}
int gfx_ctrl_side() {
    if (g_ctrlLeftCpu == 0 && g_ctrlRightCpu != 0) return 0;
    if (g_ctrlRightCpu == 0 && g_ctrlLeftCpu != 0) return 1;
    return -1;
}

void gfx_read_screen() {
    if (!g_screen.n) { speak(tr("Keine Texte gespeichert.", "No texts stored."), true); return; }
    Str o; o.init();
    for (int i = 0; i < g_screen.n && i < 40; i++) say_add(o, g_screen[i].text);
    speak_game(o.c(), true);
    o.free_();
}
void gfx_repeat() {
    if (g_lastMenuSpeech.n) speak_game(g_lastMenuSpeech.c(), true);
    else speak(tr("Noch nichts angesagt.", "Nothing announced yet."), true);
}
void gfx_keybar() {
    if (g_keybar.n) speak_game(g_keybar.c(), true);
    else speak(tr("Keine Tastenleiste bekannt.", "No key bar known."), true);
}
void gfx_mark() {
    plog("texte", "---- Markierung ----");
    plog("schnittstelle", "---- Markierung ----");
}
