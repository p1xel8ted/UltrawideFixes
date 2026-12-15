#include <windows.h>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "minhook/include/MinHook.h"

// Castlevania Dominus Collection ultrawide fix.
// The game's menus and screen layouts are Squirrel scripts, read as text when it starts. Each one
// passes through here on its way in, and a few lines are added to the ones that lay out the DS
// screens and show the start-up logos. The script reader is found by a message it prints, so an update that only moves code
// around does not break this.

#define FIX_VERSION "0.1.0"

static char g_folder[MAX_PATH];
static char g_iniPath[MAX_PATH];
static char g_logPath[MAX_PATH];

static void Log(const char* format, ...)
{
    FILE* file = nullptr;
    if (fopen_s(&file, g_logPath, "a") != 0)
    {
        return;
    }

    // Seconds since the game started.
    static const ULONGLONG started = GetTickCount64();
    fprintf(file, "[%5.1f] ", (GetTickCount64() - started) / 1000.0);

    va_list args;
    va_start(args, format);
    vfprintf(file, format, args);
    va_end(args);
    fputc('\n', file);
    fclose(file);
}

struct Section
{
    uint8_t* start;
    size_t size;
};

static Section g_text, g_rdata, g_data;

static bool ReadSections()
{
    uint8_t* base = (uint8_t*)GetModuleHandleA(nullptr);
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++, section++)
    {
        Section s = { base + section->VirtualAddress, section->Misc.VirtualSize };
        if (strncmp((char*)section->Name, ".text", 8) == 0) g_text = s;
        if (strncmp((char*)section->Name, ".rdata", 8) == 0) g_rdata = s;
        if (strncmp((char*)section->Name, ".data", 8) == 0) g_data = s;
    }

    return g_text.start && g_rdata.start && g_data.start;
}

static const char* FindText(const char* in, size_t inSize, const char* what)
{
    size_t length = strlen(what);
    for (const char* p = in; p + length <= in + inSize; p++)
    {
        if (*p == *what && memcmp(p, what, length) == 0) return p;
    }

    return nullptr;
}

// The function that takes a script's text and compiles it. It is the only one that uses this
// (misspelt) message: lea rdx, "Unrecognozed ecoding".
// The message has to be in the game once and be used from one place, or nothing is changed.
static void* FindScriptReader()
{
    static const char Message[] = "Unrecognozed ecoding";
    const char* message = nullptr;
    int messages = 0;
    const char* rdataEnd = (char*)g_rdata.start + g_rdata.size;
    for (const char* p = (char*)g_rdata.start; (p = FindText(p, rdataEnd - p, Message)) != nullptr; p++)
    {
        message = p;
        messages++;
    }

    uint8_t* use = nullptr;
    int uses = 0;
    if (messages == 1)
    {
        uint8_t* end = g_text.start + g_text.size - 7;
        for (uint8_t* p = g_text.start; p < end; p++)
        {
            if (p[0] != 0x48 || p[1] != 0x8D || p[2] != 0x15) continue;
            int32_t offset;
            memcpy(&offset, p + 3, 4);
            if ((const char*)p + 7 + offset != message) continue;
            use = p;
            uses++;
        }
    }

    void* reader = nullptr;
    if (uses == 1)
    {
        DWORD64 base = 0;
        RUNTIME_FUNCTION* function = RtlLookupFunctionEntry((DWORD64)use, &base, nullptr);
        if (function != nullptr) reader = (void*)(base + function->BeginAddress);
    }

    if (reader != nullptr)
    {
        Log("Script reader: found at game.exe+%llX (its message is in the game once, used once)",
            (unsigned long long)((uint8_t*)reader - (uint8_t*)GetModuleHandleA(nullptr)));
    }
    else
    {
        Log("Script reader: not found (its message is in the game %d times, used %d times)", messages, uses);
    }

    return reader;
}

// --- script changes ---

