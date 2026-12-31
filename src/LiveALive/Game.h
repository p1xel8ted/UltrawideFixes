#pragma once

static Target projection = { "camera projection", "48 8B C4 48 89 58 10 48 89 78 18 55 48 8D 68 D8 48 81 EC ? ? ? ? F6 41 30 01 49 8B F9 0F 29 78 D8 48 8B D9" };
static Target bounds = { "constrained bounds", "F3 0F 10 51 2C 48 8D 55 ? 49 8B C8 49 81 C1 90 00 00 00 E8 ? ? ? ? 8B 08 89 8F A0 00 00 00" };
static Target matrix = { "projection matrix", "44 0F 11 4F 50 0F 11 67 60 0F 11 5F 70 0F 11 AF 80 00 00 00" };
static Target mode = { "fullscreen setter", "39 91 98 00 00 00 74 ? 85 D2 74 ? 83 FA 01 74 ? C7 81 98 00 00 00 02 00 00 00 E9 ? ? ? ? C7 81 98 00 00 00 01 00 00 00" };
static Target scene = { "scene view caller", "84 C0 0F 84 ? ? ? ? 8B 8F A0 00 00 00 85 C9 0F 88 ? ? ? ? 8B 97 A4 00 00 00 85 D2 0F 88 ? ? ? ? 8B 87 A8 00 00 00" };
static Target logo = { "next startup logo", "83 81 D0 02 00 00 01 8B 81 D0 02 00 00 78 ? 3B 81 10 03 00 00 0F 8C ? ? ? ? C7 81 D0 02 00 00 00 00 00 00 E9 ? ? ? ?" };
static void (*finishLogos)(BYTE*);
static Target world = { "current world", "48 8B 05 ? ? ? ? 48 85 C0 74 ? 48 8B C8 E8 ? ? ? ? FF C8 83 F8 01 0F 96 C0 48 83 C4 20 5B C3" };
static Target pool = { "map name lookup", "4C 8D 05 ? ? ? ? EB ? 48 8D 0D ? ? ? ? E8 ? ? ? ? 4C 8B C0 C6 05 ? ? ? ? 01 48 8B 44 24 30 48 8B D3 48 C1 E8 20 8D 0C 00 49 03 4C F8 10 E8 ? ? ? ? 83 7E 04 00 74 ? 8B 53 08 48 89 6C 24 38" };
static Target events = { "UI events", "40 55 56 57 41 54 41 55 41 56 41 57 48 81 EC ? ? ? ? 48 8D 6C 24 30 48 89 9D ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C5 48 89 85 ? ? ? ? 8B 41 0C 45 33 F6 3B 05 ? ? ? ? 4D 8B F8 48 8B F2 4C 8B E1" };
static Target cameraManager = { "player camera manager", "48 83 EC 28 E8 ? ? ? ? 48 85 C0 74 0C 48 8B 80 B8 02 00 00 48 83 C4 28 C3 48 83 C4 28 C3" };
static Target viewTargets = { "current and pending view targets", "48 83 B9 A0 14 00 00 00 48 8B F9 74 ? 48 8B 91 20 02 00 00 48 81 C1 A0 14 00 00 E8 ? ? ? ? 48 8B 87 A0 14 00 00 48 85 C0 75 ? 48 8B 97 20 02 00 00 48 8D 8F 90 0E 00 00 E8 ? ? ? ? 48 8B 87 90 0E 00 00" };
static Target layer = { "player UI layout", "84 C0 0F 84 ? ? ? ? 49 8B 46 70 48 8D 54 24 50 0F 28 75 20 48 8B 88 E0 00 00 00 48 8B 01 FF 50 18" };
static Target rootWidget = { "widget tree root", "48 8B 81 D8 01 00 00 48 85 C0 74 05 48 8B 40 28 C3 C3" };
static Target content = { "panel content", "83 B9 10 01 00 00 00 7E ? 48 8B 81 08 01 00 00 48 8B 00 48 85 C0 74 ? 48 8B 40 30 C3 33 C0 C3" };
static Target setWidth = { "size box width", "48 83 EC 48 80 89 50 01 00 00 01 F3 0F 11 89 30 01 00 00 48 8B 89 20 01 00 00 48 85 C9 74 ? 33 C0 F3 0F 11 4C 24 20" };
static Target objects = { "live object lookup", "8B 40 0C 3B 05 ? ? ? ? 7D ? 99 0F B7 D2 03 C2 8B C8 0F B7 C0 2B C2 4C 63 C0 48 8B 05 ? ? ? ? C1 F9 10 48 63 C9 48 8B 14 C8 4B 8D 0C 40 4C 8D 04 CA EB ? 4C 8B C6 41 8B 40 08 0F BA E0 1E" };
static Target childAt = { "panel child by index", "85 D2 78 ? 3B 91 10 01 00 00 7D ? 48 8B 81 08 01 00 00 48 63 D2 48 8B 04 D0 48 85 C0 74 ? 48 8B 40 30 C3 33 C0 C3" };
static Target translate = { "widget translation", "48 89 91 90 00 00 00 E9 ? ? ? ? CC CC CC CC 89 91 24 01 00 00 44 89 81 28 01 00 00" };
static Target fieldMode = { "field camera mode", "88 91 48 02 00 00 84 D2 75 ? 33 C0 88 91 48 03 00 00 48 89 81 D4 02 00 00 C3" };
static Target followActor = { "field camera follow target", "48 83 EC 18 48 89 91 40 02 00 00 48 85 D2 74 ? 48 8B 82 30 01 00 00 48 85 C0 74 ? 0F 10 88 D0 01 00 00" };
static Target visibility = { "widget visibility", "48 89 5C 24 08 57 48 83 EC 30 48 8D 54 24 20 48 8B D9 E8 ? ? ? ? 48 8B 7C 24 20 48 85 FF 0F 84 ? ? ? ? 33 DB 39 9F C8 01 00 00 74 ? 48 8B 8F C0 01 00 00" };
static Target inViewport = { "widget in viewport", "48 83 B9 38 02 00 00 00 74 ? 48 8B 81 40 02 00 00 48 85 C0 74 ? 83 78 08 00 7E ? B0 01 C3 32 C0 C3" };
// The renderer checks r.DepthOfFieldQuality, the view's show flag and lens settings.
static Target depthOfField = { "depth of field pass",
    "48 89 5C 24 08 57 48 83 EC 20 65 48 8B 04 25 58 00 00 00 48 8B D9 "
    "8B 15 ? ? ? ? B9 ? ? ? ? 48 8B 14 D0 8B 04 11 39 05 ? ? ? ? 7F ? "
    "48 8B 05 ? ? ? ? 48 8B CB 8B 78 04 E8 ? ? ? ? 8B C8 E8 ? ? ? ? 84 C0 74 ? "
    "48 8B 03 F7 40 28 00 40 00 00 74 ? 85 FF 7E ? 0F 57 C0 0F 2F 83 ? ? ? ? 73 ? 0F 2F 83 ? ? ? ? 73 ? B0 01" };
