#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "GameRuntime.hpp"
#include <cassert>
#include <iostream>

int main()
{
    const auto host = GetModuleHandleW(nullptr);
    assert(game_runtime::game_module() == host && !game_runtime::is_s2x());
    const auto stock = LoadLibraryW(L"obj\\runtime-fixture\\s2_mp64_ship.exe");
    assert(stock && stock != host && game_runtime::game_module() == stock);
    const auto s2x = LoadLibraryW(L"obj\\runtime-fixture\\s2x_mp64_ship.exe");
    assert(s2x && s2x != host && game_runtime::game_module() == s2x && game_runtime::is_s2x());
    assert(GetModuleHandleW(nullptr) == host); // Dummy HWND registration keeps the host.
    assert(game_runtime::module_path(s2x).filename() == L"s2x_mp64_ship.exe");
    assert(!game_runtime::supported_s2x()); // Named module alone cannot enable unknown offsets.
    FreeLibrary(s2x); assert(game_runtime::game_module() == stock && !game_runtime::is_s2x());
    FreeLibrary(stock); assert(game_runtime::game_module() == host);

    std::ofstream("obj/runtime-fixture/abc.txt", std::ios::binary) << "abc";
    assert(game_runtime::sha256_file(L"obj/runtime-fixture/abc.txt") ==
        "BA7816BF8F01CFEA414140DE5DAE2223B00361A396177A9CB410FF61F20015AD");
    assert(game_runtime::sha256_file(L"obj/runtime-fixture/missing.txt").empty());
    auto* bytes = static_cast<char*>(VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    assert(bytes);
    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(bytes);
    dos->e_magic = IMAGE_DOS_SIGNATURE; dos->e_lfanew = 128;
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(bytes + 128);
    nt->Signature = IMAGE_NT_SIGNATURE; nt->OptionalHeader.Magic = IMAGE_NT_OPTIONAL_HDR64_MAGIC;
    nt->FileHeader.TimeDateStamp = s2x_policy::timestamp; nt->OptionalHeader.SizeOfImage = s2x_policy::image_size;
    assert(game_runtime::known_s2x_image(reinterpret_cast<HMODULE>(bytes)));
    ++nt->FileHeader.TimeDateStamp; assert(!game_runtime::known_s2x_image(reinterpret_cast<HMODULE>(bytes)));
    --nt->FileHeader.TimeDateStamp; dos->e_lfanew = 4090;
    assert(!game_runtime::known_s2x_image(reinterpret_cast<HMODULE>(bytes)));
    dos->e_lfanew = 128; DWORD old{}; VirtualProtect(bytes, 4096, PAGE_NOACCESS, &old);
    assert(!game_runtime::known_s2x_image(reinterpret_cast<HMODULE>(bytes)));
    VirtualFree(bytes, 0, MEM_RELEASE);

    assert(s2x_policy::render_window(L"S2", true, true, 1280, 720));
    assert(!s2x_policy::render_window(L"S2x WinConsole", true, true, 1280, 720));
    assert(!s2x_policy::render_window(L"CoD Splash Screen", true, true, 1280, 720));
    assert(!s2x_policy::render_window(L"S2", false, true, 1280, 720));
    assert(!s2x_policy::render_window(L"S2", true, false, 1280, 720));
    assert(!s2x_policy::render_window(L"S2", true, true, 100, 100));
    assert(!game_runtime::is_game_window(nullptr));
    std::cout << "Game runtime: host/module separation, ASLR module lookup, exact PE rejection, SHA256 and window filtering passed\n";
}
