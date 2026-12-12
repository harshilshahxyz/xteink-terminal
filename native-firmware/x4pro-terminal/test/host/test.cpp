// Host test: compiles the real firmware against stubs, drives it, renders PNGs.
#include "../../firmware/src/main.cpp"
#include <cassert>

SerialStub Serial; EspStub ESP; WiFiStub WiFi; MdnsStub MDNS;
BatteryMonitor::Status BatteryMonitor::next;
static unsigned long fakeMs = 0;
unsigned long millis() { return fakeMs; }
int digitalRead(int) { return HIGH; }
size_t Print::print(const String& s) { return write(s.c_str()); }
size_t Print::println(const String& s) { return println(s.c_str()); }

static void dumpCanvas(const char* name);
static void dump(const char* name) {
    render();
    dumpCanvas(name);
}
static void dumpCanvas(const char* name) {
    char path[128]; snprintf(path, sizeof path, "out/%s.pgm", name);
    FILE* f = fopen(path, "wb"); fprintf(f, "P5\n%d %d\n255\n", W, H);
    const uint8_t* b = canvas.getBuffer();
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) fputc((b[y * 100 + x / 8] >> (7 - x % 8)) & 1 ? 255 : 0, f);
    fclose(f);
}
static void post(void (*h)(), const char* body, const char* key = nullptr, const char* val = nullptr) {
    server.args.clear(); if (body) server.args["plain"] = body; if (key) server.args[key] = val; h();
}