static Target setPivot = { "widget pivot", "40 53 48 83 EC 50 48 89 54 24 60 48 89 91 AC 00 00 00" };
static Target setClipping = { "widget clipping", "48 89 5C 24 08 57 48 83 EC 30 0F B6 FA 88 91 C2 00 00 00" };
#include "Controls.h"
#include "PostProcessing.h"
static const std::initializer_list<Target*> Targets = { &projection, &bounds, &matrix, &mode, &scene, &logo, &world, &pool, &events, &cameraManager, &viewTargets, &layer, &rootWidget, &content, &setWidth, &objects, &childAt, &translate, &fieldMode, &followActor, &visibility, &inViewport, &setPivot, &setClipping, &depthOfField, &PostProcessing::finish, &PostProcessing::player };
static bool (*useDepthOfField)(const void*);
static bool ShouldUseDepthOfField(const void* view)
{
    return !disableDepthOfField.load() && useDepthOfField(view);
}
static BYTE* currentWorld;
static BYTE* names;
static void (*processEvent)(BYTE*, BYTE*, void*);
static thread_local bool watchingTitle, titleVisible, selection = true, skyWide;
static thread_local ULONGLONG worldStart;

template<size_t N>
static bool Named(const BYTE* obj, const char (&text)[N])
{
    // ProcessEvent supplies live UObjects. Compare only the ASCII part of their FNames.
    if (!obj) return false;
    const unsigned id = *reinterpret_cast<const unsigned*>(obj + 0x18);
    if ((id >> 16) >= 8192) return false;
    const BYTE* block = *reinterpret_cast<BYTE**>(names + 16 + (id >> 16) * 8);
    if (!block) return false;
    const BYTE* entry = block + 2 * (id & 65535);
    const unsigned header = *reinterpret_cast<const unsigned short*>(entry);
    return !(header & 1) && (header >> 6) == N - 1 && !memcmp(entry + 2, text, N - 1);
}
static bool NameStarts(const BYTE* obj, const char* text)
{
    if (!obj) return false;
    const unsigned id = *reinterpret_cast<const unsigned*>(obj + 0x18);
    if ((id >> 16) >= 8192) return false;
    const BYTE* block = *reinterpret_cast<BYTE**>(names + 16 + (id >> 16) * 8);
    if (!block) return false;
    const BYTE* entry = block + 2 * (id & 65535);
    const unsigned header = *reinterpret_cast<const unsigned short*>(entry);
    const size_t length = strlen(text);
    return !(header & 1) && (header >> 6) >= length && !memcmp(entry + 2, text, length);
}
static BYTE*** chunks;
static int* objectCount;
static thread_local int battleIndex = -1, fieldIndex = -1;
static thread_local int tutorialIndex = -1, fighterIndex = -1;
static thread_local bool tutorial, opponents;
static thread_local int jukeboxIndex = -1, importIndex = -1, loadingIndex = -1;
static thread_local int systemLoadingIndex = -1, savingIndex = -1, migratingIndex = -1, loadScreenIndex = -1;
static thread_local int fadeIndex = -1, skipFadeIndex = -1, yesNoIndex = -1, confirmIndex = -1, cardIndex = -1;
static thread_local int nameIndex = -1, normalIndex = -1, shoutIndex = -1, thinkIndex = -1;
// Prehistory, the Near Future and the Distant Future have their own bubbles.
static thread_local int genshiNormalIndex = -1, genshiShoutIndex = -1, genshiThinkIndex = -1;
static thread_local int miraiShoutIndex = -1, miraiThinkIndex = -1, sfIndex = -1, choiceIndex = -1;
static thread_local int movieIndex = -1, armageddonIndex = -1, bestEndIndex = -1, burikiIndex = -1;
static thread_local int creditsIndex = -1;
static thread_local int encounterIndex = -1, circleIndex = -1;
// The interface is held at 16:9 for a speech bubble or name entry.
static thread_local bool fittedUI;

