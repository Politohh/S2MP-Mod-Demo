#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <wincrypt.h>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include "platform/S2xPolicy.hpp"

#pragma comment(lib, "Advapi32.lib")

namespace game_runtime
{
    // Game RVAs use this module. Window classes still use the host HINSTANCE.
    inline HMODULE game_module()
    {
        if (const auto game = GetModuleHandleW(L"s2x_mp64_ship.exe")) return game;
        if (const auto game = GetModuleHandleW(L"s2_mp64_ship.exe")) return game;
        return GetModuleHandleW(nullptr);
    }

    inline bool is_s2x() { return GetModuleHandleW(L"s2x_mp64_ship.exe") != nullptr; }

    inline std::filesystem::path module_path(HMODULE module)
    {
        std::wstring path(32768, L'\0');
        const auto length = GetModuleFileNameW(module, path.data(), static_cast<DWORD>(path.size()));
        if (!length || length >= path.size()) return {};
        path.resize(length);
        return std::filesystem::path(path);
    }

    inline bool readable(const void* address, std::size_t length)
    {
        MEMORY_BASIC_INFORMATION info{};
        if (!VirtualQuery(address, &info, sizeof(info)) || info.State != MEM_COMMIT
            || (info.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false;
        const auto offset = reinterpret_cast<std::uintptr_t>(address)
            - reinterpret_cast<std::uintptr_t>(info.BaseAddress);
        return offset <= info.RegionSize && length <= info.RegionSize - offset;
    }

    inline bool known_s2x_image(HMODULE module)
    {
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(module);
        if (!readable(dos, sizeof(*dos)) || dos->e_magic != IMAGE_DOS_SIGNATURE
            || dos->e_lfanew < 0 || dos->e_lfanew > 1024 * 1024) return false;
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(
            reinterpret_cast<const char*>(module) + dos->e_lfanew);
        return readable(nt, sizeof(*nt)) && nt->Signature == IMAGE_NT_SIGNATURE
            && nt->OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC
            && s2x_policy::known_image(nt->FileHeader.TimeDateStamp, nt->OptionalHeader.SizeOfImage);
    }

    inline std::string sha256_file(const std::filesystem::path& path)
    {
        HCRYPTPROV provider{};
        HCRYPTHASH hash{};
        if (!CryptAcquireContextW(&provider, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) return {};
        if (!CryptCreateHash(provider, CALG_SHA_256, 0, 0, &hash))
        { CryptReleaseContext(provider, 0); return {}; }
        std::ifstream input(path, std::ios::binary);
        std::array<char, 65536> buffer{};
        bool ok = input.is_open();
        while (ok && input)
        {
            input.read(buffer.data(), buffer.size());
            const auto count = input.gcount();
            if (count && !CryptHashData(hash, reinterpret_cast<const BYTE*>(buffer.data()),
                static_cast<DWORD>(count), 0)) ok = false;
        }
        ok = ok && input.eof() && !input.bad();
        std::array<BYTE, 32> digest{};
        DWORD size = static_cast<DWORD>(digest.size());
        ok = ok && CryptGetHashParam(hash, HP_HASHVAL, digest.data(), &size, 0) && size == digest.size();
        CryptDestroyHash(hash);
        CryptReleaseContext(provider, 0);
        if (!ok) return {};
        constexpr char hex[] = "0123456789ABCDEF";
        std::string result;
        for (auto byte : digest) { result += hex[byte >> 4]; result += hex[byte & 15]; }
        return result;
    }

    inline bool supported_s2x()
    {
        const auto game = GetModuleHandleW(L"s2x_mp64_ship.exe");
        if (!game || !known_s2x_image(game)) return false;
        const auto path = module_path(game);
        return !path.empty() && sha256_file(path) == s2x_policy::runtime_sha256;
    }

    inline bool is_game_window(HWND window, DWORD process = GetCurrentProcessId())
    {
        DWORD owner{};
        GetWindowThreadProcessId(window, &owner);
        wchar_t name[128]{};
        GetClassNameW(window, name, 128);
        RECT rect{};
        GetClientRect(window, &rect);
        return s2x_policy::render_window(name, IsWindowVisible(window) != FALSE,
            owner == process, rect.right - rect.left, rect.bottom - rect.top);
    }

    inline HWND game_window(DWORD process = GetCurrentProcessId())
    {
        struct Search { DWORD pid; HWND window{}; } search{process};
        EnumWindows([](HWND window, LPARAM context) -> BOOL {
            auto& search = *reinterpret_cast<Search*>(context);
            if (!is_game_window(window, search.pid)) return TRUE;
            search.window = window;
            return FALSE;
        }, reinterpret_cast<LPARAM>(&search));
        return search.window;
    }
}