// Worked out from the window's shape each time the screens are placed, so resizing the window
// works. Each layout is recognised by where it puts the main screen, the same way the game's own
// scripts tell them apart, and grows until its tallest part reaches the top and bottom or its
// widest part reaches the sides. The DS-style layout (one screen above the other) already does.
// Lines the scripts print with "uw_log " in front end up in the fix's log.
static const char Helpers[] =
    "\r\n"
    "function uw_layout_scale(setting_screen)\r\n"
    "{\r\n"
    "  local bounds = System.getScreenBounds();\r\n"
    "  local wide = (bounds.width.tofloat() * SCREEN_YSIZE) / (bounds.height.tofloat() * SCREEN_XSIZE);\r\n"
    "  local x = abs(setting_screen.get_pos_x(0).tointeger());\r\n"
    "  local room = 1.0;\r\n"
    "  switch (x) {\r\n"
    "  case 320: room = 1080.0 / 960.0; break;\r\n"
    "  case 272: room = 540.0 / 524.0; break;\r\n"
    "  case 480: room = 1080.0 / 720.0; break;\r\n"
    "  case 384: room = 1080.0 / 864.0; break;\r\n"
    "  }\r\n"
    "  local scale = min(wide, room);\r\n"
    "  if (scale < 1.0) scale = 1.0;\r\n"
    "  local state = bounds.width + \"x\" + bounds.height + \" \" + x;\r\n"
    "  if (!(\"uw_layout_logged\" in getroottable()) || ::uw_layout_logged != state) {\r\n"
    "    ::uw_layout_logged <- state;\r\n"
    "    local what = \"uw_log Screen layout with its main screen \" + x + \" from the centre, in a \" + bounds.width + \"x\" + bounds.height + \" window: \";\r\n"
    "    local why = \" (the window is \" + wide + \" times as wide as 16:9, and the layout has room to grow \" + room + \" times before it touches the top and bottom)\\n\";\r\n"
    "    if (scale > 1.0) print(what + \"drawn \" + scale + \" times the game's size\" + why);\r\n"
    "    else print(what + \"left at the game's size\" + why);\r\n"
    "  }\r\n"
    "  return scale;\r\n"
    "}\r\n"
    "\r\n"
    // The touch control hints drawn beside the screens have to grow with them.
    "function uw_fit_hints()\r\n"
    "{\r\n"
    "  if (!(\"g_emblem_motion\" in getroottable()) || ::g_emblem_motion == null || ::g_systemdata == null) return;\r\n"
    "  local scale = ::uw_layout_scale(::g_systemdata.get_value(SystemDataValueIndex.SETTING_SCREEN));\r\n"
    "  ::g_emblem_motion.setZoom(scale, scale);\r\n"
    "  if (!(\"uw_hints_logged\" in getroottable()) || ::uw_hints_logged != scale) {\r\n"
    "    ::uw_hints_logged <- scale;\r\n"
    "    print(\"uw_log Touch control hints beside the screens: drawn \" + scale + \" times the game's size, to match the layout\\n\");\r\n"
    "  }\r\n"
    "}\r\n";

static bool g_largerLayouts, g_skipLogos;
static const bool g_always = true;

struct Edit
{
    const bool* setting; // the ini setting that turns it on
    const char* settingName;
    const char* script;  // the end of the script's name
    const char* after;   // text in the script, or nullptr for the end of it
    const char* add;
    const char* what;    // for the log
    bool needed;         // warn if a script with this name does not have the text
};

