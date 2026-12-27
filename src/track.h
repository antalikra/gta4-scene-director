// The track: for every filmed frame, where the camera, every car and every person of the scene is, in the game's world metres.
// With it graphics can be drawn over the clip that sit exactly on the picture. Text, one line per thing, separated by tabs:
//   frame   number  film_second  game_second  eye x y z  target x y z  fov      the lines below belong to this frame
//   car     name  x y z  quaternion x y z w  speed (m/s)
//   person  name  ragdoll (0/1)  x y z
//   bones   name  16 times x y z, in the order of the "bone_names" line
// The bone numbers come from HazardX's gta4_scripthookdotnet (MIT), see THIRD-PARTY.md.
#pragma once
#include "stage.h"

static const struct { u32 id; const char* name; } BONES[16] = {
    {0x1A1, "pelvis"}, {0x4B3, "chest"}, {0x4B4, "neck"}, {0x4B5, "head"},
    {0x4C1, "left_upper_arm"}, {0x4C2, "left_forearm"}, {0x4C3, "left_hand"}, {0x4C8, "right_upper_arm"}, {0x4C9, "right_forearm"}, {0x4D0, "right_hand"},
    {0x1A2, "left_thigh"}, {0x1A3, "left_calf"}, {0x1A4, "left_foot"}, {0x1A7, "right_thigh"}, {0x1A8, "right_calf"}, {0x1A9, "right_foot"}};
static FILE* g_track;

static bool TrackOpen(const std::string& file) {
    g_track = _fsopen(file.c_str(), "w", _SH_DENYWR); if (!g_track) return false;
    setvbuf(g_track, nullptr, _IOFBF, 1 << 16);
    fprintf(g_track, "# SceneDirector track 1\nscene\t%s\nfps\t%d\npicture\t%u\t%u\nstage\t%.3f\t%.3f\t%.3f\t%.3f\nbone_names", g_scene.name.c_str(), FPS, g_w, g_h, ox, oy, oz, oh);
    for (const auto& b : BONES) fprintf(g_track, "\t%s", b.name);
    fputc('\n', g_track); return true;
}
static void TrackFrame(int n, float t, float game) {
    if (!g_track) return;
    fprintf(g_track, "frame\t%d\t%.4f\t%.5f", n, t, game);
    for (float v : g_eye) fprintf(g_track, "\t%.3f", v);
    fputc('\n', g_track);
    for (const Thing& w : g_scene.things) {
        if (!Alive(w)) continue;
        float p[3] = {}, q[4] = {}, v = 0; World(w, p);
        if (w.car) {
            NAT(GET_VEHICLE_QUATERNION, w.id, q, q + 1, q + 2, q + 3); NAT(GET_CAR_SPEED, w.id, &v);
            fprintf(g_track, "car\t%s\t%.3f\t%.3f\t%.3f\t%.4f\t%.4f\t%.4f\t%.4f\t%.2f\n", w.name.c_str(), p[0], p[1], p[2], q[0], q[1], q[2], q[3], v);
            continue;
        }
        fprintf(g_track, "person\t%s\t%d\t%.3f\t%.3f\t%.3f\nbones\t%s", w.name.c_str(), YES(NAT(IS_PED_RAGDOLL, w.id)) ? 1 : 0, p[0], p[1], p[2], w.name.c_str());
        for (const auto& b : BONES) { float o[4] = {}; NAT(GET_PED_BONE_POSITION, w.id, b.id, 0.f, 0.f, 0.f, o); fprintf(g_track, "\t%.3f\t%.3f\t%.3f", o[0], o[1], o[2]); }
        fputc('\n', g_track);
    }
}
static void TrackClose() { if (g_track) { fclose(g_track); g_track = nullptr; } }
