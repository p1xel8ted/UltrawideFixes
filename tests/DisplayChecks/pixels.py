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
    fixed = plan.get("fixedClient")
    if "fixedClient" in plan and not size(fixed):
        raise ValueError("Specify fixedClient as a pair of positive pixel dimensions.")
    context = {k: plan[k] for k in ("scene", "pose", "quality", "effect")}
    if not all(isinstance(v, str) and v.strip() for v in context.values()):
        raise ValueError("Describe the scene, pose, settings and affected effect or buffer.")
    area = math.prod(high) / math.prod(low)

    def pair(enabled):
        costs = {}
        findings = set()
        resizes = set()
        clients = []
        expected = fixed
        for mode in ("stock", "candidate"):
            durations = []
            for target in (low, high):
                request = dict(context, mode=mode, target=target, enabled=enabled)
                if fixed is not None:
                    request["fixedClient"] = fixed.copy()
                observed = run(request)
                if (any(observed[k] != v for k, v in context.items()) or observed["mode"] != mode
                        or observed["enabled"] is not enabled or observed["focused"] is not True):
                    raise ValueError("Scene, pose, settings, effect, focus or fix state changed.")
                if not all(size(observed.get(k)) for k in ("client", "render", "capture")):
                    raise ValueError("Need measured client, internal render and capture sizes separately.")
                if observed["render"] != target:
                    raise ValueError(f"Requested {target}, actually rendered {observed['render']}.")
                client = observed["client"].copy()
                clients.append(client)
                if expected is not None and client != expected:
                    resizes.add(f"{mode} client {client} at render {target}, expected {expected}")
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
            # Older adapters already measure the window. Only stock can establish a fixed size.
            if mode == "stock" and fixed is None and clients[0] == clients[1]:
                expected = clients[0]
            # Flag a discontinuity, not the ordinary cost of shading more pixels.
            if costs[mode] >= 2 * area:
                findings.add(mode + " slowdown")
        if costs["candidate"] >= 2 * max(1, costs["stock"]):
            findings.add("excess candidate slowdown")
        return findings, resizes, clients

    first, windows, clients = pair(True)
    if fixed is not None:
        window = f"Required client {fixed}."
    elif clients[0] == clients[1]:
        window = f"Fixed stock client {clients[0]}."
    else:
        window = f"Variable stock client {clients[0]} to {clients[1]}. No fixed size assumed."
    if not first and not windows:
        return 0, f"Measured both render sizes with and without the fix. {window} No severe scaling change."
    print(window, flush=True)
    print("Repeat suspected change: " + ", ".join(sorted(first | windows)), flush=True)
    repeat, repeated_windows, repeated_clients = pair(True)
    # A resize changes the workload. Verify it independently before attributing any slowdown.
    if clients != repeated_clients:
        return 2, "Inconsistent client sizes between repeats. Review the recorded trials."
    if windows and windows == repeated_windows:
        return 1, "Repeated window size change: " + ", ".join(sorted(windows))
    if windows != repeated_windows or first != repeat:
        return 2, "Inconsistent repeats. Review the recorded trials."
    detail = ", ".join(sorted(first))
    if not any("slowdown" in item for item in first):
        return 1, "Repeated framing change: " + detail
    if plan.get("alwaysOn") is True:
        return 1, f"Repeatable {detail}. Effect cannot be disabled. Cause unverified."
    off, windows, off_clients = pair(False)
    repeat, repeated_windows, repeated_clients = pair(False)
    if off_clients != repeated_clients:
        return 2, f"Repeated {detail}. Inconsistent effect-off client sizes between repeats."
    if windows and windows == repeated_windows:
        return 1, f"Repeated {detail}. Effect-off window size changed twice: " + ", ".join(sorted(windows))
    if windows != repeated_windows or off != repeat or clients != off_clients:
        return 2, f"Repeated {detail}. Inconsistent effect-off controls."
    cause = "also seen without the effect" if first <= off else "changes with the effect"
    shared = {"stock slowdown", "candidate slowdown"} <= first
    if shared and "excess candidate slowdown" not in first:
        detail = "shared slowdown, investigate the game. " + detail
    return 1, f"Repeatable {detail}. Result {cause}. Off: {', '.join(sorted(off)) or 'clear'}."
