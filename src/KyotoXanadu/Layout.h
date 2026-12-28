#pragma once

#include <NativeDisplay.h>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace Layout
{
    static Target projection{ "FDK layout projection",
        "48 8B C4 48 89 58 10 48 89 78 18 55 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? "
        "0F 29 70 ? 44 0F 29 40 ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? "
        "48 8B F9 8B 81 84 00 00 00 85 C0 0F 85 ? ? ? ? 8B 81 AC 00 00 00" };
    static Target resize{ "FDK canvas resize",
        "40 53 48 83 EC 20 48 8B 05 ? ? ? ? 0F 57 C0 48 8B D9 F2 0F 10 90 48 1A 00 00 "
        "66 0F 2F C2 F2 0F 10 88 50 1A 00 00 0F 83 ? ? ? ? 66 0F 2F C1 0F 83 ? ? ? ? "
        "66 0F 2F D1 8B 81 E0 00 00 00" };
    static Target update{ "FDK item transform and mouse bounds",
        "4C 8B DC 55 56 57 49 8D AB ? ? ? ? 48 81 EC ? ? ? ? 45 0F 29 93 ? ? ? ? "
        "48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? F6 81 BC 00 00 00 01 49 8B F0" };
    static Target sprite{ "FDK sprite projection",
        "48 89 5C 24 10 48 89 74 24 20 55 57 41 54 41 56 41 57 48 8D 6C 24 ? "
        "48 81 EC ? ? ? ? 4C 8B F9 0F 29 B4 24 ? ? ? ? 48 81 C1 88 03 00 00" };
    static Target effect{ "FDK particle transform",
        "48 8B C4 48 89 58 20 55 56 57 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? "
        "0F 29 70 ? 0F 29 78 ? 44 0F 29 40 ? 44 0F 29 48 ? 48 8B 05 ? ? ? ? "
        "48 33 C4 48 89 85 ? ? ? ? F3 0F 10 72 1C 49 8B F0 F3 0F 5E 72 14 48 8B F9" };
    static Target owners{ "Movie and fade managers",
        "8B 97 F8 00 00 00 41 B9 A2 9E 00 00 48 8B 0D ? ? ? ? 41 B8 00 00 04 00 "
        "E8 ? ? ? ? 48 8B 15 ? ? ? ? 45 33 C0 48 8B 4A 10 48 81 C1 B0 01 00 00" };
    static Target draw{ "FDK sprite submission",
        "48 89 5C 24 08 57 48 83 EC 50 48 8B FA 48 8B D9 E8 ? ? ? ? F3 0F 10 4B 68 "
        "0F 57 C0 0F 2F C8 0F 86 ? ? ? ? 48 8B 47 08 44 8B 80 98 00 00 00" };
    static Target queue{ "FDK enqueue mesh instance",
        "48 89 5C 24 18 55 48 83 EC 30 4C 8B 49 08 48 8B EA 4C 8B 51 10 48 8B D9 "
        "4D 3B CA 72 ? 48 89 7C 24 48 49 8D 41 01 4D 8B C1 BF 01 00 00 00 49 D1 E8 "
        "4B 8D 0C 08 48 3B C1 49 0F 42 F8 49 03 F9 49 3B FA 76 ? 48 8B 0D ? ? ? ? "
        "48 8D 14 7F 48 83 C1 08 48 C1 E2 04" };

    using Update = void (*)(BYTE*, float, BYTE*);
    static void (*projectLayout)(BYTE*);
    static void (*resizeLayout)(BYTE*);
    static Update updateItem, updateSprite;
    static void (*drawSprite)(BYTE*, BYTE*);
    static void (*animate)(BYTE*, BYTE*, float*);
    static BYTE** uiManager;
    static BYTE** fadeManager;

    template<class T> static T& field(BYTE* object, size_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    static bool aligned(const void* p)
    {
        return p && !(reinterpret_cast<uintptr_t>(p) % alignof(void*));
    }

    // Each .lay has a 1920x1080 design size. FDK stores both the original size
    // and the current canvas. Its mouse dispatch and marker projection read the
    // current pair directly. Keep these in sync with the orthographic matrix.
    constexpr unsigned Width = 1920, Height = 1080;
    constexpr size_t Id = 0x80, Mode = 0x84, Root = 0xa0, CanvasW = 0xa8, CanvasH = 0xac;
    constexpr size_t DesignW = 0xe0, DesignH = 0xe4;
    constexpr size_t Parent = 0x70, Name = 0x78, Anchor = 0x2d4;
    constexpr size_t X = 0x38, Y = 0x3c;
    enum : unsigned
    {
        Dynamic = 0, Loading = 1, Title = 2, Gaya = 3, Message = 5, Field = 6, Battle = 7,
        TargetCursor = 0xb, Damage = 0xc, HpGauge = 0xd,
        Condition = 0x11, Popup = 0x14, Minimap = 0x17, Pause = 0x38, SystemMenu = 0x39,
        CinemaFrame = 0x41, AutoSave = 0x42, EventPause = 0x5c, HelpImage = 0x5d,
        HelpNote = 0x5e, HelpRow = 0x5f, HighSpeed = 0x60,
        StoryFrame = 0x63, Tutorial = 0x64, Date = 0x65, MapWipe = 0x66, BattleWipe = 0x8f,
        Options = 0x9d, FreezeGuide = 0xa9, SaveLoad = 0xca, SaveRow = 0xcb, ConfirmSave = 0xcc
    };

    static bool movie(BYTE* layout)
    {
        BYTE* owner = *uiManager;
        BYTE* player = aligned(owner) ? field<BYTE*>(owner, 0xe8) : nullptr;
        return aligned(player) && field<BYTE*>(player, 0) == layout;
    }

    static bool fade(BYTE* layout)
    {
        BYTE* owner = *fadeManager;
        return aligned(owner) && field<BYTE*>(owner, 0x50) == layout;
    }

    static bool speaker(BYTE* layout, BYTE* root)
    {
        // The conversation cut-in shares the message window's design area.
        return field<unsigned>(layout, 0xd0) == 0x81 && field<unsigned>(root, 0xd0) == 2;
    }

    static bool flat(BYTE* layout)
    {
        return aligned(layout) && field<unsigned>(layout, Mode) == 0 && field<unsigned>(layout, DesignW) == Width &&
            field<unsigned>(layout, DesignH) == Height && aligned(field<BYTE*>(layout, Root));
    }

    static bool validCanvas(unsigned w, unsigned h)
    {
        return w >= Width && h >= Height && w <= 32768 && h <= 32768;
    }

    static void Project(BYTE* layout)
    {
        const int w = ScreenWidth(), h = ScreenHeight();
        if (!layout || !flat(layout) || w <= 0 || h <= 0 || w > 32768 || h > 32768)
        {
            projectLayout(layout);
            return;
        }
        unsigned& width = field<unsigned>(layout, CanvasW);
        unsigned& height = field<unsigned>(layout, CanvasH);
        const unsigned id = field<unsigned>(layout, Id);
        // The two wipe animations draw opposing panels using the design edges.
        // Their own projection carries them all the way across the viewport.
        if (width == Width && height == Height && id != MapWipe && id != BattleWipe)
        {
            const NativeDisplay::Rect client{ 0, 0, double(w), double(h) };
            const auto area = client.fit(double(Width) / Height);
            const auto even = [](double value) { return (unsigned(std::round(value)) + 1u) & ~1u; };
            if (area.valid() && client.aspect() >= 0.5 && client.aspect() <= 10.0)
            {
                width = even(Width * client.width / area.width);
                height = even(Height * client.height / area.height);
            }
        }
        projectLayout(layout);
        static thread_local unsigned last;
        if (id != MapWipe && id != BattleWipe && validCanvas(width, height) && last != (width << 16 | height))
        {
            last = width << 16 | height;
            Log("Layouts and mouse coordinates use a %ux%u canvas at %dx%d.", width, height, w, h);
        }
    }

    static bool positionedByGame(unsigned id)
    {
        // Popup and message windows already centre against CanvasW/H. The
        // help image and help rows inherit transforms from the owning layout.
        if (id == Popup || id == Message || id == HelpImage || id == HelpRow) return true;
        return id == Gaya || id == TargetCursor || id == Damage || id == HpGauge ||
            id == Condition || id == FreezeGuide;
    }

    // A popup resolves its centred coordinates just once, when opened. When
    // the player changes modes inside that popup, translate both animation
    // endpoints and the current position by the change of canvas centre.
    static void Resize(BYTE* layout)
    {
        if (!layout || !flat(layout) || field<unsigned>(layout, Id) != Popup)
        {
            resizeLayout(layout);
            return;
        }
        const unsigned oldW = field<unsigned>(layout, CanvasW), oldH = field<unsigned>(layout, CanvasH);
        resizeLayout(layout);
        const unsigned w = field<unsigned>(layout, CanvasW), h = field<unsigned>(layout, CanvasH);
        BYTE* root = field<BYTE*>(layout, Root);
        if (!aligned(root) || !validCanvas(oldW, oldH) || !validCanvas(w, h) || (w == oldW && h == oldH)) return;
        const unsigned pivot = field<unsigned>(root, Anchor);
        // Pivots 4 and 6 leave one coordinate to the controller. Pivot 8
        // already follows both axes, for example in the resolution flyout.
        const float dx = pivot == 0 || pivot == 4 ? (float(w) - oldW) * .5f : 0.f;
        const float dy = pivot == 0 || pivot == 6 ? (float(h) - oldH) * .5f : 0.f;
        if ((!dx && !dy) || (!field<float>(root, 0x10c) && !field<float>(root, 0x110))) return;
        for (size_t pos = 0xec; pos <= 0x10c; pos += 0x10)
        {
            if (!std::isfinite(field<float>(root, pos)) || !std::isfinite(field<float>(root, pos + 4))) return;
        }
        for (size_t pos = 0xec; pos <= 0x10c; pos += 0x10)
        {
            field<float>(root, pos) += dx;
            field<float>(root, pos + 4) += dy;
        }
        Log("Moved the open popup by %.1f, %.1f for the %ux%u canvas.", dx, dy, w, h);
    }

    static bool named(BYTE* item, const char* name)
    {
        return std::strncmp(reinterpret_cast<const char*>(item + Name), name, 64) == 0;
    }

    static float reach(unsigned width, float ratio)
    {
        return std::max(0.f, std::min(float(width), ratio * Height) - Width) * .5f;
    }

    static float horizontal(BYTE* item, unsigned id, unsigned width, bool top)
    {
        // These are the two bottom-right guide positions in t_realtime_tutorial.
        // The same layout also shows centred illustrations and event captions.
        if (id == Tutorial && named(item, "Image"))
        {
            const float x = field<float>(item, 0x10c), y = field<float>(item, 0x110);
            if ((x == 1350.f && y == 550.f) || (x == 1385.f && y == 552.f)) return reach(width, HudAspect());
        }
        if (id == Field)
        {
            if (named(item, "town")) return -reach(width, HudAspect());
            if (named(item, "todo")) return reach(width, HudAspect());
        }
        if (id == Battle)
        {
            if (named(item, "boss_root") || named(item, "monster_root")) return reach(width, HudAspect());
            if (named(item, "shortcut") || named(item, "item_party_dock"))
            {
                // The game parks these panels to the left instead of hiding
                // them. Carry the slide past the actual edge on a narrow HUD.
                const bool shortcut = named(item, "shortcut");
                const float open = shortcut ? 200.f : -59.f;
                const float distance = shortcut ? 580.f : 541.f;
                const float slide = std::max(0.f, std::min(1.f, (open - field<float>(item, 0x10c)) / distance));
                const float hud = reach(width, HudAspect());
                return -hud - slide * ((width - Width) * .5f - hud);
            }
            if (named(item, "wave") || named(item, "player") || named(item, "genso_bar") || named(item, "drop_item_card"))
                return -reach(width, HudAspect());
        }
        if (id == SystemMenu && named(item, "play_time")) return reach(width, UiAspect());
        if (id == Minimap)
        {
            const float hud = reach(width, HudAspect());
            // The dungeon name slides off the screen while its sibling
            // lv_root stays over the map. Move only the plate and its label.
            BYTE* owner = field<BYTE*>(item, Parent);
            if ((top && named(item, "place")) ||
                (!top && named(owner, "dungeon_lv") && (named(item, "plate") || named(item, "text"))))
            {
                const float x = field<float>(top ? item : owner, 0x10c);
                const float slide = std::max(0.f, std::min(1.f, (x - 1440.5f) / 479.f));
                return (top ? hud : 0.f) + slide * ((width - Width) * .5f - hud);
            }
            return top ? hud : 0.f;
        }
        if (!top) return 0;
        if (id == StoryFrame)
        {
            // These side panels park outside the viewport between cut-ins.
            if (named(item, "Left")) return (float(Width) - width) * .5f;
            if (named(item, "Right")) return (float(width) - Width) * .5f;
        }
        if (id == Date) return -reach(width, HudAspect());
        if (id == AutoSave || id == HighSpeed) return reach(width, UiAspect());
        if (id == Options && (named(item, "title") || named(item, "key_help"))) return -reach(width, UiAspect());
        if (id == EventPause && (named(item, "skip") || named(item, "skip_all"))) return -reach(width, UiAspect());
        if (named(item, "key_guide_l")) return -reach(width, UiAspect());
        if (named(item, "key_guide_r")) return reach(width, UiAspect());
        if (named(item, "key_guide"))
        {
            const float x = field<float>(item, 0x10c);
            if (x <= 0) return -reach(width, UiAspect());
            if (x >= Width) return reach(width, UiAspect());
        }
        if (id == Title)
        {
            if (named(item, "list_top") || named(item, "list_difficult") || named(item, "belt") ||
                named(item, "version")) return reach(width, UiAspect());
            if (named(item, "copyright")) return -reach(width, UiAspect());
        }
        if (id == Loading && (named(item, "bg") || named(item, "icon"))) return reach(width, UiAspect());
        return 0;
    }

    static void Item(BYTE* item, float dt, BYTE* layout)
    {
        if (!item || !layout || !flat(layout))
        {
            updateItem(item, dt, layout);
            return;
        }
        const unsigned id = field<unsigned>(layout, Id);
        const unsigned w = field<unsigned>(layout, CanvasW), h = field<unsigned>(layout, CanvasH);
        BYTE* root = field<BYTE*>(layout, Root);
        BYTE* parent = field<BYTE*>(item, Parent);
        if (!validCanvas(w, h) || (w == Width && h == Height) || positionedByGame(id))
        {
            updateItem(item, dt, layout);
            return;
        }
        // Help images, their description and several masks use absolute
        // coordinates. The embedded help_image follows its slot each frame.
        const bool absolute = parent && !(field<unsigned>(item, 0xbc) & 2) &&
            (id == HelpNote || named(item, "fade") || named(item, "half_fade") ||
             (id == Battle && named(item, "flash")));
        if (absolute || (item == root && !parent && (id != Dynamic || movie(layout) || speaker(layout, root))))
        {
            // Pivot 8 centres the authored box. FDK also applies it to the
            // children and their hit rectangles while constructing the tree.
            unsigned& pivot = field<unsigned>(item, Anchor);
            const auto saved = pivot;
            if (!saved) { pivot = 8; }
            updateItem(item, dt, layout);
            pivot = saved;
            return;
        }
        if (!parent || id == Dynamic)
        {
            updateItem(item, dt, layout);
            return;
        }
        // The confirmation band is a nine-slice window. Size its empty
        // middle while FDK prepares its parts, leaving the controls alone.
        if (id == ConfirmSave && parent == root && named(item, "Window") && field<float>(item, 0x330) == Width)
        {
            field<float>(item, 0x330) = float(w);
            updateItem(item, dt, layout);
            field<float>(item, 0x330) = Width;
            return;
        }
        float dx = horizontal(item, id, w, parent == root);
        float dy = 0;
        // SaveLoad measures the invisible Rect corners once and stores them
        // as row offsets. Keep them local so that each visible row receives
        // just its own layout's translation, including after a resize.
        if ((id == SaveLoad || id == SaveRow) && named(item, "Rect"))
        {
            dx = (float(Width) - w) * .5f;
            dy = (float(Height) - h) * .5f;
        }
        // The difficulty description is attached to an absolute cursor.
        // Its flag excludes the translation of the menu it belongs to.
        if (id == Title && named(parent, "cursor") && !(field<unsigned>(parent, 0xbc) & 2))
        {
            dx = (float(w) - Width) * .5f + reach(w, UiAspect());
            dy = (float(h) - Height) * .5f;
        }
        // These positions already include the expanded canvas in the battle update.
        if (id == Battle && (named(item, "player_transform") || named(item, "reticle")))
        {
            dx = (float(Width) - w) * .5f;
            dy = (float(Height) - h) * .5f;
        }
        if (id == CinemaFrame && parent == root)
        {
            if (named(item, "topflame_pivot")) { dy = (float(Height) - h) * .5f; }
            if (named(item, "downflame_pivot")) { dy = (float(h) - Height) * .5f; }
        }
        if (id == Pause && parent == root)
        {
            if (named(item, "top")) { dy = (float(Height) - h) * .5f; }
            if (named(item, "bottom")) { dy = (float(h) - Height) * .5f; }
        }
        if (id == SystemMenu && (named(item, "text_area_root") || named(item, "play_time")))
            dy = (float(h) - Height) * .5f;
        if (dx == 0 && dy == 0)
        {
            updateItem(item, dt, layout);
            return;
        }
        // The parent matrix belongs to this traversal. Move only this branch,
        // without editing animation keys or affecting the next sibling.
        float& x = field<float>(parent, X);
        float& y = field<float>(parent, Y);
        const float oldX = x, oldY = y;
        x += dx;
        y += dy;
        updateItem(item, dt, layout);
        x = oldX;
        y = oldY;
    }

    static void Sprite(BYTE* item, float dt, BYTE* layout)
    {
        updateSprite(item, dt, layout);
        if (!item || !layout || !flat(layout)) return;
        const unsigned id = field<unsigned>(layout, Id);
        if (id == CinemaFrame && named(item, "Sprite"))
        {
            // Keep the animation and script timing. Only park the two black
            // strips that cover a real-time camera, never a fade or movie.
            BYTE* owner = field<BYTE*>(item, Parent);
            if (owner && (named(owner, "topframe") || named(owner, "downframe")) &&
                field<float>(item, 0x48) < .001f && field<float>(item, 0x4c) < .001f && field<float>(item, 0x50) < .001f)
            {
                field<float>(item, 0x364) = 3.f;
                return;
            }
        }
        if (id == Dynamic && (movie(layout) || fade(layout))) return;
        const unsigned w = field<unsigned>(layout, CanvasW), h = field<unsigned>(layout, CanvasH);
        if (!validCanvas(w, h) || (w == Width && h == Height)) return;
        // Sprite::Update has just built the clip-space matrix, including the
        // pivot and any animated parent scale. Leave the texture UVs alone.
        float* m = reinterpret_cast<float*>(item + 0x330);
        const float sizeX = std::abs(m[0]) * w * .5f;
        const float sizeY = std::abs(m[5]) * h * .5f;
        const bool strip = id == CinemaFrame || id == Pause || (id == SystemMenu && named(item, "text_area")) ||
            named(item, "frame_top") ||
            named(item, "frame_bottom") || named(item, "gradation_top") || named(item, "gradation_bottom");
        if (id == Title && (named(item, "bg_overlay") || named(item, "belt")))
        {
            // The large painting continues above and below 1080. Its white
            // gradient and menu border stop exactly at the authored edges.
            m[5] *= float(h) / Height;
            m[13] *= float(h) / Height;
            return;
        }
        if ((id == Title && named(item, "bg")) || (id == SaveLoad && named(item, "SpriteBack"))) return;
        if (sizeX < 1918 || sizeX > 2100 || (!strip && (sizeY < 1022 || sizeY > 1150))) return;
        if (named(item, "chara") || named(item, "background_image0") || named(item, "background_image1") ||
            named(item, "ChapterTitle_Default") || named(item, "ChapterName_Default") ||
            named(item, "ChapterEnd_Default")) return;
        for (int i = 0; i < 16; i += 4)
        {
            m[i] *= float(w) / Width;
            if (!strip) { m[i + 1] *= float(h) / Height; }
        }
    }

    // Story gradients are screen-space effects measured in half-heights.
    // Extend their own planes without moving particles in the game world.
    static void Effect(BYTE* animation, BYTE* particle, float* matrix)
    {
        animate(animation, particle, matrix);
        if (!aligned(particle) || !aligned(animation) || !aligned(matrix)) return;
        BYTE* instance = field<BYTE*>(particle, 8);
        BYTE* emitter = aligned(instance) ? field<BYTE*>(instance, 0x10) : nullptr;
        if (!aligned(emitter) || !(field<unsigned>(emitter, 0x34) & 0x100) ||
            field<BYTE*>(emitter, 0x178) != animation) return;
        const char* name = reinterpret_cast<const char*>(emitter + 0x10);
        const unsigned length = field<unsigned>(emitter, 0x30);
        if (length < 7 || length > 12 || std::strncmp(name, "scrn_", 5) ||
            (std::strncmp(name + 5, "shita", 8) && std::strncmp(name + 5, "ue", 8) &&
             std::strncmp(name + 5, "light", 8) && std::strncmp(name + 5, "upLight", 8))) return;
        const int w = ScreenWidth(), h = ScreenHeight();
        if (w <= 0 || h <= 0 || w > 32768 || h > 32768 || w > 10 * h) return;
        const float scale = float(w) * Height / (float(h) * Width);
        if (scale <= 1.f) return;
        for (int i = 0; i < 16; i += 4) { if (!std::isfinite(matrix[i])) return; }
        for (int i = 0; i < 16; i += 4) { matrix[i] *= scale; }
        static thread_local bool reported;
        if (!reported)
        {
            reported = true;
            Log("Extended a story gradient by %.3f horizontally at %dx%d.", scale, w, h);
        }
    }

    // The sprite queue copies a 48-byte record, then reads its mesh and part
    // when building the batch. Keep these descriptors alive until the next
    // frame. They borrow the original material and never own a game resource.
    struct Side
    {
        alignas(16) BYTE mesh[0x128];
        alignas(16) BYTE part[0x30];
        float matrix[16];
        BYTE* parts[1];
    };

    static void Draw(BYTE* item, BYTE* context)
    {
        drawSprite(item, context);
        if (!item || !context) return;
        BYTE* layout = field<BYTE*>(context, 8);
        if (!layout) return;
        const unsigned id = field<unsigned>(layout, Id);
        if (id != Title && id != SaveLoad) return;
        const unsigned width = field<unsigned>(layout, CanvasW), height = field<unsigned>(layout, CanvasH);
        if (!validCanvas(width, height)) return;
        const bool tall = height > Height;
        if (width <= Width && (!tall || id == Title)) return;
        const bool save = id == SaveLoad, overlay = named(item, "bg_overlay");
        if (save ? !named(item, "SpriteBack") : !overlay && !named(item, "bg")) return;
        if (field<float>(item, 0x68) <= 0) return;

        BYTE* mesh = field<BYTE*>(item, 0x3f8);
        if (!mesh || field<BYTE*>(mesh, 0x78) != item + 0x330 || field<size_t>(mesh, 0x20) != 1) return;
        BYTE** parts = field<BYTE**>(mesh, 0x18);
        if (!parts || !*parts || field<BYTE*>(*parts, 0x10) != mesh) return;
        const unsigned layer = field<unsigned>(item, 0xd4);
        BYTE* layers = field<BYTE*>(context, 0x10);
        if (layer > 100 || !layers) return;
        BYTE* batch = field<BYTE*>(layers + layer * 0x58, 0x48);
        if (!batch) return;
        BYTE* list = batch + 8;
        const size_t count = field<size_t>(list, 8);
        BYTE* records = field<BYTE*>(list, 0);
        if (!records || !count || count > field<size_t>(list, 0x10) || count > 65536) return;
        BYTE* submitted = records + (count - 1) * 0x30;
        if (field<BYTE*>(submitted, 0) != mesh) return;
        alignas(8) BYTE command[0x30];
        std::memcpy(command, submitted, sizeof(command));

        const int axis = tall ? 1 : 0;
        const float full = std::abs(field<float>(item, 0x330 + 20 * axis));
        const float span = save ? full : full * (1920.f / 2048.f);
        if (!(span > 0.28f && span < 2.f)) return;
        const float margin = 1.f - span * .5f;
        const int layerIndex = save ? 2 : int(overlay);
        static thread_local Side sides[3][2];
        const auto append = reinterpret_cast<void (*)(BYTE*, BYTE*)>(queue.at);
        for (int side = 0; side < 2; ++side)
        {
            auto& copy = sides[layerIndex][side];
            std::memcpy(copy.mesh, mesh, sizeof(copy.mesh));
            std::memcpy(copy.part, *parts, sizeof(copy.part));
            std::memcpy(copy.matrix, item + 0x330, sizeof(copy.matrix));
            copy.parts[0] = copy.part;
            field<BYTE*>(copy.part, 0x10) = copy.mesh;
            field<BYTE**>(copy.mesh, 0x18) = copy.parts;
            field<float*>(copy.mesh, 0x78) = copy.matrix;
            float& scale = copy.matrix[5 * axis];
            scale = std::copysign(margin, scale);
            copy.matrix[12 + axis] = (side ? 1.f : -1.f) * (1.f - margin * .5f);
            float& start = field<float>(copy.mesh, 0x40 + axis * 4);
            float& extent = field<float>(copy.mesh, 0x48 + axis * 4);
            if (save)
            {
                // The information panel is painted into the load screen.
                // Extend only the empty bands, keeping the text over its card.
                start += extent * .005f;
                extent *= .02f;
            }
            else
            {
                // The title has 64 transparent units on either side. Sample
                // at most the outer quarter and keep both axes proportional.
                const float zoom = std::max(1.f, 4.f * margin / span);
                const float fraction = margin / (full * zoom);
                start += extent * (side ? 1984.f / 2048.f : 64.f / 2048.f + fraction);
                extent *= -fraction;
                copy.matrix[5] *= zoom;
                copy.matrix[13] *= zoom;
                for (int c = 0; c < 3; ++c) { field<float>(copy.mesh, 0x30 + c * 4) *= .25f; }
            }
            field<BYTE*>(command, 0) = copy.mesh;
            append(list, command);
        }
        static thread_local unsigned last[3]{};
        if (last[layerIndex] != (width << 16 | height))
        {
            last[layerIndex] = width << 16 | height;
            Log("Extended %s into the margins of a %ux%u canvas.",
                save ? "the empty load panel bands" : overlay ? "the title gradient" : "the title art", width, height);
        }
    }

    static bool Install()
    {
        uiManager = reinterpret_cast<BYTE**>(AddressIn(owners, 15, sizeof(BYTE*)));
        fadeManager = reinterpret_cast<BYTE**>(AddressIn(owners, 33, sizeof(BYTE*)));
        const bool ready = InstallFeature("FDK layouts, overlays and movies", {
            Require(owners), Require("movie and fade ownership", aligned(uiManager) && aligned(fadeManager) &&
                uiManager != fadeManager),
            Require(queue), Detour(draw, Draw, &drawSprite),
            Detour(sprite, Sprite, &updateSprite),
            Detour(update, Item, &updateItem),
            Detour(projection, Project, &projectLayout),
            Detour(resize, Resize, &resizeLayout)
        });
        if (ready) InstallFeature("Story gradients", { Detour(effect, Effect, &animate) });
        return ready;
    }
}

#define KYOTO_LAYOUT_TARGETS &Layout::projection, &Layout::resize, &Layout::update, &Layout::sprite, &Layout::owners, &Layout::draw, &Layout::queue, &Layout::effect
