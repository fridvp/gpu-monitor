#include "DynamicLibrary.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dlfcn.h>
#endif

DynamicLibrary::DynamicLibrary(const std::string& path) {
    load(path);
}

DynamicLibrary::~DynamicLibrary() {
    unload();
}

DynamicLibrary::DynamicLibrary(DynamicLibrary&& other) noexcept
: m_handle(std::exchange(other.m_handle, nullptr)) {}

DynamicLibrary& DynamicLibrary::operator=(DynamicLibrary&& other) noexcept {
    if (this != &other) {
        unload();
        m_handle = std::exchange(other.m_handle, nullptr);
    }
    return *this;
}

bool DynamicLibrary::load(const std::string& path) {
    unload();
    #ifdef _WIN32
    m_handle = static_cast<void*>(LoadLibraryA(path.c_str()));
    #else
    // RTLD_LAZY — быстрее загружает; RTLD_LOCAL — не засоряет глобальную таблицу символов
    m_handle = dlopen(path.c_str(), RTLD_LAZY | RTLD_LOCAL);
    #endif
    return m_handle != nullptr;
}

void DynamicLibrary::unload() {
    if (!m_handle) return;
    #ifdef _WIN32
    FreeLibrary(static_cast<HMODULE>(m_handle));
    #else
    dlclose(m_handle);
    #endif
    m_handle = nullptr;
}

void* DynamicLibrary::getRawSymbol(const std::string& name) const {
    if (!m_handle) return nullptr;
    #ifdef _WIN32
    return reinterpret_cast<void*>(
        GetProcAddress(static_cast<HMODULE>(m_handle), name.c_str())
    );
    #else
    return dlsym(m_handle, name.c_str());
    #endif
}
