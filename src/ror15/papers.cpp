/* What she has on paper (papers.h). */
#include "ror15/papers.h"

#include "ror15/buttons.h"
#include "ror15/controls.h"
#include "ror15/hunt.h"
#include "ror15/ror15.h"
#include "ror15/watches.h"
#include "ror15/ui/slate.h"
#include "ror15/ui/ui.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace ror15::papers
{
namespace
{
constexpr float TURNS = 0.34f, OPENS = 0.2f, DRAWS = 0.55f;     /* seconds: a paper is turned round; before that a press isn't for it; a mark is drawn */

struct
{
    std::vector<Paper> all;
    float              left = 0.0846f, top = 0.1135f, wide = 0.2769f, high = 0.2058f;      /* the fields of the poster, parts of it */
} s_all;
struct
{
    std::vector<Paper> pages;
    std::size_t        page = 0;
    double             since = 0.0, turned = -10.0;
    bool               papers = false, back = false, was = false;       /* leafed through; this side is up, and that one before it was turned */
} s_shows;
std::set<std::string> s_backs;                                  /* which ones were last looked at from behind: they come out that way */
struct
{
    int    field = -1;
    double since = 0.0;
} s_mark;                                                       /* the one that is being drawn */

std::string words(std::string of)
{
    std::replace(of.begin(), of.end(), '_', ' ');
    return of;
}

const std::string &key(const Paper &p) { return p.name.empty() ? p.front : p.name; }

bool poster(const std::string &picture) { return picture.compare(0, 6, "poster") == 0; }

Paper known(const std::string &picture)                         /* a page that is shown at a place may be a paper she has, or will have in a moment */
{
    for (const Paper &p : s_all.all)
        if (p.front == picture)
            return p;
    Paper p;
    p.front = picture;
    return p;
}

void comes()
{
    const Paper &p = s_shows.pages[s_shows.page];
    s_shows.since = slate::now();
    s_shows.turned = -10.0;
    s_shows.back = !p.back.empty() && s_shows.papers && s_backs.count(key(p)) != 0;
}

/* Crosses and rings in the red crayon of the child: in the field of a drawer that was opened. */
void fieldsMarked(ImDrawList *draw, const std::string &picture, const std::function<ImVec2(float, float)> &at, float high, float alpha)
{
    if (!poster(picture))
        return;
    constexpr ImU32 RED = IM_COL32(168, 44, 38, 255);
    const float     u = high / 448.0f * 1.25f;
    for (int i = 0; i < yard::ACROSS * yard::DOWN; i++)
    {
        const int kind = yard::opened(i % yard::ACROSS + 1, i / yard::ACROSS + 1);
        if (kind == 0 || (picture == "poster" && i == yard::ACROSS * yard::DOWN - 1))   /* that field is torn off */
            continue;
        const float part = s_mark.field == i ? std::clamp((float)(slate::now() - s_mark.since) / DRAWS, 0.0f, 1.0f) : 1.0f;
        const auto  on = [&](float x, float y) { return at(s_all.left + ((float)(i % yard::ACROSS) + x) * s_all.wide, s_all.top + ((float)(i / yard::ACROSS) + y) * s_all.high); };
        const auto  stroke = [&](const std::vector<ImVec2> &way, float from, float to, int seed) {
            const float       share = std::clamp((part - from) / (to - from), 0.0f, 1.0f);
            const std::size_t many = (std::size_t)std::lround(share * (float)way.size());
            if (many >= 2)
                slate::stroke(draw, std::vector<ImVec2>(way.begin(), way.begin() + (std::ptrdiff_t)many), u, slate::faded(RED, alpha), seed, false, 2.6f);
        };
        if (kind > 1)                                           /* something for the hunt was in there */
        {
            std::vector<ImVec2> way;
            for (int k = 0; k <= 28; k++)
            {
                const float a = -2.0f + 6.9f * (float)k / 28.0f, out = 0.40f + 0.02f * std::sin((float)(i * 3 + k) * 0.7f) + 0.02f * (float)k / 28.0f;
                way.push_back(on(0.5f + std::cos(a) * out, 0.5f + std::sin(a) * out));
            }
            stroke(way, 0.0f, 1.0f, 31 + i);
        }
        else
        {
            const float w = 0.03f * (float)(i % 3 - 1);
            std::vector<ImVec2> one, two;
            for (int k = 0; k <= 8; k++)
            {
                const float t = (float)k / 8.0f, bow = std::sin(t * 3.14f) * 0.035f;
                one.push_back(on(0.16f + 0.68f * t, 0.18f + w + 0.66f * t + bow));
                two.push_back(on(0.82f + w - 0.66f * t, 0.15f + 0.70f * t - bow));
            }
            stroke(one, 0.0f, 0.48f, 60 + i);
            stroke(two, 0.52f, 1.0f, 90 + i);
        }
    }
}
} // namespace

void forgets() { s_backs.clear(); }

void clears()
{
    s_all = {};
}

bool reads(std::istringstream &in)
{
    Paper p;
    if (!(in >> p.front))
        return false;
    std::string rest, word;                                     /* keeps: she has it in the later chapters, too */
    for (std::string what; in >> word;)
    {
        if (word == "keeps")
        {
            p.keeps = true;
            continue;
        }
        if (word == "back" && in >> what)
            p.back = what;
        else if (word == "name" && in >> what)
            p.name = words(what);
        else if (word == "says" && in >> what)
            p.says = words(what);
        else if (word == "thing" && in >> what)
            p.thing = what;
        else if ((word == "if" || word == "unless") && in >> what)
            rest += word + " " + what + " ";
        else
            return false;
    }
    std::istringstream when(rest);
    s_all.all.push_back(p);
    return yard::when(when, &s_all.all.back().when);
}

bool fields(std::istringstream &in)
{
    return (bool)(in >> s_all.left >> s_all.top >> s_all.wide >> s_all.high);
}

std::vector<const Paper *> hers()
{
    std::vector<const Paper *> all;
    for (const Paper &p : s_all.all)
        if (!p.when.all.empty() && (p.keeps || !yard::later()) && yard::holds(p.when))
            all.push_back(&p);
    return all;
}

void shows(const std::vector<std::string> &pages)
{
    if (pages.empty())
        return;
    s_shows = {};
    for (const std::string &p : pages)
        s_shows.pages.push_back(known(p));
    comes();
}

void opens()
{
    const auto all = hers();
    if (all.empty())
        return;
    s_shows = {};
    for (const Paper *p : all)
        s_shows.pages.push_back(*p);
    s_shows.papers = true;
    comes();
    slate::sound(slate::TURNS);
}

bool leafs(unsigned pressed)
{
    if (!open() || slate::now() - s_shows.since < OPENS || slate::now() - s_shows.turned < TURNS)
        return false;
    const std::size_t many = s_shows.pages.size();
    const Paper      &p = s_shows.pages[s_shows.page];
    if ((pressed & SQUARE) != 0 && !p.back.empty())
    {
        s_shows.was = s_shows.back;
        s_shows.back = !s_shows.back;
        s_shows.turned = slate::now();
        if (s_shows.back)
            s_backs.insert(key(p));
        else
            s_backs.erase(key(p));
        slate::sound(slate::TURNS);
        return false;
    }
    if (s_shows.papers && (pressed & (LEFT | RIGHT)) != 0 && many > 1)
    {
        s_shows.page = (s_shows.page + ((pressed & RIGHT) != 0 ? 1 : many - 1)) % many;
        comes();
        slate::sound(slate::TURNS);
        return false;
    }
    if ((pressed & (CROSS | CIRCLE | TRIANGLE | SQUARE | SELECT)) == 0)
        return false;
    if (!s_shows.papers && (pressed & CROSS) != 0 && s_shows.page + 1 < many)
    {
        s_shows.page++;
        comes();
        return false;
    }
    folds();
    return true;
}

void folds()
{
    s_shows = {};
    if (s_mark.field >= 0 && s_mark.since > slate::now())       /* it waited until the page was put away */
        s_mark.since = slate::now() + 0.15;
    hunt::folds();
}

bool open() { return !s_shows.pages.empty(); }
bool leafing() { return open() && s_shows.papers; }
const Paper *now() { return open() ? &s_shows.pages[s_shows.page] : nullptr; }

std::string throwing()
{
    if (!s_shows.papers || !open() || now()->thing.empty())
        return "";
    const std::string button = controls::buttonName(controls::CROSS);
    return button.empty() || button == "-" ? "" : button + " throws it.";
}

std::string shown()
{
    return !open() ? "nothing" : s_shows.back ? now()->back : now()->front;
}

void marks(int across, int down)
{
    s_mark.field = across - 1 + (down - 1) * yard::ACROSS;
    s_mark.since = slate::now() + (open() ? 1e6 : 0.15);
}

/* ---- the picture ---- */

ImVec2 paint(ImDrawList *draw, const std::string &name, ImVec2 c, float high, float alpha, float turn, float most, float narrow)
{
    ImTextureData *t = ui::photo(yard::folder() + watches::picture(name) + ".png");
    if (t == nullptr)
        return ImVec2(0.0f, 0.0f);
    float wide = high * (float)t->Width / (float)t->Height;
    if (wide > most)
        high *= most / wide, wide = most;
    wide *= narrow;
    const float s = std::sin(turn), k = std::cos(turn), x = wide * 0.5f, y = high * 0.5f;
    const auto  at = [&](float px, float py) { return ImVec2(c.x + px * k - py * s, c.y + px * s + py * k); };
    draw->AddImageQuad(t->GetTexRef(), at(-x, -y), at(x, -y), at(x, y), at(-x, y), ImVec2(0, 0), ImVec2(1, 0), ImVec2(1, 1), ImVec2(0, 1), IM_COL32(255, 255, 255, (int)(alpha * 255.0f)));
    fieldsMarked(draw, name, [&](float px, float py) { return at((px - 0.5f) * wide, (py - 0.5f) * high); }, high, alpha);
    return ImVec2(wide, high);
}

void sign(ImDrawList *draw, ImVec2 right, float u, int button, const char *words, float alpha)
{
    const ImVec2 at(right.x - slate::handWide(words, u), right.y - 9.0f * u);
    slate::hand(draw, at, u, words, slate::faded(slate::CHALK, alpha));
    drawButton(draw, ImVec2(at.x - 6.0f * u, right.y), u * 448.0f / 720.0f, button, alpha);
}

void draw(ImDrawList *draw, ImVec2 a, ImVec2 b)
{
    if (!open())
        return;
    const Paper &p = *now();
    const float  high = b.y - a.y, u = slate::unit(a, b), in = slate::comes(s_shows.since);
    draw->AddRectFilled(a, b, IM_COL32(4, 4, 5, (int)(190.0f * (s_shows.page == 0 && !s_shows.papers ? in : 1.0f))));
    const bool  strip = !p.back.empty() || !p.name.empty();     /* what is said about it stands below it, always at the same place */
    const float low = strip ? high * 0.125f : 0.0f, t = std::clamp((float)(slate::now() - s_shows.turned) / TURNS, 0.0f, 1.0f);
    const std::string &side = (t < 0.5f ? s_shows.was : s_shows.back) ? p.back : p.front;
    const ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y - low) * 0.5f + (1.0f - in) * high * 0.012f);
    const float  narrow = t < 1.0f ? std::max(0.02f, std::fabs(std::cos(t * 3.14159f))) : 1.0f;
    const ImVec2 size = paint(draw, side, c, (high - low) * (strip ? 0.95f : 0.90f), in, 0.0f, (b.x - a.x) * 0.74f, narrow);
    hunt::onPaper(draw, side, [&](float x, float y) { return ImVec2(c.x + (x - 0.5f) * size.x, c.y + (y - 0.5f) * size.y); }, size.y, in * (t < 1.0f ? std::max(0.0f, 2.0f * t - 1.0f) : 1.0f));
    if (strip)
    {
        const ImVec2 p0(a.x, b.y - low), p1(b.x, b.y);
        const float  wide = std::min(b.x - a.x, high * 1.55f), left = (a.x + b.x - wide) * 0.5f + 10.0f * u, right = (a.x + b.x + wide) * 0.5f - 10.0f * u;
        slate::board(draw, p0, p1, u, in);
        const std::string how = throwing();                     /* nothing on the game's screen says with which button, so it stands here */
        const float  throwWide = how.empty() ? 0.0f : slate::textSize(how, u).x;
        const bool   says = !p.says.empty() && !s_shows.back && (how.empty() || left + slate::textSize(p.says, u).x + 14.0f * u < right - throwWide);      /* a key with a very long name: that is more important */
        if (!p.name.empty())
            slate::hand(draw, ImVec2(left, p0.y + (!says ? 0.5f * low - 9.0f * u : 7.0f * u)), u, p.name, slate::faded(slate::BRIGHT, in));
        if (says)
            slate::text(draw, ImVec2(left, p0.y + 29.0f * u), u, p.says, slate::faded(slate::PLAIN, in));
        if (!p.thing.empty() && s_shows.papers)
        {
            sign(draw, ImVec2(right, how.empty() ? (p0.y + p1.y) * 0.5f : p0.y + 16.0f * u), u, controls::CROSS, "Take it out", in);
            slate::text(draw, ImVec2(right - throwWide, p0.y + 29.0f * u), u, how, slate::faded(slate::PLAIN, in));
        }
        if (!p.back.empty())
            sign(draw, ImVec2(right, (p0.y + p1.y) * 0.5f), u, controls::SQUARE, "Turn over", in);
    }
    if (s_shows.papers && s_shows.pages.size() > 1)             /* there are more, to both sides */
        for (const float to : { -1.0f, 1.0f })
        {
            const ImVec2 m(c.x + to * std::min((b.x - a.x) * 0.5f - 14.0f * u, high * 0.60f), c.y);
            slate::stroke(draw, { ImVec2(m.x - to * 5.0f * u, m.y - 11.0f * u), ImVec2(m.x + to * 5.0f * u, m.y), ImVec2(m.x - to * 5.0f * u, m.y + 11.0f * u) }, u, slate::CHALK, to < 0.0f ? 41 : 43, true, 1.5f);
        }
}

