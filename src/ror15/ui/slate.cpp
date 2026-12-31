/* The art of her bag: slate.h says how to use it. */
#include "ror15/image.h"
#include "ror15/ui/slate.h"

#include "ror15/ask.h"
#include "ror15/feel.h"
#include "ror15/ui/crayon.h"
#include "ror15/ui/ui.h"

#include "game/gamman.h"
#include "rosepan/io/rosepan_paths.h"
#include "snd/sndman.h"

#include <SDL3/SDL_timer.h>
#include <imgui_internal.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <future>
#include <map>

namespace ror15::slate
{
namespace
{
enum Sheet { BAG, MONTHS, CHEST, OPTIONS, ALBUM, TITLE, BASE, ITEMS_1, ITEMS_2, ITEMS_3, ITEMS_4, SHEETS };
struct
{
    const char *pack, *name;
} const FILES[SHEETS] = {
    { "data/mnurpk/mnuitem.rpk", "tex01.tm2" },     { "data/mnurpk/mnuitem.rpk", "tex03.tm2" }, { "data/mnurpk/mnustock.rpk", "texstock.tm2" }, { "data/mnurpk/mnuopt.rpk", "option.tm2" },
    { "data/mnurpk/mnupbook.rpk", "ehontex01.tm2" }, { "data/mnurpk/mnutitle.rpk", "ti_05.tm2" }, { "data/mnurpk/mnuitem.rpk", "base.tm2" },     { "data/mnurpk/mnuitem.rpk", "item01.tm2" },
    { "data/mnurpk/mnuitem.rpk", "item02.tm2" },     { "data/mnurpk/mnuitem.rpk", "item03.tm2" }, { "data/mnurpk/mnuitem.rpk", "item04.tm2" },
};
const struct
{
    char  sign;
    Sheet sheet;
    int   x, y, w, h;
} LETTERS[] = {
#define LETTER(sign, sheet, x, y, w, h) { sign, sheet, x, y, w, h },
#include "ror15/ui/slate_letters.def"
#undef LETTER
};
/* The long lines the chalk is taken from: left, top, width, height in the bag's sheet. */
constexpr int LINES[4][4] = { { 0, 420, 190, 17 }, { 40, 275, 165, 10 }, { 240, 65, 231, 25 }, { 0, 437, 190, 17 } };
constexpr int DOTS[4] = { 240, 144, 75, 8 };

using Bytes = std::vector<unsigned char>;
struct Image
{
    int   w = 0, h = 0, full = 168;             /* full: the grey of its chalk where it lies thick */
    Bytes rgba;
    int   alpha(int x, int y) const { return x >= 0 && y >= 0 && x < w && y < h ? rgba[(std::size_t)(y * w + x) * 4 + 3] : 0; }
    int   grey(int x, int y) const { return rgba[(std::size_t)(y * w + x) * 4]; }
};
struct Cell                                     /* a place in the atlas; w and h in pixels of 2006 */
{
    int x = 0, y = 0, w = 0, h = 0;
};
struct Kit                                      /* what the reading brings: pixels, not yet on the graphics card */
{
    bool                              good = false;
    Image                             atlas, base, items[4];
    std::map<char, std::vector<Cell>> letters;
    Cell                              chalk[4], dots;
    struct
    {
        Cell cell;
        int  left = 0, wide = 0;
    } plain[96];
};
constexpr int  ATLAS = 1024, BAND = 9;          /* a straightened line is so many pixels high */
constexpr float THIN = 2.2f;                    /* what a line of the bag is wide, in the pixels of 2006 */
Kit            s_kit;
ImTextureData *s_atlas, *s_base, *s_items[4];

template <typename T> T at(const Bytes &b, std::size_t p)
{
    T v = {};
    if (p + sizeof(T) <= b.size())
        std::memcpy(&v, b.data() + p, sizeof(T));
    return v;
}

/* One file out of a pack of the disc. */
Bytes readOut(const std::string &path, const std::string &name)
{
    const auto part = [&](std::uint64_t from, std::size_t size) {
        const std::string b = image::part(path.c_str(), from, size);
        return Bytes(b.begin(), b.end());
    };
    const Bytes head = part(0, 0x4000);
    if (head.size() < 0x20 || std::memcmp(head.data(), "RTPK", 4) != 0)
        return {};
    const std::uint32_t whole = at<std::uint32_t>(head, 4), flags = at<std::uint16_t>(head, 10), count = at<std::uint16_t>(head, 14);
    const std::size_t   sizes = 0x20, offsets = sizes + ((flags & 1) != 0 ? 4 * count : 0);
    std::size_t         names = offsets + 4 * count;
    for (std::uint32_t bit = 0x10; bit <= 0x200; bit <<= 1)
        names += (flags & bit) != 0 ? 2 * count : 0;
    for (std::uint32_t i = 0; i < count && names < head.size() && (flags & 0x8000) != 0; i++)
    {
        const std::string  here(reinterpret_cast<const char *>(head.data()) + names, strnlen(reinterpret_cast<const char *>(head.data()) + names, head.size() - names));
        names += here.size() + 1;
        if (here != name)
            continue;
        const std::uint32_t from = at<std::uint32_t>(head, offsets + 4 * i);
        const std::uint32_t size = (flags & 1) != 0 ? at<std::uint32_t>(head, sizes + 4 * i) : (i + 1 < count ? at<std::uint32_t>(head, offsets + 4 * (i + 1)) : whole) - from;
        if (size == 0 || size > 8u << 20)
            return {};
        return part(from, size);
    }
    return {};
}

/* TIM2 with 16 or 256 colours: all the menus' pictures are. */
Image picture(const Bytes &b)
{
    if (b.size() < 0x40 || std::memcmp(b.data(), "TIM2", 4) != 0)
        return {};
    const std::size_t   p = b[5] == 1 ? 0x80 : 0x10;
    const std::uint32_t colours = at<std::uint32_t>(b, p + 4) / 4, size = at<std::uint32_t>(b, p + 8), head = at<std::uint16_t>(b, p + 12), kind = at<std::uint8_t>(b, p + 0x13);
    Image               out;
    out.w = at<std::uint16_t>(b, p + 0x14);
    out.h = at<std::uint16_t>(b, p + 0x16);
    if ((kind != 4 && kind != 5) || out.w <= 0 || out.h <= 0 || out.w > 1024 || out.h > 1024 || colours < 16 || p + head + size + colours * 4 > b.size() ||
        size < (std::uint32_t)(out.w * out.h) / (kind == 4 ? 2 : 1))
        return {};
    std::array<std::array<unsigned char, 4>, 256> table = {};
    for (std::uint32_t i = 0; i < (kind == 4 ? 16u : 256u); i++)
    {
        const std::uint32_t from = kind == 5 ? (i & ~0x18u) | (i & 8) << 1 | (i & 16) >> 1 : colours > 16 ? (i & 7) | (i & 8) << 1 : i;     /* the PS2 keeps its colours in blocks of eight */
        const std::size_t   q = p + head + size + from * 4;
        if (from < colours)
            table[i] = { b[q], b[q + 1], b[q + 2], (unsigned char)std::min(255, b[q + 3] * 2) };
    }
    out.rgba.resize((std::size_t)(out.w * out.h) * 4);
    for (int i = 0; i < out.w * out.h; i++)
    {
        const std::size_t q = p + head;
        const int         c = kind == 5 ? b[q + (std::size_t)i] : (b[q + (std::size_t)i / 2] >> (i % 2 * 4)) & 15;
        std::memcpy(&out.rgba[(std::size_t)i * 4], table[(std::size_t)c].data(), 4);
    }
    return out;
}

struct Shelf                                    /* places in the atlas, one row after the other */
{
    int  x = 1, y = 1, high = 0;
    Cell take(int w, int h)
    {
        if (x + w + 2 > ATLAS)
        {
            x = 1;
            y += high + 2;
            high = 0;
        }
        const Cell c = { x, y, w, h };
        x += w + 2;
        high = std::max(high, h);
        return c;
    }
};

/* In the atlas everything is white; how much chalk there is stands in the alpha, so that the colour comes with the drawing. */
void put(Image *atlas, int x, int y, float alpha)
{
    if (x < 0 || y < 0 || x >= atlas->w || y >= atlas->h)
        return;
    unsigned char *to = &atlas->rgba[(std::size_t)(y * atlas->w + x) * 4];
    to[0] = to[1] = to[2] = 255;
    to[3] = (unsigned char)std::clamp(alpha, 0.0f, 255.0f);
}

/* Each menu has a grey of its own for its chalk, up to white. Only how thick the chalk lies there is wanted: the grey comes back with the colour. */
float chalkAt(const Image &from, int x, int y)
{
    return x >= 0 && y >= 0 && x < from.w && y < from.h ? (float)from.alpha(x, y) * std::min(1.0f, (float)from.grey(x, y) / (float)from.full) : 0.0f;
}

/* A line that a hand drew, pulled straight: for each pixel along it the ones around its middle. Every stroke of ours is made of it, so it has the grain,
 * the gaps and the edges of the real chalk. */
void straighten(const Image &from, const int *line, Image *atlas, Cell *cell)
{
    std::vector<float> middle((std::size_t)line[2], -1.0f);
    int                first = line[2], last = 0;
    for (int x = 0; x < line[2]; x++)
    {
        float sum = 0.0f, all = 0.0f;
        for (int y = 0; y < line[3]; y++)
        {
            const float a = std::max(0.0f, chalkAt(from, line[0] + x, line[1] + y) - 10.0f);
            all += a;
            sum += a * (float)y;
        }
        if (all < 60.0f)
            continue;
        middle[(std::size_t)x] = sum / all;
        first = std::min(first, x);
        last = x;
    }
    if (last - first < 40)
        return;
    cell->w = last - first + 1;
    for (int x = first; x <= last; x++)
    {
        float     sum = 0.0f;
        int       n = 0;
        for (int i = std::max(first, x - 2); i <= std::min(last, x + 2); i++)
            if (middle[(std::size_t)i] >= 0.0f)
            {
                sum += middle[(std::size_t)i];
                n++;
            }
        if (n == 0)
            continue;
        for (int k = 0; k < BAND; k++)
        {
            const float y = sum / (float)n + (float)(k - BAND / 2);
            const int   whole = (int)std::floor(y);
            const float part = y - (float)whole;
            const auto  read = [&](int row) { return row >= 0 && row < line[3] ? chalkAt(from, line[0] + x, line[1] + row) : 0.0f; };
            put(atlas, cell->x + x - first, cell->y + k, read(whole) * (1.0f - part) + read(whole + 1) * part);
        }
    }
}

void cut(const Image &from, int x, int y, Image *atlas, const Cell &to)
{
    for (int j = 0; j < to.h; j++)
        for (int i = 0; i < to.w; i++)
            put(atlas, to.x + i, to.y + j, chalkAt(from, x + i, y + j));
}

/* The letters of the long texts: a font of one bit, sixteen pixels high, with the width of each sign (game/gamfont.h). */
bool readPlain(const Bytes &font, Kit *kit, Shelf *shelf)
{
    const std::size_t widths = 4 + at<std::uint32_t>(font, 0x1c), glyphs = 4 + at<std::uint32_t>(font, 0x20);
    const int         w = at<std::uint8_t>(font, 0x0e), h = at<std::uint8_t>(font, 0x0f), row = (w + 7) / 8;
    if (w != 16 || h != 16 || at<std::uint8_t>(font, 0x10) != 1 || glyphs + (std::size_t)(96 * row * h) > font.size())
        return false;
    for (int g = 0; g < 96; g++)                /* the signs from the space to ~ come first, in their order */
    {
        auto &p = kit->plain[g];
        p.cell = shelf->take(w, h);
        p.left = font[widths + (std::size_t)g * 2];
        p.wide = font[widths + (std::size_t)g * 2 + 1];
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++)
                put(&kit->atlas, p.cell.x + x, p.cell.y + y, (font[glyphs + (std::size_t)((g * h + y) * row + x / 8)] >> (7 - x % 8) & 1) != 0 ? 255.0f : 0.0f);
    }
    return true;
}

Kit readAll(const std::array<std::string, SHEETS> &paths)
{
    Kit   kit;
    Image sheets[SHEETS];
    for (int s = 0; s < SHEETS; s++)
        if (sheets[s] = picture(readOut(paths[(std::size_t)s], FILES[s].name)); sheets[s].w != 512)
            return kit;
    for (int s = 0; s < BASE; s++)
    {
        int greys[256] = {}, all = 0, over = 0;
        for (int i = 0; i < 512 * 512; i++)
            if (const int x = i % 512, y = i / 512; sheets[s].alpha(x, y) > 128)
                greys[sheets[s].grey(x, y)]++, all++;
        for (int g = 255; g > 0 && over * 20 < all; g--)         /* the lightest twentieth */
            over += greys[g], sheets[s].full = std::max(g, 60);
    }
    kit.atlas.w = kit.atlas.h = ATLAS;
    kit.atlas.rgba.assign((std::size_t)(ATLAS * ATLAS) * 4, 0);
    Shelf shelf;
    for (int i = 0; i < 4; i++)
    {
        kit.chalk[i] = shelf.take(LINES[i][2], BAND);
        straighten(sheets[BAG], LINES[i], &kit.atlas, &kit.chalk[i]);
    }
    kit.dots = shelf.take(DOTS[2], DOTS[3]);
    cut(sheets[BAG], DOTS[0], DOTS[1], &kit.atlas, kit.dots);
    for (const auto &l : LETTERS)
    {
        const Cell c = shelf.take(l.w, l.h);
        cut(sheets[l.sheet], l.x, l.y, &kit.atlas, c);
        kit.letters[l.sign].push_back(c);
    }
    if (!readPlain(readOut(paths[BAG], "fnt16US.bin"), &kit, &shelf) || shelf.y + shelf.high > ATLAS)
        return kit;
    kit.base = std::move(sheets[BASE]);
    for (int i = 0; i < 4; i++)
        kit.items[i] = std::move(sheets[ITEMS_1 + i]);
    kit.good = true;
    return kit;
}

ImTextureData *shown(const Image &from)
{
    ImTextureData *t = ui::textureOf(from.w, from.h);
    std::memcpy(t->GetPixelsAt(0, 0), from.rgba.data(), from.rgba.size());
    ui::filled(t);
    return t;
}

ImVec2 uv(float x, float y)
{
    return ImVec2(x / (float)ATLAS, y / (float)ATLAS);
}

void paste(ImDrawList *draw, const Cell &c, ImVec2 at, float w, float h, ImU32 color)
{
    draw->AddImage(s_atlas->GetTexRef(), at, ImVec2(at.x + w, at.y + h), uv((float)c.x, (float)c.y), uv((float)(c.x + c.w), (float)(c.y + c.h)), color);
}

float rough(int seed, int i)                    /* -1 to 1, always the same */
{
    std::uint32_t n = (std::uint32_t)seed * 374761393u + (std::uint32_t)i * 668265263u;
    n = (n ^ (n >> 13)) * 1274126177u;
    return (float)((n ^ (n >> 16)) & 0xffffu) / 32767.5f - 1.0f;
}

/* How high a sign stands and how far it hangs below the line, in pixels of 2006. */
void tall(char c, float *high, float *below)
{
    *below = 0.0f;
    if (std::strchr("bdfhkl", c) != nullptr)
        *high = 14.5f;
    else if (c == 'g' || c == 'p' || c == 'q' || c == 'y' || c == 'j')
    {
        *high = 14.5f;
        *below = 4.5f;
    }
    else if (c == 't' || c == 'i')
        *high = 12.5f;
    else if (c >= '0' && c <= '9')
        *high = 12.5f;
    else if (c == 'J')
    {
        *high = 17.0f;
        *below = 3.0f;
    }
    else if (c >= 'A' && c <= 'Z')
        *high = 14.0f;
    else if (c == '.')
        *high = 3.0f;
    else if (c == ',')
    {
        *high = 6.0f;
        *below = 3.0f;
    }
    else if (c == '\'')
    {
        *high = 5.0f;
        *below = -9.5f;
    }
    else
        *high = 10.0f;
}

/* Signs that are in none of the words of 2006, drawn after them: ways of the chalk, up from the line. */
struct Own
{
    float                                       wide;
    std::vector<std::vector<std::array<float, 2>>> ways;
};
const std::map<char, Own> &own()
{
    static const std::map<char, Own> s_own = {
        { 'j', { 5.0f, { { { 3.4f, 9.0f }, { 3.7f, 3.0f }, { 3.2f, -2.5f }, { 1.8f, -4.3f }, { 0.4f, -3.4f } }, { { 3.4f, 12.2f }, { 3.9f, 13.4f } } } } },
        { 'z', { 7.5f, { { { 0.6f, 8.9f }, { 6.6f, 9.4f }, { 3.6f, 4.6f }, { 0.6f, 0.6f }, { 7.0f, 0.4f } } } } },
        { 'Q', { 11.0f, { { { 6.4f, 13.6f }, { 2.4f, 12.0f }, { 0.6f, 7.0f }, { 2.4f, 1.6f }, { 5.8f, 0.4f }, { 9.4f, 3.0f }, { 10.2f, 8.4f }, { 8.2f, 12.8f }, { 5.6f, 13.8f } }, { { 6.6f, 3.6f }, { 11.0f, -1.4f } } } } },
        { 'W', { 13.0f, { { { 0.4f, 13.6f }, { 3.4f, 0.6f }, { 6.6f, 9.6f }, { 9.4f, 0.8f }, { 12.6f, 14.0f } } } } },
        { 'X', { 9.5f, { { { 0.6f, 13.6f }, { 9.0f, 0.2f } }, { { 8.6f, 14.0f }, { 0.4f, 0.4f } } } } },
        { 'Y', { 9.5f, { { { 0.4f, 13.8f }, { 4.6f, 7.4f } }, { { 9.0f, 14.2f }, { 4.7f, 7.0f }, { 3.6f, 0.0f } } } } },
        { 'Z', { 9.5f, { { { 0.6f, 13.2f }, { 8.8f, 13.8f }, { 4.6f, 7.0f }, { 0.5f, 0.6f }, { 9.2f, 0.4f } } } } },
        { '?', { 7.5f, { { { 0.6f, 10.6f }, { 1.8f, 13.4f }, { 4.6f, 14.0f }, { 6.6f, 11.8f }, { 5.6f, 8.8f }, { 3.6f, 7.0f }, { 3.4f, 4.2f } }, { { 3.2f, 1.4f }, { 3.6f, 0.2f } } } } },
        { '!', { 3.5f, { { { 2.0f, 14.0f }, { 1.4f, 4.6f } }, { { 1.2f, 1.4f }, { 1.6f, 0.2f } } } } },
        { '(', { 4.5f, { { { 4.0f, 14.6f }, { 1.4f, 10.4f }, { 0.8f, 4.6f }, { 3.4f, -1.6f } } } } },
        { ')', { 4.5f, { { { 0.6f, 14.6f }, { 3.2f, 10.0f }, { 3.4f, 4.2f }, { 0.8f, -1.6f } } } } },
        { ':', { 3.0f, { { { 1.2f, 8.4f }, { 1.6f, 7.2f } }, { { 1.0f, 1.6f }, { 1.4f, 0.4f } } } } },
        { '-', { 6.5f, { { { 0.6f, 5.4f }, { 5.8f, 5.8f } } } } },
        { '+', { 8.0f, { { { 0.6f, 5.4f }, { 7.4f, 5.8f } }, { { 4.2f, 9.2f }, { 3.8f, 1.8f } } } } },
        { '/', { 6.5f, { { { 5.8f, 14.0f }, { 0.6f, -1.0f } } } } },
        { '&', { 9.5f, { { { 8.8f, 0.4f }, { 3.2f, 8.4f }, { 2.4f, 12.0f }, { 4.6f, 13.8f }, { 6.4f, 11.8f }, { 5.2f, 8.6f }, { 1.4f, 5.2f }, { 0.8f, 2.0f }, { 3.4f, 0.2f }, { 6.6f, 1.6f }, { 8.8f, 5.6f } } } } },
    };
    return s_own;
}

struct Written                                  /* one sign of a word, ready to be drawn */
{
    const Cell *cell = nullptr;
    const Own  *ours = nullptr;
    int         plain = -1;                     /* no hand ever wrote it here: the plain letter */
    float       w = 0.0f, h = 0.0f, below = 0.0f, step = 0.0f;
};

Written written(char c, int place, int turn)
{
    Written w;
    if (c == ' ')
    {
        w.step = 6.0f;
        return w;
    }
    tall(c, &w.h, &w.below);
    if (const auto it = s_kit.letters.find(c); it != s_kit.letters.end())
    {
        w.cell = &it->second[(std::size_t)(place + turn) % it->second.size()];
        const float high = (float)w.cell->h;
        if (high > w.h * 0.72f && high < w.h * 1.28f)           /* as large as it was written: so its lines stay as thin */
            w.h = high;
        w.w = (float)w.cell->w * w.h / high;
        w.step = w.w + 0.1f;                    /* as close as in "Jennifer" and "Equip" */
    }
    else if (const auto o = own().find(c); o != own().end())
    {
        w.ours = &o->second;
        w.w = w.ours->wide;
        w.step = w.w + 0.4f;
    }
    else if (c > ' ' && c < 127)
    {
        w.plain = c - ' ';
        w.w = w.h = 16.0f;
        w.below = 3.0f;
        w.step = (float)s_kit.plain[w.plain].wide + 2.0f;
    }
    return w;
}
} // namespace

