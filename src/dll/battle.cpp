// Kampf (Stufe 2): Gegner-Peilton, Seitenwechsel-Glocken, Ducken, Kampfbeginn, Pause, Status.
// Positionen ueber die Trefferflaechen-Sammlung des Spiels (wie kofbox von WydD, MIT):
//   HitRectCollectionInstance -> Basis; Liste je Spieler p und Gruppe g bei Basis + p*120 + g*8,
//   Eintraege von [Liste+8] bis [Liste+16], Schritt 0x1F8; Gruppe 0 = Koerperbox (schiebt den anderen).
//   [eintrag+0x20] = Besitzer (ActorChara). Position = f[+0x90] + f[+0x114], Hoehe = f[+0x94] + f[+0x118], gespiegelt bei +0x18C.
// Energie wie das HUD des Spiels: int16 [ActorChara+0x456], Maximum dword [[ActorChara+0x338]+0x20]
//   (Getter Vtable +0xD50 und +0xD80; +0xD58 = Energie * 1000 / Maximum). Weitere Leisten (int16): +0x45E, +0x466, +0x46E, +0x476, +0x47A, +0x486.
// Diagnose (ausfuehrliches Protokoll "kampf"): Ereignisse der Kampf-Listener und Ansage-Klassen ueber Vtable-Stubs.
//   ReadyGO ruft die Listener-Slots 3 (Bild 0), 4 (Bild 88) und 5 (Bild 166, "Go") auf.
#include "mod.h"
#include <initializer_list>
typedef int16_t i16;

static uptr g_hitColl;          // Adresse der statischen Variable HitRectCollectionInstance
static uptr g_vtChara;          // Vtable ActorChara (Pruefung der Besitzer)
static bool g_ok;

static uptr find_pattern(const u8* pat, int len, int skipFrom, int skipTo) {
    uptr ts; size_t tn;
    if (!pe_section(g_exeBase, ".text", &ts, &tn)) return 0;
    uptr found = 0;
    for (uptr p = ts; p + len <= ts + tn; p++) {
        const u8* c = (const u8*)p;
        if (c[0] != pat[0]) continue;
        bool ok = true;
        for (int i = 1; i < len; i++) { if (i >= skipFrom && i < skipTo) continue; if (c[i] != pat[i]) { ok = false; break; } }
        if (!ok) continue;
        if (found) return 0;   // nicht eindeutig
        found = p;
    }
    return found;
}

// ================================================================ Ereignis-Stubs (Diagnose und Kampfbeginn)
struct EvRec { volatile u32 seq; u32 id; uptr self, a1, a2; };
static const int RING = 8192;
static EvRec g_ring[RING];
static volatile LONG g_ringW;
static u32 g_ringR;
extern "C" void kofx_ev_rec(u32 id, uptr self, uptr a1, uptr a2) {
    LONG i = InterlockedIncrement(&g_ringW) - 1;
    EvRec& r = g_ring[i & (RING - 1)];
    r.id = id; r.self = self; r.a1 = a1; r.a2 = a2;
    __atomic_store_n(&r.seq, (u32)i + 1, __ATOMIC_RELEASE);
}

