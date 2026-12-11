// Renders the README's saved-notes pictures from the real firmware (same stubs
// as test.cpp). Run via docs/media/make-stills.sh, which turns out/stills/*.pgm
// into docs/media/screens/*.png.
#include "../../firmware/src/main.cpp"
#include <sys/stat.h>
#include <cmath>
#include <vector>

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

    // The screens with the tab bar, as the README shows them.
    post(handleStyle, R"({"font":"serif","size":"m"})");
    post(handleTodosPost, R"([{"t":"Flash new firmware","d":true},{"t":"Test the battery indicator","d":false},{"t":"Post to r/xteink with the demo video and the weather clip","d":false},{"t":"Buy coffee beans","d":false}])");
    still("tasks");
    post(handleStyle, R"({"font":"sans"})");
    goMode(TIMER);
    still("timer-presets");
    post(handleTimer, R"({"action":"start","seconds":1500,"label":"Focus"})");
    fakeMs += 263000;  // 4 min 23 s in: 20:37 left
    still("timer");
    post(handleTimer, R"({"action":"cancel"})");
    post(handleLightPost, R"({"on":true,"brightness":55})");
    openMenu();
    still("menu");
    setMode(MENUEDIT);
    still("menu-edit");
    openLight();
    still("light");
    closeMenu();
    post(handleLightPost, R"({"on":false})");

    // Draw: a quick sketch made with pen frames, the same way the reader gets them.
    goMode(SKETCH);
    handleTouch();
    uint32_t seed = 7;
    auto jitter = [&seed]() { seed = seed * 1103515245u + 12345u; return (int)((seed >> 16) % 3) - 1; };
    auto stroke = [&](std::vector<std::pair<int, int>> pts) {
        for (size_t i = 0; i + 1 < pts.size(); i++) {
            const int x0 = pts[i].first, y0 = pts[i].second, x1 = pts[i + 1].first, y1 = pts[i + 1].second;
            const int n = std::max(1, (int)(std::hypot(x1 - x0, y1 - y0) / 9));  // a frame every ~9 px
            for (int k = (i ? 1 : 0); k <= n; k++) {
                InputManager::contacts({{x0 + (x1 - x0) * k / n + jitter(), y0 + (y1 - y0) * k / n + jitter()}});
                handleTouch();
            }
        }
        InputManager::contacts({});
        handleTouch();
    };
    std::vector<std::pair<int, int>> sun;
    for (int a = 0; a <= 360; a += 12) sun.push_back({650 + (int)(32 * cos(a * M_PI / 180)), 175 + (int)(32 * sin(a * M_PI / 180))});
    stroke(sun);
    for (int a = 0; a < 360; a += 45) {
        const double r = a * M_PI / 180;
        stroke({{650 + (int)(44 * cos(r)), 175 + (int)(44 * sin(r))}, {650 + (int)(60 * cos(r)), 175 + (int)(60 * sin(r))}});
    }
    stroke({{30, 400}, {150, 252}, {215, 318}, {330, 178}, {450, 330}, {545, 268}, {690, 400}, {772, 352}});
    stroke({{296, 222}, {311, 210}, {326, 226}, {341, 210}, {360, 224}});
    stroke({{330, 178}, {330, 140}});
    stroke({{330, 140}, {354, 148}, {330, 156}});
    stroke({{190, 150}, {204, 162}, {218, 148}});
    stroke({{234, 132}, {246, 142}, {258, 130}});
    stroke({{392, 412}, {408, 388}, {384, 364}, {404, 340}, {392, 318}});
    still("draw");
    return 0;
}
