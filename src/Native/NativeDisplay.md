# Native display geometry

Include `NativeDisplay.h` alongside `NativeFix.h`. See [the compiled example](tests/DisplayTests.cpp) for layout and input. In a new or updated fix, keep one diagnostics object per observed view on its owning thread and call it after layout with the existing logger.

```cpp
static NativeDisplay::Diagnostics display;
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

Read fresh bounds on resize and widget creation, whichever comes last. Increment `frame.rebuild` from a persistent generation counter on recreation. Skip invalid writes, including while minimized. Leave unavailable fields default constructed. Never gate layout on the return value of `report`.

Use original canvas units for each layer. Keep existing menu exceptions. Use `Mapping{canvas, client}` for spanning layers such as fades. For a chosen aspect independent of the canvas use `Mapping{canvas, client.fit(ratio)}`. Both edges count in continuous coordinates. Rejected input returns an invalid point. Use `Outside::Clamp` only for intentional edge snapping.

Project visible targets from camera NDC with `project(viewport, ndc)`, or take existing client pixels unchanged. Only convert to HUD units if the parent will transform them back, with `frame.hud.toReference(frame.projected, Outside::Allow)`. Compare matching anchors in projected and drawn pixels. Record actual icon bounds and parent clipping separately. A crossing logs once, as does entering or leaving a discrepancy over one pixel.