static bool FollowingPlayer(BYTE* actor)
{
    // Story shots also use this camera. Check SetCameraMode and SetFollowActor
    // before reading either field and require the player's live follow target.
    if (!Found(fieldMode) || !Found(followActor) || !Named(actor, "BP_FieldCamera_C") ||
        !Named(*reinterpret_cast<BYTE**>(actor + 16), "BP_FieldCamera_C") || actor[0x248] != 0)
        return false;
    BYTE* player = *reinterpret_cast<BYTE**>(actor + 0x240);
    if (!player) return false;
    const BYTE* type = *reinterpret_cast<BYTE**>(player + 16);
    return Named(type, "BP_FieldPlayer_C") || Named(type, "BP_FieldPlayer_Bakuma_C") ||
        Named(type, "BP_FieldPlayer_Last_C");
}

// Resolve again on the game thread. Unreal can destroy and replace a screen between layouts.
template<size_t N, size_t M>
static BYTE* LivePanel(int index, const char (&expected)[N], const char (&type)[M])
{
    if (!chunks || !*chunks || !objectCount || index < 0 || index >= *objectCount || index >= 0x1000000) return nullptr;
    BYTE* chunk = (*chunks)[index >> 16];
    if (!chunk) return nullptr;
    BYTE* item = chunk + (index & 65535) * 24;
    if (*reinterpret_cast<unsigned*>(item + 8) & 0x60000000) return nullptr;
    BYTE* obj = *reinterpret_cast<BYTE**>(item);
    if (!obj || *reinterpret_cast<int*>(obj + 12) != index ||
        (*reinterpret_cast<unsigned*>(obj + 8) & 0x18010) || !Named(obj, expected) ||
        !Named(*reinterpret_cast<BYTE**>(obj + 16), type)) return nullptr;
    return obj;
}
template<size_t N>
static BYTE* LivePanel(int index, const char (&expected)[N])
{
    return LivePanel(index, expected, expected);
}
static bool Visible(BYTE* panel)
{
    if (!panel || !Found(visibility)) return false;
    const BYTE state = reinterpret_cast<BYTE(*)(BYTE*)>(visibility.at)(panel);
    return state == 0 || state == 3 || state == 4;
}

// Some widgets stay marked visible after the game takes them off the screen.
static bool OnScreen(BYTE* panel)
{
    return panel && Found(inViewport) &&
        reinterpret_cast<bool(*)(BYTE*)>(inViewport.at)(panel) && Visible(panel);
}

