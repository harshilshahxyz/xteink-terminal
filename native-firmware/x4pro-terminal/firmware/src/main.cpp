/**
 * XTeInk X4 Pro Terminal
 *
 * Port of maddiedreese/xteink-terminal to the Xteink X4 Pro (ESP32-S3).
 *
 * Ways to put text on the e-ink screen:
 *   1. Open http://<device-ip>/ and type. Text streams to the reader as you type.
 *   2. Ask Claude from the same page. The browser calls the API with your own
 *      key and streams the answer onto the reader. The key never touches the device.
 *   3. Run the original tmux bridge (mac-bridge/x4_tmux_bridge.py), which
 *      POSTs terminal frames to /frame. Protocol unchanged.
 *
 * Display bring-up goes through the FreeInk SDK, which holds the X4 Pro's
 * confirmed pinout and picks the right panel driver (SSD1677 / UC8179 /
 * UC8279) for this unit's production batch.
 *
 * Buttons: Right = full refresh (clears ghosting). Left = next text size.
 */

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <WebServer.h>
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
#include <Fonts/FreeMono9pt7b.h>
#include <Fonts/FreeMono12pt7b.h>
#include <Fonts/FreeMono18pt7b.h>
#include <Fonts/FreeMono24pt7b.h>
#include <BoardConfig.h>
#include <EInkDisplay.h>
#include <XteinkDetect.h>

#include "index_html.h"

// ============================================================================
// CONFIGURATION
// ============================================================================

const char* AP_NAME = "X4-Terminal-Setup";
const int HTTP_PORT = 80;

// X4 Pro buttons (active-low, from the FreeInk X4 Pro profile).
// Left (GPIO0) is also the boot strap: holding it while powering on enters
// the ESP32-S3 download mode.
#define BTN_LEFT 0
#define BTN_RIGHT 7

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
    {&FreeMono9pt7b, &FreeMono12pt7b, &FreeMono18pt7b, &FreeMono24pt7b},
};

struct Style {
    uint8_t family = SANS;
    uint8_t size = 1;  // 0..4, "m" by default
    bool center = false;
    bool invert = false;
} style;

const GFXfont* styleFont() { return FONTS[style.family][min<int>(style.size, 3)]; }
uint8_t styleScale() { return style.size >= 4 ? 2 : 1; }  // "huge" = 24pt x2

const int16_t MARGIN_X = 28;
const int16_t MARGIN_Y = 22;

// ============================================================================
// STATE
// ============================================================================

WebServer server(HTTP_PORT);
Preferences prefs;

enum Mode : uint8_t { WAITING, TEXT, TERMINAL };
Mode mode = WAITING;

String text;  // TEXT mode content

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
uint16_t fastCount = 0;
unsigned long lastFrameAt = 0;
const uint16_t FULL_REFRESH_EVERY = 30;  // fast refreshes before a ghost-clearing full one

const unsigned long WIFI_CHECK_INTERVAL = 180000;
unsigned long lastWiFiCheck = 0;

// ============================================================================
// SETTINGS
// ============================================================================

void loadStyle() {
    prefs.begin("x4term", true);
    style.family = min<int>(prefs.getUChar("family", SANS), 2);
    style.size = min<int>(prefs.getUChar("size", 1), SIZE_COUNT - 1);
    style.center = prefs.getBool("center", false);
    style.invert = prefs.getBool("invert", false);
    prefs.end();
}

void saveStyle() {
    prefs.begin("x4term", false);
    prefs.putUChar("family", style.family);
    prefs.putUChar("size", style.size);
    prefs.putBool("center", style.center);
    prefs.putBool("invert", style.invert);
    prefs.end();
}

void styleChanged() {
    saveStyle();
    fullRefreshNeeded = true;
    dirty = true;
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
    // Drop any remaining non-ASCII bytes so they don't render as garbage.
    String out;
    out.reserve(s.length());
    for (size_t i = 0; i < s.length(); i++) {
        uint8_t c = (uint8_t)s[i];
        if (c == '\n' || (c >= 0x20 && c < 0x7F)) out += (char)c;
    }
    return out;
}

// Width in pixels by summing glyph advances for the canvas's current font.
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

// Word-wrap `src` to `maxWidth` pixels with the canvas's current font. Writes
// at most `maxLines` lines into `lines`, keeping the newest ones so the typing
// point stays visible. Returns the number of lines written.
uint8_t wrapText(const String& src, int16_t maxWidth, String* lines, uint8_t maxLines) {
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
            // Next word plus its trailing spaces.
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
        push(line);  // last line of the paragraph (may be empty for blank lines)
        if (nl < 0) break;
        start = nl + 1;
    }

    uint8_t first = count > maxLines ? count - maxLines : 0;
    uint8_t n = count - first;
    for (uint8_t k = 0; k < n; k++) lines[k] = buf[first + k];
    return n;
}

