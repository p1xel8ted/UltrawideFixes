#pragma once
#include <vector>
#include <winver.h>
#pragma comment(lib, "version.lib")

namespace NativeModuleInfo
{
    struct Rule { const char* kind; const char* value; const char* label; };
    static const Rule rules[] = {
#include "ModuleRules.inc"
    };

    static const char* Location(const wchar_t* path)
    {
        wchar_t game[MAX_PATH], system[MAX_PATH], wow[MAX_PATH];
        const wchar_t* slash = wcsrchr(path, L'\\');
        if (!slash) return "other";
        const size_t length = slash - path;
        DWORD n = GetModuleFileNameW(nullptr, game, MAX_PATH);
        if (n && n < MAX_PATH && wcsrchr(game, L'\\') == game + length && !_wcsnicmp(path, game, length))
            return "game";
        if ((GetSystemDirectoryW(system, MAX_PATH) == length && !_wcsnicmp(path, system, length)) ||
            (GetSystemWow64DirectoryW(wow, MAX_PATH) == length && !_wcsnicmp(path, wow, length)))
            return "system";
        return "other";
    }

    struct Details
    {
        char product[512] = "unknown";
        char version[64] = "unknown";

        explicit Details(const wchar_t* path)
        {
            DWORD ignored;
            DWORD size = GetFileVersionInfoSizeW(path, &ignored);
            if (!size || size > 4 * 1024 * 1024) return;
            std::vector<BYTE> data(size);
            if (!GetFileVersionInfoW(path, 0, size, data.data())) return;
            UINT bytes;
            VS_FIXEDFILEINFO* fixed;
            if (VerQueryValueW(data.data(), L"\\", (void**)&fixed, &bytes) && bytes >= sizeof(*fixed))
                sprintf_s(version, "%u.%u.%u.%u", HIWORD(fixed->dwFileVersionMS), LOWORD(fixed->dwFileVersionMS),
                          HIWORD(fixed->dwFileVersionLS), LOWORD(fixed->dwFileVersionLS));
            struct Translation { WORD language, code; };
            Translation* translations;
            if (!VerQueryValueW(data.data(), L"\\VarFileInfo\\Translation", (void**)&translations, &bytes)) return;
            for (UINT i = 0; i < bytes / sizeof(Translation); ++i)
            {
                wchar_t key[80];
                swprintf_s(key, L"\\StringFileInfo\\%04x%04x\\ProductName", translations[i].language, translations[i].code);
                wchar_t* value;
                UINT count;
                if (!VerQueryValueW(data.data(), key, (void**)&value, &count) || count < 2 || count > 128 ||
                    value[count - 1] || wcspbrk(value, L"\\/\r\n\t:")) continue;
                WideCharToMultiByte(CP_UTF8, 0, value, -1, product, sizeof(product), nullptr, nullptr);
                break;
            }
        }
    };

    static bool Contains(const char* text, const char* part)
    {
        for (; *text; ++text)
            if (!_strnicmp(text, part, strlen(part))) return true;
        return false;
    }

    static const char* Match(const char* name, const char* product)
    {
        for (const auto& rule : rules)
            if (rule.kind[0] == 't' && (Contains(name, rule.value) || Contains(product, rule.value)))
                return rule.label;
        for (const auto& rule : rules)
            if (rule.kind[0] == 'n' && !_stricmp(name, rule.value)) return rule.label;
        return nullptr;
    }
}
