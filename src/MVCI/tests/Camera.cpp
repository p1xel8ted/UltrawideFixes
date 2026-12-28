// Exercise the real hook without installing it or starting the game.
#include "../dllmain.cpp"
#include <cstring>

alignas(16) static BYTE view[128];
static BYTE gameView[sizeof view];
static int player, calls;

static void GameCamera(void* owner, BYTE* output, int stereo)
{
    if (owner != &player || output != view || stereo != 17)
    {
        fprintf(stderr, "Camera arguments changed\n");
        exit(1);
    }
    ++calls;
    memcpy(output, gameView, sizeof gameView);
}

static double VerticalDegrees(double horizontal, double aspect)
{
    const double halfDegree = acos(-1.0) / 360.0;
    return atan(tan(horizontal * halfDegree) / aspect) / halfDegree;
}

static void Check(int width, int height, float input, bool held, bool flat, double expected)
{
    g_windowWidth = width;
    g_windowHeight = height;
    g_flatScenes = flat;
    memset(gameView, 0xA4, sizeof gameView);
    memcpy(gameView + ViewAngle, &input, sizeof input);
    if (held) gameView[ViewLockedTo169] |= 1;

    calls = 0;
    ViewPointHook(&player, view, 17);
    float actual;
    memcpy(&actual, view + ViewAngle, sizeof actual);
    printf("Camera %dx%d held=%d flat=%d %.2f -> %.6f (expected %.6f), lock=%d, calls=%d\n",
        width, height, held, flat, input, actual, expected, view[ViewLockedTo169] & 1, calls);

    // The hook clears the lock even before the window has a height.
    if (!flat) gameView[ViewLockedTo169] &= ~1;
    bool framing = actual == input;
    if (expected != input)
    {
        const double before = VerticalDegrees(input, 16.0 / 9.0);
        const double after = VerticalDegrees(actual, double(width) / height);
        framing = fabs(actual - expected) < 0.00005 && fabs(after - before) < 0.00005;
        memcpy(gameView + ViewAngle, &actual, sizeof actual);
    }
    if (calls != 1 || !framing || memcmp(view, gameView, sizeof view))
    {
        fprintf(stderr, "MVCI camera regression at %dx%d\n", width, height);
        exit(1);
    }
}

int main()
{
    strcpy_s(g_logPath, "Camera.log");
    g_viewPoint = GameCamera;
    Check(0, 0, 40, true, false, 40);
    Check(1920, 1080, 40, true, false, 40);
    Check(5120, 1440, 40, true, false, 72.10478);
    Check(5120, 1440, 40, true, false, 72.10478);
    Check(5120, 1440, 65, false, false, 103.74732);
    Check(5120, 1440, 40, true, true, 40);
    Check(1920, 1200, 40, false, false, 40);
}
