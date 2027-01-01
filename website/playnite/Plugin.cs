using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Data;
using System.Windows.Input;
using System.Windows.Threading;
using Playnite.SDK;
using Playnite.SDK.Events;
using Playnite.SDK.Plugins;

namespace UltrawideLibrary;

public sealed class Plugin : GenericPlugin
{
    public override Guid Id { get; } = new("315bc76d-a6ef-4303-92cc-b9b455246047");
    private const string Notice = "UltrawideRequestsSync";
    private DispatcherTimer check;
    private readonly Projects projects = new();
    private bool sending;
    private bool queued;
    private DateTime refreshDue = DateTime.UtcNow.AddDays(1);
    private DateTime retry = DateTime.MaxValue;

    public Plugin(IPlayniteAPI api) : base(api)
    {
        Properties = new GenericPluginProperties { HasSettings = false };
    }

    public override void OnApplicationStarted(OnApplicationStartedEventArgs args)
    {
        if (PlayniteApi.ApplicationInfo.Mode != ApplicationMode.Desktop) return;
        projects.Refresh();
        check = new DispatcherTimer(DispatcherPriority.Background, PlayniteApi.MainView.UIDispatcher);
        check.Interval = TimeSpan.FromMinutes(15);
        check.Tick += Refresh;
        check.Tick += (_, _) => projects.Refresh();
        check.Start();
        PlayniteApi.MainView.UIDispatcher.BeginInvoke(DispatcherPriority.ApplicationIdle, new Action(() =>
        {
            var command = UpdateCommand();
            LogManager.GetLogger().Info(command == null
                ? "Ultrawide Requests could not find the desktop library update command."
                : "Ultrawide Requests daily library refresh is ready.");
            // After installation the stores may already have completed their first import.
            if (PlayniteApi.Database.IsOpen && command?.CanExecute(null) != false && !File.Exists(LibrarySync.State))
            {
                Sync(false);
            }
        }));
    }

    public override void OnApplicationStopped(OnApplicationStoppedEventArgs args)
    {
        check?.Stop();
    }

    // Use the command bound to the desktop's library update action, independent of its shortcut.
    private static ICommand UpdateCommand() => Application.Current?.MainWindow?.InputBindings.OfType<InputBinding>()
        .FirstOrDefault(b => BindingOperations.GetBinding(b, InputBinding.CommandProperty)?.Path?.Path == "UpdateGamesCommand")?.Command;

    // Playnite 10 checks its daily setting only on startup. Use the same store refresh
    // while it stays in the tray. The SDK event below also handles manual updates.
    private void Refresh(object sender, EventArgs args)
    {
        try
        {
            if (sending || !PlayniteApi.Database.IsOpen) return;
            if (DateTime.UtcNow >= refreshDue)
            {
                if (PlayniteApi.Database.Games.Any(g => g.IsRunning)) return;
                var update = UpdateCommand();
                if (update == null)
                {
                    PlayniteApi.Notifications.Add(Notice, "Update your game library in Playnite to refresh Ultrawide Requests.", NotificationType.Error);
                    return;
                }
                if (update.CanExecute(null))
                {
                    refreshDue = DateTime.UtcNow.AddHours(1);
                    update.Execute(null);
                }
            }
            else if (DateTime.UtcNow >= retry)
            {
                Sync(false);
            }
        }
        catch
        {
            PlayniteApi.Notifications.Add(Notice, "Ultrawide Requests couldn't refresh your stores. Update the game library in Playnite.", NotificationType.Error);
        }
    }

    public override void OnLibraryUpdated(OnLibraryUpdatedEventArgs args)
    {
        PlayniteApi.MainView.UIDispatcher.BeginInvoke(new Action(() =>
        {
            refreshDue = DateTime.UtcNow.AddDays(1);
            Sync(false);
        }));
    }

    public override IEnumerable<GameMenuItem> GetGameMenuItems(GetGameMenuItemsArgs args)
    {
        if (args.Games.Count != 1) return Array.Empty<GameMenuItem>();
        var game = args.Games.First();
        return projects.Menu(game.PluginId, game.GameId, game.Name);
    }

    public override IEnumerable<MainMenuItem> GetMainMenuItems(GetMainMenuItemsArgs args)
    {
        yield return new MainMenuItem
        {
            Description = "Sync My Games with Ultrawide Requests",
            Action = _ => Sync(true)
        };
    }

    private async void Sync(bool manual)
    {
        if (sending)
        {
            queued = true;
            return;
        }
        sending = true;
        try
        {
            var games = PlayniteApi.Database.Games.Select(LibraryEntry.FromGame).Where(g => g != null)
                .OrderBy(g => g.Store, StringComparer.Ordinal).ThenBy(g => g.Name, StringComparer.Ordinal).ToList();
            retry = DateTime.MaxValue;
            if (games.Count == 0)
            {
                PlayniteApi.Notifications.Add(Notice, "Ultrawide Requests found no supported store games. Check your library sign-ins.", NotificationType.Error);
                return;
            }
            await Task.Run(() => LibrarySync.Publish(games, manual));
            PlayniteApi.Notifications.Remove(Notice);
            if (manual)
            {
                PlayniteApi.Notifications.Add(Notice, $"Ultrawide Requests synced {games.Count:N0} store entries.", NotificationType.Info);
            }
        }
        catch
        {
            retry = DateTime.UtcNow.AddMinutes(30);
            PlayniteApi.Notifications.Add(Notice, "Ultrawide Requests couldn't sync My Games. Playnite will retry automatically.", NotificationType.Error);
        }
        finally
        {
            sending = false;
            if (queued)
            {
                queued = false;
                Sync(false);
            }
        }
    }
}
