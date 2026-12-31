#pragma once
#include <cmath>
#include <cstring>

// The sums behind drawing extra frames between the game's 60 updates a second.
// Nothing in here reads or writes the game.
namespace Motion
{
    static constexpr double Step = 1.0 / 60.0;

    // Frames a second to draw: 0 has no limit, -1 is not a usable value.
    inline int Rate(const char* text)
    {
        if (_stricmp(text, "Unlimited") == 0) return 0;
        int rate = 0;
        for (; *text; ++text)
        {
            if (*text < '0' || *text > '9') return -1;
            rate = rate * 10 + *text - '0';
            if (rate > 500) return -1;
        }
        return rate > 60 ? rate : -1;
    }

    // Decides which drawn frames also run a game update, and how far the picture is
    // between the last two updates.
    struct Clock
    {
        double owed = Step;

        void Restart() { owed = Step; }

        bool Advance(double elapsed)
        {
            if (!(elapsed >= 0) || elapsed > 0.25) owed = Step;
            else owed += elapsed;
            if (owed < Step) return false;

            owed -= Step;
            // The game slows down when it cannot keep up. It never runs two updates at once.
            if (owed >= Step) owed = Step * 0.999;
            return true;
        }

        // Late is how much later than usual, from the start of the frame, the drawing begins.
        float Blend(double late = 0) const { return fmaxf(0, fminf((float)((owed + late) / Step), 0.9999f)); }
    };

    // An update makes its own frame start drawing later than the extra ones. This keeps track of
    // how much later. It follows a longer update at once and forgets it slowly.
    struct Lead
    {
        double usual = 0;

        void Add(double taken)
        {
            if (!(taken >= 0)) return;
            taken = fmin(taken, Step / 2);
            usual += (taken - usual) * (taken > usual ? 0.5 : 0.05);
        }

        // How long after its start a frame should begin drawing, leaving time to finish it.
        double Wait(int rate) const { return rate > 0 ? fmin(usual, 0.5 / rate) : 0; }
    };

    inline float Mix(float from, float to, float t) { return from + (to - from) * t; }

    struct Transform
    {
        float rotation[4];
        float position[4];
        float scale[4];
    };
    static_assert(sizeof(Transform) == 48, "matches the engine's transform");

    inline bool Usable(const Transform& a)
    {
        const float* value = a.rotation;
        for (int i = 0; i < 11; i++)
        {
            if (i != 7 && !(fabsf(value[i]) < 1.0e7f)) return false;
        }
        return true;
    }

    inline float Distance(const Transform& a, const Transform& b)
    {
        float x = b.position[0] - a.position[0], y = b.position[1] - a.position[1], z = b.position[2] - a.position[2];
        return sqrtf(x * x + y * y + z * z);
    }

    inline float Dot(const float* a, const float* b)
    {
        return a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
    }

    // A flip, a change of size or a big turn is a new pose rather than movement.
    // The turn is the cosine of half the angle: 0.7 is a quarter turn, 0.5 a third.
    inline bool Continues(const Transform& a, const Transform& b, float limit, float turn = 0.7f)
    {
        if (!Usable(a) || !Usable(b) || Distance(a, b) > limit) return false;
        for (int i = 0; i < 3; i++)
        {
            float from = a.scale[i], to = b.scale[i];
            if (from * to < 0 || fabsf(to - from) > 0.5f * fmaxf(fabsf(from), fabsf(to)) + 0.001f) return false;
        }
        return fabsf(Dot(a.rotation, b.rotation)) > turn;
    }

    inline Transform Blend(const Transform& a, const Transform& b, float t)
    {
        Transform out = b;
        float sign = Dot(a.rotation, b.rotation) < 0 ? -1.0f : 1.0f, length = 0;
        for (int i = 0; i < 4; i++)
        {
            out.rotation[i] = Mix(a.rotation[i], b.rotation[i] * sign, t);
            length += out.rotation[i] * out.rotation[i];
        }
        length = sqrtf(length);
        for (int i = 0; i < 4; i++)
        {
            out.rotation[i] = length > 0.0001f ? out.rotation[i] / length : b.rotation[i];
        }
        for (int i = 0; i < 3; i++)
        {
            out.position[i] = Mix(a.position[i], b.position[i], t);
            out.scale[i] = Mix(a.scale[i], b.scale[i], t);
        }
        return out;
    }

    // Turns by a, after b.
    inline void Turn(const float* a, const float* b, float* out)
    {
        out[0] = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
        out[1] = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
        out[2] = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
        out[3] = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
    }

    inline void TurnPoint(const float* turn, const float* point, float* out)
    {
        float back[4] = { -turn[0], -turn[1], -turn[2], turn[3] }, at[4] = { point[0], point[1], point[2], 0 };
        float half[4], full[4];
        Turn(turn, at, half);
        Turn(half, back, full);
        memcpy(out, full, 12);
    }

    // Where a bone is from its parent. A parent shrunk to nothing has no answer.
    inline bool From(const Transform& bone, const Transform& parent, Transform& out)
    {
        for (int i = 0; i < 3; i++)
        {
            if (!(fabsf(parent.scale[i]) > 0.001f)) return false;
        }
        float back[4] = { -parent.rotation[0], -parent.rotation[1], -parent.rotation[2], parent.rotation[3] };
        float away[3] = { bone.position[0] - parent.position[0], bone.position[1] - parent.position[1], bone.position[2] - parent.position[2] };
        out = bone;
        Turn(back, bone.rotation, out.rotation);
        TurnPoint(back, away, out.position);
        for (int i = 0; i < 3; i++)
        {
            out.position[i] /= parent.scale[i];
            out.scale[i] /= parent.scale[i];
        }
        return true;
    }

