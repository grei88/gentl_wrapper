/**
 * @file library.cpp
 * @brief Laden einer .cti unter Windows und Linux.
 */
#include "library.h"

#include "error.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace gtwlib {
namespace {

#ifdef _WIN32

void* open(const std::filesystem::path& file) {
    // Abhängigkeiten des Producers neben seiner .cti suchen, nicht neben dem Programm.
    const HMODULE h = LoadLibraryExW(file.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (h) return h;
    const DWORD code = GetLastError();
    std::string text = "LoadLibrary " + file.u8string() + ": Windows error " + std::to_string(code);
    if (code == ERROR_MOD_NOT_FOUND) text += " (a DLL required by the producer is missing)";
    if (code == ERROR_BAD_EXE_FORMAT) text += " (not a 64-bit library)";
    throw Failure(GTW_ERR_LOAD, text);
}

void* symbol(void* lib, const char* name) { return reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(lib), name)); }
void close(void* lib) { FreeLibrary(static_cast<HMODULE>(lib)); }

#else

void* open(const std::filesystem::path& file) {
    // RTLD_LOCAL: Alle Producer haben gleichnamige Symbole, sie dürfen sich nicht mischen.
    if (void* h = dlopen(file.c_str(), RTLD_NOW | RTLD_LOCAL)) return h;
    const char* e = dlerror();
    throw Failure(GTW_ERR_LOAD, e ? e : "dlopen failed");
}

void* symbol(void* lib, const char* name) { return dlsym(lib, name); }
void close(void* lib) { dlclose(lib); }

#endif

}

Library loadProducer(const std::filesystem::path& path) {
    std::error_code ec;
    const auto file = std::filesystem::absolute(path, ec);
    if (ec || !std::filesystem::is_regular_file(file, ec)) throw Failure(GTW_ERR_NOT_FOUND, "File not found: " + path.u8string());

    Library lib;
    lib.handle = open(file);
    std::string missing;
#define GTW_O(name, params) lib.api.name = reinterpret_cast<decltype(lib.api.name)>(symbol(lib.handle, #name));
#define GTW_M(name, params) \
    GTW_O(name, params) \
    if (!lib.api.name) missing += " " #name;
    GTW_GENTL_FUNCTIONS(GTW_M, GTW_O)
#undef GTW_M
#undef GTW_O
    if (!missing.empty()) {
        close(lib.handle);
        throw Failure(GTW_ERR_LOAD, file.u8string() + " is not a complete GenTL producer, missing:" + missing);
    }
    return lib;
}

}