static u8* g_stubMem;
static int g_stubUsed;
static void* make_stub(u32 id, void* orig) {
    if (!g_stubMem) {
        g_stubMem = (u8*)VirtualAlloc(0, 0x10000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (!g_stubMem) return 0;
    }
    if (g_stubUsed + 128 > 0x10000) return 0;
    u8* s = g_stubMem + g_stubUsed; int n = 0;
    auto B = [&](std::initializer_list<int> l) { for (int b : l) s[n++] = (u8)b; };
    B({0x51, 0x52, 0x41, 0x50, 0x41, 0x51});                 // push rcx, rdx, r8, r9
    B({0x48, 0x83, 0xEC, 0x68});                             // sub rsp, 0x68
    B({0xF3, 0x0F, 0x7F, 0x44, 0x24, 0x20});                 // movdqu [rsp+20], xmm0
    B({0xF3, 0x0F, 0x7F, 0x4C, 0x24, 0x30});                 // xmm1
    B({0xF3, 0x0F, 0x7F, 0x54, 0x24, 0x40});                 // xmm2
    B({0xF3, 0x0F, 0x7F, 0x5C, 0x24, 0x50});                 // xmm3
    B({0x4D, 0x89, 0xC1, 0x49, 0x89, 0xD0, 0x48, 0x89, 0xCA}); // r9=r8, r8=rdx, rdx=rcx
    s[n++] = 0xB9; memcpy(s + n, &id, 4); n += 4;            // mov ecx, id
    s[n++] = 0x48; s[n++] = 0xB8; u64 f = (u64)(uptr)&kofx_ev_rec; memcpy(s + n, &f, 8); n += 8;   // mov rax, rec
    B({0xFF, 0xD0});                                         // call rax
    B({0xF3, 0x0F, 0x6F, 0x44, 0x24, 0x20});
    B({0xF3, 0x0F, 0x6F, 0x4C, 0x24, 0x30});
    B({0xF3, 0x0F, 0x6F, 0x54, 0x24, 0x40});
    B({0xF3, 0x0F, 0x6F, 0x5C, 0x24, 0x50});
    B({0x48, 0x83, 0xC4, 0x68});                             // add rsp, 0x68
    B({0x41, 0x59, 0x41, 0x58, 0x5A, 0x59});                 // pop r9, r8, rdx, rcx
    B({0xFF, 0x25, 0, 0, 0, 0});                             // jmp [rip+0]
    u64 o = (u64)(uptr)orig; memcpy(s + n, &o, 8); n += 8;
    g_stubUsed += (n + 15) & ~15;
    FlushInstructionCache(GetCurrentProcess(), s, n);
    return s;
}

// Gruppen: 0 Listener BattleStageSound, 1 Listener BattleHud, 2.. Ansage-Klassen
static const char* const EV_CLASS[] = {
    ".?AVBattleStageSound@@", ".?AVBattleHud@@",
    ".?AVBattleCallAnimationReadyGO@@", ".?AVBattleCallAnimationKO@@", ".?AVBattleCallAnimationDoubleKO@@",
    ".?AVBattleCallAnimationDraw@@", ".?AVBattleCallAnimationPerfect@@", ".?AVBattleCallAnimationPlayerWin@@",
    ".?AVBattleCallAnimationTimeUp@@", ".?AVBattleCallAnimationYouWin@@", ".?AVBattleCallAnimationYouLose@@",
    ".?AVBattleCallAnimationComplete@@", 0};
static const char* const EV_SHORT[] = {"Sound", "Hud", "ReadyGO", "KO", "DoubleKO", "Draw", "Perfect", "PlayerWin", "TimeUp", "YouWin", "YouLose", "Complete"};
enum { G_SOUND = 0, G_HUD, G_READYGO, G_KO, G_DKO, G_DRAW, G_PERFECT, G_PWIN, G_TIMEUP, G_YOUWIN, G_YOULOSE, G_COMPLETE, G_N };
struct SlotStat { u64 last; u32 secCount; u32 total; bool active; u64 activeSince; u32 activeCalls; };
static SlotStat g_slot[G_N][32];
static u64 g_groupLast[G_N], g_groupActiveSince[G_N];
static bool g_groupActive[G_N];
static u64 g_readyGoEnded;
static u64 g_evRound, g_evGo;     // Listener-Slot 3 (ReadyGO Bild 0) und 5 (Bild 166, "Go")
static bool g_goSeen;             // "Go" kam schon einmal: dann nicht mehr nach Bewegung starten
static u64 g_evSecStart;

static void hooks_init() {
    uptr ts; size_t tn; pe_section(g_exeBase, ".text", &ts, &tn);
    Str o; o.init();
    for (int g = 0; EV_CLASS[g]; g++) {
        uptr vt = find_vtable_at(g_exeBase, EV_CLASS[g], 0);
        if (!vt) { o.addf(" %s fehlt", EV_SHORT[g]); continue; }
        int maxSlots = g <= G_HUD ? 20 : 24, n = 0;
        for (int s = 0; s < maxSlots; s++) {
            uptr f = (uptr)rdq(vt + 8 * s);
            if (f < ts || f >= ts + tn) break;
            void* st = make_stub((u32)(g << 8 | s), (void*)f);
            if (!st) break;
            vtable_patch(vt, s, st);
            n++;
        }
        o.addf(" %s:%d", EV_SHORT[g], n);
    }
    logf("Kampf-Ereignisse (Vtable-Stubs):%s", o.c());
    o.free_();
}

// ================================================================ Einrichtung
void battle_init() {
    static const u8 getRect[] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x0F, 0x10, 0x41, 0x04, 0x48, 0x8B, 0xF9, 0x48,
                                 0x8B, 0xDA, 0x48, 0x8B, 0x49, 0x20, 0x0F, 0x11, 0x02, 0x83, 0xB9, 0x8C, 0x01, 0x00};
    static const u8 attackCheck[] = {0x40, 0x53, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x48, 0x48,
                                     0xC7, 0x44, 0x24, 0x30, 0xFE, 0xFF, 0xFF, 0xFF, 0x33, 0xC9, 0x33, 0xC0, 0x33, 0xFF, 0x48, 0x89, 0xBC, 0x24,
                                     0x98, 0x00, 0x00, 0x00, 0x48, 0x8D, 0, 0, 0, 0, 0, 0x90, 0xFF, 0xC1, 0x89, 0x8C, 0x24, 0x90, 0x00, 0x00};
    uptr gr = find_pattern(getRect, sizeof(getRect), -1, -1);
    uptr pa = find_pattern(attackCheck, sizeof(attackCheck), 42, 47);
    if (pa) g_hitColl = pa + 90 + (uptr)(i64)(i32)rdd(pa + 85);
    g_vtChara = find_vtable_at(g_exeBase, ".?AVActorChara@@", 0);
    g_ok = gr && g_hitColl;
    logf("Kampf: GetRealHitRect %p, HitRectCollection %p, ActorChara-Vtable %p -> %s", (void*)(gr ? gr - g_exeBase : 0),
         (void*)(g_hitColl ? g_hitColl - g_exeBase : 0), (void*)(g_vtChara ? g_vtChara - g_exeBase : 0), g_ok ? "bereit" : "nicht gefunden");
    if (g_ok && g_knownExe) hooks_init();
}