static const Edit Edits[] = {
    // Where the game sizes and places each screen of a layout inside a 16:9 box.
    { &g_largerLayouts, "LargerLayouts", "setting_screen_sys.nut", "local scale = min(SCREEN_XSIZE / width169, SCREEN_YSIZE / height169);",
      " scale /= ::uw_layout_scale(setting_screen);", "the size the game works out for a layout's 16:9 box now takes the window's real shape into account", true },
    { &g_largerLayouts, "LargerLayouts", "setting_screen_sys.nut", "_set2emu_screen_parameter_3d_parameter(_systemdata, _emu_task, mode_3d);",
      " ::uw_fit_hints();", "the touch control hints are resized each time the screens are placed", true },
    { &g_largerLayouts, "LargerLayouts", "setting_screen_sys.nut", nullptr, Helpers, "the fix's two functions, uw_layout_scale and uw_fit_hints, added at the end", true },
    // Where the hints are told which layout is in use: when a game starts and when the layout is changed.
    { &g_largerLayouts, "LargerLayouts", "title_standalone.nut", "::g_emblem_motion.setVariable(\"screen_select\", scr + 1);",
      " ::uw_fit_hints();", "the touch control hints are resized when a game starts", false },
    { &g_largerLayouts, "LargerLayouts", "pause_main_dra.nut", "::g_emblem_motion.setVariable(\"screen_reverse\", m_screen_type/5 + 1);",
      " ::uw_fit_hints();", "the touch control hints are resized when the layout is changed in the Pause Menu", true },
    // The warning and company logos are a list the game works through, and it moves straight on when
    // the list has nothing it can show.
    { &g_skipLogos, "SkipLogos", "mode_logo.nut", "local path = conv_path(CONFIG_TITLE_LOGO_PATH, ::get_package_dev_id());",
      " print(\"uw_log Start-up screens (rating, company, warning): the game had \" + (key_list != null ? key_list.len() : 0) + \" to show, all skipped\\n\"); key_list = [];",
      "the list of start-up screens is emptied before the game shows any", true },
    // The version shown in the corner of the title screen, printed so it can go in the log.
    { &g_always, nullptr, "mode_title.nut", "m_indicator.print( \"Ver.\" + system_prof.root[spec_rev] );",
      " if (!(\"uw_version_logged\" in getroottable())) { ::uw_version_logged <- true; print(\"uw_log Game version on the title screen: \" + system_prof.root[spec_rev] + \"\\n\"); }",
      "the version text is copied to this log when the title screen shows it", true },
};

// --- the game's version ---

// The scripts' print goes to one function kept in the script engine's shared data. Ours takes its
// place, writes the fix's own lines to the log and passes everything else on.
// Where that is kept is read out of the engine's own printf for scripts, which fetches it:
// mov rax, [rbx+shared data]; mov r10, [rax+print]; test r10, r10. The function is found through
// the list the engine registers it from, where its address sits beside the name "printf".
static int g_sharedDataOffset, g_printOffset;

static bool FindPrintSlot()
{
    static const char Name[] = "\0printf";
    const char* name = nullptr;
    int names = 0;
    for (const char* p = (char*)g_rdata.start; p + sizeof(Name) <= (char*)g_rdata.start + g_rdata.size; p++)
    {
        if (memcmp(p, Name, sizeof(Name)) != 0) continue;
        name = p + 1;
        names++;
    }

    uint8_t* function = nullptr;
    int entries = 0;
    if (names == 1)
    {
        for (uint8_t* p = g_data.start; p + 16 <= g_data.start + g_data.size; p += 8)
        {
            if (*(const char**)p != name) continue;
            function = *(uint8_t**)(p + 8);
            entries++;
        }
    }

    uint8_t* fetch = nullptr;
    int fetches = 0;
    DWORD64 base = 0;
    RUNTIME_FUNCTION* range = nullptr;
    if (entries == 1 && function >= g_text.start && function < g_text.start + g_text.size)
    {
        range = RtlLookupFunctionEntry((DWORD64)function, &base, nullptr);
    }

    if (range != nullptr)
    {
        uint8_t* end = (uint8_t*)base + range->EndAddress - 17;
        for (uint8_t* p = (uint8_t*)base + range->BeginAddress; p <= end; p++)
        {
            if (p[0] != 0x48 || p[1] != 0x8B || p[2] != 0x83 || p[7] != 0x4C || p[8] != 0x8B || p[9] != 0x90
                || p[14] != 0x4D || p[15] != 0x85 || p[16] != 0xD2) continue;
            fetch = p;
            fetches++;
        }
    }

    if (fetches == 1)
    {
        memcpy(&g_sharedDataOffset, fetch + 3, 4);
        memcpy(&g_printOffset, fetch + 10, 4);
        bool sane = g_sharedDataOffset > 0 && g_sharedDataOffset < 0x1000 && g_printOffset > 0 && g_printOffset < 0x1000
            && g_sharedDataOffset % 8 == 0 && g_printOffset % 8 == 0;
        if (sane)
        {
            Log("Script print slot: found from the engine's printf at game.exe+%llX (the name \"printf\" is in the game once, listed once, and the function fetches the slot in one place). Shared data is %d into the script engine, the print function %d into that",
                (unsigned long long)(function - (uint8_t*)GetModuleHandleA(nullptr)), g_sharedDataOffset, g_printOffset);
            return true;
        }

        Log("Script print slot: not usable, the engine's printf gives offsets %d and %d, which are not sensible", g_sharedDataOffset, g_printOffset);
    }
    else
    {
        Log("Script print slot: not found (the name \"printf\" is in the game %d times, listed %d times, and its function fetches the slot in %d places)", names, entries, fetches);
    }

    Log("Lines from inside the scripts (layout sizes, skipped screens, game version) will be missing from this log. The changes themselves still work");
    g_printOffset = 0;
    return false;
}

