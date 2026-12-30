#pragma once
#include "Settings.h"
#include <imgui.h>

namespace NativeConfig
{
    #include <GameSettings.inc>
    using namespace ImGui;
    constexpr char Website[] = "https://p1xel8ted.github.io/";

    struct Panel
    {
        Model& model;
        float unit;
        ImFont* bold = nullptr;
        bool confirming = false;
        int height = 0;
        const ImVec4 accent{0.38f, 0.91f, 0.79f, 1};
        const ImVec4 muted{0.65f, 0.72f, 0.78f, 1};

        Panel(Model& data, float scale) : model(data), unit(scale)
        {
            auto& io = GetIO();
            io.IniFilename = io.LogFilename = nullptr;
            io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
            char dir[MAX_PATH]{};
            if (GetWindowsDirectoryA(dir, MAX_PATH) < MAX_PATH && *dir)
            {
                auto load = [&](const char* name) -> ImFont* {
                    auto path = std::string(dir) + "\\Fonts\\" + name;
                    if (GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES) return nullptr;
                    return io.Fonts->AddFontFromFileTTF(path.c_str(), 19 * unit);
                };
                if (load("segoeui.ttf")) bold = load("seguisb.ttf");
            }
            auto& style = GetStyle();
            style.WindowPadding = {22, 17};
            style.ItemSpacing = {10, 8};
            style.FramePadding = {10, 6};
            style.FrameRounding = style.PopupRounding = style.GrabRounding = 5;
            style.WindowBorderSize = 0;
            style.ScrollbarSize = 10;
            style.GrabMinSize = 12;
            style.ScaleAllSizes(unit);
            style.FontSizeBase = 19 * unit;
            auto& c = style.Colors;
            c[ImGuiCol_WindowBg] = {0.068f,0.087f,0.115f,1};
            c[ImGuiCol_PopupBg] = {0.102f,0.137f,0.173f,1};
            c[ImGuiCol_Text] = {0.94f,0.96f,0.98f,1};
            c[ImGuiCol_TextDisabled] = muted;
            c[ImGuiCol_Border] = c[ImGuiCol_Separator] = {0.20f,0.26f,0.32f,1};
            c[ImGuiCol_FrameBg] = c[ImGuiCol_Button] = {0.145f,0.191f,0.24f,1};
            c[ImGuiCol_FrameBgHovered] = c[ImGuiCol_ButtonHovered] = {0.20f,0.27f,0.34f,1};
            c[ImGuiCol_Header] = c[ImGuiCol_ButtonActive] = {0.094f,0.31f,0.30f,1};
            c[ImGuiCol_HeaderHovered] = c[ImGuiCol_HeaderActive] = c[ImGuiCol_FrameBgActive] = {0.12f,0.37f,0.36f,1};
            c[ImGuiCol_SliderGrab] = c[ImGuiCol_NavCursor] = c[ImGuiCol_CheckMark] = accent;
            c[ImGuiCol_TextLink] = accent;
            c[ImGuiCol_SliderGrabActive] = {0.78f,1,0.96f,1};
        }

        void text(Field& field)
        {
            SetNextItemWidth(-1);
            bool enter = InputText("##editor", field.value, sizeof(field.value), ImGuiInputTextFlags_EnterReturnsTrue);
            field.editing = IsItemActive();
            if (enter || IsItemDeactivatedAfterEdit())
            {
                if (model.save(field, field.value)) field.custom = false;
                field.editing = false;
            }
        }

        void control(Field& field, float width)
        {
            const auto& s = field.spec;
            char value[64];
            SetNextItemWidth(width);
            if (s.kind == Kind::Boolean)
            {
                bool on = !strcmp(field.value, "1");
                if (Checkbox(on ? "On###toggle" : "Off###toggle", &on)) model.save(field, on ? "1" : "0");
            }
            else if (s.kind == Kind::Integer)
            {
                int n = static_cast<int>(std::clamp(strtod(field.value, nullptr), double(s.low), double(s.high)));
                if (SliderInt("##integer", &n, int(s.low), int(s.high), "%d", ImGuiSliderFlags_AlwaysClamp))
                {
                    sprintf_s(value, "%d", n);
                    model.save(field, value);
                }
            }
            else if (s.kind == Kind::Decimal)
            {
                float f = float(atof(field.value));
                if (!std::isfinite(f)) f = float(atof(s.fallback));
                if (SliderFloat("##decimal", &f, s.low, s.high, "%.2f", ImGuiSliderFlags_AlwaysClamp))
                {
                    sprintf_s(value, "%.2f", f);
                    model.save(field, value);
                }
            }
            else if (s.kind == Kind::Text) text(field);
            else if (BeginCombo("##choice", field.value))
            {
                for (auto& option : field.choices)
                {
                    bool selected = !_stricmp(field.value, option.c_str());
                    if (Selectable(option.c_str(), selected))
                    {
                        field.custom = false;
                        model.save(field, option.c_str());
                    }
                    if (selected) SetItemDefaultFocus();
                }
                if (s.kind == Kind::Aspect && Selectable("Custom ratio..."))
                    field.custom = true;
                EndCombo();
            }
        }

