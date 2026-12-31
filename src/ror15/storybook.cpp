#include "ror15/storybook.h"

#include "ror15/home.h"
#include "ror15/ui/ui.h"
#include "rosepan/rendering/rosepan_renderer.h"

#include <SDL3/SDL.h>
#include <imgui.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace ror15::storybook
{
namespace
{
/* art/storybook.py has the same numbers: the page, and the place for the picture on it */
constexpr float PAGE_W = 430.0f, PAGE_H = 520.0f, AT_X = 32.0f, AT_Y = 78.0f, PIC_W = 366.0f, PIC_H = 264.0f;
constexpr int   WIDE = 480, HIGH = 346;                     /* a crayon picture */
constexpr float PI = 3.14159265f, COMES = 0.45f, GOES = 0.75f;
constexpr double EVERY = 0.22;                              /* seconds from one picture to the next */

/* ---- a picture in crayon ---- */

/* What the thread that draws and the game both know. The game may forget it: then nobody takes the result. */
struct Drawing
{
    std::string                photo;                       /* of the game, small */
    std::vector<unsigned char> pixels;                      /* WIDE x HIGH, four each */
    std::atomic<int>           state = 0;                   /* 0: waits for the photo, 1: is being drawn, 2: finished, 3: nothing came */
    ImTextureData             *texture = nullptr;
    double                     asked = 0.0;
};

float grainOf(int x, int y, unsigned seed)
{
    unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xffff) / 65535.0f;
}

float soft(float x, float y, unsigned seed)                 /* between the corners of a cell */
{
    const int   i = (int)std::floor(x), j = (int)std::floor(y);
    const float u = x - (float)i, v = y - (float)j, s = u * u * (3.0f - 2.0f * u), t = v * v * (3.0f - 2.0f * v);
    return std::lerp(std::lerp(grainOf(i, j, seed), grainOf(i + 1, j, seed), s), std::lerp(grainOf(i, j + 1, seed), grainOf(i + 1, j + 1, seed), s), t);
}

using Plane = std::vector<float>;

void blur(Plane &p, int radius)                             /* a box, twice: near enough */
{
    Plane q(p.size());
    for (int pass = 0; pass < 2; pass++)
    {
        for (int y = 0; y < HIGH; y++)
            for (int x = 0; x < WIDE; x++)
            {
                float sum = 0.0f;
                for (int k = -radius; k <= radius; k++)
                    sum += p[(std::size_t)(y * WIDE + std::clamp(x + k, 0, WIDE - 1))];
                q[(std::size_t)(y * WIDE + x)] = sum / (float)(2 * radius + 1);
            }
        for (int y = 0; y < HIGH; y++)
            for (int x = 0; x < WIDE; x++)
            {
                float sum = 0.0f;
                for (int k = -radius; k <= radius; k++)
                    sum += q[(std::size_t)(std::clamp(y + k, 0, HIGH - 1) * WIDE + x)];
                p[(std::size_t)(y * WIDE + x)] = sum / (float)(2 * radius + 1);
            }
    }
}

/* Few flat colours in slanting strokes of wax, and dark uneven lines where something ends. Rooms by night are made light first: as they are, the page would be a black spot. */
bool crayons(Drawing &d, unsigned seed)
{
    SDL_Surface *file = SDL_LoadPNG(d.photo.c_str()), *image = file != nullptr ? SDL_ConvertSurface(file, SDL_PIXELFORMAT_RGBA32) : nullptr;
    SDL_DestroySurface(file);
    if (image == nullptr)
        return false;
    const std::size_t all = (std::size_t)WIDE * HIGH;
    Plane             c[3] = { Plane(all), Plane(all), Plane(all) }, light(all);
    const auto        black = [&](int y) {                  /* a scene has bars above and below: they are no part of the drawing */
        const unsigned char *p = static_cast<unsigned char *>(image->pixels) + y * image->pitch;
        for (int x = 0; x < image->w; x++)
            if (p[x * 4] + p[x * 4 + 1] + p[x * 4 + 2] > 24)
                return false;
        return true;
    };
    int above = 0, below = 0;
    while (above < image->h / 3 && black(above))
        above++;
    while (below < image->h / 3 && black(image->h - 1 - below))
        below++;
    above += above > 0 ? 3 : 0;                             /* its edge is half dark */
    below += below > 0 ? 3 : 0;
    const float high = (float)(image->h - above - below), scale = std::min((float)image->w / WIDE, high / HIGH), left = ((float)image->w - WIDE * scale) * 0.5f, top = (float)above + (high - HIGH * scale) * 0.5f;
    for (int y = 0; y < HIGH; y++)
        for (int x = 0; x < WIDE; x++)
        {
            const int sx = std::clamp((int)(left + ((float)x + 0.5f) * scale), 0, image->w - 1), sy = std::clamp((int)(top + ((float)y + 0.5f) * scale), 0, image->h - 1);
            const unsigned char *p = static_cast<unsigned char *>(image->pixels) + sy * image->pitch + sx * 4;
            for (int k = 0; k < 3; k++)
                c[k][(std::size_t)(y * WIDE + x)] = (float)p[k] / 255.0f;
        }
    SDL_DestroySurface(image);
    for (Plane &p : c)
        blur(p, 1);
    for (std::size_t i = 0; i < all; i++)
        light[i] = 0.3f * c[0][i] + 0.55f * c[1][i] + 0.15f * c[2][i];
    Plane order = light;
    std::sort(order.begin(), order.end());
    const float dark = order[all / 50], bright = std::max(order[all - all / 50], dark + 0.04f);
    const float middle = std::clamp((order[all / 2] - dark) / (bright - dark), 0.02f, 0.98f), bend = std::clamp(std::log(0.56f) / std::log(middle), 0.28f, 1.2f);     /* half of it is lighter than this */
    Plane tone(all);
    for (std::size_t i = 0; i < all; i++)
        tone[i] = std::pow(std::clamp((light[i] - dark) / (bright - dark), 0.0f, 1.0f), bend);
    Plane wide = tone, flat = tone;
    blur(wide, 5);
    blur(flat, 2);
    d.pixels.resize(all * 4);
    for (int y = 0; y < HIGH; y++)
        for (int x = 0; x < WIDE; x++)
        {
            const std::size_t i = (std::size_t)(y * WIDE + x);
            const float       fine = grainOf(x, y, seed), wob = soft((float)x / 40.0f, (float)y / 40.0f, seed) * 26.0f, paper = 0.93f + 0.07f * soft((float)x / 9.0f, (float)y / 9.0f, seed + 3);
            const float       step = 0.24f + 0.76f * std::round(flat[i] * 5.0f) / 5.0f;        /* never quite black: wax on paper */
            const float       slant = step < 0.45f ? 1.0f : -0.55f, stroke = 0.5f + 0.5f * std::sin(((float)x * slant + (float)y + wob) * 0.95f);
            const float       cover = std::clamp(stroke * 0.55f + fine * 0.7f - 0.08f + (1.0f - step) * 0.4f, 0.0f, 1.0f) * 0.9f;
            const float       gx = tone[(std::size_t)(y * WIDE + std::min(x + 1, WIDE - 1))] - tone[(std::size_t)(y * WIDE + std::max(x - 1, 0))];
            const float       gy = tone[(std::size_t)(std::min(y + 1, HIGH - 1) * WIDE + x)] - tone[(std::size_t)(std::max(y - 1, 0) * WIDE + x)];
            const float       away = std::max(0.0f, wide[i] - tone[i]);                       /* a line is what is darker than all round it, and where two things meet */
            const float       ink = std::clamp((std::hypot(gx, gy) - 0.075f) * 5.5f + std::max(0.0f, away - 0.05f) * 3.2f, 0.0f, 0.85f) * (0.6f + 0.5f * fine);
            static constexpr float PAPER[3] = { 0.89f, 0.83f, 0.70f }, INK[3] = { 0.17f, 0.12f, 0.13f };
            for (int k = 0; k < 3; k++)
            {
                const float hue = std::clamp(1.0f + (c[k][i] / std::max(light[i], 0.02f) - 1.0f) * 1.5f, 0.35f, 1.9f), wax = std::clamp(step * hue, 0.0f, 1.0f);
                const float on = std::lerp(PAPER[k] * paper, wax * (0.35f + 0.65f * PAPER[k]) * 1.05f, cover);
                d.pixels[i * 4 + (std::size_t)k] = (unsigned char)(255.0f * std::clamp(std::lerp(on, INK[k], ink), 0.0f, 1.0f));
            }
            const float edge = (float)std::min({ x, WIDE - 1 - x, y, HIGH - 1 - y }) / 7.0f - soft((float)x / 6.0f, (float)y / 6.0f, seed + 5) * 0.8f + 0.4f;        /* the crayon ends unevenly */
            d.pixels[i * 4 + 3] = (unsigned char)(255.0f * std::clamp(edge, 0.0f, 1.0f));
        }
    return true;
}

/* ---- the book ---- */

struct Leaf
{
    std::shared_ptr<Drawing> drawing;
    double                   turned = -1.0;                 /* it began to turn then */
    float                    lasts = 0.5f;
};

std::vector<Leaf> s_leaves;                                 /* the last one lies open */
std::shared_ptr<Drawing> s_next;                            /* on its way */
double s_opened = -100.0, s_closed = -100.0, s_lastTurn;
bool   s_open;
int    s_came;

double now()
{
    return (double)SDL_GetTicksNS() * 1e-9;
}

float ease(float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

std::string file(const char *name)
{
    const char *folder = home::setting("ROR15_PROJECT");
    return folder == nullptr ? "" : std::string(folder) + "/mods/ror15/storybook/" + name + ".png";
}

void forgets()
{
    for (Leaf &l : s_leaves)
        if (l.drawing->texture != nullptr)
            ui::giveBack(l.drawing->texture);
    s_leaves.clear();
    s_next.reset();
}

/* One picture at a time: the photo is asked for, comes some frames later, is drawn beside the game, and lies in the book then. */
void takes()
{
    if (s_next == nullptr)
    {
        if (!s_open || RosePan_RendererKeepsPicture() || (!s_leaves.empty() && now() - s_lastTurn < EVERY))
            return;
        static int      s_number;
        std::error_code ec;
        s_next = std::make_shared<Drawing>();
        s_next->photo = (std::filesystem::temp_directory_path(ec) / ("ror15-page-" + std::to_string(SDL_GetTicksNS()) + "-" + std::to_string(++s_number) + ".png")).string();
        s_next->asked = now();
        RosePan_RendererKeepPhoto(s_next->photo.c_str(), WIDE);
        return;
    }
    std::error_code ec;
    if (s_next->state == 0 && std::filesystem::exists(s_next->photo, ec))
    {
        s_next->state = 1;
        std::thread([d = s_next, seed = (unsigned)s_came + 11u] {
            const bool      good = crayons(*d, seed);
            std::error_code gone;
            std::filesystem::remove(d->photo, gone);
            d->state = good ? 2 : 3;
        }).detach();
    }
    else if (s_next->state == 0 && now() - s_next->asked > 0.7)
        s_next.reset();
    else if (s_next->state == 3)
        s_next.reset();
    else if (s_next->state == 2)
    {
        s_next->texture = ui::textureOf(WIDE, HIGH);
        for (int y = 0; y < HIGH; y++)
            std::memcpy(s_next->texture->GetPixelsAt(0, y), s_next->pixels.data() + (std::size_t)y * WIDE * 4, (std::size_t)WIDE * 4);
        ui::filled(s_next->texture);
        s_next->pixels = {};
        const double t = now();
        if (!s_leaves.empty())
        {
            s_leaves.back().turned = t;
            s_leaves.back().lasts = std::clamp(0.62f - 0.06f * (float)s_came, 0.34f, 0.62f);        /* faster and faster */
        }
        s_leaves.push_back({ std::move(s_next) });
        s_next.reset();
        s_lastTurn = t;
        s_came++;
        while (s_leaves.size() > 2 && s_leaves[1].turned >= 0.0 && t - s_leaves[1].turned > s_leaves[1].lasts)           /* the last one that is over lies open at the left */
        {
            ui::giveBack(s_leaves.front().drawing->texture);
            s_leaves.erase(s_leaves.begin());
        }
    }
}

/* A page on the back of the book: turned 0 lies at the right, 1 at the left. It bends: its edge lags behind. */
struct Sheet
{
    ImDrawList *draw;
    ImVec2      spine;                                      /* the middle of the book */
    float       u;
    float       alpha;

    void lays(ImTextureData *what, float turned, float x0, float y0, float x1, float y1, bool back) const           /* the part of the page from x0, y0 to x1, y1, in points of the page */
    {
        if (what == nullptr)
            return;
        constexpr int N = 28;
        const float   theta = turned * PI, bend = 1.05f * std::sin(theta), step = PAGE_W / (float)N;
        float         x = 0.0f, z = 0.0f;
        ImVec2        lastTop, lastBottom;
        float         lastS = 0.0f;
        bool          had = false;
        const auto    point = [&](float px, float pz, float py) {
            const float f = 1.0f / (1.0f - pz / 1900.0f);
            return ImVec2(spine.x + px * f * u, spine.y + ((py - PAGE_H * 0.5f) * f - (f - 1.0f) * 60.0f) * u);
        };
        for (int i = 0; i <= N; i++)
        {
            const float s = (float)i * step, share = s / PAGE_W, angle = theta - bend * std::sin(PI * std::min(1.0f, share * 1.05f)) * (0.35f + 0.65f * share);
            if (s >= x0 - 0.01f && s - step < x1)
            {
                const float  from = std::clamp(s, x0, x1);
                const float  dx = from - s;                 /* the edge of a picture lies between two bends */
                const ImVec2 t = point(x + std::cos(angle) * dx, z + std::sin(angle) * dx, y0), b = point(x + std::cos(angle) * dx, z + std::sin(angle) * dx, y1);
                const bool   shown = had && (t.x >= lastTop.x) != back;
                if (shown && std::fabs(t.x - lastTop.x) > 0.01f)
                {
                    const float  p = back ? (x1 - lastS) / (x1 - x0) : (lastS - x0) / (x1 - x0), q = back ? (x1 - from) / (x1 - x0) : (from - x0) / (x1 - x0), dim = 0.62f + 0.38f * std::fabs(std::cos(angle)), near = 1.0f - 0.5f * std::exp(-share * 13.0f);
                    const int    l = (int)(255.0f * std::clamp(dim * near, 0.0f, 1.0f));
                    draw->AddImageQuad(what->GetTexRef(), lastTop, t, b, lastBottom, ImVec2(p, 0), ImVec2(q, 0), ImVec2(q, 1), ImVec2(p, 1), IM_COL32(l, l, l, (int)(255.0f * alpha)));
                }
                lastTop = t;
                lastBottom = b;
                lastS = from;
                had = true;
            }
            x += std::cos(angle) * step;
            z += std::sin(angle) * step;
        }
    }
};

ImTextureData *paperOf(int number)                          /* read once, and ours as long as the program runs */
{
    static std::vector<ImTextureData *> s_paper(4, nullptr);
    static bool                         s_read;
    if (!s_read)
    {
        s_read = true;
        for (int i = 0; i < 4; i++)
        {
            SDL_Surface *png = SDL_LoadPNG(file(i == 0 ? "back" : ("page-" + std::to_string(i - 1)).c_str()).c_str()), *image = png != nullptr ? SDL_ConvertSurface(png, SDL_PIXELFORMAT_RGBA32) : nullptr;
            if (image != nullptr)
            {
                s_paper[(std::size_t)i] = ui::textureOf(image->w, image->h);
                for (int y = 0; y < image->h; y++)
                    std::memcpy(s_paper[(std::size_t)i]->GetPixelsAt(0, y), static_cast<unsigned char *>(image->pixels) + y * image->pitch, (std::size_t)image->w * 4);
                ui::filled(s_paper[(std::size_t)i]);
            }
            SDL_DestroySurface(image);
            SDL_DestroySurface(png);
        }
    }
    return s_paper[(std::size_t)number];
}

void thread(ImDrawList *draw, ImVec2 mid, float u, double t, float pull, float gone, float alpha)
{
    const float  top = mid.y - (PAGE_H * 0.5f + 10.0f) * u, sway = (float)(std::sin(t * 5.2) * 16.0 + std::sin(t * 9.1) * 6.0);
    const ImVec2 end(mid.x + ((118.0f + sway) * (1.0f - pull) + pull * 800.0f) * u, mid.y + ((PAGE_H * 0.5f + 60.0f) * (1.0f - pull) - 20.0f * pull) * u);
    std::vector<ImVec2> way;
    for (int i = (int)(46.0f * gone); i <= 46; i++)
    {
        const float s = (float)i / 46.0f;
        way.emplace_back(mid.x + (end.x - mid.x) * std::pow(s, 1.5f) + (float)std::sin((double)s * 7.0 + t * 4.0) * 9.0f * s * (1.0f - pull) * u, top + (end.y - top) * s + std::sin(PI * s) * pull * 170.0f * u);
    }
    if (way.size() < 3)
        return;
    const auto line = [&](float dx, float dy, ImU32 colour, float thick) {
        std::vector<ImVec2> w = way;
        for (ImVec2 &p : w)
            p.x += dx * u, p.y += dy * u;
        draw->AddPolyline(w.data(), (int)w.size(), colour, 0, thick * u);
    };
    const int a = (int)(255.0f * alpha);
    line(4.0f, 6.0f, IM_COL32(40, 26, 22, a * 2 / 5), 5.0f);
    line(0.0f, 0.0f, IM_COL32(176, 24, 34, a), 5.0f);
    line(-1.0f, -1.0f, IM_COL32(222, 70, 70, a), 1.5f);
    const ImVec2 e = way.back();
    for (int j = -3; j <= 3; j++)
        draw->AddLine(e, ImVec2(e.x + (float)j * 3.2f * u, e.y + 22.0f * u), IM_COL32(186, 30, 40, a), 2.0f * u);
    draw->AddCircleFilled(e, 5.0f * u, IM_COL32(150, 18, 28, a));
}
} // namespace

/* A photo that came after nobody waited for it any more, or when the game was closed: gone the next time. */
void sweeps()
{
    std::error_code ec;
    const auto      now = std::filesystem::file_time_type::clock::now();
    for (std::filesystem::directory_iterator it(std::filesystem::temp_directory_path(ec), std::filesystem::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec))
    {
        std::error_code   its;
        const std::string name = it->path().filename().string();
        if (name.rfind("ror15-page-", 0) == 0 && now - it->last_write_time(its) > std::chrono::seconds(30) && !its)
            std::filesystem::remove(it->path(), its);
    }
}

void opens()
{
    forgets();
    std::thread(sweeps).detach();
    s_open = true;
    s_opened = s_lastTurn = now();
    s_came = 0;
}

void closes()
{
    if (s_open)
        s_closed = now();
    s_open = false;
}

bool shows()
{
    return s_open || now() - s_closed < GOES;
}

bool waits()
{
    return s_open && s_next == nullptr && (s_leaves.empty() || now() - s_lastTurn >= EVERY);
}

int pages()
{
    return s_came;
}

void draws(ImDrawList *draw, const ImVec2 &a, const ImVec2 &b)
{
    takes();
    if (!shows())
    {
        if (!s_leaves.empty())
            forgets();
        return;
    }
    const double t = now();
    const float  come = ease((float)(t - s_opened) / COMES), left = s_open ? 0.0f : std::clamp((float)(t - s_closed) / GOES, 0.0f, 1.0f);
    const float  into = ease((left - 0.25f) / 0.4f), alpha = come * (1.0f - ease((left - 0.65f) / 0.35f));
    const float  u = (b.y - a.y) / 720.0f, w = PAGE_W * u, h = PAGE_H * 0.5f * u;
    const ImVec2 mid((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f + 4.0f * u);
    const int    full = (int)(255.0f * alpha);
    ImTextureData *const last = s_leaves.empty() ? nullptr : s_leaves.back().drawing->texture;
    const auto   grows = [&] {
        if (last != nullptr && into > 0.0f)                     /* the last picture grows until it is all there is, and the game comes through it */
        {
            const ImVec2 p(mid.x + AT_X * u, mid.y - h + AT_Y * u), q(p.x + PIC_W * u, p.y + PIC_H * u);
            const float  high = (b.x - a.x) * PIC_H / PIC_W, over = (high - (b.y - a.y)) * 0.5f;
            const ImVec2 to0(a.x, a.y - over), to1(b.x, b.y + over);
            draw->AddImage(last->GetTexRef(), ImVec2(std::lerp(p.x, to0.x, into), std::lerp(p.y, to0.y, into)), ImVec2(std::lerp(q.x, to1.x, into), std::lerp(q.y, to1.y, into)), ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, full));
        }
    };
    if (last != nullptr && into >= 1.0f)                    /* no book behind it any more: it would shine through */
    {
        grows();
        return;
    }
    draw->AddRectFilled(a, b, IM_COL32(20, 13, 12, full));
    for (int i = 6; i > 0; i--)                             /* its shadow on the table */
        draw->AddRectFilled(ImVec2(mid.x - w - (float)(i * 6 - 16) * u, mid.y - h - (float)(i * 6 - 26) * u), ImVec2(mid.x + w + (float)(i * 6 + 16) * u, mid.y + h + (float)(i * 6 + 26) * u), IM_COL32(0, 0, 0, full / 9), 16.0f * u);
    draw->AddRectFilled(ImVec2(mid.x - w - 20.0f * u, mid.y - h - 17.0f * u), ImVec2(mid.x + w + 20.0f * u, mid.y + h + 17.0f * u), IM_COL32(84, 20, 26, full), 10.0f * u);
    draw->AddRect(ImVec2(mid.x - w - 15.0f * u, mid.y - h - 12.0f * u), ImVec2(mid.x + w + 15.0f * u, mid.y + h + 12.0f * u), IM_COL32(128, 44, 46, full), 8.0f * u, 0, 2.0f * u);
    for (int i = 7; i > 0; i--)                             /* the pages below */
        draw->AddRectFilled(ImVec2(mid.x - w - (float)i * 1.7f * u, mid.y - h + (float)i * 1.6f * u), ImVec2(mid.x + w + (float)i * 1.7f * u, mid.y + h + (float)i * 1.9f * u),
                            i % 2 != 0 ? IM_COL32(150 + i * 7, 132 + i * 7, 102 + i * 6, full) : IM_COL32(188, 170, 136, full));
    const Sheet sheet = { draw, mid, u, alpha };
    const auto  page = [&](int number, ImTextureData *picture, float turned) {
        const bool back = turned > 0.5f;                    /* the moment before lies at the left then */
        sheet.lays(paperOf(picture == nullptr ? 0 : 1 + (number + (back ? 1 : 0)) % 3), turned, 0.0f, 0.0f, PAGE_W, PAGE_H, back);
        const float from = back ? PAGE_W - AT_X - PIC_W : AT_X;
        sheet.lays(picture, turned, from, AT_Y, from + PIC_W, AT_Y + PIC_H, back);
    };
    int number = s_came - (int)s_leaves.size();
    ImTextureData *before = nullptr;                        /* what lies at the left */
    int            which = 0;
    for (std::size_t i = 0; i < s_leaves.size(); i++)
        if (s_leaves[i].turned >= 0.0 && t - s_leaves[i].turned >= s_leaves[i].lasts)
        {
            before = s_leaves[i].drawing->texture;
            which = number + (int)i + 1;
        }
    page(which, before, 1.0f);
    if (s_leaves.empty())
        page(0, nullptr, 0.0f);
    else
    {
        page(s_came, last, 0.0f);
    }
    for (int side = 0; side < 2; side++)                    /* those near the table first: at the right the later page lies deeper, at the left the earlier one */
        for (int k = 0; k < (int)s_leaves.size(); k++)
        {
            const int   i = side == 0 ? (int)s_leaves.size() - 1 - k : k;
            const Leaf &l = s_leaves[(std::size_t)i];
            if (l.turned < 0.0)
                continue;
            const float turned = ease((float)(t - l.turned) / l.lasts);
            if (turned < 1.0f && (turned > 0.5f) == (side == 1))
                page(number + i + 1, l.drawing->texture, turned);
        }
    const float pull = ease(left / 0.4f);
    thread(draw, mid, u, t, pull, std::clamp((left - 0.22f) / 0.25f, 0.0f, 1.0f), alpha);
    grows();
}
} // namespace ror15::storybook
