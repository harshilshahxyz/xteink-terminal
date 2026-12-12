/**
 * XTeInk X4 Pro Terminal
 *
 * Port of maddiedreese/xteink-terminal to the Xteink X4 Pro (ESP32-S3).
 *
 * Open http://x4pro.local/ (or the device IP) in a browser:
 *   - Notes: type and it streams to the reader. Saved on the device.
 *   - Tasks: a to-do list kept on the device, shown as a checklist.
 *   - Ask:   Claude answers onto the screen (browser-side call, your own key).
 * The original tmux bridge still works via POST /frame.
 *
 * Reader extras: status bar with date, time and battery; the hardware RTC keeps
 * time while off; power off from the page or by holding the power button.
 *
 * Buttons:
 *   Power  short: switch Notes / Tasks     hold 1.5 s: power off (press to wake)
 *   Right  short: full refresh (clears ghosting)
 *   Left   short: next text size           hold 1 s: show connection info
 *
 * Touch (GT911):
 *   Tap a task to check it off; tap timer buttons; swipe left/right to switch
 *   Notes / Tasks / Timer; swipe up/down to scroll long text; Home key: menu,
 *   hold Home: frontlight on/off. Tab bar along the bottom for all of it.
 *   Draw: write or sketch with a capacitive stylus (or a finger); the ink shows
 *   up as you go, and the drawing is kept on the reader.
 */

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <Adafruit_GFX.h>
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSans12pt7b.h>
#include <Fonts/FreeSans18pt7b.h>
#include <Fonts/FreeSans24pt7b.h>
#include <Fonts/FreeSerif9pt7b.h>
#include <Fonts/FreeSerif12pt7b.h>
#include <Fonts/FreeSerif18pt7b.h>
#include <Fonts/FreeSerif24pt7b.h>
#include "fonts/JetBrainsMono9pt7b.h"
#include "fonts/JetBrainsMono12pt7b.h"
#include "fonts/JetBrainsMono18pt7b.h"
#include "fonts/JetBrainsMono24pt7b.h"
#include "fonts/JetBrainsMonoDigits72pt.h"  // 0-9 and ":" only, for the timer
#include "fonts/jbm_woff2.h"
#include <Fonts/FreeSansBold24pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>  // Titles on the saved notes
#include <Fonts/FreeSansOblique9pt7b.h>  // Captions: translations
#include <Fonts/FreeSansOblique12pt7b.h>
#include <Fonts/FreeSansOblique18pt7b.h>
#include <Fonts/FreeSansOblique24pt7b.h>
#include <Fonts/FreeSerifItalic9pt7b.h>
#include <Fonts/FreeSerifItalic12pt7b.h>
#include <Fonts/FreeSerifItalic18pt7b.h>
#include <Fonts/FreeSerifItalic24pt7b.h>
#include <time.h>
#include <sys/time.h>
#include <esp_sntp.h>
#include <esp_sleep.h>
#include <driver/gpio.h>
#include <atomic>
#include <math.h>
#if __has_include(<BLEDevice.h>)  // the ESP32 core's BLE library (absent in the host test)
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLE2902.h>
#define HAVE_BLE 1
#else
#define HAVE_BLE 0
#endif
#include <BoardConfig.h>
#include <EInkDisplay.h>
#include <XteinkDetect.h>
#include <BatteryMonitor.h>
#include <Rtc.h>
#include <PowerManager.h>
#include <InputManager.h>
#include <FrontlightManager.h>

#include "index_html.h"

// ============================================================================
// CONFIGURATION
// ============================================================================

const char* AP_NAME = "X4-Terminal-Setup";
const char* HOSTNAME = "x4pro";  // http://x4pro.local
const int HTTP_PORT = 80;

// X4 Pro buttons, all active-low (FreeInk X4 Pro profile, confirmed on hardware).
// Left (GPIO0) is also the boot strap: holding it while powering on enters
// the ESP32-S3 download mode.
#define BTN_LEFT 0
#define BTN_RIGHT 7
#define BTN_POWER 3

const unsigned long POWER_HOLD_MS = 1500;
const unsigned long INFO_HOLD_MS = 1000;
const uint8_t LOW_BATTERY_OFF_PCT = 3;

// NVS strings top out around 4000 bytes; stay under it.
const size_t MAX_SAVED_BYTES = 3800;
const uint8_t MAX_TODOS = 40;

// ============================================================================
// DISPLAY
// ============================================================================

// Pins passed here are ignored: the SDK reads them from the active board profile.
EInkDisplay display(-1, -1, -1, -1, -1, -1);

const int16_t W = 800;
const int16_t H = 480;

// Draw into a 1-bit canvas, then copy it into the display framebuffer.
// Same layout: 100 bytes per row, MSB = leftmost pixel, 1 = white.
// GFXcanvas1 plus a getter for the text color (accents are drawn in it).
class Canvas : public GFXcanvas1 {
 public:
    using GFXcanvas1::GFXcanvas1;
    uint16_t getTextColor() const { return textcolor; }
};
Canvas canvas(W, H);
const uint32_t FRAME_BYTES = (uint32_t)W / 8 * H;  // 48000

// Screen-sized buffers beyond the canvas go to PSRAM: there's 8 MB of it.
uint8_t* bigBuffer(size_t n) {
#ifdef BOARD_HAS_PSRAM
    if (void* p = ps_malloc(n)) return (uint8_t*)p;
#endif
    return (uint8_t*)malloc(n);
}

// ============================================================================
// TYPOGRAPHY
// ============================================================================

enum FontFamily : uint8_t { SANS = 0, SERIF = 1, MONO = 2 };
const char* const FAMILY_NAMES[] = {"sans", "serif", "mono"};
const char* const SIZE_NAMES[] = {"s", "m", "l", "xl", "huge"};
const uint8_t SIZE_COUNT = 5;

const GFXfont* const FONTS[3][4] = {
    {&FreeSans9pt7b, &FreeSans12pt7b, &FreeSans18pt7b, &FreeSans24pt7b},
    {&FreeSerif9pt7b, &FreeSerif12pt7b, &FreeSerif18pt7b, &FreeSerif24pt7b},
    {&JetBrainsMono9pt7b, &JetBrainsMono12pt7b, &JetBrainsMono18pt7b, &JetBrainsMono24pt7b},
};

struct Style {
    uint8_t family = SANS;
    uint8_t size = 1;  // 0..4, "m" by default
    bool center = false;
    bool invert = false;
    bool statusBar = true;
    bool nav = true;  // touch buttons along the bottom of the reader
    bool quick = true;  // small changes refresh only the part of the screen that changed
} style;

const GFXfont* styleFont() { return FONTS[style.family][min<int>(style.size, 3)]; }
// Italic of the current family (Mono uses Sans), for translations in Captions.
const GFXfont* const ITALICS[2][4] = {
    {&FreeSansOblique9pt7b, &FreeSansOblique12pt7b, &FreeSansOblique18pt7b, &FreeSansOblique24pt7b},
    {&FreeSerifItalic9pt7b, &FreeSerifItalic12pt7b, &FreeSerifItalic18pt7b, &FreeSerifItalic24pt7b},
};
const GFXfont* styleItalic() { return ITALICS[style.family == SERIF ? 1 : 0][min<int>(style.size, 3)]; }
uint8_t styleScale() { return style.size >= 4 ? 2 : 1; }  // "huge" = 24pt x2

const int16_t MARGIN_X = 28;
const int16_t MARGIN_Y = 22;
const int16_t BAR_H = 36;

// ============================================================================
// STATE
// ============================================================================

WebServer server(HTTP_PORT);
Preferences prefs;
Rtc rtc;
BatteryMonitor* battery = nullptr;

// New modes go at the end: the saved mode is stored as its number.
enum Mode : uint8_t { WAITING, NOTES, TODO, ANSWER, TERMINAL, TIMER, MENU, TOUCHTEST, LIGHT, NOTELIST, SKETCH, MENUEDIT };
const char* const MODE_NAMES[] = {"waiting", "notes", "todo", "answer", "terminal", "timer", "menu", "touchtest", "light", "notelist", "sketch", "menuedit"};
Mode mode = WAITING;
Mode modeBeforeMenu = NOTES;

// Touch. Taps are matched against regions recorded while drawing the frame
// that is on screen, so a tap always acts on what the user sees.
InputManager input;
bool touchPresent = false;
struct TouchCfg {
    bool flipX = false;  // the X4 Pro's digitizer orientation is set by a one-tap calibration
    bool flipY = false;
    bool wake = false;   // keep the touch controller powered while off, so a tap wakes the reader
} touchCfg;
volatile unsigned long touchIgnoreUntil = 0;

// The touch controller is read on its own task (see TOUCH), which queues what
// it saw here; the main loop takes the events off in order. One writer, one
// reader, so the two indexes are all the locking it needs.
enum TouchEvKind : uint8_t { EV_DOWN, EV_TAP, EV_SWIPE, EV_HOME, EV_HOME_LONG, EV_FRAME };
struct TouchEv {
    uint8_t kind;
    uint8_t count;     // EV_FRAME: contacts on the glass (up to 4 are listed)
    uint16_t contact;  // EV_DOWN / EV_TAP / EV_SWIPE: which touch, so a tap can be matched to its touch-down
    uint32_t at;       // millis() when it was read
    float x[4], y[4];  // normalized panel coordinates; EV_SWIPE: [0] start, [1] end
};
// Taps and swipes older than this are dropped rather than acted on late (the
// loop can be held up for a while, e.g. reconnecting to Wi-Fi). Pen frames are
// always used: ink that catches up is better than ink that's lost.
const uint32_t TOUCH_STALE_MS = 2000;
const uint8_t TOUCH_RING = 128;
TouchEv touchRing[TOUCH_RING];
std::atomic<uint8_t> touchHead{0}, touchTail{0};
std::atomic<bool> penMode{false};  // Draw is up: send every contact frame, not taps and swipes
uint16_t actedContact = 0;         // main loop: the touch that already acted on touch-down
volatile uint32_t touchDropped = 0;  // events lost because the queue was full
uint8_t touchTestPhase = 0;  // 0: tap the target, 1: free tapping to check
const uint8_t TOUCH_DOTS = 12;
int16_t dotX[TOUCH_DOTS], dotY[TOUCH_DOTS];
uint8_t dotCount = 0;
const int16_t TARGET_X = 100, TARGET_Y = 150;

enum HitKind : uint8_t {
    HIT_TODO, HIT_TIMER_TOGGLE, HIT_TIMER_ADD, HIT_TIMER_CANCEL, HIT_TIMER_PRESET, HIT_TIMER_AGAIN, HIT_MENU,
    HIT_NAV, HIT_SCROLL, HIT_TEST_DONE,
    HIT_LIGHT_TOGGLE, HIT_LIGHT_DOWN, HIT_LIGHT_UP, HIT_LIGHT_BAR, HIT_WARM_DOWN, HIT_WARM_UP, HIT_WARM_BAR,
    HIT_NOTE_SAVE, HIT_NOTE_NEW, HIT_NOTE_OPEN, HIT_NOTE_LIST,
    HIT_PEN_TOOL, HIT_PEN_UNDO, HIT_PEN_CLEAR,
    HIT_MENU_EDIT, HIT_EDIT_TAB, HIT_EDIT_MENU, HIT_EDIT_DONE
};
struct Hit {
    int16_t x, y, w, h;
    uint8_t kind;
    uint16_t arg;
};
const uint8_t MAX_HITS = 48;
Hit hits[MAX_HITS];
uint8_t hitCount = 0;

void addHit(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t kind, uint16_t arg = 0) {
    if (hitCount < MAX_HITS) hits[hitCount++] = {x, y, w, h, kind, arg};
}

// Everything the tab bar and the menu can hold. The numbers are bit positions
// in the saved layout, so new items go at the end.
enum MenuItem : uint8_t { MI_NOTES, MI_TASKS, MI_TIMER, MI_LIGHT, MI_SIZE, MI_REFRESH, MI_INFO, MI_TOUCH, MI_OFF, MI_DRAW, MI_COUNT };
const char* const MENU_LABELS[] = {"Notes", "Tasks", "Timer", "Light", "Text size", "Full refresh", "Address", "Touch test", "Turn off", "Draw"};
const char* const MENU_KEYS[] = {"notes", "tasks", "timer", "light", "size", "refresh", "address", "touchtest", "off", "draw"};
// The order they're shown in, views first.
const uint8_t MENU_ORDER[MI_COUNT] = {MI_NOTES, MI_TASKS, MI_TIMER, MI_DRAW, MI_LIGHT, MI_SIZE, MI_REFRESH, MI_INFO, MI_TOUCH, MI_OFF};
bool isView(uint8_t item) { return item == MI_NOTES || item == MI_TASKS || item == MI_TIMER || item == MI_DRAW; }
// What's where, chosen by the user (Menu > Edit on the reader, or the page):
// views on the tab bar, and anything on the menu. Menu itself is always a tab.
const uint16_t TABS_DEFAULT = 1 << MI_NOTES | 1 << MI_TASKS | 1 << MI_TIMER | 1 << MI_DRAW;
const uint16_t MENU_DEFAULT = 1 << MI_LIGHT | 1 << MI_SIZE | 1 << MI_REFRESH | 1 << MI_INFO | 1 << MI_TOUCH | 1 << MI_OFF;
uint16_t tabBits = TABS_DEFAULT;
uint16_t menuBits = MENU_DEFAULT;
const char* const SIZE_LABELS[] = {"S", "M", "L", "XL", "Huge"};
const int16_t NAV_H = 58;
int lastNavTimerMin = -1;
const uint16_t TIMER_PRESETS[] = {5, 15, 25, 50};

// Scrolling: lines hidden below the visible window (0 = follow the end).
uint8_t scrollBack = 0;
uint8_t lastTotalLines = 0, lastPageLines = 0;
uint8_t todoFirst = 0, todoShownEnd = 0, todoTotal = 0;

// Frontlight: warm/cool LEDs (GPIO8 cool, GPIO9 warm) through the SDK.
FrontlightManager frontlight;
struct Light {
    bool on = false;
    uint8_t brightness = 30;  // 1..100, perceptual
    uint8_t warmth = 50;      // 0 = cool, 100 = warm
} light;

// Sub-screens of the menu: closing them goes back to where you were.
bool isMenuScreen(Mode m) { return m == MENU || m == TOUCHTEST || m == LIGHT || m == MENUEDIT; }

// Draw: a stylus (or a finger) leaves ink on the page. The drawing is its own
// 1-bit layer, the size of the screen (1 = ink), composed over the page when
// it is drawn, and kept in /sketch.bin.
uint8_t* sketchBits = nullptr;
bool sketchLoaded = false;
bool sketchStale = false;          // changed since it was last written to storage
unsigned long sketchChangedAt = 0;
uint32_t sketchRev = 0;            // bumped when the drawing changes, for the page
enum PenTool : uint8_t { TOOL_PEN, TOOL_ERASER };
uint8_t penTool = TOOL_PEN;
const int16_t PEN_R = 2;           // pen: about 5 px wide
const int16_t ERASER_R = 14;
// Undo: copies of the drawing taken before each stroke and before Clear.
const uint8_t UNDO_DEPTH = 8;
uint8_t* undoBuf[UNDO_DEPTH] = {};
uint8_t undoCount = 0, undoNext = 0;
// Contacts on the glass, followed from one controller frame to the next. One of
// them is the pen; the others (a resting hand, a second finger) leave no ink.
struct PenTrack {
    int16_t x, y;
    bool pen;
};
PenTrack penTracks[4];
uint8_t penTrackCount = 0;
const int16_t PEN_MATCH_PX = 90;   // farthest a contact moves between two frames and is still the same one

// Bumped on changes made on the reader itself, so the page can catch up.
uint32_t deviceRev = 0;
uint32_t todosRev = 0;

String notes;   // persisted

// Saved notes. `notes` is the one being written, kept in NVS as before. Save
// puts a copy in the reader's file storage: /n<id>.txt for each note, with
// /notes.json listing them, newest first. A saved note that is open keeps
// saving to its file as it changes, so you can come back and carry on.
const uint8_t MAX_NOTES = 32;
const uint8_t TILES_PER_PAGE = 8;
struct NoteInfo {
    uint16_t id = 0;
    uint32_t updated = 0;  // epoch seconds; 0 if the clock wasn't set
    uint16_t chars = 0;
    String title;          // the note's first line
    String preview;        // the start of the rest, on one line
};
NoteInfo library[MAX_NOTES];
uint8_t libraryCount = 0;
bool libraryReady = false;   // file storage mounted
uint16_t currentNote = 0;    // id of the saved note being written; 0 = not saved yet
uint16_t nextNoteId = 1;
bool noteFileStale = false;  // the saved copy is behind `notes`
uint32_t noteRev = 0;        // bumped when the note being written is swapped for another
uint8_t listFirst = 0;       // first tile shown on the saved-notes screen
String answer;  // transient text (Ask Claude, Python output); not persisted
bool answerMono = false;  // render the transient text in monospace (Python)
bool answerCaptions = false;  // render it as live captions ("> " lines are translations)

// Countdown timer. Runs on the reader, so it keeps going without a browser.
struct Timer {
    bool active = false;
    bool running = false;
    bool finished = false;
    uint32_t totalMs = 0;
    uint32_t endMs = 0;        // millis() when it hits zero (while running)
    uint32_t remainingMs = 0;  // frozen value (while paused)
    String label;
} timer;
Mode modeBeforeTimer = NOTES;
int lastTimerSecond = -1;

struct Todo {
    String text;
    bool done = false;
};
Todo todos[MAX_TODOS];
uint8_t todoCount = 0;
String todosJson = "[]";  // canonical copy, persisted

// TERMINAL mode content (tmux bridge): fixed grid, built-in 6x8 font at 2x.
const uint8_t TERM_SCALE = 2;
const uint8_t TERM_CW = 6 * TERM_SCALE, TERM_CH = 8 * TERM_SCALE;
const uint8_t TERM_COLS = (W - 16) / TERM_CW;  // 65
const uint8_t TERM_ROWS = (H - 24) / TERM_CH;  // 28
String termRows[TERM_ROWS];
uint8_t termRowCount = 0;
int16_t termCursorX = -1, termCursorY = -1;

bool dirty = true;
bool fullRefreshNeeded = true;
bool displayReady = false;
bool sleepingRender = false;  // render the "off" footer instead of the clock
const char* sleepNote = nullptr;
uint16_t fastCount = 0;
unsigned long lastFrameAt = 0;
const uint16_t FULL_REFRESH_EVERY = 40;  // fast refreshes before a ghost-clearing full one
// Switching to another view (a tab tap, a swipe, the menu) uses a fast refresh
// so the reader answers a touch right away. A full refresh takes several times
// longer and flashes. Swapping whole screens ghosts more than editing one, so
// every few switches one of them is a full refresh.
const uint8_t FULL_REFRESH_EVERY_VIEWS = 6;
uint8_t viewChangesSinceFull = 0;
// What the panel is showing now, so a redraw can find the rows that changed.
// A small change is sent as a window: the UC8279 then scans only those rows,
// which is several times quicker than refreshing the whole panel.
uint8_t* shownFrame = nullptr;
bool shownValid = false;
unsigned long asyncSince = 0;  // a whole-panel refresh is running (for the timing log)
bool asyncWasFull = false;
uint32_t windowRefreshes = 0;
bool inkDirty = false;  // Draw: new ink since the last refresh

unsigned long notesChangedAt = 0;
bool notesUnsaved = false;
bool powerOffRequested = false;
unsigned long powerOffAt = 0;

// Time: system clock holds UTC; the offset comes from the browser.
int16_t tzOffsetMin = 0;
bool clock24 = false;
volatile bool ntpJustSynced = false;
int lastDrawnMinute = -1;

struct BatteryState {
    bool known = false;
    uint8_t pct = 0;
    bool charging = false;
    unsigned long readAt = 0;
    uint8_t lowReads = 0;  // consecutive readings at or below the cutoff
} batt;

const unsigned long WIFI_CHECK_INTERVAL = 180000;
unsigned long lastWiFiCheck = 0;

// ============================================================================
// SETTINGS & PERSISTENCE
// ============================================================================

void parseTodos(const String& json);
void goMode(Mode m);
void startTouchTest();
void openLight();
void loadLibrary();
bool saveCurrentNote();
void stopTouchTask();
void handleStatus();
void openNoteList();
void setMode(Mode m);

bool bleEnabled = false;  // Bluetooth text link (Device panel); off by default
volatile bool bleConnected = false;

void loadState() {
    prefs.begin("x4term", true);
    style.family = min<int>(prefs.getUChar("family", SANS), 2);
    style.size = min<int>(prefs.getUChar("size", 1), SIZE_COUNT - 1);
    style.center = prefs.getBool("center", false);
    style.invert = prefs.getBool("invert", false);
    style.statusBar = prefs.getBool("bar", true);
    style.nav = prefs.getBool("nav", true);
    style.quick = prefs.getBool("quick", true);
    tabBits = prefs.getUShort("tabs", TABS_DEFAULT) & TABS_DEFAULT;
    menuBits = prefs.getUShort("menu", MENU_DEFAULT) & ((1 << MI_COUNT) - 1);
    tzOffsetMin = prefs.getShort("tz", 0);
    clock24 = prefs.getBool("clock24", false);
    notes = prefs.getString("notes", "");
    currentNote = (uint16_t)prefs.getShort("cur", 0);
    String tj = prefs.getString("todos", "[]");
    uint8_t savedMode = prefs.getUChar("mode", NOTES);
    touchCfg.flipX = prefs.getBool("tflipx", false);
    touchCfg.flipY = prefs.getBool("tflipy", false);
    touchCfg.wake = prefs.getBool("twake", false);
    bleEnabled = prefs.getBool("ble", false);
    light.on = prefs.getBool("lon", false);
    light.brightness = constrain(prefs.getUChar("lbri", 30), 1, 100);
    light.warmth = min<uint8_t>(prefs.getUChar("lwarm", 50), 100);
    prefs.end();

    loadLibrary();
    parseTodos(tj);
    if (savedMode == TODO) mode = TODO;
    else if (savedMode == SKETCH) mode = SKETCH;  // setup() leaves it if there's no touchscreen
    else if (notes.length() > 0) mode = NOTES;
    else if (todoCount > 0) mode = TODO;
    else mode = WAITING;
}

void saveStyle() {
    prefs.begin("x4term", false);
    prefs.putUChar("family", style.family);
    prefs.putUChar("size", style.size);
    prefs.putBool("center", style.center);
    prefs.putBool("invert", style.invert);
    prefs.putBool("bar", style.statusBar);
    prefs.putBool("nav", style.nav);
    prefs.putBool("quick", style.quick);
    prefs.end();
}

void saveLayout() {
    prefs.begin("x4term", false);
    prefs.putUShort("tabs", tabBits);
    prefs.putUShort("menu", menuBits);
    prefs.end();
}

void saveMode() {
    if (mode != NOTES && mode != TODO && mode != SKETCH) return;
    prefs.begin("x4term", false);
    prefs.putUChar("mode", mode);
    prefs.end();
}

void saveNotes() {
    prefs.begin("x4term", false);
    prefs.putString("notes", notes);
    prefs.end();
    notesUnsaved = false;
}

void saveTodos() {
    prefs.begin("x4term", false);
    prefs.putString("todos", todosJson);
    prefs.end();
}

void saveBle() {
    prefs.begin("x4term", false);
    prefs.putBool("ble", bleEnabled);
    prefs.end();
}

void saveTouch() {
    prefs.begin("x4term", false);
    prefs.putBool("tflipx", touchCfg.flipX);
    prefs.putBool("tflipy", touchCfg.flipY);
    prefs.putBool("twake", touchCfg.wake);
    prefs.end();
}