static void Layout(BYTE* obj, int width, const char* label)
{
    if (!obj || !Found(rootWidget) || !Found(content) || !Found(setWidth)) return;
    auto root = reinterpret_cast<BYTE*(*)(BYTE*)>(rootWidget.at)(obj);
    if (!root || !Named(*reinterpret_cast<BYTE**>(root + 16), "ScaleBox")) return;
    auto box = reinterpret_cast<BYTE*(*)(BYTE*)>(content.at)(root);
    if (!box || !Named(*reinterpret_cast<BYTE**>(box + 16), "SizeBox")) return;
    const float current = *reinterpret_cast<float*>(box + 0x130);
    if (current == width || !(current > 0 && current <= 5760) ||
        *reinterpret_cast<float*>(box + 0x134) != 1080 || (box[0x150] & 3) != 3) return;
    reinterpret_cast<void(*)(BYTE*,float)>(setWidth.at)(box, float(width));
    Log("%s %.0f to %d, read back %.0f",label,current,width,*reinterpret_cast<float*>(box + 0x130));
}
// Keep the lighting, fade and blur full-width. Only the two edge guides move.
struct Translation { float x, y; };
static void MoveGuides(BYTE* panel, float inset, int depth = 0)
{
    if (!panel || !Named(*reinterpret_cast<BYTE**>(panel + 16), "CanvasPanel")) return;
    auto getChild = reinterpret_cast<BYTE*(*)(BYTE*, int)>(childAt.at);
    for (int i = 0; i < 64; ++i)
    {
        BYTE* child = getChild(panel, i);
        if (!child) break;
        BYTE* type = *reinterpret_cast<BYTE**>(child + 16);
        if (!depth && Named(type, "CanvasPanel"))
        {
            MoveGuides(child, inset, 1);
            continue;
        }
        const bool left = Named(child, "NaviGuide") && Named(type, "WB_Menu_NavigationGuide_C");
        const bool right = (Named(child, "InputGuide") || Named(child, "WB_OperationGuideList")) &&
            Named(type, "WB_OperationGuideList_C");
        if (!left && !right) continue;
        const auto& current = *reinterpret_cast<const Translation*>(child + 0x90);
        const float x = left ? inset : -inset;
        if (current.x == x || current.y != 0 || !(fabsf(current.x) <= 1920)) continue;
        reinterpret_cast<void(*)(BYTE*, Translation)>(translate.at)(child, { x, 0 });
        // The opening animation can rewrite both translations every frame.
        static thread_local float last[2]{};
        if (last[left] != current.x)
        {
            Log("%s prompt offset %.1f, read back %.1f.", left ? "Left" : "Right", x, current.x);
            last[left] = current.x;
        }
    }
}

// The game places the Speak prompt and enemy alerts from the left edge of its 1920 wide view.
// Shift their canvases to where that view starts inside the wider HUD.
static void MoveFieldIcons(BYTE* field, int width)
{
    if (!field || !Found(translate)) return;
    const float x = (width - 1920) * .5f;
    for (int offset : { 0x270, 0x278 })
    {
        BYTE* icons = *reinterpret_cast<BYTE**>(field + offset);
        if (!icons || !Named(*reinterpret_cast<BYTE**>(icons + 16), "CanvasPanel") ||
            (!Named(icons, "EnemyIcon") && !Named(icons, "InteractionIcon"))) continue;
        const auto& current = *reinterpret_cast<const Translation*>(icons + 0x90);
        if (current.x == x || current.y != 0) continue;
        const float before = current.x;
        reinterpret_cast<void(*)(BYTE*, Translation)>(translate.at)(icons, { x, 0 });
        Log("%s offset %.0f to %.0f, read back %.0f.", offset == 0x270 ? "Enemy alert" : "Field prompt", before, x, current.x);
    }
}

#include "Arena.h"
#include "Console.h"
#include "Backdrops.h"