int main() {
    Preferences::store()["tz"] = "-300";
    setup();                              // boot path with empty storage
    assert(mode == WAITING);
    dump("1-first-boot");

    post(handleTodosPost, R"([{"t":"Flash new firmware","d":true},{"t":"Test the battery indicator","d":false},{"t":"Post to r/xteink with the demo video and the weather clip","d":false},{"t":"Buy coffee beans","d":false},{"t":"","d":false}])");
    assert(server.lastCode == 200 && mode == TODO && todoCount == 4);  // empty task dropped
    post(handleStyle, R"({"font":"serif","size":"m"})");
    dump("2-tasks-serif-m");

    post(handleTextPost, "Ship the README\nRecord the demo video\n\nCall mom at 6");
    assert(mode == NOTES && notes.startsWith("Ship"));
    post(handleStyle, R"({"font":"sans","size":"l"})");
    dump("3-notes-sans-l");

    BatteryMonitor::next.charging = true; BatteryMonitor::next.percentage = 47; readBattery(true);
    post(handleStyle, R"({"size":"huge","center":true})");
    post(handleTextPost, "In a meeting");
    dump("4-sign-huge-center-charging");

    post(handleStyle, R"({"size":"m","center":false})");
    post(handleTextPost, "What's the weather in Apex?\n\nPartly cloudy, 39 deg now. High near 61 with plenty of sun. Jacket this morning.", "save", "0");
    assert(mode == ANSWER && notes.startsWith("In a meeting"));  // answers don't overwrite notes
    dump("5-answer");

    // Power off: render the sleep screen (stub deep sleep throws to get back here).
    post(handleView, R"({"view":"todo"})");
    try { powerOff(); } catch (int) {}
    dump("6-sleep-screen");
    sleepingRender = false;

    // Persistence across "reboot": reload state from the fake NVS.
    notes = ""; todoCount = 0; loadState();
    assert(todoCount == 4 && notes.startsWith("In a meeting") && mode == TODO);

    // Many tasks: overflow shows "+N more".
    std::string many = "[";
    for (int i = 1; i <= 25; i++) many += std::string(i > 1 ? "," : "") + "{\"t\":\"Task number " + std::to_string(i) + "\",\"d\":" + (i % 4 == 0 ? "true" : "false") + "}";
    many += "]";
    post(handleTodosPost, many.c_str());
    BatteryMonitor::next.charging = false; BatteryMonitor::next.percentage = 9; readBattery(true);
    dump("7-many-tasks");

    // Low battery needs two readings and >2 min uptime.
    BatteryMonitor::next.percentage = 2; readBattery(true);
    assert(batt.lowReads == 1);
    fakeMs = 200000; readBattery(true); assert(batt.lowReads == 2);

    // Oversized task payload is rejected.
    std::string huge(4000, 'x');
    post(handleTodosPost, huge.c_str()); assert(server.lastCode == 413);

    // Clock: 24h formatting.
    clock24 = true; struct tm t{}; t.tm_hour = 9; t.tm_min = 5; assert(formatTime(t) == "09:05");
    clock24 = false; t.tm_hour = 0; assert(formatTime(t) == "12:05 AM"); t.tm_hour = 13; assert(formatTime(t) == "1:05 PM");
    assert(daysFromCivil(1970, 1, 1) == 0 && daysFromCivil(2026, 11, 28) == 20785);

    BatteryMonitor::next.percentage = 80; BatteryMonitor::next.charging = false; readBattery(true);

    // Python output: monospace, not centered, not saved.
    post(handleStyle, R"({"font":"serif","size":"l","center":true})");
    post(handleTextPost, ">>> for i in range(3):\n...     print(i * i)\n0\n1\n4", "save", "0");
    server.args["mono"] = "1"; server.args["save"] = "0"; handleTextPost();
    assert(mode == ANSWER && answerMono);
    dump("8-python");

    // Python indentation on the reader: kept, wrapped with a hanging indent, guides per level.
    {
        CodeLine cl[24]; uint8_t tot = 0;
        uint8_t n = wrapCode(">>> def f(x):\n...     if x:\n... \t\treturn x\n7", 40, cl, 24, 0, &tot);
        assert(n == 4 && tot == 4);
        assert(cl[1].s == "...     if x:" && cl[1].prompt == 4 && cl[1].levels == 1);
        assert(cl[2].s == "...         return x" && cl[2].levels == 2);  // tabs after the prompt become a two-level indent
        assert(cl[3].prompt == 0 && cl[3].levels == 0);
        n = wrapCode("...         result = compute_something(alpha, beta, gamma, delta)", 40, cl, 24, 0, &tot);
        assert(n == 2 && !cl[0].cont && cl[1].cont);
        assert(cl[0].s.startsWith("...         result") && cl[0].s.length() <= 40);
        assert(cl[1].s.startsWith(spaces(cl[1].hang)) && cl[1].hang == 14 && cl[1].s.length() <= 40);
    }
    post(handleStyle, R"({"font":"sans","size":"m","center":false})");
    server.args.clear(); server.args["plain"] =
        ">>> def two_sum(nums: list[int], target: int) -> list[int]:\n"
        "...     seen = {}  # value -> index\n"
        "...     for i, num in enumerate(nums):\n"
        "...         complement = target - num\n"
        "...         if complement in seen and seen[complement] != i and complement is not None:\n"
        "...             return [seen[complement], i]\n"
        "...         seen[num] = i\n"
        "...     return []\n"
        ">>> print(two_sum([2, 7, 11, 15], 9))\n"
        "[0, 1]";
    server.args["mono"] = "1"; server.args["save"] = "0"; handleTextPost();
    dump("8b-python-indent");

    // Timer: start, tick, pause, finish.
    fakeMs = 1000000;
    post(handleTimer, R"({"action":"start","seconds":1500,"label":"Focus"})");
    assert(mode == TIMER && timer.running && timerRemainingMs() == 1500000);
    fakeMs += 263000;  // 4:23 elapsed
    dump("9-timer-running");
    post(handleTimer, R"({"action":"pause"})"); assert(!timer.running);
    uint32_t frozen = timerRemainingMs(); fakeMs += 60000; assert(timerRemainingMs() == frozen);
    dump("10-timer-paused");
    post(handleTimer, R"({"action":"resume"})"); assert(timer.running);
    post(handleTimer, R"({"action":"start","seconds":0})"); assert(server.lastCode == 400);
    fakeMs += 2000000; loop(); assert(timer.finished && mode == TIMER);
    dump("11-timer-done");
    post(handleTimer, R"({"action":"cancel"})"); assert(!timer.active && mode == NOTES);

    // Mirror: /screen.bmp is a valid 1-bit BMP of exactly what's drawn.
    render(); handleScreen();
    assert(server.contentLength == 62 + 48000 && server.streamed.size() == server.contentLength);
    assert(server.streamed[0] == 'B' && server.streamed[1] == 'M');
    // Bottom-up rows: the BMP's last row is the canvas's first row.
    assert(memcmp(server.streamed.data() + 62 + 479 * 100, canvas.getBuffer(), 100) == 0);
    FILE* bf = fopen("out/12-screen.bmp", "wb"); fwrite(server.streamed.data(), 1, server.streamed.size(), bf); fclose(bf);

    // ---- Touch ----
    assert(touchPresent);
    auto tapAt = [](int x, int y) {
        InputManager::tap = true; InputManager::tx = (x + 0.5f) / W; InputManager::ty = (y + 0.5f) / H;
        handleTouch();
    };
    auto swipe = [](int x0, int y0, int x1, int y1) {
        InputManager::swipe = true;
        InputManager::sx = (float)x0 / W; InputManager::sy = (float)y0 / H;
        InputManager::ex = (float)x1 / W; InputManager::ey = (float)y1 / H;
        handleTouch();
    };
    auto tapHit = [&](uint8_t kind, int arg) {
        render();
        for (uint8_t i = 0; i < hitCount; i++)
            if (hits[i].kind == kind && (arg < 0 || hits[i].arg == arg)) {
                tapAt(hits[i].x + hits[i].w / 2, hits[i].y + hits[i].h / 2);
                return;
            }
        fprintf(stderr, "no hit for kind %d arg %d (mode %d)\n", kind, arg, mode); assert(false);
    };

    // Tap a task row to check it off; the page sees todosRev change.
    post(handleStyle, R"({"font":"sans","size":"m","center":false})");
    post(handleTodosPost, R"([{"t":"Buy coffee beans","d":false},{"t":"Call mom at 6","d":false},{"t":"Charge the reader","d":true}])");
    uint32_t rev0 = todosRev;
    tapHit(HIT_TODO, 1);
    assert(todos[1].done && todosRev == rev0 + 1 && todosJson.indexOf("\"Call mom at 6\",\"d\":true") >= 0);
    assert(Preferences::store()["todos"] == std::string(todosJson.c_str()));  // saved
    tapHit(HIT_TODO, 1); assert(!todos[1].done);
    tapAt(400, 330); assert(!todos[0].done && !todos[1].done && mode == TODO);  // empty space: nothing
    dump("13-touch-tasks");

    // Swipe left from Tasks -> Timer presets; tap 25 min.
    swipe(600, 240, 200, 240);
    assert(mode == TIMER && !timer.active);
    dump("14-timer-presets");
    tapHit(HIT_TIMER_PRESET, 25);
    assert(timer.active && timer.running && timer.totalMs == 1500000);
    tapHit(HIT_TIMER_ADD, -1); assert(timer.totalMs == 1560000);
    tapHit(HIT_TIMER_TOGGLE, -1); assert(!timer.running);
    dump("15-timer-touch-paused");
    tapHit(HIT_TIMER_TOGGLE, -1); assert(timer.running);
    tapHit(HIT_TIMER_CANCEL, -1); assert(!timer.active && mode == TODO);

    // Finished: Again restarts the same length.
    post(handleTimer, R"({"action":"start","seconds":300,"label":"Tea"})");
    fakeMs += 400000; loop(); assert(timer.finished);
    dump("16-timer-done-touch");
    tapHit(HIT_TIMER_AGAIN, -1); assert(timer.running && timer.totalMs == 300000 && timer.label == "Tea");
    post(handleTimer, R"({"action":"cancel"})"); assert(mode == TODO);

    // Swipe right from Tasks -> Notes.
    swipe(200, 240, 600, 240); assert(mode == NOTES);

    // Long answer: swipe down to scroll back, up to return.
    std::string longText;
    for (int i = 1; i <= 40; i++) longText += "Line " + std::to_string(i) + " of a long answer from Claude.\n";
    post(handleTextPost, longText.c_str(), "save", "0");
    render(); assert(lastTotalLines > lastPageLines && scrollBack == 0);
    swipe(400, 150, 400, 400); render(); assert(scrollBack == lastPageLines - 1);
    dump("17-answer-scrolled");
    for (int i = 0; i < 5; i++) swipe(400, 150, 400, 400);
    render(); assert(scrollBack == lastTotalLines - lastPageLines);  // clamped at the top
    for (int i = 0; i < 8; i++) swipe(400, 400, 400, 150);
    assert(scrollBack == 0);

    // Arrows in the tab bar scroll the same way.
    render(); assert(navVisible());
    tapHit(HIT_SCROLL, 0); assert(scrollBack == lastPageLines - 1);
    dump("17b-answer-arrows");
    tapHit(HIT_SCROLL, 1); assert(scrollBack == 0);
    render(); for (uint8_t i = 0; i < hitCount; i++) assert(!(hits[i].kind == HIT_SCROLL && hits[i].arg == 1));  // at the end: down disabled

    // Home key -> menu -> Tasks.
    InputManager::home = true; handleTouch();
    assert(mode == MENU && modeBeforeMenu == ANSWER);
    dump("18-menu");
    uint8_t sizeBefore = style.size;
    tapHit(HIT_MENU, MI_SIZE); assert(style.size == (sizeBefore + 1) % SIZE_COUNT && mode == MENU);
    style.size = sizeBefore; saveStyle();
    tapHit(HIT_NAV, MENU); assert(mode == ANSWER);           // Menu tab toggles it closed
    tapHit(HIT_NAV, MENU); assert(mode == MENU);
    tapHit(HIT_NAV, TODO); assert(mode == TODO);             // tabs switch views
    InputManager::home = true; handleTouch(); InputManager::home = true; handleTouch(); assert(mode == TODO);

    // Tab bar: Notes / Tasks / Timer, with the timer countdown on its tab.
    tapHit(HIT_NAV, NOTES); assert(mode == NOTES);
    tapHit(HIT_NAV, TIMER); assert(mode == TIMER && !timer.active);
    tapHit(HIT_TIMER_PRESET, 15); assert(timer.running);
    tapHit(HIT_NAV, TODO); assert(mode == TODO && timer.running);
    render(); assert(lastNavTimerMin == 15);
    fakeMs += 61000; loop(); assert(lastNavTimerMin == 14);  // minute ticked: the tab was redrawn
    dump("18b-tasks-with-timer-tab");
    post(handleTimer, R"({"action":"cancel"})");

    // Hiding the tab bar brings Notes/Tasks/Timer back into the menu.
    post(handleStyle, R"({"nav":false})"); assert(!style.nav);
    openMenu(); render();
    { bool found = false; for (uint8_t i = 0; i < hitCount; i++) found |= hits[i].kind == HIT_MENU && hits[i].arg == MI_TASKS; assert(found); }
    closeMenu();
    post(handleStyle, R"({"nav":true})");

    // Empty notes show a hint instead of a blank page.
    { String saved = notes; notes = ""; mode = NOTES; dump("18c-notes-empty"); notes = saved; mode = TODO; }

    // Touch test: a digitizer mounted upside down in both axes is calibrated by one tap.
    post(handleTouchPost, R"({"test":true})");
    assert(mode == TOUCHTEST && touchTestPhase == 0);
    dump("19-touch-test");
    tapAt(W - 1 - TARGET_X, H - 1 - TARGET_Y);
    assert(touchCfg.flipX && touchCfg.flipY && touchTestPhase == 1);
    assert(abs(dotX[0] - TARGET_X) <= 1 && abs(dotY[0] - TARGET_Y) <= 1);
    tapAt(W - 1 - 520, H - 1 - 300); assert(abs(dotX[1] - 520) <= 1 && abs(dotY[1] - 300) <= 1);
    tapAt(W - 1 - 640, H - 1 - 200);
    dump("20-touch-test-dots");
    assert(Preferences::store()["tflipx"] == "1");
    tapHit(HIT_TEST_DONE, -1); assert(mode == TODO);  // Done button
    // Cancel works before calibration, even with the panel upside down.
    post(handleTouchPost, R"({"test":true})"); render();
    tapAt(400, H - 1 - (H - MARGIN_Y - 26)); assert(mode == TODO);
    touchCfg.flipX = touchCfg.flipY = false;

    // ---- Frontlight ----
    assert(FrontlightManager::duty == 0 && !light.on);  // off by default
    openMenu(); tapHit(HIT_MENU, MI_LIGHT); assert(mode == LIGHT && modeBeforeMenu == TODO);
    dump("21-light-off");
    tapHit(HIT_LIGHT_TOGGLE, -1); assert(light.on && FrontlightManager::duty == 30 && FrontlightManager::warm == 50);
    tapHit(HIT_LIGHT_UP, -1); assert(light.brightness == 40 && FrontlightManager::duty == 40);
    for (int i = 0; i < 6; i++) tapHit(HIT_LIGHT_DOWN, -1);
    assert(light.brightness == 1 && FrontlightManager::duty == 1);  // 30,20,10,5,1,1: fine steps at the dim end
    tapHit(HIT_LIGHT_UP, -1); assert(light.brightness == 5);
    {   // tap three quarters along the brightness bar
        render(); const Hit* b = nullptr;
        for (uint8_t i = 0; i < hitCount; i++) if (hits[i].kind == HIT_LIGHT_BAR) b = &hits[i];
        assert(b); const int tx = b->x + 18, tw = b->w - 36;
        tapAt(tx + tw * 3 / 4, b->y + b->h / 2); assert(abs(light.brightness - 75) <= 1);
    }
    tapHit(HIT_WARM_UP, -1); tapHit(HIT_WARM_UP, -1); assert(light.warmth == 70 && FrontlightManager::warm == 70);
    dump("22-light-on");
    assert(Preferences::store()["lwarm"] == "70");
    InputManager::homeLong = true; handleTouch(); assert(!light.on && FrontlightManager::duty == 0);  // hold Home
    InputManager::homeLong = true; handleTouch(); assert(light.on && FrontlightManager::duty == light.brightness);
    post(handleLightPost, R"({"on":false})"); assert(!light.on && FrontlightManager::duty == 0);
    post(handleLightPost, R"({"brightness":55})"); assert(light.on && light.brightness == 55 && FrontlightManager::duty == 55);
    tapHit(HIT_NAV, MENU); assert(mode == MENU);                 // Menu tab from Light goes up to the menu
    dump("23-menu-with-light");
    InputManager::home = true; handleTouch(); assert(mode == TODO);
    int parkedBefore = FrontlightManager::parked;

    // Tap to wake: the INT line is armed along with the power button.
    post(handleTouchPost, R"({"wake":true})"); assert(touchCfg.wake);
    try { powerOff(); } catch (int c) { assert(c == 43); }
    assert(freeink::PowerManager::armedMask == ((1ULL << 3) | (1ULL << 10)));
    sleepingRender = false;
    try { powerOff("Battery low"); } catch (int c) { assert(c == 42); }  // never on low battery
    assert(FrontlightManager::parked == parkedBefore + 2);  // the light is forced off for sleep
    sleepingRender = false;

    // Wi-Fi setup screen (drawn straight to the panel by showMessage).
    showMessage("WiFi setup", "Join this network:", AP_NAME);
    dumpCanvas("24-wifi-setup");

    // Accented letters: kept as one Latin-1 byte each, UTF-8 again on the way out.
    assert(cleanText("caf\xC3\xA9") == String("caf\xE9"));
    assert(cleanText("\xC2\xBFqu\xC3\xA9?") == String("\xBFqu\xE9?"));
    assert(cleanText("Stra\xC3\x9F" "e \xC3\x86on") == String("Strasse AEon"));     // spelled out
    assert(cleanText("\xE6\x97\xA5 ok") == String(" ok"));                         // CJK dropped
    assert(cleanText("\xC2\xBF" "ma\xC3\xB1" "ana?", false) == String("manana?")); // terminal: ASCII
    assert(toUtf8(String("caf\xE9")) == String("caf\xC3\xA9"));
    setFontBoth(&FreeSans12pt7b, 1);
    assert(textWidth(String("\xE9")) == textWidth(String("e")));
    post(handleStyle, R"({"font":"sans","size":"l","center":false})");
    post(handleTextPost, "Espa\xC3\xB1ol: \xC2\xBF" "D\xC3\xB3nde est\xC3\xA1 la biblioteca?\n"
                         "Fran\xC3\xA7" "ais: o\xC3\xB9 \xC3\xAA" "tes-vous? \xC3\x80 bient\xC3\xB4t, No\xC3\xABl.\n"
                         "Deutsch: Gr\xC3\xBC\xC3\x9F" "e aus K\xC3\xB6ln, sch\xC3\xB6n!\n"
                         "Nordisk: \xC3\x85rhus, \xC3\xB8l, S\xC3\xB8ren.\n"
                         "\xC2\xA1Hola! \xC3\x81\xC3\x89\xC3\x8D\xC3\x93\xC3\x9A \xC3\x91 \xC3\xA1\xC3\xA9\xC3\xAD\xC3\xB3\xC3\xBA\xC3\xB1\xC3\xBC\xC3\xA7");
    assert(mode == NOTES);
    post(handleTextGet, nullptr);
    assert(server.lastBody.indexOf("Espa\xC3\xB1ol") == 0);  // the page gets UTF-8 back
    dump("25-accents-notes");
    post(handleStyle, R"({"font":"serif","size":"m"})");
    dump("25b-accents-serif-m");
    post(handleStyle, R"({"font":"sans","size":"m"})");

    // Captions: original lines, then "> " translations in italics behind a rule.
    post(handleStyle, R"({"font":"sans","size":"m","center":false})");
    post(handleTextPost, "Let's meet at the library on Friday at three.\n> Nos vemos en la biblioteca el viernes a las tres.\n\n"
                         "Can you bring the notes from last week's class?\n> \xC2\xBFPuedes traer los apuntes de la clase de la semana pasada?\n\n"
                         "I still don't understand the part about ...", "save", "0");
    server.args["captions"] = "1"; handleTextPost();
    assert(mode == ANSWER && answerCaptions && !answerMono);
    post(handleStatus, nullptr);
    assert(server.lastBody.indexOf("\"captions\":true") > 0 && server.lastBody.indexOf("\"accents\":true") > 0);
    dump("26-captions");
    // Much more than fits: the newest lines stay on screen, no scroll arrows.
    std::string lots;
    for (int i = 1; i <= 12; i++) lots += "Sentence number " + std::to_string(i) + " is here.\n> Frase n\xC3\xBAmero " + std::to_string(i) + " est\xC3\xA1 aqu\xC3\xAD.\n\n";
    lots += "and the next one is still being ...";
    post(handleTextPost, lots.c_str(), "save", "0"); server.args["captions"] = "1"; handleTextPost();
    dump("26b-captions-overflow");
    assert(lastTotalLines == 0);
    post(handleStyle, R"({"font":"serif","size":"l"})");
    dump("26c-captions-serif-l");
    // Without captions=1 the same text is a plain answer again.
    post(handleTextPost, "plain answer", "save", "0"); assert(!answerCaptions);
    post(handleStyle, R"({"font":"sans","size":"m"})");

    // Bluetooth setting: saved, reported in /status (no BLE stack in the host build).
    post(handleBlePost, R"({"on":true})");
    assert(bleEnabled && server.lastBody.indexOf("\"ble\":{\"available\":false,\"on\":true") > 0);
    bleEnabled = false; loadState(); assert(bleEnabled);   // survives a restart
    post(handleBlePost, R"({"on":false})"); assert(!bleEnabled);

    // Switching views by touch uses a fast refresh, so the reader answers a tap
    // right away; every FULL_REFRESH_EVERY_VIEWS-th switch is a full one.
    post(handleStyle, R"({"nav":true})");
    post(handleView, R"({"view":"notes"})");
    requestRedraw(true); updateDisplay();                      // start from a clean screen
    assert(viewChangesSinceFull == 0);
    for (int i = 1; i <= FULL_REFRESH_EVERY_VIEWS; i++) {
        const int all0 = display.refreshes, full0 = display.fullRefreshes;
        tapHit(HIT_NAV, i % 2 ? TODO : NOTES);                  // Tasks, Notes, Tasks, ...
        assert(mode == (i % 2 ? TODO : NOTES) && dirty);
        updateDisplay();
        assert(display.refreshes == all0 + 1 && !dirty);
        const bool wasFull = display.fullRefreshes == full0 + 1;
        assert(wasFull == (i == FULL_REFRESH_EVERY_VIEWS));     // only the last one is full
    }
    assert(viewChangesSinceFull == 0);
    // Text arriving for another view is a view change too (fast), not a full flash.
    {
        const int full0 = display.fullRefreshes;
        post(handleTextPost, "hello");  updateDisplay(); assert(mode == NOTES);
        post(handleTextPost, "an answer", "save", "0"); updateDisplay(); assert(mode == ANSWER);
        assert(display.fullRefreshes == full0);
        // An explicit refresh request is still a full one.
        post(handleRefresh, ""); updateDisplay(); assert(display.fullRefreshes == full0 + 1);
    }

    // ---- Saved notes: Save, "+", the tiles, and reopening a note to carry on ----
    {
        post(handleStyle, R"({"font":"sans","size":"m","center":false,"nav":true})");
        post(handleTextPost, "Groceries\nFresh coriander, two lemons, rice");
        assert(mode == NOTES && currentNote == 0 && libraryCount == 0);
        dump("27-notes-save-button");                    // Save is offered; nothing saved yet
        tapHit(HIT_NOTE_SAVE, 0);
        assert(libraryCount == 1 && currentNote != 0 && !noteFileStale);
        const uint16_t groceries = currentNote;
        assert(LittleFSStub::files().count(notePath(groceries).s) == 1);
        dump("27b-notes-saved");

        // A saved note that is open follows the page after the usual pause.
        post(handleTextPost, "Groceries\nFresh coriander, two lemons, rice, yogurt");
        assert(noteFileStale);
        fakeMs += 4000; loop();
        assert(!noteFileStale && LittleFSStub::files()[notePath(groceries).s].find("yogurt") != std::string::npos);

        // "+" keeps the page and starts a blank one.
        const uint32_t rev0 = noteRev;
        tapHit(HIT_NOTE_NEW, 0);
        assert(mode == NOTES && notes.length() == 0 && currentNote == 0 && noteRev == rev0 + 1 && libraryCount == 1);
        dump("28-new-note");

        // An unsaved page is kept, not thrown away, when another note is opened.
        post(handleTextPost, "Call Nani at half past seven");
        dump("28b-note-not-saved-yet");
        tapHit(HIT_NOTE_LIST, 0);                         // "All notes"
        assert(mode == NOTELIST && libraryCount == 2 && currentNote == library[0].id);  // the page joined them
        dump("29-saved-notes");
        tapHit(HIT_NOTE_OPEN, groceries);
        assert(mode == NOTES && currentNote == groceries && notes.startsWith("Groceries") && libraryCount == 2);
        assert(library[0].title.startsWith("Call Nani"));  // the page that was kept is the newest
        const uint16_t nani = library[0].id;

        // The same over HTTP, as the app and the control page use it.
        post(handleNotesGet, nullptr);
        assert(server.lastCode == 200 && server.lastBody.indexOf("\"current\":" + String((int)groceries)) > 0);
        assert(server.lastBody.indexOf("\"title\":\"Call Nani at half past seven\"") > 0);
        assert(server.lastBody.indexOf("\"title\":\"Groceries\",\"preview\":\"Fresh coriander, two lemons, rice, yogurt\"") > 0);
        post(handleNotesOpen, nullptr, "id", String((int)nani).c_str());
        assert(server.lastCode == 200 && currentNote == nani && notes.startsWith("Call Nani"));
        post(handleNotesOpen, nullptr, "id", "999"); assert(server.lastCode == 404);
        post(handleNotesNew, nullptr);
        assert(server.lastCode == 200 && notes.length() == 0 && currentNote == 0);
        post(handleStatus, nullptr);
        assert(server.lastBody.indexOf("\"note\":{\"id\":0,") > 0 && server.lastBody.indexOf("\"count\":2") > 0);

        // Emptying the page lets go of the saved note; its copy keeps the text.
        post(handleNotesOpen, nullptr, "id", String((int)nani).c_str());
        post(handleTextPost, "");
        assert(currentNote == 0 && libraryCount == 2 && LittleFSStub::files()[notePath(nani).s] == "Call Nani at half past seven");

        // The saved notes and the open one survive a restart.
        post(handleNotesOpen, nullptr, "id", String((int)groceries).c_str());
        fakeMs += 4000; loop();
        libraryCount = 0; currentNote = 0; notes = ""; loadState();
        assert(libraryCount == 2 && currentNote == groceries && notes.startsWith("Groceries"));

        // Delete: the open note leaves a blank page behind.
        post(handleNotesDelete, nullptr, "id", String((int)groceries).c_str());
        assert(server.lastCode == 200 && libraryCount == 1 && currentNote == 0 && notes.length() == 0);
        assert(LittleFSStub::files().count(notePath(groceries).s) == 0);

        // More notes than one screen of tiles: the list pages with the arrows.
        for (int i = 1; i <= 9; i++) {
            static const char* const samples[] = {
                "Weekend\nFarmers market, a long walk, fix the bike.",
                "Meeting moved to four thirty, send the deck before then.",
                "Books to read next\nThe one about bridges, and the short one on habits.",
                "Gift ideas\nA good kettle, wool socks, the blue notebook.",
                "Recipe: dal\nRed lentils, turmeric, ghee, cumin, garlic, lemon at the end.",
                "Packing list\nCharger, passport, the grey jumper, headphones.",
                "Questions for the landlord\nWhen is the boiler serviced? Can we paint?",
                "Run log\nTuesday 5 km easy. Thursday hills. Sunday long.",
                "Remind me to water the plants on Friday.",
            };
            const std::string body = samples[i - 1];
            post(handleTextPost, body.c_str());
            post(handleNotesNew, nullptr);
        }
        assert(libraryCount == 10);
        post(handleTextPost, "Still writing this one");
        tapHit(HIT_NAV, NOTES); assert(mode == NOTELIST && listFirst == 0 && libraryCount == 11);  // Notes again: a shortcut for All notes
        dump("29b-saved-notes-many");
        tapHit(HIT_SCROLL, 1); assert(listFirst == TILES_PER_PAGE);
        dump("29c-saved-notes-page-2");
        tapHit(HIT_NAV, NOTES); assert(mode == NOTES);        // Notes from the tiles: back to the page

        // With the touch buttons switched off, the Notes page has no bar and no hits.
        post(handleStyle, R"({"nav":false})");
        render(); assert(!noteBarVisible() && hitCount == 0);
        post(handleStyle, R"({"nav":true})");
        render(); assert(noteBarVisible());

        // Without file storage the reader still works as one note.
        LittleFSStub::mounts() = false; loadLibrary();
        assert(!libraryReady && libraryCount == 0);
        post(handleTextPost, "No storage, still fine"); assert(notes.startsWith("No storage"));
        post(handleNotesSave, nullptr); assert(server.lastCode == 507);
        render();
        LittleFSStub::mounts() = true; loadLibrary(); assert(libraryReady && libraryCount == 11);
    }

    // ---- Touch: buttons that act on touch-down, and the event queue ----
    {
        post(handleStyle, R"({"nav":true})");
        post(handleTodosPost, R"([{"t":"Buy coffee beans","d":false},{"t":"Call mom at 6","d":false}])");
        assert(mode == TODO);
        auto centerOf = [&](uint8_t kind, int arg, float& nx, float& ny) {
            render();
            for (uint8_t i = 0; i < hitCount; i++)
                if (hits[i].kind == kind && (arg < 0 || hits[i].arg == arg)) {
                    nx = (hits[i].x + hits[i].w / 2 + 0.5f) / W; ny = (hits[i].y + hits[i].h / 2 + 0.5f) / H;
                    return;
                }
            assert(false);
        };
        // A tab acts as the finger lands. The lift is the same touch, so it doesn't toggle the menu shut again.
        TouchEv e{}; e.kind = EV_DOWN; e.contact = 900;
        centerOf(HIT_NAV, MENU, e.x[0], e.y[0]);
        pushTouch(e); handleTouch(); assert(mode == MENU);
        e.kind = EV_TAP; pushTouch(e); handleTouch(); assert(mode == MENU);
        closeMenu(); assert(mode == TODO);
        // A task waits for the lift, so a swipe can start on it.
        e = TouchEv{}; e.kind = EV_DOWN; e.contact = 901;
        centerOf(HIT_TODO, 0, e.x[0], e.y[0]);
        pushTouch(e); handleTouch(); assert(!todos[0].done);
        e.kind = EV_TAP; pushTouch(e); handleTouch(); assert(todos[0].done);
        e.contact = 902; e.kind = EV_DOWN; pushTouch(e); e.kind = EV_SWIPE; e.x[1] = e.x[0] - 0.4f; e.y[1] = e.y[0];
        pushTouch(e); handleTouch(); assert(todos[0].done && mode == TIMER);  // swiped to the next view, task untouched
        // A full queue drops the newest events and counts them; it never overwrites ones not read yet.
        const uint32_t dropped0 = touchDropped;
        TouchEv idle{}; idle.kind = EV_FRAME;  // a no-contact frame outside Draw does nothing
        for (int i = 0; i < TOUCH_RING + 5; i++) pushTouch(idle);
        assert(touchDropped == dropped0 + 6);
        handleTouch(); TouchEv left; assert(!popTouch(left));
    }

    // ---- Quick refresh: a small change goes out as a window of the rows that changed ----
    {
        EInkDisplay::controller = "UC8279";
        post(handleStyle, R"({"nav":true,"quick":true,"invert":false})");
        assert(server.lastBody.indexOf("\"quick\":true") > 0);
        post(handleTodosPost, R"([{"t":"Buy coffee beans","d":false},{"t":"Call mom at 6","d":false},{"t":"Charge the reader","d":false}])");
        updateDisplay(); assert(!dirty && shownValid);
        // Nothing new on screen: no refresh at all.
        int r0 = display.refreshes; requestRedraw(); updateDisplay(); assert(display.refreshes == r0 && !dirty);
        // Ticking a task: a window around the rows that changed (the count, and the done task moving
        // below the open ones), not the whole panel.
        int w0 = display.windows; tapHit(HIT_TODO, 1); updateDisplay();
        assert(display.windows == w0 + 1 && display.refreshes == r0 + 1);
        assert(display.winY >= BAR_H && display.winH <= 160 && display.winX % 8 == 0 && display.winW % 8 == 0);
        assert(memcmp(shownFrame, canvas.getBuffer(), FRAME_BYTES) == 0);  // the panel now matches the canvas
        // A new view is most of the screen: the whole panel, in the background.
        w0 = display.windows; tapHit(HIT_NAV, NOTES); updateDisplay(); assert(display.windows == w0 && mode == NOTES);
        // A running timer stays on the background refresh between seconds.
        tapHit(HIT_NAV, TIMER); updateDisplay(); tapHit(HIT_TIMER_PRESET, 5); updateDisplay();
        w0 = display.windows; r0 = display.refreshes;
        fakeMs += 1000; loop(); assert(display.refreshes == r0 + 1 && display.windows == w0);
        cancelTimer(); updateDisplay();
        // The setting turns it off, and other panels don't use it.
        tapHit(HIT_NAV, TODO); updateDisplay();
        post(handleStyle, R"({"quick":false})"); updateDisplay();
        assert(server.lastBody.indexOf("\"quick\":false") > 0);
        style.quick = true; loadState(); assert(!style.quick);  // kept across a restart
        w0 = display.windows; tapHit(HIT_TODO, 0); updateDisplay(); assert(display.windows == w0);
        post(handleStyle, R"({"quick":true})"); updateDisplay();
        EInkDisplay::controller = "SSD1677";
        tapHit(HIT_TODO, 0); updateDisplay(); assert(display.windows == w0);
        EInkDisplay::controller = "UC8279";
    }

    // ---- Draw: ink from a stylus, a resting hand, the tools, and keeping the drawing ----
    {
        post(handleStyle, R"({"nav":true,"quick":true,"statusBar":true})");
        post(handleView, R"({"view":"todo"})"); updateDisplay();
        LittleFSStub::files().erase("/sketch.bin");
        tapHit(HIT_NAV, SKETCH); assert(mode == SKETCH);  // the Draw tab
        handleTouch(); assert(penMode);
        updateDisplay();
        dump("30-draw-empty");
        auto frame = [](std::initializer_list<std::pair<int, int>> pts) { InputManager::contacts(pts); handleTouch(); };
        auto inkAt = [](int x, int y) { return (sketchBits[y * 100 + x / 8] >> (7 - x % 8)) & 1; };
        auto press = [&](uint8_t kind, int arg) {
            render();
            for (uint8_t i = 0; i < hitCount; i++)
                if (hits[i].kind == kind && (arg < 0 || hits[i].arg == arg)) {
                    frame({{hits[i].x + hits[i].w / 2, hits[i].y + hits[i].h / 2}});
                    frame({});
                    return;
                }
            fprintf(stderr, "no hit for kind %d arg %d (mode %d)\n", kind, arg, mode); assert(false);
        };
        assert(sketchEmpty() && sketchTop() > BAR_H + PEN_BAR_H && sketchBottom() == H - NAV_H);

        // A stroke: the pen lands, moves, lifts. Ink fills the gap between frames.
        frame({{100, 200}}); assert(inkAt(100, 200) && penIsDown() && undoCount == 1);
        frame({{160, 230}}); frame({{220, 200}});
        assert(inkAt(130, 215) && inkAt(190, 215) && inkAt(220, 200));
        frame({}); assert(!penIsDown() && sketchStale);
        // It reaches the panel as a window of just the rows the stroke covers, with no flash. That
        // holds for the very first stroke on an empty page too: nothing else on the paper changes.
        int w0 = display.windows, f0 = display.fullRefreshes;
        updateDisplay();
        assert(display.windows == w0 + 1 && display.fullRefreshes == f0);
        assert(display.winY >= 200 - PEN_R - 1 && display.winY + display.winH <= 230 + PEN_R + 2);
        assert(display.winX <= 96 && display.winX + display.winW >= 224);
        // From then on, just the rows the pen went over.
        frame({{300, 300}}); frame({{340, 320}}); frame({}); updateDisplay();
        assert(display.windows == w0 + 2 && display.winY >= 300 - PEN_R - 1 && display.winY + display.winH <= 320 + PEN_R + 2);
        press(HIT_PEN_UNDO, -1); updateDisplay(); assert(!inkAt(320, 310));
        // The clock ticks over while the pen is moving: the ink still goes out on its own, over
        // just its rows, and the clock follows in a refresh of its own.
        {
            tzOffsetMin += 1;  // a new minute on the status bar
            frame({{420, 360}}); frame({{460, 370}}); frame({});
            const int wb = display.windows;
            updateDisplay();
            assert(display.windows == wb + 1 && display.winY >= 360 - PEN_R - 1 && display.winY + display.winH <= 370 + PEN_R + 2);
            assert(dirty);  // the clock hasn't been sent yet
            updateDisplay();
            assert(display.windows == wb + 2 && display.winY + display.winH <= sketchTop() && !dirty);
            assert(memcmp(shownFrame, canvas.getBuffer(), FRAME_BYTES) == 0);
            tzOffsetMin -= 1;
            press(HIT_PEN_UNDO, -1); updateDisplay(); updateDisplay();
        }

        // A resting hand: the pen is down first, then the hand lands below it. Only the pen leaves ink.
        frame({{300, 250}}); frame({{300, 250}, {360, 400}}); frame({{340, 260}, {362, 402}}); frame({{380, 270}, {365, 405}});
        assert(inkAt(340, 260) && inkAt(380, 270) && !inkAt(360, 400) && !inkAt(365, 405));
        // The pen lifts with the hand still down: the hand draws nothing. The pen lands again: a new stroke.
        frame({{366, 406}}); assert(!penIsDown() && !inkAt(366, 406));
        frame({{366, 407}, {450, 260}}); assert(penIsDown() && inkAt(450, 260));
        frame({{367, 407}, {480, 280}}); frame({{367, 407}}); frame({});
        assert(inkAt(465, 270) && !inkAt(367, 407));
        // Pen and hand land in the same frame: the higher contact is the pen.
        frame({{520, 380}, {500, 250}}); assert(inkAt(500, 250) && !inkAt(520, 380)); frame({});
        // A jump too far for one frame is another contact, not a line across the page.
        frame({{600, 200}}); frame({{780, 400}}); assert(inkAt(600, 200) && !inkAt(690, 300)); frame({});
        // Nothing lands on the tool bar or the tab bar.
        frame({{50, sketchTop() + 3}}); frame({{50, sketchTop() - 20}}); frame({});
        assert(!inkAt(50, sketchTop() - 20) && !inkAt(50, sketchTop() - 1));
        dump("31-draw-strokes");

        // Eraser rubs out; Undo puts it back. Clear empties the page, and Undo brings it back too.
        press(HIT_PEN_TOOL, TOOL_ERASER); assert(penTool == TOOL_ERASER && mode == SKETCH);
        frame({{160, 230}}); frame({}); assert(!inkAt(160, 230) && inkAt(100, 200));
        press(HIT_PEN_UNDO, -1); assert(inkAt(160, 230));
        press(HIT_PEN_TOOL, TOOL_PEN); assert(penTool == TOOL_PEN);
        press(HIT_PEN_CLEAR, -1); assert(sketchEmpty());
        updateDisplay();
        {   // The first stroke after Clear is as quick as any other: a window of just its rows.
            frame({{200, 300}}); frame({{200, 340}}); frame({});
            const int wb = display.windows;
            updateDisplay();
            assert(display.windows == wb + 1 && display.winY >= 300 - PEN_R - 1 && display.winY + display.winH <= 340 + PEN_R + 2);
            press(HIT_PEN_UNDO, -1); assert(sketchEmpty());
        }
        press(HIT_PEN_UNDO, -1); assert(!sketchEmpty() && inkAt(100, 200));
        // Two fingers on the tool bar together press nothing.
        frame({{50, penBarTop() + 20}, {600, penBarTop() + 20}}); frame({}); assert(penTool == TOOL_PEN);

        // Kept on the reader once the pen has been up a couple of seconds, and back after a restart.
        // The file is compressed: a few strokes come to well under a kilobyte, not 48 KB.
        fakeMs += 2500; loop();
        const std::string& file = LittleFSStub::files()["/sketch.bin"];
        assert(!sketchStale && file.size() > 8 && file.size() < 1500 && file.compare(0, 4, "SKZ1") == 0);
        std::vector<uint8_t> drawn(sketchBits, sketchBits + FRAME_BYTES);
        memset(sketchBits, 0, FRAME_BYTES); sketchLoaded = false; ensureSketch();
        assert(memcmp(drawn.data(), sketchBits, FRAME_BYTES) == 0);
        // Round trip of an awkward drawing: every other byte inked, short gaps, long blank runs, the last byte.
        {
            std::vector<uint8_t> pattern(FRAME_BYTES, 0);
            for (uint32_t i = 0; i < 9000; i += 2) pattern[i] = 0xA5;
            for (uint32_t i = 20000; i < 20300; i++) pattern[i] = (i % 7) ? 0xFF : 0;
            for (uint32_t i = 30000; i < 30040; i += 5) pattern[i] = 0x81;
            pattern[FRAME_BYTES - 1] = 0x01;
            memcpy(sketchBits, pattern.data(), FRAME_BYTES); saveSketch();
            memset(sketchBits, 0xEE, FRAME_BYTES); sketchLoaded = false; ensureSketch();
            assert(memcmp(pattern.data(), sketchBits, FRAME_BYTES) == 0);
            // A damaged file loads as a blank page, not noise.
            LittleFSStub::files()["/sketch.bin"].resize(40);
            sketchLoaded = false; ensureSketch(); assert(sketchEmpty());
            memcpy(sketchBits, drawn.data(), FRAME_BYTES); saveSketch();
        }
        mode = NOTES; loadState(); assert(mode == SKETCH);  // Draw is where it starts again

        // The page: status, the drawing as a picture (black ink on white), and Clear/Undo.
        handleStatus();
        assert(server.lastBody.indexOf("\"mode\":\"sketch\"") > 0 && server.lastBody.indexOf("\"empty\":false") > 0);
        handleSketchGet();
        assert(server.contentLength == 62 + FRAME_BYTES && server.streamed.size() == server.contentLength);
        assert((uint8_t)server.streamed[54] == 0xFF && (uint8_t)server.streamed[58] == 0);  // 0 = white, 1 = black
        assert(memcmp(server.streamed.data() + 62 + (479 - 200) * 100, sketchBits + 200 * 100, 100) == 0);
        { FILE* bf = fopen("out/31b-drawing.bmp", "wb"); fwrite(server.streamed.data(), 1, server.streamed.size(), bf); fclose(bf); }
        post(handleSketchPost, R"({"clear":true})"); assert(sketchEmpty());
        post(handleSketchPost, R"({"undo":true})"); assert(!sketchEmpty());

        // A stroke from the phone: ink on the paper, one Undo, and a long
        // stroke sent in two pieces is still one Undo.
        {
            post(handleSketchPost, R"({"clear":true})"); assert(sketchEmpty());
            const uint32_t before = sketchRev;
            const int16_t y = sketchTop() + 40;
            char stroke[96];
            snprintf(stroke, sizeof stroke, "{\"points\":[100,%d,300,%d]}", y, y);
            post(handleSketchStroke, stroke);
            assert(sketchRev == before + 1 && !sketchEmpty());
            assert(server.lastBody.indexOf("\"strokes\":true") > 0);
            assert(sketchBits[y * 100 + 200 / 8] & (0x80 >> (200 % 8)));   // on the line
            assert(!(sketchBits[(y + 30) * 100 + 200 / 8] & (0x80 >> (200 % 8))));  // off it
            snprintf(stroke, sizeof stroke, "{\"join\":true,\"points\":[300,%d,300,%d]}", y, y + 60);
            post(handleSketchStroke, stroke);
            assert(sketchBits[(y + 30) * 100 + 300 / 8] & (0x80 >> (300 % 8)));
            post(handleSketchPost, R"({"undo":true})"); assert(sketchEmpty());   // both pieces go together
            post(handleSketchStroke, R"({"points":[400,2]})"); assert(sketchEmpty());  // the tool bar takes no ink
            post(handleSketchPost, R"({"undo":true})");
            post(handleSketchStroke, R"({"points":[]})"); assert(server.lastCode == 400);
            post(handleSketchPost, R"({"undo":true})"); assert(!sketchEmpty());  // back to the drawing above
        }

        // Inverted display: white ink on black.
        post(handleStyle, R"({"invert":true})"); render();
        assert((canvas.getBuffer()[200 * 100 + 100 / 8] >> (7 - 100 % 8)) & 1);
        post(handleStyle, R"({"invert":false})"); render();
        assert(!((canvas.getBuffer()[200 * 100 + 100 / 8] >> (7 - 100 % 8)) & 1));

        // Home opens the menu and comes back to the drawing; the timer comes back to it as well.
        InputManager::home = true; handleTouch(); assert(mode == MENU && modeBeforeMenu == SKETCH);
        InputManager::home = true; handleTouch(); assert(mode == SKETCH);
        goMode(TIMER); startTimer(60, ""); cancelTimer(); assert(mode == SKETCH);
        handleTouch();  // the loop's next pass: touch reading follows the switch back to Draw

        // Opening Draw with a finger that stays down (it pressed the tab): sliding it onto the paper
        // draws nothing. Only a new touch draws.
        press(HIT_NAV, TODO); handleTouch(); assert(mode == TODO && !penMode);
        {
            float nx = 0, ny = 0; render();
            for (uint8_t i = 0; i < hitCount; i++)
                if (hits[i].kind == HIT_NAV && hits[i].arg == SKETCH) { nx = (hits[i].x + hits[i].w / 2 + 0.5f) / W; ny = (hits[i].y + hits[i].h / 2 + 0.5f) / H; }
            TouchEv e{}; e.kind = EV_DOWN; e.contact = 950; e.x[0] = nx; e.y[0] = ny;
            pushTouch(e); handleTouch(); assert(mode == SKETCH);
            const int tx = (int)(nx * W);
            frame({{tx, (int)(ny * H)}}); frame({{tx, 330}}); frame({{tx + 20, 300}});
            assert(!inkAt(tx, 330) && !inkAt(tx + 20, 300) && !penIsDown());
            frame({});
            frame({{tx, 330}}); assert(inkAt(tx, 330)); frame({});
            press(HIT_PEN_UNDO, -1); assert(!inkAt(tx, 330));
        }

        // Leaving by the Notes tab, pressed with the pen: the drawing is written straight away.
        frame({{140, 210}}); frame({});
        assert(sketchStale);
        press(HIT_NAV, NOTES); assert(mode == NOTES && !sketchStale);
        handleTouch(); assert(!penMode);

        // With the reader off, the drawing stays on screen.
        tapHit(HIT_NAV, SKETCH); assert(mode == SKETCH);
        try { powerOff(); } catch (int) {}
        assert(mode == SKETCH);
        dump("32-draw-sleep-screen");
        sleepingRender = false;
    }

    // ---- Choosing what's on the tab bar and in the menu ----
    {
        post(handleStyle, R"({"nav":true})");
        post(handleView, R"({"view":"todo"})"); updateDisplay();
        auto has = [](uint8_t kind, int arg) {
            render();
            for (uint8_t i = 0; i < hitCount; i++)
                if (hits[i].kind == kind && hits[i].arg == arg) return true;
            return false;
        };
        auto tabCount = []() { render(); int n = 0; for (uint8_t i = 0; i < hitCount; i++) n += hits[i].kind == HIT_NAV; return n; };
        // Out of the box: Notes, Tasks, Timer, Draw and Menu on the bar; settings in the menu.
        assert(tabBits == TABS_DEFAULT && menuBits == MENU_DEFAULT && tabCount() == 5);
        handleStatus();
        assert(server.lastBody.indexOf(R"("tabs":["notes","tasks","timer","draw"])") > 0);
        assert(server.lastBody.indexOf(R"("menu":["light","size","refresh","address","touchtest","off"])") > 0);

        // On the reader: Menu > Edit, and tap names on and off. Each tap acts as the finger lands.
        tapHit(HIT_NAV, MENU); assert(mode == MENU);
        tapHit(HIT_MENU_EDIT, 0); assert(mode == MENUEDIT && isMenuScreen(mode));
        dump("40-menu-edit");
        tapHit(HIT_EDIT_TAB, MI_TIMER); tapHit(HIT_EDIT_TAB, MI_DRAW);
        assert(!(tabBits >> MI_TIMER & 1) && !(tabBits >> MI_DRAW & 1) && tabCount() == 3);
        assert(!has(HIT_NAV, TIMER) && !has(HIT_NAV, SKETCH) && has(HIT_NAV, MENU));
        tapHit(HIT_EDIT_MENU, MI_TIMER); tapHit(HIT_EDIT_MENU, MI_TOUCH); tapHit(HIT_EDIT_MENU, MI_INFO);
        assert((menuBits >> MI_TIMER & 1) && !(menuBits >> MI_TOUCH & 1) && !(menuBits >> MI_INFO & 1));
        dump("41-menu-edit-changed");
        tapHit(HIT_EDIT_DONE, 0); assert(mode == MENU);
        assert(has(HIT_MENU, MI_TIMER) && !has(HIT_MENU, MI_TOUCH) && !has(HIT_MENU, MI_INFO) && !has(HIT_MENU, MI_DRAW));
        dump("42-menu-chosen");
        tapHit(HIT_MENU, MI_TIMER); assert(mode == TIMER);  // a view in the menu opens like a tab
        // The tab bar is cleaner with fewer tabs.
        goMode(TODO); dump("43-tab-bar-three");
        // Kept across a restart, and shown to the page.
        tabBits = TABS_DEFAULT; menuBits = MENU_DEFAULT; loadState();
        assert(!(tabBits >> MI_TIMER & 1) && (menuBits >> MI_TIMER & 1) && !(menuBits >> MI_TOUCH & 1));
        handleStatus();
        assert(server.lastBody.indexOf(R"("tabs":["notes","tasks"])") > 0);
        assert(server.lastBody.indexOf(R"("menu":["timer","light","size","refresh","off"])") > 0);

        // A view on neither is out of the way: swipes skip it too.
        post(handleStyle, R"({"menu":["light","size","refresh","off"]})");
        assert(!viewReachable(MI_TIMER) && !(menuBits >> MI_TIMER & 1));
        answer = ""; goMode(TODO);
        InputManager::swipe = true; InputManager::sx = 0.8f; InputManager::sy = 0.5f; InputManager::ex = 0.2f; InputManager::ey = 0.5f;
        handleTouch(); assert(mode == NOTES);  // Tasks -> (Timer skipped) -> Notes

        // From the page: the whole list for each. Draw can't be dropped twice, unknown names are ignored.
        post(handleStyle, R"({"tabs":["notes","draw","bogus"],"menu":["tasks","timer","off","off"]})");
        assert(tabBits == (1 << MI_NOTES | 1 << MI_DRAW) && menuBits == (1 << MI_TASKS | 1 << MI_TIMER | 1 << MI_OFF));
        assert(Preferences::store()["tabs"] == std::to_string(tabBits));
        // An empty menu says how to fill it.
        post(handleStyle, R"({"menu":[]})"); assert(menuBits == 0);
        openMenu(); render(); assert(!has(HIT_MENU, MI_OFF) && has(HIT_MENU_EDIT, 0));
        dump("44-menu-empty");
        // With the tab bar hidden, its views come into the menu, so nothing is lost.
        post(handleStyle, R"({"nav":false})");
        assert(has(HIT_MENU, MI_NOTES) && has(HIT_MENU, MI_DRAW) && !has(HIT_MENU, MI_TASKS));
        post(handleStyle, R"({"nav":true})");
        closeMenu();
        // Back to how it came.
        post(handleStyle, R"({"tabs":["notes","tasks","timer","draw"],"menu":["light","size","refresh","address","touchtest","off"]})");
        assert(tabBits == TABS_DEFAULT && menuBits == MENU_DEFAULT);
        // No tab bar and everything in the menu: five across.
        post(handleStyle, R"({"nav":false})"); openMenu();
        { uint8_t items[MI_COUNT]; assert(menuItems(items) == 10); }
        dump("45-menu-everything");
        closeMenu(); post(handleStyle, R"({"nav":true})");
    }

    fprintf(stderr, "ALL CHECKS PASSED (refreshes=%d, full=%d, windows=%d)\n", display.refreshes, display.fullRefreshes,
            display.windows);
}
