/* Geometry for poses of our own: her bones as matrices in the space of her model (x right, y down, z ahead), each of them whole and not
 * relative to the one above it. */
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace ror15::bones
{
constexpr float PI = 3.14159265f, GRAD = PI / 180.0f;

struct V
{
    float x, y, z;
};
inline V     operator+(V a, V b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
inline V     operator-(V a, V b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
inline V     operator*(V a, float b) { return { a.x * b, a.y * b, a.z * b }; }
inline float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V     cross(V a, V b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
inline float length(V a) { return std::sqrt(dot(a, a)); }
inline V     whole(V a) { const float l = length(a); return l > 1.0e-5f ? a * (1.0f / l) : V{ 0.0f, 0.0f, 0.0f }; }
inline V     mix(V a, V b, float t) { return a + (b - a) * t; }
inline V     beside(V a, V way) { return whole(a - way * dot(a, way)); }       /* what of it lies across way */
inline float ease(float t) { t = std::clamp(t, 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); }
inline float share(float t, float from, float to) { return ease((t - from) / std::max(to - from, 0.001f)); }

struct R                                        /* a turn: where the three axes go */
{
    V x, y, z;
};
constexpr R NONE = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
inline V by(V a, const R &r) { return r.x * a.x + r.y * a.y + r.z * a.z; }
inline V back(V a, const R &r) { return { dot(a, r.x), dot(a, r.y), dot(a, r.z) }; }           /* the other way round */
inline R then(const R &a, const R &b) { return { by(a.x, b), by(a.y, b), by(a.z, b) }; }
inline R around(V n, float a)
{
    const float c = std::cos(a), s = std::sin(a);
    const auto  one = [&](V v) { return v * c + cross(n, v) * s + n * (dot(n, v) * (1.0f - c)); };
    return { one({ 1, 0, 0 }), one({ 0, 1, 0 }), one({ 0, 0, 1 }) };
}
/* What pointed along a, with m across, points along b, with n across. */
inline R onto(V a, V m, V b, V n)
{
    a = whole(a), b = whole(b), m = beside(m, a), n = beside(n, b);
    const V    p = cross(a, m), q = cross(b, n);
    const auto one = [&](V v) { return b * dot(v, a) + n * dot(v, m) + q * dot(v, p); };
    return { one({ 1, 0, 0 }), one({ 0, 1, 0 }), one({ 0, 0, 1 }) };
}
/* The shortest turn from a to b, or a part of it. */
inline R arc(V a, V b, float part = 1.0f)
{
    a = whole(a), b = whole(b);
    const V n = cross(a, b);
    return length(n) < 1.0e-4f ? NONE : around(whole(n), std::atan2(length(n), dot(a, b)) * part);
}
inline R upright(R r)
{
    r.x = whole(r.x);
    r.y = whole(r.y - r.x * dot(r.x, r.y));
    r.z = whole(r.z - r.x * dot(r.x, r.z) - r.y * dot(r.y, r.z));
    return r;
}
inline R mix(const R &a, const R &b, float t) { return upright({ mix(a.x, b.x, t), mix(a.y, b.y, t), mix(a.z, b.z, t) }); }

struct M
{
    float v[16];
    V     at() const { return { v[12], v[13], v[14] }; }
    void  put(V p) { v[12] = p.x, v[13] = p.y, v[14] = p.z; }
    R     turn() const { return { { v[0], v[1], v[2] }, { v[4], v[5], v[6] }, { v[8], v[9], v[10] } }; }
    void  turn(const R &r) { v[0] = r.x.x, v[1] = r.x.y, v[2] = r.x.z, v[4] = r.y.x, v[5] = r.y.y, v[6] = r.y.z, v[8] = r.z.x, v[9] = r.z.y, v[10] = r.z.z; }
};

struct Tree                                     /* who hangs on whom; a parent always comes before its children */
{
    std::vector<int> parent;
    bool under(int node, int top) const
    {
        while (node > top)
            node = parent[(std::size_t)node];
        return node == top;
    }
    /* All of it from top on turns around a point, and is shifted. */
    void moves(M *all, int top, V middle, const R &r, V shift = { 0, 0, 0 }) const
    {
        for (int i = top; i < (int)parent.size(); i++)
            if (under(i, top))
            {
                all[i].turn(then(all[i].turn(), r));
                all[i].put(middle + by(all[i].at() - middle, r) + shift);
            }
    }
    /* It gets this turn, and what hangs on it goes along. */
    void faces(M *all, int node, const R &to) const
    {
        const R is = upright(all[node].turn());
        const auto one = [&](V v) { return by(back(v, is), to); };
        moves(all, node, all[node].at(), { one({ 1, 0, 0 }), one({ 0, 1, 0 }), one({ 0, 0, 1 }) });
    }
    /* An arm or a leg: its end goes to "to", as far as its two bones reach, the joint in the middle points to "pole". The bones keep their lengths. */
    void bends(M *all, int upper, int lower, int end, V to, V pole) const
    {
        const V     a = all[upper].at(), b = all[lower].at(), c = all[end].at();
        const float first = length(b - a), second = length(c - b), far = std::clamp(length(to - a), std::fabs(first - second) + 0.5f, first + second - 0.05f);
        const V     way = whole(to - a), side = beside(pole, way);
        const float along = (first * first - second * second + far * far) / (2.0f * far);
        const V     joint = a + way * along + side * std::sqrt(std::max(first * first - along * along, 0.0f)), tip = a + way * far;
        const V     hinge = whole(cross(way, side) * -1.0f);
        V           was = cross(b - a, c - b);
        if (length(was) < 0.05f * first * second)       /* it was all but straight */
            was = cross(c - a, pole) * -1.0f;
        moves(all, upper, a, onto(b - a, was, joint - a, hinge));
        moves(all, lower, all[lower].at(), onto(all[end].at() - all[lower].at(), hinge, tip - all[lower].at(), hinge));
    }
};
} // namespace ror15::bones
