// SceneDirector.log beside the plugin: everything the plugin does and every reason it refuses to start.
#pragma once
#include <windows.h>
#include <cstdarg>
#include <cstdio>
#include <share.h>
#include <string>

static std::string g_dir;  // the folder of the plugin, with a backslash at the end

static void Log(const char* fmt, ...) {
    FILE* f = _fsopen((g_dir + "SceneDirector.log").c_str(), "a", _SH_DENYNO);
    if (!f) return;
    va_list a; va_start(a, fmt); vfprintf(f, fmt, a); va_end(a);
    fputc('\n', f); fclose(f);
}
