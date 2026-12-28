#include "../../MVCI/Host.h"
#include "../../MVCI/minhook/include/MinHook.h"
#include "../NativeFix.h"

static bool Activate(void* count)
{
    ++*static_cast<int*>(count);
    return true;
}

static bool Undo(void*)
{
    return true;
}

int main(int argc, char** argv)
{
    puts("started");
    fflush(stdout);
    if (argc != 2) return 1;
    strcpy_s(g_logPath, "preflight.log");
    BYTE data[] = { 0xAA, 0xBB };
    if (!strcmp(argv[1], "missing")) data[0] = 0;
    Target target = { "fixture", "AA BB" };
    CountMatches(target, data, data + sizeof(data));
    int count = 0;
    const bool allowed = IsMVCIHost();
    const bool installed = allowed && InstallFeature("host fixture", {
        Require(target), { "activation", true, &count, Activate, Undo }
    });
    printf("completed evidence=%d allowed=%d installed=%d count=%d\n",
        Found(target), allowed, installed, count);
}