    inline Transform Onto(const Transform& bone, const Transform& parent)
    {
        Transform out = bone;
        float at[3];
        for (int i = 0; i < 3; i++)
        {
            at[i] = bone.position[i] * parent.scale[i];
            out.scale[i] = bone.scale[i] * parent.scale[i];
        }
        Turn(parent.rotation, bone.rotation, out.rotation);
        TurnPoint(parent.rotation, at, out.position);
        for (int i = 0; i < 3; i++) out.position[i] += parent.position[i];
        return out;
    }

    // What carries each bone of a weapon or a head, which are drawn apart from the body.
    // Anything from 0 up is a bone of the body.
    enum Carrier { OwnParent = -1, Nothing = -2, CarriedParent = -3 };

    // The bone of the body that this one moves least against. A sword keeps its place in the hand
    // however fast the arm swings.
    inline int Holder(const Transform& from, const Transform& to, const Transform* bodyFrom, const Transform* bodyTo, int count)
    {
        int holder = Nothing;
        float least = 10.0f;
        for (int i = 0; i < count; i++)
        {
            Transform a, b;
            if (!From(from, bodyFrom[i], a) || !From(to, bodyTo[i], b) || !Continues(a, b, least, 0.966f)) continue;
            least = Distance(a, b);
            holder = i;
        }
        return holder;
    }

    // Returns how many bones land somewhere new with nothing to carry them there.
    inline int FindHolders(const Transform* from, const Transform* to, const int* parents, int count, float limit,
        const Transform* bodyFrom, const Transform* bodyTo, int bodyCount, int* holders)
    {
        int lost = 0;
        for (int i = 0; i < count; i++)
        {
            int parent = parents[i];
            Transform a = from[i], b = to[i];
            bool joined = parent < 0 ? Continues(a, b, limit) :
                From(from[i], from[parent], a) && From(to[i], to[parent], b) && Continues(a, b, limit, 0.5f);
            float moved = Distance(from[i], to[i]);
            holders[i] = OwnParent;
            if (joined && parent >= 0 && (holders[parent] >= 0 || holders[parent] == CarriedParent)) holders[i] = CarriedParent;
            else if (!joined || moved > 10.0f)
            {
                holders[i] = Holder(from[i], to[i], bodyFrom, bodyTo, bodyCount);
                if (holders[i] == Nothing && joined && (parent < 0 || holders[parent] != Nothing)) holders[i] = OwnParent;
            }
            if (holders[i] == Nothing && moved > limit / 2) ++lost;
        }
        return lost;
    }

    // A swing of up to half a turn stays within half its length of the straight line. The links of
    // a loose chain can spin on the spot, which would throw the rest of the chain further than that.
    inline void KeepNear(const Transform& from, const Transform& to, float t, Transform& out)
    {
        Transform straight = out;
        for (int i = 0; i < 3; i++) straight.position[i] = Mix(from.position[i], to.position[i], t);
        if (!(Distance(straight, out) <= 0.5f * Distance(from, to) + 1.0f)) out = straight;
    }

    struct Body
    {
        const Transform *from, *to, *now;
        const int* holders;
    };

    // Blends a pose joint by joint. A bone that changes too much takes its new angle at once,
    // but it still hangs on the blended limb, so nothing comes apart. Parents come first.
    inline void BlendPose(const Transform* from, const Transform* to, const int* parents, int count, float limit, float t, Transform* out,
        const Body* body = nullptr)
    {
        for (int i = 0; i < count; i++)
        {
            int parent = parents[i], holder = body ? body->holders[i] : OwnParent;
            Transform a, b;
            if (holder >= 0 && From(from[i], body->from[holder], a) && From(to[i], body->to[holder], b))
            {
                out[i] = Onto(Blend(a, b, t), body->now[holder]);
                KeepNear(from[i], to[i], t, out[i]);
            }
            else if (parent < 0)
            {
                out[i] = Continues(from[i], to[i], limit) ? Blend(from[i], to[i], t) : to[i];
            }
            else if (!From(to[i], to[parent], b))
            {
                out[i] = to[i];
                for (int k = 0; k < 3; k++) out[i].position[k] += out[parent].position[k] - to[parent].position[k];
            }
            else
            {
                if (From(from[i], from[parent], a) && Continues(a, b, limit, 0.5f)) b = Blend(a, b, t);
                out[i] = Onto(b, out[parent]);
                KeepNear(from[i], to[i], t, out[i]);
            }
        }
    }

    // Position, turn in degrees, angle of view and the width used by flat views.
    struct View
    {
        float position[3];
        float turn[3];
        float angle;
        float width;
    };

    inline float Turned(float from, float to)
    {
        float by = fmodf(to - from, 360.0f);
        if (by > 180.0f) by -= 360.0f;
        if (by < -180.0f) by += 360.0f;
        return by;
    }

    inline bool Continues(const View& a, const View& b, float distance, float degrees)
    {
        float square = 0;
        for (int i = 0; i < 3; i++)
        {
            float by = b.position[i] - a.position[i];
            square += by * by;
            if (!(fabsf(Turned(a.turn[i], b.turn[i])) <= degrees)) return false;
        }
        return square <= distance * distance && fabsf(b.angle - a.angle) <= degrees;
    }

    inline View Blend(const View& a, const View& b, float t)
    {
        View out;
        for (int i = 0; i < 3; i++)
        {
            out.position[i] = Mix(a.position[i], b.position[i], t);
            out.turn[i] = a.turn[i] + Turned(a.turn[i], b.turn[i]) * t;
        }
        out.angle = Mix(a.angle, b.angle, t);
        out.width = Mix(a.width, b.width, t);
        return out;
    }
}
