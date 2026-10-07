#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include <TlHelp32.h>
#include <shellapi.h>
#include <chrono>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <string>
#include "GameRuntime.hpp"

namespace fs = std::filesystem;
namespace
{
    struct Handle
    {
        HANDLE value{};
        ~Handle() { if (value && value != INVALID_HANDLE_VALUE) CloseHandle(value); }
    };
    std::ofstream log_file;
    HWND status_window{};
    bool check_only{};
    void status(const std::wstring& text)
    {
        if (status_window) SetWindowTextW(status_window, text.c_str());
        const int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
        std::string utf8(size, '\0');
        WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), utf8.data(), size, nullptr, nullptr);
        log_file << utf8 << '\n';
        log_file.flush();
    }
    void require(bool ok, const char* error) { if (!ok) throw std::runtime_error(error); }

    std::optional<MODULEENTRY32W> module(DWORD pid, const wchar_t* name)
    {
        Handle snapshot{CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid)};
        if (snapshot.value == INVALID_HANDLE_VALUE) return {};
        MODULEENTRY32W entry{}; entry.dwSize = sizeof(entry);
        if (Module32FirstW(snapshot.value, &entry)) do {
            if (_wcsicmp(entry.szModule, name) == 0) return entry;
        } while (Module32NextW(snapshot.value, &entry));
        return {};
    }

    void check_files(const fs::path& root, const fs::path& dll)
    {
        require(fs::is_regular_file(root / L"MicrosoftGame.config"),
            "Put this launcher in the WWII Game Pass Content folder, beside MicrosoftGame.config.");
        require(fs::is_regular_file(root / L"s2x.exe"), "Install S2x in this Content folder first. s2x.exe is missing.");
        require(fs::is_regular_file(dll), "s2mp-mod.dll is missing beside the launcher.");
        require(game_runtime::sha256_file(root / L"s2x_mp64_ship.exe") == s2x_policy::runtime_sha256,
            "The S2x WWII runtime is missing or unsupported. See GAMEPASS-SETUP.txt for the supported version.");
    }

    bool mapped_runtime(HANDLE process, const MODULEENTRY32W& game)
    {
        IMAGE_DOS_HEADER dos{}; SIZE_T read{};
        if (!ReadProcessMemory(process, game.modBaseAddr, &dos, sizeof(dos), &read)
            || read != sizeof(dos) || dos.e_magic != IMAGE_DOS_SIGNATURE
            || dos.e_lfanew < 0 || dos.e_lfanew > 1024 * 1024) return false;
        IMAGE_NT_HEADERS64 nt{};
        return ReadProcessMemory(process, game.modBaseAddr + dos.e_lfanew, &nt, sizeof(nt), &read)
            && read == sizeof(nt) && nt.Signature == IMAGE_NT_SIGNATURE
            && nt.OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC
            && s2x_policy::known_image(nt.FileHeader.TimeDateStamp, nt.OptionalHeader.SizeOfImage)
            && game_runtime::sha256_file(game.szExePath) == s2x_policy::runtime_sha256;
    }

    void pump()
    {
        MSG message{};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
        {
            require(message.message != WM_QUIT, "Launch cancelled. S2x was left running.");
            TranslateMessage(&message); DispatchMessageW(&message);
        }
    }

    LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM w, LPARAM l)
    {
        if (message == WM_CLOSE) { PostQuitMessage(0); return 0; }
        return DefWindowProcW(window, message, w, l);
    }

    void load_mod(HANDLE process, DWORD pid, const fs::path& dll)
    {
        require(!module(pid, L"s2mp-mod.dll"), "S2MP is already loaded in this S2x process.");
        const auto load = GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW");
        MEMORY_BASIC_INFORMATION info{};
        require(load && VirtualQuery(reinterpret_cast<const void*>(load), &info, sizeof(info)), "Cannot resolve LoadLibraryW.");
        const auto local_path = game_runtime::module_path(static_cast<HMODULE>(info.AllocationBase));
        const auto remote_module = module(pid, local_path.filename().c_str());
        require(remote_module.has_value(), "The target Windows loader module is unavailable.");
        const auto address = remote_module->modBaseAddr +
            (reinterpret_cast<const BYTE*>(load) - static_cast<const BYTE*>(info.AllocationBase));
        const auto path = fs::absolute(dll).wstring();
        const auto size = (path.size() + 1) * sizeof(wchar_t);
        void* remote = VirtualAllocEx(process, nullptr, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        require(remote != nullptr, "Cannot allocate the DLL path in S2x.");
        SIZE_T written{};
        if (!WriteProcessMemory(process, remote, path.c_str(), size, &written) || written != size)
        { VirtualFreeEx(process, remote, 0, MEM_RELEASE); throw std::runtime_error("Cannot copy the DLL path to S2x."); }
        Handle thread{CreateRemoteThread(process, nullptr, 0,
            reinterpret_cast<LPTHREAD_START_ROUTINE>(address), remote, 0, nullptr)};
        if (!thread.value)
        { VirtualFreeEx(process, remote, 0, MEM_RELEASE); throw std::runtime_error("Cannot load S2MP in S2x. Try running the launcher as administrator."); }
        // Do not free the path while a still-running loader thread may use it.
        require(WaitForSingleObject(thread.value, 30000) == WAIT_OBJECT_0,
            "S2MP loading timed out. See main\\s2mp-gamepass-launcher.log.");
        VirtualFreeEx(process, remote, 0, MEM_RELEASE);
        const auto loaded = module(pid, L"s2mp-mod.dll");
        require(loaded.has_value() && fs::equivalent(fs::path(loaded->szExePath), dll),
            "S2MP did not load from the expected package path.");
    }
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int)
{
    try
    {
        int count{}; wchar_t** args = CommandLineToArgvW(GetCommandLineW(), &count);
        require(args != nullptr, "Cannot read launcher arguments.");
        fs::path root = game_runtime::module_path(nullptr).parent_path();
        const fs::path dll = root / L"s2mp-mod.dll";
        for (int i = 1; i < count; ++i)
        {
            const std::wstring option(args[i]);
            if (option == L"--check") check_only = true;
            else if (option == L"--game-dir" && i + 1 < count) root = args[++i];
            else { LocalFree(args); throw std::runtime_error("Usage: S2MP-GamePass.exe [--game-dir <Content folder>] [--check]"); }
        }
        LocalFree(args);
        root = fs::absolute(root);
        check_files(root, dll);
        fs::create_directories(root / L"main");
        log_file.open(root / L"main" / L"s2mp-gamepass-launcher.log", std::ios::trunc);
        require(log_file.is_open(), "Cannot write the Game Pass launcher log.");
        status(L"S2MP Build 43 / v1.0.10: verified S2x runtime.");
        if (check_only) return 0;

        WNDCLASSW wc{}; wc.hInstance = instance; wc.lpfnWndProc = window_proc;
        wc.lpszClassName = L"S2MPGamePassLauncher"; wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
        RegisterClassW(&wc);
        status_window = CreateWindowW(wc.lpszClassName, L"S2MP Game Pass — starting S2x…",
            WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
            CW_USEDEFAULT, CW_USEDEFAULT, 650, 110, nullptr, nullptr, instance, nullptr);
        status(L"Starting S2x; waiting for the WWII render window…");
        std::wstring command = L"\"" + (root / L"s2x.exe").wstring() + L"\" -multiplayer -nosteam";
        STARTUPINFOW startup{}; startup.cb = sizeof(startup);
        PROCESS_INFORMATION process_info{};
        require(CreateProcessW((root / L"s2x.exe").c_str(), command.data(), nullptr, nullptr,
            FALSE, 0, nullptr, root.c_str(), &startup, &process_info) != FALSE, "Could not start s2x.exe.");
        Handle process{process_info.hProcess}, main_thread{process_info.hThread};
        log_file << "S2x PID " << process_info.dwProcessId << '\n';
        const auto start = GetTickCount64();
        HWND candidate{}; ULONGLONG stable_since{};
        bool verified = false;
        while (GetTickCount64() - start < 240000)
        {
            pump();
            require(WaitForSingleObject(process.value, 0) == WAIT_TIMEOUT, "S2x exited before S2MP could load.");
            const auto game = module(process_info.dwProcessId, L"s2x_mp64_ship.exe");
            if (game && !verified)
            {
                require(mapped_runtime(process.value, *game), "The mapped WWII image did not match the supported runtime.");
                verified = true;
                log_file << "WWII mapped base " << static_cast<void*>(game->modBaseAddr) << '\n';
            }
            const auto window = verified ? game_runtime::game_window(process_info.dwProcessId) : nullptr;
            const auto now = GetTickCount64();
            if (!window || candidate != window) { candidate = window; stable_since = now; }
            // V6.13: five seconds stable plus eight seconds for renderer startup.
            if (candidate && now - stable_since >= 13000)
            {
                status(L"Loading S2MP into S2x…");
                log_file << "Game HWND " << candidate << '\n';
                load_mod(process.value, process_info.dwProcessId, dll);
                status(L"S2MP loaded. F9 / Insert opens the cinematic menu.");
                if (status_window) DestroyWindow(status_window);
                return 0;
            }
            Sleep(100);
        }
        throw std::runtime_error("Timed out waiting for the real WWII window. See main\\s2mp-gamepass-launcher.log.");
    }
    catch (const std::exception& error)
    {
        log_file << "ERROR: " << error.what() << '\n'; log_file.flush();
        if (!check_only) MessageBoxA(nullptr, error.what(), "S2MP Game Pass — Build 43", MB_OK | MB_ICONERROR);
        if (status_window) DestroyWindow(status_window);
        return 1;
    }
}