typedef void (*PrintFn)(void* vm, const char* format, ...);
static PrintFn g_print;

static void PrintHook(void* vm, const char* format, ...)
{
    char text[512];
    va_list args;
    va_start(args, format);
    vsnprintf_s(text, _TRUNCATE, format, args);
    va_end(args);

    static const char Marker[] = "uw_log ";
    if (strncmp(text, Marker, sizeof(Marker) - 1) == 0)
    {
        text[strcspn(text, "\r\n")] = '\0';
        Log("%s", text + sizeof(Marker) - 1);
        return;
    }

    if (g_print != nullptr) g_print(vm, "%s", text);
}

static void ListenToPrint(void* vm)
{
    static bool done = false;
    if (done || vm == nullptr || g_printOffset == 0) return;
    done = true;

    uint8_t* shared = *(uint8_t**)((uint8_t*)vm + g_sharedDataOffset);
    MEMORY_BASIC_INFORMATION info;
    if (shared == nullptr || !VirtualQuery(shared + g_printOffset, &info, sizeof(info)) || info.State != MEM_COMMIT
        || !(info.Protect & PAGE_READWRITE))
    {
        Log("Script print: not found, the script engine has no readable shared data at the place its printf gave. Lines from inside the scripts (layout sizes, skipped screens, game version) will be missing from this log; the changes themselves still work");
        return;
    }

    // What is there now has to be nothing or a function in the game, or this is not the right place.
    uint8_t* current = *(uint8_t**)(shared + g_printOffset);
    if (current != nullptr && (current < g_text.start || current >= g_text.start + g_text.size))
    {
        Log("Script print: not found, the slot holds %p, which is not a function in game.exe. Lines from inside the scripts (layout sizes, skipped screens, game version) will be missing from this log; the changes themselves still work", current);
        return;
    }

    g_print = (PrintFn)current;
    *(PrintFn*)(shared + g_printOffset) = PrintHook;
    if (current != nullptr)
    {
        Log("Script print: found, was game.exe+%llX, now passes through the fix first so the scripts can write to this log",
            (unsigned long long)(current - (uint8_t*)GetModuleHandleA(nullptr)));
    }
    else
    {
        Log("Script print: found, the game had none set, now goes to the fix so the scripts can write to this log");
    }
}

static bool EndsWith(const char* text, const char* end)
{
    size_t length = strlen(text), endLength = strlen(end);
    return length >= endLength && _stricmp(text + length - endLength, end) == 0;
}

