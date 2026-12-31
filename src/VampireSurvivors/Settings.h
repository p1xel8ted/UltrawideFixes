#pragma once

static char g_iniPath[MAX_PATH];
static FILETIME g_iniTime;

static const char* const DisplaySection = "01. Display";
static const char* const GameplaySection = "02. Gameplay";

// The frame rate limit "Game" leaves the game's own slider in charge.
static const int GameLimit = 0;
static const int NoLimit = -1;

struct Settings
{
    float hudShape;     // 0 is Auto
    float uiShape;
    int frameRate;
    bool widePlay;
};
static Settings g_settings = { 16.0f / 9, 16.0f / 9, NoLimit, true };

static float ReadShape(const char* key)
{
    char text[32];
    float width = 0;
    float height = 0;
    GetPrivateProfileStringA(DisplaySection, key, "16:9", text, sizeof(text), g_iniPath);
    float shape = sscanf_s(text, "%f:%f", &width, &height) == 2 && width > 0 && height > 0 ? width / height : 0;
    if (shape == 0 && _stricmp(text, "Auto") != 0)
    {
        Log("Setting %s=%s is not a width:height ratio or Auto. Using 16:9.", key, text);
        return 16.0f / 9;
    }

    Log("Setting %s=%s", key, text);
    return shape;
}

static void ReadSettings()
{
    g_settings.hudShape = ReadShape("HUDAspect");
    g_settings.uiShape = ReadShape("UIAspect");

    char text[32];
    GetPrivateProfileStringA(DisplaySection, "FrameRateLimit", "Unlimited", text, sizeof(text), g_iniPath);
    int limit = atoi(text);
    g_settings.frameRate = _stricmp(text, "Game") == 0 ? GameLimit : limit > 0 ? limit : NoLimit;
    Log("Setting FrameRateLimit=%s", text);

    g_settings.widePlay = GetPrivateProfileIntA(GameplaySection, "ExpandSpawnZone", 1, g_iniPath) != 0;
    Log("Setting ExpandSpawnZone=%d", g_settings.widePlay ? 1 : 0);
}

// True when the file was saved since the last look.
static bool SettingsSaved()
{
    WIN32_FILE_ATTRIBUTE_DATA info;
    if (!GetFileAttributesExA(g_iniPath, GetFileExInfoStandard, &info) || CompareFileTime(&info.ftLastWriteTime, &g_iniTime) == 0) return false;
    g_iniTime = info.ftLastWriteTime;
    return true;
}
