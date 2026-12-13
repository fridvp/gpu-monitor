#pragma once

#include <string>
#include <utility>

class DynamicLibrary {
public:
    DynamicLibrary() = default;
    explicit DynamicLibrary(const std::string& path);
    ~DynamicLibrary();

    // Запрещаем копирование (уникальное владение хэндлом)
    DynamicLibrary(const DynamicLibrary&) = delete;
    DynamicLibrary& operator=(const DynamicLibrary&) = delete;

    // Разрешаем перемещение
    DynamicLibrary(DynamicLibrary&& other) noexcept;
    DynamicLibrary& operator=(DynamicLibrary&& other) noexcept;

    bool load(const std::string& path);
    void unload();
    bool isLoaded() const noexcept { return m_handle != nullptr; }

    template <typename FuncPtr>
    FuncPtr getSymbol(const std::string& name) const {
        return reinterpret_cast<FuncPtr>(getRawSymbol(name));
    }

private:
    void* getRawSymbol(const std::string& name) const;
    void* m_handle = nullptr;
};
