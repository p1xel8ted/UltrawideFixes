# Reading a UMG panel slot

For a new or updated native fix that needs a widget’s owning panel slot, use this reader alongside independent display hooks. It exposes an opaque slot pointer and checks that the slot points back to the widget. It does not determine the slot subclass, change layout, or install hooks.

## Build

Put `UnrealSlot.json` beside the consumer’s `build.ps1`. Run this step automatically before compiling the fix, with an ignored, per-project intermediate directory in `$out`. Add `/I"$out"` to the consumer’s cl command. No SDK include path, extra switch or manual library list is needed.

```powershell
$manifest = Join-Path $PSScriptRoot 'UnrealSlot.json'
if (Test-Path -LiteralPath $manifest) {
    python -B "$PSScriptRoot\..\Native\Unreal\build.py" $manifest $out
    if ($LASTEXITCODE) { throw 'Could not generate UnrealSlot.h' }
}
```

The helper uses Python 3.12+, VS 2022 x64 C++20 and /MT. It finds one `ReverseEngineering/Dumps/<game>/dumper7` across drives or under a configured `UNREAL_DUMPS` dump directory. The sole non-OLD build must agree with the absolute idmap path in the sibling game’s `unreal.json`. The PE named there must match the verified module name and SHA-256. Missing or mismatched evidence produces a disabled header and removes the previous library.

Start with `{"game":"Fixture"}` using the actual dump folder key. This keeps the reader off until verified. Run `python -B check_dump.py Fixture` here to inspect a trusted local dump. It compiles the reader and separately links the unmodified Basic, CoreUObject and Engine units without running either executable. Engine supplies Basic’s string conversion. The printed JSON gives game, module, build, evidence and observedSha256. **Only after independently checking capture provenance**, replace observedSha256 with `captureSha256` containing the recorded capture-time module SHA-256. Save those five fields in the manifest. A current file hash alone cannot prove an older dump belongs to it. Never auto-refresh pins. Evidence covers raw metadata, the idmap and selected source dependencies, so a changed local metadata path also requires review. Keep all dump files, generated output and local paths outside Git.

The reader checks sizes, alignment, offsets and field widths from reflected metadata. It uses UMG_classes.hpp and only the field-only IsDefaultObject definition from CoreUObject_functions.cpp. Unsupported implementations fail closed. No Basic.cpp, generated global lookup or ProcessEvent dispatch is linked into the fix.

## Runtime contract

```cpp
#include <UnrealSlot.h>
static UnrealSlot::Reader slots;
// After NativeFix.h FindTargets and LogTargets, before hooking
if (slots.bind(widgetTarget, VerifyWidgetHook, Log)) {
    // Install the independent widget hook here.
}
// Inside that game-thread hook
if (void* panelSlot = slots.get(widget, IsLiveWidget)) {
    // Validate the required subclass and its layout before any further access.
}
```

- Pass the direct code Target from the shared scan. The reader requires exactly one non-null code match. VerifyWidgetHook(address, moduleName, captureSha256) must check the loaded module identity and file hash, executable section bounds and expected hook semantics. Reject unknown builds or destinations. Validate any additional targets separately.
- IsLiveWidget(void*) must confirm the type, lifetime and readable object graph including any slot on the game thread. Never pass arbitrary addresses or retain returned pointers. Bind once before callbacks start. Leave unrelated features running when bind fails.
- Run `python -B test_slot.py -v` for the synthetic build and executable tests. Only the fixture runs. A successful offline link supplies no evidence of live object validity or visual results.
