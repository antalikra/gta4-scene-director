// SceneDirector: a plugin for GTA IV Complete Edition 1.2.0.59 that plays scenes written as text files, films them frame by
// frame and saves where every car and every bone was. It works only when you ask (F9), never saves the game, never goes online.
//   log.h     the log file              natives.h  calling the game's script functions
//   film.h    fixed clock, video        camera.h   camera flights
//   scene.h   reads a scene file        stage.h    plays it        track.h  the positions file
// 32-bit, like the game. Build: build.bat.
#include <windows.h>
#include "log.h"
#include "natives.h"
#include "film.h"
#include "stage.h"
#include "track.h"

static std::string g_home;                        // the folder SceneDirector\ beside the plugin
static bool *g_userPause, *g_scriptPause;         // the game's own pause flags

static void Say(const std::string& text) {        // to the log and to the screen
    static char line[200]; snprintf(line, sizeof line, "%s", text.c_str());
    Log("%s", line); NAT(PRINT_STRING_WITH_LITERAL_STRING_NOW, "STRING", line, 8000, true);
}
static std::string Ini(const char* key, const char* other) {
    char v[600]; GetPrivateProfileStringA("SceneDirector", key, other, v, sizeof v, (g_dir + "SceneDirector.ini").c_str()); return v;
}
static bool Pressed(int key) {                    // once per press, and only while the game is the active window
    static bool was[256]; DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    const bool now = pid == GetCurrentProcessId() && (GetAsyncKeyState(key) & 0x8000), hit = now && !was[key];
    was[key] = now; return hit;
}

// ---- what the player gets back when the filming is over ----
static struct { bool taken; float x, y, z, heading; int hour, minute; } g_before;
static void TakePlayer() {                        // the player is hidden behind the stage: the city loads around him
    if (!g_before.taken) {
        g_before.taken = true;
        NAT(GET_CHAR_COORDINATES, g_me, &g_before.x, &g_before.y, &g_before.z); NAT(GET_CHAR_HEADING, g_me, &g_before.heading);
        NAT(GET_TIME_OF_DAY, &g_before.hour, &g_before.minute);
    }
    float x, y; At(-60, 0, x, y);
    NAT(SET_PLAYER_CONTROL, g_player, false); NAT(SET_CHAR_INVINCIBLE, g_me, true); NAT(SET_CHAR_VISIBLE, g_me, false);
    NAT(SET_POLICE_IGNORE_PLAYER, g_player, true); NAT(SET_WANTED_MULTIPLIER, 0.f);
    NAT(DISPLAY_HUD, false); NAT(DISPLAY_RADAR, false);
    NAT(SET_CHAR_COORDINATES, g_me, x, y, oz); NAT(LOAD_SCENE, ox, oy, oz);
}
static void GiveBack() {
    if (g_cam) { NAT(ACTIVATE_SCRIPTED_CAMS, false, false); NAT(SET_CAM_ACTIVE, g_cam, false); NAT(SET_CAM_PROPAGATE, g_cam, false); NAT(DESTROY_CAM, g_cam); g_cam = 0; }
    if (!g_before.taken) return;
    g_before.taken = false;
    NAT(SET_CAR_DENSITY_MULTIPLIER, 1.f); NAT(SET_RANDOM_CAR_DENSITY_MULTIPLIER, 1.f); NAT(SET_PED_DENSITY_MULTIPLIER, 1.f);
    NAT0(RELEASE_WEATHER); NAT(SET_TIME_OF_DAY, g_before.hour, g_before.minute);
    NAT(SET_CHAR_COORDINATES, g_me, g_before.x, g_before.y, g_before.z - 1.f); NAT(SET_CHAR_HEADING, g_me, g_before.heading);
    NAT(LOAD_SCENE, g_before.x, g_before.y, g_before.z);
    NAT(SET_CHAR_VISIBLE, g_me, true); NAT(SET_CHAR_INVINCIBLE, g_me, false); NAT(SET_PLAYER_CONTROL, g_player, true);
    NAT(SET_POLICE_IGNORE_PLAYER, g_player, false); NAT(SET_WANTED_MULTIPLIER, 1.f);
    NAT(DISPLAY_HUD, true); NAT(DISPLAY_RADAR, true);
}

// ---- the run: idle -> models -> settle -> film -> the next scene ... -> idle ----
enum State { IDLE, MODELS, SETTLE, FILM };
static State g_state = IDLE;
static std::vector<std::string> g_list; static size_t g_at; static int g_made; static volatile bool g_quit;
static u32 g_since;