// ============================================================================
// DRAWING
// ============================================================================

uint16_t ink() { return style.invert ? 1 : 0; }
uint16_t paper() { return style.invert ? 0 : 1; }

void drawCentered(const char* s, int16_t y) {
    canvas.setCursor(max<int>(MARGIN_X, (W - textWidth(String(s))) / 2), y);
    canvas.print(s);
}

void drawWaiting() {
    canvas.setTextColor(ink());
    setFontBoth(&FreeSans24pt7b, 1);
    drawCentered("X4 Pro Terminal", 150);
    setFontBoth(&FreeSans12pt7b, 1);
    drawCentered("Open this address in a browser and type:", 225);
    setFontBoth(&FreeSans18pt7b, 1);
    String url = "http://" + WiFi.localIP().toString();
    drawCentered(url.c_str(), 285);
    setFontBoth(&FreeSans9pt7b, 1);
    drawCentered("Right button: full refresh    Left button: text size", 400);
}

void drawText() {
    canvas.setTextColor(ink());
    canvas.setTextWrap(false);
    setFontBoth(styleFont(), styleScale());

    const int16_t lineH = styleFont()->yAdvance * styleScale();
    const int16_t ascent = lineH * 3 / 4;
    const uint8_t MAX_LINES = 24;
    const uint8_t maxLines = (uint8_t)max<int>(1, min<int>((H - 2 * MARGIN_Y) / lineH, MAX_LINES));
    static String lines[MAX_LINES];
    uint8_t n = wrapText(text, W - 2 * MARGIN_X, lines, maxLines);

    // Centered style also centers the block vertically: good for signs.
    int16_t top = MARGIN_Y;
    if (style.center) top = max<int>(MARGIN_Y, (H - n * lineH) / 2);

    int16_t caretX = MARGIN_X, caretY = top;
    for (uint8_t i = 0; i < n; i++) {
        int16_t wpx = textWidth(lines[i]);
        int16_t x = style.center ? (W - wpx) / 2 : MARGIN_X;
        canvas.setCursor(x, top + i * lineH + ascent);
        canvas.print(lines[i]);
        caretX = x + wpx + 3;
        caretY = top + i * lineH;
    }
    // Caret: a thin bar after the last character, for left-aligned writing.
    if (!style.center && caretY + lineH <= H) {
        canvas.fillRect(caretX, caretY + lineH / 8, 2 * styleScale(), lineH * 3 / 4, ink());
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

void render() {
    canvas.fillScreen(paper());
    switch (mode) {
        case WAITING: drawWaiting(); break;
        case TEXT: drawText(); break;
        case TERMINAL: drawTerminal(); break;
    }
}

// Non-blocking: if the panel is still busy with the previous refresh, leave
// `dirty` set and try again next loop. The newest content always wins, and the
// web server keeps answering while the panel refreshes.
void updateDisplay() {
    if (!displayReady || !dirty) return;
    if (display.refreshBusy()) return;

    bool full = fullRefreshNeeded || fastCount >= FULL_REFRESH_EVERY;
    render();
    uint8_t* fb = display.getFrameBuffer();
    if (!fb || !canvas.getBuffer()) return;
    memcpy(fb, canvas.getBuffer(), display.getBufferSize());
    display.displayBufferAsync(full ? EInkDisplay::FULL_REFRESH : EInkDisplay::FAST_REFRESH);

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
    memcpy(display.getFrameBuffer(), canvas.getBuffer(), display.getBufferSize());
    display.displayBuffer(EInkDisplay::FULL_REFRESH);
    fullRefreshNeeded = true;
}

// ============================================================================
// CONTENT
// ============================================================================

void setText(const String& t) {
    String clean = cleanText(t);
    if (mode == TEXT && clean == text) return;
    if (mode != TEXT) fullRefreshNeeded = true;
    text = clean;
    mode = TEXT;
    dirty = true;
    lastFrameAt = millis();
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

void handleRoot() { server.send(200, "text/html", INDEX_HTML); }

void handleStatus() {
    JsonDocument doc;
    doc["ok"] = true;
    doc["device"] = "xteink_x4_pro";
    doc["controller"] = displayReady ? display.getControllerName() : "none";
    doc["ip"] = WiFi.localIP().toString();
    doc["mode"] = mode == TEXT ? "text" : mode == TERMINAL ? "terminal" : "waiting";
    doc["cols"] = TERM_COLS;
    doc["rows"] = TERM_ROWS;
    doc["font"] = FAMILY_NAMES[style.family];
    doc["size"] = SIZE_NAMES[style.size];
    doc["center"] = style.center;
    doc["invert"] = style.invert;
    doc["lastFrameMs"] = lastFrameAt;
    String body;
    serializeJson(doc, body);
    server.send(200, "application/json", body);
}

void handleFrame() {
    if (!server.hasArg("plain")) {
        server.send(400, "text/plain", "Missing JSON body\n");
        return;
    }
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, server.arg("plain"));
    if (err) {
        server.send(400, "text/plain", String("JSON error: ") + err.c_str() + "\n");
        return;
    }
    if (!applyFrameJson(doc)) {
        server.send(400, "text/plain", "Expected rows array\n");
        return;
    }
    sendNoContent();
}

void handleText() {
    setText(server.hasArg("plain") ? server.arg("plain") : String());
    sendNoContent();
}

int nameIndex(const char* const* names, uint8_t count, const String& value) {
    for (uint8_t i = 0; i < count; i++)
        if (value.equalsIgnoreCase(names[i])) return i;
    return -1;
}

// POST /style  {"font":"serif","size":"l","center":true,"invert":false}
// Any subset of fields; unknown values are ignored. Settings persist across reboots.
void handleStyle() {
    JsonDocument doc;
    if (!server.hasArg("plain") || deserializeJson(doc, server.arg("plain"))) {
        server.send(400, "text/plain", "Expected JSON\n");
        return;
    }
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
    styleChanged();
    handleStatus();
}

void handleRefresh() {
    fullRefreshNeeded = true;
    dirty = true;
    sendNoContent();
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
    server.on("/status", HTTP_GET, handleStatus);
    server.on("/frame", HTTP_POST, handleFrame);
    server.on("/text", HTTP_POST, handleText);
    server.on("/style", HTTP_POST, handleStyle);
    server.on("/refresh", HTTP_POST, handleRefresh);
    server.on("/reset-wifi", HTTP_GET, handleResetWiFi);
    server.onNotFound([]() { server.send(404, "text/plain", "Not found\n"); });
    server.begin();
    Serial.printf("HTTP server at http://%s/\n", WiFi.localIP().toString().c_str());
}

void ensureWiFi() {
    if (WiFi.status() == WL_CONNECTED) return;
    Serial.println("WiFi lost; starting setup portal");
    showMessage("WiFi lost", "Join this network:", AP_NAME);
    WiFiManager wm;
    wm.setConfigPortalTimeout(300);
    if (!wm.startConfigPortal(AP_NAME)) ESP.restart();
    mode = WAITING;
    fullRefreshNeeded = true;
    dirty = true;
    startServer();
}

// ============================================================================
// BUTTONS
// ============================================================================

struct Button {
    uint8_t pin;
    bool last = true;
    unsigned long changedAt = 0;
};
Button leftBtn{BTN_LEFT}, rightBtn{BTN_RIGHT};

bool pressed(Button& b) {
    bool level = digitalRead(b.pin);  // active-low
    unsigned long now = millis();
    if (level != b.last && now - b.changedAt > 40) {
        b.last = level;
        b.changedAt = now;
        return level == LOW;
    }
    return false;
}

// ============================================================================
// SETUP / LOOP
// ============================================================================

void setup() {
    BoardConfig::holdPowerRails();  // keep the board's power rails on, as CrossPoint does

    Serial.begin(115200);
    delay(300);
    Serial.println("\nXTeInk X4 Pro Terminal");

    pinMode(BTN_LEFT, INPUT_PULLUP);
    pinMode(BTN_RIGHT, INPUT_PULLUP);
    loadStyle();

    // Pick the panel driver for this unit's batch, then bring up the display
    // first so setup instructions show on screen.
    if (freeink::applyXteinkDisplayController()) {
        Serial.println("Panel: UltraChip variant detected");
    }
    display.begin();
    displayReady = display.framebufferReady();
    Serial.printf("Display: %s (%s), async=%d\n", display.getControllerName(),
                  displayReady ? "ok" : "no framebuffer", (int)display.supportsAsyncRefresh());

    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);

    WiFiManager wm;
    wm.setConfigPortalTimeout(300);
    wm.setAPCallback([](WiFiManager*) { showMessage("WiFi setup", "Join this network:", AP_NAME); });
    if (!wm.autoConnect(AP_NAME)) {
        showMessage("WiFi failed", "Rebooting...");
        delay(3000);
        ESP.restart();
    }

    Serial.printf("WiFi connected: %s\n", WiFi.localIP().toString().c_str());
    WiFi.setSleep(false);
    startServer();
    fullRefreshNeeded = true;
    dirty = true;
}

void loop() {
    server.handleClient();

    if (pressed(rightBtn)) {
        fullRefreshNeeded = true;
        dirty = true;
    }
    if (pressed(leftBtn)) {
        style.size = (style.size + 1) % SIZE_COUNT;
        styleChanged();
    }

    if (millis() - lastWiFiCheck > WIFI_CHECK_INTERVAL) {
        lastWiFiCheck = millis();
        ensureWiFi();
    }

    updateDisplay();
    delay(2);
}
