// Offline filming. The game's clock moves exactly 1/60 s per frame, however long the frame takes to draw, and every
// frame goes to ffmpeg through a pipe. So the clip is perfectly even even on a PC that draws 10 frames a second,
// and slow motion is real: the game computes the frames in between.
#pragma once
#include <d3d9.h>
#include "log.h"

static const int FPS = 60;
static volatile bool g_filming;                 // the clock is ours
static volatile bool g_keep;                    // this frame belongs to the clip (false while the scene settles)
static volatile LONG g_frameNo;                 // game frames since filming began
static volatile double g_gameStep = 1.0 / FPS;  // game seconds per filmed frame: 1/480 = 8 times slower
static volatile double g_gameSec;               // game seconds since filming began
static HANDLE g_pipe = INVALID_HANDLE_VALUE;    // to ffmpeg
static volatile LONG g_sent, g_sendFail;
static UINT g_w, g_h;                           // size of the picture, known after the first frame
static CRITICAL_SECTION g_filmLock;

// ---- the clock: the game's timer update reads its tick counter twice, only these two calls are replaced ----
static uint64_t(__cdecl* g_realTicks)();
static const float* g_secPerTick;               // the game's own factor
static uint64_t g_ticks, g_shift;               // our clock; its distance from the real one, so that time never jumps
static uint64_t __cdecl TicksNew() {
    if (!g_filming) return g_ticks = g_realTicks() + g_shift;
    InterlockedIncrement(&g_frameNo);
    g_gameSec = g_gameSec + g_gameStep;
    return g_ticks += (uint64_t)(g_gameStep / *g_secPerTick + 0.5);
}
static uint64_t __cdecl TicksKeep() { return g_ticks; }

static bool SetCall(uint8_t* at, void* to) {    // points an existing call instruction at our function
    DWORD old; if (!VirtualProtect(at, 5, PAGE_EXECUTE_READWRITE, &old)) return false;
    InterlockedExchange((volatile LONG*)(at + 1), (LONG)((uint8_t*)to - (at + 5)));
    VirtualProtect(at, 5, old, &old); FlushInstructionCache(GetCurrentProcess(), at, 5); return true;
}
// at = the first call; the second stands 0x39 bytes later
static bool HookClock(uint8_t* at) {
    if (!at || at[0x39] != 0xE8) return false;
    uint8_t *a = at + 5 + *(int32_t*)(at + 1), *b = at + 0x39 + 5 + *(int32_t*)(at + 0x3A);
    if (a != b) return false;
    g_realTicks = (decltype(g_realTicks))a; g_secPerTick = *(const float**)(at + 0x2F);
    for (int i = 0; !(*g_secPerTick > 0) && i < 600; ++i) Sleep(100);  // set by the game a little later
    // The game never steps less than 1/300 s, which would end slow motion at 5 times. The limit is a plain variable.
    if (*(uint32_t*)(at + 0xA4) != 0x0D100FF3) return false;
    float* least = *(float**)(at + 0xA8);
    for (int i = 0; (*least < 0.003f || *least > 0.004f) && i < 1200; ++i) Sleep(100);
    if (*least < 0.003f || *least > 0.004f || !(*g_secPerTick > 0)) return false;
    *least = 1e-5f;
    g_ticks = g_realTicks();
    return SetCall(at + 0x39, (void*)&TicksKeep) && SetCall(at, (void*)&TicksNew);
}

