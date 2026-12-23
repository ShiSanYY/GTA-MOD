// Gore Limit for larp - runtime patch for GTA VI 1.0.2.1.
//
// Loaded from Larp\mods. DllMain starts a watcher thread that waits for the
// title image, verifies every patch site, and then raises the per-ped limb
// dismemberment limits in memory:
//
//   - the three per-ped dismemberment cooldown branches;
//   - the two secondary cooldown branches in the limb validator;
//   - the four 10-second corpse-window constants.
//
// The game executable on disk is never modified, so larp still identifies
// build 1.0.2.1 and the patch survives larp updates/rebuilds.

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <tlhelp32.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace {

constexpr char kVersion[] = "1.0.0";

struct Site {
    std::uintptr_t rva;
    std::uint8_t expected[6];
    std::uint8_t replacement[6];
    std::uint8_t size;
    const char* label;
};

// Build 1.0.2.1. Every byte is verified before anything is written.
constexpr Site kSites[] = {
    {0x4AEF88E, {0x0F, 0x82, 0x26, 0x02, 0x00, 0x00},
     {0x90, 0x90, 0x90, 0x90, 0x90, 0x90}, 6, "bullet cooldown"},
    {0x4AEFBCC, {0x0F, 0x82, 0x8E, 0x00, 0x00, 0x00},
     {0x90, 0x90, 0x90, 0x90, 0x90, 0x90}, 6, "type-1 cooldown"},
    {0x4AF0044, {0x0F, 0x82, 0x15, 0x02, 0x00, 0x00},
     {0x90, 0x90, 0x90, 0x90, 0x90, 0x90}, 6, "explosion cooldown"},
    {0x4AF0E50, {0x77, 0x2D, 0x00, 0x00, 0x00, 0x00},
     {0x90, 0x90, 0x00, 0x00, 0x00, 0x00}, 2, "secondary cooldown #1"},
    {0x4AF0EB8, {0x77, 0x4B, 0x00, 0x00, 0x00, 0x00},
     {0x90, 0x90, 0x00, 0x00, 0x00, 0x00}, 2, "secondary cooldown #2"},
    {0x4AF0F3A, {0x10, 0x27, 0x00, 0x00, 0x00, 0x00},
     {0xFF, 0xFF, 0xFF, 0x7F, 0x00, 0x00}, 4, "corpse window #1"},
    {0x4AF0F7A, {0x10, 0x27, 0x00, 0x00, 0x00, 0x00},
     {0xFF, 0xFF, 0xFF, 0x7F, 0x00, 0x00}, 4, "corpse window #2"},
    {0x4AF0FA9, {0x10, 0x27, 0x00, 0x00, 0x00, 0x00},
     {0xFF, 0xFF, 0xFF, 0x7F, 0x00, 0x00}, 4, "corpse window #3"},
    {0x4AF0FCD, {0x10, 0x27, 0x00, 0x00, 0x00, 0x00},
     {0xFF, 0xFF, 0xFF, 0x7F, 0x00, 0x00}, 4, "corpse window #4"},
};

HMODULE g_module = nullptr;
std::wstring g_log_path;
bool g_enabled = true;
bool g_log_enabled = true;

std::wstring ModuleDirectory(HMODULE module)
{
    wchar_t path[MAX_PATH]{};
    if (GetModuleFileNameW(module, path, MAX_PATH) == 0)
        return L".";
    std::wstring value(path);
    const auto slash = value.find_last_of(L"\\/");
    return slash == std::wstring::npos ? L"." : value.substr(0, slash);
}

void LoadConfig()
{
    const std::wstring ini = ModuleDirectory(g_module) + L"\\gore_limit.ini";
    g_enabled = GetPrivateProfileIntW(L"gore_limit", L"enabled", 1, ini.c_str()) != 0;
    g_log_enabled = GetPrivateProfileIntW(L"gore_limit", L"log", 1, ini.c_str()) != 0;
    g_log_path = ModuleDirectory(g_module) + L"\\gore_limit.log";
}

void Log(const char* text)
{
    OutputDebugStringA(text);
    OutputDebugStringA("\n");

    if (!g_log_enabled || g_log_path.empty())
        return;

    HANDLE file = CreateFileW(g_log_path.c_str(), FILE_APPEND_DATA,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                              OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return;
    DWORD written = 0;
    SetFilePointer(file, 0, nullptr, FILE_END);
    WriteFile(file, text, static_cast<DWORD>(std::strlen(text)), &written, nullptr);
    WriteFile(file, "\r\n", 2, &written, nullptr);
    CloseHandle(file);
}

std::uintptr_t FindGameImage(std::uint32_t& image_size)
{
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    if (snapshot == INVALID_HANDLE_VALUE)
        return 0;

    MODULEENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    std::uintptr_t found = 0;
    if (Module32FirstW(snapshot, &entry)) {
        do {
            const std::wstring name = entry.szModule;
            if (name.rfind(L"larp-image-", 0) == 0 &&
                entry.modBaseSize > 150u * 1024u * 1024u) {
                found = reinterpret_cast<std::uintptr_t>(entry.modBaseAddr);
                image_size = entry.modBaseSize;
                break;
            }
        } while (Module32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);
    return found;
}

bool Patch(std::uintptr_t base)
{
    for (const auto& site : kSites) {
        const auto* address = reinterpret_cast<const std::uint8_t*>(base + site.rva);
        if (std::memcmp(address, site.expected, site.size) != 0) {
            char line[220];
            std::snprintf(line, sizeof(line),
                          "gore_limit: %s mismatch at +0x%llX; build not patched",
                          site.label, static_cast<unsigned long long>(site.rva));
            Log(line);
            return false;
        }
    }

    for (const auto& site : kSites) {
        auto* address = reinterpret_cast<std::uint8_t*>(base + site.rva);
        DWORD old = 0;
        if (!VirtualProtect(address, site.size, PAGE_EXECUTE_READWRITE, &old)) {
            Log("gore_limit: VirtualProtect failed; build not patched");
            return false;
        }
        std::memcpy(address, site.replacement, site.size);
        FlushInstructionCache(GetCurrentProcess(), address, site.size);
        VirtualProtect(address, site.size, old, &old);
    }

    char line[160];
    std::snprintf(line, sizeof(line),
                  "gore_limit: 9 sites patched (%zu cooldown/window edits)",
                  sizeof(kSites) / sizeof(kSites[0]));
    Log(line);
    return true;
}

DWORD WINAPI WatchThread(void*)
{
    char line[160];
    std::snprintf(line, sizeof(line), "gore_limit: v%s watcher started", kVersion);
    Log(line);

    if (!g_enabled) {
        Log("gore_limit: disabled by gore_limit.ini");
        return 0;
    }

    for (int attempt = 0; attempt < 1800; ++attempt) {
        std::uint32_t image_size = 0;
        const std::uintptr_t base = FindGameImage(image_size);
        if (base != 0) {
            std::snprintf(line, sizeof(line),
                          "gore_limit: title image 0x%llX (%u MB) found",
                          static_cast<unsigned long long>(base),
                          image_size / (1024u * 1024u));
            Log(line);
            Patch(base);
            return 0;
        }
        Sleep(100);
    }

    Log("gore_limit: title image not found after 180 s");
    return 0;
}

} // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        g_module = module;
        LoadConfig();
        CreateThread(nullptr, 0, &WatchThread, nullptr, 0, nullptr);
    }
    return TRUE;
}