static void Event(BYTE* obj, BYTE* fn, void* args)
{
    bool redraw = false;
    if (Named(obj, "WB_BattleMain_C")) { battleIndex = *reinterpret_cast<int*>(obj + 12); }
    else if (Named(obj, "WB_FieldMainWidget_C")) { fieldIndex = *reinterpret_cast<int*>(obj + 12); }
    else if (Named(obj, "WB_Menu_Root_C")) pauseIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_Save_Root_C")) saveIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_Title_OptionMenu_C")) titleSettingsIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_Load_Root_C")) loadIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_EventMovie_C")) movieIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_HarmagedonMovie_C")) armageddonIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_BestEndMovie_C")) bestEndIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_GoGoBurikiMovie_C")) burikiIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_RICCredit_Root_C")) creditsIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_Encount_C")) encounterIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_CircleWipe_C"))
    {
        circleIndex = *reinterpret_cast<int*>(obj + 12);
        if (Named(fn, "Tick")) redraw = FitCircle(obj);
    }
    else if (Named(obj, "WB_Fade_C")) fadeIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_EventSkipFade_C")) skipFadeIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_YesNoDialogMenu_C")) yesNoIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_ConfirmDialogMenu_C")) confirmIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_ScenarioTitle_C")) cardIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_SoundRoom_Root_C")) jukeboxIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_TrialData_Root_C")) importIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_LoadingDialogMenu_C")) loadingIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_SystemLoadingDialogMenu_C")) systemLoadingIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_SavingDialogMenu_C")) savingIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_MigratingDialogMenu_C")) migratingIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_Loading_C")) loadScreenIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "BP_ScenarioSelect_3DBackground")) skyIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_Scenario_Select_C")) selectIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_Scenario_LastTop_C")) heroIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_ScenarioSelect_OptionMenu_C")) selectSettingsIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_EnterName_PC_C")) nameIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_SpeechBubble_Normal_C")) normalIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_SpeechBubble_Shout_C")) shoutIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_SpeechBubble_Think_C")) thinkIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_SpeechBubble_Normal_Genshi_C")) genshiNormalIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_SpeechBubble_Shout_Genshi_C")) genshiShoutIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_SpeechBubble_Think_Genshi_C")) genshiThinkIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_SpeechBubble_Shout_Mirai_C")) miraiShoutIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_SpeechBubble_Think_Mirai_C")) miraiThinkIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_SpeechBubble_SF_C")) sfIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(obj, "WB_ChoiceWindow_C")) choiceIndex = *reinterpret_cast<int*>(obj + 12);
    else if (Named(fn, "OnOpeningWindow") || Named(fn, "OnClosingWindow"))
    {
        bool open = Named(fn, "OnOpeningWindow");
        if (open && finishLogos && Named(obj, "WB_StartUp_C") &&
            Named(*reinterpret_cast<BYTE**>(obj + 16), "WB_StartUp_C"))
        {
            // WB_StartUp owns the logo widget. Finish before opening starts the first fade.
            BYTE* child = nullptr;
            int index = -1;
            HANDLE self = GetCurrentProcess();
            if (ReadProcessMemory(self, obj + 0x2f8, &child, sizeof(child), nullptr) && child &&
                ReadProcessMemory(self, child + 12, &index, sizeof(index), nullptr) &&
                LivePanel(index, "SplushLogo", "WB_SplushLogo_C") == child)
            {
                Log("Skipping startup logos before the first fade.");
                finishLogos(child);
                return;
            }
            Log("Startup logo widget unavailable. Keeping the normal opening.");
        }
        if (Named(obj, "WB_TutorialWindow_C"))
        {
            tutorial = open;
            tutorialIndex = *reinterpret_cast<int*>(obj + 12);
        }
        if (Named(obj, "WB_Gendai_CharacterSelectMain_C"))
        {
            opponents = open;
            fighterIndex = *reinterpret_cast<int*>(obj + 12);
        }
    }
    if (watchingTitle && Named(obj, "WB_Title_C"))
    {
        titleIndex = *reinterpret_cast<int*>(obj + 12);
        if (Named(fn, "OnAnimationFinished_FadeIn"))
        {
            titleVisible = true;
            Log("Title reveal finished. Expanding the background.");
        }
        else if (Named(fn, "OnClosingWindow") || Named(fn, "OnOpeningWindow"))
        {
            titleVisible = false;
            Log("Title transition. Keeping the camera inside the animation.");
        }
    }
    const bool loading = Named(obj, "WB_Loading_C");
    // The scene was already told that this circle finished, so hide its listeners from the repeated step.
    int* listeners = redraw ? reinterpret_cast<int*>(obj + 0x290) : nullptr;
    const int waiting = listeners ? *listeners : 0;
    if (listeners) *listeners = 0;
    processEvent(obj, fn, args);
    if (listeners) *listeners = waiting;
    // Some loading screens open while no scene is drawn, which is when menus are normally widened.
    if (loading) SpreadMenus(lastSide, lastRise);
    // These appear after the frame's layout. Waiting for the next one shows a 16:9 black box first.
    if (fittedUI && (Named(obj, "WB_EventSkipFade_C") || Named(obj, "WB_Fade_C")) && OnScreen(obj)) OpenLayer(true);
}

// Chapter selection shows the edges of its set on wide screens unless its sky was widened too.
static bool KeepBounds(bool wider)
{
    uintptr_t object{};
    unsigned id{};
    HANDLE process = GetCurrentProcess();
    if (!ReadProcessMemory(process, currentWorld, &object, sizeof(object), nullptr) || !object ||
        !ReadProcessMemory(process, (void*)(object + 0x18), &id, sizeof(id), nullptr)) return true;
    static thread_local unsigned previous = UINT_MAX;
    if (id != previous)
    {
        const BYTE* level = reinterpret_cast<const BYTE*>(object);
        selection = Named(level, "ChapterSelect_P");
        watchingTitle = Named(level, "Title_P");
        titleVisible = false;
        previous = id;
        worldStart = GetTickCount64();
        Log("World changed. Chapter selection framing %s.", selection ? "on" : "off");
    }
    return (wider && selection && !skyWide) || (watchingTitle && !titleVisible);
}

