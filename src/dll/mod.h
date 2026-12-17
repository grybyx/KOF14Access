// KOFXIVAccess - gemeinsame Deklarationen
#pragma once
#include "rt.h"

#define MOD_NAME "KOFXIVAccess"
#define MOD_VERSION "0.1.3"
#define MENU_VERSION 2
#define CONTROLS_VERSION 1

typedef uintptr_t uptr;

// ------------------------------------------------------------ Pfade und Protokoll
extern WCHAR g_gameDir[520];   // Spielordner mit abschliessendem Backslash
extern WCHAR g_modDir[520];    // Datenordner des Mods mit Backslash
extern WCHAR g_binDir[520];    // Programmordner des Mods (KOFXIVAccess\) mit Backslash
extern HMODULE g_self;
extern uptr g_exeBase;
extern bool g_isGame;          // nur im Spielprozess aktiv
extern bool g_knownExe;        // kofxiv.exe 1.26 (PE-Zeitstempel 0x5C34D378)

void paths_init();
void log_init();
void logf(const char* f, ...);
void plog(const char* proto, const char* f, ...);   // Protokolle/<proto>_<Datum>.txt
void plog_raw(const char* proto, const char* text);
void log_flush();

// ------------------------------------------------------------ Einstellungen
struct Settings {
    int modLang;          // 0 automatisch, 1 Deutsch, 2 Englisch
    int rate;             // -10..10
    int volume;           // 0..100
    int duckSpeech;       // 0/1
    int duckTones;        // 0/1
    int duckLevel;        // 10..90 Prozent
    int readTexts;        // Menues, Beschreibungen, Meldungen vorlesen
    int readDescNames;    // zur Beschreibung den Namen des Eintrags ansagen
    int readSubtitles;    // Untertitel von Filmen und Gespraechen vor dem Kampf
    int readWinQuotes;    // Siegersprueche
    int menuTones;        // Toene im Mod-Menue vorspielen
    int toneVolume;       // 0..100
    int navTone;          // leiser Klick, wenn das Spiel den Cursor bewegt
    // Kampf
    int locator;          // Gegner-Peilton
    int sideSwitch;       // 0 aus, 1 Glocken, 2 Glocken und Sprache
    int crouchTone;       // Ton, wenn der Gegner duckt
    int startTone;        // Ton bei Kampfbeginn
    int energyInfo;       // Ansagen: wenig Energie, Gegner geschwaecht, K. o.
    int mySide;           // 0 automatisch, 1 Spieler 1, 2 Spieler 2
    int padL3Status;      // L3: Kampfstatus
    // Controller
    int padMenuButton;    // 0 aus, 1 Ansicht + R3, 2 Ansicht lange halten
    int padR3Repeat;      // R3: Wiederholen
    int ctrlStops;        // Strg stoppt Sprache
    int verbose;          // ausfuehrliches Protokoll
    int menuEveryStart;   // Mod-Menue bei jedem Start
    int firstStartDone;
    int menuVersion;
    int controlsVersion;
    int output;           // 0 SAPI (32 Bit), 1 OneCore (Prism), 2 Screenreader (Prism)
    char voiceDe[160];
    char voiceEn[160];
    char voiceDeOC[160];
    char voiceEnOC[160];
};
extern Settings S;
void settings_defaults(Settings* s);
void settings_load();
void settings_save();

// ------------------------------------------------------------ Sprache
enum { LANG_EN = 0, LANG_DE = 1 };
int game_lang();      // Sprache des Spiels (stabil), Standard: Windows-Sprache
int mod_lang();       // effektive Sprache der Mod-Texte
const char* tr(const char* de, const char* en);
const char* lang_code(int l);

void speech_start();
void speech_stop_server();
void speak(const char* text, bool interrupt = true, int lang = -1);
void speak_game(const char* text, bool interrupt);   // Spieltext in Spielsprache
void speech_silence();
bool speech_busy();
void speech_repeat();
void speech_apply_settings();
void tone(float freq, int ms, float pan, float vol, int wave = 0, float endFreq = 0, int delayMs = 0);
const char* speech_last();
int speech_voice_count(int lang);
const char* speech_voice_name(int lang, int idx);
void speech_reload_voices();
void speech_poll();   // Rueckmeldungen des Servers verarbeiten (Takt)

// Toene an einer Stelle
enum Sample { SND_CLICK = 0, SND_MENU_EDGE, SND_TOGGLE_ON, SND_TOGGLE_OFF, SND_MARK, SND_NAV, SND_POPUP,
              SND_LOCATOR, SND_SIDE, SND_CROUCH, SND_START, SND_LOW, SND_COUNT };