bool ready()
{
    static std::future<Kit> s_coming;
    static bool             s_asked;
    if (s_kit.good)
        return s_atlas != nullptr && !hidden();
    if (!s_asked)
    {
        s_asked = true;
        std::array<std::string, SHEETS> paths;
        for (int i = 0; i < SHEETS; i++)
            if (char file[1024]; RosePan_PathResolveData(FILES[i].pack, file, sizeof(file)))
                paths[(std::size_t)i] = file;
        s_coming = std::async(std::launch::async, readAll, paths);
        return false;
    }
    if (!s_coming.valid() || s_coming.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
        return false;
    s_kit = s_coming.get();
    if (!s_kit.good)
        return false;
    s_atlas = shown(s_kit.atlas);
    s_base = shown(s_kit.base);
    s_kit.atlas.rgba = {};
    s_kit.base.rgba = {};
    return true;
}

Pixels fromDisc(const char *pack, const char *name)
{
    char path[1024];
    if (!RosePan_PathResolveData(pack, path, sizeof(path)))
        return {};
    Image is = picture(readOut(path, name));
    return { is.w, is.h, std::move(is.rgba) };
}

float unit(ImVec2 a, ImVec2 b)
{
    return (b.y - a.y) / 448.0f;
}

ImU32 faded(ImU32 color, float alpha)
{
    return (color & ~IM_COL32_A_MASK) | (ImU32)std::lround((float)(color >> IM_COL32_A_SHIFT) * std::clamp(alpha, 0.0f, 1.0f)) << IM_COL32_A_SHIFT;
}

double now()
{
    const double t = askClock();
    return t >= 0.0 ? t : (double)SDL_GetTicks() / 1000.0;
}

int version(int seed)
{
    return crayon::trembles() ? (int)((std::int64_t)(now() * 6.0) + seed) & 3 : seed & 3;
}

float comes(double since, float later, float takes)
{
    return (float)std::clamp((since * 30.0 - later) / takes, 0.0, 1.0);
}

ImVec2 shakes(double since, float u)
{
    static constexpr float WAY[5][2] = { { 5, 3 }, { 2, 5 }, { -2, 4 }, { -4, -5 }, { 5, -5 } };
    const int              i = (int)(since * 6.0);
    return since < 0.0 || i > 4 ? ImVec2() : ImVec2(WAY[i][0] * u * WIDER, WAY[i][1] * u);
}

void sound(Sound what)
{
    g_sndMan.playSe(what);
}

/* ---- grounds and lines ---- */

/* The slate in nine parts: its worn edge keeps its size, the middle is stretched. */
void board(ImDrawList *draw, ImVec2 a, ImVec2 b, float u, float alpha)
{
    if (!ready())
        return;
    constexpr float W = 512.0f, H = 448.0f, EDGE = 56.0f;
    const float     by = std::min({ EDGE * u, (b.y - a.y) * 0.5f, (b.x - a.x) * 0.5f / WIDER }), bx = by * WIDER, cut = by / u;
    const float     x[4] = { a.x, a.x + bx, b.x - bx, b.x }, y[4] = { a.y, a.y + by, b.y - by, b.y };
    const float     s[4] = { 0.0f, cut / W, 1.0f - cut / W, 1.0f }, t[4] = { 0.0f, cut / 512.0f, (H - cut) / 512.0f, H / 512.0f };
    const ImU32     color = faded(IM_COL32_WHITE, alpha);
    for (int j = 0; j < 3; j++)
        for (int i = 0; i < 3; i++)
            if (x[i + 1] > x[i] && y[j + 1] > y[j])
                draw->AddImage(s_base->GetTexRef(), ImVec2(x[i], y[j]), ImVec2(x[i + 1], y[j + 1]), ImVec2(s[i], t[j]), ImVec2(s[i + 1], t[j + 1]), color);
}

void stroke(ImDrawList *draw, const std::vector<ImVec2> &way, float u, ImU32 color, int seed, bool lives, float thick)
{
    if (!ready() || way.size() < 2 || (color >> IM_COL32_A_SHIFT) == 0)
        return;
    for (std::size_t i = 1; i + 1 < way.size(); i++)                        /* at a sharp corner the chalk is set down anew: bent round it, it would show a spike */
    {
        const float ax = way[i].x - way[i - 1].x, ay = way[i].y - way[i - 1].y, bx = way[i + 1].x - way[i].x, by = way[i + 1].y - way[i].y;
        if (ax * bx + ay * by > 0.35f * std::hypot(ax, ay) * std::hypot(bx, by))
            continue;
        stroke(draw, std::vector<ImVec2>(way.begin(), way.begin() + (std::ptrdiff_t)i + 1), u, color, seed, lives, thick);
        return stroke(draw, std::vector<ImVec2>(way.begin() + (std::ptrdiff_t)i, way.end()), u, color, seed + 4, lives, thick);
    }
    if (thick > 1.7f)                                                       /* a thick one is filled by going there and back, not by a blunt chalk */
    {
        const int   n = (int)std::ceil(thick / 0.8f);
        const float all = (thick - 0.8f) * THIN * u;
        for (int k = 0; k < n; k++)
        {
            std::vector<ImVec2> one = way;
            const float         off = all * ((float)k / (float)(n - 1) - 0.5f);
            for (std::size_t i = 0; i < way.size(); i++)
            {
                const ImVec2 q0 = way[i > 0 ? i - 1 : 0], q1 = way[std::min(i + 1, way.size() - 1)];
                const float  d = std::max(std::hypot(q1.x - q0.x, q1.y - q0.y), 0.001f), more = off + 0.3f * u * rough(seed + k, (int)i);
                one[i] = ImVec2(way[i].x - (q1.y - q0.y) / d * more, way[i].y + (q1.x - q0.x) / d * more);
            }
            stroke(draw, one, u, color, seed + k * 4, lives, 0.8f);
        }
        return;
    }
    const int           turn = lives ? version(seed) : seed & 3;
    const Cell         &chalk = s_kit.chalk[(std::size_t)turn];
    std::vector<ImVec2> p;                                                  /* round where the way has corners, a step about every two pixels */
    std::vector<float>  far;
    for (std::size_t i = 0; i + 1 < way.size(); i++)
    {
        const ImVec2 q0 = way[i > 0 ? i - 1 : 0], q1 = way[i], q2 = way[i + 1], q3 = way[std::min(i + 2, way.size() - 1)];
        const int    n = std::clamp((int)(std::hypot(q2.x - q1.x, q2.y - q1.y) / (2.5f * u)), 1, 60);
        for (int k = i == 0 ? 0 : 1; k <= n; k++)
        {
            const float t = (float)k / (float)n, t2 = t * t, t3 = t2 * t;
            const auto  round = [&](float c0, float c1, float c2, float c3) { return 0.5f * (2.0f * c1 + (c2 - c0) * t + (2.0f * c0 - 5.0f * c1 + 4.0f * c2 - c3) * t2 + (3.0f * c1 - c0 - 3.0f * c2 + c3) * t3); };
            p.push_back(ImVec2(round(q0.x, q1.x, q2.x, q3.x), round(q0.y, q1.y, q2.y, q3.y)));
            far.push_back(p.size() < 2 ? 0.0f : far.back() + std::hypot(p.back().x - p[p.size() - 2].x, p.back().y - p[p.size() - 2].y) / u);
        }
    }
    const float  from = (float)((unsigned)seed * 37u % 60u), room = (float)chalk.w - 2.0f, half = (float)BAND * 0.5f * u * thick;
    const auto   along = [&](float d) {                                     /* there and back on the straightened line, so that any length is there */
        const float x = std::fmod(from + d, room * 2.0f);
        return (float)chalk.x + 1.0f + (x < room ? x : room * 2.0f - x);
    };
    ImVec2 left, right;
    float  before = 0.0f;
    for (std::size_t i = 0; i < p.size(); i++)
    {
        const ImVec2 q0 = p[i > 0 ? i - 1 : 0], q1 = p[std::min(i + 1, p.size() - 1)];
        const float  dx = q1.x - q0.x, dy = q1.y - q0.y, d = std::max(std::hypot(dx, dy), 0.001f);
        const float  thins = (i == 0 || i + 1 == p.size()) && far.back() > 12.0f ? 0.45f : 1.0f;     /* it ends in a point, not cut off; a short one is a piece of something longer */
        const ImVec2 aside(-dy / d * half * thins, dx / d * half * thins), l(p[i].x + aside.x, p[i].y + aside.y), r(p[i].x - aside.x, p[i].y - aside.y);
        const float  s = along(far[i]);
        if (i > 0)
            draw->AddImageQuad(s_atlas->GetTexRef(), left, l, r, right, uv(before, (float)(chalk.y + BAND)), uv(s, (float)(chalk.y + BAND)), uv(s, (float)chalk.y), uv(before, (float)chalk.y), color);
        left = l;
        right = r;
        before = s;
    }
}

/* As a hand draws one over the slate: 0.9 pixels off the straight way, in waves of 27 to 55 pixels. */
void line(ImDrawList *draw, ImVec2 a, ImVec2 b, float u, ImU32 color, int seed, bool lives)
{
    const float  length = std::hypot(b.x - a.x, b.y - a.y) / u;
    const int    n = std::clamp((int)(length / 9.0f), 2, 90), hand = seed * 4 + (lives ? version(seed) : 0);
    const ImVec2 aside((a.y - b.y) / std::max(length * u, 0.001f), (b.x - a.x) / std::max(length * u, 0.001f));
    std::vector<ImVec2> way;
    for (int i = 0; i <= n; i++)
    {
        const float t = (float)i / (float)n, d = t * length;
        const float off = (0.9f * std::sin(d / 8.7f + rough(hand, 1) * 3.0f) * (0.6f + 0.4f * rough(hand, 2)) + 0.8f * std::sin(d / 4.3f + rough(hand, 3) * 3.0f) + 0.35f * rough(hand, 10 + i)) * u;
        way.push_back(ImVec2(a.x + (b.x - a.x) * t + aside.x * off, a.y + (b.y - a.y) * t + aside.y * off));
    }
    stroke(draw, way, u, color, seed, lives, 0.75f);           /* beside the frames of the bag a full one looks heavy */
}

void frame(ImDrawList *draw, ImVec2 a, ImVec2 b, float u, ImU32 color, int seed, bool lives)
{
    const auto over = [&](int i) { return (3.5f + 2.0f * rough(seed, i)) * u; };         /* each line goes on over the corner */
    line(draw, ImVec2(a.x - over(1), a.y), ImVec2(b.x + over(2), a.y), u, color, seed, lives);
    line(draw, ImVec2(b.x, a.y - over(3)), ImVec2(b.x, b.y + over(4)), u, color, seed + 1, lives);
    line(draw, ImVec2(a.x - over(5), b.y), ImVec2(b.x + over(6), b.y), u, color, seed + 2, lives);
    line(draw, ImVec2(a.x, a.y - over(7)), ImVec2(a.x, b.y + over(8)), u, color, seed + 3, lives);
}

void dots(ImDrawList *draw, ImVec2 a, float wide, float u, ImU32 color)
{
    if (!ready())
        return;
    const Cell &c = s_kit.dots;
    const float w = (float)c.w * u * WIDER;
    for (float x = 0.0f; x < wide; x += w)
    {
        const float part = std::min(1.0f, (wide - x) / w);
        draw->AddImage(s_atlas->GetTexRef(), ImVec2(a.x + x, a.y), ImVec2(a.x + x + w * part, a.y + (float)c.h * u), uv((float)c.x, (float)c.y), uv((float)c.x + (float)c.w * part, (float)(c.y + c.h)), color);
    }
}

bool marks()
{
    return feel().chalk_marks != 0.0f && ready();
}

/* Ink on paper becomes chalk on slate, what was marked in a colour becomes the red crayon; how clear it is stays. */
ImU32 like(ImU32 c)
{
    const auto  is = [&](ImU32 other) { return ((c ^ other) & ~IM_COL32_A_MASK) == 0; };
    const ImU32 color = is(crayon::INK) || is(crayon::CHALK) ? CHALK : is(crayon::YELLOW) || is(crayon::LEAF) ? BRIGHT : is(crayon::ROSE) || is(crayon::RED) ? RED : PENCIL;
    return faded(color, (float)(c >> IM_COL32_A_SHIFT) / 255.0f * (is(crayon::FADED) ? 0.55f : 1.0f));
}

void mark(ImDrawList *draw, ImVec2 a, ImVec2 b, ImU32 color, float width, int seed)
{
    if (!marks())
        return crayon::line(draw, a, b, color, width, seed);
    const float  far = std::hypot(b.x - a.x, b.y - a.y) * 0.03f;
    const ImVec2 middle((a.x + b.x) * 0.5f + rough(seed, 1) * far, (a.y + b.y) * 0.5f + rough(seed, 2) * far);
    stroke(draw, { a, middle, b }, std::max(width / 2.0f, 0.5f), like(color), seed);
}

/* ---- letters ---- */

float handWide(const std::string &words, float u)
{
    if (!ready())
        return 0.0f;
    float x = 0.0f;
    for (std::size_t i = 0; i < words.size(); i++)
        x += written(words[i], (int)i, 0).step;
    return x * u * WIDER;
}

void hand(ImDrawList *draw, ImVec2 at, float u, const std::string &words, ImU32 color, bool lives, int letters)
{
    if (!ready())
        return;
    const std::size_t count = letters < 0 ? words.size() : std::min((std::size_t)letters, words.size());
    const int         turn = lives ? version(0) : 0;
    float             x = at.x;
    for (std::size_t i = 0; i < count; i++)
    {
        const Written still = written(words[i], (int)i, 0), w = lives ? written(words[i], (int)i, turn) : still;        /* its place stays while it lives */
        const float   foot = at.y + (15.0f + rough((int)words.size(), (int)i) * 0.7f) * u;
        if (w.cell != nullptr)
        {
            const float moves = lives && s_kit.letters[words[i]].size() == 1 ? 0.5f * u : 0.0f;       /* written only once in 2006: it trembles a little instead */
            paste(draw, *w.cell, ImVec2(x + rough(turn, (int)i) * moves, foot - (w.h - w.below) * u + rough(turn, (int)i + 50) * moves), w.w * u * WIDER, w.h * u, color);
        }
        else if (w.ours != nullptr)
            for (std::size_t k = 0; k < w.ours->ways.size(); k++)
            {
                std::vector<ImVec2> way;
                for (std::size_t p = 0; p < w.ours->ways[k].size(); p++)
                    way.push_back(ImVec2(x + (w.ours->ways[k][p][0] + 0.35f * rough(turn * 7 + (int)k, (int)p)) * u * WIDER, foot - (w.ours->ways[k][p][1] + 0.35f * rough(turn * 7 + (int)k, (int)p + 40)) * u));
                stroke(draw, way, u, color, (int)(i * 5 + k) + turn, false, 0.62f);
            }
        else if (w.plain >= 0)
            paste(draw, s_kit.plain[w.plain].cell, ImVec2(x - (float)s_kit.plain[w.plain].left * u * WIDER, foot - 13.0f * u), 16.0f * u * WIDER, 16.0f * u, color);
        x += still.step * u * WIDER;
    }
}

namespace
{
/* The game's own way of setting it: a space is eight pixels, two between the signs, sixteen from line to line (SprMan::drawText). */
template <typename Each> ImVec2 set(const std::string &words, float u, float wrap, Each each)
{
    const auto step = [](char c) { return c == ' ' ? 8.0f : c > ' ' && c < 127 ? (float)s_kit.plain[c - ' '].wide + 2.0f : 0.0f; };
    float      x = 0.0f, y = 0.0f, most = 0.0f;
    const float limit = wrap > 0.0f ? wrap / (u * WIDER) : 1e9f;
    for (std::size_t i = 0; i < words.size(); i++)
    {
        const char c = words[i];
        if (c == '\n')
        {
            x = 0.0f;
            y += 16.0f;
            continue;
        }
        if (c != ' ' && (i == 0 || words[i - 1] == ' '))                 /* does this word still fit? */
        {
            float word = 0.0f;
            for (std::size_t k = i; k < words.size() && words[k] != ' ' && words[k] != '\n'; k++)
                word += step(words[k]);
            if (x > 0.0f && x + word > limit)
            {
                x = 0.0f;
                y += 16.0f;
            }
        }
        if (c > ' ' && c < 127)
            each(s_kit.plain[c - ' '], x, y);
        x += step(c);
        most = std::max(most, x);
    }
    return ImVec2(most * u * WIDER, (y + 16.0f) * u);
}
} // namespace

ImVec2 textSize(const std::string &words, float u, float wrap)
{
    return ready() ? set(words, u, wrap, [](const auto &, float, float) {}) : ImVec2();
}

void text(ImDrawList *draw, ImVec2 at, float u, const std::string &words, ImU32 color, float wrap)
{
    if (ready())
        set(words, u, wrap, [&](const auto &p, float x, float y) { paste(draw, p.cell, ImVec2(at.x + (x - (float)p.left) * u * WIDER, at.y + y * u), 16.0f * u * WIDER, 16.0f * u, color); });
}

/* ---- drawings of things ---- */

void drawing(ImDrawList *draw, ImVec2 at, float u, int number, ImU32 color, bool lives)
{
    if (!ready() || number < 0 || number >= 120)
        return;
    const int sheet = number / 30, column = number % 30 / 10, row = number % 10;
    if (s_items[sheet] == nullptr)
    {
        Image &from = s_kit.items[sheet];
        for (std::size_t i = 0; i + 3 < from.rgba.size(); i += 4)              /* white, as in the atlas */
            from.rgba[i] = from.rgba[i + 1] = from.rgba[i + 2] = 255;
        s_items[sheet] = shown(from);
        from.rgba = {};
    }
    const float x = (float)(column * 160 + (lives ? version(number) : 0) * 40), y = (float)(row * 47);
    draw->AddImage(s_items[sheet]->GetTexRef(), at, ImVec2(at.x + 40.0f * u * WIDER, at.y + 47.0f * u), ImVec2(x / 512.0f, y / 512.0f), ImVec2((x + 40.0f) / 512.0f, (y + 47.0f) / 512.0f), color);
}

void thing(ImDrawList *draw, ImVec2 at, float u, int item, ImU32 color, bool lives)
{
    u_short field[8] = {};
    g_gamMan.m_sysData.getField(item & 0xffff, 0xd, field);                    /* its drawing, from 1; as MnuItem::getPatBase reads it */
    drawing(draw, at, u, std::max(0, (int)field[0] - 1), color, lives);
}

/* ---- in a window of ROR ---- */

/* A strip of slate over the whole width, for a page that is paper or anything else below it. */
void title(const char *words, float u)
{
    if (!ready())
        return crayon::title(words);
    ImGui::Dummy(ImVec2(1.0f, 2.0f));
    const ImVec2 at = ImGui::GetCursorScreenPos(), to(at.x + std::max(40.0f, ImGui::GetContentRegionAvail().x), at.y + (LINE + 6.0f) * u);
    ImDrawList  *draw = ImGui::GetWindowDrawList();
    ImGui::Dummy(ImVec2(to.x - at.x, to.y - at.y));
    board(draw, at, to, u);
    hand(draw, ImVec2(at.x + 9.0f * u, at.y + 2.0f * u), u, words, CHALK);
    line(draw, ImVec2(at.x + 5.0f * u, to.y - 4.0f * u), ImVec2(at.x + 16.0f * u + handWide(words, u), to.y - 4.5f * u), u, faded(CHALK, 0.8f), (int)std::strlen(words));
}

bool button(const char *label, bool chosen, float u)
{
    if (!ready())
        return crayon::button(label, chosen);
    const char       *end = ImGui::FindRenderedTextEnd(label);
    const std::string words(label, end);
    const ImVec2      at = ImGui::GetCursorScreenPos(), size(std::max(8.0f, handWide(words, u)) + 6.0f * u, (LINE + 3.0f) * u);
    const bool        pressed = ImGui::InvisibleButton(label, size), hot = ImGui::IsItemHovered();
    crayon::spot(label);
    if (ready())
    {
        hand(ImGui::GetWindowDrawList(), ImVec2(at.x + 3.0f * u, at.y + u), u, words, faded(chosen || hot ? BRIGHT : CHALK, chosen || hot ? 1.0f : 0.8f), chosen || hot);
        if (chosen)
            line(ImGui::GetWindowDrawList(), ImVec2(at.x, at.y + 19.5f * u), ImVec2(at.x + size.x, at.y + 19.0f * u), u, RED, (int)words.size(), true);
    }
    return pressed;
}

bool knows(const std::string &words)
{
    return std::all_of(words.begin(), words.end(), [](char c) { return (c >= ' ' && c < 127) || c == '\n'; });
}

static bool begins(const char *with)             /* ROR15_SLATE=on or never, for a click test or a recipe of the album */
{
    const char *const said = std::getenv("ROR15_SLATE");
    return said != nullptr && std::strcmp(said, with) == 0;
}

bool &hidden()
{
    static bool s_on = begins("never");
    return s_on;
}

bool &sampled()
{
    static bool s_on = begins("on");
    return s_on;
}

void sample()
{
    if (!sampled() || !ready())
        return;
    ImVec2 a, b;
    ui::picture(&a, &b);
    ImDrawList  *draw = ImGui::GetBackgroundDrawList();
    const float  u = unit(a, b);
    const auto   at = [&](float x, float y) { return ImVec2(a.x + x * u * WIDER, a.y + y * u); };      /* in pixels of 2006 */
    board(draw, a, b, u);
    hand(draw, at(24, 18), u, "Sewing Room", CHALK);
    line(draw, at(20, 44), at(190, 43), u, CHALK, 3);
    float y = 54.0f;
    for (const char *words : { "Equip Find Use Look Drop", "Remove tribute yes No", "Her own dress, 1930", "Jennifer opens the box", "What waits in Quiz? (3 x 7)", "0123456789 Xenia Yard & Zoo!" })
    {
        hand(draw, at(24, y), u, words, CHALK, y > 90.0f && y < 110.0f);
        y += LINE + 3.0f;
    }
    text(draw, at(24, y + 8), u, "The letters of the long texts. They break at the edge, and a comma stays a comma: 1, 2, 3!", PLAIN, 230.0f * u * WIDER);
    for (int i = 0; i < 4; i++)
    {
        const ImVec2 p = at(280.0f + (float)i * 54.0f, 20.0f), q = at(320.0f + (float)i * 54.0f, 68.0f);
        frame(draw, p, q, u, i == 1 ? BRIGHT : CHALK, 20 + i * 4, i == 1);
        drawing(draw, p, u, i * 9 + 2, i == 3 ? faded(PENCIL, DIM) : PENCIL, i == 1);
    }
    frame(draw, at(280, 96), at(482, 190), u, CHALK, 50);
    hand(draw, at(290, 102), u, "Cut", BRIGHT, true);
    stroke(draw, { at(300, 150), at(330, 130), at(350, 160), at(380, 126), at(420, 158), at(460, 140) }, u, RED, 1);
    line(draw, at(290, 176), at(470, 175), u, RED, 9);
    dots(draw, at(280, 198), 200.0f * u * WIDER, u, CHALK);
    board(draw, at(290, 214), at(470, 262), u);
    text(draw, at(304, 230), u, "A small board", PLAIN);
}
} // namespace ror15::slate