static void (*setMode)(void*, BYTE);
static void SetMode(void* settings, BYTE request)
{
    Log("Window mode %u requested, applying %u.", request, request ? request : 1);
    setMode(settings, request ? request : 1);
}

struct ProjectionData
{
    BYTE originAndRotation[0x50];
    float m[16];
    RECT full, fitted;
};
static_assert(offsetof(ProjectionData, full) == 0x90 && offsetof(ProjectionData, fitted) == 0xa0);

static void (*calculate)(BYTE*, BYTE, void*, ProjectionData*);
static void Calculate(BYTE* view, BYTE axis, void* viewport, ProjectionData* data)
{
    calculate(view, axis, viewport, data);
    void* caller{};
    if (CaptureStackBackTrace(2, 1, &caller, nullptr) != 1) return;
    const RECT full = data->full, fit = data->fitted;
    if (full.left || full.top || full.right <= 0 || full.bottom <= 0 ||
        full.right > 65536 || full.bottom > 65536 || fit.left < 0 || fit.top < 0 ||
        fit.right > full.right || fit.bottom > full.bottom || fit.right <= fit.left || fit.bottom <= fit.top) return;
    const int w = fit.right - fit.left, h = fit.bottom - fit.top;
    float* m = data->m;
    const float aspect = float(w) / h;
    // How far the screen reaches past a 1920x1080 page. Rounding at 16:9 can leave a fraction of a pixel.
    const float shape = float(full.right) / full.bottom;
    float side = max(0.f, (1080 * shape - 1920) * .5f), rise = max(0.f, (1920 / shape - 1080) * .5f);
    if (side < 1) side = 0;
    if (rise < 1) rise = 0;
    const bool constrained = (view[0x30] & 1) != 0;
    if (!constrained) return;
    static thread_local bool battle, picker, menu, field, movie;
    if (caller == scene.at || (Found(layer) && caller == layer.at))
    {
        // Chapter videos fill their parent.
        // The credits alternate between clips and a small live set in the same frame.
        bool playing = OnScreen(LivePanel(creditsIndex, "WB_RICCredit_Root_C")) ||
            OnScreen(LivePanel(movieIndex, "WB_EventMovie_C")) ||
            OnScreen(LivePanel(armageddonIndex, "WB_HarmagedonMovie_C")) ||
            OnScreen(LivePanel(bestEndIndex, "WB_BestEndMovie_C")) ||
            OnScreen(LivePanel(burikiIndex, "WB_GoGoBurikiMovie_C"));
        if (movie != playing)
        {
            movie = playing;
            Log("Chapter movie framing %s.", movie ? "on" : "off");
        }
    }
    if (caller == scene.at)
    {
        Console::Ensure();
        available = min(5760, max(1920, int(1080.f * full.right / full.bottom + .5f)));
        BYTE* context = *reinterpret_cast<BYTE**>(currentWorld);
        BYTE* manager = context && Found(cameraManager) && Found(viewTargets) ?
            reinterpret_cast<BYTE*(*)(BYTE*,int)>(cameraManager.at)(context, 0) : nullptr;
        BYTE* actor = manager ? *reinterpret_cast<BYTE**>(manager + 0xe90) : nullptr;
        bool stable = manager && !*reinterpret_cast<BYTE**>(manager + 0x14a0);
        bool active = stable && Named(actor,"BP_BattleMainCamera");
        if (context && NameStarts(context, "InGame")) Arena::Extend(context);
        bool selecting = Named(actor,"CharacterSelect_MainCamera");
        bool main = Named(actor,"BP_MainMenuCamera");
        if (main) SpreadPlane(actor, side, rise);
        skyWide = selection && WidenSky(side, rise);
        bool roaming = stable && FollowingPlayer(actor);
        // Name entry is preloaded even on a direct load. Bubbles use coordinates
        // relative to the original camera rectangle while they are on screen.
        bool fixed = Visible(LivePanel(nameIndex, "WB_EnterName_PC_C")) ||
            Visible(LivePanel(normalIndex, "WB_SpeechBubble_Normal_C")) ||
            Visible(LivePanel(shoutIndex, "WB_SpeechBubble_Shout_C")) ||
            Visible(LivePanel(thinkIndex, "WB_SpeechBubble_Think_C")) ||
            OnScreen(LivePanel(genshiNormalIndex, "WB_SpeechBubble_Normal_Genshi_C")) ||
            OnScreen(LivePanel(genshiShoutIndex, "WB_SpeechBubble_Shout_Genshi_C")) ||
            OnScreen(LivePanel(genshiThinkIndex, "WB_SpeechBubble_Think_Genshi_C")) ||
            Visible(LivePanel(miraiShoutIndex, "WB_SpeechBubble_Shout_Mirai_C")) ||
            Visible(LivePanel(miraiThinkIndex, "WB_SpeechBubble_Think_Mirai_C")) ||
            Visible(LivePanel(sfIndex, "WB_SpeechBubble_SF_C")) ||
            OnScreen(LivePanel(choiceIndex, "WB_ChoiceWindow_C"));
        if (fixed != fittedUI)
        {
            fittedUI = fixed;
            Log("Name or dialogue framing %s.", fixed ? "on" : "off");
        }
        if (battle != active || picker != selecting || menu != main || field != roaming)
        {
            Log("Battle %d, fighter select %d, main menu %d, field %d.",active,selecting,main,roaming);
            battle = active;
            picker = selecting;
            menu = main;
            field = roaming;
        }
        static bool started;
        if (!started && GetActiveWindow())
        {
            started = true;
            HHOOK focus = SetWindowsHookExW(WH_CALLWNDPROC, FocusChanged, nullptr, GetCurrentThreadId());
            if (!focus || !SetWindowsHookExW(WH_GETMESSAGE, Controls, nullptr, GetCurrentThreadId()))
            {
                Log("Shortcuts unavailable. Windows error %lu.", GetLastError());
                if (focus) UnhookWindowsHookEx(focus);
            }
            else { Log("Ctrl+U HUD, Ctrl+I prompts, Ctrl+O depth of field, Ctrl+Plus/Minus/0 gameplay FOV."); }
        }
        settings.Read();
    }
    // Use the same projection for world-space markers and the rendered scene.
    const int fov = (battle || field) && !tutorial && !fittedUI && !movie ? settings.fov : 100;
    if (fov != 100 && m[11] == 1 && m[15] == 0 && m[0] > 0 && m[5] > 0)
    {
        constexpr float maxHalfAngle = 1.52716f; // Keep the perspective below 175 degrees.
        const float adjusted = 1.f / tanf(min(maxHalfAngle, atanf(1.f / m[5]) * fov / 100.f));
        m[0] *= adjusted / m[5];
        m[5] = adjusted;
    }
    // The name entry parchment is anchored at the top left of a fixed 1920x1080 canvas.
    if (Found(layer) && caller == layer.at && (!watchingTitle || titleVisible) && !selection && !fittedUI && !movie)
    {
        data->fitted = full;
        if (Found(rootWidget) && Found(childAt) && Found(translate))
        {
            auto root = reinterpret_cast<BYTE*(*)(BYTE*)>(rootWidget.at);
            const float inset = (available - Settings::Width(settings.ui, available)) * .5f;
            if (auto obj = LivePanel(fighterIndex, "WB_Gendai_CharacterSelectMain_C"))
                MoveGuides(root(obj), opponents ? inset : 0);
            if (auto obj = LivePanel(tutorialIndex, "WB_TutorialWindow_C"))
                MoveGuides(root(obj), tutorial ? inset : 0);
        }
        int width = Settings::Width(settings.hud, available);
        Layout(LivePanel(battleIndex, "WB_BattleMain_C"), width, "Battle");
        BYTE* fieldPanel = LivePanel(fieldIndex, "WB_FieldMainWidget_C");
        Layout(fieldPanel, width, "Field");
        MoveFieldIcons(fieldPanel, width);
    }
    // Wipes and fades cover the whole screen, whatever the HUD width.
    if (Found(layer) && caller == layer.at)
    {
        wipeScale = 1 + max(side / 960, rise / 540);
        CoverScreen(LivePanel(encounterIndex, "WB_Encount_C"), 0x290, 0xa8, side, rise, "Battle wipe");
        CoverScreen(LivePanel(circleIndex, "WB_CircleWipe_C"), 0x280, 0xe8, side, rise, "Circle wipe");
        BYTE* circle = LivePanel(circleIndex, "WB_CircleWipe_C");
        // A new scene starts behind a loading screen or a fade.
        const bool covering = skyWide || GetTickCount64() - worldStart < 3000 || OnScreen(LivePanel(encounterIndex, "WB_Encount_C")) ||
            OnScreen(LivePanel(nameIndex, "WB_EnterName_PC_C")) || OnScreen(LivePanel(fadeIndex, "WB_Fade_C")) ||
            OnScreen(LivePanel(skipFadeIndex, "WB_EventSkipFade_C")) || OnScreen(LivePanel(loadScreenIndex, "WB_Loading_C")) || (OnScreen(circle) &&
            (circle[0x298] || *reinterpret_cast<float*>(circle + 0x2a8) < 1));
        if (!covering || !EqualRect(&data->fitted, &full)) OpenLayer(covering);
        SpreadMenus(side, rise);
        const bool centred = watchingTitle && titleVisible && !fittedUI && !movie;
        CentreTitle(centred ? side : 0, centred ? rise : 0);
    }
    if (caller != scene.at) return;
    // Extend the short dimension of a centred 16:9 camera. Leave deliberate crops alone.
    if (!movie && (w == full.right || h == full.bottom) && !KeepBounds(w < full.right) &&
        abs(w * 9 - h * 16) <= 32 && abs(fit.left + fit.right - full.right) <= 1 &&
        abs(fit.top + fit.bottom - full.bottom) <= 1 && m[11] == 1 && m[15] == 0 &&
        m[0] > 0 && m[5] > 0 && fabsf(m[5] / m[0] - aspect) <= 2.f / h)
    {
        const float sx = float(w) / full.right, sy = float(h) / full.bottom;
        m[0] *= sx;
        m[8] *= sx;
        m[5] *= sy;
        m[9] *= sy;
        data->fitted = full;
    }
    static thread_local NativeDisplay::Diagnostics display;
    NativeDisplay::Frame frame{};
    const RECT out = data->fitted;
    frame.viewport = { double(out.left), double(out.top), double(out.right - out.left), double(out.bottom - out.top) };
    frame.render = { 0, 0, double(full.right), double(full.bottom) };
    RECT client{};
    HWND window = GetActiveWindow();
    static thread_local NativeDisplay::WindowMonitor monitor;
    monitor.report(window, Log);
    if (window && !IsIconic(window) && GetClientRect(window, &client))
    {
        frame.client = { 0, 0, double(client.right), double(client.bottom) };
    }
    static thread_local RECT lastInput{}, lastOutput{};
    static thread_local int lastFov;
    if (lastFov != fov || !EqualRect(&lastInput, &fit) || !EqualRect(&lastOutput, &out))
    {
        Log("Camera %dx%d axis=%u, output %.0fx%.0f, FOV %d%%, scales %.4f %.4f.", w, h, axis, frame.viewport.width, frame.viewport.height, fov, m[0], m[5]);
        lastFov = fov;
        lastInput = fit;
        lastOutput = out;
    }
    display.report(frame, Log);
}

