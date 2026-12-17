// Spiel: Sprache, Tasten F2-F5/F12, Verteilung an die Module.
#include "mod.h"

static int g_lang = -1;          // stabile Spielsprache (LANG_DE/LANG_EN), -1 unbekannt
static int g_langIdx = -1;       // Sprachnummer des Spiels
static int g_candIdx = -2;
static u64 g_candSince;
static u64 g_startMs;
static int g_lastIdxSaved = -1;

static const char* const LANG_NAMES[] = {"ja_JP", "en_US", "zh_CN", "zh_TW", "ko_KR", "fr_FR", "it_IT", "de_DE", "es_ES", "es_MX", "pt_BR", "pt_PT", "ru_RU"};

int game_lang_raw() { return g_lang; }

static int idx_to_lang(int idx) { return idx == 7 ? LANG_DE : LANG_EN; }

void game_init() {
    g_startMs = now_ms();
    battle_init();
}

static void lang_tick() {
    int idx = game_lang_index();
    u64 t = now_ms();
    if (idx != g_candIdx) { g_candIdx = idx; g_candSince = t; return; }
    if (idx < 0 || idx == g_langIdx || t - g_candSince < 1200) return;
    int old = g_lang;
    g_langIdx = idx;
    g_lang = idx_to_lang(idx);
    logf("Spielsprache: %s (Nummer %d) -> Mod %s", LANG_NAMES[idx], idx, g_lang == LANG_DE ? "Deutsch" : "Englisch");
    if (old >= 0 && old != g_lang && t - g_startMs > 15000 && S.modLang == 0) {
        speak(g_lang == LANG_DE ? "Spielsprache Deutsch, der Mod spricht jetzt Deutsch." : "Game language English, the mod now speaks English.", true);
    }
    if (idx != g_lastIdxSaved) g_lastIdxSaved = idx;
}

void game_tick() {
    static u64 firstTick; static bool said;
    if (!firstTick) firstTick = now_ms();
    if (!said && now_ms() - firstTick > 2500) { said = true; char b[64]; fmt(b, sizeof(b), "%s %s", MOD_NAME, MOD_VERSION); speak(b, false); }
    lang_tick();
    gfx_tick();
    battle_tick();
}

void game_on_shutdown() {}

void game_read_screen() { gfx_read_screen(); }
void game_repeat_menu() { gfx_repeat(); }
void game_status() {
    Str o; o.init();
    if (battle_status(o)) { speak(o.c(), true); o.free_(); return; }
    o.addf("%s %s. ", MOD_NAME, MOD_VERSION);
    if (g_langIdx >= 0) o.addf(tr("Spielsprache %s.", "Game language %s."), LANG_NAMES[g_langIdx]);
    speak(o.c(), true);
    o.free_();
}
void game_keyhelp() {
    if (!shift_down()) { gfx_keybar(); return; }
    speak(tr("Mod-Tasten: F2 liest alle Texte des Bildschirms, F3 wiederholt die letzte Menüansage, F4 Tastenleiste des Spiels, Umschalt F4 diese Hilfe, F5 Status, im Kampf Seite und Abstand des Gegners, "
             "F7 schneller, Umschalt F7 langsamer, F9 letzte Ansage wiederholen, F10 oder Strg Sprache stoppen, F11 Mod-Menü, F12 Markierung im Protokoll. "
             "Controller: Ansicht und R3 zusammen öffnen das Mod-Menü, R3 wiederholt die letzte Ansage, L3 Kampfstatus.",
             "Mod keys: F2 reads all texts of the screen, F3 repeats the last menu announcement, F4 the game key bar, Shift F4 this help, F5 status, "
             "F7 faster, Shift F7 slower, F9 repeat the last announcement, F10 or Ctrl stop speech, F11 mod menu, F12 marker in the log. "
             "Controller: View and R3 together open the mod menu, R3 repeats the last announcement, L3 fight status."), true);
}
void game_mark(bool full) {
    static int n;
    n++;
    logf("==== Markierung %d%s ====", n, full ? " (Strg)" : "");
    gfx_mark();
    battle_mark();
    log_flush();
    play(SND_MARK);
    char b[64]; fmt(b, sizeof(b), tr("Markierung %d", "Marker %d"), n);
    speak(b, true);
}
