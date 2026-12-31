#include "ror15/launcher.h"
#include "ror15/ui/crayon.h"

#include <SDL3/SDL_stdinc.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <unordered_map>

namespace ror15::crayon
{
namespace
{

ImFont *s_hand;
bool    s_trembles = true, s_paper;
struct Spot
{
    ImVec2 a, b;
    int    frame;
};
std::unordered_map<std::string, Spot> s_spots;
std::vector<Seen> s_seen, s_seeing;            /* the last picture, and this one */
int               s_seeingAt = -1, s_nudge;
std::string       s_nudged;

/* Drawings are made three times and shown in turn, like in an old cartoon. */
int beat()
{
    return s_trembles ? (int)(ImGui::GetTime() * 2.4) % 3 : 0;
}

ImVec2 mix(ImVec2 a, ImVec2 b, float t)
{
    return ImVec2(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t);
}

int seedOf(const char *text)
{
    return (int)(ImHashStr(text) % 9973);
}

/* A drawing of a few strokes, given on a 100 high sheet: points of one stroke, joined softly. */
void stroke(ImDrawList *draw, ImVec2 at, float scale, const std::vector<ImVec2> &p, ImU32 color, float width, int seed)
{
    ImVector<ImVec2> q;
    const auto       point = [&](int i) {
        const ImVec2 &v = p[std::clamp(i, 0, (int)p.size() - 1)];
        return ImVec2(at.x + (v.x + wobble(seed, i * 2) * 0.9f) * scale, at.y + (v.y + wobble(seed, i * 2 + 1) * 0.9f) * scale);
    };
    for (int i = 0; i + 1 < (int)p.size(); i++)
    {
        const ImVec2 a = point(i - 1), b = point(i), c = point(i + 1), d = point(i + 2);
        for (int k = 0; k < 5; k++)
        {
            const float t = (float)k / 5.0f, t2 = t * t, t3 = t2 * t;
            const auto  soft = [&](float w, float x, float y, float z) {
                return 0.5f * (2.0f * x + (y - w) * t + (2.0f * w - 5.0f * x + 4.0f * y - z) * t2 + (3.0f * x - w - 3.0f * y + z) * t3);
            };
            q.push_back(ImVec2(soft(a.x, b.x, c.x, d.x), soft(a.y, b.y, c.y, d.y)));
        }
    }
    q.push_back(point((int)p.size() - 1));
    draw->AddPolyline(q.Data, q.Size, color, 0, width);
}

/* The cloudy picture behind everything: dusty red and olive, made here once. */
ImTextureData *clouds()
{
    static ImTextureData *s_picture;
    if (s_picture != nullptr)
        return s_picture;
    constexpr int W = 480, H = 270;
    const auto    noise = [](float x, float y, int seed) {
        const int   ix = (int)std::floor(x), iy = (int)std::floor(y);
        const float fx = x - (float)ix, fy = y - (float)iy, sx = fx * fx * (3.0f - 2.0f * fx), sy = fy * fy * (3.0f - 2.0f * fy);
        const auto  at = [&](int cx, int cy) { return wobble(seed + cy * 57, cx + 211); };
        const float top = at(ix, iy) + (at(ix + 1, iy) - at(ix, iy)) * sx, low = at(ix, iy + 1) + (at(ix + 1, iy + 1) - at(ix, iy + 1)) * sx;
        return top + (low - top) * sy;
    };
    s_picture = IM_NEW(ImTextureData)();
    s_picture->Create(ImTextureFormat_RGBA32, W, H);
    auto *out = static_cast<unsigned char *>(s_picture->GetPixels());
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
        {
            const float u = (float)x / W, v = (float)y / H;
            float       n = 0.0f, size = 0.5f;
            for (int o = 0; o < 5; o++, size *= 0.5f)
                n += noise(u * (float)(4 << o) * 1.6f, v * (float)(4 << o), 31 + o * 401) * size;
            const float cloud = std::clamp(n * 0.9f + 0.32f, 0.0f, 1.0f);
            const auto  blob = [&](float cx, float cy, float rx, float ry) {
                return std::max(0.0f, 1.0f - std::hypot((u - cx) / rx, (v - cy) / ry));
            };
            const float olive = blob(0.17f, 0.2f, 0.45f, 0.75f) * 0.75f, red = blob(0.7f, 0.12f, 0.5f, 0.8f) * 0.8f, low = blob(0.5f, 1.1f, 0.9f, 0.6f) * 0.6f;
            const float base[3] = { 25.0f + olive * 38.0f + red * 72.0f + low * 80.0f, 18.0f + olive * 44.0f + red * 18.0f + low * 38.0f,
                                    16.0f + olive * 14.0f + red * 18.0f + low * 36.0f };
            const float grain = 1.0f + wobble(x * 7 + 3, y * 13 + 5) * 0.05f;
            for (int c = 0; c < 3; c++)
                out[(y * W + x) * 4 + c] = (unsigned char)std::clamp((base[c] * (0.72f + cloud * 0.55f) + cloud * cloud * (c == 0 ? 58.0f : c == 1 ? 44.0f : 38.0f)) * grain,
                                                                     0.0f, 255.0f);
            out[(y * W + x) * 4 + 3] = 255;
        }
    s_picture->SetStatus(ImTextureStatus_WantCreate);
    ImGui::RegisterUserTexture(s_picture);
    return s_picture;
}

/* Words with the end cut off when they don't fit. */
void fitted(ImDrawList *draw, ImVec2 at, float right, const std::string &text, ImU32 color)
{
    ImGui::PushStyleColor(ImGuiCol_Text, color);
    ImGui::RenderTextEllipsis(draw, at, ImVec2(right, at.y + ImGui::GetFontSize() * 1.4f), right, text.c_str(), text.c_str() + text.size(), nullptr);
    ImGui::PopStyleColor();
}

} // namespace

bool &trembles()
{
    return s_trembles;
}

float wobble(int seed, int i)
{
    unsigned n = (unsigned)seed * 374761393u + (unsigned)i * 668265263u;
    n = (n ^ (n >> 13)) * 1274126177u;
    return (float)((n ^ (n >> 16)) & 0xffff) / 32767.5f - 1.0f;
}

ImU32 faded(ImU32 color, float alpha)
{
    const float a = (float)((color >> IM_COL32_A_SHIFT) & 0xff) * alpha * ImGui::GetStyle().Alpha;
    return (color & ~IM_COL32_A_MASK) | ((ImU32)a << IM_COL32_A_SHIFT);
}

void setup(const std::string &project)
{
    ImGuiIO &io = ImGui::GetIO();
    const auto font = [&](const char *file, float size) -> ImFont * {
        const std::string path = project + "/ui/fonts/" + file;
        std::error_code   ec;
        return std::filesystem::is_regular_file(path, ec) ? io.Fonts->AddFontFromFileTTF(path.c_str(), size) : nullptr;
    };
    ImFont *words = font("NotoSans-Regular.ttf", 15.0f);
    s_hand = font("PatrickHand-Regular.ttf", 20.0f);
    if (words != nullptr)
        io.FontDefault = words;

    ImGuiStyle &s = ImGui::GetStyle();
    const auto  set = [&](ImGuiCol which, ImU32 color, float alpha = 1.0f) {
        s.Colors[which] = ImGui::ColorConvertU32ToFloat4(color);
        s.Colors[which].w *= alpha;
    };
    constexpr ImU32 NIGHT = IM_COL32(12, 8, 7, 255), PAPER = IM_COL32(33, 26, 23, 255);
    set(ImGuiCol_Text, CHALK);
    set(ImGuiCol_TextDisabled, SOFT);
    set(ImGuiCol_WindowBg, PANEL);
    set(ImGuiCol_ChildBg, NIGHT, 0.0f);
    set(ImGuiCol_PopupBg, PAPER, 0.98f);
    set(ImGuiCol_Border, LINE, 0.55f);
    set(ImGuiCol_FrameBg, NIGHT, 0.6f);
    set(ImGuiCol_FrameBgHovered, RAISED);
    set(ImGuiCol_FrameBgActive, RAISED);
    set(ImGuiCol_TitleBg, PAPER);
    set(ImGuiCol_TitleBgActive, PAPER);
    set(ImGuiCol_TitleBgCollapsed, PAPER);
    set(ImGuiCol_MenuBarBg, PAPER);
    set(ImGuiCol_ScrollbarBg, NIGHT, 0.0f);
    set(ImGuiCol_ScrollbarGrab, LINE, 0.4f);
    set(ImGuiCol_ScrollbarGrabHovered, LINE, 0.7f);
    set(ImGuiCol_ScrollbarGrabActive, RED);
    set(ImGuiCol_CheckMark, RED);
    set(ImGuiCol_SliderGrab, RED);
    set(ImGuiCol_SliderGrabActive, CHALK);
    set(ImGuiCol_Button, RAISED);
    set(ImGuiCol_ButtonHovered, CHOSEN);
    set(ImGuiCol_ButtonActive, RED);
    set(ImGuiCol_Header, RAISED);
    set(ImGuiCol_HeaderHovered, CHOSEN, 0.8f);
    set(ImGuiCol_HeaderActive, CHOSEN);
    set(ImGuiCol_Separator, LINE, 0.4f);
    set(ImGuiCol_SeparatorHovered, RED);
    set(ImGuiCol_SeparatorActive, RED);
    set(ImGuiCol_ResizeGrip, LINE, 0.2f);
    set(ImGuiCol_ResizeGripHovered, RED);
    set(ImGuiCol_ResizeGripActive, RED);
    set(ImGuiCol_InputTextCursor, CHALK);
    set(ImGuiCol_Tab, PAPER, 0.0f);
    set(ImGuiCol_TabHovered, CHOSEN);
    set(ImGuiCol_TabSelected, PAPER, 0.0f);
    set(ImGuiCol_TabSelectedOverline, RED, 0.0f);
    set(ImGuiCol_TabDimmed, PAPER, 0.0f);
    set(ImGuiCol_TabDimmedSelected, PAPER, 0.0f);
    set(ImGuiCol_TabDimmedSelectedOverline, RED, 0.0f);
    set(ImGuiCol_DockingPreview, RED, 0.5f);
    set(ImGuiCol_DockingEmptyBg, NIGHT, 0.0f);
    set(ImGuiCol_TableHeaderBg, PAPER);
    set(ImGuiCol_TableBorderStrong, LINE, 0.5f);
    set(ImGuiCol_TableBorderLight, LINE, 0.3f);
    set(ImGuiCol_TextLink, YELLOW);
    set(ImGuiCol_TextSelectedBg, CHOSEN);
    set(ImGuiCol_TreeLines, LINE, 0.4f);
    set(ImGuiCol_DragDropTarget, YELLOW);
    set(ImGuiCol_UnsavedMarker, YELLOW);
    set(ImGuiCol_NavCursor, YELLOW);
    set(ImGuiCol_ModalWindowDimBg, NIGHT, 0.6f);
    s.WindowPadding = ImVec2(13.0f, 11.0f);
    s.FramePadding = ImVec2(9.0f, 5.0f);
    s.ItemSpacing = ImVec2(8.0f, 7.0f);
    s.FrameBorderSize = 0.0f;
    s.WindowBorderSize = 0.0f;
    s.PopupBorderSize = 1.0f;
    s.TabBorderSize = 0.0f;
    s.TabBarBorderSize = 0.0f;
    s.TabRounding = 0.0f;
    s.ScrollbarSize = 11.0f;
    s.ScrollbarRounding = 4.0f;
    s.DockingSeparatorSize = 12.0f;
    s.TabCloseButtonMinWidthSelected = 0.0f;        /* its cross only while the mouse is on it */
}

void pushHand(float size)
{
    ImGui::PushFont(s_hand != nullptr ? s_hand : ImGui::GetFont(), s_hand != nullptr ? size : size * 0.8f);
}

void popHand()
{
    ImGui::PopFont();
}

void line(ImDrawList *draw, ImVec2 a, ImVec2 b, ImU32 color, float width, int seed)
{
    const float      length = std::hypot(b.x - a.x, b.y - a.y);
    const int        n = std::clamp((int)(length / 13.0f), 2, 90);
    ImVector<ImVec2> p;
    for (int i = 0; i <= n; i++)
    {
        ImVec2 q = mix(a, b, (float)i / (float)n);
        q.x += wobble(seed, i * 2) * 1.35f;
        q.y += wobble(seed, i * 2 + 1) * 1.35f;
        p.push_back(q);
    }
    draw->AddPolyline(p.Data, p.Size, color, 0, width);
}

void frame(ImDrawList *draw, ImVec2 a, ImVec2 b, ImU32 color, float width, int seed)
{
    for (int k = 0; k < 2; k++)
    {
        const ImU32 c = faded(color, k == 0 ? 1.0f : 0.5f);
        const float in = (float)k * 2.0f, w = width - (float)k * 0.4f;
        const int   s = seed + k * 131;
        line(draw, ImVec2(a.x - 1.0f, a.y + in), ImVec2(b.x + 1.5f, a.y + in), c, w, s);
        line(draw, ImVec2(b.x - in, a.y - 1.0f), ImVec2(b.x - in, b.y + 1.0f), c, w, s + 17);
        line(draw, ImVec2(b.x + 1.0f, b.y - in), ImVec2(a.x - 1.5f, b.y - in), c, w, s + 29);
        line(draw, ImVec2(a.x + in, b.y + 1.0f), ImVec2(a.x + in, a.y - 1.0f), c, w, s + 43);
    }
}

void edge(ImDrawList *draw, ImVec2 a, ImVec2 b, ImU32 color)
{
    draw->AddRect(a, b, color, 2.0f, 0, 1.0f);
}

void dust(ImDrawList *draw, ImVec2 a, ImVec2 b, ImVec2 whole_a, ImVec2 whole_b)
{
    if (b.x <= a.x || b.y <= a.y)
        return;
    const ImVec2 size(whole_b.x - whole_a.x, whole_b.y - whole_a.y);
    draw->AddImage(clouds()->GetTexRef(), a, b, ImVec2((a.x - whole_a.x) / size.x, (a.y - whole_a.y) / size.y),
                   ImVec2((b.x - whole_a.x) / size.x, (b.y - whole_a.y) / size.y));
}

void sheet(ImDrawList *draw, ImVec2 a, ImVec2 b, ImVec2 whole_a, ImVec2 whole_b)
{
    if (b.x <= a.x || b.y <= a.y)
        return;
    const ImVec2 size(whole_b.x - whole_a.x, whole_b.y - whole_a.y);
    draw->AddRectFilled(a, b, PAPER);
    draw->AddImage(clouds()->GetTexRef(), a, b, ImVec2((a.x - whole_a.x) / size.x, (a.y - whole_a.y) / size.y),
                   ImVec2((b.x - whole_a.x) / size.x, (b.y - whole_a.y) / size.y), IM_COL32(255, 255, 255, 30));
}

void onPaper(bool on)
{
    static const std::pair<ImGuiCol, ImU32> INKS[] = {
        { ImGuiCol_Text, INK }, { ImGuiCol_TextDisabled, FADED }, { ImGuiCol_FrameBg, IM_COL32(255, 250, 235, 110) }, { ImGuiCol_FrameBgHovered, IM_COL32(255, 250, 235, 170) },
        { ImGuiCol_FrameBgActive, IM_COL32(255, 250, 235, 210) }, { ImGuiCol_PopupBg, PAPER }, { ImGuiCol_Header, IM_COL32(162, 53, 64, 60) },
        { ImGuiCol_HeaderHovered, IM_COL32(162, 53, 64, 40) }, { ImGuiCol_HeaderActive, IM_COL32(162, 53, 64, 90) }, { ImGuiCol_Button, IM_COL32(255, 250, 235, 110) },
        { ImGuiCol_ButtonHovered, IM_COL32(255, 250, 235, 190) }, { ImGuiCol_ButtonActive, IM_COL32(162, 53, 64, 90) }, { ImGuiCol_ScrollbarGrab, IM_COL32(93, 85, 68, 120) },
        { ImGuiCol_ScrollbarBg, 0 }, { ImGuiCol_SliderGrab, ROSE }, { ImGuiCol_SliderGrabActive, CHOSEN }, { ImGuiCol_Border, IM_COL32(93, 85, 68, 150) },
        { ImGuiCol_Separator, IM_COL32(93, 85, 68, 110) }, { ImGuiCol_InputTextCursor, INK }, { ImGuiCol_TextSelectedBg, IM_COL32(162, 53, 64, 90) } };
    if (on && !s_paper)
        for (const auto &[what, color] : INKS)
            ImGui::PushStyleColor(what, color);
    if (!on && s_paper)
        ImGui::PopStyleColor((int)std::size(INKS));
    s_paper = on;
}

void doodle(ImDrawList *draw, ImVec2 at, float scale, ImU32 ink)
{
    std::vector<ImVec2> rose;
    for (int i = 0; i <= 20; i++)
    {
        const float t = (float)i / 20.0f, r = 2.0f + 17.0f * t;
        rose.push_back(ImVec2(46.0f + std::cos(t * 15.0f) * r, 30.0f + std::sin(t * 15.0f) * r));
    }
    const float w = std::max(1.5f, 2.2f * scale);
    const auto  draws = [&](std::vector<ImVec2> p, ImU32 c) { stroke(draw, at, scale, p, c, w, 40 + (int)p[0].x); };
    draws(rose, ROSE);
    draws({ { 48, 50 }, { 51, 66 }, { 47, 84 } }, LEAF);
    draws({ { 50, 72 }, { 58, 62 }, { 69, 64 }, { 61, 72 }, { 50, 73 } }, LEAF);
    draws({ { 84, 82 }, { 85, 68 }, { 94, 60 }, { 114, 59 }, { 121, 50 }, { 129, 50 }, { 136, 57 }, { 132, 61 }, { 124, 62 }, { 121, 71 }, { 122, 83 } }, ink);
    draws({ { 115, 83 }, { 112, 73 }, { 97, 73 }, { 95, 83 } }, ink);
    draws({ { 85, 68 }, { 78, 63 }, { 77, 55 } }, ink);
    draws({ { 8, 87 }, { 50, 83 }, { 100, 85 }, { 145, 84 } }, ink);
    draw->AddCircleFilled(ImVec2(at.x + 128.0f * scale, at.y + 55.0f * scale), 1.4f * scale, ink);
}

void rose(ImDrawList *draw, ImVec2 at, float height)
{
    const float  s = height / 100.0f, w = std::max(1.2f, height * 0.024f);
    const int    seed = 1300 + beat() * 41;
    const ImVec2 heart(42.0f, 31.0f);
    const auto   draws = [&](const std::vector<ImVec2> &p, ImU32 c, float width, int more) { stroke(draw, at, s, p, c, w * width, seed + more); };
    const auto   round = [&](float angle, float r) { return ImVec2(heart.x + std::cos(angle) * r, heart.y + std::sin(angle) * r * 0.94f); };
    /* the stem with two thorns, and a leaf on each side with its vein */
    draws({ { 42, 58 }, { 45, 70 }, { 41, 85 }, { 44, 99 } }, tone(GREEN), 1.2f, 1);
    draws({ { 44, 65 }, { 50, 61 } }, tone(GREEN), 0.9f, 2);
    draws({ { 41, 87 }, { 35, 84 } }, tone(GREEN), 0.9f, 3);
    draws({ { 43, 80 }, { 31, 66 }, { 12, 66 }, { 22, 79 }, { 42, 81 } }, tone(GREEN), 1.0f, 4);
    draws({ { 42, 80 }, { 29, 73 }, { 18, 69 } }, tone(GREEN), 0.6f, 5);
    draws({ { 43, 91 }, { 53, 77 }, { 73, 75 }, { 64, 88 }, { 44, 92 } }, tone(GREEN), 1.0f, 6);
    draws({ { 44, 91 }, { 57, 83 }, { 67, 78 } }, tone(GREEN), 0.6f, 7);
    /* five petals that overlap, and the bud rolled up in the middle */
    draw->AddCircleFilled(ImVec2(at.x + heart.x * s, at.y + heart.y * s), 23.0f * s, faded(ROSE, 0.42f), 28);
    for (int i = 0; i < 5; i++)
    {
        const float a = (float)i * 1.2566f - 1.5708f;
        draws({ round(a - 0.62f, 15), round(a - 0.55f, 25), round(a - 0.12f, 30), round(a + 0.42f, 28), round(a + 0.78f, 20), round(a + 0.74f, 13) }, tone(RED), 1.0f, 10 + i);
    }
    std::vector<ImVec2> bud;
    for (int i = 0; i <= 18; i++)
        bud.push_back(round((float)i / 18.0f * 12.5f, 1.5f + 13.0f * (float)i / 18.0f));
    draws(bud, tone(RED), 1.0f, 20);
}

void hill(ImDrawList *draw, ImVec2 a, ImVec2 b, bool figures)
{
    const float wide = b.x - a.x, high = b.y - a.y, u = high / 74.0f;
    const auto  ground = [&](float x) {
        const float t = (x - a.x) / wide;
        return a.y + (45.0f - std::sin(t * 7.2f + 0.4f) * 6.0f - std::sin(t * 2.6f) * 5.0f) * u;
    };
    constexpr ImU32 PAPER = IM_COL32(138, 111, 104, 255), EARTH = IM_COL32(91, 58, 56, 255), EDGE = IM_COL32(165, 132, 123, 190);
    const auto      cut = [&](float x, float up, std::vector<ImVec2> p) {      /* a figure cut out of paper, standing at x */
        if (!figures)
            return;
        const float y = up > 0.0f ? a.y + up * u : ground(a.x + x * wide) + 3.0f * u;
        for (ImVec2 &v : p)
            v = ImVec2(a.x + x * wide + v.x * u, y - v.y * u);
        draw->AddConcavePolyFilled(p.data(), (int)p.size(), PAPER);
    };
    for (const auto &[x, size] : { std::pair(0.27f, 1.0f), std::pair(0.281f, 1.35f), std::pair(0.77f, 1.05f), std::pair(0.779f, 0.7f) })
        cut(x, 0.0f, { { -9 * size, 0 }, { 0, 28 * size }, { 9 * size, 0 } });
    cut(0.405f, 0.0f, { { -13, 0 }, { -13, 15 }, { 0, 27 }, { 13, 16 }, { 13, 0 } });
    cut(0.418f, 0.0f, { { -4, 0 }, { -3, 22 }, { 4, 23 }, { 4, 0 } });
    int child = 0;
    for (const float x : { 0.441f, 0.453f, 0.465f, 0.477f })
    {
        const float tall = 16.0f + (float)(child++ * 5 % 7);
        cut(x, 0.0f, { { -7, 0 }, { -3, tall - 3 }, { 3, tall - 3 }, { 7, 0 } });
        if (figures)
            draw->AddCircleFilled(ImVec2(a.x + x * wide, ground(a.x + x * wide) + (2.0f - tall) * u), 4.3f * u, PAPER, 12);
    }
    cut(0.51f, 0.0f, { { -15, 0 }, { -14, 9 }, { -19, 15 }, { -17, 16 }, { -11, 12 }, { 6, 12 }, { 9, 17 }, { 12, 21 }, { 14, 17 }, { 20, 15 }, { 19, 12 }, { 13, 11 }, { 12, 0 },
                       { 9, 0 }, { 8, 6 }, { -8, 6 }, { -11, 0 } });
    cut(0.655f, 30.0f, { { -42, 9 }, { -30, 15 }, { -8, 18 }, { 14, 15 }, { 28, 11 }, { 40, 19 }, { 38, 9 }, { 40, 0 }, { 28, 6 }, { 8, 2 }, { 5, -5 }, { -13, -5 }, { -16, 1 }, { -31, 4 } });

    ImVector<ImVec2>      edge;
    constexpr int         N = 64;
    const ImDrawListFlags flags = draw->Flags;
    draw->Flags &= ~ImDrawListFlags_AntiAliasedFill;        /* no seams between the pieces */
    for (int i = 0; i <= N; i++)
    {
        const float x = a.x + wide * (float)i / N;
        edge.push_back(ImVec2(x, ground(x)));
        if (i > 0)
            draw->AddQuadFilled(edge[i - 1], edge[i], ImVec2(edge[i].x, b.y), ImVec2(edge[i - 1].x, b.y), EARTH);
    }
    draw->Flags = flags;
    draw->AddPolyline(edge.Data, edge.Size, EDGE, 0, 1.6f);
}

void name(ImDrawList *draw, ImVec2 at, float height)
{
    const float s = height / 100.0f, w = std::max(1.3f, height * 0.036f);
    const int   seed = 900 + beat() * 37;
    const auto  draws = [&](std::vector<ImVec2> p, ImU32 c = CHALK, float width = 1.0f) { stroke(draw, at, s, p, c, w * width, seed + (int)p[0].x * 3); };
    /* an R with rungs and sprouts */
    draws({ { 14, 96 }, { 12, 58 }, { 12, 20 } });
    draws({ { 27, 96 }, { 25, 58 }, { 25, 20 } });
    for (int i = 0; i < 5; i++)
        draws({ { 13, 30.0f + (float)i * 13.0f }, { 26, 32.0f + (float)i * 13.0f } });
    draws({ { 8, 20 }, { 38, 14 }, { 54, 28 }, { 46, 46 }, { 26, 52 } });
    draws({ { 26, 52 }, { 42, 66 }, { 52, 86 }, { 62, 96 }, { 68, 90 } });
    for (const float x : { 12.0f, 25.0f, 40.0f })
        draws({ { x, 14 }, { x + 2, 3 } });
    /* the rose */
    std::vector<ImVec2> rose;
    for (int i = 0; i <= 20; i++)
    {
        const float t = (float)i / 20.0f, r = 3.0f + 24.0f * t;
        rose.push_back(ImVec2(104.0f + std::cos(t * 15.0f) * r, 54.0f + std::sin(t * 15.0f) * r * 1.08f));
    }
    draws(rose, RED, 1.25f);
    draws({ { 104, 82 }, { 107, 92 }, { 102, 100 } }, GREEN, 1.25f);
    draws({ { 105, 94 }, { 114, 86 }, { 124, 88 }, { 114, 95 }, { 105, 94 } }, GREEN, 1.1f);
    /* an R with crosses and nails */
    draws({ { 146, 97 }, { 146, 58 }, { 145, 22 } });
    draws({ { 160, 97 }, { 160, 58 }, { 159, 22 } });
    for (int i = 0; i < 3; i++)
    {
        const float y = 32.0f + (float)i * 21.0f;
        draws({ { 146, y }, { 159, y + 11 } });
        draws({ { 159, y }, { 146, y + 11 } });
    }
    draws({ { 140, 22 }, { 172, 15 }, { 189, 30 }, { 180, 47 }, { 160, 54 } });
    draws({ { 160, 54 }, { 178, 68 }, { 188, 90 }, { 198, 97 }, { 205, 90 } });
    for (const float x : { 146.0f, 160.0f, 176.0f })
    {
        draws({ { x, 16 }, { x + 1, 3 } });
        draws({ { x - 5, 3 }, { x + 6, 2 } });
    }
}

void mark(ImDrawList *draw, ImVec2 at, float size, Mark what, ImU32 color)
{
    const float s = size / 100.0f, w = std::max(1.6f, size * 0.12f);
    switch (what)
    {
    case GOOD:
        stroke(draw, at, s, { { 8, 56 }, { 34, 86 }, { 58, 44 }, { 92, 14 } }, faded(color != 0 ? color : tone(GREEN), 1), w, 5);
        break;
    case BROKEN:
        stroke(draw, at, s, { { 16, 16 }, { 50, 46 }, { 84, 88 } }, faded(RED, 1), w, 7);
        stroke(draw, at, s, { { 84, 12 }, { 48, 48 }, { 16, 88 } }, faded(RED, 1), w, 8);
        break;
    case LOOK:
        stroke(draw, at, s, { { 6, 54 }, { 28, 28 }, { 52, 20 }, { 76, 30 }, { 95, 52 }, { 74, 74 }, { 50, 82 }, { 26, 74 }, { 6, 54 } }, faded(s_paper ? OCHRE : YELLOW, 1), w * 0.85f, 9);
        draw->AddCircleFilled(ImVec2(at.x + 50 * s, at.y + 51 * s), 13 * s, faded(s_paper ? OCHRE : YELLOW, 1), 12);
        break;
    case OPEN:
        stroke(draw, at, s, { { 50, 16 }, { 80, 26 }, { 86, 54 }, { 66, 84 }, { 32, 82 }, { 14, 52 }, { 28, 22 }, { 54, 15 } }, faded(tone(SOFT), 1), w * 0.8f, 12);
        break;
    case NO_MARK:
        break;
    }
}

void icon(ImDrawList *draw, ImVec2 at, float size, Icon what, ImU32 color)
{
    const float s = size / 100.0f, w = std::max(1.5f, size * 0.065f);
    const int   seed = (int)what * 31 + beat() * 7;
    switch (what)
    {
    case ALBUM:                                 /* a photo of a hill with a sun */
        stroke(draw, at, s, { { 8, 18 }, { 92, 14 }, { 94, 82 }, { 6, 86 }, { 8, 18 } }, color, w, seed);
        stroke(draw, at, s, { { 12, 74 }, { 36, 44 }, { 52, 62 }, { 66, 50 }, { 90, 74 } }, color, w, seed + 1);
        stroke(draw, at, s, { { 68, 34 }, { 76, 28 }, { 80, 36 }, { 72, 41 }, { 67, 34 } }, ROSE, w, seed + 2);
        break;
    case LIST:
        for (int i = 0; i < 3; i++)
        {
            const float y = 20.0f + (float)i * 30.0f;
            stroke(draw, at, s, { { 6, y }, { 16, y + 11 }, { 32, y - 10 } }, i < 2 ? ROSE : color, w, seed + i);
            stroke(draw, at, s, { { 44, y }, { 94, y - 2 } }, color, w, seed + 3 + i);
        }
        break;
    case HEART:
        stroke(draw, at, s, { { 50, 88 }, { 14, 52 }, { 10, 28 }, { 28, 14 }, { 50, 32 }, { 72, 14 }, { 90, 28 }, { 86, 52 }, { 50, 88 } }, ROSE, w, seed);
        break;
    case EYE:
        stroke(draw, at, s, { { 4, 52 }, { 26, 28 }, { 50, 20 }, { 76, 28 }, { 96, 52 }, { 74, 74 }, { 50, 80 }, { 26, 74 }, { 4, 52 } }, color, w, seed);
        draw->AddCircleFilled(ImVec2(at.x + 50 * s, at.y + 50 * s), 14 * s, ROSE, 14);
        break;
    case DOORWAY:                               /* it stands open */
        stroke(draw, at, s, { { 24, 92 }, { 24, 8 }, { 82, 6 }, { 82, 92 } }, color, w, seed);
        stroke(draw, at, s, { { 24, 8 }, { 56, 22 }, { 56, 100 }, { 24, 92 } }, color, w, seed + 1);
        stroke(draw, at, s, { { 10, 93 }, { 94, 92 } }, color, w, seed + 2);
        draw->AddCircleFilled(ImVec2(at.x + 49 * s, at.y + 60 * s), 5 * s, faded(ROSE, (float)(color >> 24) / 255.0f), 8);
        break;
    case HAND:
        stroke(draw, at, s, { { 32, 94 }, { 28, 66 }, { 8, 48 }, { 14, 40 }, { 34, 50 }, { 30, 16 }, { 39, 13 }, { 45, 42 }, { 47, 6 }, { 56, 6 }, { 58, 42 }, { 66, 12 }, { 74, 15 },
                               { 70, 47 }, { 82, 30 }, { 89, 35 }, { 77, 70 }, { 72, 94 } }, color, w, seed);
        break;
    case MAP:                                   /* a dotted way to a cross */
        for (int i = 0; i < 5; i++)
        {
            const float t = (float)i / 5.0f, x = 10.0f + t * 58.0f, y = 84.0f - t * 46.0f + (i % 2 == 0 ? 6.0f : -6.0f);
            stroke(draw, at, s, { { x, y }, { x + 9.0f, y - 7.0f } }, color, w * 1.2f, seed + i);
        }
        stroke(draw, at, s, { { 68, 10 }, { 92, 36 } }, faded(ROSE, (float)(color >> 24) / 255.0f), w * 1.3f, seed + 8);
        stroke(draw, at, s, { { 92, 9 }, { 69, 37 } }, faded(ROSE, (float)(color >> 24) / 255.0f), w * 1.3f, seed + 9);
        break;
    case SCREEN:                                /* an old television */
        stroke(draw, at, s, { { 8, 34 }, { 92, 32 }, { 93, 88 }, { 7, 90 }, { 8, 34 } }, color, w, seed);
        stroke(draw, at, s, { { 28, 6 }, { 48, 32 }, { 72, 4 } }, color, w, seed + 1);
        stroke(draw, at, s, { { 42, 48 }, { 62, 61 }, { 42, 75 }, { 42, 48 } }, faded(ROSE, (float)(color >> 24) / 255.0f), w, seed + 2);
        break;
    case GLASS:                                 /* a magnifying glass */
        stroke(draw, at, s, { { 40, 8 }, { 62, 16 }, { 70, 38 }, { 60, 60 }, { 38, 68 }, { 16, 58 }, { 8, 36 }, { 18, 15 }, { 42, 8 } }, color, w, seed);
        stroke(draw, at, s, { { 62, 62 }, { 92, 94 } }, faded(ROSE, (float)(color >> 24) / 255.0f), w * 1.7f, seed + 1);
        break;
    case KNIFE:
        stroke(draw, at, s, { { 8, 92 }, { 30, 70 }, { 40, 80 }, { 18, 100 }, { 8, 92 } }, faded(ROSE, (float)(color >> 24) / 255.0f), w, seed);
        stroke(draw, at, s, { { 24, 62 }, { 46, 86 } }, color, w, seed + 1);
        stroke(draw, at, s, { { 32, 68 }, { 80, 14 }, { 94, 4 }, { 88, 26 }, { 42, 78 } }, color, w, seed + 2);
        break;
    case PENCIL:
        stroke(draw, at, s, { { 74, 6 }, { 94, 24 }, { 34, 86 }, { 8, 94 }, { 15, 66 }, { 74, 6 } }, color, w, seed);
        stroke(draw, at, s, { { 15, 66 }, { 34, 86 } }, color, w, seed + 1);
        stroke(draw, at, s, { { 62, 18 }, { 82, 36 } }, faded(ROSE, (float)(color >> 24) / 255.0f), w, seed + 2);
        break;
    case COAT:                                  /* on its hook, one pocket */
        stroke(draw, at, s, { { 42, 14 }, { 44, 5 }, { 54, 4 }, { 56, 12 }, { 50, 20 } }, ROSE, w, seed);
        stroke(draw, at, s, { { 50, 20 }, { 28, 28 }, { 8, 62 }, { 20, 70 }, { 32, 50 }, { 28, 94 }, { 74, 95 }, { 68, 50 }, { 80, 70 }, { 92, 62 }, { 72, 28 }, { 50, 20 } }, color, w, seed + 1);
        stroke(draw, at, s, { { 50, 20 }, { 51, 94 } }, color, w * 0.8f, seed + 2);
        stroke(draw, at, s, { { 57, 64 }, { 58, 78 }, { 68, 77 }, { 67, 63 } }, color, w * 0.8f, seed + 3);
        break;
    case DOWN:                                  /* a child that makes itself small, its arms round its knees */
        stroke(draw, at, s, { { 40, 30 }, { 32, 20 }, { 38, 8 }, { 52, 6 }, { 60, 17 }, { 54, 29 }, { 42, 31 } }, color, w, seed);
        stroke(draw, at, s, { { 38, 34 }, { 24, 54 }, { 22, 86 }, { 34, 94 }, { 78, 94 } }, color, w, seed + 1);
        stroke(draw, at, s, { { 40, 90 }, { 66, 48 }, { 72, 92 } }, color, w, seed + 2);
        stroke(draw, at, s, { { 36, 46 }, { 54, 64 }, { 70, 60 } }, ROSE, w, seed + 3);
        break;
    case CHAIR:
        stroke(draw, at, s, { { 24, 4 }, { 26, 52 }, { 22, 96 } }, color, w, seed);
        stroke(draw, at, s, { { 26, 54 }, { 74, 50 }, { 78, 94 } }, color, w, seed + 1);
        stroke(draw, at, s, { { 24, 6 }, { 58, 4 }, { 60, 48 } }, color, w, seed + 2);
        stroke(draw, at, s, { { 25, 20 }, { 58, 18 } }, faded(ROSE, (float)(color >> 24) / 255.0f), w, seed + 3);
        stroke(draw, at, s, { { 25, 34 }, { 59, 32 } }, faded(ROSE, (float)(color >> 24) / 255.0f), w, seed + 4);
        break;
    case BURST:
        stroke(draw, at, s, { { 50, 4 }, { 60, 34 }, { 92, 26 }, { 70, 50 }, { 92, 80 }, { 58, 68 }, { 44, 96 }, { 38, 64 }, { 6, 66 }, { 32, 46 }, { 12, 16 }, { 42, 32 }, { 50, 4 } },
               faded(ROSE, (float)(color >> 24) / 255.0f), w * 1.2f, seed);
        break;
    case PIN:
        stroke(draw, at, s, { { 50, 96 }, { 50, 52 } }, INK, w, seed);
        draw->AddCircleFilled(ImVec2(at.x + 50 * s, at.y + 36 * s), 24 * s, ROSE, 14);
        draw->AddCircleFilled(ImVec2(at.x + 42 * s, at.y + 28 * s), 7 * s, IM_COL32(235, 170, 170, 255), 8);
        break;
    }
}

/* A photo glued into an album, a little askew; without one a child's cross. Its corners come back for what is written on it. */
void photo(ImDrawList *draw, ImVec2 a, ImVec2 b, ImTextureData *what, int seed, bool hot)
{
    const float  turn = wobble(seed, 3) * 0.022f + (hot ? 0.012f : 0.0f), c = std::cos(turn), n = std::sin(turn);
    const ImVec2 middle((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
    const auto   at = [&](float x, float y) {
        const float dx = x - middle.x, dy = y - middle.y;
        return ImVec2(middle.x + dx * c - dy * n, middle.y + dx * n + dy * c);
    };
    const float rim = 4.0f;
    draw->AddQuadFilled(at(a.x + 2.0f, a.y + 4.0f), at(b.x + 3.0f, a.y + 4.0f), at(b.x + 3.0f, b.y + 4.0f), at(a.x + 2.0f, b.y + 4.0f), IM_COL32(60, 45, 25, 70));
    draw->AddQuadFilled(at(a.x, a.y), at(b.x, a.y), at(b.x, b.y), at(a.x, b.y), hot ? IM_COL32(255, 250, 238, 255) : IM_COL32(240, 231, 210, 255));
    const ImVec2 p[] = { at(a.x + rim, a.y + rim), at(b.x - rim, a.y + rim), at(b.x - rim, b.y - rim), at(a.x + rim, b.y - rim) };
    if (what != nullptr)
    {
        const float shape = (b.x - a.x) / (b.y - a.y), own = (float)what->Width / (float)what->Height;     /* fill it, cut what stands out */
        const float u = own > shape ? 0.5f * (1.0f - shape / own) : 0.0f, v = own < shape ? 0.5f * (1.0f - own / shape) : 0.0f;
        draw->AddImageQuad(what->GetTexRef(), p[0], p[1], p[2], p[3], ImVec2(u, v), ImVec2(1.0f - u, v), ImVec2(1.0f - u, 1.0f - v), ImVec2(u, 1.0f - v));
    }
    else
    {
        draw->AddQuadFilled(p[0], p[1], p[2], p[3], IM_COL32(200, 186, 156, 255));
        line(draw, p[0], p[2], faded(FADED, 0.6f), 1.5f, seed);
        line(draw, p[1], p[3], faded(FADED, 0.6f), 1.5f, seed + 1);
    }
    for (int i = 0; i < 4; i++)                                     /* crayon round it, over the corners */
    {
        const ImVec2 q = p[i], r = p[(i + 1) % 4];
        line(draw, ImVec2(q.x - (r.x - q.x) * 0.012f, q.y - (r.y - q.y) * 0.012f), ImVec2(r.x + (r.x - q.x) * 0.012f, r.y + (r.y - q.y) * 0.012f), hot ? ROSE : INK, 1.8f,
             seed + i * 5 + (hot ? beat() * 13 : 0));
    }
}

void look4ring(const char *label, ImVec2 a, ImVec2 b)
{
    const ImGuiWindow *w = ImGui::GetCurrentWindowRead();
    if (w == nullptr || w->RootWindow == nullptr || SDL_strcmp(w->RootWindow->Name, "##drawer") != 0 || (GImGui->CurrentItemFlags & ImGuiItemFlags_Disabled) != 0)
        return;
    if (s_seeingAt != ImGui::GetFrameCount())
    {
        s_seeingAt = ImGui::GetFrameCount();
        s_seen.swap(s_seeing);
        s_seeing.clear();
    }
    s_seeing.push_back({ label, a, b, w->ClipRect.Min, w->ClipRect.Max, false });
}

std::vector<Seen> seen()
{
    return s_seeingAt == ImGui::GetFrameCount() ? s_seen : s_seeing;
}

void nudge(const std::string &label, int by)
{
    s_nudged = label;
    s_nudge = by;
}

void spotAt(const char *label, ImVec2 a, ImVec2 b)
{
    if (launcher::on())
        look4ring(label, a, b);
    static const bool s_testing = std::getenv("ROR15_HAND") != nullptr;
    if (s_testing)
        s_spots[label] = { a, b, ImGui::GetFrameCount() };
}

void spot(const char *label)
{
    spotAt(label, ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
}

bool findSpot(const std::string &label, ImVec2 *a, ImVec2 *b)
{
    const auto at = s_spots.find(label);
    if (at == s_spots.end() || at->second.frame < ImGui::GetFrameCount() - 1)
        return false;
    *a = at->second.a;
    *b = at->second.b;
    return true;
}

std::vector<std::string> spotsLike(const std::string &label)
{
    std::vector<std::string> all;
    for (const auto &[name, at] : s_spots)
        if (at.frame >= ImGui::GetFrameCount() - 1 && (name.rfind(label + "##", 0) == 0 || name == label.substr(0, label.find("##"))))
            all.push_back(name);
    return all;
}

/* On paper chalk becomes ink, and what glows on black becomes a pencil's colour. */
ImU32 tone(ImU32 c)
{
    if (!s_paper)
        return c;
    return c == CHALK ? INK : c == SOFT || c == LINE ? FADED : c == YELLOW || c == RED ? ROSE : c == GREEN ? LEAF : c;
}

void heading(const char *text)
{
    const ImVec2 at = ImGui::GetCursorScreenPos();
    ImDrawList  *draw = ImGui::GetWindowDrawList();
    pushHand(26.0f);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    popHand();
    const float y = ImGui::GetItemRectMax().y;
    line(draw, ImVec2(at.x, y), ImVec2(at.x + std::min(120.0f, ImGui::GetItemRectSize().x), y), faded(tone(RED), 0.9f), 1.8f, seedOf(text) + beat() * 19);
    ImGui::Dummy(ImVec2(1.0f, 2.0f));
}

void title(const char *text)
{
    ImGui::Dummy(ImVec2(1.0f, 2.0f));
    pushHand(20.0f);
    ImGui::PushStyleColor(ImGuiCol_Text, tone(YELLOW));
    ImGui::TextUnformatted(text);
    ImGui::PopStyleColor();
    popHand();
}

bool button(const char *label, bool chosen, float width)
{
    const char  *end = ImGui::FindRenderedTextEnd(label);
    const ImVec2 words = ImGui::CalcTextSize(label, end);
    const float  all = ImGui::GetContentRegionAvail().x;
    const ImVec2 size(std::max(8.0f, width < 0.0f ? all : width > 0.0f ? width : words.x + 22.0f), ImGui::GetFrameHeight());
    const bool   pressed = ImGui::InvisibleButton(label, size);
    const bool   hot = ImGui::IsItemHovered(), down = ImGui::IsItemActive();
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    spot(label);

    ImDrawList *draw = ImGui::GetWindowDrawList();
    const bool  dark = chosen || down || !s_paper;
    if (dark)
        draw->AddRectFilled(a, b, faded(chosen || down ? CHOSEN : hot ? IM_COL32(82, 63, 53, 235) : RAISED, 1.0f), 2.0f);
    edge(draw, a, b, faded(s_paper ? (hot ? INK : FADED) : chosen ? RED : (hot ? CHALK : LINE), s_paper || hot ? 1.0f : 0.5f));
    ImGui::PushClipRect(ImVec2(a.x + 1.0f, a.y), ImVec2(b.x - 1.0f, b.y), true);
    draw->AddText(ImVec2(a.x + std::max(2.0f, (size.x - words.x) * 0.5f), a.y + (size.y - words.y) * 0.5f), dark ? faded(CHALK, 1.0f) : faded(INK, 1.0f), label, end);
    ImGui::PopClipRect();
    return pressed;
}

bool page(const char *label, bool chosen)
{
    pushHand(25.0f);
    const ImVec2 words = ImGui::CalcTextSize(label);
    const bool   pressed = ImGui::InvisibleButton(label, ImVec2(words.x + 30.0f, words.y + 10.0f));
    const bool   hot = ImGui::IsItemHovered();
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    spot(label);
    ImDrawList *draw = ImGui::GetWindowDrawList();
    draw->AddText(ImVec2(a.x + 15.0f, a.y + 2.0f), chosen || hot ? CHALK : SOFT, label);
    if (chosen)
    {
        const int seed = seedOf(label) + beat() * 23;
        line(draw, ImVec2(a.x + 7.0f, b.y - 6.0f), ImVec2(b.x - 5.0f, b.y - 5.0f), RED, 2.4f, seed);
        line(draw, ImVec2(b.x - 9.0f, b.y - 2.0f), ImVec2(a.x + 12.0f, b.y - 2.5f), RED, 2.0f, seed + 5);
    }
    popHand();
    return pressed;
}

bool row(const char *id, Mark what, const std::string &title, const std::string &below, const std::string &right, bool chosen)
{
    const float  all = std::max(60.0f, ImGui::GetContentRegionAvail().x), left = what == NO_MARK ? 9.0f : 34.0f;
    const float  side = right.empty() ? 6.0f : ImGui::CalcTextSize(right.c_str()).x + 16.0f, wrap = std::max(40.0f, all - left - side);
    const float  small = ImGui::GetFontSize() * 0.86f;
    const ImVec2 words = ImGui::CalcTextSize(title.c_str(), title.c_str() + title.size(), false, wrap);
    const float  lines = below.empty() ? 0.0f : small * 1.35f;
    const bool   pressed = ImGui::InvisibleButton(id, ImVec2(all, words.y + lines + 13.0f));
    const bool   hot = ImGui::IsItemHovered();
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    spot(id);
    if (!ImGui::IsItemVisible())
        return pressed;
    ImDrawList *draw = ImGui::GetWindowDrawList();
    if (chosen || hot)
    {
        draw->AddRectFilled(a, b, faded(CHOSEN, s_paper ? (chosen ? 0.22f : 0.1f) : chosen ? 0.6f : 0.22f), 2.0f);
        if (chosen)
            draw->AddRectFilled(a, ImVec2(a.x + 3.0f, b.y), faded(tone(RED), 1.0f));
    }
    mark(draw, ImVec2(a.x + 8.0f, a.y + 7.0f), 18.0f, what);
    draw->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(a.x + left, a.y + 6.0f), ImGui::GetColorU32(ImGuiCol_Text), title.c_str(),
                  title.c_str() + title.size(), wrap);
    if (!below.empty())
    {
        ImGui::PushFont(nullptr, small);
        fitted(draw, ImVec2(a.x + left, a.y + 6.0f + words.y), b.x - side, below, tone(chosen ? CHALK : SOFT));
        ImGui::PopFont();
    }
    if (!right.empty())
        draw->AddText(ImVec2(b.x - side + 8.0f, a.y + 6.0f), tone(YELLOW), right.c_str());
    return pressed;
}

bool tick(const char *label, bool *on, const char *id)
{
    ImGui::PushStyleColor(ImGuiCol_CheckMark, 0);
    const float wide = ImGui::GetContentRegionAvail().x, box = ImGui::GetFrameHeight() - 6.0f;
    const char *end = id != nullptr ? label + SDL_strlen(label) : ImGui::FindRenderedTextEnd(label);
    const float wrap = std::max(40.0f, wide - box - 12.0f);
    const ImVec2 words = ImGui::CalcTextSize(label, end, false, wrap);
    const bool   pressed = ImGui::InvisibleButton(id != nullptr ? id : label, ImVec2(box + 12.0f + words.x, std::max(box, words.y) + 3.0f));
    const bool   hot = ImGui::IsItemHovered();
    const ImVec2 a = ImGui::GetItemRectMin();
    ImGui::PopStyleColor();
    spot(id != nullptr ? id : label);
    if (pressed)
        *on = !*on;
    ImDrawList  *draw = ImGui::GetWindowDrawList();
    const ImVec2 c(a.x + 1.0f, a.y + 1.0f), d(c.x + box, c.y + box);
    draw->AddRectFilled(c, d, s_paper ? IM_COL32(255, 250, 235, 120) : faded(IM_COL32(12, 8, 7, 150), 1.0f));
    edge(draw, c, d, faded(tone(hot ? CHALK : LINE), 0.8f));
    if (*on)
        stroke(draw, ImVec2(c.x - box * 0.05f, c.y - box * 0.25f), box * 1.2f / 100.0f, { { 14, 58 }, { 38, 88 }, { 58, 44 }, { 96, 6 } }, faded(tone(RED), 1.0f), 2.8f, seedOf(label));
    draw->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(d.x + 9.0f, a.y + (box - ImGui::GetFontSize()) * 0.5f), ImGui::GetColorU32(ImGuiCol_Text), label, end, wrap);
    return pressed;
}

bool slider(const char *label, float *value, float low, float high, const char *help)
{
    const float words = 96.0f, number = 44.0f;
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::SameLine(ImGui::GetStyle().WindowPadding.x + words);
    const float  wide = std::max(40.0f, ImGui::GetContentRegionAvail().x - number);
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const float  middle = at.y + ImGui::GetFrameHeight() * 0.5f;
    line(ImGui::GetWindowDrawList(), ImVec2(at.x + 3.0f, middle), ImVec2(at.x + wide - 3.0f, middle), faded(tone(LINE), 0.8f), 1.5f, seedOf(label));
    for (const ImGuiCol c : { ImGuiCol_FrameBg, ImGuiCol_FrameBgHovered, ImGuiCol_FrameBgActive })
        ImGui::PushStyleColor(c, 0);
    ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize, 12.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_GrabRounding, 5.0f);
    ImGui::SetNextItemWidth(wide);
    ImGui::PushID(label);
    ImGui::SliderFloat("##value", value, low, high, "");
    ImGui::PopID();
    bool done = ImGui::IsItemDeactivatedAfterEdit();
    if (s_nudge != 0 && s_nudged == label)
    {
        *value = std::clamp(*value + (high - low) * 0.05f * (float)s_nudge, low, high);
        s_nudge = 0;
        done = true;
    }
    if (help != nullptr && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
        ImGui::SetTooltip("%s", help);
    spot(label);
    if (!s_seeing.empty())
        s_seeing.back().slides = s_seeing.back().label == label;
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(3);
    ImGui::SameLine();
    ImGui::Text("%.2f", *value);
    return done;
}

bool field(const char *id, const char *hint, char *text, std::size_t size, float width)
{
    ImGui::SetNextItemWidth(width);
    const bool   enter = ImGui::InputTextWithHint(id, hint, text, size, ImGuiInputTextFlags_EnterReturnsTrue);
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    edge(ImGui::GetWindowDrawList(), a, b, faded(tone(ImGui::IsItemActive() ? CHALK : LINE), ImGui::IsItemActive() ? 0.9f : 0.4f));
    spot(id);
    return enter;
}

} // namespace ror15::crayon