typedef __int64 (*ReadScriptFn)(void* vm, const char* text, int size, const char* name, int raiseError);
static ReadScriptFn g_readScript;

static __int64 ReadScriptHook(void* vm, const char* text, int size, const char* name, int raiseError)
{
    ListenToPrint(vm);
    if (text == nullptr || size <= 0 || name == nullptr)
    {
        return g_readScript(vm, text, size, name, raiseError);
    }

    int originalSize = size, edits = 0;
    char* changed = nullptr;
    for (const Edit& edit : Edits)
    {
        if (!EndsWith(name, edit.script)) continue;
        if (!*edit.setting)
        {
            Log("Script %s: %s is 0, so this is left as the game has it: %s", name, edit.settingName, edit.what);
            continue;
        }

        const char* at = text + size;
        if (edit.after != nullptr)
        {
            at = FindText(text, size, edit.after);
            if (at == nullptr)
            {
                if (edit.needed)
                {
                    Log("Script %s: NOT changed, the game's script is different from 1.003.001. Looked for \"%s\" and it is not there. Not done: %s", name, edit.after, edit.what);
                }
                else
                {
                    Log("Script %s: nothing to change here, this game's copy has no \"%s\"", name, edit.after);
                }
                continue;
            }
            at += strlen(edit.after);
        }

        size_t before = at - text, added = strlen(edit.add);
        char* next = (char*)malloc(size + added);
        memcpy(next, text, before);
        memcpy(next + before, edit.add, added);
        memcpy(next + before + added, at, size - before);
        free(changed);
        changed = next;
        text = next;
        size += (int)added;
        edits++;
        Log("Script %s: changed at character %zu of %d, %zu characters added: %s", name, before, originalSize, added, edit.what);
    }

    __int64 result = g_readScript(vm, text, size, name, raiseError);
    if (edits > 0)
    {
        Log("Script %s: loaded with %d change(s), %d characters, was %d, the game's result %lld", name, edits, size, originalSize, result);
    }
    else
    {
        Log("Script %s: loaded as it is, %d characters", name, size);
    }

    free(changed);
    return result;
}

// --- what goes at the top of the log ---

static bool InGameFolder(const char* file)
{
    char path[MAX_PATH];
    sprintf_s(path, "%s\\%s", g_folder, file);
    return GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
}

static void LogGame()
{
    uint8_t* base = (uint8_t*)GetModuleHandleA(nullptr);
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);

    char exe[MAX_PATH];
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    WIN32_FILE_ATTRIBUTE_DATA file = {};
    GetFileAttributesExA(exe, GetFileExInfoStandard, &file);

    // The file version, read from the exe's own version block.
    char version[64] = "no file version";
    HRSRC found = FindResourceA(nullptr, MAKEINTRESOURCEA(1), (LPCSTR)RT_VERSION);
    if (found != nullptr)
    {
        const uint8_t* data = (const uint8_t*)LoadResource(nullptr, found);
        DWORD size = SizeofResource(nullptr, found);
        for (DWORD i = 0; data != nullptr && i + sizeof(VS_FIXEDFILEINFO) <= size; i += 4)
        {
            const VS_FIXEDFILEINFO* info = (const VS_FIXEDFILEINFO*)(data + i);
            if (info->dwSignature != 0xFEEF04BD) continue;
            sprintf_s(version, "version %u.%u.%u.%u", HIWORD(info->dwFileVersionMS), LOWORD(info->dwFileVersionMS),
                HIWORD(info->dwFileVersionLS), LOWORD(info->dwFileVersionLS));
            break;
        }
    }

    Log("Game: %s, %s, %lu bytes, built %08lX, %s", strrchr(exe, '\\') + 1, version, file.nFileSizeLow,
        nt->FileHeader.TimeDateStamp, InGameFolder("steam_api64.dll") ? "Steam" : "store not known");
}

