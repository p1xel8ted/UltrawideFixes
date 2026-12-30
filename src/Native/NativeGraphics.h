#pragma once
#include "NativeLog.h"

namespace NativeGraphics
{
    // Only replace a single active viewport. A false adjustment leaves the set intact.
    template<class Viewport, class Context, class Adjust, class Draw>
    inline void DrawWithViewport(Context* context, Adjust adjust, Draw draw)
    {
        // D3D11 can report only as many viewports as fit in the buffer.
        // Two slots distinguish exactly one from any larger set in one call.
        Viewport current[2];
        UINT count = 2;
        context->RSGetViewports(&count, current);
        if (count == 1)
        {
            Viewport temporary = current[0];
            if (adjust(temporary))
            {
                context->RSSetViewports(1, &temporary);
                draw();
                context->RSSetViewports(1, current);
                return;
            }
        }
        draw();
    }

    // A success and a failure can have the same facility and low 16 bits.
    inline const char* failureName(HRESULT result)
    {
        switch (result)
        {
        case E_INVALIDARG: return "E_INVALIDARG";
        case E_OUTOFMEMORY: return "E_OUTOFMEMORY";
        case E_FAIL: return "E_FAIL";
        case E_NOINTERFACE: return "E_NOINTERFACE";
        case DXGI_ERROR_INVALID_CALL: return "DXGI_ERROR_INVALID_CALL";
        case DXGI_ERROR_UNSUPPORTED: return "DXGI_ERROR_UNSUPPORTED";
        case DXGI_ERROR_DEVICE_REMOVED: return "DXGI_ERROR_DEVICE_REMOVED";
        case DXGI_ERROR_DEVICE_HUNG: return "DXGI_ERROR_DEVICE_HUNG";
        case DXGI_ERROR_DEVICE_RESET: return "DXGI_ERROR_DEVICE_RESET";
        case DXGI_ERROR_SDK_COMPONENT_MISSING: return "DXGI_ERROR_SDK_COMPONENT_MISSING";
        default: return nullptr;
        }
    }

    // Keep one stage per setup call for the life of the fix. A driver may
    // reject several configurations before the game finds one it can use.
    class Stage
    {
        const char* name;
        SRWLOCK lock = SRWLOCK_INIT;
        HRESULT seen[4]{};
        unsigned count = 0;
        bool recovered = false;

        void report(HRESULT result, bool usable)
        {
            if (!g_sessionLog && !g_logPath[0]) return;
            AcquireSRWLockExclusive(&lock);
            if (FAILED(result) && count < _countof(seen))
            {
                unsigned i = 0;
                while (i < count && seen[i] != result) ++i;
                if (i == count)
                {
                    seen[count++] = result;
                    const char* label = failureName(result);
                    if (label) Log("%s attempt failed: %s (0x%08lX)", name, label, (ULONG)result);
                    else Log("%s attempt failed: 0x%08lX", name, (ULONG)result);
                }
            }
            else if (usable && count && !recovered)
            {
                recovered = true;
                Log("%s succeeded after an earlier failure", name);
            }
            ReleaseSRWLockExclusive(&lock);
        }
        friend class Attempt;

    public:
        explicit Stage(const char* operation) : name(operation) {}
        Stage(const Stage&) = delete;
        Stage& operator=(const Stage&) = delete;
    };

    // Construct immediately after the original call. Restore its last error
    // even when successful setup does more work before returning to the game.
    class Attempt
    {
        const DWORD error = GetLastError();

    public:
        const bool usable;

        template<class T>
        Attempt(Stage& stage, HRESULT result, T** output)
            : usable(SUCCEEDED(result) && output && *output)
        {
            stage.report(result, usable);
        }
        ~Attempt() { SetLastError(error); }
    };
}
