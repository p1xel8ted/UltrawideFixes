#pragma once
#include <cmath>
#include <cstddef>

namespace Lion
{
    struct Vec
    {
        double x, y, z;
        Vec operator+(const Vec& v) const { return { x + v.x, y + v.y, z + v.z }; }
        Vec operator-(const Vec& v) const { return { x - v.x, y - v.y, z - v.z }; }
        Vec operator*(double s) const { return { x * s, y * s, z * s }; }
        bool operator==(const Vec& v) const { return x == v.x && y == v.y && z == v.z; }
        double length() const { return std::sqrt(x * x + y * y + z * z); }
    };

    struct Quat { double x, y, z, w; };

    // FTransform in Unreal 5.4. The unused lanes follow the vectors.
    struct Transform
    {
        Quat rotation;
        Vec position;
        double spare0;
        Vec scale;
        double spare1;

        bool operator==(const Transform& t) const
        {
            return rotation.x == t.rotation.x && rotation.y == t.rotation.y &&
                rotation.z == t.rotation.z && rotation.w == t.rotation.w &&
                position == t.position && scale == t.scale;
        }
    };
    static_assert(sizeof(Transform) == 96 && offsetof(Transform, position) == 32 && offsetof(Transform, scale) == 64);

    inline double Mix(double a, double b, double t) { return a + (b - a) * t; }
    inline Vec Mix(const Vec& a, const Vec& b, double t) { return a + (b - a) * t; }

    inline double Dot(const Quat& a, const Quat& b)
    {
        return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    }

    // More than a quarter turn. The way round is anyone's guess, and a fighter
    // that turns to face the other way would be drawn edge on.
    inline bool Turned(const Quat& a, const Quat& b) { return !(std::abs(Dot(a, b)) >= 0.7071); }

    // Both signs describe the same rotation, so take the nearer one.
    inline Quat Mix(const Quat& a, const Quat& b, double t)
    {
        if (Turned(a, b)) return b;
        const double sign = Dot(a, b) < 0 ? -1 : 1;
        Quat q{ Mix(a.x * sign, b.x, t), Mix(a.y * sign, b.y, t), Mix(a.z * sign, b.z, t), Mix(a.w * sign, b.w, t) };
        const double size = std::sqrt(Dot(q, q));
        return { q.x / size, q.y / size, q.z / size, q.w / size };
    }

    inline Transform Mix(const Transform& a, const Transform& b, double t)
    {
        Transform out = b;
        out.rotation = Mix(a.rotation, b.rotation, t);
        out.position = Mix(a.position, b.position, t);
        out.scale = Mix(a.scale, b.scale, t);
        return out;
    }

    inline bool Finite(const Transform& t)
    {
        const double sum = t.rotation.x + t.rotation.y + t.rotation.z + t.rotation.w +
            t.position.x + t.position.y + t.position.z + t.scale.x + t.scale.y + t.scale.z;
        return std::isfinite(sum);
    }

    inline double AngleMix(double a, double b, double t)
    {
        return a + std::remainder(b - a, 360.0) * t;
    }

    // A swap to another place, side or shape rather than movement.
    inline bool Cut(const Transform& a, const Transform& b, double limit)
    {
        return !Finite(a) || !Finite(b) || (b.position - a.position).length() > limit ||
            a.scale.x * b.scale.x < 0 || a.scale.y * b.scale.y < 0 || a.scale.z * b.scale.z < 0;
    }

    // Where the picture falls between two fight updates. It trails the fight
    // by one update, so both ends are always known.
    struct Phase
    {
        bool step, blend;
        double t;
    };

    struct Clock
    {
        int from = -1, to = -1;

        // The target counts fight updates and includes the unfinished one.
        Phase Next(int frame, double target)
        {
            const bool step = frame != to;
            if (step)
            {
                from = to >= 0 && frame > to && frame - to <= 3 ? to : -1;
                to = frame;
            }
            const double t = (target - 1 - from) / (to - from);
            if (from < 0 || !(t >= -1 && t <= 2)) return { step, false, 1 };
            return { step, true, t < 0 ? 0 : t > 1 ? 1 : t };
        }
    };
}