void saveLight() {
    prefs.begin("x4term", false);
    prefs.putBool("lon", light.on);
    prefs.putUChar("lbri", light.brightness);
    prefs.putUChar("lwarm", light.warmth);
    prefs.end();
}

void applyLight() {
    if (!frontlight.present()) return;
    frontlight.setColorTemperature(light.warmth);
    frontlight.setBrightness(light.on ? light.brightness : 0);
}

// Brightness steps: fine at the dim end for night reading, then tens.
uint8_t brightnessStep(uint8_t b, int dir) {
    if (dir > 0) return b < 5 ? 5 : b < 10 ? 10 : min(100, b / 10 * 10 + 10);
    return b > 10 ? (uint8_t)((b - 1) / 10 * 10) : b > 5 ? 5 : 1;
}

void saveTime() {
    prefs.begin("x4term", false);
    prefs.putShort("tz", tzOffsetMin);
    prefs.putBool("clock24", clock24);
    prefs.end();
}

void requestRedraw(bool full = false) {
    dirty = true;
    if (full) fullRefreshNeeded = true;
}

// Redraw for a change of view: fast, with a full refresh every few changes.
void requestViewRedraw() {
    dirty = true;
    if (++viewChangesSinceFull >= FULL_REFRESH_EVERY_VIEWS) fullRefreshNeeded = true;
}

void styleChanged() {
    saveStyle();
    requestRedraw(true);
}

// ============================================================================
// TIME
// ============================================================================

bool timeValid() { return time(nullptr) > 1700000000; }  // after Nov 2023

bool localNow(struct tm& out) {
    if (!timeValid()) return false;
    time_t t = time(nullptr) + (time_t)tzOffsetMin * 60;
    gmtime_r(&t, &out);
    return true;
}