// ================================================================ Lesen
struct Body { bool box; uptr owner; float px, py, h; int facing; int hp, hpMax; i16 g[7]; };
static void class_name(uptr obj, char* out, int cap);
static bool owner_ok(uptr o) {
    if (!o || !readable(o, 0x500)) return false;
    uptr vt = (uptr)rdq(o);
    static uptr okVt;
    if (vt == g_vtChara || (okVt && vt == okVt)) return true;
    char n[128]; class_name(o, n, sizeof(n));
    if (str_find(n, "ActorChara")) { okVt = vt; logf("Kampf: Kaempfer-Vtable %p (%s)", (void*)(vt - g_exeBase), n); return true; }
    return false;
}
static void read_owner(uptr o, Body& b) {
    float f[2], g[2];
    rd(f, o + 0x90, 8); rd(g, o + 0x114, 8);
    b.px = f[0] + g[0]; b.py = f[1] + g[1]; b.facing = (int)rdd(o + 0x18c);
    b.hp = (i16)rdw(o + 0x456);
    uptr st = (uptr)rdq(o + 0x338);
    b.hpMax = st ? (int)rdd(st + 0x20) : 0;
    static const int GO[7] = {0x45e, 0x466, 0x46e, 0x476, 0x47a, 0x486, 0x4c4};
    for (int i = 0; i < 7; i++) b.g[i] = (i16)rdw(o + GO[i]);
}
static float energy(const Body& b) {
    if (b.hpMax <= 0 || b.hpMax > 100000) return 1.0f;
    return clampf((float)b.hp / (float)b.hpMax, 0, 1);
}
static Body read_body(int p) {
    Body b; memset(&b, 0, sizeof(b));
    uptr base = (uptr)rdq(g_hitColl);
    if (!base) return b;
    uptr list = (uptr)rdq(base + p * 120);
    if (!list) return b;
    uptr e = (uptr)rdq(list + 8), last = (uptr)rdq(list + 16);
    if (!e || e >= last || last - e > 0x1F8 * 64) return b;
    uptr owner = (uptr)rdq(e + 0x20);
    if (!owner_ok(owner)) return b;
    float r[4]; if (!rd(r, e + 4, 16)) return b;
    b.box = true; b.owner = owner; b.h = r[3];
    read_owner(owner, b);
    return b;
}

