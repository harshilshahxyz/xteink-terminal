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
 */

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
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
#include <time.h>
#include <sys/time.h>
#include <esp_sntp.h>
#include <esp_sleep.h>
#include <driver/gpio.h>
#include <BoardConfig.h>
#include <EInkDisplay.h>
#include <XteinkDetect.h>
#include <BatteryMonitor.h>
#include <Rtc.h>
#include <PowerManager.h>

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
GFXcanvas1 canvas(W, H);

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
} style;

const GFXfont* styleFont() { return FONTS[style.family][min<int>(style.size, 3)]; }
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

enum Mode : uint8_t { WAITING, NOTES, TODO, ANSWER, TERMINAL, TIMER };
const char* const MODE_NAMES[] = {"waiting", "notes", "todo", "answer", "terminal", "timer"};
Mode mode = WAITING;

String notes;   // persisted
String answer;  // transient text (Ask Claude, Python output); not persisted
bool answerMono = false;  // render the transient text in monospace (Python)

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

void loadState() {
    prefs.begin("x4term", true);
    style.family = min<int>(prefs.getUChar("family", SANS), 2);
    style.size = min<int>(prefs.getUChar("size", 1), SIZE_COUNT - 1);
    style.center = prefs.getBool("center", false);
    style.invert = prefs.getBool("invert", false);
    style.statusBar = prefs.getBool("bar", true);
    tzOffsetMin = prefs.getShort("tz", 0);
    clock24 = prefs.getBool("clock24", false);
    notes = prefs.getString("notes", "");
    String tj = prefs.getString("todos", "[]");
    uint8_t savedMode = prefs.getUChar("mode", NOTES);
    prefs.end();

    parseTodos(tj);
    if (savedMode == TODO) mode = TODO;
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
    prefs.end();
}

