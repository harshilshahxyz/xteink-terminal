// Renders the README's saved-notes pictures from the real firmware (same stubs
// as test.cpp). Run via docs/media/make-stills.sh, which turns out/stills/*.pgm
// into docs/media/screens/*.png.
#include "../../firmware/src/main.cpp"
#include <sys/stat.h>

SerialStub Serial; EspStub ESP; WiFiStub WiFi; MdnsStub MDNS;
BatteryMonitor::Status BatteryMonitor::next;
static unsigned long fakeMs = 0;
unsigned long millis() { return fakeMs; }
int digitalRead(int) { return HIGH; }
size_t Print::print(const String& s) { return write(s.c_str()); }
size_t Print::println(const String& s) { return println(s.c_str()); }

static void still(const char* name) {
    render();
    char path[128]; snprintf(path, sizeof path, "out/stills/%s.pgm", name);
    FILE* f = fopen(path, "wb"); fprintf(f, "P5\n%d %d\n255\n", W, H);
    const uint8_t* b = canvas.getBuffer();
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) fputc((b[y * 100 + x / 8] >> (7 - x % 8)) & 1 ? 255 : 0, f);
    fclose(f);
}
static void post(void (*h)(), const char* body, const char* key = nullptr, const char* val = nullptr) {
    server.args.clear(); if (body) server.args["plain"] = body; if (key) server.args[key] = val; h();
}

int main() {
    mkdir("out", 0755); mkdir("out/stills", 0755);
    Preferences::store()["tz"] = "-300";
    fakeMs = 9 * 3600000UL + 41 * 60000UL;
    setup();
    BatteryMonitor::next.charging = false; BatteryMonitor::next.percentage = 82; readBattery(true);
    post(handleStyle, R"({"font":"sans","size":"m","center":false,"nav":true})");

    // Three notes already saved, oldest first.
    const char* earlier[] = {
        "Weekend\nFarmers market, a long walk, fix the bike.",
        "Meeting moved to four thirty, send the deck before then.",
        "Remind me to call Nani at half past seven.",
    };
    for (const char* text : earlier) {
        post(handleTextPost, text);
        post(handleNotesNew, nullptr);
    }

    // A note being written: Save and New note are offered.
    post(handleTextPost, "Groceries\nFresh coriander, two lemons, rice and yogurt.\nPick them up on the way home.");
    still("notes-save");

    // After Save: it reads Saved, and All notes leads to every saved note.
    post(handleNotesSave, nullptr);
    still("notes-saved");

    // All notes: each saved note is a sheet; the one on the page says so.
    openNoteList();
    still("all-notes");
    return 0;
}