static void fl(char* out, int cap, float v) {
    int neg = v < 0; if (neg) v = -v;
    int ip = (int)v, f = (int)((v - ip) * 10 + 0.5f); if (f >= 10) { ip++; f = 0; }
    fmt(out, cap, "%s%d.%d", neg ? "-" : "", ip, f);
}
static void class_name(uptr obj, char* out, int cap) {
    out[0] = 0;
    uptr vt = (uptr)rdq(obj); uptr col = (uptr)rdq(vt - 8);
    if (rdd(col) != 1) return;
    uptr td = g_exeBase + rdd(col + 12);
    char b[128]; if (!rd(b, td + 16, sizeof(b))) return; b[127] = 0;
    fmt(out, cap, "%s", b);
}
static size_t readable_len(uptr a, size_t max) {
    MEMORY_BASIC_INFORMATION mi;
    if (!VirtualQuery((void*)a, &mi, sizeof(mi)) || mi.State != MEM_COMMIT) return 0;
    if (mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) return 0;
    uptr end = (uptr)mi.BaseAddress + mi.RegionSize;
    size_t n = end - a;
    return n < max ? n : max;
}

// ================================================================ Zustand
enum FState { F_NONE = 0, F_INTRO, F_FIGHT };
static FState g_state;
static uptr g_own[2];
static u64 g_boxSeen, g_boxGoneSince, g_introAt, g_fightAt;
static float g_startX[2], g_startDist = 25;
static Body g_b[2];
static bool g_bodyOk;
// Pause = Speicher beider Kaempfer steht still
static u32 g_hash;
static u64 g_frozenSince, g_lastStart;
static bool g_paused;
// Peilton, Seiten, Ducken
static u64 g_nextPulse;
static int g_side, g_sideCand; static u64 g_sideCandSince, g_lastSwitch;
static float g_standH; static bool g_crouch; static u64 g_crouchCandSince; static int g_crouchCand;
static int g_me;   // 0 = Spieler 1, 1 = Spieler 2
static bool g_lowSaid[2], g_koSaid;

bool battle_active() { return g_state == F_FIGHT && !g_paused; }
bool battle_paused() { return g_state != F_NONE && g_paused; }

static int my_side() {
    if (S.mySide == 1) return 0;
    if (S.mySide == 2) return 1;
    int s = gfx_ctrl_side();
    return s == 1 ? 1 : 0;
}

static u32 fnv(const u8* p, size_t n, u32 h) { for (size_t i = 0; i < n; i++) { h ^= p[i]; h *= 16777619u; } return h; }