static void InstallGameFeatures(HMODULE module)
{
    currentWorld = AddressIn(world, 3, 8);
    names = AddressIn(pool, 3, 16 + 8192 * 8);
    chunks = reinterpret_cast<BYTE***>(AddressIn(objects, 30, 8));
    objectCount = reinterpret_cast<int*>(AddressIn(objects, 5, 4));
    const DWORD length = GetModuleFileNameW(module, ini, MAX_PATH);
    if (!length || length >= MAX_PATH || length < 4) return;
    wcscpy_s(ini + length - 4, 5, L".ini");
    settings.Read(true);
    const bool skip = GetPrivateProfileIntW(L"02. General", L"SkipIntro", 1, ini) != 0;
    Log("SkipIntro %s.", skip ? "on" : "off");
    // UpdateScreen tail-calls FinishedSplushLogo after the last logo.
    if (skip)
    {
        // Both branches dispatch a widget event through the same Unreal wrapper.
        BYTE* update = AddressIn(logo, 23, 10);
        BYTE* finish = AddressIn(logo, 38, 10);
        if (update && finish && update != finish && !memcmp(update, finish, 10) && chunks && objectCount)
            finishLogos = reinterpret_cast<void(*)(BYTE*)>(finish);
        else Log("Startup logo events unavailable. Keeping the normal opening.");
    }
    InstallFeature("Depth of field", { Detour(depthOfField, &ShouldUseDepthOfField, &useDepthOfField) });
    PostProcessing::Install();
    const bool widgets = InstallFeature("Widget events", {
        Require("name table", names && names == AddressIn(pool, 12, 16)),
        Detour(events, &Event, &processEvent) });
    const bool camera = InstallFeature("Camera", { Require(bounds), Require(matrix), Require(scene),
        Require("world and widget events", currentWorld && widgets),
        Require("projection layout", Found(projection) && projection.at + 0x55 == bounds.at && projection.at + 0x260 == matrix.at),
        Detour(projection, &Calculate, &calculate) });
    InstallFeature("Borderless", { Detour(mode, &SetMode, &setMode) });
    Console::Install(GetPrivateProfileIntW(L"02. General", L"EnableConsole", 1, ini) != 0, widgets && camera);
}
