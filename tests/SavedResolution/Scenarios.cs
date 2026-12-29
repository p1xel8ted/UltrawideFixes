using System;
using System.Collections.Generic;
using System.Linq;

public readonly record struct Mode(int Width, int Height)
{
    public override string ToString() => $"{Width}x{Height}";
}

// Read the selected label and the actual display request independently.
public record Menu(Mode[] Options, int Index, string Label, Mode? Applied);

public abstract class Scenarios
{
    protected static readonly Mode Wide = new(2560, 1080), Full = new(1920, 1080),
        Small = new(1280, 720), Large = new(2560, 1440), Handheld = new(1280, 800);
    protected static readonly Mode[] Original = { Full, Small, Wide, Wide };

    // Start each case with clean preferences. Select Wide, save, then launch again.
    protected abstract Menu Relaunch(Mode[] available, Mode monitor, int? replaceIndex = null);

    private static string Check(Menu menu, Mode? expected, bool empty = false)
    {
        if (empty)
        {
            return menu.Options.Length == 0 && menu.Applied == null && menu.Index < 0 && string.IsNullOrEmpty(menu.Label)
                ? null : "a choice was offered or applied on an empty list";
        }
        if ((uint)menu.Index >= menu.Options.Length) { return "invalid selection"; }
        var selected = menu.Options[menu.Index];
        if (menu.Options.Count(m => m == selected) != 1) { return "duplicate selection"; }
        if (expected.HasValue && selected != expected.Value) { return $"expected {expected}, got {selected}"; }
        if (menu.Label.Replace(" ", "") != selected.ToString()) { return "wrong label"; }
        if (menu.Applied != selected) { return "wrong applied size"; }
        return null;
    }

    public static void SelfTest()
    {
        var good = new Menu(new[] { Large, Full, Small, Wide }, 3, "2560 x 1080", Wide);
        if (Check(good, Wide) != null ||
            Check(good with { Index = 2, Label = "1280 x 720", Applied = Small }, Wide) == null ||
            Check(good with { Label = "1280 x 720" }, Wide) == null ||
            Check(good with { Applied = Small }, Wide) == null ||
            Check(good with { Options = Original, Index = 2 }, Wide) == null ||
            Check(new Menu(Array.Empty<Mode>(), -1, "", Wide), null, true) == null)
        {
            throw new Exception("Saved resolution control failed");
        }
        Console.WriteLine("PASS controls: accepted a remapped choice and rejected stale position, label, request, duplicate and empty-list writes.");
    }

    private int failures;
    protected void Test(string name, Mode? expected, Func<Menu> exercise, bool empty = false)
    {
        try
        {
            var menu = exercise();
            var error = Check(menu, expected, empty);
            var detail = $"count={menu.Options.Length}, index={menu.Index}, label='{menu.Label}', applied={menu.Applied?.ToString() ?? "none"}";
            if (error != null)
            {
                throw new Exception($"{error} ({detail})");
            }
            Console.WriteLine($"PASS {name} {detail}");
        }
        catch (Exception ex)
        {
            failures++;
            Console.WriteLine($"FAIL {name} {ex.Message}");
        }
    }

    protected virtual void AdditionalCases() { }

    public void Run()
    {
        Test("unchanged", Wide, () => Relaunch(Original, Wide));
        Test("inserted", Wide, () => Relaunch(new[] { Large, Full, Small, Wide }, Wide));
        Test("shortened", Wide, () => Relaunch(new[] { Full, Wide }, Wide));
        Test("removed", null, () => Relaunch(new[] { Large, Full, Small }, Full));
        Test("invalid", null, () => Relaunch(new[] { Full, Small }, Full, 999));
        Test("empty", null, () => Relaunch(Array.Empty<Mode>(), default), empty: true);
        AdditionalCases();
        if (failures != 0) { throw new Exception($"{failures} saved resolution case(s) failed."); }
    }
}