// ================================================================ Ereignisse auswerten
static void ev_tick(u64 t) {
    u32 w = (u32)g_ringW;
    if (w - g_ringR > RING) g_ringR = w - RING;
    static u32 secCnt[G_N][32];
    while (g_ringR != w) {
        EvRec& r = g_ring[g_ringR & (RING - 1)];
        u32 seq = __atomic_load_n(&r.seq, __ATOMIC_ACQUIRE);
        if (seq != g_ringR + 1) break;   // noch nicht fertig geschrieben
        g_ringR++;
        int g = (int)(r.id >> 8), s = (int)(r.id & 0xff);
        if (g >= G_N || s >= 32) continue;
        SlotStat& st = g_slot[g][s];
        bool wasIdle = !st.active;
        if (wasIdle) { st.active = true; st.activeSince = t; st.activeCalls = 0; }
        st.last = t; st.total++; st.activeCalls++; secCnt[g][s]++;
        if (!g_groupActive[g]) { g_groupActive[g] = true; g_groupActiveSince[g] = t; }
        g_groupLast[g] = t;
        if (g <= G_HUD && s == 3) g_evRound = t;
        if (g <= G_HUD && s == 5) { g_evGo = t; g_goSeen = true; }
        if (S.verbose) {
            if (g <= G_HUD) {
                if (secCnt[g][s] <= 6) plog("kampf", "Ereignis %s %d: rcx %llx rdx %llx r8 %llx", EV_SHORT[g], s, (unsigned long long)r.self, (unsigned long long)r.a1, (unsigned long long)r.a2);
            } else if (wasIdle) {
                plog("kampf", "Ansage %s Slot %d an (Objekt %llx, %llx %llx)", EV_SHORT[g], s, (unsigned long long)r.self, (unsigned long long)r.a1, (unsigned long long)r.a2);
            }
        }
    }
    // Ruhe erkennen
    for (int g = 0; g < G_N; g++) {
        for (int s = 0; s < 32; s++) {
            SlotStat& st = g_slot[g][s];
            if (st.active && t - st.last > 700) {
                st.active = false;
                if (S.verbose && g > G_HUD) plog("kampf", "Ansage %s Slot %d aus nach %d Aufrufen in %d ms", EV_SHORT[g], s, st.activeCalls, (int)(st.last - st.activeSince));
            }
        }
        if (g_groupActive[g] && t - g_groupLast[g] > 400) {
            g_groupActive[g] = false;
            if (g == G_READYGO && g_groupLast[g] - g_groupActiveSince[g] < 8000) g_readyGoEnded = t;
        }
    }
    if (t - g_evSecStart >= 1000) {
        if (S.verbose) {
            Str o; o.init(); int n = 0;
            for (int g = 0; g <= G_HUD; g++) for (int s = 0; s < 32; s++) if (secCnt[g][s] > 6) { o.addf(" %s%d:%u", EV_SHORT[g], s, secCnt[g][s]); n++; }
            if (n) plog("kampf", "Ereignisse je Sekunde:%s", o.c());
            o.free_();
        }
        memset(secCnt, 0, sizeof(secCnt));
        g_evSecStart = t;
    }
}

// ================================================================ Toene
static float opp_pan(float dx) { return clampf(dx / 30.0f, -1, 1); }

static void locator_tick(u64 t, const Body& me, const Body& op) {
    if (!S.locator) return;
    float dx = op.px - me.px, ad = fabsf_(dx);
    if (t < g_nextPulse) return;
    float rel = ad / (g_startDist > 1 ? g_startDist : 25);
    int iv = (int)(60 + 300 * rel); if (iv > 1000) iv = 1000;
    g_nextPulse = t + iv;
    float k = (260.0f + 420.0f * energy(op)) / 680.0f;   // Tonhoehe nach Energie des Gegners (680 Hz = voll)
    if (op.py > 2.0f) k *= 1.5f;          // Gegner in der Luft
    play_ex(SND_LOCATOR, opp_pan(dx), k, 1.0f);
}

static void side_tick(u64 t, const Body& me, const Body& op) {
    // Seite nach der Blickrichtung der eigenen Figur (wie das Spiel sie umdreht): kein Hin und Her,
    // wenn sich die Figuren bei Treffern, Rutschen oder Spruengen nur kurz ueberlappen.
    (void)op;
    int s = me.facing ? -1 : 1;
    if (!g_side) { g_side = s; return; }
    if (s == g_side) { g_sideCand = 0; return; }
    if (s != g_sideCand) { g_sideCand = s; g_sideCandSince = t; return; }
    if (t - g_sideCandSince < 150 || t - g_lastSwitch < 450) return;
    g_side = s; g_sideCand = 0; g_lastSwitch = t;
    if (S.verbose) plog("kampf", "Seitenwechsel: Gegner jetzt %s", s > 0 ? "rechts" : "links");
    if (S.sideSwitch >= 1) play(SND_SIDE, s > 0 ? 0.95f : -0.95f);
    if (S.sideSwitch >= 2) speak(s > 0 ? tr("Gegner rechts", "Opponent right") : tr("Gegner links", "Opponent left"), false);
}

