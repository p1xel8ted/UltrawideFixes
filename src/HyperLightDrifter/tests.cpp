#include "dllmain.cpp"
#include <cstdlib>
#include <string>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #expr); exit(1); } } while (0)

#include "HudAnchorTests.h"

static DWORD WINAPI CheckWindowSelection(void*)
{
    // The settings window can appear before the game recreates its main window.
    wchar_t name[64];
    swprintf_s(name, L"DrifterWindow-%lu", GetCurrentProcessId());
    HDESK original = GetThreadDesktop(GetCurrentThreadId());
    HDESK desktop = CreateDesktopW(name, nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    CHECK(desktop && SetThreadDesktop(desktop));
    auto makeWindow = [](DWORD style, HWND owner) {
        HWND window = CreateWindowExW(WS_EX_NOACTIVATE | style, L"Static", L"Test", WS_POPUP | WS_VISIBLE,
            0, 0, 640, 480, owner, nullptr, nullptr, nullptr);
        CHECK(window);
        return window;
    };
    HWND tool = makeWindow(WS_EX_TOOLWINDOW, nullptr);
    HWND owned = makeWindow(0, tool);
    CHECK(FindWindowOfGame(tool, 0) && FindWindowOfGame(owned, 0));
    CHECK(!GameWindow());
    HWND game = makeWindow(0, nullptr);
    HWND menu = makeWindow(WS_EX_TOOLWINDOW, game);
    g_window = menu;
    CHECK(GameWindow() == game);
    CHECK(DestroyWindow(game) && !GameWindow());
    CHECK(DestroyWindow(tool));
    CHECK(SetThreadDesktop(original) && CloseDesktop(desktop));
    puts("PASS owned and tool windows ignored when finding or replacing the game window");
    return 0;
}

static double Number(const uint8_t* p)
{
    double value;
    memcpy(&value, p, sizeof(value));
    return value;
}

static void CheckInstalled(const wchar_t* path)
{
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    CHECK(file != INVALID_HANDLE_VALUE);
    HANDLE map = CreateFileMappingW(file, nullptr, PAGE_READONLY | SEC_IMAGE_NO_EXECUTE, 0, 0, nullptr);
    CHECK(map);
    auto image = (uint8_t*)MapViewOfFile(map, FILE_MAP_READ, 0, 0, 0);
    CHECK(image);
    auto nt = (IMAGE_NT_HEADERS*)(image + ((IMAGE_DOS_HEADER*)image)->e_lfanew);
    CHECK(nt->FileHeader.Machine == IMAGE_FILE_MACHINE_AMD64);
    CHECK(ReadSections(image));
    // The analysis copy of the game has no data.win beside it. Its code can still be checked.
    std::wstring data(path);
    data.replace(data.find_last_of(L"\\/") + 1, std::wstring::npos, L"data.win");
    bool hasAssets = GetFileAttributesW(data.c_str()) != INVALID_FILE_ATTRIBUTES;
    auto assets = ReadAssets(path);
    if (hasAssets)
    {
        CHECK(assets.save >= 0 && assets.inventory >= 0 && assets.logo >= 0 && assets.title >= 0 && assets.logo != assets.title);
        CHECK(assets.credits >= 0 && assets.message >= 0);
        CHECK(assets.hallucination >= 0 && !assets.IsPortrait(assets.hallucination) && !assets.IsPortrait(-1));
        for (int id : assets.portraits) CHECK(id >= 0 && assets.IsPortrait(id));
        for (int id : assets.workshops) CHECK(id >= 0);
        CHECK(assets.distortion >= 0);
    }
    else puts("SKIP sprite and room numbers: no data.win beside the executable");
    // SEC_IMAGE_NO_EXECUTE supplies section layout but does not fix up absolute pointers.
    // Apply the PE's DIR64 relocations to a private copy of the YYC data pages only.
    const auto& reloc = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
    uintptr_t delta = (uintptr_t)image - nt->OptionalHeader.ImageBase;
    if (delta)
    {
        DWORD old;
        CHECK(VirtualProtect(g_data.start, g_data.size, PAGE_WRITECOPY, &old));
        auto end = image + reloc.VirtualAddress + reloc.Size;
        for (auto p = image + reloc.VirtualAddress; p < end; )
        {
            auto block = (IMAGE_BASE_RELOCATION*)p;
            CHECK(end - p >= sizeof(*block) && block->SizeOfBlock >= sizeof(*block) && block->SizeOfBlock <= end - p);
            p += block->SizeOfBlock;
            for (auto item = (WORD*)(block + 1); (uint8_t*)(item + 1) <= p; ++item)
            {
                if ((*item >> 12) != IMAGE_REL_BASED_DIR64) continue;
                auto location = (uintptr_t)image + block->VirtualAddress + (*item & 0xfff);
                if (g_data.Contains(location) && g_data.Contains(location + 7)) *(uintptr_t*)location += delta;
            }
        }
        CHECK(VirtualProtect(g_data.start, g_data.size, PAGE_READONLY, &old));
    }
    CHECK(FindGlobals());
    int32_t xDisp = 0;
    CHECK(ResolveHudAnchor(xDisp) && xDisp > 0);
    CHECK(ResolveBindings() && FindVariable("appSurfaceScale") && FindVariable("application_surface") && FindVariable("charSurface"));
    CHECK(FindGml("gml_Script_DrawInvCancelSelect") && FindVariable("appW"));
    CHECK(FindVariable("state") && FindVariable("S_NAME") && FindVariable("S_SETNEWCONTROL"));
    g_menuState = FindVariable("state");
    CHECK(ResolvePanelInput());
    CHECK(FindVariable("roomWid") && FindVariable("roomHei"));
    CHECK(FindGml("gml_Script_ScreenSurfDraw") && FindBuiltin("draw_surface_ext") && FindBuiltin("draw_surface_part_ext"));
    CHECK(FindBuiltin("draw_line_color"));
    CHECK(FindGml("gml_Object_Menus_Other_11") && FindBuiltin("keyboard_check_pressed"));
    CHECK(FindVariable("S_QUITTOTITLE") && FindVariable("S_REPLACE") && FindBuiltin("mouse_check_button_pressed"));
    CHECK(FindVariable("selectedSave"));
    void* create = nullptr;
    DimensionTarget width = ResolveWidth(create);
    if (width.error) fprintf(stderr, "Installed image: %s\n", width.error);
    CHECK(width.immediate && Number(width.immediate) == 480 && FindBufferLimit());
    CHECK(Found(rectangle) && Found(sprite) && Found(scaled));
    CHECK(FindGml("gml_Object_SCREEN_Other_4") && FindGml("gml_Script_EngageScreenMode") && FindBuiltin("room_goto"));
    g_vh = FindVariable("vh", true);
    DimensionTarget height = SelectDimension(create, true);
    if (height.error) fprintf(stderr, "Installed height: %s\n", height.error);
    CHECK(height.immediate && Number(height.immediate) == 270);
    printf("PASS installed vh ID RVA %tx, 270 immediate RVA %tx (read only)\n",
        (uint8_t*)g_vh - image, height.immediate - image);
    printf("PASS installed SCREEN Create RVA %tx, vw ID RVA %tx, 480 instruction RVA %tx, immediate RVA %tx (read only)\n",
        (uint8_t*)create - image, (uint8_t*)g_vw - image, width.immediate - image - 2, width.immediate - image);
    UnmapViewOfFile(image);
    CloseHandle(map);
    CloseHandle(file);
}

// Build a small YYC event with different addresses and frame slots from the game.
static void Bind(uint8_t* p, int* id, int slot)
{
    uint8_t code[] = { 0x48,0x8B,0x0D,0,0,0,0, 0x8B,0x15,0,0,0,0, 0x48,0x8B,1,
        0xFF,0x50,8, 0x48,0x89,0x85,0,0,0,0 };
    int globals = (int)((uint8_t*)g_globals - (p + 7));
    int variable = (int)((uint8_t*)id - (p + 13));
    memcpy(code + 3, &globals, 4);
    memcpy(code + 9, &variable, 4);
    memcpy(code + 22, &slot, 4);
    memcpy(p, code, sizeof(code));
}

static uint8_t* Store(uint8_t* p, int slot, double value)
{
    uint8_t code[] = { 0x48,0x8B,0x85,0,0,0,0, 0xC7,0x40,0x0C,0,0,0,0,
        0x48,0xB9,0,0,0,0,0,0,0,0, 0x48,0x89,8 };
    memcpy(code + 3, &slot, 4);
    memcpy(code + 16, &value, 8);
    memcpy(p, code, sizeof(code));
    return p + 16;
}

static void CheckSelection()
{
    auto page = (uint8_t*)VirtualAlloc(nullptr, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    CHECK(page);
    g_base = page;
    // One initialized section for the same FindTargets scan used in the game.
    ((IMAGE_DOS_HEADER*)page)->e_lfanew = 64;
    auto nt = (IMAGE_NT_HEADERS*)(page + 64);
    nt->FileHeader.NumberOfSections = 1;
    nt->FileHeader.SizeOfOptionalHeader = sizeof(nt->OptionalHeader);
    nt->OptionalHeader.SizeOfImage = 4096;
    auto section = IMAGE_FIRST_SECTION(nt);
    section->VirtualAddress = 1024;
    section->Misc.VirtualSize = 256;
    section->Characteristics = IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_READ | IMAGE_SCN_MEM_WRITE;
    auto code = page + 512;
    g_text = { code, 512 };
    g_data = { page + 1024, 256 };
    g_rdata = { page + 1536, 128 };
    auto entries = (RUNTIME_FUNCTION*)(page + 2048);
    g_functions = { (BYTE*)entries, 2 * sizeof(*entries) };
    entries[0] = { 512, 768, 0 };
    entries[1] = { 768, 1024, 0 };
    auto records = (uint64_t*)g_data.start;
    auto names = (char*)g_rdata.start;
    strcpy_s(names + 1, 32, "gml_Object_SCREEN_Create_0");
    strcpy_s(names + 40, 8, "vw");
    strcpy_s(names + 48, 8, "roomWid");
    records[0] = (uintptr_t)(names + 1);
    records[1] = (uintptr_t)code;
    records[2] = (uintptr_t)(names + 40);
    records[4] = (uintptr_t)(names + 48);
    g_globals = (void**)(records + 8);
    auto buffer = (RValue*)(records + 16);
    buffer[0].real = 1920;
    buffer[1].real = 1080;
    CHECK(FindBufferLimit() && g_bufferLimit == buffer);

    auto run = [&](const char* label, uint8_t* expected)
    {
        CHECK(g_bufferLimit == buffer && buffer[0].real == 1920);
        uint8_t before[512];
        memcpy(before, code, sizeof(before));
        void* create = nullptr;
        DimensionTarget result = ResolveWidth(create);
        CHECK(result.immediate == expected && !!result.error == !expected);
        g_createWidth = result.immediate;
        CHECK(SetCreateSize({ 640, 270 }) == !!expected);
        if (expected)
        {
            CHECK(Number(expected) == 640);
            CHECK(g_bufferLimit[0].real == 2560);
            CHECK(SetCreateSize(NativeSize));
        }
        CHECK(!memcmp(before, code, sizeof(before)));
        CHECK(g_bufferLimit[0].real == 1920);
        printf("PASS %s: %s, buffer %.0f\n", label, result.error ? result.error : "only vw changed to 640 and restored", g_bufferLimit[0].real);
    };

    memset(code, 0x90, 512);
    Bind(code, (int*)(records + 3), 128);
    Bind(code + 32, (int*)(records + 5), 160);
    Store(code + 128, 144, 270);
    Store(code + 288, 128, 480);
    auto first = Store(code + 96, 128, 480);
    Store(code + 160, 160, 480);
    run("vw first", first);

    // Bind vh directly and roomHei via RBX. Only the former may grow.
    strcpy_s(names + 60, 8, "vh");
    strcpy_s(names + 72, 8, "roomHei");
    records[10] = (uintptr_t)(names + 60);
    records[12] = (uintptr_t)(names + 72);
    g_vh = FindVariable("vh", true);
    Bind(code + 64, (int*)(records + 11), 144);
    Bind(code + 192, (int*)(records + 13), 176);
    memcpy(code + 211, "\x48\x89\xC3\x48\x89\x9D\xB0\0\0\0", 10);
    auto roomHeight = Store(code + 224, 176, 270);
    auto height = code + 128 + 16;
    auto tall = SizeFor(1920, 1200);
    CHECK(tall.width == 480 && tall.height == 300);
    CHECK(SizeFor(16, 10).height == 300 && SizeFor(1920, 1080).height == 270);
    CHECK(SizeFor(0, 1200).width == 480 && SizeFor(1920, 0).height == 270);
    g_createHeight = SelectDimension(code, true).immediate;
    CHECK(g_createHeight == height);
    CHECK(SetCreateSize(tall) && SetCreateSize(tall));
    CHECK(Number(first) == 480 && Number(height) == 300 && Number(roomHeight) == 270);
    CHECK(buffer[0].real == 1920 && buffer[1].real == 1200);
    *height ^= 1;
    CHECK(!SetCreateSize(tall) && *height == 1 && buffer[1].real == 1200);
    *height ^= 1;
    CHECK(SetCreateSize(SizeFor(3200, 600)));
    CHECK(Number(first) == 1440 && Number(height) == 270 && Number(roomHeight) == 270);
    CHECK(buffer[0].real == 5760 && buffer[1].real == 1080);
    CHECK(SetCreateSize(SizeFor(16, 9)));
    CHECK(Number(first) == 480 && Number(height) == 270 && buffer[0].real == 1920 && buffer[1].real == 1080);
    puts("PASS 16:10 480x300 and 1920x1200 buffer, 48:9 1440x270, restored 16:9, roomHei unchanged");

    *height ^= 1;
    CHECK(!SetCreateSize(tall) && *height == 1 && buffer[1].real == 1080);
    *height ^= 1;
    buffer[1].real = 1024;
    CHECK(!SetCreateSize(tall) && Number(height) == 270 && buffer[1].real == 1024);
    buffer[1].real = 1080;
    Store(code + 224, 144, 270);
    CHECK(!SelectDimension(code, true).immediate);
    Store(code + 224, 176, 270);
    code[213] = 0xC6; // Save the second getter in RSI instead of RBX.
    CHECK(!SelectDimension(code, true).immediate);
    code[213] = 0xC3;
    memset(code + 64, 0x90, 26);
    g_createHeight = SelectDimension(code, true).immediate;
    CHECK(!g_createHeight && !SetCreateSize(tall));
    CHECK(Number(first) == 480 && Number(height) == 270 && Number(roomHeight) == 270);
    CHECK(buffer[0].real == 1920 && buffer[1].real == 1080);
    memset(code + 192, 0x90, 64);
    puts("PASS changed, missing and duplicate height, invalid room binding, stale buffer. No tall writes.");
    auto extra = buffer + 2;
    memcpy(extra, buffer, 2 * sizeof(RValue));
    CHECK(!FindBufferLimit() && !g_bufferLimit && !SetCreateSize({ 640, 270 }));
    CHECK(Number(first) == 480 && extra[0].real == 1920 && buffer[0].real == 1920);
    memset(extra, 0, 2 * sizeof(RValue));
    buffer[0].real = 1900;
    CHECK(!FindBufferLimit() && !g_bufferLimit && !SetCreateSize({ 640, 270 }));
    CHECK(Number(first) == 480 && buffer[0].real == 1900);
    buffer[0].real = 1920;
    section->Misc.VirtualSize = 159;
    CHECK(!FindBufferLimit() && !g_bufferLimit);
    section->Misc.VirtualSize = 256;
    CHECK(FindBufferLimit() && g_bufferLimit == buffer);
    buffer[1].kind = 1;
    CHECK(!SetCreateSize({ 640, 270 }) && Number(first) == 480 && buffer[0].real == 1920);
    buffer[1].kind = KindReal;
    *first ^= 1;
    CHECK(!SetCreateSize({ 640, 270 }) && *first == 1 && buffer[0].real == 1920);
    *first ^= 1;
    DWORD saved;
    CHECK(VirtualProtect(page, 4096, PAGE_READONLY, &saved));
    CHECK(!SetCreateSize({ 640, 270 }) && Number(first) == 480 && buffer[0].real == 1920);
    CHECK(VirtualProtect(page, 4096, saved, &saved));
    puts("PASS duplicate, missing, truncated, altered and read-only buffer, changed vw immediate");
    Store(code + 96, 160, 480);
    auto last = Store(code + 160, 128, 480);
    run("roomWid first", last);
    code[96 + 10] = 1;
    run("wrong RValue kind", nullptr);
    code[96 + 10] = 0;
    records[4] = 0;
    run("unknown destination", nullptr);
    records[4] = (uintptr_t)(names + 48);
    records[6] = records[0];
    records[7] = records[1];
    run("duplicate event record", nullptr);
    records[6] = records[7] = 0;
    Store(code + 96, 128, 480);
    run("duplicate vw", nullptr);
    Store(code + 96, 160, 480);
    Bind(code + 64, (int*)(records + 5), 128);
    run("reassigned slot", nullptr);
    memset(code + 64, 0x90, 26);
    records[6] = records[2];
    run("duplicate vw record", nullptr);
    records[6] = 0;
    entries[1] = entries[0];
    run("ambiguous event range", nullptr);
    entries[1].BeginAddress += 16;
    run("overlapping event ranges", nullptr);
    entries[0].EndAddress = 512 + 160 + 25;
    entries[1] = { entries[0].EndAddress, 1024, 0 };
    run("store crosses event end", nullptr);
    entries[0].EndAddress = 768;
    entries[1] = { 768, 1024, 0 };
    code[18] = 16;
    run("different getter", nullptr);
    code[18] = 8;
    Bind(code + 64, (int*)(records + 5), 132);
    run("partial slot overwrite", nullptr);
    memset(code + 64, 0x90, 26);
    memcpy(code + 64, "\x48\x89\x84\x25\x80\0\0\0", 8);
    run("alternate frame slot addressing", nullptr);
    memset(code + 64, 0x90, 8);
    code[26] = 0xEB;
    code[27] = 26;
    run("branch bypassing getter", nullptr);
    code[26] = code[27] = 0x90;
    memset(code, 0x90, 26);
    run("missing binding", nullptr);
    Bind(code, (int*)(records + 3), 128);
    memset(code + 160, 0x90, 27);
    run("vw only outside event", nullptr);
    VirtualFree(page, 0, MEM_RELEASE);
}

static RValue displayWidth = { 640 }, viewWidth = { 640 }, roomWidth = { 480 };
static int displayId = 1, viewId = 2, roomWidthId = 3, modeId = 7;
static RValue modeValue = { 2 };
static int cameraCalls, portCalls, originalCalls;
static double cameraX, portX;
static RValue viewHeight = { 300 }, roomHeight = { 270 };
static int heightId = 4, roomHeightId = 5, mouseYId = 6;
static double cameraY, portY;
static int levelWidthId = 8, levelHeightId = 9;
static RValue levelWidth{ 1456 }, levelHeight{ 270 };

static RValue* ReadGlobal(void*, int id)
{
    if (id == modeId) return &modeValue;
    if (id == heightId) return &viewHeight;
    if (id == levelWidthId) return &levelWidth;
    if (id == levelHeightId) return &levelHeight;
    CHECK(id == displayId || id == viewId);
    return id == displayId ? &displayWidth : &viewWidth;
}

static bool ReadRoom(void*, int id, int index, RValue* out)
{
    if (id == roomHeightId) { *out = roomHeight; return true; }
    if (id == mouseYId) { *out = { 125 }; return true; }
    CHECK(id == roomWidthId && index == INT_MIN);
    *out = roomWidth;
    return true;
}

static RValue* RecordCamera(void*, void*, RValue* result, int argc, RValue** args)
{
    CHECK(argc == 3 && (args[0]->kind == 7 || args[0]->kind == 10));
    CHECK(args[1]->kind == KindReal && args[1]->real == 0 && args[2]->kind == KindReal);
    int property;
    memcpy(&property, &args[0]->real, sizeof(property));
    if (property == 1) { cameraY = args[2]->real; return result; }
    CHECK(property == 0);
    ++cameraCalls;
    cameraX = args[2]->real;
    return result;
}

static void RecordPort(RValue*, void*, void*, int argc, RValue* args)
{
    CHECK(argc == 2 && args[0].kind == KindReal && args[0].real == 0 && args[1].kind == KindReal);
    ++portCalls;
    portX = args[1].real;
}

static void SetCamera(double requested, double expected, unsigned kind = 7)
{
    RValue result = {}, property = {}, index = {}, x = { requested };
    property.kind = kind;
    RValue* args[] = { &property, &index, &x };
    cameraCalls = portCalls = originalCalls = 0;
    CHECK(CentredViewSet(nullptr, nullptr, &result, 3, args) == &result);
    CHECK(cameraCalls == 1 && cameraX == expected && !portCalls && !originalCalls);
    printf("PASS room %.0f setter %.0f -> %.0f\n", roomWidth.real, requested, cameraX);
}

static void EndStep(const char* label, double camera, double port)
{
    cameraCalls = portCalls = originalCalls = 0;
    cameraX = portX = NAN;
    ScreenEndStepHook(nullptr, nullptr);
    CHECK(originalCalls == 1);
    CHECK(std::isnan(camera) ? !cameraCalls : cameraCalls == 1 && cameraX == camera);
    CHECK(std::isnan(port) ? !portCalls : portCalls == 1 && portX == port);
    printf("PASS %s original %d, camera calls %d X %g, port calls %d X %g\n",
        label, originalCalls, cameraCalls, cameraX, portCalls, portX);
}

static void CheckSceneDrawing()
{
    g_assets.distortion = 10;
    g_assets.hallucination = 11;
    g_assets.portraits[0] = 12;
    g_surfaceScale = &modeId;
    modeValue.real = 1;
    g_viewHeight = &heightId;
    static int columns;
    g_drawLineColor = [](RValue*, void*, void*, int n, RValue* a)
    {
        CHECK(n == 6 && a[0].real == columns && a[2].real == columns);
        CHECK(a[4].real == columns && a[5].real == columns);
        CHECK(a[1].real == (columns < 480 ? 269 : -1) && a[3].real == g_expected.height);
        ++columns;
    };
    g_drawSpriteDirect = [](void*, int, float, float, float) {};
    static float left, sx, sy;
    g_drawSpriteExtDirect = [](void*, int, float, float x, float, float w, float h, float, int, float alpha)
    {
        CHECK(alpha == 0.5f);
        left = x;
        sx = w;
        sy = h;
    };
    for (auto size : { NativeSize, SizeFor(16, 10), SizeFor(48, 9) })
    {
        g_expected = size;
        viewWidth.real = size.width;
        viewHeight.real = size.height;
        columns = size.height == 270 ? 480 : 0;
        MenuSpriteHook(nullptr, 10, 0, 0, 0);
        CHECK(columns == size.width);
        MenuSpriteExtHook(nullptr, 11, 0, 76, 123, 1, 1, 0, 0, 0.5f);
        CHECK(left == 76 && sx == float(size.width / 480) && sy == float(size.height / 270));
        MenuSpriteExtHook(nullptr, 12, 0, 0, 0, 1, 1, 0, 0, 0.5f);
        CHECK(left == (size.height > 270 ? -12 : 0) && sx == sy && sy == float(size.height / 270));
    }
    g_expected = NativeSize;
    g_assets = {};
    puts("PASS movie backdrop, distortion lookup columns and shop portrait scale");
}

static void CheckRooms()
{
    decltype(&ReadGlobal) table[] = { nullptr, ReadGlobal };
    auto vtable = table;
    void* globals = &vtable;
    g_globals = &globals;
    g_vw = &displayId;
    g_viewWidth = &viewId;
    g_roomWidthId = &roomWidthId;
    g_readBuiltin = ReadRoom;
    g_viewSet = RecordCamera;
    static double portWidth = 640;
    g_portW = [](RValue* out, void*, void*, int argc, RValue* args)
    {
        CHECK(argc == 1 && args[0].real == 0);
        out->real = portWidth;
    };
    g_setXport = RecordPort;
    g_screenEndStep = [](void*, void*) { CHECK(!cameraCalls && !portCalls); ++originalCalls; };
#ifdef PROBE
    g_nextProbe = ULLONG_MAX;
#endif
    g_modeId = &modeId;
    g_applyMode = [](void*, void*, RValue* result, int, RValue**)
    {
        CHECK(modeValue.real == 1);
        return result;
    };
    RValue modeResult{};
    CHECK(WindowMode(nullptr, nullptr, &modeResult, 0, nullptr) == &modeResult);
    CHECK(modeValue.real == 2);
    modeValue.real = 1;
    WindowMode(nullptr, nullptr, &modeResult, 0, nullptr);
    CHECK(modeValue.real == 1);
    puts("PASS fullscreen routed to Window Max with the original selection preserved");
    SetCamera(0, -80);
    SetCamera(-160, -80, 10);
    auto menu = MenuLayout(1440, 270);
    CHECK(menu.toReference({ 480, 0 }).x == 0 && menu.toReference({ 960, 270 }).x == 480);
    CHECK(!menu.toReference({ 479, 135 }).valid());
    CHECK(MenuLayout(645, 270).pixels.x == 82);
    CHECK(MenuLayout(480, 300).toReference({ 0, 15 }).y == 0);
    CHECK(DifficultyHeight(200, 2) == 102 && DifficultyHeight(200, 3) == 151);
    CHECK(DifficultyHeight(200, 4) == 200 && DifficultyHeight(200, 1) == 200);
    CHECK(DifficultyHeight(201, 2) == 201 && DifficultyHeight(200, 5) == 200);
    CHECK(!OutsideRows(240, 134, 102, false) && OutsideRows(240, 135, 102, false));
    CHECK(!OutsideRows(240, 183, 151, false) && OutsideRows(240, 184, 151, false));
    CHECK(!OutsideRows(240, 233, 200, false) && OutsideRows(240, 234, 200, false));
    CHECK(!OutsideRows(128, 35, 200, false) && OutsideRows(127, 35, 200, false));
    CHECK(OutsideRows(352, 90, 200, false) && !OutsideRows(352, 90, 200, true));
    CHECK(OutsideRows(401, 90, 200, true) && OutsideRows(240, 34, 200, false));
    CHECK(OnLoadSelect(128, 236, 0) && OnLoadSelect(184, 254, 3) && OnLoadSelect(154, 245, 1));
    CHECK(!OnLoadSelect(127, 245, 1) && !OnLoadSelect(185, 245, 1) && !OnLoadSelect(240, 245, 1));
    CHECK(!OnLoadSelect(154, 235, 1) && !OnLoadSelect(154, 255, 1));
    CHECK(!OnLoadSelect(154, 245, -999999) && !OnLoadSelect(154, 245, 4) && !OnLoadSelect(154, 245, 1.5));
    EndStep("room 480", -80, NAN);
    roomWidth.real = 960;
    SetCamera(30, 30);
    EndStep("room 960", NAN, NAN);
    roomWidth.real = 480;
    EndStep("title return without an X setter", -80, NAN);
    roomWidth.real = 0;
    EndStep("empty room", NAN, NAN);
    viewWidth.real = 480;
    roomWidth.real = 540;
    SetCamera(20, 20);
    EndStep("horizontal zoom with full port", NAN, NAN);
    roomWidth.real = 960;
    portWidth = 480;
    EndStep("cutscene", NAN, 80);
    roomWidth.kind = 1;
    EndStep("invalid room", NAN, NAN);
    roomWidth.kind = KindReal;
    viewWidth.real = 640;
    portWidth = 640;
    EndStep("recovery", NAN, 0);
    EndStep("leave unmodified port alone", NAN, NAN);

    roomWidth.real = 1024;
    g_levelWidth = &levelWidthId;
    viewWidth.real = displayWidth.real = portWidth = 1440;
    SetCamera(16, 16);
    EndStep("town east edge", NAN, NAN);
    SetCamera(0, 0);
    levelWidth.real = 1376;
    SetCamera(-64, -32);
    EndStep("tutorial level bounds", -32, NAN);
    levelWidth.real = 600;
    SetCamera(0, -420);
    levelWidth.real = NAN;
    SetCamera(0, -208);
    g_levelWidth = nullptr;
    portWidth = 480;

    g_expected = SizeFor(16, 10);
    displayWidth.real = viewWidth.real = 480;
    g_viewHeight = &heightId;
    g_roomHeightId = &roomHeightId;
    static double portHeight = 300;
    g_getPortHeight = [](RValue* out, void*, void*, int argc, RValue* args)
    {
        CHECK(argc == 1 && args[0].real == 0);
        out->real = portHeight;
    };
    g_setYport = [](RValue*, void*, void*, int argc, RValue* args)
    {
        CHECK(argc == 2 && args[0].real == 0 && args[1].kind == KindReal);
        portY = args[1].real;
    };
    RValue result = {}, property = {}, index = {}, y = { -30 };
    property.kind = 7;
    int one = 1;
    memcpy(&property.real, &one, sizeof(one));
    RValue* args[] = { &property, &index, &y };
    CentredViewSet(nullptr, nullptr, &result, 3, args);
    CHECK(cameraY == -15 && y.real == -30);
    roomHeight.real = 768;
    g_levelHeight = &levelHeightId;
    CHECK(ShortRoomY(nullptr, 300) == -15);
    levelHeight.real = 272;
    CHECK(ShortRoomY(nullptr, 300) == -14);
    g_levelHeight = nullptr;
    roomHeight.real = 270;
    cameraY = NAN;
    portY = 0;
    EndStep("short room", NAN, NAN);
    CHECK(cameraY == -15 && portY == 0);
    roomHeight.real = 768;
    y.real = 2;
    CentredViewSet(nullptr, nullptr, &result, 3, args);
    CHECK(cameraY == 2);
    cameraY = NAN;
    viewHeight.real = 270;
    EndStep("zoom with full viewport", NAN, NAN);
    CHECK(std::isnan(cameraY) && portY == 0);
    portHeight = 270;
    EndStep("short viewport", NAN, NAN);
    CHECK(std::isnan(cameraY) && portY == 15);
    viewHeight.real = 300;
    portHeight = 300;
    EndStep("tall gameplay", NAN, NAN);
    CHECK(std::isnan(cameraY) && portY == 0);
    CHECK(MenuShiftY() == 0);
    g_menuYReady = true;
    CHECK(MenuShiftY() == 15);
    g_drawText = [](RValue*, void*, void*, int argc, RValue* args)
    {
        CHECK(argc == 3 && args[0].real == 478 && args[1].real == 268);
    };
    g_inMenus = 1;
    RValue stamp[] = { { 478 }, { 298 }, {} };
    MenuTextHook(&result, nullptr, nullptr, 3, stamp);
    CHECK(stamp[1].real == 298);
    g_inMenus = 0;
#ifndef PROBE
    g_mouseYId = &mouseYId;
    g_inMenus = 2;
    CHECK(MenuMouseRead(nullptr, mouseYId, 0, &result) && result.real == 110);
    g_inMenus = 0;
    CHECK(MenuMouseRead(nullptr, mouseYId, 0, &result) && result.real == 125);
    puts("PASS mouse Y inverse in menu only");
#endif
    g_expected = NativeSize;
    CHECK(MenuShiftY() == 0);
    puts("PASS camera Y -15 in 270-high room, native Y in gameplay, port Y 15 then 0");
    CheckSceneDrawing();
}

static void CheckMenuResize()
{
    using namespace NativeDisplay;
    decltype(&ReadGlobal) table[] = { nullptr, ReadGlobal };
    auto vtable = table;
    void* globals = &vtable;
    g_globals = &globals;
    g_vw = &displayId;
    g_vh = &heightId;
    g_surfaceScale = &modeId;
    g_viewWidth = &viewId;
    g_viewHeight = &heightId;
    static GameSize measured;
    g_guiW = [](RValue* out, void*, void*, int, RValue*) { out->real = measured.width; };
    g_guiH = [](RValue* out, void*, void*, int, RValue*) { out->real = measured.height; };
    g_portX = g_portY = [](RValue* out, void*, void*, int, RValue*) { out->real = 0; };
    g_portW = [](RValue* out, void*, void*, int, RValue*) { out->real = displayWidth.real; };
    g_getPortHeight = [](RValue* out, void*, void*, int, RValue*) { out->real = viewHeight.real; };

    // Observe the world translation in effect during Draw, including its reset.
    static Point translation, drawn;
    g_matrixBuild = [](RValue* out, void*, void*, int n, RValue* args)
    {
        CHECK(n == 9);
        static Point matrix;
        matrix = { args[0].real, args[1].real };
        out->pointer = &matrix;
    };
    g_matrixSet = [](RValue*, void*, void*, int n, RValue* args)
    {
        CHECK(n == 2 && args[0].real == 2 && args[1].pointer);
        translation = *static_cast<Point*>(args[1].pointer);
    };
    g_menusDraw = [](void*, void*) { drawn = { 10 + translation.x, 20 + translation.y }; };

    // Fixed camera. The game reads canvas coordinates, the report reads client pixels.
#ifdef PROBE
    // The probe looks up mouse_y on first read. CheckSelection freed its mock image.
    static uint8_t names[] = "\0mouse_y";
    static uint64_t variables[] = { uint64_t(names + 1), uint64_t(mouseYId) };
    g_rdata = { names, sizeof(names) };
    g_data = { (uint8_t*)variables, sizeof(variables) };
#endif
    static int mouseXId = 10;
    g_mouseXId = &mouseXId;
    g_mouseYId = &mouseYId;
    static Point game, local;
    g_readBuiltin = [](void*, int id, int, RValue* out)
    {
        CHECK(id == mouseXId || id == mouseYId);
        *out = { id == mouseXId ? game.x : game.y };
        return true;
    };
    static auto readMouse = []()
    {
        RValue x{}, y{};
        CHECK(MenuMouseRead(nullptr, mouseXId, 0, &x) && MenuMouseRead(nullptr, mouseYId, 0, &y));
        return Point{ x.real, y.real };
    };
    g_menusEndStep = [](void*, void*) { local = readMouse(); };
    auto click = [](Point sample)
    {
        game = sample;
        local = {};
        MenusEndStepHook(nullptr, nullptr);
        CHECK(g_menuInput && !g_inMenus);
        Point raw = readMouse();
        CHECK(raw.x == game.x && raw.y == game.y);
    };
    auto sampleFrame = [&](Rect client, double scale, GameSize gui, Point sample, POINT cursor, bool current)
    {
        g_expected = SizeFor(int(client.width), int(client.height));
        displayWidth.real = viewWidth.real = g_expected.width;
        viewHeight.real = g_expected.height;
        modeValue.real = scale;
        measured = gui;
        drawn = translation = {};
        MenusDrawHook(nullptr, nullptr);
        CHECK(drawn.x == sample.x && drawn.y == sample.y && translation.x == 0 && translation.y == 0);
        click(sample);
        CHECK(local.x == 10 && local.y == 20);
        Frame frame{};
        frame.client = client;
        bool sampled = false;
        MeasureLayout(frame, nullptr, nullptr, [&](POINT& point)
        {
            sampled = true;
            point = cursor;
            return true;
        });
        CHECK(sampled == current && frame.menu.valid() == current && frame.viewport.valid() == current);
        CHECK(frame.input.valid() == current && frame.inputReference.valid() == current);
        if (current)
        {
            CHECK(frame.input.x == cursor.x && frame.input.y == cursor.y);
            CHECK(frame.inputReference.x == local.x && frame.inputReference.y == local.y);
            Point pixel = frame.menu.toPixels(local);
            CHECK(pixel.x == cursor.x && pixel.y == cursor.y);
        }
        printf("PASS menu %gx%g scale %g GUI %gx%g draw (%g,%g) input (%g,%g) client (%ld,%ld) report %s\n",
            client.width, client.height, scale, gui.width, gui.height, drawn.x, drawn.y, local.x, local.y,
            cursor.x, cursor.y, current ? "matched" : "withheld");
    };

    g_menuYReady = true;
    const Rect wide{0,0,2560,1080}, tall{0,0,1920,1200};
    sampleFrame(wide, 1, {640,270}, {90,20}, {360,80}, true);
    sampleFrame(wide, 2, {1280,540}, {90,20}, {360,80}, true);
    click({79,20});
    CHECK(local.x == -1 && local.y == 20);
    puts("PASS menu outside X 79 -> -1, both axes unchanged outside End Step");
    sampleFrame(tall, 1, measured, {10,35}, {40,140}, false);
    sampleFrame(tall, 1, {1280,300}, {10,35}, {40,140}, false);
    sampleFrame(tall, 1, {480,540}, {10,35}, {40,140}, false);
    sampleFrame(tall, 1, {480,300}, {10,35}, {40,140}, true);
    click({10,14});
    CHECK(local.x == 10 && local.y == -1);
    g_menuYReady = false;
    click({10,35});
    CHECK(local.x == 10 && local.y == 35);
    puts("PASS menu outside Y 14 -> -1, disabled Y stays 35");
    g_globals = nullptr;
}

static void CheckPanels()
{
    auto tall = ApplicationSize(SizeFor(1920, 1200), 1);
    auto wideZoom = ApplicationSize(SizeFor(3200, 600), 2);
    CHECK(tall.width == 480 && tall.height == 300 && wideZoom.width == 2880 && wideZoom.height == 540);
    CHECK(!ApplicationSize(tall, 1.25).width && !ApplicationSize(tall, NAN).height);
    Panel panel{ "test" };
    const GameSize wide{ 1440,270 };
    CHECK(panel.Next(NativeSize, 16./9) == 0 && panel.Next({480,300}, 1.6) == 0);
    CHECK(panel.Next(wide, 48./9) == 1);
    panel.choice = 1;
    CHECK(panel.Next({630,270}, 21./9) == 0 && panel.Next(wide, 48./9) == 2);
    CHECK(panel.Margin(1, wide, 48./9) == 480 && panel.Margin(2, wide, 48./9) == 405);
    CHECK(panel.Margin(3, wide, 48./9) == 240 && panel.Margin(3, wide, 21./9) == 0);
    panel.choice = 2;
    CHECK(panel.Next({960,270}, 32./9) == 0 && panel.Next(wide, 48./9) == 3);
    panel.choice = 3;
    CHECK(panel.Next(wide, 48./9) == 0 && panel.Next(wide, 21./9) == 1);
    CHECK(panel.Next({480,300}, 1.6) == 0 && panel.choice == 3);

    char temp[MAX_PATH];
    CHECK(GetTempPathA(MAX_PATH, temp) && GetTempFileNameA(temp, "hld", 0, g_iniPath));
    for (Panel layout : { g_hud, g_ui })
    {
        layout.Read();
        CHECK(layout.choice == 1 && layout.Margin(layout.choice, wide, 48./9) == 480);
        CHECK(WritePrivateProfileStringA("01. Display", layout.key, "Auto", g_iniPath));
        layout.Read();
        CHECK(layout.choice == 0 && layout.Margin(layout.choice, {960,270}, 32./9) == 0);
        CHECK(layout.Margin(layout.choice, wide, 48./9) == 0);
    }
    CHECK(DeleteFileA(g_iniPath));
    g_iniPath[0] = 0;

    g_expected = wide;
    g_hud.inset = 480;
    g_ui.inset = 240;
    RValue left{ 12 }, right{ 1356 }, invalid{ 20 };
    invalid.kind = 1;
    AdjustHud(left, 1440);
    AdjustHud(right, 1440);
    AdjustHud(invalid, 1440);
    AdjustHud(left, NAN);
    CHECK(left.real == 492 && right.real == 876 && invalid.real == 20 && g_ui.inset == 240);
    g_hud.inset = g_ui.inset = 0;
    g_expected = NativeSize;

    bool used[256]{};
    CHECK(ChooseShortcut(used,'U','Y',VK_F6).key == 'U');
    used['U'] = true;
    CHECK(ChooseShortcut(used,'U','Y',VK_F6).key == 'Y');
    used[VK_LMENU] = true;
    CHECK(ChooseShortcut(used,'I','O',VK_F7).key == VK_F7);
    KeyInput keys;
    keys.Message(WM_SYSKEYDOWN, VK_MENU, 1 << 24);
    keys.Message(WM_SYSKEYDOWN, 'U', 0);
    CHECK(keys.presses['U'] == 0);
    keys.Message(WM_KILLFOCUS, 0, 0);
    keys.Message(WM_SYSKEYDOWN, VK_MENU, 0);
    keys.Message(WM_SYSKEYDOWN, 'U', 0);
    keys.Message(WM_SYSKEYDOWN, 'U', 1 << 30);
    CHECK(keys.presses['U'] == 1 && !keys.presses['I']);
    keys.Message(WM_KILLFOCUS, 0, 0);
    keys.Message(WM_KEYDOWN, 'I', 0);
    CHECK(!keys.presses['U'] && !keys.presses['I']);
    puts("PASS independent HUD/UI insets, mirrored gauges, resizing, remaps, modifiers, repeats and focus loss");
}

// An INI from 0.1.0 can still hold Skip Intro Logos=0. The logos are skipped
// anyway, even when the view cannot be widened.
static double g_loadedRoom;
static void CheckStartup()
{
    g_base = (uint8_t*)GetModuleHandleA(nullptr);
    Assets assets = g_assets;
    g_assets.logo = 4;
    g_assets.title = 5;
    g_go = [](RValue*, void*, void*, int, RValue* args) { g_loadedRoom = args->real; };
    g_screenCreate = [](void* self, void* other)
    {
        RValue result{}, logo{ 4 }, level{ 46 };
        StartupRoom(&result, self, other, 1, &logo);
        CHECK(g_loadedRoom == 5);
        StartupRoom(&result, self, other, 1, &level);
        CHECK(g_loadedRoom == 46);
    };
    char temp[MAX_PATH];
    CHECK(GetTempPathA(MAX_PATH, temp) && GetTempFileNameA(temp, "hld", 0, g_iniPath));
    CHECK(WritePrivateProfileStringA("02. General", "Skip Intro Logos", "0", g_iniPath));
    CHECK(WritePrivateProfileStringA("01. Display", "Aspect", "32:9", g_iniPath));
    double width = 480, height = 270;
    RValue limits[2] = { { 1920 }, { 1080 } };
    g_bufferLimit = limits;
    g_createHeight = (uint8_t*)&height;
    g_expected = NativeSize;
    for (bool wide : { true, false })
    {
        g_createWidth = wide ? (uint8_t*)&width : nullptr;
        g_loadedRoom = 0;
        ScreenCreateHook(nullptr, nullptr);
        CHECK(g_loadedRoom == 46 && width == 960 && limits[0].real == 3840);
    }
    RValue result{}, logo{ 4 };
    StartupRoom(&result, nullptr, nullptr, 1, &logo);
    CHECK(g_loadedRoom == 4);
    CHECK(DeleteFileA(g_iniPath));
    g_iniPath[0] = 0;
    g_assets = assets;
    puts("PASS startup logos skipped with an old off value and without the wide view, later rooms unchanged");
}

int wmain(int argc, wchar_t** argv)
{
    if (argc > 1 && *argv[1]) CheckInstalled(argv[1]);
    HANDLE worker = CreateThread(nullptr, 0, CheckWindowSelection, nullptr, 0, nullptr);
    CHECK(worker && WaitForSingleObject(worker, 10000) == WAIT_OBJECT_0);
    CloseHandle(worker);
    CheckPanels();
    CheckHudAnchor();
    CheckSelection();
    CheckRooms();
    CheckMenuResize();
    CheckStartup();
}
