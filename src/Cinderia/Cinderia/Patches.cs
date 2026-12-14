namespace Cinderia;

[HarmonyPatch]
public static class Patches
{
    private static readonly Dictionary<int, float> FadeWidths = new();

    // The black fade between areas is a picture in front of the camera sized for 16:9, so on a wider
    // screen it is widened by the same amount.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(转场变黑), nameof(转场变黑.手动改进度))]
    private static void 转场变黑_手动改进度(转场变黑 __instance)
    {
        var camera = __instance.GetComponentInParent<Camera>();
        if (camera == null) return;

        var widen = Mathf.Max(1f, camera.aspect / (16f / 9f));
        foreach (var fade in new[] { __instance.渐变, __instance.纯黑 })
        {
            if (fade == null) continue;

            var id = fade.GetInstanceID();
            if (!FadeWidths.TryGetValue(id, out var width))
            {
                width = fade.transform.localScale.x;
                FadeWidths.Add(id, width);
            }

            var scale = fade.transform.localScale;
            fade.transform.localScale = new Vector3(width * widen, scale.y, scale.z);
        }
    }

    // The game places each UI panel in front of the camera and sizes it by whichever is bigger, the
    // width or the height of the view. Past 16:9 that is the width, which pushes the menus off the
    // top and bottom of the screen. Height keeps them the size they are at 16:9.
    [HarmonyTranspiler]
    [HarmonyPatch(typeof(FairyUIPanelFrustumAtDepth), nameof(FairyUIPanelFrustumAtDepth.Apply))]
    private static IEnumerable<CodeInstruction> PanelScale_Transpiler(IEnumerable<CodeInstruction> instructions)
    {
        var gameScale = AccessTools.Method(typeof(FairyUIPanelFrustumAtDepth), nameof(FairyUIPanelFrustumAtDepth.CalculateUniformScale));
        var heightScale = AccessTools.Method(typeof(Patches), nameof(HeightScale));
        var found = false;
        foreach (var instruction in instructions)
        {
            if (instruction.Calls(gameScale))
            {
                instruction.operand = heightScale;
                found = true;
            }

            yield return instruction;
        }

        if (!found)
        {
            Plugin.Log.LogWarning("UI panel sizing not found; menus will be the wrong size on wide screens.");
        }
    }

    private static float HeightScale(float widthScale, float heightScale)
    {
        return heightScale;
    }