static void crouch_tick(u64 t, const Body& me, const Body& op) {
    if (!op.box || op.h <= 0) return;
    bool ground = op.py < 0.5f;
    if (ground && op.h > g_standH) g_standH = op.h;
    if (g_standH <= 0) return;
    float r = op.h / g_standH;
    int c = (!ground) ? 0 : (r < 0.78f ? 1 : (r > 0.88f ? 0 : (g_crouch ? 1 : 0)));
    if (c == (g_crouch ? 1 : 0)) { g_crouchCand = -1; return; }
    if (c != g_crouchCand) { g_crouchCand = c; g_crouchCandSince = t; return; }
    if (t - g_crouchCandSince < 60) return;
    g_crouch = c == 1; g_crouchCand = -1;
    if (g_crouch && S.crouchTone) play(SND_CROUCH, opp_pan(op.px - me.px));
    if (S.verbose) { char a[24], b[24]; fl(a, 24, op.h); fl(b, 24, g_standH); plog("kampf", "Gegner %s (Box %s von %s)", g_crouch ? "duckt" : "steht", a, b); }
}

// Energie: wenig Energie, Gegner geschwaecht, K. o.
static void energy_tick(u64 t, const Body& me, const Body& op) {
    if (me.hpMax <= 0 || op.hpMax <= 0) return;
    float em = energy(me), eo = energy(op);
    if (!g_koSaid && (me.hp <= 0 || op.hp <= 0)) {
        g_koSaid = true;
        if (S.energyInfo) {
            const char* m = (me.hp <= 0 && op.hp <= 0) ? tr("Doppel-K. o.", "Double K.O.") : (op.hp <= 0 ? tr("Gegner K. o.", "Opponent K.O.") : tr("Du bist K. o.", "You are K.O."));
            speak(m, false);
        }
        if (S.verbose) plog("kampf", "== K. o.: P1 %d/%d, P2 %d/%d", g_b[0].hp, g_b[0].hpMax, g_b[1].hp, g_b[1].hpMax);
        return;
    }
    if (g_koSaid) return;
    if (!g_lowSaid[0] && em > 0 && em < 0.25f) {
        g_lowSaid[0] = true;
        if (S.energyInfo) { play(SND_LOW); speak(tr("Wenig Energie", "Low energy"), false); }
    }
    if (!g_lowSaid[1] && eo > 0 && eo < 0.25f) {
        g_lowSaid[1] = true;
        if (S.energyInfo) speak(tr("Gegner geschwächt", "Opponent weakened"), false);
    }
}

// ================================================================ Takt
static void reset_round() {
    g_side = 0; g_sideCand = 0; g_standH = 0; g_crouch = false; g_crouchCand = -1; g_nextPulse = 0;
}
static void enter_intro(u64 t) {
    g_state = F_INTRO; g_introAt = t; g_paused = false; g_frozenSince = 0;
    reset_round();
    g_me = my_side();
    g_startX[0] = g_b[0].px; g_startX[1] = g_b[1].px;
    float d = fabsf_(g_b[1].px - g_b[0].px);
    g_startDist = (d > 8 && d < 80) ? d : 25;
    if (S.verbose) {
        char c0[128], c1[128], sd[24]; class_name(g_own[0], c0, sizeof(c0)); class_name(g_own[1], c1, sizeof(c1)); fl(sd, 24, g_startDist);
        plog("kampf", "== Kaempfer da: P1 %p (%s), P2 %p (%s), Startabstand %s, eigene Seite P%d", (void*)g_own[0], c0, (void*)g_own[1], c1, sd, g_me + 1);
    }
    g_lowSaid[0] = g_lowSaid[1] = false; g_koSaid = false;
}
static void enter_fight(u64 t, const char* why) {
    g_state = F_FIGHT; g_fightAt = t;
    if (S.verbose) plog("kampf", "== Kampfbeginn (%s)", why);
    if (S.startTone) play(SND_START);
}

static u64 g_lastLog;
static Body g_lastLogB[2];