void fan(ImDrawList *draw, ImVec2 a, ImVec2 b)
{
    const auto  all = hers();
    const float high = b.y - a.y, u = slate::unit(a, b);
    for (std::size_t i = all.size(); i-- > 0;)                  /* the first one on top */
        paint(draw, all[i]->front, ImVec2(a.x + high * (0.085f + 0.022f * (float)std::min<std::size_t>(i, 6)), b.y - high * 0.15f), high * 0.17f, 1.0f, -0.14f + 0.10f * (float)std::min<std::size_t>(i, 6), high * 0.13f);
    if (all.empty())
        return;
    const std::string what = yard::later() && all.size() == 1 ? all.front()->name : "Papers";     /* later on it is only the rabbit */
    sign(draw, ImVec2(a.x + high * 0.035f + 30.0f * u + slate::handWide(what.c_str(), u), b.y - high * 0.035f), u, controls::SELECT, what.c_str(), 1.0f);
}

void beside(ImDrawList *draw, ImVec2 a, ImVec2 b, float part)
{
    const float high = b.y - a.y;
    std::string last, poster;
    for (const Paper *p : hers())
    {
        if (p->front.compare(0, 7, "crayon-") == 0)
            last = p->front;
        if (papers::poster(p->front))
            poster = p->front;
    }
    if (!last.empty())                                          /* the last drawing on one side, the poster on the other: she looks from one to the other */
        paint(draw, last, ImVec2(a.x + high * 0.24f, b.y - high * 0.24f), high * 0.40f, part, -0.07f);
    if (!poster.empty())
        paint(draw, poster, ImVec2(b.x - high * 0.23f, b.y - high * 0.30f), high * 0.52f, part, 0.05f);
}
} // namespace ror15::papers
