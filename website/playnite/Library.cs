using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Net.Http;
using System.Net.Http.Headers;
using System.Security.Cryptography;
using System.Text;
using System.Threading.Tasks;
using Newtonsoft.Json;
using Playnite.SDK.Models;

namespace UltrawideLibrary;

// Export store imports only. Playnite may also have shortcuts, emulators and personal notes.
internal sealed class LibraryEntry
{
    private static readonly Dictionary<Guid, string> Stores = new()
    {
        [new Guid("00000002-dbd1-46c6-b5d0-b1ba559d10e4")] = "Epic Games",
        [new Guid("aebe8b7c-6dc3-4a66-af31-e7375c6b5e9e")] = "GOG",
        [new Guid("c2f038e5-8b92-4877-91f1-da9094155fc5")] = "Ubisoft Connect",
        [new Guid("85dd7072-2f20-4e76-a007-41035e390724")] = "EA app",
        [new Guid("e3c26a3d-d695-4cb7-a769-5ff7612c7edd")] = "Battle.net",
        [new Guid("7e4fbb5e-2ae3-48d4-8ba0-6b30e7a4e287")] = "Xbox",
        [new Guid("402674cd-4af6-4886-b6ec-0e695bfa0688")] = "Amazon Games",
        [new Guid("00000001-ebb2-4eec-abcb-7c89937a42bb")] = "itch.io",
        [new Guid("96e8c4bc-ec5c-4c8b-87e7-18ee5a690626")] = "Humble",
    };

    [JsonProperty("name")] public string Name { get; private set; }
    [JsonProperty("store")] public string Store { get; private set; }

    public static LibraryEntry FromGame(Game game) => Create(game.PluginId, game.GameId, game.Source?.Name, game.Name);

    internal static LibraryEntry Create(Guid plugin, string gameId, string source, string title)
    {
        if (!Stores.TryGetValue(plugin, out var store)) return null;
        var id = gameId ?? "";
        if (store == "EA app" && source != "EA app") return null;
        if (store == "GOG" && id.StartsWith("gog_extras_", StringComparison.OrdinalIgnoreCase)) return null;
        if (store == "Humble" && id.StartsWith("humble_extras_", StringComparison.OrdinalIgnoreCase)) return null;
        if (store == "Xbox" && id.StartsWith("CONSOLE_", StringComparison.OrdinalIgnoreCase)) return null;

        var name = new string((title ?? "").Select(c => char.IsControl(c) ? ' ' : c).ToArray()).Trim();
        if (name.Length == 0 || name.Length > 300) return null;
        return new LibraryEntry { Name = name, Store = store };
    }
}

internal static class LibrarySync
{
    private const int PartSize = 500;
    private static readonly HttpClient Client = new(new HttpClientHandler { AllowAutoRedirect = false })
    {
        Timeout = TimeSpan.FromSeconds(45)
    };

    private static readonly string Folder = Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "UltrawideRequests");
    internal static readonly string State = Path.Combine(Folder, "last-sync.txt");

    public static async Task Publish(List<LibraryEntry> games, bool force)
    {
        if (games.Count == 0 || games.Count > 20000) throw new InvalidDataException();
        using var hash = SHA256.Create();
        var fingerprint = Convert.ToBase64String(hash.ComputeHash(Encoding.UTF8.GetBytes(JsonConvert.SerializeObject(games))));
        if (!force && File.Exists(State) && DateTime.UtcNow - File.GetLastWriteTimeUtc(State) < TimeSpan.FromHours(20)
            && File.ReadAllText(State) == fingerprint) return;

        var settings = File.ReadAllBytes(Path.Combine(Folder, "library.dpapi"));
        var config = Encoding.UTF8.GetString(ProtectedData.Unprotect(settings, null, DataProtectionScope.CurrentUser)).Split('\n');
        var endpoint = new Uri(config[0]);
        if (endpoint.Scheme != Uri.UriSchemeHttps && !endpoint.IsLoopback) throw new InvalidDataException();
        await Upload(Client, endpoint, config[1], games).ConfigureAwait(false);
        File.WriteAllText(State, fingerprint);
    }

    internal static async Task Upload(HttpClient client, Uri endpoint, string token, List<LibraryEntry> games)
    {
        var sync = Guid.NewGuid().ToString();
        int parts = (games.Count + PartSize - 1) / PartSize;
        for (int i = 0; i < parts; i++)
        {
            var body = JsonConvert.SerializeObject(new { games = games.Skip(i * PartSize).Take(PartSize) });
            using var request = new HttpRequestMessage(HttpMethod.Put, endpoint);
            request.Headers.Authorization = new AuthenticationHeaderValue("Bearer", token);
            request.Headers.Add("X-Library-Sync", sync);
            request.Headers.Add("X-Library-Part", (i + 1).ToString(CultureInfo.InvariantCulture));
            request.Headers.Add("X-Library-Parts", parts.ToString(CultureInfo.InvariantCulture));
            request.Content = new StringContent(body, Encoding.UTF8, "application/json");
            using var response = await client.SendAsync(request).ConfigureAwait(false);
            response.EnsureSuccessStatusCode();
        }
    }
}