void battle_tick() {
    if (!g_ok) return;
    u64 t = now_ms();
    ev_tick(t);
    if ((pad_pressed() & PB_START) || key_pressed(VK_ESCAPE)) g_lastStart = t;

    Body b0 = read_body(0), b1 = read_body(1);
    bool boxes = b0.box && b1.box;
    if (boxes) {
        bool newOwners = b0.owner != g_own[0] || b1.owner != g_own[1];
        g_own[0] = b0.owner; g_own[1] = b1.owner;
        g_b[0] = b0; g_b[1] = b1; g_bodyOk = true;
        g_boxSeen = t; g_boxGoneSince = 0;
        if (g_state == F_NONE || newOwners) enter_intro(t);
    } else {
        if (!g_boxGoneSince) g_boxGoneSince = t;
        // kurz ohne Koerperbox (Wurf, Super): Besitzer weiter lesen
        if (g_own[0] && g_own[1] && owner_ok(g_own[0]) && owner_ok(g_own[1]) && t - g_boxGoneSince < 4000) {
            read_owner(g_own[0], g_b[0]); read_owner(g_own[1], g_b[1]);
            g_b[0].box = g_b[1].box = false;
        } else if (g_state != F_NONE) {
            if (S.verbose) plog("kampf", "== Kaempfer weg");
            g_state = F_NONE; g_own[0] = g_own[1] = 0; g_paused = false;
            return;
        }
    }
    if (g_state == F_NONE) return;

    // Pause: Speicher beider Kaempfer unveraendert
    {
        static u8 buf[0x2000];
        u32 h = 2166136261u;
        for (int p = 0; p < 2; p++) if (rd(buf, g_own[p], sizeof(buf))) h = fnv(buf, sizeof(buf), h);
        if (h != g_hash) {
            g_hash = h; g_frozenSince = 0;
            if (g_paused) { g_paused = false; if (S.verbose) plog("kampf", "Pause vorbei"); }
        } else {
            if (!g_frozenSince) g_frozenSince = t;
            u64 fz = t - g_frozenSince;
            bool startRecent = g_lastStart && t - g_lastStart < 2500;
            if (!g_paused && fz >= 250 && (startRecent || fz >= 1500)) {
                g_paused = true;
                if (S.verbose) plog("kampf", "Pause erkannt (%s)", startRecent ? "Start gedrueckt" : "Stillstand");
                if (startRecent) gfx_pause_opened();
            }
        }
    }

    // Neue Runde bzw. naechster Teamkaempfer: beide stehen wieder an den Startpositionen (die Kaempfer-Objekte bleiben dieselben)
    {
        static bool wasAtStart;
        bool atStart = g_state != F_NONE && fabsf_(g_b[0].px - g_startX[0]) < 1.0f && fabsf_(g_b[1].px - g_startX[1]) < 1.0f && g_b[0].py < 0.5f && g_b[1].py < 0.5f;
        if (atStart && !wasAtStart && g_state == F_FIGHT && t - g_fightAt > 3000) {
            float sx0 = g_startX[0], sx1 = g_startX[1];
            if (S.verbose) plog("kampf", "== Beide an den Startpositionen: neue Runde");
            enter_intro(t);
            g_startX[0] = sx0; g_startX[1] = sx1;
        }
        wasAtStart = atStart;
    }
    // Rundenbeginn laut Spiel (ReadyGO startet)
    {
        static u64 handled;
        if (g_evRound && g_evRound != handled) {
            handled = g_evRound;
            if (g_state == F_FIGHT) { if (S.verbose) plog("kampf", "== Rundenbeginn laut Spiel"); enter_intro(t); }
        }
    }
    const Body& me = g_b[g_me];
    const Body& op = g_b[1 - g_me];
    if (g_state == F_INTRO && !g_paused) {
        bool moved = fabsf_(g_b[0].px - g_startX[0]) > 0.8f || fabsf_(g_b[1].px - g_startX[1]) > 0.8f || g_b[0].py > 0.5f || g_b[1].py > 0.5f;
        if (g_evGo && g_evGo + 1000 >= g_introAt && t - g_evGo < 3000) enter_fight(t, "Go");
        else if (moved && !g_goSeen) enter_fight(t, "Bewegung");
        else if (t - g_introAt > (g_goSeen ? 15000 : 12000)) enter_fight(t, "Zeit");
    }
    if (g_state == F_FIGHT && !g_paused) {
        locator_tick(t, me, op);
        side_tick(t, me, op);
        crouch_tick(t, me, op);
    }
    if (g_state == F_FIGHT) energy_tick(t, me, op);

    // Protokoll: Energie und weitere Leisten bei Aenderung
    if (S.verbose) {
        static int lastHp[2] = {-99999, -99999}; static i16 lastG[2][7]; static u64 lastGLog;
        for (int p = 0; p < 2; p++) {
            bool ch = g_b[p].hp != lastHp[p] || (t - lastGLog > 500 && memcmp(lastG[p], g_b[p].g, sizeof(lastG[p])) != 0);
            if (!ch) continue;
            const i16* v = g_b[p].g;
            plog("kampf", "P%d Energie %d/%d | 45e %d 466 %d 46e %d 476 %d 47a %d 486 %d 4c4 %d", p + 1, g_b[p].hp, g_b[p].hpMax, v[0], v[1], v[2], v[3], v[4], v[5], v[6]);
            lastHp[p] = g_b[p].hp; memcpy(lastG[p], v, sizeof(lastG[p])); lastGLog = t;
        }
    }
    // Protokoll der Positionen
    if (S.verbose && t - g_lastLog >= 200) {
        bool moved = false;
        for (int p = 0; p < 2; p++) { float dx = g_b[p].px - g_lastLogB[p].px, dy = g_b[p].py - g_lastLogB[p].py; if (dx * dx + dy * dy > 4 || g_b[p].h != g_lastLogB[p].h) moved = true; }
        if (moved) {
            char a[6][24];
            fl(a[0], 24, g_b[0].px); fl(a[1], 24, g_b[0].py); fl(a[2], 24, g_b[0].h);
            fl(a[3], 24, g_b[1].px); fl(a[4], 24, g_b[1].py); fl(a[5], 24, g_b[1].h);
            plog("kampf", "P1 x %s y %s Blick %d Box %s | P2 x %s y %s Blick %d Box %s%s", a[0], a[1], g_b[0].facing, g_b[0].box ? a[2] : "-",
                 a[3], a[4], g_b[1].facing, g_b[1].box ? a[5] : "-", g_paused ? " (Pause)" : "");
            g_lastLogB[0] = g_b[0]; g_lastLogB[1] = g_b[1];
        }
        g_lastLog = t;
    }
}