void saveMode() {
    if (mode != NOTES && mode != TODO) return;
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

String cleanText(const String& input) {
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
    // Drop any remaining non-ASCII bytes so they don't render as garbage.
    String out;
    out.reserve(s.length());
    for (size_t i = 0; i < s.length(); i++) {
        uint8_t c = (uint8_t)s[i];
        if (c == '\n' || (c >= 0x20 && c < 0x7F)) out += (char)c;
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
uint8_t wrapText(const String& src, int16_t maxWidth, String* lines, uint8_t maxLines, bool keepEnd = true) {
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

    uint8_t first = (keepEnd && count > maxLines) ? count - maxLines : 0;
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
int16_t contentTop() { return barVisible() ? BAR_H + 14 : MARGIN_Y; }

void drawCentered(const String& s, int16_t y) {
    canvas.setCursor(max<int>(MARGIN_X, (W - textWidth(s)) / 2), y);
    canvas.print(s);
}

void drawRight(const String& s, int16_t xRight, int16_t y) {
    canvas.setCursor(xRight - textWidth(s), y);
    canvas.print(s);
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

void drawWaiting() {
    canvas.setTextColor(ink());
    setFontBoth(&FreeSans24pt7b, 1);
    drawCentered("X4 Pro Terminal", 160);
    setFontBoth(&FreeSans12pt7b, 1);
    drawCentered("Open one of these in a browser:", 225);
    setFontBoth(&FreeSans18pt7b, 1);
    drawCentered(String("http://") + HOSTNAME + ".local", 285);
    setFontBoth(&FreeSans12pt7b, 1);
    drawCentered("http://" + WiFi.localIP().toString(), 330);
    setFontBoth(&FreeSans9pt7b, 1);
    drawCentered("Power: switch view / hold to turn off    Right: refresh    Left: text size", 430);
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
    const uint8_t maxLines = (uint8_t)max<int>(1, min<int>((H - top0 - MARGIN_Y) / lineH, MAX_LINES));
    static String lines[MAX_LINES];
    uint8_t n = wrapText(body, W - 2 * MARGIN_X, lines, maxLines);

    // Centered style also centers the block vertically: good for signs.
    const bool center = style.center && !mono;
    int16_t top = top0;
    if (center) top = max<int>(top0, top0 + (H - top0 - MARGIN_Y - n * lineH) / 2);

    int16_t caretX = MARGIN_X, caretY = top;
    for (uint8_t i = 0; i < n; i++) {
        int16_t wpx = textWidth(lines[i]);
        int16_t x = center ? (W - wpx) / 2 : MARGIN_X;
        canvas.setCursor(x, top + i * lineH + ascent);
        canvas.print(lines[i]);
        caretX = x + wpx + 3;
        caretY = top + i * lineH;
    }
    // Caret after the last character while writing notes (not on answers or signs).
    if (mode == NOTES && !style.center && !sleepingRender && caretY + lineH <= H) {
        canvas.fillRect(caretX, caretY + lineH / 8, 2 * styleScale(), lineH * 3 / 4, ink());
    }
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
    const int16_t bottom = H - MARGIN_Y;

    uint8_t left = 0;
    for (uint8_t i = 0; i < todoCount; i++)
        if (!todos[i].done) left++;

    int16_t y = contentTop();
    // Header
    setFontBoth(&FreeSans12pt7b, 1);
    canvas.setCursor(MARGIN_X, y + 20);
    canvas.print("To do");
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
    for (uint8_t k = 0; k < n; k++) {
        const Todo& t = todos[order[k]];
        uint8_t nl = wrapText(t.text, W - MARGIN_X - textX, lines, 3, false);
        int16_t need = max<int>(1, nl) * lineH + 8;
        if (y + need > bottom) {
            setFontBoth(&FreeSans9pt7b, 1);
            drawRight("+" + String(n - k) + " more", W - MARGIN_X, bottom + 4);
            return;
        }
        drawCheckbox(MARGIN_X, y + (lineH - box) / 2, box, t.done);
        for (uint8_t i = 0; i < nl; i++) {
            int16_t baseline = y + i * lineH + ascent;
            canvas.setCursor(textX, baseline);
            canvas.print(lines[i]);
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

void drawTimer() {
    canvas.setTextColor(ink());
    const int16_t top = contentTop();
    const uint32_t left = timerRemainingMs();

    // Label
    setFontBoth(&FreeSans12pt7b, 1);
    String label = timer.label.length() ? timer.label : String("Timer");
    drawCentered(label, top + 34);

    if (timer.finished) {
        setFontBoth(&FreeSansBold24pt7b, 2);
        drawCentered("Time's up", top + 190);
        setFontBoth(&FreeSans12pt7b, 1);
        drawCentered(formatDuration(timer.totalMs) + " done  -  press Right to dismiss", top + 260);
        return;
    }

    // Big digits: JetBrains Mono Bold at 72 pt, drawn at native size so edges stay crisp.
    setFontBoth(&JetBrainsMonoDigits72pt, 1);
    String digits = formatDuration(left);
    drawCentered(digits, top + 210);

    // Progress bar
    const int16_t barW = 520, barH = 14;
    const int16_t bx = (W - barW) / 2, by = top + 262;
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
        line = "Paused  -  press Right to resume";
    } else if (localNow(lt)) {
        time_t endT = time(nullptr) + (time_t)(left / 1000) + (time_t)tzOffsetMin * 60;
        struct tm et;
        gmtime_r(&endT, &et);
        line = "Ends at " + formatTime(et);
    } else {
        line = "Running";
    }
    drawCentered(line, by + 54);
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

void render() {
    canvas.fillScreen(paper());
    if (barVisible() || sleepingRender) drawStatusBar();
    switch (mode) {
        case WAITING: drawWaiting(); break;
        case NOTES: drawText(notes); break;
        case ANSWER: drawText(answer); break;
        case TIMER: drawTimer(); break;
        case TODO: drawTodos(); break;
        case TERMINAL: drawTerminal(); break;
    }
}

bool pushCanvas(bool full, bool async) {
    uint8_t* fb = display.getFrameBuffer();
    if (!fb || !canvas.getBuffer()) return false;
    memcpy(fb, canvas.getBuffer(), display.getBufferSize());
    EInkDisplay::RefreshMode m = full ? EInkDisplay::FULL_REFRESH : EInkDisplay::FAST_REFRESH;
    if (async) display.displayBufferAsync(m);
    else display.displayBuffer(m);
    return true;
}

// Non-blocking: if the panel is still busy with the previous refresh, leave
// `dirty` set and try again next loop. The newest content always wins, and the
// web server keeps answering while the panel refreshes.
void updateDisplay() {
    if (!displayReady || !dirty) return;
    if (display.refreshBusy()) return;
    // The timer redraws every second; clear ghosting every few minutes, not every 40 s.
    const uint16_t fullEvery = mode == TIMER ? 240 : FULL_REFRESH_EVERY;
    bool full = fullRefreshNeeded || fastCount >= fullEvery;
    render();
    if (!pushCanvas(full, true)) return;
    fastCount = full ? 0 : fastCount + 1;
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

[[noreturn]] void powerOff(const char* note = nullptr) {
    Serial.println("Powering off");
    if (notesUnsaved) saveNotes();
    saveMode();

    // Leave the current page on screen with an "off" footer. E-ink keeps the
    // image with no power, so the to-do list stays readable while it sleeps.
    if (displayReady) {
        display.waitRefreshComplete();
        if (mode == ANSWER || mode == TERMINAL || mode == WAITING || mode == TIMER) mode = todoCount ? TODO : NOTES;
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
    freeink::PowerManager::powerDownRailsForSleep();
    freeink::PowerManager::deepSleepUntilPowerButton();
}

// ============================================================================
// CONTENT
// ============================================================================

void setNotes(const String& t) {
    String clean = cleanText(t);
    if (clean.length() > MAX_SAVED_BYTES) clean = clean.substring(clean.length() - MAX_SAVED_BYTES);
    bool changed = clean != notes;
    notes = clean;
    if (changed) {
        notesUnsaved = true;
        notesChangedAt = millis();
    }
    if (mode != NOTES) {
        mode = NOTES;
        saveMode();
        requestRedraw(true);
    } else if (changed) {
        requestRedraw();
    }
    lastFrameAt = millis();
}

void setAnswer(const String& t, bool mono = false) {
    String clean = cleanText(t);
    if (mode == ANSWER && clean == answer && mono == answerMono) return;
    answerMono = mono;
    if (mode != ANSWER) fullRefreshNeeded = true;
    answer = clean;
    mode = ANSWER;
    dirty = true;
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
        o["t"] = t;
        o["d"] = d;
    }
    todosJson = "";
    serializeJson(canon, todosJson);
}

void setMode(Mode m) {
    if (m == mode) return;
    mode = m;
    saveMode();
    requestRedraw(true);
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
        String line = cleanText(v.as<String>());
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

void handleRoot() { server.send(200, "text/html", INDEX_HTML); }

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
void handleScreen() {
    const uint8_t* buf = canvas.getBuffer();
    if (!buf) {
        server.send(503, "text/plain", "No framebuffer\n");
        return;
    }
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
    hdr[58] = hdr[59] = hdr[60] = 0xFF;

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

void handleStatus() {
    readBattery();
    JsonDocument doc;
    doc["ok"] = true;
    doc["device"] = "xteink_x4_pro";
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
    tm["label"] = timer.label;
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
void handleTextPost() {
    String body = server.hasArg("plain") ? server.arg("plain") : String();
    if (server.arg("save") == "0") setAnswer(body, server.arg("mono") == "1");
    else setNotes(body);
    sendNoContent();
}

void handleTextGet() { server.send(200, "text/plain; charset=utf-8", notes); }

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
            requestRedraw(true);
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
    if (mode != TIMER) modeBeforeTimer = (mode == NOTES || mode == TODO) ? mode : NOTES;
    timer = Timer();
    timer.active = timer.running = true;
    timer.totalMs = seconds * 1000UL;
    timer.endMs = millis() + timer.totalMs;
    timer.label = cleanText(label).substring(0, 40);
    mode = TIMER;
    lastTimerSecond = -1;
    requestRedraw(true);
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

void cancelTimer() {
    bool wasShowing = mode == TIMER;
    timer = Timer();
    if (wasShowing) {
        mode = modeBeforeTimer;
        requestRedraw(true);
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
        uint32_t add = (doc["seconds"] | 60) * 1000UL;
        timer.totalMs += add;
        if (timer.running) timer.endMs += add;
        else timer.remainingMs += add;
        requestRedraw();
    } else if (action == "cancel") {
        cancelTimer();
    } else {
        server.send(400, "text/plain", "Unknown action\n");
        return;
    }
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

void startServer() {
    server.on("/", HTTP_GET, handleRoot);
    server.on("/favicon.ico", HTTP_GET, handleFavicon);
    server.on("/screen.bmp", HTTP_GET, handleScreen);
    server.on("/jbm.woff2", HTTP_GET, handleFont);
    server.on("/status", HTTP_GET, handleStatus);
    server.on("/frame", HTTP_POST, handleFrame);
    server.on("/text", HTTP_POST, handleTextPost);
    server.on("/text", HTTP_GET, handleTextGet);
    server.on("/todos", HTTP_GET, handleTodosGet);
    server.on("/todos", HTTP_POST, handleTodosPost);
    server.on("/view", HTTP_POST, handleView);
    server.on("/style", HTTP_POST, handleStyle);
    server.on("/time", HTTP_POST, handleTime);
    server.on("/refresh", HTTP_POST, handleRefresh);
    server.on("/power/off", HTTP_POST, handlePowerOff);
    server.on("/timer", HTTP_POST, handleTimer);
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
        if (mode == TIMER) cancelTimer();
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

    // Pick the panel driver for this unit's batch, then bring up the display.
    if (freeink::applyXteinkDisplayController()) Serial.println("Panel: UltraChip variant detected");
    display.begin();
    displayReady = display.framebufferReady();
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
    requestRedraw(mode == WAITING);
}

void loop() {
    server.handleClient();
    handleButtons();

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
                modeBeforeTimer = (mode == NOTES || mode == TODO) ? mode : NOTES;
                mode = TIMER;
            }
            requestRedraw(true);
        } else if (mode == TIMER) {
            int sec = (int)((left + 999) / 1000);
            if (sec != lastTimerSecond) {
                lastTimerSecond = sec;
                requestRedraw();
            }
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

    if (millis() - lastWiFiCheck > WIFI_CHECK_INTERVAL) {
        lastWiFiCheck = millis();
        ensureWiFi();
    }

    updateDisplay();
    delay(2);
}
