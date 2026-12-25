// Las librerías de FFmpeg (LGPL, compilación "shared"), cargadas al usarlas por primera vez: si no están, el programa funciona
// igual, sin leer ni grabar vídeo. Las usan FileDecoderFFmpeg.cpp y EscritorFFmpeg.cpp.
#pragma once
#include <cstring>
#include <string>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace ffmpeg {
#ifdef _WIN32
// La DLL 'base' (p. ej. "avcodec") con su número de versión ("avcodec-61.dll"), en la carpeta ffmpeg junto al .exe
// (o junto al .exe, como en versiones anteriores). Sus dependencias se buscan en su misma carpeta.
inline void* LoadLib(const char* base) {
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring root(exe);
    root = root.substr(0, root.find_last_of(L"\\/") + 1);
    for (const std::wstring& dir : {root + L"ffmpeg\\", root}) {
        const std::wstring pat = dir + std::wstring(base, base + strlen(base)) + L"-*.dll";
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW(pat.c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE) continue;
        FindClose(h);
        if (void* lib = (void*)LoadLibraryExW((dir + fd.cFileName).c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH)) return lib;
    }
    return nullptr;
}
inline void* Sym(void* lib, const char* n) { return lib ? (void*)GetProcAddress((HMODULE)lib, n) : nullptr; }
#else
inline void* LoadLib(const char* base) {
    const std::string n = std::string("lib") + base + ".so";
    return dlopen(n.c_str(), RTLD_NOW | RTLD_GLOBAL);
}
inline void* Sym(void* lib, const char* n) { return lib ? dlsym(lib, n) : nullptr; }
#endif
}  // namespace ffmpeg
