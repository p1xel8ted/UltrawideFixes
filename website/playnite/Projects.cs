using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Linq;
using System.Net.Http;
using System.Text.RegularExpressions;
using System.Threading.Tasks;
using Newtonsoft.Json.Linq;
using Playnite.SDK.Plugins;

namespace UltrawideLibrary;

internal sealed class Projects
{
    private static readonly Guid Steam = new("cb91dfc9-b977-43bf-8e70-55f46e410fab");
    private const string Site = "https://www.p1xel8ted.dev/";
    private static readonly HttpClient Client = new(new HttpClientHandler { AllowAutoRedirect = false, UseCookies = false })
    {
        Timeout = TimeSpan.FromSeconds(20), MaxResponseContentBufferSize = 8 * 1024 * 1024
    };
    private sealed class Entry
    {
        internal string Game, App, Label, Link;
    }
    private volatile Entry[] entries = Array.Empty<Entry>();
    private long next;

    // Called on the UI thread. Network and parsing never block the game menu.
    internal void Refresh()
    {
        if (DateTime.UtcNow.Ticks < System.Threading.Interlocked.Read(ref next)) return;
        System.Threading.Interlocked.Exchange(ref next, DateTime.UtcNow.AddMinutes(15).Ticks);
        _ = Load();
    }

    private async Task Load()
    {
        try
        {
            string json = await Client.GetStringAsync(Site + "UltrawideFixes/project-registry.json").ConfigureAwait(false);
            Parse(json);
            System.Threading.Interlocked.Exchange(ref next, DateTime.UtcNow.AddHours(6).Ticks);
        }
        catch (Exception)
        {
            Playnite.SDK.LogManager.GetLogger().Warn("Could not refresh the public fixes and mods list.");
        }
    }

    internal void Parse(string json)
    {
        var data = JObject.Parse(json);
        if ((int)data["schemaVersion"] != 1) throw new FormatException();
        var matches = new List<Entry>();
        foreach (var pair in ((JObject)data["projects"]).Properties())
        {
            var p = pair.Value;
            var game = (string)p["game"];
            if (string.IsNullOrWhiteSpace(game) || (string)p["status"] is not ("listed" or "external")) continue;
            var fix = (string)p["kind"] == "fix";
            var key = (string)p["pages"]?.First;
            string link;
            if (fix && Regex.IsMatch(key ?? "", @"^[A-Za-z0-9_.-]+$"))
                link = Site + "#game/" + Uri.EscapeDataString(key);
            else if (!fix && Regex.IsMatch(key ?? "", @"^mod:[a-z0-9-]+/[0-9]+$"))
                link = Site + "mods/?mod=" + Uri.EscapeDataString(key.Substring(4));
            else continue;
            matches.Add(new Entry { Game = game.Trim(), App = (string)p["steam"],
                Label = fix ? "Ultrawide fix" : (string)p["name"], Link = link });
        }
        if (matches.Count == 0) throw new FormatException();
        entries = matches.OrderBy(x => x.Label, StringComparer.OrdinalIgnoreCase).ToArray();
    }

    internal IEnumerable<GameMenuItem> Menu(Guid plugin, string gameId, string title)
    {
        var snapshot = entries;
        var matches = plugin == Steam
            ? snapshot.Where(x => !string.IsNullOrEmpty(x.App) && x.App == gameId)
            : snapshot.Where(x => string.Equals(x.Game, title?.Trim(), StringComparison.OrdinalIgnoreCase));
        if (matches.Select(x => x.App).Distinct().Skip(1).Any()) yield break;
        foreach (var match in matches)
        {
            yield return new GameMenuItem
            {
                MenuSection = "Fixes and mods",
                Description = match.Label,
                Action = _ => Process.Start(new ProcessStartInfo(match.Link) { UseShellExecute = true })
            };
        }
    }
}
