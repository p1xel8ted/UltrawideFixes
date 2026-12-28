# LIVE A LIVE Ultrawide

Build with `./src/LiveALive/build.ps1` from the repository root using PowerShell 7 and the x64 Visual Studio C++ tools.

Place these files beside `LIVEALIVE-Win64-Shipping.exe` in `LIVEALIVE/Binaries/Win64`.

- `LiveALive.Ultrawide.asi` from `bin`
- `LiveALive.Ultrawide.ini`
- Ultimate ASI Loader x64 as `winmm.dll` if a compatible loader is not already installed

## Behaviour

The fix extends centred 16:9 perspective cameras horizontally on wide screens and vertically on taller screens. The player interface keeps the game's original bounds. The title background expands after the logo reveal. Chapter selection keeps its original width because the sets end just outside the frame.

Requests for exclusive fullscreen through the game's mode setter use borderless. Windowed requests stay windowed.

`SkipIntro=1` skips the remaining startup logos after Square Enix. Set it to `0` before launch to play all four. The autosave prompt remains.

## Diagnostics

Check `LiveALive.Ultrawide.log` beside the ASI for target matches, installation results and viewport changes. Remove the ASI to disable the fix. Keep the loader if other mods use it.
