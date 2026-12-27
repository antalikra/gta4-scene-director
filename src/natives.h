// Calling the game's own script functions ("natives").
// The game registers each one with the same three instructions: push handler; push hash; call Register.
// The plugin walks through the code once, collects all pairs and can then call any native by its hash.
#pragma once
#include <cstdint>
#include <cstring>
#include <unordered_map>
#include "log.h"

using u32 = uint32_t;
struct Vec4 { float x, y, z, w; };
struct Ctx {  // the call layout the handlers read
    void* ret; u32 argc; void* args; u32 datac; float* orig[4]; Vec4 temp[4];
    u32 stack[32];
};
using Handler = void(__cdecl*)(Ctx*);
static std::unordered_map<u32, Handler> g_natives;
static uint8_t *g_text, *g_textEnd;  // the game's code section

static void ReadNatives() {
    for (uint8_t* p = g_text; p + 11 < g_textEnd; ++p) {
        if (p[0] != 0x68 || p[5] != 0x68 || p[10] != 0xE8) continue;
        const u32 h = *reinterpret_cast<u32*>(p + 1);
        if (h >= (u32)g_text && h < (u32)g_textEnd) g_natives[*reinterpret_cast<u32*>(p + 6)] = (Handler)h;
    }
}
static u32 Raw(float v) { u32 r; memcpy(&r, &v, 4); return r; }
static u32 Raw(int v) { return (u32)v; }
static u32 Raw(u32 v) { return v; }
static u32 Raw(bool v) { return v ? 1u : 0u; }
template <class T> static u32 Raw(T* v) { return (u32)v; }

static bool SafeRun(Handler h, Ctx* c) {  // a bad argument must not take the game down
    __try { h(c); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
template <class... A> static u32 Call(const char* name, u32 hash, A... a) {
    Ctx c{}; c.ret = c.stack; c.args = c.stack;
    ((c.stack[c.argc++] = Raw(a)), ...);
    static std::unordered_map<u32, bool> told;
    const auto it = g_natives.find(hash);
    if (it == g_natives.end() || !SafeRun(it->second, &c)) {
        if (!told[hash]) { told[hash] = true; Log("native %s %s", name, it == g_natives.end() ? "is missing" : "failed"); }
        return 0;
    }
    // vectors come back through a buffer: copy them to the caller's variables
    while (c.datac && c.datac <= 4) { --c.datac; if (c.orig[c.datac]) memcpy(c.orig[c.datac], &c.temp[c.datac], 12); }
    return c.stack[0];
}
#include "hashes.h"
#define NAT(name, ...) Call(#name, H_##name, __VA_ARGS__)
#define NAT0(name) Call(#name, H_##name)
#define YES(call) (((call) & 0xFF) != 0)  // natives return a bool in the lowest byte only

static u32 ModelHash(const char* s) {  // the game's name hash (Jenkins one-at-a-time)
    u32 h = 0;
    for (; *s; ++s) { h += (u32)tolower((unsigned char)*s); h += h << 10; h ^= h >> 6; }
    h += h << 3; h ^= h >> 11; h += h << 15; return h;
}
