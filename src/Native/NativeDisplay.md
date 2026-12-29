# Native display geometry

Include `NativeDisplay.h` alongside `NativeFix.h`. See [the compiled example](tests/DisplayTests.cpp) for layout and input. In a new or updated fix, keep one diagnostics object per observed view on its owning thread and call it after layout with the existing logger.

```cpp
static NativeDisplay::Diagnostics display;
static NativeDisplay::WindowMonitor monitor;
monitor.report(window, Log);
NativeDisplay::Frame frame{};
frame.client = client;       // Current client pixels
frame.viewport = viewport;   // Active camera in the same space
frame.hud = NativeDisplay::fitted(client, hudCanvas);
frame.menu = NativeDisplay::fitted(client, menuCanvas);
frame.input = clientPoint;
frame.inputReference = frame.menu.toReference(clientPoint);
// Fill known render, capture, clip, scissor and marker observations here.
display.report(frame, Log);
```

Call `monitor.report` on the view's regular update or window watcher before skipping minimized or unchanged layouts. Pass the actual game HWND, or null when unavailable. A resize-only callback can only observe changes on its next invocation. A missing, minimized or off-screen window reports unknown once. Moves, replacement windows and restores trigger an immediate mode read. On the same monitor, the next sample after one second checks for a rate change.

Display numbers identify Windows monitor handles in order of first observation within the ASI session. Windows can replace handles during topology changes. After 64 distinct handles, additional displays report unknown. The rate is the current Windows mode in whole Hz. A failed or default rate stays unknown even when the display is known. This does not measure frame rate or instantaneous variable refresh. Only changes are logged, independently of layout.

Read fresh bounds on resize and widget creation, whichever comes last. Increment `frame.rebuild` from a persistent generation counter on recreation. Skip invalid writes, including while minimized. Leave unavailable fields default constructed. Never gate layout on the return value of `report`.

Use original canvas units for each layer. Keep existing menu exceptions. Use `Mapping{canvas, client}` for spanning layers such as fades. For a chosen aspect independent of the canvas use `Mapping{canvas, client.fit(ratio)}`. Both edges count in continuous coordinates. Rejected input returns an invalid point. Use `Outside::Clamp` only for intentional edge snapping.

Project visible targets from camera NDC with `project(viewport, ndc)`, or take existing client pixels unchanged. Only convert to HUD units if the parent will transform them back, with `frame.hud.toReference(frame.projected, Outside::Allow)`. Compare matching anchors in projected and drawn pixels. Record actual icon bounds and parent clipping separately. A crossing logs once, as does entering or leaving a discrepancy over one pixel.

## Projected effects

For an effect tied to a world position, choose one unobstructed source such as a light with a flare. Record the scene, camera cue, active viewport, expected effect position and edge behaviour. Use matched frames at 16:9, 16:10 and 48:9. Keep exposure, occlusion and animation comparable. Some flares have a deliberate offset from their source.

1. Pan from the centre through the former 16:9 boundary to the active edge. Compare position, fade and disappearance separately. A spanning effect should survive crossing a fitted HUD boundary.
2. Repeat with an off-centre camera and a cinematic crop where available. Check for a second application of the viewport offset or a fade tied to the old rectangle.
3. Resize back and repeat the gameplay cue. Check for stale offsets or an early cut. Save the matching frames and record any unobserved transitions as unverified.

`DisplayTests.cpp` exercises the shared projection and mapping on each native build. Its synthetic pan uses a 32-pixel fade band solely to test edge distances. Use the game's own rules for live checks.