// Days since 1970-01-01 for a civil date (Howard Hinnant's algorithm).
int64_t daysFromCivil(int y, unsigned m, unsigned d) {
    y -= m <= 2;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = (unsigned)(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return (int64_t)era * 146097 + (int64_t)doe - 719468;
}

void setSystemTime(time_t utc) {
    timeval tv{utc, 0};
    settimeofday(&tv, nullptr);
}

// The RTC holds local wall-clock time.
void writeRtcFromSystem() {
    struct tm lt;
    if (!rtc.present() || !localNow(lt)) return;
    Rtc::DateTime dt;
    dt.year = lt.tm_year + 1900;
    dt.month = lt.tm_mon + 1;
    dt.day = lt.tm_mday;
    dt.hour = lt.tm_hour;
    dt.minute = lt.tm_min;
    dt.second = lt.tm_sec;
    dt.weekday = lt.tm_wday;
    rtc.set(dt);
}

void loadTimeFromRtc() {
    Rtc::DateTime dt;
    if (!rtc.present() || !rtc.now(dt) || dt.year < 2024) return;
    int64_t local = daysFromCivil(dt.year, dt.month, dt.day) * 86400 + dt.hour * 3600 + dt.minute * 60 + dt.second;
    setSystemTime((time_t)(local - (int64_t)tzOffsetMin * 60));
}

void onNtpSync(struct timeval*) { ntpJustSynced = true; }

const char* const DAY_NAMES[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
const char* const MONTH_NAMES[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                   "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

String formatDate(const struct tm& t) {
    char buf[24];
    snprintf(buf, sizeof(buf), "%s, %s %d", DAY_NAMES[t.tm_wday], MONTH_NAMES[t.tm_mon], t.tm_mday);
    return String(buf);
}

String formatTime(const struct tm& t) {
    char buf[12];
    if (clock24) {
        snprintf(buf, sizeof(buf), "%02d:%02d", t.tm_hour, t.tm_min);
    } else {
        int h = t.tm_hour % 12;
        if (h == 0) h = 12;
        snprintf(buf, sizeof(buf), "%d:%02d %s", h, t.tm_min, t.tm_hour < 12 ? "AM" : "PM");
    }
    return String(buf);
}

// ============================================================================
// BATTERY
// ============================================================================

void readBattery(bool force = false) {
    if (!battery) return;
    if (!force && batt.readAt && millis() - batt.readAt < 60000) return;
    BatteryMonitor::Status s = battery->readStatus();
    bool wasKnown = batt.known;
    uint8_t oldPct = batt.pct;
    bool oldChg = batt.charging;
    batt.known = s.percentageKnown;
    batt.pct = min<int>(s.percentage, 100);
    batt.charging = s.chargingKnown && s.charging;
    batt.readAt = millis();
    if (batt.known && !batt.charging && batt.pct <= LOW_BATTERY_OFF_PCT) batt.lowReads++;
    else batt.lowReads = 0;
    if (style.statusBar && (wasKnown != batt.known || oldPct != batt.pct || oldChg != batt.charging)) {
        requestRedraw();
    }
}

// ============================================================================
// TEXT LAYOUT
// ============================================================================

// Accented letters. The fonts are ASCII, so Latin-1 letters (U+00C0-U+00FF,
// plus ¡ and ¿) are kept as one byte each (the code point), measured as their
// base letter and drawn as that letter with the accent drawn on top. One byte
// per letter keeps wrapping simple. Text going back out (GET /text, JSON) is
// converted back to UTF-8 with toUtf8().
enum Mark : uint8_t { MK_NONE, MK_ACUTE, MK_GRAVE, MK_CIRC, MK_TILDE, MK_DIAER, MK_RING, MK_CEDILLA, MK_STROKE, MK_INVERT };

// Letters with no single-letter equivalent are spelled out instead.
const char* latin1Fold(uint8_t cp) {
    switch (cp) {
        case 0xC6: return "AE";
        case 0xD0: return "D";
        case 0xD7: return "x";
        case 0xDE: return "Th";
        case 0xDF: return "ss";
        case 0xE6: return "ae";
        case 0xF0: return "d";
        case 0xF7: return "/";
        case 0xFE: return "th";
        default: return nullptr;
    }
}

// Base ASCII letter and accent for a stored byte >= 0xA0 (0 if unsupported).
char latin1Base(uint8_t c, Mark* mark) {
    static const char BASE[] = "AAAAAA_CEEEEIIII_NOOOOO_OUUUUY__aaaaaa_ceeeeiiii_nooooo_ouuuuy_y";
    static const uint8_t MK[] = {
        MK_GRAVE, MK_ACUTE, MK_CIRC, MK_TILDE, MK_DIAER, MK_RING, MK_NONE, MK_CEDILLA,  // C0-C7
        MK_GRAVE, MK_ACUTE, MK_CIRC, MK_DIAER, MK_GRAVE, MK_ACUTE, MK_CIRC, MK_DIAER,   // C8-CF
        MK_NONE, MK_TILDE, MK_GRAVE, MK_ACUTE, MK_CIRC, MK_TILDE, MK_DIAER, MK_NONE,    // D0-D7
        MK_STROKE, MK_GRAVE, MK_ACUTE, MK_CIRC, MK_DIAER, MK_ACUTE, MK_NONE, MK_DIAER};  // D8-DF (FF: y diaeresis)
    *mark = MK_NONE;
    if (c == 0xA1) { *mark = MK_INVERT; return '!'; }
    if (c == 0xBF) { *mark = MK_INVERT; return '?'; }
    if (c < 0xC0) return 0;
    const char b = BASE[c - 0xC0];
    if (b == '_') return 0;
    *mark = (Mark)MK[(c - 0xC0) & 0x1F];
    return b;
}

String toUtf8(const String& s) {
    String out;
    out.reserve(s.length() + 8);
    for (size_t i = 0; i < s.length(); i++) {
        const uint8_t c = (uint8_t)s[i];
        if (c < 0x80) {
            out += (char)c;
        } else {
            out += (char)(0xC0 | (c >> 6));
            out += (char)(0x80 | (c & 0x3F));
        }
    }
    return out;
}

// `latin1`: keep accented letters (drawn by printText). The terminal view uses
// the built-in font, whose upper half is a different code page, so it folds.
String cleanText(const String& input, bool latin1 = true) {
    String s = input;
    s.replace("\r", "");
    s.replace("\t", "    ");
    // Fonts are ASCII; swap common Unicode punctuation for look-alikes.
    s.replace("\xE2\x80\x98", "'");
    s.replace("\xE2\x80\x99", "'");
    s.replace("\xE2\x80\x9C", "\"");
    s.replace("\xE2\x80\x9D", "\"");
    s.replace("\xE2\x80\x94", "--");
    s.replace("\xE2\x80\x93", "-");
    s.replace("\xE2\x80\xA6", "...");
    s.replace("\xE2\x80\xA2", "*");
    s.replace("\xC2\xB0", " deg");
    // Keep ASCII and supported Latin-1 letters; drop anything else so it
    // doesn't render as garbage.
    String out;
    out.reserve(s.length());
    for (size_t i = 0; i < s.length(); i++) {
        uint8_t c = (uint8_t)s[i];
        if (c == '\n' || (c >= 0x20 && c < 0x7F)) {
            out += (char)c;
            continue;
        }
        // Two-byte UTF-8 for U+0080-U+00FF starts with 0xC2 or 0xC3.
        if ((c == 0xC2 || c == 0xC3) && i + 1 < s.length() && ((uint8_t)s[i + 1] & 0xC0) == 0x80) {
            const uint8_t cp = (uint8_t)(((c & 0x1F) << 6) | ((uint8_t)s[i + 1] & 0x3F));
            i++;
            Mark m;
            if (const char* fold = latin1Fold(cp)) {
                out += fold;
            } else if (char base = latin1Base(cp, &m)) {
                if (latin1) out += (char)cp;
                else if (m != MK_INVERT) out += base;  // ¡ and ¿ just disappear
            }
        }
        // Other non-ASCII bytes (and the rest of longer sequences) are dropped.
    }
    return out;
}

// Width in pixels by summing glyph advances for the current font.
// Unlike getTextBounds this counts trailing spaces, so the caret moves on space.
const GFXfont* measureFont = nullptr;
uint8_t measureScale = 1;

void setFontBoth(const GFXfont* f, uint8_t scale) {
    canvas.setFont(f);
    canvas.setTextSize(scale);
    measureFont = f;
    measureScale = scale;
}

int16_t textWidth(const String& s) {
    int32_t w = 0;
    for (size_t i = 0; i < s.length(); i++) {
        uint8_t c = (uint8_t)s[i];
        if (c >= 0xA0) {
            Mark m;
            c = (uint8_t)latin1Base(c, &m);  // an accented letter is as wide as its base
        }
        if (!measureFont) {
            w += 6;
        } else if (c >= measureFont->first && c <= measureFont->last) {
            w += measureFont->glyph[c - measureFont->first].xAdvance;
        }
    }
    return (int16_t)min<int32_t>(w * measureScale, 32000);
}

// Word-wrap `src` to `maxWidth` pixels with the current font. Writes at most
// `maxLines` lines into `lines`, keeping the newest ones when `keepEnd` (so the
// typing point stays visible) or the first ones otherwise. Returns the count.
// `skipEnd` hides that many lines at the end (scrolling back); `total` gets the
// number of wrapped lines (up to the 80-line buffer).
uint8_t wrapText(const String& src, int16_t maxWidth, String* lines, uint8_t maxLines, bool keepEnd = true,
                 uint8_t skipEnd = 0, uint8_t* total = nullptr) {
    const uint8_t CAP = 80;
    static String buf[CAP];
    uint8_t count = 0;
    auto push = [&](const String& s) {
        if (count < CAP) {
            buf[count++] = s;
        } else {
            for (uint8_t i = 1; i < CAP; i++) buf[i - 1] = buf[i];
            buf[CAP - 1] = s;
        }
    };

    int start = 0;
    while (true) {
        int nl = src.indexOf('\n', start);
        String para = src.substring(start, nl < 0 ? src.length() : nl);
        String line;
        int i = 0;
        while (i < (int)para.length()) {
            int j = i;
            while (j < (int)para.length() && para[j] != ' ') j++;
            while (j < (int)para.length() && para[j] == ' ') j++;
            String word = para.substring(i, j);
            String candidate = line + word;
            String trimmed = candidate;
            trimmed.trim();
            if (textWidth(trimmed) <= maxWidth) {
                line = candidate;
            } else if (line.length() > 0) {
                String done = line;
                done.trim();
                push(done);
                line = "";
                continue;  // retry this word on a fresh line
            } else {
                // A single word wider than the line: break it by character.
                String piece;
                for (size_t k = 0; k < word.length(); k++) {
                    if (piece.length() > 0 && textWidth(piece + word[k]) > maxWidth) {
                        push(piece);
                        piece = "";
                    }
                    piece += word[k];
                }
                line = piece;
            }
            i = j;
        }
        push(line);
        if (nl < 0) break;
        start = nl + 1;
    }

    if (total) *total = count;
    int firstI = keepEnd ? (int)count - (int)maxLines - (int)skipEnd : 0;
    uint8_t first = (uint8_t)max(0, firstI);
    uint8_t n = min<int>(count - first, maxLines);
    for (uint8_t k = 0; k < n; k++) lines[k] = buf[first + k];
    return n;
}

// ============================================================================
// DRAWING
// ============================================================================

uint16_t ink() { return style.invert ? 1 : 0; }
uint16_t paper() { return style.invert ? 0 : 1; }

bool barVisible() { return style.statusBar && mode != TERMINAL; }
bool navVisible() { return touchPresent && style.nav && !sleepingRender && mode != TERMINAL && mode != TOUCHTEST; }
// The Notes page's own bar: All notes, Save, New note. It shows only once
// there is something for it to do, so a blank first page stays clean.
const int16_t NOTE_BAR_H = 52;
bool noteBarVisible() {
    return mode == NOTES && libraryReady && navVisible() && (notes.length() > 0 || libraryCount > 0);
}
int16_t contentTop() { return (barVisible() ? BAR_H + 14 : MARGIN_Y) + (noteBarVisible() ? NOTE_BAR_H : 0); }
int16_t contentBottom() { return navVisible() ? H - NAV_H - 12 : H - MARGIN_Y; }
// Draw: its tool bar sits under the clock, and the paper runs from there to the
// tab bar, edge to edge.
const int16_t PEN_BAR_H = 50;
int16_t penBarTop() { return barVisible() ? BAR_H + 4 : 6; }
int16_t sketchTop() { return penBarTop() + PEN_BAR_H + 4; }
int16_t sketchBottom() { return navVisible() ? H - NAV_H : H; }

// Thick line for accents: `t` pixels wide, stepping sideways.
void markLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t t, uint16_t color) {
    for (int16_t d = 0; d < t; d++) canvas.drawLine(x0 + d, y0, x1 + d, y1, color);
}

// Draws one accented letter (a byte >= 0xA0) at the cursor and advances it.
// The base letter comes from the font; the accent is drawn to its x-height.
void drawAccented(uint8_t c) {
    Mark mark;
    const char base = latin1Base(c, &mark);
    const GFXfont* f = measureFont;
    if (!base || !f || (uint8_t)base < f->first || (uint8_t)base > f->last) return;
    const uint8_t sc = measureScale;
    const uint16_t color = canvas.getTextColor();
    const GFXglyph& g = f->glyph[(uint8_t)base - f->first];
    const int16_t x = canvas.getCursorX(), y = canvas.getCursorY();  // y: baseline
    const GFXglyph& gx = f->glyph['x' - f->first];
    const int16_t xh = max<int>(4, gx.height * sc);          // x-height in pixels
    const int16_t left = x + g.xOffset * sc, width = max<int>(2, g.width * sc);
    const int16_t top = y + g.yOffset * sc;                   // top of the base glyph
    const int16_t cx = left + width / 2;
    const int16_t t = max<int>(1, xh / 9);                    // stroke weight
    const int16_t mw = max<int>(4, xh * 11 / 20), mh = max<int>(3, xh * 7 / 20);
    const int16_t gap = max<int>(1, xh / 7);

    if (mark == MK_INVERT) {
        // ¡ ¿: the ! or ? glyph turned upside down, hanging from the x-height.
        const uint8_t* bmp = f->bitmap + g.bitmapOffset;
        const int16_t top2 = y - xh;
        uint16_t bit = 0;
        for (int16_t yy = 0; yy < g.height; yy++) {
            for (int16_t xx = 0; xx < g.width; xx++, bit++) {
                if (!(bmp[bit >> 3] & (0x80 >> (bit & 7)))) continue;
                canvas.fillRect(left + (g.width - 1 - xx) * sc, top2 + (g.height - 1 - yy) * sc, sc, sc, color);
            }
        }
        canvas.setCursor(x + g.xAdvance * sc, y);
        return;
    }

    canvas.write((uint8_t)base);
    const bool upper = base >= 'A' && base <= 'Z';
    if (base == 'i' && mark != MK_NONE) {
        // í ì î ï: drop the dot so the accent replaces it.
        canvas.fillRect(left - 1, top, width + 2, max<int>(0, (y - xh) - top), color == 0 ? 1 : 0);
    }
    const int16_t bottom = (upper ? top : y - xh) - gap;  // the accent's lower edge
    switch (mark) {
        case MK_ACUTE: markLine(cx - mw / 4, bottom, cx + mw / 4, bottom - mh, t, color); break;
        case MK_GRAVE: markLine(cx - mw / 4, bottom - mh, cx + mw / 4, bottom, t, color); break;
        case MK_CIRC:
            markLine(cx - mw / 2, bottom, cx, bottom - mh, t, color);
            markLine(cx, bottom - mh, cx + mw / 2, bottom, t, color);
            break;
        case MK_TILDE: {
            const int16_t y0 = bottom - mh / 3, y1 = bottom - mh, y2 = bottom, y3 = bottom - mh * 2 / 3;
            markLine(cx - mw / 2, y0, cx - mw / 6, y1, t, color);
            markLine(cx - mw / 6, y1, cx + mw / 6, y2, t, color);
            markLine(cx + mw / 6, y2, cx + mw / 2, y3, t, color);
            break;
        }
        case MK_DIAER: {
            const int16_t d = max<int>(2, t + 1);
            canvas.fillRect(cx - mw / 3 - d / 2, bottom - d, d, d, color);
            canvas.fillRect(cx + mw / 3 - d / 2, bottom - d, d, d, color);
            break;
        }
        case MK_RING: {
            const int16_t r = max<int>(2, mh / 2);
            for (int16_t k = 0; k < t; k++) canvas.drawCircle(cx, bottom - r, r - k, color);
            break;
        }
        case MK_CEDILLA: {
            const int16_t u = max<int>(2, xh / 5);
            markLine(cx, y, cx, y + u, t, color);
            markLine(cx, y + u, cx + u, y + u * 3 / 2, t, color);
            markLine(cx + u, y + u * 3 / 2, cx - u / 2, y + u * 5 / 2, t, color);
            break;
        }
        case MK_STROKE: markLine(left - gap, y + gap, left + width - t + gap, top - gap, t, color); break;
        default: break;
    }
}

// canvas.print() for text that may hold accented letters.
void printText(const String& s) {
    for (size_t i = 0; i < s.length(); i++) {
        const uint8_t c = (uint8_t)s[i];
        if (c >= 0xA0) drawAccented(c);
        else canvas.write(c);
    }
}

void drawCentered(const String& s, int16_t y) {
    canvas.setCursor(max<int>(MARGIN_X, (W - textWidth(s)) / 2), y);
    printText(s);
}

void drawRight(const String& s, int16_t xRight, int16_t y) {
    canvas.setCursor(xRight - textWidth(s), y);
    printText(s);
}

// Battery glyph with its right edge at xRight, vertically centered on yMid.
// Returns the x of its left edge.
int16_t drawBatteryIcon(int16_t xRight, int16_t yMid) {
    const int16_t bw = 26, bh = 13, nub = 3;
    int16_t x = xRight - bw - nub;
    int16_t y = yMid - bh / 2;
    canvas.drawRect(x, y, bw, bh, ink());
    canvas.fillRect(x + bw, y + 4, nub, bh - 8, ink());
    if (batt.known) {
        int16_t fill = (bw - 4) * batt.pct / 100;
        if (batt.pct > 0 && fill < 2) fill = 2;
        canvas.fillRect(x + 2, y + 2, fill, bh - 4, ink());
    }
    if (batt.charging) {
        // Lightning bolt to the left of the battery.
        int16_t bx = x - 13, by = y - 2;
        canvas.fillTriangle(bx + 6, by, bx, by + 9, bx + 5, by + 9, ink());
        canvas.fillTriangle(bx + 4, by + 8, bx + 9, by + 8, bx + 3, by + 17, ink());
        return bx;
    }
    return x;
}

void drawStatusBar() {
    setFontBoth(&FreeSans9pt7b, 1);
    canvas.setTextColor(ink());
    const int16_t baseline = 24;
    const int16_t yMid = 19;

    struct tm lt;
    bool haveTime = localNow(lt);

    // Left: date, or the power-off notice.
    String left;
    if (sleepingRender) left = sleepNote ? sleepNote : "Off  -  press the power button to wake";
    else if (haveTime) left = formatDate(lt);
    else left = "x4pro.local";
    canvas.setCursor(MARGIN_X, baseline);
    canvas.print(left);

    // Right: [time]  [bolt][battery] [pct]
    int16_t x = W - MARGIN_X;
    if (batt.known) {
        String pct = String(batt.pct) + "%";
        drawRight(pct, x, baseline);
        x -= textWidth(pct) + 6;
    }
    x = drawBatteryIcon(x, yMid) - 16;
    if (haveTime && !sleepingRender) {
        drawRight(formatTime(lt), x, baseline);
        lastDrawnMinute = lt.tm_min;
    }

    canvas.drawFastHLine(MARGIN_X, BAR_H, W - 2 * MARGIN_X, ink());
}

// The project logo (docs/media/favicon.svg, drawn on a 64-unit grid) at any size.
void drawLogo(int16_t x, int16_t y, int16_t size) {
    const float k = size / 64.0f;
    auto R = [k](float v) { return (int16_t)lroundf(v * k); };
    canvas.fillRoundRect(x, y, size, size, R(14), ink());
    canvas.fillRoundRect(x + R(6), y + R(13), R(52), R(38), R(6), paper());
    canvas.fillRoundRect(x + R(12), y + R(20), R(10), R(10), R(2), ink());
    for (int16_t t = -R(1); t <= R(1); t++) {  // check mark, ~2 units thick
        canvas.drawLine(x + R(14.5f), y + R(25) + t, x + R(16.7f), y + R(27.2f) + t, paper());
        canvas.drawLine(x + R(16.7f), y + R(27.2f) + t, x + R(20.3f), y + R(22.6f) + t, paper());
    }
    canvas.fillRoundRect(x + R(25), y + R(23.5f), R(27), R(4), R(2), ink());
    canvas.fillRoundRect(x + R(12), y + R(36), R(20), R(4), R(2), ink());
    canvas.fillRect(x + R(35), y + R(33), max<int16_t>(2, R(2.5f)), R(10), ink());
}

void drawWaiting() {
    canvas.setTextColor(ink());
    drawLogo((W - 72) / 2, 56, 72);
    setFontBoth(&FreeSans24pt7b, 1);
    drawCentered("X4 Pro Terminal", 176);
    setFontBoth(&FreeSans12pt7b, 1);
    drawCentered("Open one of these in a browser:", 238);
    setFontBoth(&FreeSans18pt7b, 1);
    drawCentered(String("http://") + HOSTNAME + ".local", 296);
    setFontBoth(&FreeSans12pt7b, 1);
    drawCentered("http://" + WiFi.localIP().toString(), 340);
    setFontBoth(&FreeSans9pt7b, 1);
    if (navVisible()) {
        drawCentered("Tap Notes, Tasks or Timer below. Hold the power button to turn off.", 395);
    } else if (touchPresent) {
        drawCentered("Swipe to switch views    Home key: menu    Hold power to turn off", 430);
    } else {
        drawCentered("Power: switch view / hold to turn off    Right: refresh    Left: text size", 430);
    }
}

// Python on the reader. Code keeps its indentation: a long line wraps with a
// hanging indent and a hook in front, so it can't be mistaken for a new
// statement, and dotted guides mark each 4-space level under the prompts.
struct CodeLine {
    String s;
    bool cont;       // continues the line above
    uint8_t prompt;  // 4 for ">>> " / "... " lines, else 0
    uint8_t levels;  // indent levels to draw guides for
    uint8_t hang;    // columns of hanging indent on a continuation
};

String spaces(uint16_t n) {
    String s;
    s.reserve(n);
    while (n--) s += ' ';
    return s;
}

uint8_t wrapCode(const String& src, uint16_t cols, CodeLine* out, uint8_t maxLines, uint8_t skipEnd = 0,
                 uint8_t* total = nullptr) {
    const uint8_t CAP = 80;
    static CodeLine buf[CAP];
    uint8_t count = 0;
    auto push = [&](const CodeLine& cl) {
        if (count < CAP) {
            buf[count++] = cl;
        } else {
            for (uint8_t i = 1; i < CAP; i++) buf[i - 1] = buf[i];
            buf[CAP - 1] = cl;
        }
    };
    if (cols < 24) cols = 24;
    int start = 0;
    while (true) {
        int nl = src.indexOf('\n', start);
        const String raw = src.substring(start, nl < 0 ? src.length() : nl);
        const uint8_t prompt = (raw.startsWith(">>> ") || raw.startsWith("... ")) ? 4 : 0;
        // Tabs become spaces to the next multiple of 4, counted from where the code
        // starts (after the prompt); the font has no tab.
        String line = raw.substring(0, prompt);
        for (size_t k = prompt; k < raw.length(); k++) {
            if (raw[k] == '\t') {
                do line += ' '; while ((line.length() - prompt) % 4);
            } else if (raw[k] != '\r') {
                line += raw[k];
            }
        }
        uint16_t lead = 0;
        while (prompt + lead < line.length() && line[prompt + lead] == ' ') lead++;
        const uint8_t levels = prompt ? min<int>(lead / 4, 12) : 0;
        uint16_t hang = prompt + lead + 2;
        if (hang > cols / 2) hang = prompt + 2;  // deep code: keep room for the text itself

        String rest = line;
        bool cont = false;
        uint16_t width = cols;
        while (true) {
            if (rest.length() <= width) {
                push({cont ? spaces(hang) + rest : rest, cont, prompt, levels, (uint8_t)hang});
                break;
            }
            // Break at a space near the end if there is one, else mid-word.
            int cut = width;
            for (int k = width; k > (int)width - 16 && k > 0; k--) {
                if (rest[k] == ' ') {
                    cut = k;
                    break;
                }
            }
            push({cont ? spaces(hang) + rest.substring(0, cut) : rest.substring(0, cut), cont, prompt, levels,
                  (uint8_t)hang});
            rest = rest.substring(cut);
            while (rest.length() && rest[0] == ' ') rest = rest.substring(1);
            if (!rest.length()) break;
            cont = true;
            width = cols - hang;
        }
        if (nl < 0) break;
        start = nl + 1;
    }
    if (total) *total = count;
    int firstI = (int)count - (int)maxLines - (int)skipEnd;
    uint8_t first = (uint8_t)max(0, firstI);
    uint8_t n = min<int>(count - first, maxLines);
    for (uint8_t k = 0; k < n; k++) out[k] = buf[first + k];
    return n;
}

void drawCodeMarks(const CodeLine& cl, int16_t lineTop, int16_t lineH, int16_t charW) {
    // Dotted guide at the start of each indent level, so levels line up across lines.
    for (uint8_t k = 0; k < cl.levels; k++) {
        const int16_t x = MARGIN_X + (cl.prompt + 4 * k) * charW + 1;
        for (int16_t y = lineTop; y < lineTop + lineH; y += 3) canvas.drawPixel(x, y, ink());
    }
    if (!cl.cont) return;
    // A hook in the two columns before the wrapped text.
    const int16_t x0 = MARGIN_X + (cl.hang - 2) * charW + charW / 3;
    const int16_t x1 = MARGIN_X + cl.hang * charW - charW / 4;
    const int16_t mid = lineTop + lineH / 2;
    const int16_t up = mid - lineH / 3;
    for (int8_t t = 0; t < 2; t++) {
        canvas.drawFastVLine(x0 + t, up, mid - up + 1, ink());
        canvas.drawFastHLine(x0, mid + t, x1 - x0, ink());
    }
    canvas.drawLine(x1 - 4, mid - 4, x1, mid, ink());
    canvas.drawLine(x1 - 4, mid + 5, x1, mid + 1, ink());
    canvas.drawLine(x1 - 5, mid - 4, x1 - 1, mid, ink());
    canvas.drawLine(x1 - 5, mid + 5, x1 - 1, mid + 1, ink());
}

void drawText(const String& body) {
    canvas.setTextColor(ink());
    canvas.setTextWrap(false);
    // Python output always uses monospace, at most size L so code lines fit.
    const bool mono = mode == ANSWER && answerMono;
    const GFXfont* f = mono ? FONTS[MONO][min<int>(style.size, 2)] : styleFont();
    const uint8_t scale = mono ? 1 : styleScale();
    setFontBoth(f, scale);

    const int16_t top0 = contentTop();
    const int16_t lineH = f->yAdvance * scale;
    const int16_t ascent = lineH * 3 / 4;
    const uint8_t MAX_LINES = 24;
    const uint8_t maxLines = (uint8_t)max<int>(1, min<int>((contentBottom() - top0) / lineH, MAX_LINES));
    static String lines[MAX_LINES];
    static CodeLine code[MAX_LINES];
    uint8_t total = 0;
    const int16_t charW = f->glyph['M' - f->first].xAdvance;
    const uint16_t cols = (W - 2 * MARGIN_X - 16) / charW;  // 16: room for the scroll bar
    auto wrap = [&]() -> uint8_t {
        uint8_t t = 0, k;
        if (mono) k = wrapCode(body, cols, code, maxLines, scrollBack, &t);
        else k = wrapText(body, W - 2 * MARGIN_X, lines, maxLines, true, scrollBack, &t);
        total = t;
        return k;
    };
    uint8_t n = wrap();
    const uint8_t maxBack = total > maxLines ? total - maxLines : 0;
    if (scrollBack > maxBack) {
        scrollBack = maxBack;
        n = wrap();
    }
    lastTotalLines = total;
    lastPageLines = maxLines;

    // Centered style also centers the block vertically: good for signs.
    const bool center = style.center && !mono;
    int16_t top = top0;
    if (center) top = max<int>(top0, top0 + (contentBottom() - top0 - n * lineH) / 2);

    int16_t caretX = MARGIN_X, caretY = top;
    for (uint8_t i = 0; i < n; i++) {
        if (mono) {
            canvas.setCursor(MARGIN_X, top + i * lineH + ascent);
            printText(code[i].s);
            drawCodeMarks(code[i], top + i * lineH, lineH, charW);
            continue;
        }
        int16_t wpx = textWidth(lines[i]);
        int16_t x = center ? (W - wpx) / 2 : MARGIN_X;
        canvas.setCursor(x, top + i * lineH + ascent);
        printText(lines[i]);
        caretX = x + wpx + 3;
        caretY = top + i * lineH;
    }
    // Scroll position: a thin bar on the right edge when the text is longer than the screen.
    if (total > maxLines && !sleepingRender) {
        const int16_t trackTop = top0, trackH = contentBottom() - top0;
        const int16_t thumbH = max<int>(24, trackH * maxLines / total);
        const int16_t firstLine = total - maxLines - scrollBack;
        const int16_t thumbY = trackTop + (int32_t)(trackH - thumbH) * firstLine / max<int>(1, total - maxLines);
        canvas.drawFastVLine(W - 12, trackTop, trackH, ink());
        canvas.fillRect(W - 15, thumbY, 7, thumbH, ink());
    }
    // Caret after the last character while writing notes (not on answers or signs).
    if (mode == NOTES && scrollBack == 0 && !style.center && !sleepingRender && caretY + lineH <= contentBottom() + 8) {
        canvas.fillRect(caretX, caretY + lineH / 8, 2 * styleScale(), lineH * 3 / 4, ink());
    }
}

// Live captions (POST /text?save=0&captions=1). Each paragraph is a line of
// speech; a paragraph starting "> " is its translation, drawn in italics,
// indented behind a rule. Blank lines are half-height gaps. Always follows the
// end, like subtitles: the newest words sit at the bottom of what fits.
void drawCaptions(const String& body) {
    canvas.setTextColor(ink());
    canvas.setTextWrap(false);
    const GFXfont* fo = styleFont();
    const GFXfont* ft = styleItalic();
    const uint8_t sc = styleScale();
    const int16_t indent = 22 * sc;
    const int16_t top0 = contentTop(), bottom = contentBottom();

    // Wrap every paragraph, keeping the newest lines (kind: 0 text, 1 translation, 2 gap).
    const uint8_t CAP = 40;
    static String text[CAP];
    static uint8_t kind[CAP];
    uint8_t n = 0;
    auto push = [&](uint8_t k, const String& s) {
        if (n == CAP) {
            for (uint8_t i = 1; i < CAP; i++) { text[i - 1] = text[i]; kind[i - 1] = kind[i]; }
            n--;
        }
        text[n] = s;
        kind[n++] = k;
    };
    static String wrapped[24];
    int start = 0;
    while (start <= (int)body.length()) {
        int nl = body.indexOf('\n', start);
        String para = body.substring(start, nl < 0 ? body.length() : nl);
        start = nl < 0 ? body.length() + 1 : nl + 1;
        if (para.length() == 0) {
            if (n && kind[n - 1] != 2) push(2, "");
            continue;
        }
        const bool tr = para.startsWith("> ");
        if (tr) para = para.substring(2);
        setFontBoth(tr ? ft : fo, sc);
        const uint8_t k = wrapText(para, W - 2 * MARGIN_X - (tr ? indent : 0), wrapped, 24, true);
        for (uint8_t i = 0; i < k; i++) push(tr ? 1 : 0, wrapped[i]);
    }
    while (n && kind[n - 1] == 2) n--;

    // From the end, take as many lines as fit.
    auto height = [&](uint8_t k) -> int16_t {
        const GFXfont* f = k == 1 ? ft : fo;
        return k == 2 ? fo->yAdvance * sc / 2 : f->yAdvance * sc;
    };
    int16_t used = 0;
    uint8_t first = n;
    while (first > 0 && used + height(kind[first - 1]) <= bottom - top0) used += height(kind[--first]);
    // Start on a spoken line, not a translation whose original was cut off.
    while (first < n && kind[first] != 0) first++;
    if (first == n) first = n ? n - 1 : 0;  // only translations fit: show the last one

    int16_t y = top0;
    for (uint8_t i = first; i < n; i++) {
        const int16_t h = height(kind[i]);
        if (kind[i] != 2) {
            const bool tr = kind[i] == 1;
            setFontBoth(tr ? ft : fo, sc);
            if (tr) canvas.fillRect(MARGIN_X + 2 * sc, y + h / 10, 3 * sc, h, ink());  // joins across lines
            canvas.setCursor(MARGIN_X + (tr ? indent : 0), y + h * 3 / 4);
            printText(text[i]);
        }
        y += h;
    }
    lastTotalLines = lastPageLines = 0;  // no scrolling: captions follow the speaker
}

void drawCheckbox(int16_t x, int16_t y, int16_t s, bool checked) {
    canvas.drawRoundRect(x, y, s, s, 3, ink());
    canvas.drawRoundRect(x + 1, y + 1, s - 2, s - 2, 2, ink());
    if (!checked) return;
    canvas.fillRoundRect(x, y, s, s, 3, ink());
    // Check mark in paper color.
    int16_t ax = x + s / 4, ay = y + s / 2;
    int16_t bx = x + s * 2 / 5, by = y + s * 3 / 4 - 1;
    int16_t cx = x + s * 3 / 4 + 1, cy = y + s / 4;
    const int8_t thick = s >= 24 ? 2 : 1;
    for (int8_t d = -thick; d <= thick; d++) {
        canvas.drawLine(ax, ay + d, bx, by + d, paper());
        canvas.drawLine(bx, by + d, cx, cy + d, paper());
    }
}

void drawTodos() {
    canvas.setTextColor(ink());
    canvas.setTextWrap(false);
    const GFXfont* f = FONTS[style.family][min<int>(style.size, 3)];
    const int16_t lineH = f->yAdvance;
    const int16_t ascent = lineH * 3 / 4;
    const int16_t box = max<int>(18, lineH * 7 / 10);
    const int16_t textX = MARGIN_X + box + 18;
    const int16_t bottom = contentBottom();

    uint8_t left = 0;
    for (uint8_t i = 0; i < todoCount; i++)
        if (!todos[i].done) left++;

    if (todoFirst >= todoCount) todoFirst = 0;
    int16_t y = contentTop();
    // Header
    setFontBoth(&FreeSans12pt7b, 1);
    canvas.setCursor(MARGIN_X, y + 20);
    canvas.print(todoFirst > 0 ? "To do (continued)" : "To do");
    String summary = todoCount == 0 ? "" : left == 0 ? "All done" : String(left) + " left";
    drawRight(summary, W - MARGIN_X, y + 20);
    y += 34;

    if (todoCount == 0) {
        drawCentered("No tasks yet. Add some from the Tasks tab.", (y + bottom) / 2);
        return;
    }
    setFontBoth(f, 1);

    // Open tasks first, then completed ones.
    static uint8_t order[MAX_TODOS];
    uint8_t n = 0;
    for (uint8_t i = 0; i < todoCount; i++)
        if (!todos[i].done) order[n++] = i;
    for (uint8_t i = 0; i < todoCount; i++)
        if (todos[i].done) order[n++] = i;

    static String lines[3];
    todoTotal = n;
    todoShownEnd = n;
    for (uint8_t k = todoFirst; k < n; k++) {
        const Todo& t = todos[order[k]];
        uint8_t nl = wrapText(t.text, W - MARGIN_X - textX, lines, 3, false);
        int16_t need = max<int>(1, nl) * lineH + 8;
        if (y + need > bottom && k > todoFirst) {
            todoShownEnd = k;
            setFontBoth(&FreeSans9pt7b, 1);
            String more = "+" + String(n - k) + " more";
            if (navVisible()) more += " - tap the down arrow";
            else if (touchPresent) more += " - swipe up";
            drawRight(more, W - MARGIN_X, bottom + 4);
            return;
        }
        // The whole row is the tap target, not just the small box.
        addHit(0, y - 4, W, need, HIT_TODO, order[k]);
        drawCheckbox(MARGIN_X, y + (lineH - box) / 2, box, t.done);
        for (uint8_t i = 0; i < nl; i++) {
            int16_t baseline = y + i * lineH + ascent;
            canvas.setCursor(textX, baseline);
            printText(lines[i]);
            if (t.done) {
                int16_t sy = baseline - ascent / 3;
                canvas.drawFastHLine(textX, sy, textWidth(lines[i]), ink());
                canvas.drawFastHLine(textX, sy + 1, textWidth(lines[i]), ink());
            }
        }
        y += need;
    }
}

uint32_t timerRemainingMs() {
    if (!timer.active) return 0;
    if (!timer.running) return timer.remainingMs;
    long left = (long)(timer.endMs - millis());
    return left > 0 ? (uint32_t)left : 0;
}

String formatDuration(uint32_t ms) {
    uint32_t s = (ms + 999) / 1000;  // round up so it shows 0:00 only at the end
    char buf[16];
    if (s >= 3600) snprintf(buf, sizeof(buf), "%u:%02u:%02u", (unsigned)(s / 3600), (unsigned)(s / 60 % 60), (unsigned)(s % 60));
    else snprintf(buf, sizeof(buf), "%u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
    return String(buf);
}

// Rounded button with centered text, registered as a tap target.
void drawButton(int16_t x, int16_t y, int16_t w, int16_t h, const String& label, const GFXfont* f, bool filled,
                uint8_t kind, uint16_t arg = 0) {
    if (filled) {
        canvas.fillRoundRect(x, y, w, h, 10, ink());
    } else {
        canvas.drawRoundRect(x, y, w, h, 10, ink());
        canvas.drawRoundRect(x + 1, y + 1, w - 2, h - 2, 9, ink());
    }
    setFontBoth(f, 1);
    const GFXglyph& g = f->glyph['0' - f->first];
    const int16_t capH = g.height;
    canvas.setTextColor(filled ? paper() : ink());
    canvas.setCursor(x + (w - textWidth(label)) / 2, y + (h + capH) / 2);
    printText(label);
    canvas.setTextColor(ink());
    addHit(x, y, w, h, kind, arg);
}

void drawTimerPresets() {
    const int16_t top = contentTop();
    setFontBoth(&FreeSans18pt7b, 1);
    drawCentered("Timer", top + 36);
    setFontBoth(&FreeSans12pt7b, 1);
    drawCentered("Tap a length to start", top + 72);
    const int16_t gap = 20, bw = 300;
    const int16_t y0 = top + 90;
    const int16_t bh = min<int>(104, (contentBottom() - 30 - y0 - gap) / 2);
    const int16_t x0 = (W - 2 * bw - gap) / 2;
    for (uint8_t i = 0; i < 4; i++) {
        int16_t x = x0 + (i % 2) * (bw + gap), y = y0 + (i / 2) * (bh + gap);
        drawButton(x, y, bw, bh, String(TIMER_PRESETS[i]) + " min", &FreeSans24pt7b, false, HIT_TIMER_PRESET,
                   TIMER_PRESETS[i]);
    }
    setFontBoth(&FreeSans9pt7b, 1);
    drawCentered("Any other length: use the Timer tab on the page", contentBottom());
}

void drawTimer() {
    canvas.setTextColor(ink());
    if (!timer.active) {
        drawTimerPresets();
        return;
    }
    const int16_t top = contentTop();
    const uint32_t left = timerRemainingMs();
    const int16_t btnH = 54, btnY = contentBottom() - btnH;

    // Label
    setFontBoth(&FreeSans12pt7b, 1);
    String label = timer.label.length() ? timer.label : String("Timer");
    drawCentered(label, top + 30);

    if (timer.finished) {
        setFontBoth(&FreeSansBold24pt7b, 2);
        drawCentered("Time's up", top + 160);
        setFontBoth(&FreeSans12pt7b, 1);
        drawCentered(formatDuration(timer.totalMs) + " done", top + 215);
        const int16_t bw = 300, gap = 24, x0 = (W - 2 * bw - gap) / 2;
        drawButton(x0, btnY, bw, btnH, "Again", &FreeSans18pt7b, false, HIT_TIMER_AGAIN);
        drawButton(x0 + bw + gap, btnY, bw, btnH, "Dismiss", &FreeSans18pt7b, true, HIT_TIMER_CANCEL);
        return;
    }

    // Big digits: JetBrains Mono Bold at 72 pt, drawn at native size so edges stay crisp.
    // Tapping them pauses or resumes.
    setFontBoth(&JetBrainsMonoDigits72pt, 1);
    String digits = formatDuration(left);
    drawCentered(digits, top + 175);
    addHit(MARGIN_X, top + 70, W - 2 * MARGIN_X, 120, HIT_TIMER_TOGGLE);

    // Progress bar
    const int16_t barW = 520, barH = 14;
    const int16_t bx = (W - barW) / 2, by = top + 200;
    canvas.drawRect(bx, by, barW, barH, ink());
    if (timer.totalMs > 0) {
        int32_t done = (int32_t)((uint64_t)(timer.totalMs - min(left, timer.totalMs)) * (barW - 4) / timer.totalMs);
        canvas.fillRect(bx + 2, by + 2, done, barH - 4, ink());
    }

    // State line
    setFontBoth(&FreeSans12pt7b, 1);
    String line;
    struct tm lt;
    if (!timer.running) {
        line = "Paused";
    } else if (localNow(lt)) {
        time_t endT = time(nullptr) + (time_t)(left / 1000) + (time_t)tzOffsetMin * 60;
        struct tm et;
        gmtime_r(&endT, &et);
        line = "Ends at " + formatTime(et);
    } else {
        line = "Running";
    }
    drawCentered(line, by + 48);

    // Buttons
    const int16_t bw = 220, gap = 20, x0 = (W - 3 * bw - 2 * gap) / 2;
    drawButton(x0, btnY, bw, btnH, timer.running ? "Pause" : "Resume", &FreeSans18pt7b, true, HIT_TIMER_TOGGLE);
    drawButton(x0 + bw + gap, btnY, bw, btnH, "+1 min", &FreeSans18pt7b, false, HIT_TIMER_ADD);
    drawButton(x0 + 2 * (bw + gap), btnY, bw, btnH, "Cancel", &FreeSans18pt7b, false, HIT_TIMER_CANCEL);
}

// Menu items: the views are only listed when the tab bar is hidden.
// Items this reader has: Light needs a frontlight, Draw and Touch test a touchscreen.
bool itemAvailable(uint8_t item) {
    if (item == MI_LIGHT) return frontlight.present();
    if (item == MI_DRAW || item == MI_TOUCH) return touchPresent;
    return item < MI_COUNT;
}

bool onTabBar(uint8_t item) { return isView(item) && (tabBits >> item & 1) && itemAvailable(item); }

// What the menu shows, in order: the items chosen for it, plus the tab bar's
// views when the tab bar is hidden, so nothing gets lost.
uint8_t menuItems(uint8_t* out) {
    uint8_t n = 0;
    for (uint8_t item : MENU_ORDER) {
        if (!itemAvailable(item)) continue;
        const bool fromTabs = !navVisible() && onTabBar(item);
        if ((menuBits >> item & 1) || fromTabs) out[n++] = item;
    }
    return n;
}

// Somewhere a view can be reached from: the tab bar, the menu, or both.
bool viewReachable(uint8_t item) { return itemAvailable(item) && ((tabBits | menuBits) >> item & 1); }

// ---- Icons for the menu, drawn with lines and circles, about 44 px across ----

// A line with round ends, `r` pixels either side of its middle.
void thickLine(float x0, float y0, float x1, float y1, int16_t r, uint16_t c) {
    const float len = sqrtf((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0));
    const int n = max(1, (int)len);
    for (int i = 0; i <= n; i++)
        canvas.fillCircle((int16_t)lroundf(x0 + (x1 - x0) * i / n), (int16_t)lroundf(y0 + (y1 - y0) * i / n), r, c);
}

// An arc from angle a0 to a1 (degrees, 0 = right, 90 = down).
void thickArc(int16_t cx, int16_t cy, float rad, float a0, float a1, int16_t r, uint16_t c) {
    const int steps = max(8, (int)(fabsf(a1 - a0) * rad / 40));
    for (int i = 0; i <= steps; i++) {
        const float a = (a0 + (a1 - a0) * i / steps) * (float)M_PI / 180;
        canvas.fillCircle((int16_t)lroundf(cx + rad * cosf(a)), (int16_t)lroundf(cy + rad * sinf(a)), r, c);
    }
}

void drawMenuIcon(uint8_t item, int16_t cx, int16_t cy) {
    const uint16_t c = ink();
    switch (item) {
        case MI_NOTES:  // a page with lines on it
            canvas.drawRoundRect(cx - 16, cy - 21, 32, 42, 4, c);
            canvas.drawRoundRect(cx - 15, cy - 20, 30, 40, 3, c);
            for (int8_t i = 0; i < 3; i++) thickLine(cx - 8, cy - 9 + i * 8, i == 2 ? cx + 2 : cx + 8, cy - 9 + i * 8, 1, c);
            break;
        case MI_TASKS:  // a ticked box
            canvas.drawRoundRect(cx - 18, cy - 18, 36, 36, 6, c);
            canvas.drawRoundRect(cx - 17, cy - 17, 34, 34, 5, c);
            thickLine(cx - 9, cy + 1, cx - 3, cy + 8, 2, c);
            thickLine(cx - 3, cy + 8, cx + 10, cy - 8, 2, c);
            break;
        case MI_TIMER:  // a stopwatch
            thickArc(cx, cy + 3, 18, 0, 360, 1, c);
            canvas.fillRect(cx - 5, cy - 22, 10, 4, c);
            thickLine(cx, cy - 19, cx, cy - 16, 1, c);
            thickLine(cx, cy + 3, cx, cy - 8, 1, c);
            thickLine(cx, cy + 3, cx + 8, cy + 8, 1, c);
            break;
        case MI_DRAW:  // a pencil
            thickLine(cx - 6, cy + 6, cx + 13, cy - 13, 5, c);
            thickLine(cx + 3, cy - 10, cx + 10, cy - 3, 1, paper());  // where the eraser meets the body
            canvas.fillTriangle(cx - 11, cy + 2, cx - 2, cy + 11, cx - 17, cy + 17, c);
            break;
        case MI_LIGHT:  // a sun
            canvas.fillCircle(cx, cy, 8, c);
            for (int a = 0; a < 360; a += 45) {
                const float r = a * (float)M_PI / 180;
                thickLine(cx + 13 * cosf(r), cy + 13 * sinf(r), cx + 19 * cosf(r), cy + 19 * sinf(r), 1, c);
            }
            break;
        case MI_SIZE: {  // "Aa"
            setFontBoth(&FreeSans18pt7b, 1);
            const int16_t wA = textWidth("A");
            setFontBoth(&FreeSans12pt7b, 1);
            const int16_t wa = textWidth("a");
            const int16_t x = cx - (wA + wa + 2) / 2;
            canvas.setTextColor(c);
            setFontBoth(&FreeSans18pt7b, 1);
            canvas.setCursor(x, cy + 12);
            canvas.print("A");
            setFontBoth(&FreeSans12pt7b, 1);
            canvas.setCursor(x + wA + 2, cy + 12);
            canvas.print("a");
            break;
        }
        case MI_REFRESH: {  // a circular arrow
            const float end = 320, rad = 16;
            thickArc(cx, cy, rad, 30, end, 1, c);
            const float a = end * (float)M_PI / 180;
            const float ex = cx + rad * cosf(a), ey = cy + rad * sinf(a);
            const float tx = -sinf(a), ty = cosf(a), nx = cosf(a), ny = sinf(a);
            canvas.fillTriangle(ex + 8 * tx, ey + 8 * ty, ex + 7 * nx, ey + 7 * ny, ex - 7 * nx, ey - 7 * ny, c);
            break;
        }
        case MI_INFO:  // Wi-Fi
            for (int8_t k = 1; k <= 3; k++) thickArc(cx, cy + 14, 8 * k, 225, 315, 1, c);
            canvas.fillCircle(cx, cy + 14, 3, c);
            break;
        case MI_TOUCH:  // a target
            thickArc(cx, cy, 13, 0, 360, 1, c);
            thickLine(cx - 21, cy, cx - 8, cy, 1, c);
            thickLine(cx + 8, cy, cx + 21, cy, 1, c);
            thickLine(cx, cy - 21, cx, cy - 8, 1, c);
            thickLine(cx, cy + 8, cx, cy + 21, 1, c);
            canvas.fillCircle(cx, cy, 3, c);
            break;
        case MI_OFF:  // the power symbol
            thickArc(cx, cy + 2, 17, -50, 230, 1, c);
            thickLine(cx, cy - 21, cx, cy - 2, 1, c);
            break;
    }
}

// The line under a tile's name: what it's set to now, where that helps.
String menuValue(uint8_t item) {
    switch (item) {
        case MI_LIGHT: return light.on ? String(light.brightness) + "%" : String("Off");
        case MI_SIZE: return SIZE_LABELS[style.size];
        case MI_INFO: return WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : String("Not connected");
        case MI_TASKS: {
            uint8_t open = 0;
            for (uint8_t i = 0; i < todoCount; i++)
                if (!todos[i].done) open++;
            return todoCount ? String(open) + " left" : String("");
        }
        case MI_TIMER:
            if (timer.active && !timer.finished) return String((timerRemainingMs() + 59999) / 60000) + " min left";
            return "";
        default: return "";
    }
}

// The menu: a grid of tiles, each an icon and a name. Edit chooses what's here
// and what's on the tab bar.
void drawMenu() {
    canvas.setTextColor(ink());
    const int16_t top = contentTop() - 4;
    setFontBoth(&FreeSans12pt7b, 1);
    canvas.setCursor(MARGIN_X, top + 26);
    canvas.print("Menu");
    if (!navVisible()) {
        setFontBoth(&FreeSans9pt7b, 1);
        canvas.setCursor(MARGIN_X + textWidth("Menu") + 60, top + 25);
        canvas.print("Home key to close");
    }
    if (touchPresent) drawButton(W - MARGIN_X - 96, top + 2, 96, 34, "Edit", &FreeSans12pt7b, false, HIT_MENU_EDIT);

    uint8_t items[MI_COUNT];
    const uint8_t count = menuItems(items);
    const int16_t gridTop = top + 48, gridBottom = contentBottom(), gap = 14;
    if (!count) {
        setFontBoth(&FreeSans12pt7b, 1);
        drawCentered("Nothing here yet.", (gridTop + gridBottom) / 2 - 10);
        setFontBoth(&FreeSans9pt7b, 1);
        drawCentered("Tap Edit to choose what goes in the menu.", (gridTop + gridBottom) / 2 + 20);
        return;
    }
    const uint8_t cols = count <= 3 ? count : count <= 6 ? 3 : count <= 8 ? 4 : 5;
    const uint8_t rows = (count + cols - 1) / cols;
    const int16_t tw = (W - 2 * MARGIN_X - (cols - 1) * gap) / cols;
    const int16_t th = min<int>(150, (gridBottom - gridTop - (rows - 1) * gap) / rows);
    for (uint8_t i = 0; i < count; i++) {
        const uint8_t item = items[i];
        const int16_t x = MARGIN_X + (i % cols) * (tw + gap), y = gridTop + (i / cols) * (th + gap);
        canvas.drawRoundRect(x, y, tw, th, 14, ink());
        canvas.drawRoundRect(x + 1, y + 1, tw - 2, th - 2, 13, ink());
        drawMenuIcon(item, x + tw / 2, y + th * 36 / 100);
        canvas.setTextColor(ink());
        setFontBoth(&FreeSans12pt7b, 1);
        const char* label = MENU_LABELS[item];
        canvas.setCursor(x + (tw - textWidth(label)) / 2, y + th * 72 / 100);
        canvas.print(label);
        const String value = menuValue(item);
        if (value.length()) {
            setFontBoth(&FreeSans9pt7b, 1);
            canvas.setCursor(x + (tw - textWidth(value)) / 2, y + th * 89 / 100);
            canvas.print(value);
        }
        addHit(x, y, tw, th, HIT_MENU, item);
    }
}

// A name in a pill: filled when it's switched on. Smaller type if the name is long.
void drawChip(int16_t x, int16_t y, int16_t w, int16_t h, const char* label, bool on, uint8_t kind, uint16_t arg) {
    if (on) {
        canvas.fillRoundRect(x, y, w, h, h / 2, ink());
    } else {
        canvas.drawRoundRect(x, y, w, h, h / 2, ink());
        canvas.drawRoundRect(x + 1, y + 1, w - 2, h - 2, h / 2 - 1, ink());
    }
    setFontBoth(&FreeSans12pt7b, 1);
    if (textWidth(label) > w - 20) setFontBoth(&FreeSans9pt7b, 1);
    canvas.setTextColor(on ? paper() : ink());
    canvas.setCursor(x + (w - textWidth(label)) / 2, y + h / 2 + 7);
    canvas.print(label);
    canvas.setTextColor(ink());
    addHit(x, y - 4, w, h + 8, kind, arg);
}

// Menu > Edit: tap a name to put it on (filled) or take it off.
void drawMenuEdit() {
    canvas.setTextColor(ink());
    const int16_t top = contentTop() - 4;
    setFontBoth(&FreeSans12pt7b, 1);
    canvas.setCursor(MARGIN_X, top + 26);
    canvas.print("Edit menu");
    setFontBoth(&FreeSans9pt7b, 1);
    canvas.setCursor(MARGIN_X + textWidth("Edit menu") + 48, top + 25);
    canvas.print("Tap to add or remove");
    drawButton(W - MARGIN_X - 96, top + 2, 96, 34, "Done", &FreeSans12pt7b, true, HIT_EDIT_DONE);

    const int16_t chipH = 44, gap = 10, cols = 5;
    const int16_t chipW = (W - 2 * MARGIN_X - (cols - 1) * gap) / cols;
    int16_t y = top + 62;
    setFontBoth(&FreeSans9pt7b, 1);
    canvas.setCursor(MARGIN_X, y);
    canvas.print(navVisible() || !touchPresent ? "Tab bar (Menu is always there)" : "Tab bar (hidden: turn it on from the page)");
    y += 12;
    uint8_t n = 0;
    for (uint8_t item : MENU_ORDER) {
        if (!isView(item) || !itemAvailable(item)) continue;
        drawChip(MARGIN_X + n * (chipW + gap), y, chipW, chipH, MENU_LABELS[item], tabBits >> item & 1, HIT_EDIT_TAB, item);
        n++;
    }
    y += chipH + 34;
    setFontBoth(&FreeSans9pt7b, 1);
    canvas.setCursor(MARGIN_X, y);
    canvas.print("Menu");
    y += 12;
    n = 0;
    for (uint8_t item : MENU_ORDER) {
        if (!itemAvailable(item)) continue;
        const int16_t x = MARGIN_X + (n % cols) * (chipW + gap), cy = y + (n / cols) * (chipH + gap);
        drawChip(x, cy, chipW, chipH, MENU_LABELS[item], menuBits >> item & 1, HIT_EDIT_MENU, item);
        n++;
    }
}

// The tab bar: the views chosen for it, then Menu, plus up/down arrows when there's more to see.
void drawNav() {
    const int16_t y0 = H - NAV_H;
    canvas.fillRect(0, y0, W, NAV_H, paper());
    canvas.drawFastHLine(0, y0, W, ink());
    canvas.drawFastHLine(0, y0 + 1, W, ink());

    bool scrollable = false, canUp = false, canDown = false;
    if (mode == NOTES || mode == ANSWER) {
        scrollable = lastTotalLines > lastPageLines;
        canUp = scrollable && scrollBack < lastTotalLines - lastPageLines;
        canDown = scrollBack > 0;
    } else if (mode == TODO) {
        scrollable = todoFirst > 0 || todoShownEnd < todoTotal;
        canUp = todoFirst > 0;
        canDown = todoShownEnd < todoTotal;
    } else if (mode == NOTELIST) {
        scrollable = libraryCount + 1 > TILES_PER_PAGE;
        canUp = listFirst > 0;
        canDown = listFirst + TILES_PER_PAGE < libraryCount + 1;
    }
    const int16_t arrowW = 90;
    const int16_t tabsW = W - (scrollable ? 2 * arrowW : 0);
    // Each tab's HIT_NAV arg is the mode it opens.
    Mode tabModes[MI_COUNT];
    String labels[MI_COUNT];
    uint8_t tabs = 0;
    for (uint8_t item : MENU_ORDER) {
        if (!onTabBar(item)) continue;
        tabModes[tabs] = item == MI_NOTES ? NOTES : item == MI_TASKS ? TODO : item == MI_TIMER ? TIMER : SKETCH;
        labels[tabs] = MENU_LABELS[item];
        if (item == MI_TIMER && timer.active && !timer.finished && mode != TIMER) {
            uint32_t m = (timerRemainingMs() + 59999) / 60000;
            labels[tabs] = m >= 60 ? String(m / 60) + "h" + String(m % 60) + "m" : String(m) + " min";
            lastNavTimerMin = (int)m;
        }
        tabs++;
    }
    tabModes[tabs] = MENU;
    labels[tabs++] = "Menu";
    setFontBoth(&FreeSans12pt7b, 1);
    const int16_t capH = FreeSans12pt7b.glyph['A' - FreeSans12pt7b.first].height;
    auto isActive = [](Mode m) { return mode == m || (m == MENU && isMenuScreen(mode)) || (m == NOTES && mode == NOTELIST); };
    for (uint8_t i = 0; i < tabs; i++) {
        const int16_t x = i * tabsW / tabs, w = (i + 1) * tabsW / tabs - x;
        const Mode m = tabModes[i];
        const bool active = isActive(m);
        // Tabs are as wide as the bar allows; the dark pill stays a sensible size.
        const int16_t pw = min<int>(w - 12, max<int>(150, textWidth(labels[i]) + 48));
        if (active) canvas.fillRoundRect(x + (w - pw) / 2, y0 + 8, pw, NAV_H - 14, 8, ink());
        else if (i && !isActive(tabModes[i - 1])) canvas.drawFastVLine(x, y0 + 14, NAV_H - 26, ink());
        canvas.setTextColor(active ? paper() : ink());
        canvas.setCursor(x + (w - textWidth(labels[i])) / 2, y0 + 2 + (NAV_H + capH) / 2);
        canvas.print(labels[i]);
        canvas.setTextColor(ink());
        addHit(x, y0 - 10, w, NAV_H + 10, HIT_NAV, m);
    }
    if (!scrollable) return;
    for (uint8_t k = 0; k < 2; k++) {
        const int16_t x = W - 2 * arrowW + k * arrowW;
        const bool enabled = k == 0 ? canUp : canDown;
        canvas.drawFastVLine(x, y0 + 2, NAV_H - 2, ink());
        const int16_t cx = x + arrowW / 2, cy = y0 + NAV_H / 2 + 1, s = 13;
        const int16_t tipY = k == 0 ? cy - 11 : cy + 11, baseY = k == 0 ? cy + 9 : cy - 9;
        if (enabled) {
            canvas.fillTriangle(cx, tipY, cx - s - 3, baseY, cx + s + 3, baseY, ink());
            addHit(x, y0 - 10, arrowW, NAV_H + 10, HIT_SCROLL, k);
        } else {
            canvas.drawTriangle(cx, tipY, cx - s - 3, baseY, cx + s + 3, baseY, ink());
        }
    }
}

// A labelled bar you can tap anywhere on, with step buttons either side.
void drawSlider(int16_t y, const char* label, const String& value, uint8_t pct, const char* lessTxt, const char* moreTxt,
                uint8_t kLess, uint8_t kBar, uint8_t kMore, bool enabled) {
    setFontBoth(&FreeSans12pt7b, 1);
    canvas.setCursor(MARGIN_X, y);
    canvas.print(label);
    drawRight(value, W - MARGIN_X, y);
    const int16_t by = y + 14, bh = 52, btnW = 110;
    drawButton(MARGIN_X, by, btnW, bh, lessTxt, &FreeSans12pt7b, false, kLess);
    drawButton(W - MARGIN_X - btnW, by, btnW, bh, moreTxt, &FreeSans12pt7b, false, kMore);
    const int16_t tx = MARGIN_X + btnW + 24, tw = W - 2 * MARGIN_X - 2 * btnW - 48, ty = by + bh / 2 - 9;
    canvas.drawRoundRect(tx, ty, tw, 18, 9, ink());
    canvas.drawRoundRect(tx + 1, ty + 1, tw - 2, 16, 8, ink());
    const int16_t fill = (int32_t)(tw - 8) * pct / 100;
    if (enabled && fill > 0) canvas.fillRoundRect(tx + 4, ty + 4, max<int>(fill, 10), 10, 5, ink());
    const int16_t kx = tx + 4 + fill;
    canvas.fillCircle(kx, ty + 9, 14, ink());
    canvas.fillCircle(kx, ty + 9, enabled ? 6 : 10, paper());
    addHit(tx - 14, by - 4, tw + 28, bh + 8, kBar);
}

void drawLight() {
    canvas.setTextColor(ink());
    const int16_t top = contentTop();
    setFontBoth(&FreeSans18pt7b, 1);
    canvas.setCursor(MARGIN_X, top + 30);
    canvas.print("Light");
    setFontBoth(&FreeSans9pt7b, 1);
    drawRight(navVisible() ? "Hold the Home key to switch it on or off" : "Home key to close", W - MARGIN_X, top + 28);
    if (!frontlight.present()) {
        setFontBoth(&FreeSans12pt7b, 1);
        drawCentered("No frontlight found on this reader.", top + 140);
        return;
    }
    const int16_t y1 = top + 78;
    drawSlider(y1, "Brightness", light.on ? String(light.brightness) + "%" : String("Off"), light.brightness, "Dimmer",
               "Brighter", HIT_LIGHT_DOWN, HIT_LIGHT_BAR, HIT_LIGHT_UP, light.on);
    String warmTxt = light.warmth <= 15 ? "Cool" : light.warmth >= 85 ? "Warm" : light.warmth < 45 ? "Cool-ish"
                     : light.warmth > 55                                ? "Warm-ish"
                                                                        : "Neutral";
    drawSlider(y1 + 96, "Warmth", warmTxt, light.warmth, "Cooler", "Warmer", HIT_WARM_DOWN, HIT_WARM_BAR, HIT_WARM_UP,
               light.on);
    const int16_t bh = 54, by = min<int>(contentBottom() - bh, y1 + 192);
    drawButton((W - 340) / 2, by, 340, bh, light.on ? "Turn light off" : "Turn light on", &FreeSans18pt7b, true,
               HIT_LIGHT_TOGGLE);
}

void drawTouchTest() {
    canvas.setTextColor(ink());
    if (touchTestPhase == 0) {
        canvas.drawCircle(TARGET_X, TARGET_Y, 30, ink());
        canvas.drawCircle(TARGET_X, TARGET_Y, 29, ink());
        canvas.fillCircle(TARGET_X, TARGET_Y, 6, ink());
        canvas.drawFastHLine(TARGET_X - 44, TARGET_Y, 88, ink());
        canvas.drawFastVLine(TARGET_X, TARGET_Y - 44, 88, ink());
        setFontBoth(&FreeSans24pt7b, 1);
        drawCentered("Touch test", 250);
        setFontBoth(&FreeSans12pt7b, 1);
        drawCentered("Tap the center of the circle", 300);
        setFontBoth(&FreeSans9pt7b, 1);
        drawCentered(touchPresent ? "This lines touch up with the screen." : "No touch controller found.", 340);
        // Centered horizontally, so it works before the orientation is known.
        drawButton((W - 200) / 2, H - MARGIN_Y - 52, 200, 52, "Cancel", &FreeSans18pt7b, false, HIT_TEST_DONE);
        return;
    }
    setFontBoth(&FreeSans18pt7b, 1);
    drawCentered("Tap anywhere", contentTop() + 40);
    setFontBoth(&FreeSans12pt7b, 1);
    drawCentered("Each dot should land right under your finger.", contentTop() + 76);
    for (uint8_t i = 0; i < dotCount; i++) {
        canvas.fillCircle(dotX[i], dotY[i], i + 1 == dotCount ? 10 : 6, ink());
    }
    setFontBoth(&FreeSans9pt7b, 1);
    String info = String("Orientation: ") + (touchCfg.flipX ? "X flipped" : "X normal") + ", " +
                  (touchCfg.flipY ? "Y flipped" : "Y normal");
    if (dotCount) info += "    Last tap: " + String(dotX[dotCount - 1]) + ", " + String(dotY[dotCount - 1]);
    drawCentered(info, H - MARGIN_Y - 64);
    drawButton((W - 200) / 2, H - MARGIN_Y - 52, 200, 52, "Done", &FreeSans18pt7b, true, HIT_TEST_DONE);
}

// ============================================================================
// DRAW
// ============================================================================

// Stored compressed, since a drawing is mostly blank paper: "SKZ1", then runs
// until the screen is covered, each a count of blank bytes and a count of inked
// bytes (2 bytes each, little-endian), followed by the inked bytes. A page of
// handwriting comes to a few kilobytes, so saving is quick.
const char* const SKETCH_FILE = "/sketch.bin";
const char SKETCH_MAGIC[4] = {'S', 'K', 'Z', '1'};

bool readSketchFile(File& f) {
    uint8_t hdr[4];
    if (f.read(hdr, 4) != 4 || memcmp(hdr, SKETCH_MAGIC, 4) != 0) return false;
    uint32_t i = 0;
    while (i < FRAME_BYTES) {
        if (f.read(hdr, 4) != 4) return false;
        const uint32_t blank = hdr[0] | hdr[1] << 8, inked = hdr[2] | hdr[3] << 8;
        if (!blank && !inked) return false;
        if (i + blank + inked > FRAME_BYTES) return false;
        memset(sketchBits + i, 0, blank);
        i += blank;
        if (inked && f.read(sketchBits + i, inked) != inked) return false;
        i += inked;
    }
    return true;
}

void loadSketch() {
    if (!libraryReady || !LittleFS.exists(SKETCH_FILE)) return;
    File f = LittleFS.open(SKETCH_FILE, "r");
    if (!f) return;
    if (!readSketchFile(f)) memset(sketchBits, 0, FRAME_BYTES);  // damaged: start blank rather than show noise
    f.close();
}

bool writeSketchFile(File& f) {
    if (f.write((const uint8_t*)SKETCH_MAGIC, 4) != 4) return false;
    uint32_t i = 0;
    while (i < FRAME_BYTES) {
        uint32_t z = i;
        while (z < FRAME_BYTES && !sketchBits[z] && z - i < 0xFFFF) z++;
        // An inked run carries on over short gaps; four blank bytes in a row end
        // it, and blanks after its last inked byte go to the next run.
        uint32_t end = z;  // one past the last inked byte
        for (uint32_t l = z; l < FRAME_BYTES && l - z < 0xFFFF; l++) {
            if (sketchBits[l]) end = l + 1;
            else if (l - end >= 3) break;
        }
        const uint32_t blank = z - i, inked = end - z;
        const uint8_t hdr[4] = {(uint8_t)blank, (uint8_t)(blank >> 8), (uint8_t)inked, (uint8_t)(inked >> 8)};
        if (f.write(hdr, 4) != 4) return false;
        if (inked && f.write(sketchBits + z, inked) != inked) return false;
        i = end;
    }
    return true;
}

// The drawing, ready to use: made the first time it's needed, then filled from storage.
bool ensureSketch() {
    if (!sketchBits) {
        sketchBits = bigBuffer(FRAME_BYTES);
        if (!sketchBits) return false;
        memset(sketchBits, 0, FRAME_BYTES);
    }
    if (!sketchLoaded) {
        sketchLoaded = true;
        loadSketch();
    }
    return true;
}

bool saveSketch() {
    sketchStale = false;  // a failed write isn't retried until the drawing changes again
    if (!sketchBits || !libraryReady) return false;
    const unsigned long t0 = millis();
    File f = LittleFS.open(SKETCH_FILE, "w");
    if (!f) return false;
    const bool ok = writeSketchFile(f);
    const size_t bytes = f.size();
    f.close();
    if (!ok) LittleFS.remove(SKETCH_FILE);
    Serial.printf("Drawing %s (%u bytes, %lu ms)\n", ok ? "saved" : "could not be saved", (unsigned)bytes, millis() - t0);
    return ok;
}

bool sketchEmpty() {
    if (!sketchBits) return true;
    for (uint32_t i = 0; i < FRAME_BYTES; i++)
        if (sketchBits[i]) return false;
    return true;
}

void sketchChanged() {
    sketchStale = true;
    sketchChangedAt = millis();
    sketchRev++;
    deviceRev++;
    requestRedraw();
}

// Ink (on) or rub out (off) a round dot on the paper. Nothing lands on the tool
// bar or the tab bar.
void inkDisc(int16_t cx, int16_t cy, int16_t r, bool on) {
    const int16_t top = sketchTop(), bottom = sketchBottom();
    for (int16_t dy = -r; dy <= r; dy++) {
        const int16_t y = cy + dy;
        if (y < top || y >= bottom) continue;
        const int16_t dx = (int16_t)sqrtf((float)(r * r - dy * dy + r));  // the +r rounds small dots out
        const int16_t x0 = max<int>(0, cx - dx), x1 = min<int>(W - 1, cx + dx);
        uint8_t* row = sketchBits + (uint32_t)y * (W / 8);
        for (int16_t x = x0; x <= x1; x++) {
            const uint8_t bit = 0x80 >> (x & 7);
            if (on) row[x >> 3] |= bit;
            else row[x >> 3] &= ~bit;
        }
    }
}

// A piece of a stroke: dots close enough together to make a smooth line.
void inkLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t r, bool on) {
    if (!sketchBits) return;
    const float dx = x1 - x0, dy = y1 - y0;
    const float step = max(1.0f, r * 0.5f);
    const int n = (int)(sqrtf(dx * dx + dy * dy) / step);
    for (int i = 0; i < n; i++)
        inkDisc(x0 + (int16_t)lroundf(dx * i / n), y0 + (int16_t)lroundf(dy * i / n), r, on);
    inkDisc(x1, y1, r, on);
}

// Undo keeps copies of the drawing from before each stroke and before Clear.
void pushUndo() {
    if (!sketchBits) return;
    uint8_t*& slot = undoBuf[undoNext];
    if (!slot) slot = bigBuffer(FRAME_BYTES);
    if (!slot) return;
    memcpy(slot, sketchBits, FRAME_BYTES);
    undoNext = (undoNext + 1) % UNDO_DEPTH;
    if (undoCount < UNDO_DEPTH) undoCount++;
}

bool undoSketch() {
    if (!undoCount || !sketchBits) return false;
    undoNext = (undoNext + UNDO_DEPTH - 1) % UNDO_DEPTH;
    memcpy(sketchBits, undoBuf[undoNext], FRAME_BYTES);
    undoCount--;
    return true;
}

bool clearSketch() {
    if (!ensureSketch() || sketchEmpty()) return false;
    pushUndo();
    memset(sketchBits, 0, FRAME_BYTES);
    return true;
}

// Pen, Eraser, Undo, Clear.
void drawPenBar() {
    const int16_t y = penBarTop() + 3, h = PEN_BAR_H - 6, bw = 116, gap = 10;
    int16_t x = MARGIN_X - 12;
    drawButton(x, y, bw, h, "Pen", &FreeSans12pt7b, penTool == TOOL_PEN, HIT_PEN_TOOL, TOOL_PEN);
    x += bw + gap;
    drawButton(x, y, bw, h, "Eraser", &FreeSans12pt7b, penTool == TOOL_ERASER, HIT_PEN_TOOL, TOOL_ERASER);
    x += bw + 3 * gap;
    // Undo looks the same whether or not there's anything to undo, so the bar
    // never needs redrawing in the middle of a drawing.
    drawButton(x, y, bw, h, "Undo", &FreeSans12pt7b, false, HIT_PEN_UNDO);
    x += bw + gap;
    drawButton(x, y, bw, h, "Clear", &FreeSans12pt7b, false, HIT_PEN_CLEAR);
    // The one tip worth knowing, up here rather than on the paper: anything
    // drawn on the paper has to be erased by the first stroke's refresh, which
    // makes that stroke slow to appear.
    setFontBoth(&FreeSans9pt7b, 1);
    canvas.setTextColor(ink());
    drawRight("Stylus or finger.", W - MARGIN_X, y + h / 2 - 5);
    drawRight("Pen first, then your hand.", W - MARGIN_X, y + h / 2 + 15);
    canvas.drawFastHLine(0, sketchTop() - 2, W, ink());
}

void drawSketch() {
    if (!sleepingRender) drawPenBar();
    if (!ensureSketch()) {
        canvas.setTextColor(ink());
        setFontBoth(&FreeSans12pt7b, 1);
        drawCentered("Not enough memory to draw.", (sketchTop() + sketchBottom()) / 2);
        return;
    }
    // Lay the ink over the paper, a byte (8 pixels) at a time.
    uint8_t* c = canvas.getBuffer();
    const uint32_t from = (uint32_t)sketchTop() * (W / 8), to = (uint32_t)sketchBottom() * (W / 8);
    for (uint32_t i = from; i < to; i++) {
        const uint8_t k = sketchBits[i];
        if (!k) continue;
        if (style.invert) c[i] |= k;
        else c[i] &= ~k;
    }
}

void drawTerminal() {
    canvas.setTextColor(ink());
    canvas.setTextWrap(false);
    setFontBoth(nullptr, TERM_SCALE);
    for (uint8_t r = 0; r < termRowCount; r++) {
        canvas.setCursor(8, 12 + r * TERM_CH);
        canvas.print(termRows[r]);
    }
    if (termCursorX >= 0 && termCursorY >= 0) {
        int x = 8 + termCursorX * TERM_CW;
        int y = 12 + termCursorY * TERM_CH + TERM_CH - 3;
        canvas.fillRect(x, y, TERM_CW - 1, 2, ink());
    }
}

// "Dec 7" for a saved note's tile. Empty if the clock wasn't set when it was saved.
String noteDate(uint32_t epoch) {
    if (!epoch) return String();
    time_t t = (time_t)epoch + (time_t)tzOffsetMin * 60;
    struct tm lt;
    gmtime_r(&t, &lt);
    return String(MONTH_NAMES[lt.tm_mon]) + " " + String(lt.tm_mday);
}

// A button with its label in words. `filled` is for the main action.
// Returns nothing; the caller adds the hit.
void drawPill(int16_t x, int16_t y, int16_t w, int16_t h, bool filled) {
    if (filled) {
        canvas.fillRoundRect(x, y, w, h, h / 2, ink());
    } else {
        canvas.drawRoundRect(x, y, w, h, h / 2, ink());
        canvas.drawRoundRect(x + 1, y + 1, w - 2, h - 2, h / 2 - 1, ink());
    }
}

// The Notes page's bar, under the clock: "< All notes" on the left, then Save
// and "+ New note" on the right. Every control says what it does.
void drawNoteBar() {
    if (!noteBarVisible()) return;
    setFontBoth(&FreeSans12pt7b, 1);
    canvas.setTextWrap(false);
    const int16_t capH = FreeSans12pt7b.glyph['A' - FreeSans12pt7b.first].height;
    const int16_t h = 40;
    const int16_t y = contentTop() - NOTE_BAR_H;
    const int16_t base = y + (h + capH) / 2;
    const int16_t cy = y + h / 2;

    if (libraryCount > 0) {
        const String label = "All notes";
        const int16_t w = textWidth(label) + 52;
        drawPill(MARGIN_X, y, w, h, false);
        // A "<", drawn so it is the same weight as the lettering.
        const int16_t ax = MARGIN_X + 20;
        for (int8_t t = 0; t < 3; t++) {
            canvas.drawLine(ax + 7 + t, cy - 8, ax - 1 + t, cy, ink());
            canvas.drawLine(ax - 1 + t, cy, ax + 7 + t, cy + 8, ink());
        }
        canvas.setTextColor(ink());
        canvas.setCursor(MARGIN_X + 36, base);
        canvas.print(label);
        addHit(MARGIN_X - 8, y - 8, w + 16, h + 16, HIT_NOTE_LIST);
    }

    int16_t right = W - MARGIN_X;
    if (notes.length() > 0) {
        // The main action: keep this note and start a blank one.
        const String label = "New note";
        const int16_t w = textWidth(label) + 58;
        const int16_t x = right - w;
        drawPill(x, y, w, h, true);
        const int16_t px = x + 26;
        canvas.fillRect(px - 8, cy - 2, 17, 4, paper());
        canvas.fillRect(px - 2, cy - 8, 4, 17, paper());
        canvas.setTextColor(paper());
        canvas.setCursor(x + 42, base);
        canvas.print(label);
        canvas.setTextColor(ink());
        addHit(x - 6, y - 8, w + 14, h + 16, HIT_NOTE_NEW);
        right = x - 14;

        const bool saved = currentNote != 0 && !noteFileStale;
        const bool full = !currentNote && libraryCount >= MAX_NOTES;
        if (saved || full) {
            // Nothing to press: say where things stand, with a tick when saved.
            const String state = full ? "Notes full" : "Saved";
            const int16_t tw = textWidth(state);
            canvas.setCursor(right - tw - 6, base);
            canvas.print(state);
            if (saved) {
                const int16_t tx = right - tw - 32;
                for (int8_t t = 0; t < 3; t++) {
                    canvas.drawLine(tx, cy + t, tx + 6, cy + 6 + t, ink());
                    canvas.drawLine(tx + 6, cy + 6 + t, tx + 17, cy - 7 + t, ink());
                }
            }
        } else {
            const String label2 = "Save";
            const int16_t w2 = textWidth(label2) + 44;
            const int16_t x2 = right - w2;
            drawPill(x2, y, w2, h, false);
            canvas.setCursor(x2 + (w2 - textWidth(label2)) / 2, base);
            canvas.print(label2);
            addHit(x2 - 6, y - 8, w2 + 12, h + 16, HIT_NOTE_SAVE);
        }
    }
}

// Every saved note as a sheet of paper: "+ New note" first, then each note,
// newest first. Tap a sheet to open it and carry on writing.
void drawNoteList() {
    canvas.setTextColor(ink());
    canvas.setTextWrap(false);
    const int16_t top = contentTop();
    setFontBoth(&FreeSans12pt7b, 1);
    canvas.setCursor(MARGIN_X, top + 20);
    canvas.print("All notes");
    setFontBoth(&FreeSans9pt7b, 1);
    drawRight(libraryCount ? String("Tap a note to open it") : String("Nothing saved yet"), W - MARGIN_X, top + 19);

    const int16_t gap = 14, cols = 4, rows = 2, fold = 22;
    const int16_t gridTop = top + 36;
    const int16_t tileW = (W - 2 * MARGIN_X - (cols - 1) * gap) / cols;
    const int16_t tileH = (contentBottom() - gridTop - (rows - 1) * gap) / rows;
    const uint8_t items = libraryCount + 1;  // the "+" tile is item 0
    if (listFirst >= items) listFirst = 0;
    static String lines[4];
    const int16_t lineH = FreeSans9pt7b.yAdvance;
    for (uint8_t k = 0; k < TILES_PER_PAGE && listFirst + k < items; k++) {
        const uint8_t item = listFirst + k;
        const int16_t x = MARGIN_X + (k % cols) * (tileW + gap);
        const int16_t y = gridTop + (k / cols) * (tileH + gap);
        canvas.drawRoundRect(x, y, tileW, tileH, 12, ink());
        canvas.drawRoundRect(x + 1, y + 1, tileW - 2, tileH - 2, 11, ink());
        if (item == 0) {
            const int16_t cx = x + tileW / 2, cy = y + tileH / 2 - 14;
            canvas.fillRect(cx - 20, cy - 3, 40, 6, ink());
            canvas.fillRect(cx - 3, cy - 20, 6, 40, ink());
            const String label = "New note";
            canvas.setCursor(x + (tileW - textWidth(label)) / 2, y + tileH - 18);
            canvas.print(label);
            addHit(x, y, tileW, tileH, HIT_NOTE_NEW);
            continue;
        }
        // A folded corner makes the tile read as a sheet of paper.
        canvas.fillRect(x + tileW - fold, y, fold, fold, paper());
        for (int8_t t = 0; t < 2; t++) {
            canvas.drawLine(x + tileW - fold, y + t, x + tileW - 1 - t, y + fold - 1, ink());
            canvas.drawFastVLine(x + tileW - fold + t, y, fold, ink());
            canvas.drawFastHLine(x + tileW - fold, y + fold - 1 - t, fold, ink());
        }
        const NoteInfo& n = library[item - 1];
        const bool open = n.id == currentNote;
        // Title in bold (the note's first line), then the start of the rest.
        // It starts low enough to clear the folded corner.
        const uint8_t room = open ? 3 : 4;
        setFontBoth(&FreeSansBold9pt7b, 1);
        uint8_t row = wrapText(n.title.length() ? n.title : String("Untitled"), tileW - 26, lines, 2, false);
        for (uint8_t i = 0; i < row; i++) {
            canvas.setCursor(x + 13, y + 21 + lineH * 3 / 4 + i * lineH);
            printText(lines[i]);
        }
        setFontBoth(&FreeSans9pt7b, 1);
        if (n.preview.length() && row < room) {
            const uint8_t more = wrapText(n.preview, tileW - 26, lines, room - row, false);
            for (uint8_t i = 0; i < more; i++) {
                canvas.setCursor(x + 13, y + 21 + lineH * 3 / 4 + (row + i) * lineH);
                printText(lines[i]);
            }
        }
        if (open) {
            // The note that is on the page now: a black band says so.
            const int16_t bandH = 32;
            canvas.fillRoundRect(x, y + tileH - bandH, tileW, bandH, 12, ink());
            canvas.fillRect(x, y + tileH - bandH, tileW, 14, ink());
            canvas.setTextColor(paper());
            const String label = "On the page now";
            canvas.setCursor(x + (tileW - textWidth(label)) / 2, y + tileH - 11);
            canvas.print(label);
            canvas.setTextColor(ink());
        } else {
            const String date = noteDate(n.updated);
            if (date.length()) {
                canvas.setCursor(x + 13, y + tileH - 14);
                canvas.print(date);
            }
        }
        addHit(x, y, tileW, tileH, HIT_NOTE_OPEN, n.id);
    }
}

void render() {
    hitCount = 0;
    canvas.fillScreen(paper());
    if (barVisible() || sleepingRender) drawStatusBar();
    switch (mode) {
        case WAITING: drawWaiting(); break;
        case NOTES:
            if (notes.length() == 0 && !sleepingRender) {
                canvas.setTextColor(ink());
                setFontBoth(&FreeSans18pt7b, 1);
                drawCentered(libraryCount ? "New note" : "No notes yet", (contentTop() + contentBottom()) / 2 - 10);
                setFontBoth(&FreeSans12pt7b, 1);
                drawCentered(libraryCount ? String("Type at http://") + HOSTNAME + ".local, or talk with bolovaat"
                                          : String("Type them at http://") + HOSTNAME + ".local",
                             (contentTop() + contentBottom()) / 2 + 30);
            } else {
                drawText(notes);
            }
            break;
        case ANSWER:
            if (answerCaptions) drawCaptions(answer);
            else drawText(answer);
            break;
        case TIMER: drawTimer(); break;
        case TODO: drawTodos(); break;
        case TERMINAL: drawTerminal(); break;
        case MENU: drawMenu(); break;
        case TOUCHTEST: drawTouchTest(); break;
        case LIGHT: drawLight(); break;
        case NOTELIST: drawNoteList(); break;
        case SKETCH: drawSketch(); break;
        case MENUEDIT: drawMenuEdit(); break;
    }
    if (mode == NOTES) drawNoteBar();
    if (navVisible()) drawNav();
    if (sleepingRender) hitCount = 0;
}

void rememberShown() {
    if (!shownFrame) return;
    memcpy(shownFrame, canvas.getBuffer(), FRAME_BYTES);
    shownValid = true;
}

bool pushCanvas(bool full, bool async) {
    uint8_t* fb = display.getFrameBuffer();
    if (!fb || !canvas.getBuffer()) return false;
    memcpy(fb, canvas.getBuffer(), display.getBufferSize());
    EInkDisplay::RefreshMode m = full ? EInkDisplay::FULL_REFRESH : EInkDisplay::FAST_REFRESH;
    if (async) display.displayBufferAsync(m);
    else display.displayBuffer(m);
    rememberShown();
    return true;
}

// Where the new frame differs from the one on screen: whole rows, and whole
// bytes (8 pixels) across, as the panel's window wants. False if nothing changed.
bool findChange(int16_t& x, int16_t& y, int16_t& w, int16_t& h, int16_t fromRow = 0, int16_t toRow = H) {
    const uint8_t* now = canvas.getBuffer();
    const int16_t rowBytes = W / 8;
    int16_t top = -1, bottom = -1, left = rowBytes, right = -1;
    for (int16_t r = fromRow; r < toRow; r++) {
        const uint8_t* a = now + r * rowBytes;
        const uint8_t* b = shownFrame + r * rowBytes;
        if (memcmp(a, b, rowBytes) == 0) continue;
        if (top < 0) top = r;
        bottom = r;
        for (int16_t c = 0; c < left; c++)
            if (a[c] != b[c]) {
                left = c;
                break;
            }
        for (int16_t c = rowBytes - 1; c > right; c--)
            if (a[c] != b[c]) {
                right = c;
                break;
            }
    }
    if (top < 0) return false;
    x = left * 8;
    w = (right - left + 1) * 8;
    y = top;
    h = bottom - top + 1;
    return true;
}

// Windows are used on the UC8279, whose partial refresh scans only the rows in
// the window. The other X4 Pro panels haven't been tried with this firmware yet,
// so they keep the whole-panel refresh.
bool quickRefreshReady() {
    if (!style.quick || !shownValid) return false;
    const char* c = display.getControllerName();
    return c && strcmp(c, "UC8279") == 0;
}

// Blocking, but short: a few rows scan quickly, and touch keeps being read on
// its own task meanwhile. Rows outside the window keep what the panel shows, so
// a change elsewhere that this refresh leaves out (see updateDisplay) is still
// a change next time, rather than being taken as done.
bool pushWindow(int16_t x, int16_t y, int16_t w, int16_t h) {
    uint8_t* fb = display.getFrameBuffer();
    if (!fb || !canvas.getBuffer() || !shownFrame) return false;
    const uint32_t rowBytes = W / 8, top = (uint32_t)y * rowBytes, end = (uint32_t)(y + h) * rowBytes;
    memcpy(fb, shownFrame, top);
    memcpy(fb + top, canvas.getBuffer() + top, end - top);
    memcpy(fb + end, shownFrame + end, FRAME_BYTES - end);
    const unsigned long t0 = millis();
    display.displayWindow(x, y, w, h);
    memcpy(shownFrame, fb, FRAME_BYTES);
    windowRefreshes++;
    Serial.printf("Refresh: window %dx%d at %d,%d in %lu ms\n", w, h, x, y, millis() - t0);
    return true;
}

// Timing log for whole-panel refreshes, which run in the background.
void noteRefreshDone() {
    if (!asyncSince || display.refreshBusy()) return;
    Serial.printf("Refresh: whole panel, %s, %lu ms\n", asyncWasFull ? "full" : "fast", millis() - asyncSince);
    asyncSince = 0;
}

// Non-blocking for whole-panel refreshes: if the panel is still busy with the
// previous refresh, leave `dirty` set and try again next loop. The newest
// content always wins, and the web server keeps answering while the panel
// refreshes. Small changes go out as a window (see quickRefreshReady), and a
// redraw that changed nothing on screen sends nothing at all.
void updateDisplay() {
    if (!displayReady || !dirty) return;
    if (display.refreshBusy()) return;
    noteRefreshDone();
    // New ink always goes out as a window, however far the strokes reach.
    const bool inking = mode == SKETCH && inkDirty;
    inkDirty = false;
    // The timer redraws every second; clear ghosting every few minutes, not every 40 s.
    // In Draw, never flash in the middle of a drawing: the next view change cleans up.
    const uint16_t fullEvery = mode == TIMER ? 240 : FULL_REFRESH_EVERY;
    bool full = fullRefreshNeeded || (mode != SKETCH && fastCount >= fullEvery);
    render();
    if (!full && shownValid) {
        int16_t x, y, w, h;
        // Ink goes out on its own, over just the paper's rows, so a stroke never
        // waits for something else that changed at the same time (the clock
        // ticking over). That goes out on the next pass.
        if (inking && quickRefreshReady() && findChange(x, y, w, h, sketchTop(), sketchBottom()) &&
            pushWindow(x, y, w, h)) {
            fastCount++;
            dirty = memcmp(canvas.getBuffer(), shownFrame, FRAME_BYTES) != 0;
            return;
        }
        if (!findChange(x, y, w, h)) {
            dirty = false;
            return;
        }
        // A running timer stays on the background refresh, so the panel is free between seconds.
        const bool ticking = mode == TIMER && timer.running;
        if (quickRefreshReady() && !ticking && h <= H / 2 && pushWindow(x, y, w, h)) {
            fastCount++;
            dirty = false;
            return;
        }
    }
    if (!pushCanvas(full, true)) return;
    asyncSince = millis();
    asyncWasFull = full;
    fastCount = full ? 0 : fastCount + 1;
    if (full) viewChangesSinceFull = 0;
    fullRefreshNeeded = false;
    dirty = false;
}

// Blocking full-screen message, used before the web server is up.
void showMessage(const char* line1, const char* line2 = nullptr, const char* line3 = nullptr) {
    if (!displayReady || !canvas.getBuffer()) return;
    display.waitRefreshComplete();
    canvas.fillScreen(1);
    canvas.setTextColor(0);
    setFontBoth(&FreeSans24pt7b, 1);
    drawCentered(line1, 170);
    setFontBoth(&FreeSans18pt7b, 1);
    if (line2) drawCentered(line2, 250);
    if (line3) drawCentered(line3, 305);
    pushCanvas(true, false);
    fullRefreshNeeded = true;
}

// ============================================================================
// POWER
// ============================================================================

// Drive a pin and latch it through deep sleep.
void holdPin(int8_t pin, uint8_t level) {
    if (pin < 0) return;
    const auto g = static_cast<gpio_num_t>(pin);
    gpio_hold_dis(g);
    pinMode(pin, OUTPUT);
    digitalWrite(pin, level);
    gpio_hold_en(g);
}

[[noreturn]] void powerOff(const char* note = nullptr) {
    Serial.println("Powering off");
    stopTouchTask();
    if (notesUnsaved) saveNotes();
    if (noteFileStale) saveCurrentNote();
    if (sketchStale) saveSketch();
    saveMode();

    // Leave the current page on screen with an "off" footer. E-ink keeps the
    // image with no power, so the to-do list (or a drawing) stays readable
    // while it sleeps.
    if (displayReady) {
        display.waitRefreshComplete();
        if (isMenuScreen(mode)) mode = modeBeforeMenu;
        if (mode != NOTES && mode != TODO && mode != SKETCH) mode = todoCount ? TODO : NOTES;
        scrollBack = 0;
        timer = Timer();  // a sleeping reader can't count down
        sleepingRender = true;
        sleepNote = note;
        render();
        pushCanvas(true, false);
        display.deepSleep();
    }

    MDNS.end();
    server.stop();
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);

    // Keep the X4 Pro's peripheral rail latch high through deep sleep (as
    // CrossPoint does), so the power button fast-wakes instead of cold-booting.
    for (const int8_t pin : {BoardConfig::ACTIVE.power.latch0, BoardConfig::ACTIVE.power.latch1}) {
        if (pin < 0) continue;
        const auto g = static_cast<gpio_num_t>(pin);
        gpio_hold_dis(g);
        pinMode(pin, OUTPUT);
        digitalWrite(pin, HIGH);
        gpio_hold_en(g);
    }
    frontlight.prepareForDeepSleep();  // drive the LEDs off and latch them through sleep
    // Tap to wake: leave the touch controller powered and wake on its INT line
    // as well as the power button. Never on a low-battery shutdown.
    const auto& tc = BoardConfig::ACTIVE.touch;
    if (touchPresent && touchCfg.wake && !note && tc.irq >= 0 && tc.reset >= 0) {
        holdPin(BoardConfig::ACTIVE.display.rst, HIGH);  // as powerDownRailsForSleep does for this panel
        holdPin(BoardConfig::ACTIVE.sd.powerEnable, BoardConfig::ACTIVE.sd.powerActiveHigh ? LOW : HIGH);
        holdPin(tc.powerEnable, tc.powerEnableActiveHigh ? HIGH : LOW);  // touch stays ON
        holdPin(tc.reset, HIGH);
        pinMode(tc.irq, INPUT_PULLUP);
        // Only arm it if the INT line idles high; otherwise it would wake at once.
        bool idle = true;
        for (int i = 0; i < 20 && idle; i++) {
            if (digitalRead(tc.irq) == LOW) idle = false;
            delay(5);
        }
        if (idle) {
            freeink::PowerManager::waitForPowerButtonRelease();
            pinMode(BTN_POWER, INPUT_PULLUP);
            freeink::PowerManager::armWakeOnPins((1ULL << BTN_POWER) | (1ULL << tc.irq), true);
            freeink::PowerManager::deepSleep();
        }
        Serial.println("Touch INT not idle; waking on the power button only");
    }
    freeink::PowerManager::powerDownRailsForSleep();
    freeink::PowerManager::deepSleepUntilPowerButton();
}

// ============================================================================
// CONTENT
// ============================================================================

// ============================================================================
// SAVED NOTES
// ============================================================================

String notePath(uint16_t id) { return String("/n") + String((unsigned)id) + ".txt"; }

// A note's title is its first line; the preview is the start of the rest,
// flattened onto one line. Together they are what a saved note's sheet shows.
String flatten(const String& text, unsigned from, unsigned to, unsigned limit) {
    String t;
    t.reserve(limit + 4);
    bool space = false;
    for (unsigned i = from; i < to && t.length() < limit; i++) {
        const char c = text[i];
        if (c == '\n' || c == ' ' || c == '\t') {
            space = t.length() > 0;
            continue;
        }
        if (space) t += ' ';
        space = false;
        t += c;
    }
    return t;
}

void describeNote(const String& text, String& title, String& preview) {
    unsigned start = 0;
    while (start < text.length() && (text[start] == '\n' || text[start] == ' ')) start++;
    int end = text.indexOf('\n', start);
    if (end < 0) end = text.length();
    title = flatten(text, start, end, 48);
    preview = flatten(text, end, text.length(), 80);
}

int libraryIndex(uint16_t id) {
    for (uint8_t i = 0; i < libraryCount; i++)
        if (library[i].id == id) return i;
    return -1;
}

void saveLibrary() {
    if (!libraryReady) return;
    JsonDocument doc;
    doc["next"] = nextNoteId;
    JsonArray arr = doc["notes"].to<JsonArray>();
    for (uint8_t i = 0; i < libraryCount; i++) {
        JsonObject o = arr.add<JsonObject>();
        o["id"] = library[i].id;
        o["u"] = library[i].updated;
        o["n"] = library[i].chars;
        o["t"] = library[i].title;
        o["p"] = library[i].preview;
    }
    String out;
    serializeJson(doc, out);
    File f = LittleFS.open("/notes.json", "w");
    if (!f) return;
    f.print(out);
    f.close();
}

void saveCurrentId() {
    prefs.begin("x4term", false);
    prefs.putShort("cur", (int16_t)currentNote);
    prefs.end();
}

// Reads a whole file. Asks for exactly the bytes that are there, so it never
// sits waiting at the end of the file the way Stream::readString() does.
bool readFile(const String& path, String& out) {
    out = "";
    File f = LittleFS.open(path, "r");
    if (!f) return false;
    size_t left = f.size();
    out.reserve(left);
    char buf[256];
    while (left) {
        const size_t got = f.readBytes(buf, min<size_t>(left, sizeof(buf)));
        if (!got) break;
        out.concat(buf, got);
        left -= got;
    }
    f.close();
    return true;
}

void loadLibrary() {
    libraryCount = 0;
    libraryReady = LittleFS.begin(true);  // true: set the storage up the first time
    if (!libraryReady) {
        currentNote = 0;
        return;
    }
    String json;
    if (readFile("/notes.json", json)) {
        JsonDocument doc;
        if (!deserializeJson(doc, json)) {
            nextNoteId = doc["next"] | 1;
            for (JsonObject o : doc["notes"].as<JsonArray>()) {
                if (libraryCount >= MAX_NOTES) break;
                NoteInfo& n = library[libraryCount];
                n.id = o["id"] | 0;
                n.updated = o["u"] | (uint32_t)0;
                n.chars = o["n"] | 0;
                n.title = String(o["t"] | "");
                n.preview = String(o["p"] | "");
                if (n.id) libraryCount++;
            }
        }
    }
    if (nextNoteId == 0) nextNoteId = 1;
    if (currentNote && libraryIndex(currentNote) < 0) currentNote = 0;
}

// Puts the note being written into the saved notes: a new entry the first
// time, the same entry after that. The newest is first in the list.
bool saveCurrentNote() {
    if (!libraryReady || notes.length() == 0) return false;
    int at = currentNote ? libraryIndex(currentNote) : -1;
    const bool fresh = at < 0;
    if (fresh && libraryCount >= MAX_NOTES) return false;
    const uint16_t id = fresh ? nextNoteId : currentNote;
    File f = LittleFS.open(notePath(id), "w");
    if (!f) return false;
    f.print(notes);
    f.close();
    if (fresh) {
        nextNoteId = nextNoteId >= 30000 ? 1 : nextNoteId + 1;
        at = libraryCount++;
        currentNote = id;
        saveCurrentId();
    }
    NoteInfo info;
    info.id = id;
    info.updated = timeValid() ? (uint32_t)time(nullptr) : 0;
    info.chars = notes.length();
    describeNote(notes, info.title, info.preview);
    for (int i = at; i > 0; i--) library[i] = library[i - 1];
    library[0] = info;
    noteFileStale = false;
    saveLibrary();
    return true;
}

// Whatever is on the page goes into the saved notes before it is replaced, so
// starting or opening another note never throws text away.
bool keepCurrentNote() {
    if (notes.length() == 0) return true;
    if (currentNote && !noteFileStale) return true;
    return saveCurrentNote();
}

void swapNote(const String& text, uint16_t id) {
    notes = text;
    currentNote = id;
    noteFileStale = false;
    notesUnsaved = true;  // the page's own copy in NVS
    notesChangedAt = millis();
    scrollBack = 0;
    noteRev++;
    saveCurrentId();
}

// A blank page. false when the saved notes are full and the page couldn't be kept.
bool startNewNote() {
    if (!keepCurrentNote()) return false;
    swapNote("", 0);
    return true;
}

bool openNote(uint16_t id) {
    if (libraryIndex(id) < 0) return false;
    if (id == currentNote) return true;
    if (!keepCurrentNote()) return false;
    String text;
    if (!readFile(notePath(id), text)) return false;
    swapNote(text, id);
    return true;
}

// Every saved note, as sheets. The page joins them first, so what you were
// writing is there to come back to.
void openNoteList() {
    keepCurrentNote();
    setMode(NOTELIST);
}

bool deleteNote(uint16_t id) {
    const int at = libraryIndex(id);
    if (at < 0) return false;
    LittleFS.remove(notePath(id));
    for (int i = at; i < libraryCount - 1; i++) library[i] = library[i + 1];
    libraryCount--;
    library[libraryCount] = NoteInfo();
    saveLibrary();
    if (id == currentNote) swapNote("", 0);
    return true;
}

void setNotes(const String& t) {
    String clean = cleanText(t);
    if (clean.length() > MAX_SAVED_BYTES) clean = clean.substring(clean.length() - MAX_SAVED_BYTES);
    bool changed = clean != notes;
    // Emptying the page lets go of a saved note rather than emptying it too.
    // Its saved copy gets the last words first.
    if (changed && clean.length() == 0 && currentNote) {
        if (noteFileStale) saveCurrentNote();
        currentNote = 0;
        noteFileStale = false;
        saveCurrentId();
    }
    notes = clean;
    if (changed) {
        scrollBack = 0;
        notesUnsaved = true;
        notesChangedAt = millis();
        if (currentNote) noteFileStale = true;  // an open saved note follows the page
    }
    if (mode != NOTES) {
        mode = NOTES;
        saveMode();
        requestViewRedraw();
    } else if (changed) {
        requestRedraw();
    }
    lastFrameAt = millis();
}

void setAnswer(const String& t, bool mono = false, bool captions = false) {
    String clean = cleanText(t);
    if (mode == ANSWER && clean == answer && mono == answerMono && captions == answerCaptions) return;
    answerMono = mono;
    answerCaptions = captions && !mono;
    scrollBack = 0;
    const bool newView = mode != ANSWER;
    answer = clean;
    mode = ANSWER;
    if (newView) requestViewRedraw();
    else dirty = true;
    lastFrameAt = millis();
}

void parseTodos(const String& json) {
    JsonDocument doc;
    todoCount = 0;
    if (deserializeJson(doc, json) || !doc.is<JsonArray>()) {
        todosJson = "[]";
        return;
    }
    JsonDocument canon;
    JsonArray out = canon.to<JsonArray>();
    for (JsonVariant v : doc.as<JsonArray>()) {
        if (todoCount >= MAX_TODOS) break;
        String t = cleanText(v["t"] | "");
        t.replace("\n", " ");
        t.trim();
        if (t.length() == 0) continue;
        if (t.length() > 160) t = t.substring(0, 160);
        bool d = v["d"] | false;
        todos[todoCount].text = t;
        todos[todoCount].done = d;
        todoCount++;
        JsonObject o = out.add<JsonObject>();
        o["t"] = toUtf8(t);
        o["d"] = d;
    }
    todosJson = "";
    serializeJson(canon, todosJson);
}

void rebuildTodosJson() {
    JsonDocument canon;
    JsonArray out = canon.to<JsonArray>();
    for (uint8_t i = 0; i < todoCount; i++) {
        JsonObject o = out.add<JsonObject>();
        o["t"] = toUtf8(todos[i].text);
        o["d"] = todos[i].done;
    }
    todosJson = "";
    serializeJson(canon, todosJson);
}

void setMode(Mode m) {
    if (m == mode) return;
    if (mode == SKETCH && sketchStale) saveSketch();  // leaving Draw: keep the drawing now
    penTrackCount = 0;
    scrollBack = 0;
    todoFirst = 0;
    listFirst = 0;
    mode = m;
    saveMode();
    requestViewRedraw();
}

bool applyFrameJson(JsonDocument& doc) {
    JsonArray incoming = doc["rows"].as<JsonArray>();
    if (incoming.isNull()) return false;

    // If the frame is taller than the screen, keep the newest (bottom) rows.
    const int skip = max<int>(0, (int)incoming.size() - TERM_ROWS);
    int index = 0;
    uint8_t count = 0;
    for (JsonVariant v : incoming) {
        if (index++ < skip) continue;
        if (count >= TERM_ROWS) break;
        String line = cleanText(v.as<String>(), false);  // built-in font: ASCII only
        line.replace("\n", "");
        if (line.length() > TERM_COLS) line = line.substring(0, TERM_COLS);
        termRows[count++] = line;
    }
    termRowCount = count;

    JsonArray cursor = doc["cursor"].as<JsonArray>();
    if (!cursor.isNull() && cursor.size() >= 2) {
        termCursorX = min<int>(cursor[0] | 0, TERM_COLS - 1);
        termCursorY = (cursor[1] | 0) - skip;
        if (termCursorY < 0 || termCursorY >= TERM_ROWS) termCursorX = termCursorY = -1;
    } else {
        termCursorX = termCursorY = -1;
    }

    if (mode != TERMINAL) fullRefreshNeeded = true;
    mode = TERMINAL;
    dirty = true;
    lastFrameAt = millis();
    return true;
}

// ============================================================================
// HTTP HANDLERS
// ============================================================================

void sendNoContent() { server.send(204, "text/plain", ""); }

bool readJsonBody(JsonDocument& doc) {
    if (!server.hasArg("plain") || deserializeJson(doc, server.arg("plain"))) {
        server.send(400, "text/plain", "Expected JSON\n");
        return false;
    }
    return true;
}

void handleRoot() {
    // Always fetch a fresh page, so a new firmware's page shows up without a hard refresh.
    server.sendHeader("Cache-Control", "no-cache");
    server.send(200, "text/html", INDEX_HTML);
}

void handleFavicon() { server.send(204, "text/plain", ""); }

void handleFont() {
    server.sendHeader("Cache-Control", "public, max-age=31536000, immutable");
    server.setContentLength(JBM_WOFF2_LEN);
    server.send(200, "font/woff2", "");
    for (size_t off = 0; off < JBM_WOFF2_LEN; off += 4096) {
        server.sendContent((const char*)JBM_WOFF2 + off, min<size_t>(4096, JBM_WOFF2_LEN - off));
    }
}

// GET /screen.bmp - the exact frame last drawn, as a 1-bit BMP (48 KB), so the
// page can show a pixel-true preview of the e-ink screen.
// A 1-bit, 800x480 picture as a BMP. `oneIsInk`: a set bit is black (the
// drawing); otherwise a set bit is white (the canvas).
void sendBmp(const uint8_t* buf, bool oneIsInk = false) {
    const uint32_t rowBytes = W / 8;  // 100, already a multiple of 4
    const uint32_t imageSize = rowBytes * H;
    const uint32_t offset = 14 + 40 + 8;
    const uint32_t fileSize = offset + imageSize;
    uint8_t hdr[offset] = {0};
    auto le16 = [&](int at, uint16_t v) { hdr[at] = v & 0xFF; hdr[at + 1] = v >> 8; };
    auto le32 = [&](int at, uint32_t v) { for (int i = 0; i < 4; i++) hdr[at + i] = (v >> (8 * i)) & 0xFF; };
    hdr[0] = 'B'; hdr[1] = 'M';
    le32(2, fileSize);
    le32(10, offset);
    le32(14, 40);          // BITMAPINFOHEADER
    le32(18, W);
    le32(22, H);           // positive height = bottom-up rows
    le16(26, 1);           // planes
    le16(28, 1);           // 1 bit per pixel
    le32(34, imageSize);
    le32(38, 2835);        // ~72 dpi
    le32(42, 2835);
    le32(46, 2);           // palette entries
    // Palette: index 0 = black, index 1 = white (matches the canvas: 1 = white).
    if (oneIsInk) hdr[54] = hdr[55] = hdr[56] = 0xFF;
    else hdr[58] = hdr[59] = hdr[60] = 0xFF;

    server.sendHeader("Cache-Control", "no-store");
    server.setContentLength(fileSize);
    server.send(200, "image/bmp", "");
    server.sendContent((const char*)hdr, offset);
    const int CHUNK_ROWS = 24;
    static uint8_t chunk[CHUNK_ROWS * 100];
    for (int y = H - 1; y >= 0;) {
        int n = 0;
        while (n < CHUNK_ROWS && y >= 0) {
            memcpy(chunk + n * rowBytes, buf + y * rowBytes, rowBytes);
            n++;
            y--;
        }
        server.sendContent((const char*)chunk, n * rowBytes);
    }
}

void handleScreen() {
    if (!canvas.getBuffer()) {
        server.send(503, "text/plain", "No framebuffer\n");
        return;
    }
    sendBmp(canvas.getBuffer());
}

// GET /sketch.bmp: the drawing on its own (black ink on white), 800x480.
void handleSketchGet() {
    if (!ensureSketch()) {
        server.send(503, "text/plain", "No memory for the drawing\n");
        return;
    }
    sendBmp(sketchBits, true);
}

// POST /sketch {"clear":true} | {"undo":true} | {"open":true}
void handleSketchPost() {
    JsonDocument doc;
    if (!readJsonBody(doc)) return;
    if ((doc["clear"] | false) && clearSketch()) sketchChanged();
    if ((doc["undo"] | false) && undoSketch()) sketchChanged();
    if ((doc["open"] | false) && touchPresent) goMode(SKETCH);
    handleStatus();
}

// POST /sketch/stroke {"points":[x0,y0,x1,y1,...],"erase":false,"join":false}
// A stroke drawn somewhere else (the phone app), in screen pixels. It joins the
// drawing the way a stroke of the pen does: ink only on the paper, and one
// step for Undo. "join" continues the stroke before it, so a long stroke sent
// in pieces is still one Undo.
void handleSketchStroke() {
    JsonDocument doc;
    if (!readJsonBody(doc)) return;
    JsonArray pts = doc["points"].as<JsonArray>();
    const size_t n = pts.size() / 2;
    if (n < 1) {
        server.send(400, "text/plain", "Expected points\n");
        return;
    }
    if (!ensureSketch()) {
        server.send(503, "text/plain", "No memory for the drawing\n");
        return;
    }
    const bool erase = doc["erase"] | false;
    const int16_t r = erase ? ERASER_R : PEN_R;
    if (!(doc["join"] | false)) pushUndo();
    int16_t x0 = pts[0] | 0, y0 = pts[1] | 0;
    inkDisc(x0, y0, r, !erase);
    for (size_t i = 1; i < n; i++) {
        const int16_t x1 = pts[2 * i] | 0, y1 = pts[2 * i + 1] | 0;
        inkLine(x0, y0, x1, y1, r, !erase);
        x0 = x1;
        y0 = y1;
    }
    sketchChanged();
    handleStatus();
}

void handleStatus() {
    readBattery();
    JsonDocument doc;
    doc["ok"] = true;
    doc["device"] = "xteink_x4_pro";
    // What this build can show, so clients can adapt (older builds lack these).
    doc["accents"] = true;   // Latin-1 letters are drawn; no need to fold to ASCII
    doc["captions"] = true;  // POST /text?save=0&captions=1
    JsonObject bj = doc["ble"].to<JsonObject>();
    bj["available"] = (bool)HAVE_BLE;
    bj["on"] = bleEnabled;
    bj["connected"] = (bool)bleConnected;
    doc["host"] = String(HOSTNAME) + ".local";
    doc["controller"] = displayReady ? display.getControllerName() : "none";
    doc["ip"] = WiFi.localIP().toString();
    doc["rssi"] = WiFi.RSSI();
    doc["mode"] = MODE_NAMES[mode];
    doc["cols"] = TERM_COLS;
    doc["rows"] = TERM_ROWS;
    doc["font"] = FAMILY_NAMES[style.family];
    doc["size"] = SIZE_NAMES[style.size];
    doc["center"] = style.center;
    doc["invert"] = style.invert;
    doc["statusBar"] = style.statusBar;
    doc["nav"] = style.nav;
    doc["quick"] = style.quick;
    JsonArray tabsJ = doc["tabs"].to<JsonArray>();
    JsonArray menuJ = doc["menu"].to<JsonArray>();
    for (uint8_t item : MENU_ORDER) {
        if (isView(item) && (tabBits >> item & 1)) tabsJ.add(MENU_KEYS[item]);
        if (menuBits >> item & 1) menuJ.add(MENU_KEYS[item]);
    }
    JsonObject b = doc["battery"].to<JsonObject>();
    b["known"] = batt.known;
    b["pct"] = batt.pct;
    b["charging"] = batt.charging;
    JsonObject t = doc["time"].to<JsonObject>();
    t["valid"] = timeValid();
    t["epoch"] = (uint32_t)time(nullptr);
    t["offset"] = tzOffsetMin;
    t["clock24"] = clock24;
    t["rtc"] = rtc.present();
    doc["todos"] = todoCount;
    JsonObject tm = doc["timer"].to<JsonObject>();
    tm["active"] = timer.active;
    tm["running"] = timer.running;
    tm["finished"] = timer.finished;
    tm["remainingMs"] = timerRemainingMs();
    tm["totalMs"] = timer.totalMs;
    tm["label"] = toUtf8(timer.label);
    JsonObject tc = doc["touch"].to<JsonObject>();
    tc["present"] = touchPresent;
    tc["wake"] = touchCfg.wake;
    tc["flipX"] = touchCfg.flipX;
    tc["flipY"] = touchCfg.flipY;
    tc["dropped"] = touchDropped;
    JsonObject sk = doc["sketch"].to<JsonObject>();
    sk["rev"] = sketchRev;
    sk["strokes"] = true;  // POST /sketch/stroke
    sk["empty"] = sketchLoaded ? sketchEmpty() : !(libraryReady && LittleFS.exists(SKETCH_FILE));
    JsonObject lj = doc["light"].to<JsonObject>();
    lj["present"] = frontlight.present();
    lj["on"] = light.on;
    lj["brightness"] = light.brightness;
    lj["warmth"] = light.warmth;
    JsonObject nj = doc["note"].to<JsonObject>();
    nj["id"] = currentNote;
    nj["rev"] = noteRev;  // changes when the page is swapped for another note
    nj["saved"] = currentNote != 0 && !noteFileStale;
    nj["count"] = libraryCount;
    doc["rev"] = deviceRev;
    doc["todosRev"] = todosRev;
    doc["uptimeS"] = millis() / 1000;
    String body;
    serializeJson(doc, body);
    server.send(200, "application/json", body);
}

void handleFrame() {
    JsonDocument doc;
    if (!readJsonBody(doc)) return;
    if (!applyFrameJson(doc)) {
        server.send(400, "text/plain", "Expected rows array\n");
        return;
    }
    sendNoContent();
}

// POST /text          plain text -> Notes (saved on the device)
// POST /text?save=0   plain text -> shown once, not saved (Ask Claude answers)
//   &captions=1        ... as live captions: lines starting "> " are translations
void handleTextPost() {
    String body = server.hasArg("plain") ? server.arg("plain") : String();
    if (server.arg("save") == "0") setAnswer(body, server.arg("mono") == "1", server.arg("captions") == "1");
    else setNotes(body);
    sendNoContent();
}

void handleTextGet() { server.send(200, "text/plain; charset=utf-8", toUtf8(notes)); }

// Saved notes.
//   GET  /notes            {"current":3,"saved":true,"rev":5,"max":32,"notes":[{"id":3,"title":"...","updated":1765000000,"chars":120}]}
//   POST /notes/save       keep the page in the saved notes
//   POST /notes/new        keep the page, then start a blank one
//   POST /notes/open?id=3  keep the page, then put note 3 on it
//   POST /notes/delete?id=3
// Each answers with the same JSON as GET /notes. GET /text is the page's text.
void sendNotesJson(int code = 200) {
    JsonDocument doc;
    doc["current"] = currentNote;
    doc["saved"] = currentNote != 0 && !noteFileStale;
    doc["rev"] = noteRev;
    doc["max"] = MAX_NOTES;
    doc["ready"] = libraryReady;
    JsonArray arr = doc["notes"].to<JsonArray>();
    for (uint8_t i = 0; i < libraryCount; i++) {
        JsonObject o = arr.add<JsonObject>();
        o["id"] = library[i].id;
        o["title"] = toUtf8(library[i].title);
        o["preview"] = toUtf8(library[i].preview);
        o["updated"] = library[i].updated;
        o["chars"] = library[i].chars;
    }
    String body;
    serializeJson(doc, body);
    server.send(code, "application/json", body);
}

// After the page was swapped from outside: show it.
void showNotesPage() {
    if (mode != NOTES) {
        mode = NOTES;
        saveMode();
    }
    requestViewRedraw();
    lastFrameAt = millis();
}

void handleNotesGet() { sendNotesJson(); }

void handleNotesSave() {
    const bool ok = saveCurrentNote();
    if (ok) requestRedraw();
    sendNotesJson(ok || notes.length() == 0 ? 200 : 507);
}

void handleNotesNew() {
    if (!startNewNote()) {
        sendNotesJson(507);  // the saved notes are full
        return;
    }
    showNotesPage();
    sendNotesJson();
}

void handleNotesOpen() {
    const uint16_t id = (uint16_t)server.arg("id").toInt();
    if (libraryIndex(id) < 0) {
        sendNotesJson(404);
        return;
    }
    if (!openNote(id)) {
        sendNotesJson(507);
        return;
    }
    showNotesPage();
    sendNotesJson();
}

void handleNotesDelete() {
    const uint16_t id = (uint16_t)server.arg("id").toInt();
    const bool wasOpen = id == currentNote;
    if (!deleteNote(id)) {
        sendNotesJson(404);
        return;
    }
    if (wasOpen) showNotesPage();
    else requestRedraw();
    sendNotesJson();
}

void handleTodosGet() { server.send(200, "application/json", todosJson); }

// POST /todos  [{"t":"Buy milk","d":false}, ...]  replaces the whole list
void handleTodosPost() {
    String body = server.hasArg("plain") ? server.arg("plain") : String();
    if (body.length() > MAX_SAVED_BYTES) {
        server.send(413, "text/plain", "Task list too long\n");
        return;
    }
    parseTodos(body);
    saveTodos();
    if (server.arg("show") != "0") {
        if (mode != TODO) {
            mode = TODO;
            saveMode();
            requestViewRedraw();
        } else {
            requestRedraw();
        }
    }
    server.send(200, "application/json", todosJson);
}

// POST /view {"view":"notes"|"todo"|"info"}
void handleView() {
    JsonDocument doc;
    if (!readJsonBody(doc)) return;
    String v = doc["view"] | "";
    if (v == "notes") setMode(NOTES);
    else if (v == "todo") setMode(TODO);
    else if (v == "info") setMode(WAITING);
    else if (v == "timer") goMode(TIMER);
    else if (v == "touch") startTouchTest();
    else if (v == "light") openLight();
    else if (v == "sketch" && touchPresent) goMode(SKETCH);
    sendNoContent();
}

int nameIndex(const char* const* names, uint8_t count, const String& value) {
    for (uint8_t i = 0; i < count; i++)
        if (value.equalsIgnoreCase(names[i])) return i;
    return -1;
}

// POST /style  {"font":"serif","size":"l","center":true,"invert":false,"statusBar":true}
void handleStyle() {
    JsonDocument doc;
    if (!readJsonBody(doc)) return;
    if (doc["font"].is<const char*>()) {
        int i = nameIndex(FAMILY_NAMES, 3, doc["font"].as<String>());
        if (i >= 0) style.family = i;
    }
    if (doc["size"].is<const char*>()) {
        int i = nameIndex(SIZE_NAMES, SIZE_COUNT, doc["size"].as<String>());
        if (i >= 0) style.size = i;
    }
    if (doc["center"].is<bool>()) style.center = doc["center"].as<bool>();
    if (doc["invert"].is<bool>()) style.invert = doc["invert"].as<bool>();
    if (doc["statusBar"].is<bool>()) style.statusBar = doc["statusBar"].as<bool>();
    if (doc["nav"].is<bool>()) style.nav = doc["nav"].as<bool>();
    if (doc["quick"].is<bool>()) style.quick = doc["quick"].as<bool>();
    // "tabs" / "menu": the full list of item keys for each (see MENU_KEYS).
    bool layout = false;
    for (const char* list : {"tabs", "menu"}) {
        if (!doc[list].is<JsonArrayConst>()) continue;
        uint16_t bits = 0;
        for (JsonVariantConst v : doc[list].as<JsonArrayConst>())
            for (uint8_t i = 0; i < MI_COUNT; i++)
                if (v == MENU_KEYS[i]) bits |= 1 << i;
        if (!strcmp(list, "tabs")) tabBits = bits & TABS_DEFAULT;
        else menuBits = bits;
        layout = true;
    }
    if (layout) saveLayout();
    styleChanged();
    handleStatus();
}

// POST /time {"epoch":1795870000,"offset":-300,"clock24":false}
// The page sends this on load so the clock is right even without internet.
void handleTime() {
    JsonDocument doc;
    if (!readJsonBody(doc)) return;
    uint32_t epoch = doc["epoch"] | 0;
    if (doc["offset"].is<int>()) tzOffsetMin = constrain(doc["offset"].as<int>(), -720, 840);
    if (doc["clock24"].is<bool>()) clock24 = doc["clock24"].as<bool>();
    if (epoch > 1700000000) setSystemTime((time_t)epoch);
    saveTime();
    writeRtcFromSystem();
    if (style.statusBar) requestRedraw();
    sendNoContent();
}

void handleRefresh() {
    requestRedraw(true);
    sendNoContent();
}

void startTimer(uint32_t seconds, const String& label) {
    if (mode != TIMER) modeBeforeTimer = (mode == NOTES || mode == TODO || mode == SKETCH) ? mode : NOTES;
    timer = Timer();
    timer.active = timer.running = true;
    timer.totalMs = seconds * 1000UL;
    timer.endMs = millis() + timer.totalMs;
    timer.label = cleanText(label).substring(0, 40);
    mode = TIMER;
    lastTimerSecond = -1;
    requestViewRedraw();
}

void pauseResumeTimer() {
    if (!timer.active || timer.finished) return;
    if (timer.running) {
        timer.remainingMs = timerRemainingMs();
        timer.running = false;
    } else {
        timer.endMs = millis() + timer.remainingMs;
        timer.running = true;
    }
    requestRedraw();
}

void addToTimer(uint32_t add) {
    if (!timer.active || timer.finished) return;
    timer.totalMs += add;
    if (timer.running) timer.endMs += add;
    else timer.remainingMs += add;
    requestRedraw();
}

void cancelTimer() {
    bool wasShowing = mode == TIMER;
    timer = Timer();
    if (wasShowing) {
        mode = modeBeforeTimer;
        requestViewRedraw();
    }
}

// POST /timer {"action":"start","seconds":1500,"label":"Focus"} | {"action":"pause"} |
//             {"action":"resume"} | {"action":"cancel"} | {"action":"add","seconds":60}
void handleTimer() {
    JsonDocument doc;
    if (!readJsonBody(doc)) return;
    String action = doc["action"] | "";
    if (action == "start") {
        uint32_t secs = doc["seconds"] | 0;
        if (secs < 1 || secs > 24UL * 3600) {
            server.send(400, "text/plain", "seconds must be 1..86400\n");
            return;
        }
        startTimer(secs, doc["label"] | "");
    } else if (action == "pause" || action == "resume") {
        if (timer.active && (timer.running == (action == "pause"))) pauseResumeTimer();
    } else if (action == "add" && timer.active && !timer.finished) {
        addToTimer((doc["seconds"] | 60) * 1000UL);
    } else if (action == "cancel") {
        cancelTimer();
    } else {
        server.send(400, "text/plain", "Unknown action\n");
        return;
    }
    handleStatus();
}

// ============================================================================
// TOUCH
// ============================================================================

// Switch views from the reader. Entering the timer remembers where to go back.
void goMode(Mode m) {
    Mode from = isMenuScreen(mode) ? modeBeforeMenu : mode;
    if (m == TIMER && from != TIMER) modeBeforeTimer = (from == NOTES || from == TODO || from == SKETCH) ? from : NOTES;
    if (m == mode) return;
    setMode(m);
}

void openMenu() {
    if (mode == MENU) return;
    if (!isMenuScreen(mode)) modeBeforeMenu = mode;
    setMode(MENU);
}

void closeMenu() { setMode(isMenuScreen(modeBeforeMenu) ? NOTES : modeBeforeMenu); }

void openLight() {
    if (!isMenuScreen(mode)) modeBeforeMenu = mode;
    setMode(LIGHT);
}

void setLight(bool on, int brightness, int warmth) {
    light.on = on;
    if (brightness >= 0) light.brightness = constrain(brightness, 1, 100);
    if (warmth >= 0) light.warmth = constrain(warmth, 0, 100);
    applyLight();
    saveLight();
    if (mode == LIGHT || mode == MENU) requestRedraw();
}

void startTouchTest() {
    if (!isMenuScreen(mode)) modeBeforeMenu = mode;
    touchTestPhase = 0;
    dotCount = 0;
    if (mode == TOUCHTEST) requestRedraw(true);
    else setMode(TOUCHTEST);
}

// Normalized panel coordinates -> screen pixels, with the calibrated flips.
void toScreen(float nx, float ny, int16_t& x, int16_t& y, bool flips = true) {
    x = (int16_t)constrain((int)(nx * W), 0, W - 1);
    y = (int16_t)constrain((int)(ny * H), 0, H - 1);
    if (flips && touchCfg.flipX) x = W - 1 - x;
    if (flips && touchCfg.flipY) y = H - 1 - y;
}

void toggleTodo(uint8_t i) {
    if (i >= todoCount) return;
    todos[i].done = !todos[i].done;
    rebuildTodosJson();
    saveTodos();
    todosRev++;
    requestRedraw();
}

// dir < 0: earlier content (up), dir > 0: later content (down).
void scrollBy(int dir) {
    if (mode == NOTES || mode == ANSWER) {
        const uint8_t step = lastPageLines > 1 ? lastPageLines - 1 : 1;
        const uint8_t maxBack = lastTotalLines > lastPageLines ? lastTotalLines - lastPageLines : 0;
        uint8_t before = scrollBack;
        if (dir > 0) scrollBack = scrollBack > step ? scrollBack - step : 0;
        else scrollBack = min<int>(maxBack, scrollBack + step);
        if (scrollBack != before) requestRedraw();
    } else if (mode == TODO) {
        uint8_t before = todoFirst;
        const uint8_t shown = todoShownEnd > todoFirst ? todoShownEnd - todoFirst : 1;
        if (dir > 0 && todoShownEnd < todoTotal) todoFirst = todoShownEnd;
        else if (dir < 0) todoFirst = todoFirst > shown ? todoFirst - shown : 0;
        if (todoFirst != before) requestRedraw();
    } else if (mode == NOTELIST) {
        const uint8_t items = libraryCount + 1;
        uint8_t before = listFirst;
        if (dir > 0 && listFirst + TILES_PER_PAGE < items) listFirst += TILES_PER_PAGE;
        else if (dir < 0) listFirst = listFirst > TILES_PER_PAGE ? listFirst - TILES_PER_PAGE : 0;
        if (listFirst != before) requestRedraw();
    }
}

void menuAction(uint8_t item) {
    switch (item) {
        case MI_NOTES: goMode(NOTES); break;
        case MI_TASKS: goMode(TODO); break;
        case MI_TIMER: goMode(TIMER); break;
        case MI_DRAW: goMode(SKETCH); break;
        case MI_LIGHT: openLight(); break;
        case MI_SIZE:
            style.size = (style.size + 1) % SIZE_COUNT;
            styleChanged();
            break;
        case MI_REFRESH: closeMenu(); requestRedraw(true); break;
        case MI_INFO: goMode(WAITING); break;
        case MI_TOUCH: startTouchTest(); break;
        case MI_OFF:
            closeMenu();
            powerOffRequested = true;
            powerOffAt = millis();
            break;
    }
}

// The button under a point of the frame on screen, topmost first.
const Hit* hitAt(int16_t x, int16_t y) {
    for (int i = hitCount - 1; i >= 0; i--) {
        const Hit& h = hits[i];
        if (x >= h.x && x < h.x + h.w && y >= h.y && y < h.y + h.h) return &h;
    }
    return nullptr;
}

void actOnHit(const Hit& h, int16_t x) {
    switch (h.kind) {
        case HIT_TODO: toggleTodo(h.arg); break;
        case HIT_TIMER_TOGGLE: pauseResumeTimer(); break;
        case HIT_TIMER_ADD: addToTimer(60000); break;
        case HIT_TIMER_CANCEL: cancelTimer(); break;
        case HIT_TIMER_PRESET: startTimer(h.arg * 60UL, ""); break;
        case HIT_TIMER_AGAIN: {
            uint32_t secs = timer.totalMs / 1000;
            String label = timer.label;
            startTimer(max<uint32_t>(1, secs), label);
            break;
        }
        case HIT_MENU: menuAction(h.arg); break;
        case HIT_NAV:  // arg: the mode the tab opens
            if (h.arg == MENU) {
                if (mode == MENU) closeMenu();
                else openMenu();  // from Light or Edit, goes back up to the menu
            } else if (h.arg == NOTES && mode == NOTES && libraryReady && libraryCount > 0) {
                openNoteList();  // Notes again is a shortcut for "All notes"
            } else {
                goMode((Mode)h.arg);
            }
            break;
        case HIT_MENU_EDIT: setMode(MENUEDIT); break;
        case HIT_EDIT_DONE: setMode(MENU); break;
        case HIT_EDIT_TAB:
        case HIT_EDIT_MENU:
            if (h.kind == HIT_EDIT_TAB) tabBits ^= 1 << h.arg;
            else menuBits ^= 1 << h.arg;
            saveLayout();
            requestRedraw();
            break;
        case HIT_SCROLL: scrollBy(h.arg == 0 ? -1 : 1); break;
        case HIT_NOTE_LIST: openNoteList(); break;
        case HIT_NOTE_SAVE:
            if (saveCurrentNote()) requestRedraw();
            break;
        case HIT_NOTE_NEW:
            if (startNewNote()) {
                if (mode == NOTES) requestViewRedraw();
                else setMode(NOTES);
            }
            break;
        case HIT_NOTE_OPEN:
            if (openNote(h.arg)) setMode(NOTES);
            break;
        case HIT_LIGHT_TOGGLE: setLight(!light.on, -1, -1); break;
        case HIT_LIGHT_DOWN: setLight(true, light.on ? brightnessStep(light.brightness, -1) : light.brightness, -1); break;
        case HIT_LIGHT_UP: setLight(true, light.on ? brightnessStep(light.brightness, 1) : light.brightness, -1); break;
        case HIT_WARM_DOWN: setLight(light.on, -1, light.warmth >= 10 ? light.warmth - 10 : 0); break;
        case HIT_WARM_UP: setLight(light.on, -1, min(100, light.warmth + 10)); break;
        case HIT_LIGHT_BAR:
        case HIT_WARM_BAR: {
            // Tap position on the bar sets the value directly.
            const int16_t tx = h.x + 14 + 4, tw = h.w - 28 - 8;
            int v = constrain((int)((int32_t)(x - tx) * 100 / tw), 0, 100);
            if (h.kind == HIT_LIGHT_BAR) setLight(true, max(1, v), -1);
            else setLight(light.on, -1, v);
            break;
        }
        case HIT_PEN_TOOL:
            if (penTool != h.arg) {
                penTool = h.arg;
                requestRedraw();
            }
            break;
        case HIT_PEN_UNDO:
            if (undoSketch()) sketchChanged();
            break;
        case HIT_PEN_CLEAR:
            if (clearSketch()) sketchChanged();
            break;
    }
}

void onTap(float nx, float ny) {
    int16_t x, y;
    if (mode == TOUCHTEST) {
        int16_t rx, ry;
        toScreen(nx, ny, rx, ry, false);
        // The centered Cancel/Done button, checked in both vertical orientations
        // because phase 0 runs before we know which way is up.
        for (uint8_t i = 0; i < hitCount; i++) {
            const Hit& h = hits[i];
            if (h.kind != HIT_TEST_DONE || rx < h.x || rx >= h.x + h.w) continue;
            if ((ry >= h.y && ry < h.y + h.h) || (H - 1 - ry >= h.y && H - 1 - ry < h.y + h.h)) {
                closeMenu();
                return;
            }
        }
        if (touchTestPhase == 0) {
            // One tap on the top-left target tells us how the digitizer is mounted.
            touchCfg.flipX = rx > W / 2;
            touchCfg.flipY = ry > H / 2;
            saveTouch();
            touchTestPhase = 1;
            dotCount = 0;
            requestRedraw(true);
        }
        toScreen(nx, ny, x, y);
        if (dotCount == TOUCH_DOTS) {
            memmove(dotX, dotX + 1, sizeof(dotX[0]) * (TOUCH_DOTS - 1));
            memmove(dotY, dotY + 1, sizeof(dotY[0]) * (TOUCH_DOTS - 1));
            dotCount--;
        }
        dotX[dotCount] = x;
        dotY[dotCount] = y;
        dotCount++;
        requestRedraw();
        return;
    }
    toScreen(nx, ny, x, y);
    const Hit* h = hitAt(x, y);
    if (!h) return;
    const Hit hit = *h;  // acting can redraw, which rebuilds the list
    deviceRev++;
    actOnHit(hit, x);
}

// The tab bar and its arrows act the moment a finger lands, and so does every
// button on Menu and Light, where a swipe means nothing. Everything else waits
// for the finger to lift, so a swipe that starts on a task stays a swipe.
bool actsOnPress(const Hit& h) {
    return h.kind == HIT_NAV || h.kind == HIT_SCROLL || mode == MENU || mode == LIGHT || mode == MENUEDIT;
}

// Touch-down. True when it pressed a button, so the lift that follows is ignored.
bool onPress(float nx, float ny) {
    if (mode == TOUCHTEST || mode == SKETCH) return false;
    int16_t x, y;
    toScreen(nx, ny, x, y);
    const Hit* h = hitAt(x, y);
    if (!h || !actsOnPress(*h)) return false;
    const Hit hit = *h;
    deviceRev++;
    actOnHit(hit, x);
    return true;
}

void onSwipe(float sx, float sy, float ex, float ey) {
    int16_t x0, y0, x1, y1;
    toScreen(sx, sy, x0, y0);
    toScreen(ex, ey, x1, y1);
    const int dx = x1 - x0, dy = y1 - y0;
    if (mode == MENU || mode == LIGHT || mode == MENUEDIT || mode == SKETCH) return;
    if (mode == TOUCHTEST) {
        if (touchTestPhase == 1) closeMenu();
        return;
    }
    deviceRev++;
    if (abs(dx) > abs(dy)) {
        // Left/right: cycle the reader's views (those on the tab bar or in the
        // menu, plus an answer if there is one). Finger moving left = next.
        Mode cycle[4];
        int n = 0;
        if (viewReachable(MI_NOTES)) cycle[n++] = NOTES;
        if (viewReachable(MI_TASKS)) cycle[n++] = TODO;
        if (viewReachable(MI_TIMER)) cycle[n++] = TIMER;
        if (answer.length()) cycle[n++] = ANSWER;
        if (!n) return;
        int idx = -1;
        for (int i = 0; i < n; i++)
            if (cycle[i] == mode) idx = i;
        int next = dx < 0 ? (idx < 0 ? 0 : (idx + 1) % n) : (idx < 0 ? n - 1 : (idx + n - 1) % n);
        if (cycle[next] == ANSWER) {
            scrollBack = 0;
            mode = ANSWER;
            requestViewRedraw();
        } else {
            goMode(cycle[next]);
        }
        return;
    }
    // Up/down: scroll. Finger moving up shows what comes after.
    scrollBy(dy < 0 ? 1 : -1);
}

// ---- Draw: following the pen ----

bool penIsDown() {
    for (uint8_t i = 0; i < penTrackCount; i++)
        if (penTracks[i].pen) return true;
    return false;
}

void penInk(int16_t x0, int16_t y0, int16_t x1, int16_t y1) {
    const bool pen = penTool == TOOL_PEN;
    inkLine(x0, y0, x1, y1, pen ? PEN_R : ERASER_R, pen);
    inkDirty = true;
    requestRedraw();
}

// One controller frame in Draw: every contact on the glass, in panel units.
//
// Contacts are followed from frame to frame by distance (this controller gives
// no lasting IDs). A contact that lands on the paper while no pen is down
// becomes the pen; when several land at once, the highest one does, since the
// pen tip sits above the hand holding it. Contacts already on the glass, or
// that land while the pen is down, are a resting hand or another finger and
// leave no ink. A lone contact that lands on the tool bar or the tab bar
// presses that button straight away.
void onPenFrame(const TouchEv& ev) {
    if (mode != SKETCH || !ensureSketch()) {
        penTrackCount = 0;
        return;
    }
    const uint8_t n = min<uint8_t>(ev.count, 4);
    int16_t px[4], py[4];
    for (uint8_t i = 0; i < n; i++) toScreen(ev.x[i], ev.y[i], px[i], py[i]);

    // Pair this frame's contacts with the last frame's, closest pairs first.
    int8_t from[4] = {-1, -1, -1, -1};
    bool taken[4] = {false, false, false, false};
    for (;;) {
        int32_t best = (int32_t)PEN_MATCH_PX * PEN_MATCH_PX + 1;
        int8_t bi = -1, bj = -1;
        for (uint8_t i = 0; i < n; i++) {
            if (from[i] >= 0) continue;
            for (uint8_t j = 0; j < penTrackCount; j++) {
                if (taken[j]) continue;
                const int32_t dx = px[i] - penTracks[j].x, dy = py[i] - penTracks[j].y;
                const int32_t d = dx * dx + dy * dy;
                if (d < best) {
                    best = d;
                    bi = i;
                    bj = j;
                }
            }
        }
        if (bi < 0) break;
        from[bi] = bj;
        taken[bj] = true;
    }

    PenTrack next[4];
    uint8_t m = 0;
    bool penAlive = false;
    for (uint8_t i = 0; i < n; i++) {
        if (from[i] < 0) continue;
        const PenTrack& t = penTracks[from[i]];
        if (t.pen) {
            penInk(t.x, t.y, px[i], py[i]);
            penAlive = true;
        }
        next[m++] = {px[i], py[i], t.pen};
    }
    for (uint8_t j = 0; j < penTrackCount; j++)
        if (!taken[j] && penTracks[j].pen) sketchChanged();  // the pen lifted: a stroke is done

    // New contacts, highest on the screen first.
    uint8_t order[4], arrivals = 0;
    for (uint8_t i = 0; i < n; i++)
        if (from[i] < 0) order[arrivals++] = i;
    for (uint8_t a = 1; a < arrivals; a++)
        for (uint8_t b = a; b > 0 && py[order[b]] < py[order[b - 1]]; b--) {
            const uint8_t t = order[b];
            order[b] = order[b - 1];
            order[b - 1] = t;
        }
    bool pressed = false;
    for (uint8_t a = 0; a < arrivals; a++) {
        const uint8_t i = order[a];
        bool pen = false;
        if (!penAlive && py[i] >= sketchTop() && py[i] < sketchBottom()) {
            pen = penAlive = true;
            pushUndo();
            penInk(px[i], py[i], px[i], py[i]);
        } else if (!penAlive && n == 1) {
            pressed = true;
        }
        next[m++] = {px[i], py[i], pen};
    }
    memcpy(penTracks, next, sizeof(PenTrack) * m);
    penTrackCount = m;

    if (pressed) {
        const Hit* h = hitAt(px[order[0]], py[order[0]]);
        if (h) {
            const Hit hit = *h;
            deviceRev++;
            actOnHit(hit, px[order[0]]);
        }
    }
}

// ---- Reading the controller ----
//
// pollTouch() reads the touch controller and queues what happened. On the
// reader it runs on its own task every few milliseconds, so taps and strokes
// keep being read while the main loop draws, serves the page or waits on the
// panel. Only this task talks to the SDK's InputManager; the main loop only
// takes events off the queue.

const uint8_t TOUCH_POLL_MS = 4;  // the GT911 reports about every 10 ms

bool pushTouch(const TouchEv& e) {
    const uint8_t head = touchHead.load(std::memory_order_relaxed);
    const uint8_t next = (head + 1) % TOUCH_RING;
    if (next == touchTail.load(std::memory_order_acquire)) {
        touchDropped = touchDropped + 1;
        return false;
    }
    touchRing[head] = e;
    touchRing[head].at = millis();
    touchHead.store(next, std::memory_order_release);
    return true;
}

bool popTouch(TouchEv& e) {
    const uint8_t tail = touchTail.load(std::memory_order_relaxed);
    if (tail == touchHead.load(std::memory_order_acquire)) return false;
    e = touchRing[tail];
    touchTail.store((tail + 1) % TOUCH_RING, std::memory_order_release);
    return true;
}

// Same scale as the SDK's own taps: 0..1 across the panel's native frame.
void normTouch(uint16_t x, uint16_t y, float& nx, float& ny) {
    const auto& t = BoardConfig::ACTIVE.touch;
    const float w = t.rawMaxX > t.rawMinX ? t.rawMaxX - t.rawMinX : 1;
    const float h = t.rawMaxY > t.rawMinY ? t.rawMaxY - t.rawMinY : 1;
    nx = constrain(x / w, 0.0f, 1.0f);
    ny = constrain(y / h, 0.0f, 1.0f);
}

void pollTouch() {
    input.update();
    static bool wasPen = false, waitLift = false;
    static uint16_t contactSeq = 0;
    static uint8_t lastCount = 0;
    static unsigned long lastStamp = 0;

    const bool pen = penMode.load();
    if (pen != wasPen) {
        // Switching between Draw and the rest with a finger still down (the tap
        // that switched): let that finger go before reading anything new.
        wasPen = pen;
        lastCount = 0;
        lastStamp = 0;
        if (input.isTouchPressed()) {
            input.suppressTouchContact();
            waitLift = true;
        }
    }
    if ((long)(millis() - touchIgnoreUntil) < 0) {
        // e.g. the finger that woke the reader is still down
        if (input.isTouchPressed()) {
            input.suppressTouchContact();
            waitLift = true;
        }
        return;
    }

    TouchEv e{};
    if (input.wasHomeKeyLongPressed()) {
        e.kind = EV_HOME_LONG;
        pushTouch(e);
    }
    if (input.wasHomeKeyTapped()) {
        e.kind = EV_HOME;
        pushTouch(e);
    }

    if (pen) {
        // Draw: every new controller frame, with all of its contacts. The SDK
        // keeps the frame whole even when a second contact (a resting hand)
        // makes it stop reporting taps and drags.
        const InputManager::TouchSnapshot s = input.getTouchSnapshot();
        if (waitLift) {
            if (s.count == 0 && !input.isTouchPressed()) waitLift = false;
            return;
        }
        const unsigned long stamp = s.count ? s.points[0].point.timestamp : 0;
        if (s.count == lastCount && stamp == lastStamp) return;
        lastCount = s.count;
        lastStamp = stamp;
        e = TouchEv{};
        e.kind = EV_FRAME;
        e.count = min<uint8_t>(s.count, 4);
        for (uint8_t i = 0; i < e.count; i++) normTouch(s.points[i].point.x, s.points[i].point.y, e.x[i], e.y[i]);
        pushTouch(e);
        return;
    }
    waitLift = false;

    float a, b, c, d;
    if (input.wasTouchPressedAt(a, b)) {
        if (++contactSeq == 0) contactSeq = 1;
        e = TouchEv{};
        e.kind = EV_DOWN;
        e.contact = contactSeq;
        e.x[0] = a;
        e.y[0] = b;
        pushTouch(e);
    }
    if (input.wasSwipe(a, b, c, d)) {
        e = TouchEv{};
        e.kind = EV_SWIPE;
        e.contact = contactSeq;
        e.x[0] = a;
        e.y[0] = b;
        e.x[1] = c;
        e.y[1] = d;
        pushTouch(e);
    } else if (input.wasTouchTap(a, b)) {
        e = TouchEv{};
        e.kind = EV_TAP;
        e.contact = contactSeq;
        e.x[0] = a;
        e.y[0] = b;
        pushTouch(e);
    }
}

#if __has_include(<freertos/FreeRTOS.h>)
#define HAVE_TOUCH_TASK 1
TaskHandle_t touchTask = nullptr;
std::atomic<bool> touchTaskQuit{false};
volatile bool touchTaskDone = false;

void touchTaskLoop(void*) {
    while (!touchTaskQuit.load()) {
        pollTouch();
        vTaskDelay(pdMS_TO_TICKS(TOUCH_POLL_MS));
    }
    touchTaskDone = true;
    vTaskDelete(nullptr);
}
#else
#define HAVE_TOUCH_TASK 0  // host test: handleTouch() polls inline
#endif

bool touchTaskRunning() {
#if HAVE_TOUCH_TASK
    return touchTask != nullptr;
#else
    return false;
#endif
}

void startTouchTask() {
#if HAVE_TOUCH_TASK
    if (!touchPresent || touchTask) return;
    touchTaskQuit = false;
    touchTaskDone = false;
    // Core 0, beside Wi-Fi, so it runs alongside the main loop on core 1 rather
    // than taking turns with it. The I2C bus is shared with the battery gauge
    // and the clock; the Wire library locks it per transfer.
    if (xTaskCreatePinnedToCore(touchTaskLoop, "touch", 4096, nullptr, 3, &touchTask, 0) != pdPASS) touchTask = nullptr;
    Serial.printf("Touch: %s\n", touchTask ? "read on its own task" : "task failed, read from the loop");
#endif
}

// Stop the task at a point where it isn't using the I2C bus (before sleep).
void stopTouchTask() {
#if HAVE_TOUCH_TASK
    if (!touchTask) return;
    touchTaskQuit = true;
    for (int i = 0; i < 50 && !touchTaskDone; i++) delay(2);
    touchTask = nullptr;
#endif
}

void handleTouch() {
    if (!touchPresent) return;
    penMode.store(mode == SKETCH);
    if (!touchTaskRunning()) pollTouch();
    TouchEv ev;
    while (popTouch(ev)) {
        if (ev.kind != EV_FRAME && millis() - ev.at > TOUCH_STALE_MS) continue;
        switch (ev.kind) {
            case EV_HOME_LONG:
                // Hold Home: frontlight on/off, from anywhere.
                if (frontlight.present()) setLight(!light.on, -1, -1);
                deviceRev++;
                break;
            case EV_HOME:
                if (isMenuScreen(mode)) closeMenu();
                else openMenu();
                deviceRev++;
                break;
            case EV_DOWN:
                if (onPress(ev.x[0], ev.y[0])) actedContact = ev.contact;
                break;
            case EV_SWIPE:
                if (ev.contact != actedContact) onSwipe(ev.x[0], ev.y[0], ev.x[1], ev.y[1]);
                break;
            case EV_TAP:
                if (ev.contact != actedContact) onTap(ev.x[0], ev.y[0]);
                break;
            case EV_FRAME: onPenFrame(ev); break;
        }
        penMode.store(mode == SKETCH);
    }
}

// POST /light {"on":true,"brightness":40,"warmth":60}  (any subset)
void handleLightPost() {
    JsonDocument doc;
    if (!readJsonBody(doc)) return;
    bool on = doc["on"].is<bool>() ? doc["on"].as<bool>() : light.on;
    int b = doc["brightness"].is<int>() ? doc["brightness"].as<int>() : -1;
    int w = doc["warmth"].is<int>() ? doc["warmth"].as<int>() : -1;
    if (b > 0 && !doc["on"].is<bool>()) on = true;  // moving the slider turns it on
    setLight(on, b, w);
    handleStatus();
}

// POST /touch {"wake":true} | {"test":true}
void handleTouchPost() {
    JsonDocument doc;
    if (!readJsonBody(doc)) return;
    if (doc["wake"].is<bool>()) {
        touchCfg.wake = doc["wake"].as<bool>();
        saveTouch();
    }
    if (doc["test"] | false) startTouchTest();
    handleStatus();
}

void handlePowerOff() {
    server.send(200, "text/plain", "Turning off. Press the power button to wake.\n");
    powerOffRequested = true;
    powerOffAt = millis() + 300;  // let the response go out first
}

void handleResetWiFi() {
    server.send(200, "text/plain", "Clearing WiFi settings and rebooting...\n");
    delay(250);
    WiFiManager wm;
    wm.resetSettings();
    ESP.restart();
}

// ============================================================================
// BLUETOOTH (BLE) TEXT LINK
// ============================================================================
// A phone (or a Web Bluetooth page) can show text without Wi-Fi in the loop:
// it goes through the same setAnswer() as POST /text?save=0.
//
// Service 7a3e0001-5c1d-4b8e-9f2a-3c6d8e1f0a42
//   text   ...0002  write / write without response
//          byte 0 = flags: 0x01 start, 0x02 end, 0x04 captions; then UTF-8.
//          A message that fits one write is 0x03 (or 0x07 for captions).
//          Longer ones: 0x01 + part, 0x00 + part ..., 0x02 + last part.
//   status ...0003  read / notify: {"battery":82,"charging":false,"mode":"answer"}
// BLE callbacks run on the Bluetooth task, so they only fill a buffer under a
// mutex; loop() hands the finished text to the display code.

#define BLE_SERVICE_UUID "7a3e0001-5c1d-4b8e-9f2a-3c6d8e1f0a42"
#define BLE_TEXT_UUID    "7a3e0002-5c1d-4b8e-9f2a-3c6d8e1f0a42"
#define BLE_STATUS_UUID  "7a3e0003-5c1d-4b8e-9f2a-3c6d8e1f0a42"

bool bleStarted = false;

#if HAVE_BLE
BLEServer* bleServer = nullptr;
BLECharacteristic* bleStatusChar = nullptr;
SemaphoreHandle_t bleLock = nullptr;
String bleIncoming;         // message being assembled (Bluetooth task)
String blePendingText;      // finished message, waiting for loop()
bool blePending = false, blePendingCaptions = false;
unsigned long bleStatusAt = 0;

class BleServerCb : public BLEServerCallbacks {
    void onConnect(BLEServer*) override { bleConnected = true; }
    void onDisconnect(BLEServer*) override {
        bleConnected = false;
        if (bleEnabled) BLEDevice::startAdvertising();  // let the phone reconnect
    }
};

class BleTextCb : public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic* c) override {
        String v = c->getValue();
        if (v.length() == 0) return;
        const uint8_t flags = (uint8_t)v[0];
        if (xSemaphoreTake(bleLock, pdMS_TO_TICKS(50)) != pdTRUE) return;
        if (flags & 0x01) bleIncoming = "";
        if (bleIncoming.length() + v.length() <= MAX_SAVED_BYTES + 512) bleIncoming += v.substring(1);
        if (flags & 0x02) {
            blePendingText = bleIncoming;
            blePendingCaptions = flags & 0x04;
            blePending = true;
            bleIncoming = "";
        }
        xSemaphoreGive(bleLock);
    }
};

