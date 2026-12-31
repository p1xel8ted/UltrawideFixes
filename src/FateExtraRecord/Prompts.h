#pragma once

// The interact key only works on things inside the middle 16:9 of the screen. That shape is a number typed into the
// game's own script, so it is changed there.
static bool promptsReady;

static float* FindPromptShape(BYTE* type)
{
    for (int i = 0; type && i < 32; ++i, type = At<BYTE*>(type, 0x40))
    {
        BYTE* function = At<BYTE*>(type, 0x48);
        for (int k = 0; function && k < 4096; ++k, function = At<BYTE*>(function, 0x28))
        {
            if (!Named(function, "IsIconInScreen")) continue;
            BYTE* const script = At<BYTE*>(function, 0x60);
            const int length = At<int>(function, 0x68);
            float* found = nullptr;
            // Set a local value to a typed-in number. The others in here are all set to nothing.
            for (int at = 0; script && at + 23 <= length; ++at)
            {
                if (script[at] != 0x0F || script[at + 9] != 0 || script[at + 18] != 0x1E) continue;
                float* const number = reinterpret_cast<float*>(script + at + 19);
                if (!(*number > .5f && *number < 20)) continue;
                if (found) return nullptr;
                found = number;
            }
            return found;
        }
    }
    return nullptr;
}

static void WidenPrompts(BYTE* controller)
{
    static BYTE *lastController, *lastType;
    static float* shape;
    if (!promptsReady || !controller || screenWidth <= 0 || screenHeight <= 0) return;
    BYTE* const type = ClassOf(controller);
    if (controller != lastController || type != lastType)
    {
        lastController = controller;
        lastType = type;
        shape = FindPromptShape(type);
        int length = 0;
        const char* name = NameOf(type, length);
        Log("Interact key: player \"%.*s\" %s.", name ? length : 0, name ? name : "",
            shape ? "has the screen shape check" : "has no screen shape check, nothing changed");
    }
    const float screen = float(screenWidth) / screenHeight;
    if (!shape || *shape == screen) return;
    Log("Interact key: screen shape %.3f changed to %.3f.", *shape, screen);
    *shape = screen;
}

static bool InstallPrompts(const char* name)
{
    promptsReady = InstallFeature(name, { Require("player view hook", getView != nullptr), Require("name table", FindNames()) });
    return promptsReady;
}