// ---- the picture: every presented frame is copied from the graphics card and written to the pipe ----
static IDirect3DSurface9 *g_flat, *g_sys; static D3DSURFACE_DESC g_have;
static void FreeSurfaces() {
    if (g_flat) { g_flat->Release(); g_flat = nullptr; }
    if (g_sys) { g_sys->Release(); g_sys = nullptr; }
}
static bool SendFrame(IDirect3DSwapChain9* sc) {
    IDirect3DDevice9* dev = nullptr; IDirect3DSurface9* bb = nullptr; bool ok = false;
    if (FAILED(sc->GetDevice(&dev))) return false;
    if (SUCCEEDED(sc->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &bb))) {
        D3DSURFACE_DESC d; bb->GetDesc(&d); g_w = d.Width; g_h = d.Height;
        if (g_filming && g_pipe != INVALID_HANDLE_VALUE) {
            if (!g_sys && SUCCEEDED(dev->CreateRenderTarget(d.Width, d.Height, D3DFMT_X8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &g_flat, nullptr)) &&
                SUCCEEDED(dev->CreateOffscreenPlainSurface(d.Width, d.Height, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &g_sys, nullptr))) g_have = d;
            D3DLOCKED_RECT r;
            if (g_sys && g_have.Width == d.Width && g_have.Height == d.Height && SUCCEEDED(dev->StretchRect(bb, nullptr, g_flat, nullptr, D3DTEXF_NONE)) &&
                SUCCEEDED(dev->GetRenderTargetData(g_flat, g_sys)) && SUCCEEDED(g_sys->LockRect(&r, nullptr, D3DLOCK_READONLY))) {
                ok = true;
                for (UINT y = 0; ok && y < d.Height; ++y) {
                    DWORD n = 0; ok = WriteFile(g_pipe, (uint8_t*)r.pBits + y * r.Pitch, d.Width * 4, &n, nullptr) && n == d.Width * 4;
                }
                g_sys->UnlockRect();
            }
        } else ok = true;
        bb->Release();
    }
    dev->Release(); return ok;
}
using PresentFn = HRESULT(__stdcall*)(IDirect3DSwapChain9*, const RECT*, const RECT*, HWND, const RGNDATA*, DWORD);
static PresentFn g_present;
static HRESULT __stdcall FilmPresent(IDirect3DSwapChain9* sc, const RECT* a, const RECT* b, HWND w, const RGNDATA* r, DWORD f) {
    static LONG last = -1;
    EnterCriticalSection(&g_filmLock);
    const LONG no = g_frameNo;
    if (!g_filming) { FreeSurfaces(); last = -1; if (!g_w) SendFrame(sc); }
    else if (g_keep && no != last && g_pipe != INVALID_HANDLE_VALUE) {  // a frame shown twice is filmed once
        last = no; InterlockedIncrement(SendFrame(sc) ? &g_sent : &g_sendFail);
    }
    LeaveCriticalSection(&g_filmLock);
    return g_present(sc, a, b, w, r, f);
}
static bool HookPresent(IDirect3DDevice9* dev) {
    IDirect3DSwapChain9* sc = nullptr;
    if (!dev || FAILED(dev->GetSwapChain(0, &sc))) return false;
    void** vt = *(void***)sc; DWORD old; const bool ok = VirtualProtect(vt + 3, 4, PAGE_EXECUTE_READWRITE, &old) != 0;
    if (ok) { InitializeCriticalSection(&g_filmLock); g_present = (PresentFn)vt[3]; vt[3] = (void*)&FilmPresent; VirtualProtect(vt + 3, 4, old, &old); }
    sc->Release(); return ok;
}

// ---- ffmpeg: started per scene, reads raw frames from its input. Returns false when it cannot be started ----
static bool StartEncoder(const std::string& ffmpeg, const std::string& args, const std::string& out) {
    SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE}; HANDLE rd = nullptr, wr = nullptr;
    if (!CreatePipe(&rd, &wr, &sa, 8 << 20)) return false;
    SetHandleInformation(wr, HANDLE_FLAG_INHERIT, 0);
    HANDLE log = CreateFileA((g_dir + "SceneDirector.ffmpeg.log").c_str(), GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, 0, nullptr);
    char head[200]; snprintf(head, sizeof head, "\" -hide_banner -y -f rawvideo -pixel_format bgra -video_size %ux%u -framerate %d -i - ", g_w, g_h, FPS);
    std::string cmd = "\"" + ffmpeg + head + args + " \"" + out + "\"";
    STARTUPINFOA si{sizeof si}; si.dwFlags = STARTF_USESTDHANDLES; si.hStdInput = rd; si.hStdOutput = si.hStdError = log;
    PROCESS_INFORMATION pi{};
    const bool ok = CreateProcessA(nullptr, cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi) != 0;
    CloseHandle(rd); if (log != INVALID_HANDLE_VALUE) CloseHandle(log);
    if (!ok) { CloseHandle(wr); return false; }
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess); g_pipe = wr; return true;
}
static void FilmStart() {
    EnterCriticalSection(&g_filmLock);
    g_sent = g_sendFail = g_frameNo = 0; g_gameSec = 0; g_gameStep = 1.0 / FPS; g_keep = false; g_filming = true;
    LeaveCriticalSection(&g_filmLock);
}
static void FilmStop() {
    EnterCriticalSection(&g_filmLock);
    if (g_pipe != INVALID_HANDLE_VALUE) { CloseHandle(g_pipe); g_pipe = INVALID_HANDLE_VALUE; }  // ffmpeg ends the file by itself
    g_shift = g_ticks - g_realTicks();  // the game goes on from the moment the film ended
    g_filming = false; g_keep = false;
    LeaveCriticalSection(&g_filmLock);
}