// ================================================================ Status (F5, L3)
bool battle_status(Str& o) {
    if (g_state == F_NONE) return false;
    const Body& me = g_b[g_me];
    const Body& op = g_b[1 - g_me];
    float dx = op.px - me.px, ad = fabsf_(dx);
    const char* dist = ad < g_startDist * 0.6f ? tr("nah", "close") : (ad < g_startDist * 1.4f ? tr("mittel", "medium") : tr("weit", "far"));
    bool right = g_side ? g_side > 0 : dx >= 0;
    o.add(right ? tr("Gegner rechts, ", "Opponent right, ") : tr("Gegner links, ", "Opponent left, "));
    o.add(dist); o.add(". ");
    if (me.hpMax > 0 && op.hpMax > 0)
        o.addf(tr("Deine Energie %d Prozent, Gegner %d Prozent. ", "Your energy %d percent, opponent %d percent. "), (int)(energy(me) * 100 + 0.5f), (int)(energy(op) * 100 + 0.5f));
    if (op.py > 2.0f) o.add(tr("Gegner in der Luft. ", "Opponent in the air. "));
    else if (g_crouch) o.add(tr("Gegner duckt. ", "Opponent crouching. "));
    if (g_paused) o.add(tr("Pause. ", "Paused. "));
    else if (g_state == F_INTRO) o.add(tr("Kampf beginnt gleich. ", "Fight about to start. "));
    o.addf(tr("Du bist Spieler %d. ", "You are player %d. "), g_me + 1);
    if (S.verbose) { char a[24]; fl(a, 24, ad); o.addf(tr("Abstand %s Einheiten.", "Distance %s units."), a); }
    return true;
}

void battle_mark() {
    if (!g_ok) return;
    plog("kampf", "---- Markierung (Kampf %s%s) ----", g_state == F_FIGHT ? "ja" : (g_state == F_INTRO ? "Einlauf" : "nein"), g_paused ? ", Pause" : "");
}
