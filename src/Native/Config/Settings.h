#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>
#include <algorithm>

namespace NativeConfig
{
    enum class Kind { Boolean, Integer, Decimal, Choice, Aspect, Text, Width };

    struct Setting
    {
        const char *section, *key, *label, *fallback;
        Kind kind;
        float low, high;
        const char* options;
        bool live;
        const char* hint;
        const char* detail = "";
        int parent = -1;
        bool experimental = false;
        const char* shortcut = "";
        const char* heading = "";
    };

    inline std::wstring wide(const char* text)
    {
        int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, nullptr, 0);
        if (!size) return {};
        std::wstring buffer(size, 0);
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, &buffer[0], size);
        buffer.pop_back();
        return buffer;
    }

    inline bool number(const std::string& part, bool decimal, double low, double high)
    {
        if (part.empty()) return false;
        const char* first = part.c_str();
        char* end;
        const double value = strtod(first, &end);
        return end != first && !*end && std::isfinite(value) && value >= low && value <= high &&
               part.find_first_not_of(decimal ? "-0123456789." : "-0123456789") == std::string::npos;
    }

    inline bool valid(const Setting& setting, const std::string& text)
    {
        if (text.size() >= 128 || text.find_first_of("\r\n") != std::string::npos) return false;
        const auto kind = setting.kind;
        if (kind == Kind::Integer) return number(text, false, setting.low, setting.high);
        if (kind == Kind::Decimal)
            return number(text, true, std::nextafterf(setting.low, -INFINITY),
                          std::nextafterf(setting.high, INFINITY));
        if (kind == Kind::Boolean) return text == "0" || text == "1";
        if (kind == Kind::Text)
        {
            if (!_stricmp(setting.key, "BattleFPS"))
                return !_stricmp(text.c_str(), "Unlimited") || (text.size() <= 3 && number(text, false, 61, 500));
            if (!_stricmp(setting.key, "LobbyFPS"))
                return !_stricmp(text.c_str(), "Unlimited") || (text.size() < 32 && number(text, false, 30, 1000));
            if (!_stricmp(setting.key, "FrameRateLimit"))
                return !_stricmp(text.c_str(), "Unlimited") || number(text, false, 0, INT_MAX);
            if (_stricmp(setting.key, "WindowSize") || text.empty()) return true;
            auto x = text.find('x');
            return x != std::string::npos && text.size() < 32 &&
                number(text.substr(0, x), false, 640, 30000) && number(text.substr(x+1), false, 360, 30000);
        }
        if (text.find('|') != std::string::npos || text.empty()) return false;
        if (("|" + std::string(setting.options) + "|").find("|" + text + "|") != std::string::npos)
            return true;
        if (kind != Kind::Aspect) return false;
        auto colon = text.find(':');
        if (colon == std::string::npos || text.size() >= 32) return false;
        bool decimal = _stricmp(setting.key, "Aspect") != 0;
        if (!decimal && (colon > 6 || text.size() - colon > 7)) return false;
        return number(text.substr(0, colon), decimal, 0.001, 999999) &&
               number(text.substr(colon+1), decimal, 0.001, 999999);
    }

    struct Field
    {
        const Setting& spec;
        std::vector<std::string> choices;
        char value[128]{};
        std::string initial;
        bool editing = false, custom = false, pending = false;

        explicit Field(const Setting& setting) : spec(setting)
        {
            std::string list = spec.options;
            while (!list.empty())
            {
                auto end = list.find('|');
                choices.push_back(list.substr(0, end));
                if (end == std::string::npos) break;
                list.erase(0, end + 1);
            }
        }

        // Never remove a saved ratio from the model or the INI on resize.
        bool offers(const char* option, SIZE client) const
        {
            if (spec.kind != Kind::Width || !_stricmp(option, "Auto")) return true;
            char* end;
            const double w = strtod(option, &end);
            if (*end != ':' || !(w > 0)) return false;
            const double h = strtod(end + 1, &end);
            return !*end && h > 0 && client.cx > 0 && client.cy > 0 && w * client.cy <= h * client.cx;
        }

        void read(const wchar_t* file, bool startup = false)
        {
            wchar_t data[129]{};
            // Older Granblue INIs lack this key. The game keeps its original rate until set.
            const char* missing = !_stricmp(spec.key, "LobbyFPS") ? "30" : spec.fallback;
            // MVCI used Training keys before smoothing was available in other modes.
            wchar_t legacy[32]{};
            auto fallback = wide(missing);
            if (!_stricmp(spec.key, "BattleFPS") || !_stricmp(spec.key, "BattleVSync"))
            {
                GetPrivateProfileStringW(wide(spec.section).c_str(),
                    !_stricmp(spec.key, "BattleFPS") ? L"TrainingFPS" : L"TrainingVSync",
                    fallback.c_str(), legacy, _countof(legacy), file);
                fallback = legacy;
            }
            auto length = GetPrivateProfileStringW(wide(spec.section).c_str(), wide(spec.key).c_str(),
                fallback.c_str(), data, _countof(data), file);
            if (length == _countof(data)-1 || !WideCharToMultiByte(CP_UTF8, 0, data, -1, value,
                                                                  sizeof(value), nullptr, nullptr))
                strcpy_s(value, spec.fallback);
            if (startup) initial = value;
            pending = !spec.live && initial != value;
        }
    };

    // Write only the edited key. The game may also write hotkeys or internal state.
    struct Model
    {
        std::wstring file;
        std::vector<Field> fields;
        std::string message;
        bool error = false;
        ULONGLONG nextRead = 0;
        FILETIME lastWrite{};

        Model(const wchar_t* path, const Setting* settings) : file(path)
        {
            for (; settings->key; ++settings)
            {
                fields.emplace_back(*settings);
                fields.back().read(path, true);
            }
        }

        bool restart() const
        {
            return std::any_of(fields.begin(), fields.end(), [](const Field& f) { return f.pending; });
        }

        const Setting* blockedBy(const Field& field) const
        {
            for (int i = field.spec.parent; i >= 0; i = fields[i].spec.parent)
                if (strcmp(fields[i].value, "1")) return &fields[i].spec;
            return nullptr;
        }

        void refresh(bool force = false)
        {
            auto now = GetTickCount64();
            if (!force && now < nextRead) return;
            nextRead = now + 500;
            WIN32_FILE_ATTRIBUTE_DATA info{};
            GetFileAttributesExW(file.c_str(), GetFileExInfoStandard, &info);
            if (!force && CompareFileTime(&lastWrite, &info.ftLastWriteTime) == 0) return;
            for (auto& field : fields)
            {
                if (field.editing) continue;
                field.read(file.c_str());
            }
            lastWrite = info.ftLastWriteTime;
        }

        bool save(Field& field, const char* text)
        {
            const auto& s = field.spec;
            error = true;
            if (!valid(s, text))
            {
                message = s.kind == Kind::Aspect ? "Enter a ratio like 21:9" : "Check the value for " + std::string(s.label);
                field.read(file.c_str());
                return false;
            }
            std::string requested(text);
            DWORD flags = GetFileAttributesW(file.c_str());
            if ((flags != INVALID_FILE_ATTRIBUTES &&
                 (flags & (FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) ||
                !WritePrivateProfileStringW(wide(s.section).c_str(), wide(s.key).c_str(),
                                            wide(text).c_str(), file.c_str()))
            {
                message = "Couldn't save the INI file";
                field.read(file.c_str());
                return false;
            }
            field.read(file.c_str());
            if (field.value != requested)
            {
                message = "Couldn't verify the saved value";
                return false;
            }
            error = false;
            message = "Saved";
            return true;
        }

        void reset()
        {
            for (auto& field : fields)
            {
                field.custom = false;
                field.read(file.c_str());
                if (strcmp(field.value, field.spec.fallback) && !save(field, field.spec.fallback)) return;
            }
            message = "Defaults restored";
            error = false;
        }
    };
}