static void End(const std::string& why) {
    if (g_filming) FilmStop();
    TrackClose(); Clean(); GiveBack(); g_scene = Scene{}; g_state = IDLE;
    Say(why);
    if (Ini("quit", "0") == "1") g_quit = true;
}
static bool Load() {                              // reads the scene and asks the game for its models
    g_scene = Scene{}; g_scene.name = g_list[g_at];
    Reader r{g_scene};
    if (!r.read(g_home + "scenes\\" + g_scene.name + ".txt")) { End(r.error); return false; }
    for (const Thing& t : g_scene.things) {
        const u32 m = ModelHash(t.model.c_str());
        if (!YES(NAT(IS_MODEL_IN_CDIMAGE, m))) { End(g_scene.name + ".txt: the game has no model \"" + t.model + "\""); return false; }
        NAT(REQUEST_MODEL, m);
    }
    g_since = GetTickCount(); g_state = MODELS; return true;
}
static void Begin() {
    if (YES(NAT0(IS_NETWORK_SESSION))) { Say("SceneDirector works in single player only"); return; }
    NAT(GET_PLAYER_CHAR, g_player, &g_me);
    if (YES(NAT(IS_CHAR_IN_ANY_CAR, g_me))) { Say("Leave the car first, then press F9"); return; }
    g_list.clear(); g_at = 0; g_made = 0; g_found = false;
    std::stringstream names(Ini("scenes", "orbit")); std::string n;
    while (std::getline(names, n, ',')) { n.erase(0, n.find_first_not_of(' ')); n.erase(n.find_last_not_of(' ') + 1); if (!n.empty()) g_list.push_back(n); }
    if (g_list.empty()) { Say("SceneDirector.ini names no scene"); return; }
    for (const std::string& s : g_list) if (s.find_first_of("\\/:.\"") != std::string::npos) { Say("scenes= takes the names of files in the folder scenes, without .txt"); return; }
    Load();
}
static bool Roll() {                              // everything is loaded: start the clock, the video and the track
    const std::string out = g_home + "out\\" + g_scene.name;
    if (Ini("video", "1") == "1") {
        const std::string args = Ini("encoder", "-vf crop=trunc(iw/2)*2:trunc(ih/2)*2 -c:v libx264 -preset veryfast -crf 16 -pix_fmt yuv420p");
        if (!StartEncoder(Ini("ffmpeg", "ffmpeg"), args, out + ".mp4")) { End("ffmpeg was not found: write its full path into SceneDirector.ini (or video=0)"); return false; }
    }
    if (!TrackOpen(out + ".track.txt")) { End("cannot write into SceneDirector\\out"); return false; }
    if (!g_cam) { NAT(CREATE_CAM, 14, &g_cam); NAT(SET_CAM_ACTIVE, g_cam, true); NAT(SET_CAM_PROPAGATE, g_cam, true); NAT(ACTIVATE_SCRIPTED_CAMS, true, true); }
    FilmStart(); SceneStart(); g_state = FILM; return true;
}
static void Film() {
    static double game0; static int filmed;
    const float t = g_frameNo / (float)FPS - g_scene.preroll;
    if (t < 0) { game0 = g_gameSec; filmed = 0; }
    if (t > g_scene.length) {
        FilmStop(); TrackClose();
        Log("%s: %d frames, %ld sent to the video, %ld failed", g_scene.name.c_str(), filmed, g_sent, g_sendFail);
        if (g_sendFail) { End("the video was not written, see SceneDirector.ffmpeg.log"); return; }
        ++g_made; Clean();
        if (++g_at < g_list.size()) Load(); else End("SceneDirector: " + std::to_string(g_made) + " scene(s) ready in SceneDirector\\out");
        return;
    }
    ScenePlay(t);
    g_keep = t >= 0;                              // read when this frame is shown
    if (g_keep) TrackFrame(filmed++, t, (float)(g_gameSec - game0));
}
static void Tick() {
    static bool started; static u32 seen;
    g_player = NAT0(GET_PLAYER_ID);
    if (!YES(NAT(IS_PLAYER_PLAYING, g_player)) || (g_state == IDLE && !YES(NAT0(IS_SCREEN_FADED_IN)))) { seen = 0; if (g_state != IDLE) End("stopped: the player is not in the game any more"); return; }
    if (g_state != IDLE && Pressed(VK_F10)) { End("stopped with F10"); return; }
    if (g_state == IDLE) {
        if (!seen) seen = GetTickCount();
        const bool self = !started && Ini("start", "key") == "auto" && GetTickCount() - seen > 6000;
        if (self || Pressed(VK_F9)) { started = true; Begin(); }
    } else if (g_state == MODELS) {
        bool all = true; for (const Thing& t : g_scene.things) all = all && YES(NAT(HAS_MODEL_LOADED, ModelHash(t.model.c_str())));
        if (!all) { if (GetTickCount() - g_since > 20000) End("the game did not load the models of " + g_scene.name + " in 20 seconds"); return; }
        if (!FindStage()) { End("no open straight road within 180 m: go to another street, or give the scene a stage line"); return; }
        TakePlayer(); g_since = GetTickCount(); g_state = SETTLE;
    } else if (g_state == SETTLE) { if (GetTickCount() - g_since > 1500) Roll(); }
    else Film();
}

