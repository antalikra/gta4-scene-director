// Plays a scene: puts cars and people on the stage, runs the actions at their second, moves the camera, cleans up.
// Stage coordinates: f metres along the road, r metres to its right, up metres above the road.
#pragma once
#include <cmath>
#include "film.h"
#include "natives.h"
#include "scene.h"

static Scene g_scene;
static u32 g_player, g_me, g_cam;
static float ox, oy, oz, oh;                      // the stage: a point of the road and the road's heading
static float g_eye[7];                            // camera now: eye xyz, target xyz (world metres), field of view
static std::vector<Follow> g_follow;              // one per car or person
static double g_want = 1.0 / FPS;                 // game seconds per frame the scene asks for

static float Rad(float d) { return d * 3.14159265f / 180.f; }
static void At(float f, float r, float& x, float& y) {
    const float a = Rad(oh); x = ox - sinf(a) * f + cosf(a) * r; y = oy + cosf(a) * f + sinf(a) * r;
}
static float Ground(float x, float y) {           // the height of the road there; the stage's own height where the game does not know it
    float g = 0; NAT(GET_GROUND_Z_FOR_3D_COORD, x, y, oz + 5.f, &g); return fabsf(g - oz) < 4.f ? g : oz;
}
static bool Alive(const Thing& t) { return t.id && (t.car ? YES(NAT(DOES_VEHICLE_EXIST, t.id)) : YES(NAT(DOES_CHAR_EXIST, t.id))); }
static void World(const Thing& t, float* p) {
    if (t.car) NAT(GET_CAR_COORDINATES, t.id, p, p + 1, p + 2); else NAT(GET_CHAR_COORDINATES, t.id, p, p + 1, p + 2);
}

// The stage needs open sky: seen from 60 m above, the first ground must be the road itself (no bridge, no railway).
static bool Open(float x, float y, float z, float h) {
    const float a = Rad(h);
    for (int f = -30; f <= 30; f += 10) for (int r = -6; r <= 6; r += 6) {
        float g = 0; NAT(GET_GROUND_Z_FOR_3D_COORD, x - sinf(a) * f + cosf(a) * r, y + cosf(a) * f + sinf(a) * r, z + 60.f, &g);
        if (fabsf(g - z) > 1.5f) return false;
    }
    return true;
}
static bool g_found;                              // scenes filmed in one go share the place found for the first of them
static bool FindStage() {                         // the scene's own place, or the nearest open level road around the player
    if (g_scene.hasStage) { g_found = false; ox = g_scene.stage[0]; oy = g_scene.stage[1]; oz = g_scene.stage[2]; oh = g_scene.stage[3]; return true; }
    if (g_found) return true;
    float px = 0, py = 0, pz = 0; NAT(GET_CHAR_COORDINATES, g_me, &px, &py, &pz);
    for (float d = 30; d <= 180; d += 15) for (int k = 0; k < 16; ++k) {
        float x = 0, y = 0, z = 0, h = 0; const float a = k * 0.3927f;
        if (!YES(NAT(GET_CLOSEST_CAR_NODE_WITH_HEADING, px + d * cosf(a), py + d * sinf(a), pz, &x, &y, &z, &h)) || !Open(x, y, z, h)) continue;
        ox = x; oy = y; oz = z; oh = h; g_found = true;
        Log("to film at the same place again, put this line into the scene:  stage %.1f %.1f %.1f %.0f", x, y, z, h);
        return true;
    }
    return false;
}