    // The game sizes each UI panel to the whole screen. The fix sizes it instead, in one step:
    // widening a panel and then narrowing it leaves some menus off to one side.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(UIPanel), nameof(UIPanel.HandleScreenSizeChanged))]
    private static void UIPanel_HandleScreenSizeChanged_Prefix(UIPanel __instance, out FitScreen __state)
    {
        __state = __instance.fitScreen;
        if (__state == FitScreen.FitSize && __instance._ui != null)
        {
            __instance.fitScreen = FitScreen.None;
        }
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(UIPanel), nameof(UIPanel.HandleScreenSizeChanged))]
    private static void UIPanel_HandleScreenSizeChanged_Postfix(UIPanel __instance, FitScreen __state)
    {
        __instance.fitScreen = __state;
        Layout.Apply(__instance);
    }

    // A few HUD parts wait just past the left or right edge of a 16:9 screen until the game places them.
    // That spot is in view on a wider screen, so they wait further out, where the game itself hides things.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(UI_主界面), nameof(UI_主界面.ConstructFromXML))]
    private static void UI_主界面_ConstructFromXML(UI_主界面 __instance)
    {
        foreach (var child in __instance.GetChildren())
        {
            if (child.x >= __instance.sourceWidth && child.x < 9000f)
            {
                child.x = 9999f;
            }
            else if (child.x + child.width * child.scaleX <= 0f && child.x > -9000f && child.relations._items.Count == 0)
            {
                child.x = -9999f;
            }
        }
    }

    private static string PageName(int width, int height)
    {
        return $"{width} × {height}";
    }

    // The game's resolution list is six fixed 16:9 sizes. The monitor's own size is added to the end.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(UI_显示界面), nameof(UI_显示界面.Init))]
    private static void UI_显示界面_Init(UI_显示界面 __instance)
    {
        var list = __instance.m_分辨率;
        var name = PageName(Plugin.MonitorWidth, Plugin.MonitorHeight);
        if (list.GetChildren().OfType<UI_分辨率>().Any(i => i.m_分辨率.selectedPage == name))
        {
            Plugin.Log.LogInfo($"The game's resolution list already has {name}.");
            return;
        }

        if (list.AddItemFromPool(UI_分辨率.URL) is not UI_分辨率 item)
        {
            Plugin.Log.LogWarning("Could not add the monitor's resolution to the game's list.");
            return;
        }

        item.m_分辨率.AddPage(name);
        item.m_分辨率.selectedPage = name;
        item.m_分辨率_2.text = name;
        __instance.可以被手柄选择的按钮.Add(item);

        // The rows sit a little closer so the extra one still fits in the frame.
        var rows = list.numChildren;
        list.lineGap = Mathf.FloorToInt(((rows - 1) * (item.height + list.lineGap) - rows * item.height) / (rows - 1));
        Plugin.Log.LogInfo($"Added {name} to the game's resolution list.");
    }

    // The game throws out a saved resolution that is not one of its six.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(UI_显示界面), nameof(UI_显示界面.分辨率检查))]
    private static void UI_显示界面_分辨率检查(ref bool __result)
    {
        var saved = SaveSystem.Settings;
        __result = __result || (saved.分辨率宽 == Plugin.MonitorWidth && saved.分辨率高 == Plugin.MonitorHeight);
    }

    // On a new save the game picks its tallest 16:9 size that fits the monitor. The monitor's own size is used.
    [HarmonyPostfix]
    [HarmonyPatch(typeof(UI_显示界面), nameof(UI_显示界面.获取最高可用分辨率))]
    private static void UI_显示界面_获取最高可用分辨率(ref Vector2Int __result)
    {
        __result = new Vector2Int(Plugin.MonitorWidth, Plugin.MonitorHeight);
    }

    // Once, the saved resolution is changed to the monitor's so the game applies it itself from then on.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(UI_显示界面), nameof(UI_显示界面.存档Load))]
    private static void UI_显示界面_存档Load_Prefix(out bool __state)
    {
        __state = !Plugin.MonitorResolutionSet.Value;
        if (!__state) return;

        var saved = SaveSystem.Settings;
        saved.分辨率宽 = Plugin.MonitorWidth;
        saved.分辨率高 = Plugin.MonitorHeight;
        saved.初始化过分辨率 = true;
    }

    [HarmonyPostfix]
    [HarmonyPatch(typeof(UI_显示界面), nameof(UI_显示界面.存档Load))]
    private static void UI_显示界面_存档Load_Postfix(bool __state)
    {
        if (!__state) return;

        Plugin.Instance.StartCoroutine(SaveResolution());
    }

    private static IEnumerator SaveResolution()
    {
        var save = SaveSystem.Save(SaveGlobalData: false);
        yield return new WaitUntil(() => save.Status != Cysharp.Threading.Tasks.UniTaskStatus.Pending);
        if (save.Status != Cysharp.Threading.Tasks.UniTaskStatus.Succeeded)
        {
            Plugin.Log.LogWarning("The game could not save the monitor's resolution; it will be tried again next launch.");
            yield break;
        }

        Plugin.MonitorResolutionSet.Value = true;
        Plugin.Log.LogInfo($"First launch: saved {Plugin.MonitorWidth}x{Plugin.MonitorHeight} as the game's resolution.");
    }

    // The opening video is 16:9 and plays over the level, which shows beside it on a wider screen.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(Game), nameof(Game.播视频))]
    private static void Game_播视频(Game __instance)
    {
        Plugin.Instance.StartCoroutine(Layout.VideoSides(__instance.videoPlayer));
    }

    // The notices are shown once per launch; marking them as shown is how the game itself skips them.
    [HarmonyPrefix]
    [HarmonyPatch(typeof(Game_主菜单), nameof(Game_主菜单.延迟start))]
    private static void Game_主菜单_延迟start()
    {
        if (!Plugin.SkipNotices.Value || UI_开始游戏界面.弹过抢先体验说明) return;

        UI_开始游戏界面.弹过抢先体验说明 = true;
        Plugin.Log.LogInfo("Skipped the start-up notices.");
    }
}
