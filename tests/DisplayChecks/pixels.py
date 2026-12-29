"""Schedule paired, measured render-size trials. The caller owns launch and cleanup."""
import math


def size(value):
    return (isinstance(value, list) and len(value) == 2
            and all(type(n) is int and 0 < n <= 65536 for n in value))


def compare(plan, run):
    low = [3200, 600]
    high = plan.get("larger", [5120, 960])
    if not size(high) or high[0] <= low[0] or high[0] * low[1] != high[1] * low[0]:
        raise ValueError("Use a larger 48:9 render target.")
    context = {k: plan[k] for k in ("scene", "pose", "quality", "effect")}
    if not all(isinstance(v, str) and v.strip() for v in context.values()):
        raise ValueError("Describe the scene, pose, settings and affected effect or buffer.")
    area = math.prod(high) / math.prod(low)

    def pair(enabled):
        costs = {}
        findings = set()
        for mode in ("stock", "candidate"):
            durations = []
            for target in (low, high):
                request = dict(context, mode=mode, target=target, enabled=enabled)
                observed = run(request)
                if (any(observed[k] != v for k, v in context.items()) or observed["mode"] != mode
                        or observed["enabled"] is not enabled or observed["focused"] is not True):
                    raise ValueError("Scene, pose, settings, effect, focus or fix state changed.")
                if not all(size(observed[k]) for k in ("client", "render", "capture")):
                    raise ValueError("Need measured client, internal render and capture sizes separately.")
                if observed["render"] != target:
                    raise ValueError(f"Requested {target}, actually rendered {observed['render']}.")
                frames, seconds = observed["frames"], observed["seconds"]
                if (type(frames) is not int or frames < 1 or type(seconds) not in (int, float)
                        or not math.isfinite(seconds) or seconds < 3):
                    raise ValueError("Measure frames over at least three uninterrupted seconds.")
                ms = seconds * 1000 / frames
                if not math.isfinite(ms) or ms <= 0 or type(observed["framingOK"]) is not bool:
                    raise ValueError("Need measured frame time and a framing observation.")
                if not observed["framingOK"]:
                    findings.add(mode + " framing at " + str(target))
                durations.append(ms)
                print(f"{mode} effect={enabled} render={target} client={observed['client']} "
                      f"capture={observed['capture']} {ms:.2f} ms/frame", flush=True)
            costs[mode] = durations[1] / durations[0]
            # Flag a discontinuity, not the ordinary cost of shading more pixels.
            if costs[mode] >= 2 * area:
                findings.add(mode + " slowdown")
        if costs["candidate"] >= 2 * max(1, costs["stock"]):
            findings.add("excess candidate slowdown")
        return findings

    first = pair(True)
    if not first:
        return 0, "Measured both render sizes with and without the fix. No severe scaling change."
    print("Repeat suspected change: " + ", ".join(sorted(first)), flush=True)
    if first != pair(True):
        return 2, "Inconsistent repeats. Review the recorded trials."
    detail = ", ".join(sorted(first))
    if not any("slowdown" in item for item in first):
        return 1, "Repeated framing change: " + detail
    if plan.get("alwaysOn") is True:
        return 1, f"Repeatable {detail}. Effect cannot be disabled. Cause unverified."
    off = pair(False)
    if off != pair(False):
        return 2, f"Repeated {detail}. Inconsistent effect-off controls."
    cause = "also seen without the effect" if first <= off else "changes with the effect"
    shared = {"stock slowdown", "candidate slowdown"} <= first
    if shared and "excess candidate slowdown" not in first:
        detail = "shared slowdown, investigate the game. " + detail
    return 1, f"Repeatable {detail}. Result {cause}. Off: {', '.join(sorted(off)) or 'clear'}."
