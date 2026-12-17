// Eingabe: Tastatur per Abfrage (funktioniert auch mit JAWS), XInput selbst geladen.
#include "mod.h"

volatile WORD g_padMask;
volatile bool g_blockGamePad;

static const int KEYS[] = {
    VK_BACK, VK_TAB, VK_RETURN, VK_SHIFT, VK_CONTROL, VK_MENU, VK_ESCAPE, VK_SPACE, VK_PRIOR, VK_NEXT, VK_END, VK_HOME,
    VK_LEFT, VK_UP, VK_RIGHT, VK_DOWN, VK_LWIN, VK_RWIN,
    0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x7B,
    'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z',
};
static const int NKEYS = sizeof(KEYS) / sizeof(KEYS[0]);
static u8 g_cur[256], g_prev[256];
static WORD g_pad, g_padPrev;
static float g_lx, g_ly, g_rawLx;
static volatile WORD g_srvPad; static volatile int g_srvLx, g_srvLy, g_srvSlots; static volatile u64 g_srvAt;
static u64 g_lastNav;
void input_server_pad(WORD buttons, int lx, int ly, int slots) { g_srvPad = buttons; g_srvLx = lx; g_srvLy = ly; g_srvSlots = slots; g_srvAt = now_ms(); }
u64 input_last_nav() { return g_lastNav; }
static int g_lastDir;
int input_last_dir() { return g_lastDir; }
static bool g_padConn;
static u64 g_lastPadLog;

void input_init() {
    memset(g_cur, 0, sizeof(g_cur)); memset(g_prev, 0, sizeof(g_prev));
}

static float axis(short v) {
    float f = v / 32767.0f;
    if (f > 1) f = 1;
    if (f < -1) f = -1;
    if (fabsf_(f) < 0.3f) f = 0;
    return f;
}

void input_update() {
    memcpy(g_prev, g_cur, sizeof(g_cur));
    for (int i = 0; i < NKEYS; i++) g_cur[KEYS[i]] = (GetAsyncKeyState(KEYS[i]) & 0x8000) ? 1 : 0;
    g_padPrev = g_pad;
    WORD b = 0; bool conn = false; float lx = 0, ly = 0, rlx = 0;
    for (DWORD i = 0; i < 4; i++) {
        XINPUT_STATE st; memset(&st, 0, sizeof(st));
        if (real_xinput_get_state(i, &st) == 0) {
            if (!conn || (lx == 0 && ly == 0)) { lx = axis(st.Gamepad.sThumbLX); ly = axis(st.Gamepad.sThumbLY); }
            float r = st.Gamepad.sThumbLX / 32767.0f;
            if (st.Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_LEFT) r = -1;
            if (st.Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_RIGHT) r = 1;
            if (fabsf_(r) > fabsf_(rlx)) rlx = r;
            conn = true;
            b |= st.Gamepad.wButtons;
        }
    }
    // Controller-Zustand des Sprachservers (ausserhalb des Spielprozesses, unbeeinflusst von Steam Input)
    if (g_srvAt && now_ms() - g_srvAt < 3000 && g_srvSlots) {
        b |= g_srvPad;
        if (lx == 0 && ly == 0) { lx = axis((short)g_srvLx); ly = axis((short)g_srvLy); }
        conn = true;
    }
    if (conn != g_padConn) {
        u64 t = now_ms();
        if (t - g_lastPadLog > 2000) { logf("Controller %s.", conn ? "verbunden" : "nicht gefunden"); g_lastPadLog = t; }
        if (conn) for (DWORD i = 0; i < 4; i++) { XINPUT_STATE s2; memset(&s2, 0, sizeof(s2)); if (real_xinput_get_state(i, &s2) == 0) logf("XInput-Platz %u verbunden.", (unsigned)(i + 1)); }
    }
    g_pad = b; g_padConn = conn; g_lx = lx; g_ly = ly; g_rawLx = rlx;
    // eigene Menue-Eingaben (fuer die Zuordnung neuer Texte zur Navigation)
    WORD navBits = PB_UP | PB_DOWN | PB_LEFT | PB_RIGHT | PB_A | PB_B | PB_START | PB_LB | PB_RB | PB_X | PB_Y;
    bool nav = (b & ~g_padPrev & navBits) != 0;
    static bool stickWas;
    bool stick = fabsf_(lx) > 0.5f || fabsf_(ly) > 0.5f;
    if (stick && !stickWas) nav = true;
    stickWas = stick;
    static const int NAVK[] = {VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, VK_RETURN, VK_ESCAPE, VK_BACK, VK_SPACE, VK_TAB};
    for (int i = 0; i < 9; i++) if (g_cur[NAVK[i]] && !g_prev[NAVK[i]]) nav = true;
    for (int c = 'A'; c <= 'Z'; c++) if (g_cur[c] && !g_prev[c]) nav = true;
    if (nav) g_lastNav = now_ms();
    // Richtung der letzten Navigation: -1 hoch/links, +1 runter/rechts, 0 sonst (Bestaetigen, Zurueck)
    if (nav) {
        WORD np = b & ~g_padPrev;
        int d = 0;
        if (np & (PB_UP | PB_LEFT)) d = -1; else if (np & (PB_DOWN | PB_RIGHT)) d = 1;
        if ((g_cur[VK_UP] && !g_prev[VK_UP]) || (g_cur[VK_LEFT] && !g_prev[VK_LEFT])) d = -1;
        if ((g_cur[VK_DOWN] && !g_prev[VK_DOWN]) || (g_cur[VK_RIGHT] && !g_prev[VK_RIGHT])) d = 1;
        if (!d && stick) d = (ly > 0.5f || lx < -0.5f) ? -1 : 1;
        g_lastDir = d;
    }
}
bool key_down(int vk) { return g_cur[vk & 0xff] != 0; }
bool key_pressed(int vk) { return g_cur[vk & 0xff] && !g_prev[vk & 0xff]; }
bool key_released(int vk) { return !g_cur[vk & 0xff] && g_prev[vk & 0xff]; }
bool shift_down() { return g_cur[VK_SHIFT] != 0; }
bool ctrl_down() { return g_cur[VK_CONTROL] != 0; }
bool alt_down() { return g_cur[VK_MENU] != 0; }
WORD pad_buttons() { return g_pad; }
WORD pad_pressed() { return g_pad & ~g_padPrev; }
WORD pad_released() { return ~g_pad & g_padPrev; }
float pad_ly() { return g_ly; }
float pad_lx() { return g_lx; }
bool pad_connected() { return g_padConn; }

void input_wait_release() {
    // warten, bis keine Taste und kein Knopf mehr gedrueckt ist (hoechstens 3 s)
    u64 t0 = now_ms();
    while (now_ms() - t0 < 3000) {
        input_update();
        bool any = g_pad != 0 || fabsf_(g_lx) > 0 || fabsf_(g_ly) > 0;
        for (int i = 0; i < NKEYS && !any; i++) if (g_cur[KEYS[i]]) any = true;
        if (!any) break;
        MSG m;
        while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) {
            if ((m.message >= WM_KEYFIRST && m.message <= WM_KEYLAST) || (m.message >= WM_MOUSEFIRST && m.message <= WM_MOUSELAST) || m.message == WM_INPUT) continue;
            if (m.message == WM_QUIT) { PostMessageW(0, WM_QUIT, m.wParam, 0); return; }
            TranslateMessage(&m); DispatchMessageW(&m);
        }
        Sleep(15);
    }
    input_update();
    g_prev[0] = 0;
    memcpy(g_prev, g_cur, sizeof(g_cur));
    g_padPrev = g_pad;
}
