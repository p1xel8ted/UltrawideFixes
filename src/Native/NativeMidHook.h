// Include after NativeFix.h in the translation unit owning the scan and log.
#pragma once
#pragma push_macro("min")
#pragma push_macro("max")
#undef min
#undef max
#include <safetyhook/mid_hook.hpp>
#include <Zydis/Zydis.h>
#include <algorithm>
#include <cctype>
#include <string>
#pragma pop_macro("max")
#pragma pop_macro("min")

class NativeMidHook final
{
    safetyhook::MidHook hook;
    std::string name;
    unsigned long long rva = 0;

    static const char* Reason(const safetyhook::MidHook::Error& error)
    {
        if (error.type == safetyhook::MidHook::Error::BAD_ALLOCATION) return "stub allocation failed";
        using Error = safetyhook::InlineHook::Error;
        switch (error.inline_hook_error.type)
        {
        case Error::BAD_ALLOCATION: return "trampoline allocation failed";
        case Error::FAILED_TO_DECODE_INSTRUCTION: return "instruction decode failed";
        case Error::SHORT_JUMP_IN_TRAMPOLINE: return "short jump in trampoline";
        case Error::IP_RELATIVE_INSTRUCTION_OUT_OF_RANGE: return "relative operand out of range";
        case Error::UNSUPPORTED_INSTRUCTION_IN_TRAMPOLINE: return "unsupported instruction in trampoline";
        case Error::FAILED_TO_UNPROTECT: return "cannot change code protection";
        case Error::NOT_ENOUGH_SPACE: return "not enough space for jump";
        default: return "unknown SafetyHook error";
        }
    }

    // The scanner supplies an instruction-aligned anchor. Recheck literal bytes in case
    // another feature has already changed this site since the shared scan.
    static size_t MatchLength(const Target& target, size_t available)
    {
        size_t n = 0;
        bool literal = false;
        const char* p = target.bytes;
        while (p && *p)
        {
            p += strspn(p, " \t\r\n");
            if (!*p) break;
            if (n >= available) return 0;
            size_t len = strcspn(p, " \t\r\n");
            if (*p == '?')
            {
                if (len > 2 || (len == 2 && p[1] != '?')) return 0;
            }
            else
            {
                if (len != 2 || !isxdigit((unsigned char)p[0]) || !isxdigit((unsigned char)p[1])
                    || strtoul(p, nullptr, 16) != target.at[n]) return 0;
                literal = true;
            }
            n++;
            p += len;
        }
        return literal ? n : 0;
    }

    static bool Boundary(const BYTE* at, size_t offset, size_t length)
    {
        ZydisDecoder decoder;
#ifdef _WIN64
        auto status = ZydisDecoderInit(&decoder, ZYDIS_MACHINE_MODE_LONG_64, ZYDIS_STACK_WIDTH_64);
#else
        auto status = ZydisDecoderInit(&decoder, ZYDIS_MACHINE_MODE_LEGACY_32, ZYDIS_STACK_WIDTH_32);
#endif
        if (!ZYAN_SUCCESS(status)) return false;
        for (size_t pos = 0; pos < length;)
        {
            ZydisDecodedInstruction instruction;
            if (!ZYAN_SUCCESS(ZydisDecoderDecodeInstruction(&decoder, nullptr, at + pos, length - pos, &instruction)))
                return false;
            if (pos == offset) return true;
            if (pos > offset) return false;
            pos += instruction.length;
        }
        return false;
    }

public:
    NativeMidHook() = default;
    NativeMidHook(const NativeMidHook&) = delete;
    NativeMidHook& operator=(const NativeMidHook&) = delete;

    [[nodiscard]] bool Install(const Target& target, ptrdiff_t offset, safetyhook::MidHookFn callback)
    {
        auto reject = [&](const char* reason) {
            Log("Mid-hook \"%s\" (matches=%d, offset %td) skipped: %s",
                target.name ? target.name : "unnamed", target.matches, offset, reason);
            return false;
        };
        if (hook.target()) return reject("owner already in use");
        if (!Found(target)) return reject("exactly one match required");
        if (!callback || !target.name || !target.at || target.inData || offset < 0)
            return reject("invalid callback, code target or offset");

        const uintptr_t start = uintptr_t(target.at) - uintptr_t(g_base);
        if (!g_base || start >= g_imageSize) return reject("outside module");
        MEMORY_BASIC_INFORMATION region{};
        if (!VirtualQuery(target.at, &region, sizeof(region)) || region.State != MEM_COMMIT
            || (region.Protect & PAGE_GUARD)
            || !(region.Protect & (PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)))
            return reject("expected readable executable memory");

        const size_t available = std::min<size_t>(g_imageSize - start,
            region.RegionSize - (uintptr_t(target.at) - uintptr_t(region.BaseAddress)));
        const size_t length = MatchLength(target, available);
        if (!length) return reject("invalid pattern or bytes changed since scan");
        const size_t skip = size_t(offset);
        // SafetyHook may decode 15 bytes at the final byte of a 14-byte x64 jump.
        if (skip >= length || length - skip < 5 || available - skip < 28)
            return reject("offset or jump outside pattern or insufficient readable code");
        if (!Boundary(target.at, skip, length)) return reject("not a complete instruction boundary");

        name = target.name;
        rva = start + skip;
        using Mid = safetyhook::MidHook;
        auto pending = Mid::create(target.at + skip, callback, Mid::StartDisabled);
        if (!pending)
        {
            Log("Mid-hook \"%s\" at +0x%llX creation failed: %s", name.c_str(), rva, Reason(pending.error()));
            return false;
        }
        if (pending->original_bytes().size() > length - skip)
            return reject("extend pattern to cover displaced instructions");
        if (auto result = pending->enable(); !result)
        {
            Log("Mid-hook \"%s\" at +0x%llX enable failed: %s", name.c_str(), rva, Reason(result.error()));
            return false;
        }
        hook = std::move(*pending);
        Log("Mid-hook \"%s\" at +0x%llX set (1 match, %zu bytes)", name.c_str(), rva, hook.original_bytes().size());
        return true;
    }

    [[nodiscard]] bool Uninstall()
    {
        if (!hook.target()) return true;
        if (auto result = hook.disable(); !result)
        {
            Log("Mid-hook \"%s\" at +0x%llX disable failed: %s", name.c_str(), rva, Reason(result.error()));
            return false;
        }
        const auto& bytes = hook.original_bytes();
        if (memcmp(hook.target(), bytes.data(), bytes.size()) != 0)
        {
            Log("Mid-hook \"%s\" at +0x%llX removal failed: original bytes differ", name.c_str(), rva);
            return false;
        }
        hook.reset();
        Log("Mid-hook \"%s\" at +0x%llX removed", name.c_str(), rva);
        return true;
    }
};

#if __has_include("NativeFeature.h")
// Keep this descriptor alive for InstallFeature, and its owner for the feature's lifetime.
struct NativeMidChange
{
    NativeMidHook& owner;
    const Target& target;
    ptrdiff_t offset;
    safetyhook::MidHookFn callback;

    NativeChange Change() &
    {
        return { target.name, Found(target) && !target.inData && offset >= 0 && callback, this,
            [](void* context) {
                auto& step = *static_cast<NativeMidChange*>(context);
                return step.owner.Install(step.target, step.offset, step.callback);
            },
            [](void* context) { return static_cast<NativeMidChange*>(context)->owner.Uninstall(); } };
    }
};
#endif