static void Clean() {
    for (Thing& t : g_scene.things) if (!t.car && t.id) { NAT(DELETE_CHAR, &t.id); t.id = 0; }
    for (Thing& t : g_scene.things) if (t.car && t.id) { NAT(DELETE_CAR, &t.id); t.id = 0; }
    NAT(CLEAR_AREA, ox, oy, oz, 60.f, true);
}
static void Spawn() {
    for (Thing& t : g_scene.things) {
        const u32 model = ModelHash(t.model.c_str());
        if (t.inCar >= 0) {
            const Thing& car = g_scene.things[t.inCar]; if (!car.id) continue;
            NAT(CREATE_CHAR_INSIDE_CAR, car.id, 5, model, &t.id);
            if (t.id && car.ejects) NAT(SET_CHAR_WILL_FLY_THROUGH_WINDSCREEN, t.id, true);
        } else {
            float x, y; At(t.f, t.r, x, y); const float z = Ground(x, y), h = fmodf(oh + t.heading + 720.f, 360.f);
            if (t.car) {
                NAT(CREATE_CAR, model, x, y, z + 0.5f, &t.id, true); if (!t.id) { Log("the game did not create %s", t.name.c_str()); continue; }
                NAT(SET_CAR_HEADING, t.id, h); NAT(SET_CAR_ON_GROUND_PROPERLY, t.id);
                if (t.colour >= 0) { NAT(CHANGE_CAR_COLOUR, t.id, t.colour, t.colour); NAT(SET_EXTRA_CAR_COLOURS, t.id, t.colour, t.colour); }
                for (int i = 1; i < 10; ++i) NAT(TURN_OFF_VEHICLE_EXTRA, t.id, i, true);  // no random roof signs and spoilers: every take looks the same
                continue;
            }
            NAT(CREATE_CHAR, 5, model, x, y, z + 1.f, &t.id, true); if (t.id) NAT(SET_CHAR_HEADING, t.id, h);
        }
        if (!t.id) { Log("the game did not create %s", t.name.c_str()); continue; }
        NAT(SET_CHAR_DEFAULT_COMPONENT_VARIATION, t.id); NAT(SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, t.id, true);
    }
}

static float Nearest(const Thing& me) {           // metres to the nearest other car of the scene
    float best = 1e9f, a[3] = {}, b[3]; World(me, a);
    for (const Thing& t : g_scene.things) if (&t != &me && t.car && Alive(t)) { World(t, b); best = fminf(best, hypotf(a[0] - b[0], a[1] - b[1])); }
    return best;
}
static u32 DriverOf(int car) { for (const Thing& t : g_scene.things) if (t.inCar == car) return t.id; return 0; }

static void Do(Act& a, float t) {                 // called every frame from the action's second on, until it says done
    Thing* w = a.who >= 0 ? &g_scene.things[a.who] : nullptr; const std::string& k = a.what;
    float x = 0, y = 0, x2 = 0, y2 = 0;
    if (w && !Alive(*w)) { a.done = true; return; }
    if (k == "drive") {
        // The speed is given on every frame until the cars are close, then physics is alone: pushing on during the crash
        // would press the cars into each other.
        for (const Act& b : g_scene.acts) if (&b != &a && b.who == a.who && b.t > a.t && b.t <= t && (b.what == "release" || b.what == "drive" || b.what == "wander")) { a.done = true; return; }
        const float gap = Nearest(*w);
        if (t <= a.last && gap > a.gap) { NAT(SET_CAR_FORWARD_SPEED, w->id, a.n); return; }
        if (!w->ejects || t > a.last) { a.done = true; return; }
        if (gap < 7.2f) {                         // only in the last metre: earlier the flag throws the driver out without a crash
            if (const u32 d = DriverOf(a.who)) NAT(SET_PED_FORCE_FLY_THROUGH_WINDSCREEN, d, true);
            a.done = true;
        }
        return;
    }
    a.done = true;
    if (k == "lights") NAT(FORCE_CAR_LIGHTS, w->id, 2);
    else if (k == "door") NAT(OPEN_CAR_DOOR, w->id, (int)a.n);
    else if (k == "explode") NAT(EXPLODE_CAR, w->id, true, false);
    else if (k == "wander" && w->car) { if (const u32 d = DriverOf(a.who)) NAT(TASK_CAR_DRIVE_WANDER, d, w->id, a.n, 2); else Log("%s has no driver", w->name.c_str()); }
    else if (k == "wander") NAT(TASK_WANDER_STANDARD, w->id);
    else if (k == "stand") NAT(TASK_STAND_STILL, w->id, 60000);
    else if (k == "walk" || k == "run") { At(a.to[0], a.to[1], x, y); NAT(TASK_GO_STRAIGHT_TO_COORD, w->id, x, y, oz, k == "walk" ? 2 : 4, 45000); }
    else if (k == "flee") { const Thing& o = g_scene.things[a.other]; if (Alive(o)) NAT(TASK_SMART_FLEE_CHAR, w->id, o.id, 60.f, 12000); }
    else if (k == "ragdoll" || k == "push") {     // the physics doll first, then the force
        NAT(UNLOCK_RAGDOLL, w->id, true); NAT(SWITCH_PED_TO_RAGDOLL, w->id, 1000, 4000, 0, 1, 1, 0);
        if (k == "push") {
            const float h = Rad(oh);
            NAT(APPLY_FORCE_TO_PED, w->id, 3, -sinf(h) * a.to[0] + cosf(h) * a.to[1], cosf(h) * a.to[0] + sinf(h) * a.to[1], a.to[2], 0.f, 0.f, a.n, 0, 0, 1, 1);
        }
    }
    else if (k == "explosion") { At(a.to[0], a.to[1], x, y); NAT(ADD_EXPLOSION, x, y, oz + a.to[2], 0, a.n, true, false, 0.f); }
    else if (k == "shoot") { At(a.from[0], a.from[1], x, y); At(a.to[0], a.to[1], x2, y2); NAT(FIRE_SINGLE_BULLET, x, y, oz + a.from[2], x2, y2, oz + a.to[2], (int)a.n); }
    else if (k == "slow") g_want = a.n / FPS;
    else if (k == "weather") NAT(FORCE_WEATHER_NOW, (int)a.n);
    else if (k == "time") NAT(SET_TIME_OF_DAY, (int)a.n / 60, (int)a.n % 60);
}

