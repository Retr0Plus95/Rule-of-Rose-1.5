/* How the launcher looks, and nothing else (launcher.h): the menu over the running game, or over the title of 2006, and the picture book of what is new. The words are the
 * game's own: the hand of its title, the handwriting of her bag and its plain letters, out of the player's disc while the game runs. */
#include "ror15/launcher.h"
#include "ror15/newer.h"
#include "ror15/report.h"

#include "ror15/ui/crayon.h"
#include "ror15/ui/film.h"
#include "ror15/ui/slate.h"
#include "ror15/ui/ui.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <vector>

namespace ror15::launcher
{
namespace
{
constexpr float FILM_RATE = 25.0f;       /* as tools/try.py makes them */

float ease(float t)
{
    return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
}

int beat(float often)
{
    return (int)(ImGui::GetTime() * often) % 3;
}

/* One line of the menu. at: left end, or the middle, of its line of writing. */
Box line(ImDrawList *draw, ImVec2 at, float u, const Entry &e, bool chosen, float alpha, bool middle)
{
    const float  size = u * (chosen ? 1.42f : 1.14f), wide = titleWide(e.name, size);
    const ImVec2 p(middle ? at.x - wide * 0.5f : at.x, at.y);
    titleHand(draw, ImVec2(p.x + 1.2f * u, p.y + 1.2f * u), size, e.name, IM_COL32(0, 0, 0, (int)(200.0f * alpha)), chosen);
    titleHand(draw, p, size, e.name, slate::faded(chosen ? slate::PLAIN : slate::CHALK, alpha), chosen);
    return { ImVec2(p.x - 14.0f * u, p.y - 21.0f * u), ImVec2(p.x + wide + 10.0f * u, p.y + 9.0f * u) };
}

std::vector<Box> start(ImDrawList *draw, const Shown &s)
{
    std::vector<Box> boxes;
    const float      u = slate::unit(s.a, s.b), t = ease(s.there), W = s.b.x - s.a.x;
    if (!s.over)                                /* the picture of 2006 has the name in it: the lines stand below, as they did */
    {
        const float step = s.entries.size() > 6 ? 18.5f : s.entries.size() > 5 ? 22.0f : 26.0f;
        for (int i = 0; i < (int)s.entries.size(); i++)
        {
            boxes.push_back(line(draw, ImVec2((s.a.x + s.b.x) * 0.5f, s.a.y + (306.0f + step * (float)i) * u), u * 0.86f, s.entries[(std::size_t)i], i == s.chosen, t, true));
            boxes.back().a.y = s.a.y + (306.0f + step * (float)i - step * 0.72f) * u;
            boxes.back().b.y = boxes.back().a.y + step * u;
        }
        return boxes;
    }
    const ImU32 dark = IM_COL32(6, 5, 7, (int)(226.0f * t)), none = IM_COL32(6, 5, 7, 0), half = IM_COL32(6, 5, 7, (int)(140.0f * t));
    const float x1 = s.a.x + W * 0.22f, x2 = s.a.x + W * 0.47f;
    draw->AddRectFilledMultiColor(s.a, ImVec2(x1, s.b.y), dark, half, half, dark);
    draw->AddRectFilledMultiColor(ImVec2(x1, s.a.y), ImVec2(x2, s.b.y), half, none, none, half);
    const float left = s.a.x + 40.0f * u - (1.0f - t) * 30.0f * u;
    bigName(draw, ImVec2(left - 18.0f * u, s.a.y + 24.0f * u), 236.0f * u, slate::faded(slate::PLAIN, t * 0.96f));
    float y = s.a.y + 178.0f * u;
    /* a new page writes itself, the string comes after it, and goes from one word to the next */
    static double s_began, s_drawn;
    static float  s_y, s_wide, s_goal;
    const double  time = slate::now();
    if (time - s_drawn > 0.5 || time < s_drawn)
        s_began = time, s_y = 0.0f;
    const float dt = (float)std::clamp(time - s_drawn, 0.0, 0.1), age = (float)(time - s_began);
    s_drawn = time;
    const auto written = [&](int i) { return std::clamp((age - 0.15f - 0.09f * (float)i) / 0.45f, 0.0f, 1.0f); };
    if (s_y > 0.0f)
        candle(draw, ImVec2(left + s_wide * 0.5f, s_y - 8.0f * u), s_wide * 0.5f, u, t);
    dust(draw, s.a, s.b, ImVec2(left + s_wide * 0.5f, s_y), u, t);
    if (!s.asks.empty())                        /* the question stands where the menu stood */
    {
        slate::hand(draw, ImVec2(left + 1.2f * u, y - 10.8f * u), u * 1.2f, s.asks, IM_COL32(0, 0, 0, (int)(200.0f * t)));
        slate::hand(draw, ImVec2(left, y - 12.0f * u), u * 1.2f, s.asks, slate::faded(slate::PLAIN, t));
        slate::text(draw, ImVec2(left + 1.0f, y + 21.0f * u), u * 0.82f, s.tells, IM_COL32(0, 0, 0, (int)(200.0f * t)));
        slate::text(draw, ImVec2(left, y + 20.0f * u), u * 0.82f, s.tells, slate::faded(slate::BRIGHT, t));
        y += (s.page == WEARS ? 62.0f : 66.0f) * u;
    }
    for (int i = 0; i < (int)s.entries.size(); i++)
    {
        const Entry &e = s.entries[(std::size_t)i];
        const bool   chosen = i == s.chosen;
        const float  in = chosen ? 6.0f * u : 0.0f;
        const float  there = written(i);
        draw->PushClipRect(s.a, ImVec2(left - 4.0f * u + there * 260.0f * u, s.b.y));
        Box          box = line(draw, ImVec2(left + in, y), u, e, chosen, t, false);
        draw->PopClipRect();
        if (chosen)
        {
            const float goal = y + (e.words.empty() ? 8.0f : 26.0f) * u, wide = !e.value.empty() ? s_wide : std::max(box.b.x - left - 6.0f * u, e.words.empty() ? 0.0f : slate::textSize(e.words, u * 0.82f).x + 6.0f * u), near = 1.0f - std::exp(-dt * 11.0f);
            if (s_y <= 0.0f)
                s_y = goal, s_wide = wide;
            s_y += (goal - s_y) * near, s_wide += (wide - s_wide) * near, s_goal = goal;
        }
        if (!e.value.empty())                   /* what is chosen stands beside it; arrows say that there is more */
        {
            const std::string words = chosen ? "<  " + e.value + "  >" : e.value;
            const ImVec2      at(left + 78.0f * u, y - 13.0f * u);
            draw->PushClipRect(s.a, ImVec2(left - 4.0f * u + there * 420.0f * u, s.b.y));
            slate::text(draw, ImVec2(at.x + 1.0f, at.y + 1.0f), u * 0.9f, words, IM_COL32(0, 0, 0, (int)(200.0f * t)));
            slate::text(draw, at, u * 0.9f, words, slate::faded(chosen ? slate::PLAIN : slate::CHALK, t));
            draw->PopClipRect();
            box.b.x = at.x + slate::textSize(words, u * 0.9f).x + 10.0f * u;
            if (chosen)
                s_wide += (box.b.x - left - 6.0f * u - s_wide) * (1.0f - std::exp(-dt * 11.0f));
        }
        if (!e.words.empty())
        {
            y += 17.0f * u;
            draw->PushClipRect(s.a, ImVec2(left - 4.0f * u + there * 420.0f * u, s.b.y));
            slate::text(draw, ImVec2(left + in + 1.0f, y - 8.0f * u + 1.0f), u * 0.82f, e.words, IM_COL32(0, 0, 0, (int)(200.0f * t)));
            slate::text(draw, ImVec2(left + in, y - 8.0f * u), u * 0.82f, e.words, slate::faded(chosen ? slate::BRIGHT : slate::PENCIL, t));
            draw->PopClipRect();
            box.b.y = y + 6.0f * u;
        }
        box.a.x = left - 14.0f * u;
        box.b.x = std::max(box.b.x, left + 120.0f * u);
        boxes.push_back(box);
        y += (s.page == WEARS ? 26.0f : s.entries.size() > 8 ? 25.0f : s.entries.size() > 7 ? 27.5f : 32.0f) * u;
    }
    redString(draw, s.a, left, s_y, s_wide, u, (age - 1.0f) / 0.8f, t, std::min(std::fabs(s_goal - s_y) / (20.0f * u), 1.0f));
    if (!s.book)
    {
        static const std::string s_version = [] {
            const std::string is = report::version();
            return "Early version" + (newer::mine().empty() ? std::string() : " " + newer::mine()) + (is.starts_with("unknown") ? std::string() : " " + is.substr(0, is.find(',')));
        }();
        constexpr char KEYS[] = "F3, or Select held: the Workshop, at any time";
        const float    at = s.b.x - 40.0f * u - slate::textSize(s_version, u * 0.72f).x;
        const bool     narrow = !s.book && at < left + slate::textSize(KEYS, u * 0.72f).x + 24.0f * u;       /* no room for both in one line: the version goes to the top */
        slate::text(draw, ImVec2(at, narrow ? s.a.y + 12.0f * u : s.b.y - 26.0f * u), u * 0.72f, s_version, slate::faded(slate::PENCIL, t * 0.7f));
        if (!s.book)
            slate::text(draw, ImVec2(left, s.b.y - 26.0f * u), u * 0.72f, KEYS, slate::faded(slate::PENCIL, t * 0.9f));
    }
    return boxes;
}

/* ---- the book ---- */
/* The film or the picture of one thing; null while there is none. *has: it only hasn't come yet. */
ImTextureData *filmOf(const char *name, bool *has)
{
    static const char *const         s_folder = std::getenv("ROR15_BOOK");
    static std::unique_ptr<ui::Film> s_film;
    static std::string               s_name, s_picture;
    static double                    s_began;
    *has = false;
    if (s_folder == nullptr || name == nullptr)
        return nullptr;
    if (s_name != name)
    {
        s_name = name;
        s_film.reset();
        s_picture.clear();
        s_began = -1.0;
        const std::string way = std::string(s_folder) + "/" + name;
        std::error_code   ec;
        if (std::filesystem::exists(way + ".mp4", ec))
            s_film = std::make_unique<ui::Film>(way + ".mp4");
        else if (std::filesystem::exists(way + ".png", ec))
            s_picture = way + ".png";
    }
    *has = s_film != nullptr || !s_picture.empty();
    if (s_film == nullptr)
        return s_picture.empty() ? nullptr : ui::photo(s_picture);
    const int many = s_film->pictures();
    if (many == 0)
    {
        *has = !s_film->failed();
        return nullptr;
    }
    if (s_began < 0.0)
        s_began = ImGui::GetTime();
    const int n = (int)((ImGui::GetTime() - s_began) * FILM_RATE);
    return s_film->show(s_film->whole() ? n % many : std::min(n, many - 1));
}

ImVec2 turned(ImVec2 p, ImVec2 round, float angle)
{
    const float c = std::cos(angle), s = std::sin(angle), x = p.x - round.x, y = p.y - round.y;
    return ImVec2(round.x + x * c - y * s, round.y + x * s + y * c);
}

/* A ring in red crayon, drawn round a word in one go and a bit further. */
void ring(ImDrawList *draw, ImVec2 a, ImVec2 b, float u, ImU32 color)
{
    const ImVec2 m((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f), r((b.x - a.x) * 0.5f, (b.y - a.y) * 0.5f);
    for (int pass = 0; pass < 2; pass++)
    {
        ImVec2 p[44];
        for (int i = 0; i < 44; i++)
        {
            const float w = -2.4f + (float)i * 0.158f, out = 1.0f + 0.05f * std::sin(w * 1.5f + (float)pass) + (float)i * 0.0016f;
            p[i] = ImVec2(m.x + std::cos(w) * r.x * out + crayon::wobble(pass * 9 + beat(3.0f), i) * 0.7f * u, m.y + std::sin(w) * r.y * out + crayon::wobble(pass * 9 + 40 + beat(3.0f), i) * 0.7f * u);
        }
        draw->AddPolyline(p, 44, crayon::faded(color, pass == 0 ? 0.85f : 0.45f), 0, (pass == 0 ? 2.2f : 1.4f) * u);
    }
}

/* Her handwriting is chalk: on paper it takes two strokes to be as dark as ink. */
void inked(ImDrawList *draw, ImVec2 at, float u, const std::string &words, ImU32 color, bool lives = false)
{
    slate::hand(draw, at, u, words, color, lives);
    slate::hand(draw, ImVec2(at.x + 0.35f * u, at.y), u, words, color, lives);
}

/* The open book with nothing in it. */
struct Paper
{
    ImVec2 p, q;                                /* the two pages */
    float  u, mid, side, leaf;                  /* a unit, the fold, the edge that stays empty, and how wide one can write */
};
Paper paper(ImDrawList *draw, const Shown &s)
{
    const float      room = s.b.x - s.a.x, high = s.b.y - s.a.y, u = std::min(high / 650.0f, room / 1040.0f), W = 980.0f * u, H = 570.0f * u, t = ease(s.there);
    const ImVec2     p((s.a.x + s.b.x - W) * 0.5f, (s.a.y + s.b.y - H) * 0.5f + (1.0f - t) * high * 0.95f), q(p.x + W, p.y + H);
    const float      mid = (p.x + q.x) * 0.5f, side = 34.0f * u, leaf = W * 0.5f - side * 2.0f;
    draw->AddRectFilled(s.a, s.b, IM_COL32(12, 7, 8, (int)(178.0f * t)));

    /* cover, a few pages below, the two on top, the fold */
    draw->AddRectFilled(ImVec2(p.x - 4.0f * u, p.y + 8.0f * u), ImVec2(q.x + 20.0f * u, q.y + 24.0f * u), IM_COL32(0, 0, 0, 90), 10.0f * u);
    draw->AddRectFilled(ImVec2(p.x - 12.0f * u, p.y - 10.0f * u), ImVec2(q.x + 12.0f * u, q.y + 13.0f * u), IM_COL32(72, 22, 27, 255), 8.0f * u);
    crayon::frame(draw, ImVec2(p.x - 12.0f * u, p.y - 10.0f * u), ImVec2(q.x + 12.0f * u, q.y + 13.0f * u), IM_COL32(30, 10, 12, 255), 3.0f * u, 21);
    for (int i = 3; i > 0; i--)
        draw->AddRectFilled(ImVec2(p.x - (float)i * 1.6f * u, p.y + (float)i * 1.4f * u), ImVec2(q.x + (float)i * 1.6f * u, q.y + (float)i * 1.8f * u), i % 2 != 0 ? IM_COL32(176, 162, 132, 255) : IM_COL32(199, 185, 154, 255), 2.0f);
    crayon::sheet(draw, p, q, p, q);
    constexpr ImU32 DARK = IM_COL32(70, 45, 20, 130), NONE = IM_COL32(70, 45, 20, 0), OLD = IM_COL32(88, 56, 24, 46);
    draw->AddRectFilledMultiColor(ImVec2(mid - 46.0f * u, p.y), ImVec2(mid, q.y), NONE, DARK, DARK, NONE);
    draw->AddRectFilledMultiColor(ImVec2(mid, p.y), ImVec2(mid + 32.0f * u, q.y), DARK, NONE, NONE, DARK);
    draw->AddRectFilledMultiColor(p, ImVec2(p.x + 60.0f * u, q.y), OLD, NONE, NONE, OLD);         /* paper goes brown from its edges */
    draw->AddRectFilledMultiColor(ImVec2(q.x - 60.0f * u, p.y), q, NONE, OLD, OLD, NONE);
    draw->AddRectFilledMultiColor(ImVec2(p.x, q.y - 50.0f * u), q, NONE, NONE, OLD, OLD);

    return { p, q, u, mid, side, leaf };
}

constexpr float CARD = 300.0f / 262.0f, WIDE = 290.0f / 830.0f;            /* the shapes of the drawings of What is new */

/* ---- the storybook of the chapters, the album of the saves, and what is new: photos on the left page, the chosen one large on the right ---- */
void glued(ImDrawList *draw, ImVec2 a, ImVec2 b, ImTextureData *t, float u)
{
    draw->AddRectFilled(ImVec2(a.x + 3.0f * u, a.y + 4.0f * u), ImVec2(b.x + 4.0f * u, b.y + 5.0f * u), IM_COL32(60, 40, 20, 80));
    draw->AddRectFilled(a, b, IM_COL32(196, 182, 150, 255));
    if (t == nullptr)
        return;
    const float own = (float)t->Width / (float)t->Height, shape = (b.x - a.x) / (b.y - a.y), cx = own > shape ? 0.5f * (1.0f - shape / own) : 0.0f, cy = own < shape ? 0.5f * (1.0f - own / shape) : 0.0f;
    draw->AddImage(t->GetTexRef(), a, b, ImVec2(cx, cy), ImVec2(1.0f - cx, 1.0f - cy));
}

void middle(ImDrawList *draw, float x, float y, float u, const std::string &words, ImU32 color)
{
    slate::text(draw, ImVec2(x - slate::textSize(words, u).x * 0.5f, y), u, words, color);
}

std::vector<Box> shelf(ImDrawList *draw, const Shown &s)
{
    std::vector<Box> boxes;
    const auto [p, q, u, mid, side, leaf] = paper(draw, s);
    const bool  tales = s.page == CHAPTERS, news = s.page == NEW_THINGS;
    const int   which = tales ? 0 : news ? 1 : 2;
    const int   under = tail(s.page), many = (int)s.entries.size() - under;
    const float v = 1.42f * u, x = p.x + side, gap = 14.0f * u, wide = (leaf - gap * (ACROSS - 1)) / ACROSS;
    const char *name = tales ? "Chapters" : news ? "What is new" : "Load Game";
    float       top = p.y + 20.0f * u;
    inked(draw, ImVec2(x, top), v * 1.4f, name, crayon::INK);
    top += slate::LINE * v * 1.4f;
    crayon::line(draw, ImVec2(x - 2.0f * u, top), ImVec2(x + slate::handWide(name, v * 1.4f) + 6.0f * u, top - 3.0f * u), crayon::ROSE, 2.8f * u, 5);
    top += 14.0f * u;
    const float foot = q.y - 16.0f * u, step = tales ? (foot - top) / 4.0f : news ? (foot - top) / 3.0f : wide * 0.5625f + 32.0f * u,
                high = tales ? step - 9.0f * u : news ? step - 34.0f * u : wide * 0.5625f;
    const int   rows = std::max(1, (int)((foot - top + 6.0f * u) / step));

    /* the page goes on when the choice leaves it */
    static int s_first[3], s_seen[3];
    int       &first = s_first[which], &seen = s_seen[which];
    if (s.chosen < many)
        seen = s.chosen;
    seen = std::clamp(seen, 0, std::max(many - 1, 0));
    first = std::clamp(first, seen / ACROSS - rows + 1, seen / ACROSS);
    for (int i = 0; i < many; i++)
    {
        const int row = i / ACROSS - first;
        if (row < 0 || row >= rows)
        {
            boxes.push_back({ ImVec2(-10.0f, -10.0f), ImVec2(-10.0f, -10.0f) });
            continue;
        }
        const Entry &e = s.entries[(std::size_t)i];
        const float  w = tales ? std::min(wide, high * 0.98f) : news ? std::min(wide, high * CARD) : wide;
        const ImVec2 a(x + (float)(i % ACROSS) * (wide + gap) + (wide - w) * 0.5f, top + (float)row * step), b(a.x + w, a.y + high);
        if (tales)
        {
            if (ImTextureData *t = ui::photo(e.picture))
                draw->AddImage(t->GetTexRef(), a, b);
            middle(draw, (a.x + b.x) * 0.5f + 2.0f * u, b.y - high * 0.19f, v * 0.62f, "Chapter " + std::to_string(e.number), e.shut ? crayon::faded(crayon::INK, 0.6f) : crayon::INK);
        }
        else
        {
            if (news)
            {
                const float h = std::min(v * 0.86f, wide / slate::handWide(e.name, 1.0f)), grows = i == s.chosen ? 4.0f * u : 0.0f;
                if (ImTextureData *t = ui::photo(e.card))
                    draw->AddImage(t->GetTexRef(), ImVec2(a.x - grows, a.y - grows), ImVec2(b.x + grows, b.y + grows));
                inked(draw, ImVec2((a.x + b.x - slate::handWide(e.name, h)) * 0.5f, b.y + 5.0f * u), h, e.name, i == s.chosen ? crayon::ROSE : e.lit ? crayon::INK : crayon::faded(crayon::FADED, 0.8f), i == s.chosen);
            }
            else
            {
                glued(draw, a, b, ui::photo(e.picture), u);
                crayon::frame(draw, a, b, IM_COL32(12, 9, 9, 255), 3.4f * u, 70 + i);
                slate::text(draw, ImVec2(a.x, b.y + 5.0f * u), v * std::min(0.6f, 0.6f * wide / std::max(1.0f, slate::textSize(e.value, v * 0.6f).x)), e.value, crayon::faded(crayon::INK, 0.85f));
            }
        }
        if (i == s.chosen)
        {
            for (const float out : { 4.0f, 5.6f })
                if (!news)                      /* the drawings have a frame of their own */
                draw->AddRect(ImVec2(a.x - out * u, a.y - out * u), ImVec2(b.x + out * u, b.y + out * u), IM_COL32(150, 27, 37, 255), 2.0f * u, 0, 1.7f * u);
            crayon::rose(draw, ImVec2(b.x - 14.0f * u, a.y - 20.0f * u), 34.0f * u);
        }
        boxes.push_back({ a, ImVec2(b.x, b.y + (tales ? 0.0f : 22.0f * u)) });
    }
    if (many > rows * ACROSS)                   /* how far down one is */
    {
        const float all = (float)((many + ACROSS - 1) / ACROSS), h = foot - top, sx = p.x + side * 0.45f;
        crayon::line(draw, ImVec2(sx, top + h * (float)first / all), ImVec2(sx, top + h * std::min(1.0f, (float)(first + rows) / all)), crayon::faded(crayon::ROSE, 0.7f), 3.0f * u, 9);
    }

    /* right: the chosen one */
    const float rx = mid + side;
    float       y = p.y + 34.0f * u;
    if (many == 0)
        slate::text(draw, ImVec2(rx, y), v * 0.96f, "Still empty. The game keeps a place at every door by itself.", crayon::INK, leaf);
    else
    {
        const Entry &one = s.entries[(std::size_t)seen];
        if (tales)
        {
            const float size = 226.0f * u;
            if (ImTextureData *t = ui::photo(one.picture))
                draw->AddImage(t->GetTexRef(), ImVec2(rx + (leaf - size) * 0.5f, y), ImVec2(rx + (leaf + size) * 0.5f, y + size));
            y += size + 20.0f * u;
        }
        else
        {
            const ImVec2   b(rx + leaf, y + leaf * 0.5625f);
            bool           has = false;
            ImTextureData *film = news ? filmOf(one.film, &has) : nullptr;
            if (news && film == nullptr)        /* no film, or not yet: the drawing, where the film will be */
            {
                const float high_ = leaf * WIDE, from = has ? (y + b.y - high_) * 0.5f : y + 6.0f * u;
                if (ImTextureData *t = ui::photo(one.picture))
                    draw->AddImage(t->GetTexRef(), ImVec2(rx, from), ImVec2(rx + leaf, from + high_));
                y = has ? b.y + 24.0f * u : from + high_ + 26.0f * u;
            }
            else
            {
                glued(draw, ImVec2(rx, y), b, film != nullptr ? film : ui::photo(one.picture), u);
                crayon::frame(draw, ImVec2(rx, y), b, IM_COL32(12, 9, 9, 255), 5.0f * u, 64);
                y = b.y + 24.0f * u;
            }
        }
        inked(draw, ImVec2(rx, y), v * 1.2f, one.name, crayon::ROSE);
        y += slate::LINE * v * 1.2f + 8.0f * u;
        slate::text(draw, ImVec2(rx, y), v * 0.92f, one.words, crayon::INK, leaf);
        y += slate::textSize(one.words, v * 0.92f, leaf).y + 9.0f * u;
        slate::text(draw, ImVec2(rx, y), v * 0.86f, one.below, crayon::faded(crayon::INK, 0.75f), leaf);
        if (news)
        {
            const float foot_ = q.y - 66.0f * u;
            float       wx = rx + 12.0f * u;
            for (const auto &[word, on_] : { std::pair("new", one.lit), std::pair("as in 2006", !one.lit) })
            {
                const float size = v * 0.98f, w = slate::handWide(word, size);
                inked(draw, ImVec2(wx, foot_), size, word, on_ ? crayon::INK : crayon::faded(crayon::FADED, 0.8f));
                if (on_)
                    ring(draw, ImVec2(wx - 12.0f * u, foot_ - 5.0f * u), ImVec2(wx + w + 12.0f * u, foot_ + slate::LINE * size + 4.0f * u), u, crayon::ROSE);
                wx += w + 40.0f * u;
            }
        }
    }
    float by = q.y - 28.0f * u - 38.0f * u * (float)under;
    for (int i = many; i < (int)s.entries.size(); i++, by += 38.0f * u)
    {
        const Entry &e = s.entries[(std::size_t)i];
        const bool   chosen = i == s.chosen;
        const float  h = v * 0.98f, w = slate::handWide(e.name, h), bx = q.x - side - w;
        inked(draw, ImVec2(bx, by), h, e.name, chosen ? crayon::ROSE : crayon::INK, chosen);
        crayon::line(draw, ImVec2(bx, by + slate::LINE * h + 1.0f * u), ImVec2(bx + w, by + slate::LINE * h), chosen ? crayon::ROSE : crayon::faded(crayon::FADED, 0.6f), (chosen ? 2.6f : 1.3f) * u, 40 + i);
        boxes.push_back({ ImVec2(bx - 8.0f * u, by - 4.0f * u), ImVec2(bx + w + 8.0f * u, by + 33.0f * u) });
    }
    return boxes;
}
} // namespace

std::vector<Box> look(ImDrawList *draw, const Shown &s)
{
    return s.page == NEW_THINGS || s.page == CHAPTERS || s.page == SAVES ? shelf(draw, s) : start(draw, s);
}

void waits(ImDrawList *draw, ImVec2 a, ImVec2 b, float there)
{
    const float u = slate::unit(a, b), wide = 250.0f * u;
    draw->AddRectFilled(a, b, IM_COL32(5, 4, 5, (int)(255.0f * std::min(1.0f, there * 1.3f))));
    bigName(draw, ImVec2((a.x + b.x - wide) * 0.5f, a.y + (b.y - a.y) * 0.34f), wide, slate::faded(slate::BRIGHT, there * (0.78f + 0.12f * std::sin((float)ImGui::GetTime() * 1.8f))));
}
} // namespace ror15::launcher