static void LogSystem()
{
    HMODULE ntdll = GetModuleHandleA("ntdll.dll");
    typedef const char* (*WineVersionFn)();
    WineVersionFn wineVersion = (WineVersionFn)GetProcAddress(ntdll, "wine_get_version");

    RTL_OSVERSIONINFOW os = { sizeof(os) };
    typedef LONG (WINAPI* GetVersionFn)(RTL_OSVERSIONINFOW*);
    GetVersionFn getVersion = (GetVersionFn)GetProcAddress(ntdll, "RtlGetVersion");
    if (getVersion != nullptr) getVersion(&os);

    if (wineVersion != nullptr)
    {
        Log("System: Wine %s (reports Windows %lu.%lu build %lu)", wineVersion(), os.dwMajorVersion, os.dwMinorVersion, os.dwBuildNumber);
    }
    else
    {
        Log("System: Windows %lu.%lu build %lu", os.dwMajorVersion, os.dwMinorVersion, os.dwBuildNumber);
    }

    DISPLAY_DEVICEA device = { sizeof(device) };
    for (DWORD i = 0; EnumDisplayDevicesA(nullptr, i, &device, 0); i++)
    {
        if (device.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE) break;
    }

    Log("Graphics: %s, DirectX 11", device.DeviceString[0] ? device.DeviceString : "card not known");

    DEVMODEA mode = {};
    mode.dmSize = sizeof(mode);
    EnumDisplaySettingsA(nullptr, ENUM_CURRENT_SETTINGS, &mode);
    Log("Monitor: %lux%lu at %lu Hz, %d connected", mode.dmPelsWidth, mode.dmPelsHeight, mode.dmDisplayFrequency, GetSystemMetrics(SM_CMONITORS));
}

// The loader is whichever of the usual stand-in DLLs sits in the game folder and is loaded.
static void LogLoaderAndMods(HMODULE self)
{
    static const char* Loaders[] = { "winmm.dll", "dinput8.dll", "version.dll", "dsound.dll", "winhttp.dll", "wininet.dll",
        "d3d9.dll", "d3d11.dll", "dxgi.dll", "xinput1_3.dll", "xinput9_1_0.dll", "msacm32.dll", "msvfw32.dll", "bink2w64.dll" };
    const char* loader = "not one of the usual names";
    for (const char* name : Loaders)
    {
        char path[MAX_PATH];
        HMODULE module = GetModuleHandleA(name);
        if (module == nullptr || !GetModuleFileNameA(module, path, MAX_PATH)) continue;
        *strrchr(path, '\\') = '\0';
        if (_stricmp(path, g_folder) != 0) continue;
        loader = name;
        break;
    }

    Log("Loader: %s", loader);

    char ours[MAX_PATH], pattern[MAX_PATH];
    GetModuleFileNameA(self, ours, MAX_PATH);
    sprintf_s(pattern, "%s\\*.asi", g_folder);
    WIN32_FIND_DATAA entry;
    HANDLE search = FindFirstFileA(pattern, &entry);
    int others = 0;
    if (search != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (_stricmp(entry.cFileName, strrchr(ours, '\\') + 1) == 0) continue;
            Log("Other mod: %s", entry.cFileName);
            others++;
        } while (FindNextFileA(search, &entry));
        FindClose(search);
    }

    if (others == 0) Log("Other mods: none beside this one");
}

static BOOL CALLBACK FindGameWindow(HWND window, LPARAM result)
{
    DWORD process = 0;
    GetWindowThreadProcessId(window, &process);
    if (process != GetCurrentProcessId() || !IsWindowVisible(window) || GetWindow(window, GW_OWNER) != nullptr) return TRUE;
    *(HWND*)result = window;
    return FALSE;
}

