#pragma once
#include <iostream>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif

struct sqlite3;
struct sqlite3_stmt;
using sqlite_destructor = void (*)(void*);
using sqlite_callback = int (*)(void*, int, char**, char**);
inline constexpr int SQLITE_OK = 0, SQLITE_ROW = 100, SQLITE_DONE = 101;
#define SQLITE_TRANSIENT reinterpret_cast<sqlite_destructor>(-1)

inline int (*sqlite3_open)(const char*, sqlite3**) = nullptr;
inline int (*sqlite3_close)(sqlite3*) = nullptr;
inline int (*sqlite3_exec)(sqlite3*, const char*, sqlite_callback, void*, char**) = nullptr;
inline int (*sqlite3_prepare_v2)(sqlite3*, const char*, int, sqlite3_stmt**, const char**) = nullptr;
inline int (*sqlite3_step)(sqlite3_stmt*) = nullptr;
inline int (*sqlite3_finalize)(sqlite3_stmt*) = nullptr;
inline int (*sqlite3_bind_text)(sqlite3_stmt*, int, const char*, int, sqlite_destructor) = nullptr;
inline int (*sqlite3_column_count)(sqlite3_stmt*) = nullptr;
inline const unsigned char* (*sqlite3_column_text)(sqlite3_stmt*, int) = nullptr;

inline bool load_sqlite_dll() {
#ifdef _WIN32
    auto lib = LoadLibraryW(L"winsqlite3.dll");
    if (!lib) lib = LoadLibraryW(L"sqlite3.dll");
    auto symbol = [lib](const char* n) { return GetProcAddress(lib, n); };
#elif defined(__APPLE__)
    auto lib = dlopen("/usr/lib/libsqlite3.dylib", RTLD_NOW);
    auto symbol = [lib](const char* n) { return dlsym(lib, n); };
#else
    auto lib = dlopen("libsqlite3.so.0", RTLD_NOW);
    if (!lib) lib = dlopen("libsqlite3.so", RTLD_NOW);
    auto symbol = [lib](const char* n) { return dlsym(lib, n); };
#endif
    if (!lib) { std::cerr << "SQLite 3 library not found.\n"; return false; }
#define LOAD_SQLITE(f) if (!(f = reinterpret_cast<decltype(f)>(symbol(#f)))) return false
    LOAD_SQLITE(sqlite3_open);
    LOAD_SQLITE(sqlite3_close);
    LOAD_SQLITE(sqlite3_exec);
    LOAD_SQLITE(sqlite3_prepare_v2);
    LOAD_SQLITE(sqlite3_step);
    LOAD_SQLITE(sqlite3_finalize);
    LOAD_SQLITE(sqlite3_bind_text);
    LOAD_SQLITE(sqlite3_column_count);
    LOAD_SQLITE(sqlite3_column_text);
#undef LOAD_SQLITE
    return true;
}