static void Camera(float t) {
    for (size_t i = 0; i < g_scene.things.size(); ++i) {
        const Thing& w = g_scene.things[i]; float p[3];
        if (Alive(w)) { World(w, p); g_follow[i].to(p); }
    }
    // keys that hang on an object move with it, so the flight is laid anew through all keys on every frame
    std::vector<Key> keys;
    for (const Shot& s : g_scene.shots) {
        Key k = s; const float h = Rad(oh);
        for (int c = 0; c < 2; ++c) {
            float* v = k.v + c * 3; const int on = c ? s.look : s.eyeOn; const float f = v[0], r = v[1];
            if (on < 0) { At(f, r, v[0], v[1]); v[2] += oz; continue; }
            const Follow& o = g_follow[on];
            v[0] = o.x[0] - sinf(h) * f + cosf(h) * r; v[1] = o.x[1] + cosf(h) * f + sinf(h) * r; v[2] += o.x[2];
        }
        keys.push_back(k);
    }
    Spline path; path.make(keys); path.at(t, g_eye);
    NAT(SET_CAM_POS, g_cam, g_eye[0], g_eye[1], g_eye[2]); NAT(POINT_CAM_AT_COORD, g_cam, g_eye[3], g_eye[4], g_eye[5]); NAT(SET_CAM_FOV, g_cam, g_eye[6]);
}

static void SceneStart() {
    NAT(CLEAR_AREA, ox, oy, oz, 60.f, true);
    NAT(SET_CAR_DENSITY_MULTIPLIER, g_scene.traffic); NAT(SET_RANDOM_CAR_DENSITY_MULTIPLIER, g_scene.traffic); NAT(SET_PED_DENSITY_MULTIPLIER, g_scene.people);
    NAT(FORCE_WEATHER_NOW, g_scene.weather); NAT(SET_TIME_OF_DAY, g_scene.hour, g_scene.minute);
    g_want = 1.0 / FPS; g_follow.assign(g_scene.things.size(), Follow{});
    Spawn();
}
static void ScenePlay(float t) {                  // t < 0: the scene settles, nothing is filmed yet
    for (Act& a : g_scene.acts) if (!a.done && t >= a.t) Do(a, t);
    g_gameStep = g_gameStep * pow(g_want / g_gameStep, 0.12);  // time slows down and speeds up smoothly
    Camera(t < 0 ? 0 : t);
}