static void(__cdecl* g_next)();
static void __cdecl Frame() {                     // runs once per game frame, in the game's own thread
    const bool paused = g_userPause ? (*g_userPause || *g_scriptPause) : YES(NAT0(IS_PAUSE_MENU_ACTIVE));
    if (!paused) Tick();
    g_next();
}

// ---- start: find the places in the game's code. If one is missing (another version of the game) nothing is changed at all ----
static uint8_t* Find(const char* pat, bool first = false) {
    int b[64], n = 0;
    for (const char* p = pat; *p && n < 64;) {
        if (*p == ' ') { ++p; continue; }
        if (*p == '?') { b[n++] = -1; ++p; continue; }
        b[n++] = (int)strtol(p, const_cast<char**>(&p), 16);
    }
    uint8_t* hit = nullptr;
    for (uint8_t* p = g_text; p + n < g_textEnd; ++p) {
        int i = 0; while (i < n && (b[i] < 0 || p[i] == b[i])) ++i;
        if (i < n) continue;
        if (first) return p;
        if (hit) return nullptr;                  // not unique: better nothing than the wrong place
        hit = p;
    }
    return hit;
}
static DWORD WINAPI Main(void*) {
    DeleteFileA((g_dir + "SceneDirector.log").c_str()); Log("SceneDirector 1.0");
    CreateDirectoryA((g_home + "out").c_str(), nullptr);
    Sleep(8000);                                  // the game unpacks its code, other plugins place their hooks
    const auto base = (uint8_t*)GetModuleHandleA(nullptr);
    const auto nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    const auto s = IMAGE_FIRST_SECTION(nt); g_text = base + s->VirtualAddress; g_textEnd = g_text + s->Misc.VirtualSize;
    ReadNatives();
    uint8_t* pause = Find("0F B6 0D ? ? ? ? 0F B6 C0 0B C1");
    uint8_t* call = Find("E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? B9 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? B9");
    uint8_t* clock = Find("E8 ? ? ? ? 8B 0D ? ? ? ? 8B 35 ? ? ? ? 2B C1 1B D6 89 44 24 0C 89 54 24 10 DF 6C 24 0C");
    uint8_t* d = Find("83 3D ? ? ? ? ? 74 17 8B 4D 14", true); if (!d) d = Find("83 3D ? ? ? ? ? 74 EF", true);
    if (!call || !clock || !d || g_natives.size() < 3000) {
        Log("This is not GTA IV Complete Edition 1.2.0.59: the plugin does nothing (natives %u, frame %d, clock %d, device %d)", (u32)g_natives.size(), !!call, !!clock, !!d);
        return 2;
    }
    if (pause) { g_userPause = *(bool**)(pause + 3); g_scriptPause = *(bool**)(pause + 15); }
    const auto dev = *(IDirect3DDevice9***)(d + 2);
    for (int i = 0; !*dev && i < 1200; ++i) Sleep(100);
    if (!HookPresent(*dev) || !HookClock(clock)) { Log("cannot hook the picture or the clock: the plugin does nothing"); return 2; }
    ReadNatives();                                // again: some of the code is unpacked late
    g_next = (void(__cdecl*)())(call + 5 + *(int32_t*)(call + 1));
    if (!SetCall(call, (void*)&Frame)) { Log("cannot hook the frame: the plugin does nothing"); return 2; }
    Log("ready, natives %u. F9 films the scenes of SceneDirector.ini, F10 stops", (u32)g_natives.size());
    while (!g_quit) Sleep(200);
    Sleep(2000);                                  // ffmpeg finishes the file
    TerminateProcess(GetCurrentProcess(), 0);     // quit=1: the game closes without its exit screen; nothing is saved
    return 0;
}
BOOL APIENTRY DllMain(HMODULE m, DWORD why, LPVOID) {
    if (why == DLL_PROCESS_ATTACH) {
        char p[MAX_PATH]; GetModuleFileNameA(m, p, MAX_PATH); g_dir = p; g_dir.resize(g_dir.find_last_of("\\/") + 1); g_home = g_dir + "SceneDirector\\";
        DisableThreadLibraryCalls(m); CloseHandle(CreateThread(nullptr, 0, Main, nullptr, 0, nullptr));
    }
    return TRUE;
}
