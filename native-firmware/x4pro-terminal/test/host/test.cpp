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

static void dump(const char* name) {
    render();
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

    fprintf(stderr, "ALL CHECKS PASSED (refreshes=%d, full=%d)\n", display.refreshes, display.fullRefreshes);
}
