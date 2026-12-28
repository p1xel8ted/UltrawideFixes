# Mid-function display hooks

Use MinHook at function entry. When disassembly shows a camera or HUD operand is available only inside the function, include `NativeMidHook.h` after `MinHook.h` and `NativeFix.h` in the scan's translation unit. Verify that the pattern starts on an instruction boundary and covers all displaced instructions. The offset counts bytes from that match. Zydis checks the intervening instructions, but cannot establish the anchor, register meaning or incoming branches. Use distinct sites, static feature labels and a short nonthrowing callback.

```cpp
// After FindTargets, on the setup thread outside DllMain
static NativeMidHook camera;
NativeMidChange adjust{camera, cameraTarget, operandOffset, AdjustCamera};
bool ready = InstallFeature("Camera", {Require(cameraData), adjust.Change()});
```

`AdjustCamera` has signature `void(safetyhook::Context&)`. Keep the descriptor alive until the transaction returns. Later failures roll back the hook via `camera.Uninstall()`. Keep the owner alive until callbacks have stopped and explicit removal succeeds. Check the return value and retain the owner on failure. The standalone API is `camera.Install(cameraTarget, operandOffset, AdjustCamera)` and `camera.Uninstall()`.

## Build integration

For new and existing consumers the build calls `$mid = & "$nativeDir\Build-MidHook.ps1" -Arch $arch` with x64 or x86. Append `$($mid.ClArgs)` to the MSVC /MT /EHsc command before /link. Copy `$mid.Licenses` beside the ASI as Licenses and retain the MinHook notice. No additional DLLs are needed. Skip the helper for MinHook-only builds.

Use current Visual Studio C++ x86/x64 tools with Windows SDK, PowerShell and CMake 3.28+ on PATH. The first build per architecture downloads SHA-256 checked source archives into the local app data cache under UltrawideFixes/MidHook. Later builds reuse the static libraries offline. Run `pwsh -File src/Native/tests/MidHook.ps1` for both architectures. The test uses the repository's MinHook source and a local assembly fixture in a temporary directory.

Run both architectures whenever native callbacks, hook dependencies or this fixture change. The fixture automatically checks a single hook at the assembly store. Assembly seeds and stores the two low lanes of XMM0 so the test works regardless of how the compiler passes float arguments. The callback changes 1.0 to 11.0 and leaves the adjacent 42.0 intact. Explicit removal and rollback after a forced failure must each restore 1.0 while the independent width hook stays active.

The pins in CMakeLists.txt match [SafetyHook 0.9.0](https://github.com/cursey/safetyhook/tree/be6ba4beaa226c6f51b361f2616fcf7042461bd1) (Boost Software License 1.0), [Zydis 4.1.0](https://github.com/zyantific/zydis/tree/569320ad3c4856da13b9dbf1f0d9e20bda63870e) and its [Zycore submodule](https://github.com/zyantific/zycore-c/tree/74620eefd233bec20daeb66e78e744ff06e273b7) (both MIT).
