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
        SIZE client{};
        float unit;
        ImFont* bold = nullptr;
        bool confirming = false;
        int height = 0;
        const ImVec4 accent{0.38f, 0.91f, 0.79f, 1};
        const ImVec4 warning{1.f, 0.77f, 0.45f, 1};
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
            setScale(scale);
        }

        void setScale(float scale)
        {
            unit = scale;
            auto& style = GetStyle();
            // Always scale the original metrics, even after several monitor changes.
            style = ImGuiStyle();
            style.WindowPadding = {22, 17};
            style.ItemSpacing = {10, 6};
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
                    if (!field.offers(option.c_str(), client)) continue;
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

        void tooltip(const Setting& s, float top, float bottom, bool descriptions)
        {
            const ImVec2 size = GetIO().DisplaySize;
            const bool above = top > size.y - bottom;
            // Anchor to the focused row even if the mouse is parked elsewhere.
            SetNextWindowPos({size.x * 0.5f, above ? top - 6*unit : bottom + 6*unit},
                             ImGuiCond_Always, {0.5f, above ? 1.f : 0.f});
            SetNextWindowSize({std::min(size.x - 24*unit, 460*unit), 0});
            PushStyleVar(ImGuiStyleVar_WindowPadding, {14*unit, 12*unit});
            if (BeginTooltip())
            {
                PushFont(nullptr, 17*unit);
                const char* fallback = s.kind == Kind::Boolean ? (*s.fallback == '1' ? "On" : "Off")
                                                              : (*s.fallback ? s.fallback : "Blank");
                TextColored(accent, "Default: %s", fallback);
                if (!descriptions) TextWrapped("%s", s.hint);
                if (*s.detail) TextWrapped("%s", s.detail);
                if (*s.shortcut) TextWrapped("Shortcut: %s", s.shortcut);
                if (s.kind == Kind::Aspect) TextWrapped("Custom ratio: width:height, e.g. 24:10.");
                if (s.kind == Kind::Width) TextWrapped("Wider settings stay saved and apply again when they fit.");
                if (s.kind == Kind::Text) TextColored(muted, "Press Enter to save.");
                PopFont();
                EndTooltip();
            }
            PopStyleVar();
        }

        void row(Field& field, bool descriptions)
        {
            const auto& s = field.spec;
            const Setting* required = model.blockedBy(field);
            PushID(&field);
            BeginGroup();
            const float width = GetContentRegionAvail().x - 8*unit;
            const float controls = s.kind == Kind::Boolean ? 75 * unit : std::min(width * 0.40f, 198 * unit);
            const float top = GetCursorScreenPos().y;
            AlignTextToFramePadding();
            PushFont(bold, 19*unit);
            const bool stack = CalcTextSize(s.label).x + controls + 12 * unit > width;
            TextWrapped("%s", s.label);
            PopFont();
            if (!stack) SameLine(width - controls);
            BeginDisabled(required != nullptr);
            control(field, stack ? width : controls);
            bool focused = IsItemFocused();
            bool hover = IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled);
            if (field.custom)
            {
                TextDisabled("Custom ratio");
                SameLine(width - controls);
                SetNextItemWidth(controls);
                text(field);
                focused |= IsItemFocused();
            }
            EndDisabled();
            PushFont(nullptr, 17*unit);
            PushStyleColor(ImGuiCol_Text, muted);
            if (descriptions)
            {
                PushTextWrapPos(GetCursorPosX() + width);
                TextUnformatted(s.hint);
                PopTextWrapPos();
            }
            PopStyleColor();
            if (s.experimental)
            {
                TextColored(warning, "Experimental");
                SameLine();
            }
            if (s.kind == Kind::Width && !field.offers(field.value, client))
                TextColored(warning, "Using full width until this fits");
            else if (field.pending) TextColored(warning, "Restart to apply");
            else if (!s.live) TextColored(warning, "Applies on restart");
            else TextColored(accent, required ? "Applies when enabled" : "Applies immediately");
            if (required)
            {
                // A disabled widget is skipped by Tab. Keep the explanation focusable.
                std::string reason = std::string("Requires: ") + required->label;
                PushStyleColor(ImGuiCol_Text, muted);
                Selectable(reason.c_str());
                focused |= IsItemFocused();
                PopStyleColor();
            }
            PopFont();
            EndGroup();
            if (focused && GetIO().NavVisible)
            {
                const auto bottom = GetItemRectMax().y;
                const float y = GetWindowPos().y;
                if (bottom - top <= GetWindowHeight() && (top < y || bottom > y + GetWindowHeight()))
                    SetScrollHereY(0.5f);
            }
            hover |= IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled);
            if ((hover || (focused && GetIO().NavVisible)) && IsItemVisible() &&
                !IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup) && (!IsAnyItemActive() || field.editing))
                tooltip(s, top, GetItemRectMax().y, descriptions);
            Dummy({0, 3*unit});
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
            TextColored(muted, "Hover or press Tab for details");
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
            const bool narrow = width < 466*unit;
            BeginChild("Settings", {0, -(narrow ? 80 : 58)*unit}, ImGuiChildFlags_NavFlattened);
            const char* heading = "";
            for (auto& f : model.fields)
            {
                if (strcmp(f.spec.heading, heading))
                {
                    heading = f.spec.heading;
                    Dummy({0,3*unit});
                    PushFont(bold, 18*unit);
                    TextColored(accent, "%s", heading);
                    PopFont();
                }
                row(f, descriptions);
            }
            if (model.fields.empty()) TextWrapped("This fix has no adjustable settings.");
            height = int(GetCursorScreenPos().y + GetScrollY() + (narrow ? 100 : 78)*unit);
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
            PushFont(nullptr, 17*unit);
            const char* address = "p1xel8ted.github.io";
            const float linkX = GetStyle().WindowPadding.x + width - CalcTextSize(address).x;
            if (showMessage)
            {
                SameLine();
                const bool pending = model.restart();
                PushStyleColor(ImGuiCol_Text, model.error ? ImVec4{1,0.64f,0.54f,1} : pending ? warning : muted);
                PushTextWrapPos(narrow ? 0 : linkX - GetStyle().ItemSpacing.x);
                TextUnformatted(model.error ? model.message.c_str() : pending ? "Saved. Restart the game." :
                                model.message.empty() ? "Changes save automatically" : model.message.c_str());
                PopTextWrapPos();
                PopStyleColor();
            }
            if (narrow) SetCursorPosX(linkX);
            else SameLine(linkX);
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
