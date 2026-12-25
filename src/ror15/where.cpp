/* "Where was I?": a page in Jennifer's handwriting after a game is loaded. What she heard or read last (the game's own lines,
 * kept beside the save, never in the project), what she lost, and one sentence about what she was doing where that is certain
 * (mods/ror15/where.txt, by the story's step). It comes when the game was closed or put away for a while, not after dying. */
#include "ror15/moments.h"
#include "ror15/ror15.h"
#include "ror15/ask.h"
#include "ror15/buttons.h"
#include "ror15/eyes.h"
#include "ror15/feel.h"
#include "ror15/ui/crayon.h"
#include "ror15/ui/drawn.h"
#include "ror15/ui/ui.h"

#include "game/gamman.h"
#include "mag/magscene.h"
#include "mag/magsystem.h"
#include "rosepan/io/rosepan_paths.h"
#include "rosepan/rendering/rosepan_renderer.h"
#include "sequence/sequence.h"

#include <imgui.h>

#include <SDL3/SDL.h>
#include <imgui_internal.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <deque>
#include <filesystem>
#include <fstream>
#include <future>
#include <map>
#include <optional>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

namespace ror15
{
namespace
{
constexpr size_t HEARD = 3, PAGES = 200, LONGEST = 150;
constexpr int    SECOND = 30, STAYS = 14 * SECOND, AWAY = 30 * 60, LATELY = 5 * 60;      /* steps, steps, seconds; lately: nobody has forgotten that, not even after starting the game again */
constexpr int    IMAGE = 0x2d00;                                         /* of a save image, as in cost.cpp */

struct Page
{
    int                     chapter = 0, step = 0;
    long long               when = 0;
    std::deque<std::string> heard;
};
Page                       s_now, s_page;       /* what is remembered now; the page that was loaded */
bool                       s_wanted;
int                        s_since = -1;        /* the page lies there since this step */
Uint64                     s_opened;            /* and by the clock */
std::string                s_picture;           /* the photo of the place */
std::optional<WhereWas>    s_given;
std::string                s_photoKey;          /* this save still gets its photo, when she stands there */
int                        s_photoRoom, s_photoIn;
struct Drawing
{
    std::vector<unsigned char> points;
    int                        w = 0, h = 0;
};
std::future<Drawing>       s_coming;            /* being drawn */
ImTextureData             *s_drawing;
std::map<int, std::string> s_doing;

std::filesystem::path file()
{
    static const char *const s_folder = std::getenv("ROR15_SAVES");
    return (s_folder != nullptr ? std::filesystem::path(s_folder) : std::filesystem::path(RosePan_PathUserDir()) / "autosave") / "where.tsv";
}

std::string key(const void *image)                  /* the save itself, not its place: a copy keeps its page */
{
    unsigned long long h = 1469598103934665603ull;
    for (int i = 0; i < IMAGE; i++)
        h = (h ^ ((const unsigned char *)image)[i]) * 1099511628211ull;
    char words[20];
    std::snprintf(words, sizeof(words), "%016llx", h);
    return words;
}

/* The game's line without its signs for colour and waiting; what isn't written in Latin letters is left out. */
std::string clean(const char *text)
{
    std::string out;
    for (const unsigned char *c = (const unsigned char *)text; *c != 0; c++)
    {
        if (*c == '#')                              /* "#C", "#n", "#W30" */
        {
            const bool line = c[1] == 'n' || c[1] == 'N';
            if (c[1] != 0)
                c++;
            while (c[1] >= '0' && c[1] <= '9')
                c++;
            if (line)
                out += ' ';
        }
        else if (*c >= 0x81 && *c <= 0x9f && c[1] != 0)
        {
            c++;
            out += *(c - 1) == 0x81 && *c == 0x48 ? "?" : *(c - 1) == 0x81 && *c == 0x49 ? "!" : *(c - 1) == 0x81 && *c == 0x40 ? " " : "\x01";
        }
        else
            out += *c < ' ' ? ' ' : *c < 0x7f ? (char)*c : '\x01';
    }
    if (std::count(out.begin(), out.end(), '\x01') * 5 > (long)out.size())
        return "";
    std::erase(out, '\x01');
    std::string tidy;
    for (const char c : out)
        if (c != ' ' || (!tidy.empty() && tidy.back() != ' '))
            tidy += c;
    while (!tidy.empty() && tidy.back() == ' ')
        tidy.pop_back();
    if (tidy.size() > LONGEST)
        tidy = tidy.substr(0, tidy.rfind(' ', LONGEST)) + "...";
    return tidy;
}

std::vector<std::string> lines()
{
    std::vector<std::string> all;
    std::ifstream            in(file());
    for (std::string line; std::getline(in, line);)
        all.push_back(line);
    return all;
}

void readDoing()
{
    static bool s_read;
    if (s_read)
        return;
    s_read = true;
    const char *const feelFile = std::getenv("ROR15_FEEL");
    const char *const project = std::getenv("ROR15_PROJECT");
    std::ifstream     in(project != nullptr ? std::filesystem::path(project) / "mods/ror15/where.txt"
                                            : std::filesystem::path(feelFile != nullptr ? feelFile : "").parent_path() / "where.txt");
    for (std::string line; std::getline(in, line);)
    {
        char     *end = nullptr;
        const int step = (int)std::strtol(line.c_str(), &end, 10);
        while (*end == ' ' || *end == '\t')
            end++;
        if (step > 0 && *end != 0)
            s_doing[step] = end;
    }
}

std::filesystem::path pictures()
{
    return file().parent_path() / "pictures";
}

/* Somebody sits there, no test: the game may wait for them. */
bool somebody()
{
    static const bool s_test = std::getenv("ROR15_HAND") != nullptr || std::getenv("ROR15_PUPPET") != nullptr || std::getenv("ROSEPAN_AUTOPAD") != nullptr;
    return !s_test && askClock() < 0.0;
}

Drawing drawPlace(const std::string &path)
{
    Drawing      d;
    SDL_Surface *file = path.empty() ? nullptr : SDL_LoadPNG(path.c_str()), *image = file != nullptr ? SDL_ConvertSurface(file, SDL_PIXELFORMAT_RGBA32) : nullptr;
    if (image != nullptr && image->w > 40 && image->h > 40 && image->w <= 1024 && image->h <= 1024)
    {
        std::vector<unsigned char> flat((size_t)(image->w * image->h * 4));
        for (int y = 0; y < image->h; y++)
            std::memcpy(&flat[(size_t)(y * image->w * 4)], (const unsigned char *)image->pixels + y * image->pitch, (size_t)image->w * 4);
        d.w = image->w;
        d.h = image->h;
        d.points = ui::drawn(flat.data(), d.w, d.h, (int)std::hash<std::string>()(path) & 1023);
    }
    SDL_DestroySurface(image);
    SDL_DestroySurface(file);
    return d;
}

/* The photos of the door saves: the newest fifty stay. */
void tidyPictures()
{
    std::error_code                                                                ec;
    std::vector<std::pair<std::filesystem::file_time_type, std::filesystem::path>> all;
    for (const auto &e : std::filesystem::directory_iterator(pictures(), ec))
        if (e.path().extension() == ".png")
            all.emplace_back(e.last_write_time(ec), e.path());
    std::sort(all.begin(), all.end());
    for (size_t i = 0; i + 50 < all.size(); i++)
        std::filesystem::remove(all[i].second, ec);
}

std::string ago(long long when)
{
    const long long s = (long long)std::time(nullptr) - when;
    if (s < 3600)
        return "a little while ago";
    if (s < 20 * 3600)
        return "some hours ago";
    if (s < 48 * 3600)
        return "a day ago";
    return std::to_string(s / 86400) + " days ago";
}
} // namespace

void whereHeard(const char *text)
{
    if (text == nullptr || g_gamMan.m_chapter <= 0 || g_gamMan.m_chapter >= 90)
        return;
    const std::string all = text;
    for (size_t from = 0; from < all.size();)       /* "#r": the next page of the same text */
    {
        const size_t      to = std::min(all.find("#r", from), all.size());
        const std::string line = clean(all.substr(from, to - from).c_str());
        from = to + 2;
        if (line.size() < 4 || std::find(s_now.heard.begin(), s_now.heard.end(), line) != s_now.heard.end())
            continue;
        s_now.heard.push_back(line);
        while (s_now.heard.size() > HEARD)
            s_now.heard.pop_front();
    }
}

std::string whereLast()
{
    return s_now.heard.empty() ? "" : s_now.heard.back();
}

void whereSaved(const void *image)
{
    if (g_gamMan.m_chapter <= 0 || g_gamMan.m_chapter >= 90 || moments::taking())
        return;
    const std::string        sum = key(image);
    std::vector<std::string> all = lines();
    std::erase_if(all, [&](const std::string &line) { return line.compare(0, sum.size(), sum) == 0; });
    std::ostringstream out;
    out << sum << '\t' << g_gamMan.m_chapter << '\t' << g_sequence.m_global[0x27] << '\t' << (long long)std::time(nullptr);
    for (const std::string &line : s_now.heard)
        out << '\t' << line;
    all.push_back(out.str());
    if (all.size() > PAGES)
        all.erase(all.begin(), all.end() - (long)PAGES);
    s_photoKey = sum;
    s_photoRoom = g_gamMan.m_wrdNo;
    s_photoIn = 2 * SECOND;
    std::error_code ec;
    std::filesystem::create_directories(file().parent_path(), ec);
    const std::string fresh = file().string() + ".new";
    std::ofstream     to(fresh);
    for (const std::string &line : all)
        to << line << '\n';
    to.close();
    if (to)
        std::filesystem::rename(fresh, file(), ec);
}

void whereLoaded(const void *image)
{
    static bool       s_before;
    static const bool s_always = std::getenv("ROR15_WHERE") != nullptr;
    const std::string sum = key(image);
    s_now = Page();
    s_wanted = false;
    s_picture = (pictures() / (sum + ".png")).string();
    if (s_given)
    {
        s_page = { s_given->chapter, s_given->step, s_given->when, {} };
        if (!s_given->said.empty())
            s_page.heard.push_back(s_given->said);
        s_now = s_page;
        s_picture = s_given->picture;
        s_wanted = feel().where_page != 0.0f && (s_always || (long long)std::time(nullptr) - s_page.when > (s_before ? AWAY : LATELY));
        s_given.reset();
        s_before = true;
        s_since = -1;
        if (s_wanted)
            s_coming = std::async(std::launch::async, drawPlace, s_picture);
        return;
    }
    for (const std::string &line : lines())
        if (line.compare(0, sum.size(), sum) == 0)
        {
            std::istringstream in(line);
            std::string        cell;
            Page               p;
            for (int i = 0; std::getline(in, cell, '\t'); i++)
                if (i == 1)
                    p.chapter = std::atoi(cell.c_str());
                else if (i == 2)
                    p.step = std::atoi(cell.c_str());
                else if (i == 3)
                    p.when = std::atoll(cell.c_str());
                else if (i > 3)
                    p.heard.push_back(cell);
            s_now = s_page = p;
            s_wanted = feel().where_page != 0.0f && (s_always || (long long)std::time(nullptr) - p.when > (s_before ? AWAY : LATELY));
        }
    if (s_wanted)
        s_coming = std::async(std::launch::async, drawPlace, s_picture);
    s_before = true;
    s_since = -1;
}

void whereGive(const WhereWas &w)
{
    s_given = w;
}

/* Closed by any button or key, or a click into the picture; not in the first moment, somebody may still hold one down. */
bool whereStands()
{
    if (s_since < 0 || !somebody())
        return false;
    const Uint64 now = SDL_GetTicks();
    if (now - s_opened > 700 && look::playedAt() > s_opened + 700)
        s_since = -1;
    return s_since >= 0;
}

void whereNot()                                     /* she died: that is no coming back */
{
    s_wanted = false;
}

void whereTick()
{
    static int s_calm, s_seen;                      /* the steps start again at 0 with a chapter: only a new one counts */
    const bool plays = g_gamMan.m_pcPtr != nullptr && (int)g_magSystem.m_scene.m_menu_id == -1 && controlFrame() != s_seen && (g_gamMan.m_flags2 & 3) == 0;
    s_seen = controlFrame();
    s_calm = plays ? s_calm + 1 : 0;
    if (!s_photoKey.empty() && s_calm > 10 && --s_photoIn <= 0)
    {
        if (g_gamMan.m_wrdNo == s_photoRoom && s_since < 0 && (askClock() < 0.0 || std::getenv("ROR15_PHOTOS") != nullptr))
        {
            std::error_code ec;
            std::filesystem::create_directories(pictures(), ec);
            RosePan_RendererKeepPhoto((pictures() / (s_photoKey + ".png")).string().c_str(), 480);
            tidyPictures();
        }
        s_photoKey.clear();
    }
    if (s_wanted && s_calm > 20 && g_gamMan.m_chapter == s_page.chapter)
    {
        s_wanted = false;
        s_since = g_magSystem.m_frame;
        s_opened = SDL_GetTicks();
        readDoing();
        std::fprintf(stderr, "ror15where %d chapter %d step %d, %d lines heard%s\n", g_magSystem.m_frame, s_page.chapter, s_page.step, (int)s_page.heard.size(),
                     s_doing.count(s_page.step) != 0 ? ", with a sentence" : "");
    }
    if (s_since < 0)
        return;
    const int on = g_magSystem.m_frame - s_since;
    if (on > STAYS || (on > 2 * SECOND && (g_magSystem.m_pad[0].m_trig & 0xf000) != 0) || (int)g_magSystem.m_scene.m_menu_id != -1)      /* one of the four buttons puts it away */
        s_since = -1;
}

namespace
{
/* Written into a column; the first letter big and red, the lines beside it shorter. Without draw only measured. How high it is comes back. */
float story(ImDrawList *draw, ImVec2 at, float wide, const std::string &text, float size, ImU32 ink, float big = 0.0f)
{
    float       y = 0.0f;
    const char *c = text.c_str(), *end = c + text.size();
    float       in = 0.0f, until = 0.0f;
    if (big > 0.0f && text.size() > 1)
    {
        crayon::pushHand(big);
        const ImVec2 letter = ImGui::CalcTextSize(c, c + 1);
        in = letter.x + size * 0.28f;
        until = letter.y * 0.72f;
        if (draw != nullptr)
        {
            draw->AddText(ImVec2(at.x, at.y - big * 0.16f), crayon::ROSE, c, c + 1);
            crayon::line(draw, ImVec2(at.x - 1.0f, at.y + until), ImVec2(at.x + letter.x + 2.0f, at.y + until - 1.0f), crayon::OCHRE, size * 0.08f, 5);
        }
        crayon::popHand();
        c++;
    }
    crayon::pushHand(size);
    ImFont     *font = ImGui::GetFont();
    const float row = ImGui::GetFontSize() * 1.02f;
    while (c < end)
    {
        const float left = y < until ? in : 0.0f;
        const char *stop = font->CalcWordWrapPosition(ImGui::GetFontSize(), c, end, wide - left);
        if (stop == c)
            stop = c + 1;
        if (draw != nullptr)
            draw->AddText(ImVec2(at.x + left, at.y + y), ink, c, stop);
        y += row;
        c = stop;
        while (c < end && *c == ' ')
            c++;
    }
    crayon::popHand();
    return std::max(y, until);
}

std::string placeName()
{
    const std::string words = ui::roomWords(g_gamMan.m_chapter, g_gamMan.m_wrdNo);
    const size_t      comma = words.find(", ");
    return comma != words.npos ? words.substr(comma + 2) : "";
}

void takeDrawing()
{
    if (!s_coming.valid() || s_coming.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
        return;
    const Drawing d = s_coming.get();
    if (s_drawing != nullptr)
        ui::giveBack(s_drawing);
    s_drawing = nullptr;
    if (d.w == 0)
        return;
    s_drawing = IM_NEW(ImTextureData)();
    s_drawing->Create(ImTextureFormat_RGBA32, d.w, d.h);
    std::memcpy(s_drawing->GetPixels(), d.points.data(), d.points.size());
    s_drawing->SetStatus(ImTextureStatus_WantCreate);
    ImGui::RegisterUserTexture(s_drawing);
}
} // namespace

/* Her picture book lies open: on the left she has drawn the place, on the right it says what happened. A button turns the page. */
void drawWhere()
{
    static float s_in, s_turn;
    takeDrawing();
    const float dt = std::min(ImGui::GetIO().DeltaTime, 0.1f);
    const bool  there = s_since >= 0;
    if (there)
        s_turn = 0.0f;
    else if (s_in > 0.0f)
        s_turn = std::min(1.0f, s_turn + dt * 1.9f);            /* first the page, then the book goes */
    s_in = std::clamp(s_in + (there ? 1.9f : s_turn >= 1.0f ? -3.0f : 0.0f) * dt, 0.0f, 1.0f);
    if (s_in <= 0.0f)
        return;
    ImVec2 a, b;
    ui::picture(&a, &b);
    if (there && somebody() && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && ImGui::IsMouseHoveringRect(a, b, false) && SDL_GetTicks() - s_opened > 700)
        s_since = -1;
    const float  room = b.x - a.x, high = b.y - a.y, u = std::min(high / 720.0f, room / 1060.0f), W = 980.0f * u, H = 560.0f * u;
    const float  ease = 1.0f - (1.0f - s_in) * (1.0f - s_in) * (1.0f - s_in), time = (float)ImGui::GetTime();
    const ImVec2 p((a.x + b.x - W) * 0.5f, (a.y + b.y - H) * 0.5f + (1.0f - ease) * high * 0.9f), q(p.x + W, p.y + H);
    const float  mid = (p.x + q.x) * 0.5f, side = 34.0f * u, leaf = W * 0.5f - side * 2.0f;
    ImDrawList  *draw = ImGui::GetBackgroundDrawList();
    draw->PushClipRect(a, b, true);
    draw->AddRectFilled(a, b, IM_COL32(14, 8, 8, (int)(165.0f * ease)));

    /* cover, a few pages below, the two on top */
    draw->AddRectFilled(ImVec2(p.x - 9.0f * u, p.y - 7.0f * u), ImVec2(q.x + 9.0f * u, q.y + 10.0f * u), IM_COL32(66, 24, 28, 255), 7.0f * u);
    crayon::frame(draw, ImVec2(p.x - 9.0f * u, p.y - 7.0f * u), ImVec2(q.x + 9.0f * u, q.y + 10.0f * u), IM_COL32(30, 12, 12, 255), 2.6f * u, 21);
    for (int i = 3; i > 0; i--)
        draw->AddRectFilled(ImVec2(p.x - (float)i * 1.6f * u, p.y + (float)i * 1.4f * u), ImVec2(q.x + (float)i * 1.6f * u, q.y + (float)i * 1.8f * u), i % 2 != 0 ? IM_COL32(176, 162, 132, 255) : IM_COL32(199, 185, 154, 255), 2.0f);
    crayon::sheet(draw, p, q, p, q);
    /* the paper-cut hill along the bottom of both pages, as on the title */
    draw->PushClipRect(ImVec2(p.x, q.y - 86.0f * u), q, true);
    crayon::hill(draw, ImVec2(p.x, q.y - 82.0f * u), ImVec2(q.x, q.y), true);
    draw->PopClipRect();
    constexpr ImU32 DARK = IM_COL32(70, 45, 20, 130), NONE = IM_COL32(70, 45, 20, 0);
    draw->AddRectFilledMultiColor(ImVec2(mid - 42.0f * u, p.y), ImVec2(mid, q.y), NONE, DARK, DARK, NONE);
    draw->AddRectFilledMultiColor(ImVec2(mid, p.y), ImVec2(mid + 30.0f * u, q.y), DARK, NONE, NONE, DARK);

    /* left: the place, drawn by her */
    const float  x = p.x + side, top = p.y + 34.0f * u;
    const float  tall = leaf * 0.72f;
    const ImVec2 c(x, top), d(x + leaf, top + tall);
    if (s_drawing != nullptr)
    {
        const float shape = leaf / tall, own = (float)s_drawing->Width / (float)s_drawing->Height;
        const float cut = own > shape ? 0.5f * (1.0f - shape / own) : 0.0f, off = own < shape ? 0.5f * (1.0f - own / shape) : 0.0f, still = (float)((int)(time * 2.0f) % 2) * 0.0016f;
        draw->AddImage(s_drawing->GetTexRef(), c, d, ImVec2(cut + still, off), ImVec2(1.0f - cut + still, 1.0f - off));
        crayon::frame(draw, ImVec2(c.x + 3.0f * u, c.y + 3.0f * u), ImVec2(d.x - 3.0f * u, d.y - 3.0f * u), crayon::faded(crayon::INK, 0.75f), 2.2f * u, 31 + (int)(time * 2.0f) % 2 * 9);
    }
    else
        ui::running(draw, ImVec2(x + leaf * 0.5f - tall * 0.42f, top + tall * 0.08f), tall * 0.84f, time);      /* no photo of it: she herself, on her way */
    const std::string name = placeName();
    if (!name.empty())
    {
        crayon::pushHand(27.0f * u);
        const ImVec2 words = ImGui::CalcTextSize(name.c_str());
        draw->AddText(ImVec2(x + (leaf - words.x) * 0.5f, d.y + 8.0f * u), crayon::INK, name.c_str());
        crayon::popHand();
    }
    crayon::doodle(draw, ImVec2(x + leaf * 0.5f - 74.0f * u, d.y + 40.0f * u + std::sin(time * 2.2f) * 1.5f * u), u * 0.95f, crayon::INK);      /* a rose and Brown */

    /* right: the story */
    const float right = mid + side, floor = q.y - 92.0f * u;
    float       y = p.y + 26.0f * u;
    crayon::pushHand(46.0f * u);
    draw->AddText(ImVec2(right, y), crayon::ROSE, "Where was I?");
    const float under = ImGui::CalcTextSize("Where was I?").x;
    y += ImGui::GetFontSize() * 1.02f;
    crayon::popHand();
    crayon::line(draw, ImVec2(right, y), ImVec2(right + under, y - 2.0f * u), crayon::ROSE, 2.6f * u, 3 + (int)(time * 3.0f));
    y += 6.0f * u;
    y += story(draw, ImVec2(right, y), leaf, "Chapter " + std::to_string(s_page.chapter) + ", " + ago(s_page.when), 20.0f * u, crayon::FADED) + 14.0f * u;
    const auto doing = s_doing.find(s_page.step);
    if (doing != s_doing.end())
        y += story(draw, ImVec2(right, y), leaf, doing->second, 27.0f * u, crayon::INK, 76.0f * u) + 12.0f * u;
    const std::string lost = costLost();
    const float       foot = lost.empty() ? 0.0f : story(nullptr, ImVec2(), leaf, lost, 23.0f * u, crayon::ROSE) + 8.0f * u;
    if (!s_page.heard.empty())
    {
        std::vector<std::string> said;                          /* the newest ones there is room for */
        float                    need = 24.0f * u;
        for (auto it = s_page.heard.rbegin(); it != s_page.heard.rend(); ++it)
        {
            const std::string line = "\"" + *it + "\"";
            const float       h = story(nullptr, ImVec2(), leaf - 16.0f * u, line, doing == s_doing.end() ? 25.0f * u : 22.0f * u, crayon::INK) + 5.0f * u;
            if (y + need + h > floor - foot)
                break;
            need += h;
            said.insert(said.begin(), line);
        }
        if (!said.empty())
        {
            y += story(draw, ImVec2(right, y), leaf, "The last I heard and read:", 19.0f * u, crayon::FADED) + 3.0f * u;
            const float from = y;
            for (const std::string &line : said)
                y += story(draw, ImVec2(right + 16.0f * u, y), leaf - 16.0f * u, line, doing == s_doing.end() ? 25.0f * u : 22.0f * u, crayon::INK) + 5.0f * u;
            crayon::line(draw, ImVec2(right + 4.0f * u, from + 3.0f * u), ImVec2(right + 5.0f * u, y - 6.0f * u), crayon::OCHRE, 2.4f * u, 17);
        }
    }
    if (!lost.empty())
        story(draw, ImVec2(right, y + 4.0f * u), leaf, lost, 23.0f * u, crayon::ROSE);

    /* the right page goes over to the left */
    if (s_turn > 0.0f && s_turn < 1.0f)
    {
        const float  way = std::cos(s_turn * 3.14159f), lift = std::sin(s_turn * 3.14159f) * 34.0f * u, far_ = mid + way * W * 0.5f;
        const ImVec2 page[4] = { ImVec2(mid, p.y), ImVec2(far_, p.y - lift), ImVec2(far_, q.y - lift * 0.6f), ImVec2(mid, q.y) };
        draw->AddQuadFilled(page[0], page[1], page[2], page[3], way > 0.0f ? IM_COL32(207, 193, 164, 255) : IM_COL32(222, 210, 183, 255));
        crayon::line(draw, page[0], page[1], crayon::FADED, 1.6f * u, 7);
        crayon::line(draw, page[1], page[2], crayon::FADED, 1.8f * u, 8);
        crayon::line(draw, page[2], page[3], crayon::FADED, 1.6f * u, 9);
    }
    else if (there && SDL_GetTicks() - s_opened > 1200)
        drawGoOn(draw, ImVec2(q.x - 58.0f * u, q.y - 34.0f * u), u, std::min(1.0f, (float)(SDL_GetTicks() - s_opened - 1200) / 500.0f));
    draw->PopClipRect();
}
} // namespace ror15
