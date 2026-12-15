using OctofoxGames.Core.Input;
using UnityEngine.InputSystem;
using InputManager = OctofoxGames.Core.Input.InputManager;

namespace WildWoods;

// With the welcome screen skipped, the keyboard starts as the main controller. The first button pressed after
// that settles it: a press on the keyboard keeps it, a press on a gamepad makes the gamepad the main controller,
// as pressing Enter or A on the welcome screen would have.
internal sealed class DeviceHandover : IDeviceChangedHandler
{
    private static DeviceHandover _active;

    internal static void Begin()
    {
        if (_active != null) return;
        _active = new DeviceHandover();
        InputManager.AddDeviceListener(_active, _active.Watch);
    }

    private void Watch(PlayerDevice device)
    {
        device.OnButtonPressedRaw -= OnButtonPressedRaw;
        device.OnButtonPressedRaw += OnButtonPressedRaw;
    }

    private void OnButtonPressedRaw(PlayerDevice device, InputAction action)
    {
        if (device.IsMaster)
        {
            Plugin.LogLine($"First press was on the main controller ({device.InputDevice?.name}): kept it.");
        }
        else
        {
            Handover(device);
        }
        End();
    }

    // A gamepad is only paired when it is first used, so a newly paired one is the player picking it up.
    public void OnDeviceConnected(PlayerDevice device)
    {
        if (device.IsMouseOrKeyboard)
        {
            Watch(device);
            return;
        }
        Handover(device);
        End();
    }

    private static void Handover(PlayerDevice device)
    {
        var input = OctofoxGames.Core.Utils.ComponentSingleton<InputManager>.Instance;
        var old = input.MasterDevice?.InputDevice?.name;
        InputManager.BlockNavigationInput();
        input.MasterDevice = device;
        device.UI.SetActive(true);
        Plugin.LogLine($"First press was on {device.InputDevice?.name}: main controller changed from {old} to it.");
    }

    private void End()
    {
        InputManager.RemoveDeviceListener(this);
        InputManager.ForEachConnectedDevice(d => d.OnButtonPressedRaw -= OnButtonPressedRaw);
        _active = null;
    }

    public void OnButtonPressed(PlayerDevice playerDevice, InputAction action)
    {
    }

    public void OnDeviceDisconnected(PlayerDevice device)
    {
        device.OnButtonPressedRaw -= OnButtonPressedRaw;
    }

    public void OnDeviceOverride(byte oldInputId, PlayerDevice device)
    {
    }
}
