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

    // Seconds only for the last N minutes: whole minutes until then, one redraw a minute.
    post(handleTimer, R"({"action":"seconds"})"); assert(server.lastCode == 400 && timerSecondsLast == 0);
    post(handleTimer, R"({"action":"seconds","last":500})"); assert(timerSecondsLast == 99);  // clamped
    post(handleTimer, R"({"action":"seconds","last":3})");
    assert(server.lastCode == 200 && timerSecondsLast == 3 && server.lastBody.indexOf("\"secondsLast\":3") >= 0);
    timerSecondsLast = 0; loadState(); assert(timerSecondsLast == 3);  // saved on the reader
    post(handleView, R"({"view":"notes"})");
    post(handleStyle, R"({"statusBar":false})");  // no clock tick, so only the timer redraws below
    post(handleTimer, R"({"action":"start","seconds":1500,"label":"Focus"})");
    loop();
    assert(timerMinutesOnly(timerRemainingMs()) && timerMinutesLeft(timerRemainingMs()) == 25);
    int drawn = display.refreshes;
    for (int i = 0; i < 59; i++) { fakeMs += 1000; loop(); }  // 24:01 left: still "25 min"
    assert(display.refreshes == drawn);
    fakeMs += 1000; loop();  // 24:00 left: "24 min"
    assert(display.refreshes == drawn + 1 && timerMinutesLeft(timerRemainingMs()) == 24);
    fakeMs += 203000; loop();  // 20:37 left, as in 9-timer-running
    post(handleStyle, R"({"statusBar":true})");
    dump("9b-timer-minutes-only");
    post(handleStyle, R"({"statusBar":false})");
    fakeMs += 1056999; loop();  // 3:00.001 left: the last whole-minute screen, "4 min"
    assert(timerRemainingMs() == 180001 && timerMinutesOnly(180001) && timerMinutesLeft(180001) == 4);
    drawn = display.refreshes;
    fakeMs += 1; loop();  // 3:00 left: the seconds start
    assert(!timerMinutesOnly(timerRemainingMs()) && formatDuration(timerRemainingMs()) == "3:00");
    assert(display.refreshes == drawn + 1);
    for (int i = 0; i < 5; i++) { fakeMs += 1000; loop(); }  // now once a second
    assert(display.refreshes == drawn + 6 && formatDuration(timerRemainingMs()) == "2:55");
    post(handleStyle, R"({"statusBar":true})");
    dump("9c-timer-last-minutes");
    post(handleTimer, R"({"action":"add","seconds":60})");  // 3:55 left: back to whole minutes
    assert(timerMinutesOnly(timerRemainingMs()) && timerMinutesLeft(timerRemainingMs()) == 4);
    post(handleTimer, R"({"action":"pause"})");
    dump("9d-timer-minutes-paused");
    post(handleTimer, R"({"action":"seconds","last":0})");  // back to seconds the whole time
    assert(timerSecondsLast == 0 && !timerMinutesOnly(timerRemainingMs()));
    post(handleTimer, R"({"action":"cancel"})"); assert(!timer.active && mode == NOTES);
    post(handleTimer, R"({"action":"seconds","last":1})");  // a long timer in whole minutes
    post(handleTimer, R"({"action":"start","seconds":86400})");
    dump("9e-timer-minutes-long");
    post(handleTimer, R"({"action":"cancel"})");
    post(handleTimer, R"({"action":"seconds","last":0})");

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
    tapHit(HIT_NAV, 3); assert(mode == ANSWER);           // Menu tab toggles it closed
    tapHit(HIT_NAV, 3); assert(mode == MENU);
    tapHit(HIT_NAV, 1); assert(mode == TODO);             // tabs switch views
    InputManager::home = true; handleTouch(); InputManager::home = true; handleTouch(); assert(mode == TODO);

    // Tab bar: Notes / Tasks / Timer, with the timer countdown on its tab.
    tapHit(HIT_NAV, 0); assert(mode == NOTES);
    tapHit(HIT_NAV, 2); assert(mode == TIMER && !timer.active);
    tapHit(HIT_TIMER_PRESET, 15); assert(timer.running);
    tapHit(HIT_NAV, 1); assert(mode == TODO && timer.running);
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
    tapHit(HIT_NAV, 3); assert(mode == MENU);                 // Menu tab from Light goes up to the menu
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
        tapHit(HIT_NAV, i % 2);                                 // Tasks, Notes, Tasks, ...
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
        tapHit(HIT_NAV, 0); assert(mode == NOTELIST && listFirst == 0 && libraryCount == 11);  // Notes again: a shortcut for All notes
        dump("29b-saved-notes-many");
        tapHit(HIT_SCROLL, 1); assert(listFirst == TILES_PER_PAGE);
        dump("29c-saved-notes-page-2");
        tapHit(HIT_NAV, 0); assert(mode == NOTES);        // Notes from the tiles: back to the page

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

    fprintf(stderr, "ALL CHECKS PASSED (refreshes=%d, full=%d)\n", display.refreshes, display.fullRefreshes);
}