// Writes the game's window size once it has a window, and again whenever it changes.
static DWORD WINAPI WatchWindow(LPVOID)
{
    int lastWidth = 0, lastHeight = 0;
    bool lastWindowed = false;
    for (;;)
    {
        Sleep(1000);
        HWND window = nullptr;
        EnumWindows(FindGameWindow, (LPARAM)&window);
        RECT client;
        if (window == nullptr || !GetClientRect(window, &client) || client.right == 0 || client.bottom == 0) continue;

        bool windowed = (GetWindowLongPtrA(window, GWL_STYLE) & WS_CAPTION) == WS_CAPTION;
        if (client.right == lastWidth && client.bottom == lastHeight && windowed == lastWindowed) continue;
        lastWidth = client.right;
        lastHeight = client.bottom;
        lastWindowed = windowed;
        Log("Game window: now %dx%d, %s, %.3f times as wide as 16:9", lastWidth, lastHeight, windowed ? "windowed" : "full screen",
            (lastWidth * 9.0) / (lastHeight * 16.0));
    }
}

static void Install(HMODULE self)
{
    GetModuleFileNameA(self, g_folder, MAX_PATH);
    *strrchr(g_folder, '\\') = '\0';
    sprintf_s(g_iniPath, "%s\\CastlevaniaDominusCollection.Ultrawide.ini", g_folder);
    sprintf_s(g_logPath, "%s\\CastlevaniaDominusCollection.Ultrawide.log", g_folder);
    DeleteFileA(g_logPath);

    bool haveIni = GetFileAttributesA(g_iniPath) != INVALID_FILE_ATTRIBUTES;
    g_largerLayouts = GetPrivateProfileIntA("Display", "LargerLayouts", 1, g_iniPath) != 0;
    g_skipLogos = GetPrivateProfileIntA("General", "SkipLogos", 1, g_iniPath) != 0;

#ifdef _DEBUG
    Log("Castlevania Dominus Collection ultrawide fix " FIX_VERSION ", Debug, built " __DATE__);
#else
    Log("Castlevania Dominus Collection ultrawide fix " FIX_VERSION ", Release, built " __DATE__);
#endif
    LogLoaderAndMods(self);
    LogGame();
    LogSystem();
    Log("Settings file CastlevaniaDominusCollection.Ultrawide.ini: %s", haveIni ? "found beside the fix" : "not found, both settings take their default of 1");
    Log("Setting [Display] LargerLayouts = %d: %s", g_largerLayouts,
        g_largerLayouts ? "the DS screen layouts grow to the full height on windows wider than 16:9" : "the screen layouts are left as the game has them");
    Log("Setting [General] SkipLogos = %d: %s", g_skipLogos,
        g_skipLogos ? "the rating, company and warning screens are skipped" : "the start-up screens are shown as normal");
    Log("Settings are read once, here. A change to the file takes effect the next time the game starts");
    CloseHandle(CreateThread(nullptr, 0, WatchWindow, nullptr, 0, nullptr));

    void* reader = ReadSections() ? FindScriptReader() : nullptr;
    if (reader != nullptr) FindPrintSlot();
    if (reader == nullptr)
    {
        Log("Nothing in the game is changed: larger layouts, the logo skip and the lines from inside the scripts all need the script reader");
        return;
    }

    MH_STATUS status = MH_Initialize();
    if (status == MH_OK) status = MH_CreateHook(reader, (void*)&ReadScriptHook, (void**)&g_readScript);
    if (status == MH_OK) status = MH_EnableHook(reader);
    if (status != MH_OK)
    {
        Log("Script reader hook: failed, MinHook says %s. Nothing in the game is changed", MH_StatusToString(status));
        return;
    }

    Log("Script reader hook: in place at game.exe+%llX. Every script the game loads passes through the fix, which adds its lines to the ones listed below as they load",
        (unsigned long long)((uint8_t*)reader - (uint8_t*)GetModuleHandleA(nullptr)));
}

BOOL WINAPI DllMain(HMODULE module, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        char exe[MAX_PATH];
        GetModuleFileNameA(nullptr, exe, MAX_PATH);
        if (_stricmp(strrchr(exe, '\\') + 1, "game.exe") != 0) return FALSE;

        DisableThreadLibraryCalls(module);
        Install(module);
    }

    return TRUE;
}