String bleStatusJson() {
    JsonDocument doc;
    doc["battery"] = batt.known ? batt.pct : -1;
    doc["charging"] = batt.charging;
    doc["mode"] = MODE_NAMES[mode];
    String out;
    serializeJson(doc, out);
    return out;
}

void bleStart() {
    if (bleStarted) {
        BLEDevice::startAdvertising();
        return;
    }
    bleLock = xSemaphoreCreateMutex();
    BLEDevice::init("X4 Pro Terminal");
    BLEDevice::setMTU(517);
    bleServer = BLEDevice::createServer();
    bleServer->setCallbacks(new BleServerCb());
    BLEService* svc = bleServer->createService(BLE_SERVICE_UUID);
    BLECharacteristic* text = svc->createCharacteristic(
        BLE_TEXT_UUID, BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
    text->setCallbacks(new BleTextCb());
    bleStatusChar = svc->createCharacteristic(
        BLE_STATUS_UUID, BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
    bleStatusChar->addDescriptor(new BLE2902());
    bleStatusChar->setValue(bleStatusJson());
    svc->start();
    BLEAdvertising* adv = BLEDevice::getAdvertising();
    adv->addServiceUUID(BLE_SERVICE_UUID);
    adv->setScanResponse(true);
    BLEDevice::startAdvertising();
    bleStarted = true;
    Serial.println("BLE: advertising as \"X4 Pro Terminal\"");
}

// Turning it off stops advertising and drops the connection right away; the
// radio stack itself is released at the next restart.
void bleStop() {
    if (!bleStarted) return;
    BLEDevice::stopAdvertising();
    if (bleServer && bleConnected) bleServer->disconnect(bleServer->getConnId());
}

void bleLoop() {
    if (!bleStarted) return;
    if (blePending && xSemaphoreTake(bleLock, 0) == pdTRUE) {
        String t = blePendingText;
        const bool captions = blePendingCaptions;
        blePending = false;
        blePendingText = "";
        xSemaphoreGive(bleLock);
        setAnswer(t, false, captions);
    }
    if (bleConnected && millis() - bleStatusAt > 10000) {
        bleStatusAt = millis();
        bleStatusChar->setValue(bleStatusJson());
        bleStatusChar->notify();
    }
}
#else
void bleStart() {}
void bleStop() {}
void bleLoop() {}
#endif

// POST /ble {"on":true|false}
void handleBlePost() {
    JsonDocument doc;
    if (!readJsonBody(doc)) return;
    if (doc["on"].is<bool>()) {
        bleEnabled = doc["on"].as<bool>();
        saveBle();
        if (bleEnabled) bleStart();
        else bleStop();
    }
    handleStatus();
}

void startServer() {
    server.on("/", HTTP_GET, handleRoot);
    server.on("/favicon.ico", HTTP_GET, handleFavicon);
    server.on("/screen.bmp", HTTP_GET, handleScreen);
    server.on("/sketch.bmp", HTTP_GET, handleSketchGet);
    server.on("/sketch", HTTP_POST, handleSketchPost);
    server.on("/sketch/stroke", HTTP_POST, handleSketchStroke);
    server.on("/jbm.woff2", HTTP_GET, handleFont);
    server.on("/status", HTTP_GET, handleStatus);
    server.on("/frame", HTTP_POST, handleFrame);
    server.on("/text", HTTP_POST, handleTextPost);
    server.on("/text", HTTP_GET, handleTextGet);
    server.on("/notes", HTTP_GET, handleNotesGet);
    server.on("/notes/save", HTTP_POST, handleNotesSave);
    server.on("/notes/new", HTTP_POST, handleNotesNew);
    server.on("/notes/open", HTTP_POST, handleNotesOpen);
    server.on("/notes/delete", HTTP_POST, handleNotesDelete);
    server.on("/todos", HTTP_GET, handleTodosGet);
    server.on("/todos", HTTP_POST, handleTodosPost);
    server.on("/view", HTTP_POST, handleView);
    server.on("/style", HTTP_POST, handleStyle);
    server.on("/time", HTTP_POST, handleTime);
    server.on("/refresh", HTTP_POST, handleRefresh);
    server.on("/power/off", HTTP_POST, handlePowerOff);
    server.on("/timer", HTTP_POST, handleTimer);
    server.on("/touch", HTTP_POST, handleTouchPost);
    server.on("/light", HTTP_POST, handleLightPost);
    server.on("/ble", HTTP_POST, handleBlePost);
    server.on("/reset-wifi", HTTP_GET, handleResetWiFi);
    server.onNotFound([]() { server.send(404, "text/plain", "Not found\n"); });
    server.begin();
    if (MDNS.begin(HOSTNAME)) MDNS.addService("http", "tcp", HTTP_PORT);
    Serial.printf("HTTP server at http://%s/ and http://%s.local/\n", WiFi.localIP().toString().c_str(), HOSTNAME);
}

void startNtp() {
    sntp_set_time_sync_notification_cb(onNtpSync);
    configTime(0, 0, "pool.ntp.org", "time.google.com");
}

void ensureWiFi() {
    if (WiFi.status() == WL_CONNECTED) return;
    Serial.println("WiFi lost; reconnecting");
    WiFi.reconnect();
    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) delay(100);
    if (WiFi.status() == WL_CONNECTED) return;
    showMessage("WiFi lost", "Join this network:", AP_NAME);
    WiFiManager wm;
    wm.setConfigPortalTimeout(300);
    if (!wm.startConfigPortal(AP_NAME)) ESP.restart();
    requestRedraw(true);
    startServer();
}

// ============================================================================
// BUTTONS
// ============================================================================

struct Button {
    uint8_t pin;
    bool down = false;
    bool armed = false;  // ignore a press that started before boot (e.g. the wake press)
    bool longFired = false;
    unsigned long downAt = 0;
};
Button leftBtn{BTN_LEFT}, rightBtn{BTN_RIGHT}, powerBtn{BTN_POWER};

enum Press : uint8_t { PRESS_NONE, PRESS_SHORT, PRESS_LONG };

// Returns SHORT on release of a short press, LONG once when held past holdMs.
Press poll(Button& b, unsigned long holdMs) {
    bool isDown = digitalRead(b.pin) == LOW;
    unsigned long now = millis();
    if (!b.armed) {
        if (!isDown) b.armed = true;
        return PRESS_NONE;
    }
    if (isDown && !b.down) {
        b.down = true;
        b.downAt = now;
        b.longFired = false;
    } else if (isDown && b.down && !b.longFired && holdMs && now - b.downAt >= holdMs) {
        b.longFired = true;
        return PRESS_LONG;
    } else if (!isDown && b.down) {
        b.down = false;
        if (!b.longFired && now - b.downAt > 40) return PRESS_SHORT;
    }
    return PRESS_NONE;
}

void handleButtons() {
    Press p = poll(powerBtn, POWER_HOLD_MS);
    if (p == PRESS_LONG) powerOff();
    if (p == PRESS_SHORT) setMode(mode == TODO ? NOTES : TODO);

    if (poll(rightBtn, 0) == PRESS_SHORT) {
        if (mode == TIMER && timer.finished) cancelTimer();
        else if (mode == TIMER && timer.active) pauseResumeTimer();
        else requestRedraw(true);
    }

    Press l = poll(leftBtn, INFO_HOLD_MS);
    if (l == PRESS_SHORT) {
        style.size = (style.size + 1) % SIZE_COUNT;
        styleChanged();
    } else if (l == PRESS_LONG) {
        if (isMenuScreen(mode)) closeMenu();
        else if (mode == TIMER) cancelTimer();
        else setMode(WAITING);
    }
}

// ============================================================================
// SETUP / LOOP
// ============================================================================

void setup() {
    BoardConfig::holdPowerRails();  // keep the board's power rails on, as CrossPoint does

    Serial.begin(115200);
    delay(200);
    Serial.println("\nXTeInk X4 Pro Terminal");
    const bool wokeFromSleep = esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_UNDEFINED;

    pinMode(BTN_LEFT, INPUT_PULLUP);
    pinMode(BTN_RIGHT, INPUT_PULLUP);
    pinMode(BTN_POWER, INPUT_PULLUP);
    loadState();

    // Battery gauge + RTC share the board's I2C bus.
    battery = new BatteryMonitor();
    BatteryMonitor::loadDesignCapacity();
    rtc.begin();
    loadTimeFromRtc();
    readBattery(true);

    frontlight.begin();
    applyLight();
    Serial.printf("Frontlight: %s\n", frontlight.present() ? "warm/cool" : "none");

    // Touch (GT911) shares the same I2C bus. The SDK powers it and runs its reset.
    input.begin();
    touchPresent = input.hasTouch();
    Serial.printf("Touch: %s\n", touchPresent ? "GT911 ready" : "not found");
    if (!touchPresent && mode == SKETCH) mode = NOTES;  // nothing to draw with
    if (touchPresent && esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT1) {
        Serial.printf("Woke from %s\n", (esp_sleep_get_ext1_wakeup_status() >> BTN_POWER) & 1 ? "power button" : "touch");
    }

    // Pick the panel driver for this unit's batch, then bring up the display.
    if (freeink::applyXteinkDisplayController()) Serial.println("Panel: UltraChip variant detected");
    display.begin();
    displayReady = display.framebufferReady();
    shownFrame = bigBuffer(FRAME_BYTES);
    Serial.printf("Display: %s (%s), async=%d, rtc=%d, battery=%d%%%s, woke=%d\n", display.getControllerName(),
                  displayReady ? "ok" : "no framebuffer", (int)display.supportsAsyncRefresh(), (int)rtc.present(),
                  batt.pct, batt.charging ? " charging" : "", (int)wokeFromSleep);

    // Show saved content straight away, before Wi-Fi is up.
    if (mode != WAITING && displayReady) {
        render();
        pushCanvas(true, false);
    }

    WiFi.mode(WIFI_STA);
    WiFi.setHostname(HOSTNAME);
    WiFi.setSleep(false);

    WiFiManager wm;
    wm.setConfigPortalTimeout(300);
    wm.setAPCallback([](WiFiManager*) { showMessage("WiFi setup", "Join this network:", AP_NAME); });
    if (!wm.autoConnect(AP_NAME)) {
        showMessage("WiFi failed", "Retrying shortly...");
        delay(3000);
        ESP.restart();
    }

    Serial.printf("WiFi connected: %s\n", WiFi.localIP().toString().c_str());
    WiFi.setSleep(false);
    startNtp();
    startServer();
    if (bleEnabled) bleStart();
    requestRedraw(mode == WAITING);
    touchIgnoreUntil = millis() + 400;
    startTouchTask();
}

void loop() {
    server.handleClient();
    bleLoop();
    handleButtons();
    handleTouch();

    if (powerOffRequested && (long)(millis() - powerOffAt) >= 0) powerOff();

    if (ntpJustSynced) {
        ntpJustSynced = false;
        writeRtcFromSystem();
        if (style.statusBar) requestRedraw();
    }

    // Timer tick: redraw once a second while counting, and finish at zero.
    if (timer.active && timer.running) {
        uint32_t left = timerRemainingMs();
        if (left == 0) {
            timer.running = false;
            timer.finished = true;
            timer.remainingMs = 0;
            if (mode != TIMER) {
                modeBeforeTimer = (mode == NOTES || mode == TODO || mode == SKETCH) ? mode : NOTES;
                mode = TIMER;
            }
            requestRedraw(true);
        } else if (mode == TIMER) {
            int sec = (int)((left + 999) / 1000);
            if (sec != lastTimerSecond) {
                lastTimerSecond = sec;
                requestRedraw();
            }
        } else if (navVisible() && (int)((left + 59999) / 60000) != lastNavTimerMin) {
            requestRedraw();  // the countdown on the Timer tab
        }
    }

    // Clock tick.
    struct tm lt;
    if (barVisible() && localNow(lt) && lt.tm_min != lastDrawnMinute) requestRedraw();

    readBattery();
    // Two low readings a minute apart, and never in the first two minutes, so a
    // bad first read from the gauge can't switch the reader straight off.
    if (batt.lowReads >= 2 && millis() > 120000) powerOff("Battery low  -  charge, then press power");

    if (notesUnsaved && millis() - notesChangedAt > 3000) saveNotes();
    // An open saved note follows the page, on the same pause. If the write
    // fails, stop trying until the note changes again.
    if (noteFileStale && millis() - notesChangedAt > 3000 && !saveCurrentNote()) noteFileStale = false;
    // The drawing is kept once the pen has been up for a couple of seconds.
    if (sketchStale && millis() - sketchChangedAt > 2000 && !penIsDown()) saveSketch();

    if (millis() - lastWiFiCheck > WIFI_CHECK_INTERVAL) {
        lastWiFiCheck = millis();
        ensureWiFi();
    }

    updateDisplay();
    noteRefreshDone();
    delay(2);
}