        void row(Field& field, bool descriptions)
        {
            const auto& s = field.spec;
            PushID(&field);
            const float width = GetContentRegionAvail().x;
            const float controls = s.kind == Kind::Boolean ? 75 * unit : std::min(width * 0.43f, 214 * unit);
            bool stack = CalcTextSize(s.label).x + controls + 14 * unit > width;
            AlignTextToFramePadding();
            TextWrapped("%s", s.label);
            if (!stack) SameLine(width - controls);
            control(field, stack ? width : controls);
            if (field.custom)
            {
                TextDisabled("Custom ratio");
                SameLine(width - controls);
                text(field);
            }
            if (!s.live || (descriptions && *s.hint))
            {
                PushFont(nullptr, 17 * unit);
                PushStyleColor(ImGuiCol_Text, muted);
                std::string description = descriptions ? s.hint : "";
                if (!s.live) description += description.empty() ? "Applies on restart" : " Applies on restart.";
                TextWrapped("%s", description.c_str());
                PopStyleColor();
                PopFont();
            }
            Dummy({0, 1 * unit});
            PopID();
        }

        bool draw()
        {
            model.refresh();
            const auto size = GetIO().DisplaySize;
            SetNextWindowPos({0,0});
            SetNextWindowSize(size);
            Begin("Ultrawide settings", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                  ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
            const float width = GetContentRegionAvail().x;
            const auto start = GetCursorScreenPos();
            // The three outlines show the full image and a centred HUD.
            auto* ink = GetWindowDrawList();
            const auto line = GetColorU32(accent);
            ink->AddRect({start.x, start.y+10*unit}, {start.x+46*unit, start.y+36*unit}, line, 4*unit, 2*unit);
            for (float edge : {11.f,35.f})
                ink->AddLine({start.x+edge*unit,start.y+16*unit}, {start.x+edge*unit,start.y+30*unit},line,2*unit);
            SetCursorPosX(GetCursorPosX()+62*unit);
            BeginGroup();
            PushFont(bold, 25*unit);
            PushTextWrapPos(GetCursorPosX() + width - 170*unit);
            TextUnformatted(GameTitle);
            PopTextWrapPos();
            PopFont();
            PushFont(nullptr, 17*unit);
            TextColored(muted, "Ultrawide settings");
            PopFont();
            EndGroup();
            SameLine();
            SetCursorScreenPos({start.x+width-94*unit,start.y+6*unit});
            bool close = Button("Close   F5", {94*unit, 34*unit});
            Dummy({0, 2*unit});
            Separator();
            bool descriptions = true;
            for (auto& f : model.fields)
                if (!_stricmp(f.spec.section, "Configuration manager") && !_stricmp(f.spec.key, "ShowDescriptions"))
                    descriptions = strcmp(f.value, "0") != 0;
            BeginChild("Settings", {0, -60*unit}, ImGuiChildFlags_NavFlattened);
            const char* section = "";
            for (auto& f : model.fields)
            {
                if (strcmp(f.spec.section, section))
                {
                    section = f.spec.section;
                    const char* title = section + strspn(section, "0123456789. ");
                    Dummy({0,3*unit});
                    PushFont(bold, 18*unit);
                    TextColored(accent, "%s", *title ? title : section);
                    PopFont();
                }
                row(f, descriptions);
            }
            if (model.fields.empty()) TextWrapped("This fix has no adjustable settings.");
            height = int(GetCursorScreenPos().y + GetScrollY() + 80*unit);
            EndChild();
            Separator();
            const bool showMessage = !confirming;
            if (confirming)
            {
                if (Button("Restore defaults")) { model.reset(); confirming = false; }
                SameLine();
                if (Button("Cancel")) confirming = false;
            }
            else
            {
                BeginDisabled(model.fields.empty());
                if (Button("Reset all")) confirming = true;
                EndDisabled();
            }
            SameLine();
            PushFont(nullptr, 17*unit);
            const char* address = "p1xel8ted.github.io";
            const float linkX = GetCursorPosX() + GetContentRegionAvail().x - CalcTextSize(address).x;
            if (showMessage)
            {
                PushStyleColor(ImGuiCol_Text, model.error ? ImVec4{1,0.64f,0.54f,1} : muted);
                PushTextWrapPos(linkX - GetStyle().ItemSpacing.x);
                TextUnformatted(model.message.empty() ? "Changes save automatically" : model.message.c_str());
                PopTextWrapPos();
                PopStyleColor();
            }
            SameLine(linkX);
            TextLinkOpenURL(address, Website);
            PopFont();
            if (IsKeyPressed(ImGuiKey_Escape, false) && !GetIO().WantTextInput &&
                !IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup))
            {
                if (confirming) confirming = false;
                else close = true;
            }
            End();
            return close;
        }
    };
}
