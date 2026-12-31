/* The button signs that 2006 paints itself: in the bag, the chest, the options, the album, on the map, the save pages, at the title, and the ones named in
 * the lessons of the first chapters. With the keyboard they are the player's keys, with the controller nothing is touched. There is no art of ours in it:
 * a key is the game's own L1 and R1, made as wide as its name, with the letters of the game's own font. It has the pixels of 2006 too.
 * All menus paint their signs through one place, SprMan::drawSprite, from two pictures; that is where of() is asked. (No ROM counterpart.) */
#include "ror15/keysigns.h"

#include "ror15/ask.h"
#include "ror15/controls.h"
#include "ror15/eyes.h"
#include "ror15/ui/slate.h"

#include "game/gamfont.h"
#include "i3d/i3dlayer.h"
#include "i3d/i3dtex.h"
#include "mag/magsystem.h"
#include "spr/sprman.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <set>
#include <vector>

namespace ror15::keysigns
{
namespace
{
using controls::Button;
using Pixels = slate::Pixels;

struct Place                                    /* where a sign stands in wait2.tm2 (s2d.cpp, patterns 69 to 78) */
{
    int    u, v;
    Button button;
} constexpr PLACES[] = {
    { 0, 0, controls::SQUARE }, { 24, 0, controls::CIRCLE }, { 48, 0, controls::TRIANGLE }, { 72, 0, controls::CROSS }, { 0, 24, controls::SELECT },
    { 42, 24, controls::START }, { 0, 49, controls::R1 },    { 29, 49, controls::L1 },      { 59, 49, controls::R2 },   { 86, 49, controls::L2 },
};
constexpr int HIGH = 24;                                                /* a row of signs */
constexpr int CAP_U = 0, CAP_V = 49, CAP_WIDE = 25, SIDE = 4, BARE = 13;        /* the key of R1: its two edges, and a column without a letter */
constexpr int WRITTEN_U = 128, WRITTEN_WIDE = 168, PRESS_ENDS = 43, BUTTON_FROM = 122;  /* "Press START button" in ti_06.tm2, three times below each other */

struct Picture
{
    I3dTexture                 tex = {};
    u_long                     regs[16] = {};
    std::vector<unsigned char> rgba;
    int                        wide = 0;        /* what is painted on; the picture goes on empty to the next power of two */
};
std::map<std::string, std::unique_ptr<Picture>> s_made;                 /* a few dozen at most, and the packets of the last frames may still read them */
std::map<int, std::pair<double, std::string>>   s_seen;                 /* for tests: button, when it was painted last by the steps of the test, as what */

const Pixels &sheet(bool title)
{
    static const Pixels s_signs = slate::fromDisc("data/mnurpk/s2dman.rpk", "wait2.tm2"), s_title = slate::fromDisc("data/mnurpk/mnutitle.rpk", "ti_06.tm2");
    return title ? s_title : s_signs;
}

/* The name in the game's font: how much of each pixel is letter, 0 to 3. */
struct Name
{
    std::vector<unsigned char> dots;
    int                        wide = 0, high = 0;
};
Name write(const std::string &name)
{
    Name        out;
    const void *file = g_magSystem.m_scene.m_font_data;
    if (file == nullptr)
        return out;
    constexpr int              ROOM = 256, ROWS = 64;
    std::vector<unsigned char> paper((size_t)ROOM * ROWS);
    GamFont                    font;
    font.setFont(file);
    font.setTarget(paper.data(), ROOM, ROWS, 8);
    font.setFillMsb(0);
    font.setColor(0);
    int x = 0;
    for (const char c : name)
    {
        int left = 0, wide = 0, extra = 0;
        font.getCharMetrics((unsigned char)c, &left, &wide, &extra);
        if (x + wide + 8 > ROOM)
            break;
        font.drawChar(std::max(0, x - left), 0, (unsigned char)c);
        x += wide + 1;
    }
    font.releaseTarget();
    int a = ROOM, b = -1, top = ROWS, low = -1;
    for (int y = 0; y < ROWS; y++)
        for (int i = 0; i < ROOM; i++)
            if ((paper[(size_t)(y * ROOM + i)] & 3) != 0)
                a = std::min(a, i), b = std::max(b, i), top = std::min(top, y), low = std::max(low, y);
    if (b < a)
        return out;
    out.wide = b - a + 1;
    out.high = low - top + 1;
    for (int y = top; y <= low; y++)
        for (int i = a; i <= b; i++)
            out.dots.push_back(paper[(size_t)(y * ROOM + i)] & 3);
    return out;
}

void put(Picture *to, int x, int y, const unsigned char *from)
{
    if (x >= 0 && y >= 0 && x < (int)to->tex.m_width && y < HIGH)
        std::memcpy(&to->rgba[(size_t)(y * (int)to->tex.m_width + x) * 4], from, 4);
}

/* How wide the key of this name is; most: it has no more room. */
int wideOf(const Name &name, int most)
{
    return std::min(std::max(CAP_WIDE - 4, name.wide + 9), std::max(CAP_WIDE - 4, most));
}

void key(Picture *to, int x, const Name &name, int wide)
{
    const Pixels &from = sheet(false);
    for (int y = 0; y < HIGH; y++)
        for (int i = 0; i < wide; i++)
        {
            const int u = i < SIDE ? i : i >= wide - SIDE ? CAP_WIDE - (wide - i) : BARE;
            put(to, x + i, y, &from.rgba[(size_t)((CAP_V + y) * from.w + CAP_U + u) * 4]);
        }
    const int   room = std::min(name.wide, wide - 7), left = x + (wide - room + 1) / 2, top = 16 - name.high;       /* the letters stand on the line of "R1" */
    for (int y = 0; y < name.high; y++)
        for (int i = 0; i < room; i++)
        {
            const float         much = (float)name.dots[(size_t)(y * name.wide + i * name.wide / room)] / 3.0f;
            const int           px = left + i, py = top + y;
            if (much <= 0.0f || px < 0 || px >= (int)to->tex.m_width || py < 0 || py >= HIGH)
                continue;
            unsigned char *dot = &to->rgba[(size_t)(py * (int)to->tex.m_width + px) * 4];
            for (int k = 0; k < 3; k++)
                dot[k] = (unsigned char)((float)dot[k] * (1.0f - much) + 200.0f * much);
        }
}

Picture *blank(int wide)
{
    Picture *p = new Picture;
    int      room = 32;
    while (room < wide)
        room *= 2;
    I3dTexDesc d = {};
    d.m_width = (u_short)room;
    d.m_height = 32;
    d.m_levels = 1;
    d.m_psm = 0;                                /* 32-bit colours */
    d.m_tcc = 1;
    d.m_mmag = 1;
    d.m_mmin = 1;
    i3dTexInit(&p->tex);
    i3dTexSetDesc(&p->tex, &d);
    p->rgba.resize((size_t)room * 32 * 4);
    p->wide = wide;
    return p;
}

void done(Picture *p)
{
    for (size_t i = 3; i < p->rgba.size(); i += 4)
        p->rgba[i] = (unsigned char)((p->rgba[i] + 1) / 2);             /* the PS2 counts to 128 */
    p->tex.m_level[0].m_data = p->rgba.data();
}

const Picture *keyFor(const std::string &name, int most)
{
    const Name written = write(name);
    if (written.wide == 0 || sheet(false).w < 128)
        return nullptr;
    const int wide = wideOf(written, most);
    auto     &at = s_made[name + "/" + std::to_string(wide)];
    if (at == nullptr)
    {
        at.reset(blank(wide));
        key(at.get(), 0, written, wide);
        done(at.get());
    }
    return at.get();
}

/* "Press START button" with the key instead of START, in the middle of the same line. */
const Picture *pressFor(const std::string &name, int row)
{
    auto &at = s_made["press " + std::to_string(row) + " " + name];
    if (at != nullptr)
        return at.get();
    const Name    written = write(name);
    const Pixels &from = sheet(true);
    if (written.wide == 0 || from.w < WRITTEN_U + WRITTEN_WIDE || from.h < row + HIGH || sheet(false).w < 128)
        return nullptr;
    const int wide = wideOf(written, 64), button = WRITTEN_WIDE - BUTTON_FROM, x = std::max(0, (WRITTEN_WIDE - PRESS_ENDS - button - wide - 8) / 2);
    at.reset(blank(WRITTEN_WIDE));
    const auto copy = [&](int u, int many, int to) {
        for (int y = 0; y < HIGH; y++)
            for (int i = 0; i < many; i++)
                put(at.get(), to + i, y, &from.rgba[(size_t)((row + y) * from.w + WRITTEN_U + u + i) * 4]);
    };
    copy(0, PRESS_ENDS, x);
    key(at.get(), x + PRESS_ENDS + 4, written, wide);
    copy(BUTTON_FROM, button, x + PRESS_ENDS + wide + 8);
    done(at.get());
    return at.get();
}

/* How much room there is to the left, up to the next sign: a long name must not lie on it. */
int roomFor(const SprMan &all, const SprSprite &one)
{
    const auto at = [](const SprSprite &s, int k) { return s.m_std[k] + s.m_off[k]; };
    int        left = at(one, 0) - 64 * 16;
    for (int i = 0; i < all.m_num; i++)
    {
        const SprSprite &other = all.m_sprite[i];
        if (other.m_state != SPR_STATE_OFF && other.m_draw_w > 0 && other.m_tex == one.m_tex && at(other, 1) == at(one, 1) && at(other, 0) < at(one, 0))
            left = std::max(left, at(other, 0) + other.m_draw_w);
    }
    return (at(one, 0) + one.m_draw_w - left) / 16;
}

const char *nameIn2006(int button)
{
    static constexpr const char *NAMES[] = { "UP", "DOWN", "LEFT", "RIGHT", "TRIANGLE", "CROSS", "SQUARE", "CIRCLE", "L1", "L2", "R1", "R2", "START", "SELECT" };
    return NAMES[button];
}
} // namespace

bool of(const char *picture, const SprMan &all, const SprSprite &one, Sign *out)
{
    if (picture == nullptr || one.m_draw_w <= 0)                        /* Start in the bag and Select on the map stand in the list, 0 pixels wide: 2006 took them out */
        return false;
    const bool title = std::strcmp(picture, "ti_06_tcc") == 0;
    if (!title && std::strcmp(picture, "smic02_tcc") != 0)
        return false;
    const int u = one.m_u / 16, v = one.m_v / 16;
    int       button = -1;
    if (title && u == WRITTEN_U && one.m_w / 16 == WRITTEN_WIDE)
        button = controls::START;
    for (const Place &p : PLACES)
        if (!title && p.u == u && p.v == v)
            button = p.button;
    if (button < 0)
        return false;
    if ((int)g_magSystem.m_scene.m_menu_id == -1)                       /* only menus put them up; one that was torn away by a save that is loaded leaves its signs behind */
    {
        *out = {};
        return true;
    }
    const auto seen = [&](const std::string &as) {
        if (one.m_color[3] > 0)
            s_seen[button] = { askClock(), as };
    };
    const std::string name = look::withPad() ? "" : controls::buttonName(button, false);
    const Picture    *is = name.empty() || name == "-" ? nullptr : title ? pressFor(name, v) : keyFor(name, roomFor(all, one));
    if (is == nullptr)
    {
        seen(nameIn2006(button));
        return false;
    }
    seen(name);
    Picture *p = const_cast<Picture *>(is);
    i3dTexRegsSet(p->regs, &p->tex.m_handle, nullptr, 0);
    const int cell = one.m_w / 16;
    *out = { p->regs, p->wide * 16, HIGH * 16, title ? 0 : (p->wide <= cell ? (cell - p->wide) / 2 : cell - p->wide) * 16 };       /* the words come after it, so it grows to the left */
    return true;
}

/* "press the X button", also with a line's end in between ("#n"); the signs that are no letters are two bytes long there. */
const char *words(const char *text)
{
    struct Word
    {
        const char *says;
        int         button;
    };
    static constexpr Word WORDS[] = { { "X", controls::CROSS }, { "\x81\x7e", controls::CROSS }, { "\x81\x9b", controls::CIRCLE }, { "\x81\xa0", controls::SQUARE }, { "\x81\xa2", controls::TRIANGLE },
                                      { "R1", controls::R1 }, { "R2", controls::R2 }, { "L1", controls::L1 }, { "L2", controls::L2 }, { "START", controls::START }, { "SELECT", controls::SELECT } };
    static std::set<std::string> s_said;        /* a text is read for as long as it stands there */
    if (text == nullptr || look::withPad() || (std::strstr(text, "button") == nullptr && std::strstr(text, "analog") == nullptr))
        return text;
    std::string all = text;
    bool        changed = false;
    for (const char *gap : { " ", "#n" })
        for (const char *after : { " ", "#n" })
            for (const Word &w : WORDS)
            {
                const std::string is = std::string("the") + gap + w.says + after + "button", name = controls::buttonName(w.button, false);
                for (size_t at = 0; name != "-" && (at = all.find(is, at)) != std::string::npos; changed = true)
                    all.replace(at, is.size(), std::string("the") + gap + name + after + "key");
            }
    static const std::string STICK = "the left analog stick";
    const std::string        keys = controls::buttonName(controls::LS, false);
    for (size_t at = 0; !keys.empty() && (at = all.find(STICK, at)) != std::string::npos; changed = true)
        all.replace(at, STICK.size(), "the " + keys + " keys");
    return changed ? s_said.insert(all).first->c_str() : text;
}

void facts(std::map<std::string, std::string> *f)
{
    std::string all;
    for (const auto &[button, how] : s_seen)
        if (std::fabs(askClock() - how.first) < 4.5 / 30.0)         /* by the clock of the wall a picture that took long to write made them old */
            all += (all.empty() ? "" : " ") + how.second;
    (*f)["signs"] = all.empty() ? "none" : all;
    (*f)["signs.words"] = words("Hold the R1 button, press the#nX button, the \x81\x7e button or the \x81\xa2#nbutton, or move the left analog stick");      /* as the lessons are written */
}
} // namespace ror15::keysigns
