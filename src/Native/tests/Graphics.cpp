#include "../NativeGraphics.h"
#include <cassert>
#include <fstream>
#include <string>
#include <thread>

static void Check(NativeGraphics::Stage& stage, HRESULT result, bool supply = true)
{
    int object = 0;
    int* output = supply ? &object : nullptr;
    SetLastError(1234);
    {
        // Any read through a failed call's output parameter would fault.
        NativeGraphics::Attempt attempt(stage, result, FAILED(result) ? (int**)1 : &output);
        assert(attempt.usable == (SUCCEEDED(result) && supply));
        SetLastError(5678);
    }
    assert(GetLastError() == 1234);
}

static void CheckViewport(UINT active, bool adjust)
{
    struct Recorder
    {
        UINT count;
        int current, writes;
        void RSGetViewports(UINT* capacity, int* value)
        {
            if (*capacity > count) *capacity = count;
            for (UINT i = 0; i < *capacity; ++i) value[i] = current;
        }
        void RSSetViewports(UINT size, const int* value)
        {
            assert(size == 1 && count == 1);
            current = *value;
            ++writes;
        }
    } recorder{ active, 17, 0 };

    const bool changed = active == 1 && adjust;
    int draws = 0;
    NativeGraphics::DrawWithViewport<int>(&recorder, [&](int& value) {
        assert(active == 1 && value == 17);
        value = 42;
        return adjust;
    }, [&] {
        ++draws;
        assert(recorder.current == (changed ? 42 : 17));
        assert(recorder.writes == (changed ? 1 : 0));
    });
    assert(draws == 1 && recorder.current == 17 && recorder.writes == (changed ? 2 : 0));
}

int main()
{
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    CheckViewport(1, true);
    CheckViewport(1, false);
    CheckViewport(0, true);
    CheckViewport(2, true);
    CheckViewport(3, true);
    printf("Native viewport restoration passed (%zu-bit)\n", sizeof(void*) * 8);
    assert(!StartLog(nullptr));
    NativeGraphics::Stage device("Device"), context("Context");
    Check(device, DXGI_ERROR_UNSUPPORTED); // No log available yet.
    Check(device, S_OK);
    assert(fopen_s(&g_sessionLog, "graphics.log", "w") == 0);
    Check(device, S_OK);
    Check(device, S_FALSE, false);
    Check(device, DXGI_STATUS_OCCLUDED);
    Check(device, DXGI_STATUS_NO_REDIRECTION);
    assert(ftell(g_sessionLog) == 0);
    assert(!NativeGraphics::failureName(DXGI_STATUS_OCCLUDED));
    assert(!NativeGraphics::failureName(DXGI_STATUS_NO_REDIRECTION));

    std::thread callers[4];
    for (auto& thread : callers)
        thread = std::thread([&] {
            for (int i = 0; i < 25; ++i) Check(device, DXGI_ERROR_UNSUPPORTED);
        });
    for (auto& thread : callers) thread.join();
    Check(device, (HRESULT)0x987A0004); // Same low bits, different full result.
    Check(device, E_INVALIDARG);
    Check(device, DXGI_ERROR_INVALID_CALL);
    Check(device, E_FAIL); // The fifth distinct failure is suppressed.
    Check(context, DXGI_ERROR_UNSUPPORTED);
    const auto before = ftell(g_sessionLog);
    Check(device, S_OK, false);
    assert(ftell(g_sessionLog) == before);
    Check(device, S_OK);
    Check(device, S_OK);
    Check(context, S_OK);
    fclose(g_sessionLog);
    g_sessionLog = nullptr;

    std::ifstream log("graphics.log");
    std::string line;
    for (auto expected : {
        "Device attempt failed: DXGI_ERROR_UNSUPPORTED (0x887A0004)",
        "Device attempt failed: 0x987A0004",
        "Device attempt failed: E_INVALIDARG (0x80070057)",
        "Device attempt failed: DXGI_ERROR_INVALID_CALL (0x887A0001)",
        "Context attempt failed: DXGI_ERROR_UNSUPPORTED (0x887A0004)",
        "Device succeeded after an earlier failure",
        "Context succeeded after an earlier failure" })
    {
        assert(std::getline(log, line));
        assert(line.substr(line.find("] ") + 2) == expected);
    }
    assert(!std::getline(log, line));
    printf("Native graphics diagnostics passed (%zu-bit)\n", sizeof(void*) * 8);
}
