// Renders the README hero animation's frames from the real firmware (same stubs
// as test.cpp). Every frame is exactly what the reader draws. Run via
// docs/media/make-hero.sh, which turns out/hero/*.pgm into a GIF.
#include "../../firmware/src/main.cpp"
#include <cassert>
#include <sys/stat.h>

SerialStub Serial; EspStub ESP; WiFiStub WiFi; MdnsStub MDNS;
BatteryMonitor::Status BatteryMonitor::next;
static unsigned long fakeMs = 0;
unsigned long millis() { return fakeMs; }
int digitalRead(int) { return HIGH; }
size_t Print::print(const String& s) { return write(s.c_str()); }
size_t Print::println(const String& s) { return println(s.c_str()); }

static int frameNo = 0;
static FILE* timing;
// Write the current canvas as frame N, shown for `ms` milliseconds.
static void frame(int ms, bool doRender = true) {
    if (doRender) render();
    char path[128]; snprintf(path, sizeof path, "out/hero/%03d.pgm", frameNo);
    FILE* f = fopen(path, "wb"); fprintf(f, "P5\n%d %d\n255\n", W, H);
    const uint8_t* b = canvas.getBuffer();
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) fputc((b[y * 100 + x / 8] >> (7 - x % 8)) & 1 ? 255 : 0, f);
    fclose(f);
    fprintf(timing, "%03d %d\n", frameNo++, ms);
}
// E-ink full refresh between views: a black flash, then the new screen.
static void flash() {
    canvas.fillScreen(0); frame(90, false);
}
static void post(void (*h)(), const char* body, const char* key = nullptr, const char* val = nullptr) {
    server.args.clear(); if (body) server.args["plain"] = body; if (key) server.args[key] = val; h();
}
static void typeOut(const std::string& s, int msPerChar) {
    for (size_t i = 1; i <= s.size(); i++) {
        post(handleTextPost, s.substr(0, i).c_str());
        if (s[i - 1] != ' ') frame(msPerChar);
    }
}

int main() {
    mkdir("out", 0755); mkdir("out/hero", 0755);
    timing = fopen("out/hero/timing.txt", "w");
    Preferences::store()["tz"] = "-300";
    fakeMs = 9 * 3600000UL + 41 * 60000UL;
    setup();
    BatteryMonitor::next.charging = false; BatteryMonitor::next.percentage = 82; readBattery(true);

    // 1. Notes: typing in the browser shows up on the reader.
    post(handleStyle, R"({"font":"sans","size":"l","center":false})");
    post(handleTextPost, "");
    frame(500);
    typeOut("Typed in the browser,", 70);
    typeOut("Typed in the browser,\nshown on e-ink.", 70);
    frame(1400);

    // 2. Sign mode.
    flash();
    post(handleStyle, R"({"size":"huge","center":true})");
    post(handleTextPost, "In a meeting");
    frame(1800);

    // 3. Tasks: one gets checked off.
    flash();
    post(handleStyle, R"({"font":"sans","size":"m","center":false})");
    post(handleTodosPost, R"([{"t":"Flash the new firmware","d":true},{"t":"Film the latency test","d":false},{"t":"Order two MEMS mics","d":false},{"t":"Buy coffee beans","d":false}])");
    frame(1200);
    post(handleTodosPost, R"([{"t":"Flash the new firmware","d":true},{"t":"Film the latency test","d":true},{"t":"Order two MEMS mics","d":false},{"t":"Buy coffee beans","d":false}])");
    frame(1500);

    // 4. Timer counting down.
    flash();
    post(handleTimer, R"({"action":"start","seconds":1500,"label":"Focus"})");
    for (int i = 0; i < 4; i++) { frame(700); fakeMs += 1000; loop(); }
    frame(700);
    post(handleTimer, R"({"action":"cancel"})");

    // 5. Python output.
    flash();
    server.args.clear(); server.args["plain"] =
        ">>> def fib(n):\n"
        "...     a, b = 0, 1\n"
        "...     for _ in range(n):\n"
        "...         a, b = b, a + b\n"
        "...     return a\n"
        ">>> [fib(i) for i in range(10)]\n"
        "[0, 1, 1, 2, 3, 5, 8, 13, 21, 34]";
    server.args["mono"] = "1"; server.args["save"] = "0"; handleTextPost();
    frame(2600);
    flash();

    fclose(timing);
    printf("%d frames\n", frameNo);
}