void play(Sample s, float pan = 0);
void play_ex(Sample s, float pan, float pitch, float vol);
void speech_restart();
const char* output_name(int o);
int speech_output_running();
bool speech_output_mismatch();
const char* sample_name(Sample s);
const char* sample_desc(Sample s);

// Ducking (Core Audio, eigene Sitzung)
void duck_init();
void duck_set(bool speaking);
void duck_pulse(int ms);
void duck_restore_all();

// ------------------------------------------------------------ Eingabe
enum PadBtn { PB_UP = 0x1, PB_DOWN = 0x2, PB_LEFT = 0x4, PB_RIGHT = 0x8, PB_START = 0x10, PB_BACK = 0x20, PB_L3 = 0x40, PB_R3 = 0x80,
              PB_LB = 0x100, PB_RB = 0x200, PB_A = 0x1000, PB_B = 0x2000, PB_X = 0x4000, PB_Y = 0x8000 };
void input_init();
void input_update();               // einmal je Takt
bool key_down(int vk);
bool key_pressed(int vk);          // Flanke seit letztem Takt
bool key_released(int vk);
bool shift_down();
bool ctrl_down();
bool alt_down();
WORD pad_buttons();                // physisch (aller Controller zusammen)
WORD pad_pressed();                // Flanken
WORD pad_released();
float pad_ly();
float pad_lx();
bool pad_connected();
DWORD real_xinput_get_state(DWORD idx, XINPUT_STATE* st);
void input_server_pad(WORD buttons, int lx, int ly, int slots);   // Rueckmeldung "P" des Sprachservers
extern volatile WORD g_padMask;      // vor dem Spiel verborgene Tasten (XInput-Bits)
extern volatile bool g_blockGamePad; // alle Tasten verbergen (Mod-Menue)
extern volatile u64 g_unblockAt;     // Ende der Sperre nach dem Mod-Menue (Tastatur-Ereignisse)
void input_wait_release();
u64 input_last_nav();
int input_last_dir();               // -1 hoch/links, +1 runter/rechts, 0 sonst              // Zeit der letzten eigenen Menue-Eingabe (Richtung, A, B, Start)

// ------------------------------------------------------------ Mod-Menue
void modmenu_run(bool firstStart);   // modal, blockiert den aufrufenden Thread
bool modmenu_open();
void open_url(const char* url);

// ------------------------------------------------------------ Spiel
void game_init();
void game_tick();          // Takt
void game_on_shutdown();
void game_read_screen();   // F2
void game_repeat_menu();   // F3
void game_status();        // F5
void game_keyhelp();       // F4
void game_mark(bool full); // F12 / Strg+F12
int game_lang_raw();       // -1 unbekannt, sonst LANG_DE/LANG_EN
int game_lang_index();     // Sprachnummer des Spiels (0 ja, 1 en, 7 de …), -1 unbekannt
bool game_online();        // Online-Modus erkannt: Mod-Menue gesperrt

// Kampf (battle.cpp)
void battle_init();
void battle_tick();
void battle_mark();
bool battle_status(Str& o);   // F5/L3 im Kampf
bool battle_active();         // Kampf laeuft (nicht Pause, nicht Einlauf)
bool battle_paused();

// Scaleform (gfx.cpp)
void gfx_init();           // Hooks setzen (im ersten Takt)
void gfx_tick();
void gfx_read_screen();
void gfx_repeat();
void gfx_mark();
void gfx_keybar();          // Tastenleiste des Spiels (F4)
bool gfx_ready();
const char* gfx_lookup(const char* key);   // Text des Spiels zu einem Schluessel (0 = unbekannt)
void gfx_pause_opened();    // Pausenmenue im Kampf geoeffnet (aus battle.cpp)
int gfx_ctrl_side();        // Controller-Auswahl: 0 links (Spieler 1), 1 rechts (Spieler 2), -1 unbekannt

// Speicher sicher lesen
bool rd(void* dst, uptr src, size_t n);
u32 rdd(uptr a);
u64 rdq(uptr a);
u16 rdw(uptr a);
u8 rdb(uptr a);
float rdf(uptr a);
bool readable(uptr a, size_t n);

// Modul-Hilfen
bool pe_section(uptr base, const char* name, uptr* start, size_t* size);
uptr find_vtable(uptr base, const char* mangled);   // Vtable ueber MSVC-RTTI, 0 = nicht gefunden
uptr find_vtable_at(uptr base, const char* mangled, u32 offset);   // nur die Vtable mit diesem Basis-Versatz
void* vtable_patch(uptr vt, int slot, void* repl);   // liefert den alten Eintrag

// ------------------------------------------------------------ Kern
extern HWND g_gameWnd;
extern DWORD g_mainThread;
extern volatile bool g_shutdown;
void core_tick();
void core_shutdown(const char* why);
