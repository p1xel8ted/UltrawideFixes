#pragma once

static Target picturePaint = { "picture drawing", "48 89 5C 24 ? 55 56 57 41 54 41 56 48 8D 6C 24 ? 48 81 EC F0 00 00 00 48 8B 05 ? ? ? ? 48 33 C4 48 89 45 ? 48 8B 81" };

// What a picture is filled with.
struct Brush
{
    BYTE* data;
    float* Color() const { return &At<float>(data, 0x20); }
    float* Part() const { return &At<float>(data, 0x58); }      // left, top, right and bottom of the part that is shown
    BYTE& PartUsed() const { return At<BYTE>(data, 0x68); }
    BYTE& Style() const { return At<BYTE>(data, 0x6C); }

    static constexpr int Size = 0x88;
    static constexpr BYTE Plain = 3;
};

typedef int (*PaintFn)(BYTE*, void*, const Geometry*, void*, void*, int, void*, bool);
static PaintFn paintPicture;
static int brushAt;

// Fills the screen beside a video that is shown whole. Solid videos get black. See-through ones have shading
// that runs off the edge of the picture, so the last line of it is carried on. It is tinted black, or letters
// that cross the edge would leave white streaks.
static int PaintPicture(BYTE* picture, void* arguments, const Geometry* at, void* cut, void* list, int layer, void* style, bool on)
{
    const int result = paintPicture(picture, arguments, at, cut, list, layer, style, on);
    if (picture != shownVideo.picture) return result;
    const Video video = shownVideo;
    shownVideo = {};

    BYTE*& filling = At<BYTE*>(picture, brushAt);
    const Brush own{ filling };
    const bool decidedElsewhere = At<int>(picture, brushAt + 0x18) != 0;
    if (!own.data || decidedElsewhere || own.Style() != Brush::Plain || own.PartUsed())
    {
        LogOnce(video.user, "video is not drawn as expected, its sides are left alone");
        return result;
    }

    alignas(8) static BYTE blackData[Brush::Size];
    const Brush black{ blackData };
    At<void*>(blackData, 0) = At<void*>(own.data, 0);
    black.Color()[3] = 1;
    black.Style() = Brush::Plain;

    const Middle middle;
    const Span span(*at);
    const auto fill = [&](float left, float right, float top, float bottom, float x, float y)
    {
        if (right - left < 1 || bottom - top < 1) return;
        Geometry strip = *at;
        SetSides(strip, left, right, at->scale);
        SetEnds(strip, top, bottom, at->scale);
        if (video.seeThrough)
        {
            const float part[4] = { x < 0 ? 0 : x, y < 0 ? 0 : y, x < 0 ? 1 : x, y < 0 ? 1 : y };
            memcpy(own.Part(), part, sizeof(part));
            own.PartUsed() = 1;
            memset(own.Color(), 0, 3 * sizeof(float));
        }
        else filling = black.data;
        paintPicture(picture, arguments, &strip, cut, list, layer, style, on);
    };
    float before[4], colour[3];
    memcpy(before, own.Part(), sizeof(before));
    memcpy(colour, own.Color(), sizeof(colour));
    fill(0, span.left, span.top, span.bottom, .002f, -1);
    fill(span.right, middle.width, span.top, span.bottom, .998f, -1);
    fill(0, middle.width, 0, span.top, -1, .002f);
    fill(0, middle.width, span.bottom, middle.height, -1, .998f);
    filling = own.data;
    memcpy(own.Part(), before, sizeof(before));
    memcpy(own.Color(), colour, sizeof(colour));
    own.PartUsed() = 0;
    LogOnce(video.user, video.seeThrough ? "see-through video, its shading carried on to the edges of the screen"
        : "video, black beside it");
    return result;
}

static bool InstallVideos(const char* name)
{
    if (Found(picturePaint)) brushAt = At<int>(picturePaint.at, 41);
    return InstallFeature(name, { Require("HUD and menu width", arrangeFree != nullptr),
        Require("picture filling", brushAt > 0 && brushAt < 0x1000), Detour(picturePaint, &PaintPicture, &paintPicture) });
}
