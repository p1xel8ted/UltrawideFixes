#pragma once

// The title screen darkens its right side with two sheets that hang in front of the scene. They end
// just past the 16:9 picture. The game sets their size and shading from these values every frame.
struct Sheet
{
    static constexpr int Size = 0x2E5;
    static constexpr float Longer = 4, Moved = (1 - Longer) / (2 * Longer);

    BYTE* actor;
    BYTE& Type() const { return At<BYTE>(actor, 0x238); }
    float& Length() const { return At<float>(actor, 0x23C); }
    float& Width() const { return At<float>(actor, 0x240); }
    float& Shading() const { return At<float>(actor, 0x270); }
    float& Shift() const { return At<float>(actor, 0x274); }
    BYTE* Texture() const { return At<BYTE*>(actor, 0x280); }

    // A plain sheet shaded from one end to the other, as the game made it.
    bool Untouched() const
    {
        return Type() == 1 && !Texture() && Shift() == 0 && Length() > 0 && Length() < 100 && Width() > 0 &&
            Width() < 100 && Shading() > 0 && Shading() < 100;
    }

    // It grows from its middle, so the shading is moved back to where it was.
    void Lengthen() const
    {
        Length() *= Longer;
        Width() *= Longer;
        Shading() *= Longer;
        Shift() = Moved;
    }
};

static void ExtendTitle(BYTE* camera)
{
    BYTE* level = OuterOf(camera);
    if (!level || !Named(OuterOf(level), "MAP_GameFlow_Title")) return;
    BYTE** actors = At<BYTE**>(level, 0x98);
    for (int i = 0, count = actors ? At<int>(level, 0xA0) : 0; i < count; ++i)
    {
        BYTE* type = ClassOf(actors[i]);
        if (!Named(type, "BP_Gradient_C")) continue;
        const Sheet sheet{ actors[i] };
        const bool known = At<int>(type, 0x58) == Sheet::Size;
        if (known && sheet.Shift() == Sheet::Moved) continue;
        if (!known || !sheet.Untouched())
        {
            static bool logged;
            if (!logged) Log("Title screen: a dark sheet is not as expected (%d bytes), left alone.", At<int>(type, 0x58));
            logged = true;
            continue;
        }
        const float length = sheet.Length(), width = sheet.Width();
        sheet.Lengthen();
        Log("Title screen: dark sheet made larger, %.1f by %.1f to %.1f by %.1f, shading kept in place.",
            length, width, sheet.Length(), sheet.Width());
    }
}
