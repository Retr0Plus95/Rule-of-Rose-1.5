/* How ROR looks: chalk, crayon and dusty paper, in the style of the game but drawn by us, line by line. Nothing here comes
 * from the disc. The controls behave like Dear ImGui's own; only their looks differ. */
#ifndef _ROR15_UI_CRAYON_H
#define _ROR15_UI_CRAYON_H

#include <imgui.h>

#include <string>
#include <vector>

namespace ror15::crayon
{

constexpr ImU32 CHALK = IM_COL32(233, 223, 203, 255), SOFT = IM_COL32(179, 167, 151, 255), PANEL = IM_COL32(30, 23, 20, 238),
                RAISED = IM_COL32(58, 44, 37, 200), CHOSEN = IM_COL32(124, 47, 52, 255), RED = IM_COL32(207, 90, 92, 255),
                GREEN = IM_COL32(147, 164, 92, 255), YELLOW = IM_COL32(217, 177, 106, 255), LINE = IM_COL32(169, 155, 134, 255);

/* The colours and both fonts (ui/fonts in the project), for every window in the game's menu layer. */
void setup(const std::string &project);
/* The handwriting; the plain font when its file is missing. */
void pushHand(float size);
void popHand();

/* Do the lines tremble? Off: every drawing stands still. */
bool &trembles();

/* -1..1, always the same for the same numbers. */
float wobble(int seed, int i);
ImU32 faded(ImU32 color, float alpha);

/* ---- drawings ---- */
void line(ImDrawList *draw, ImVec2 a, ImVec2 b, ImU32 color, float width, int seed);
void frame(ImDrawList *draw, ImVec2 a, ImVec2 b, ImU32 color, float width, int seed);     // two shaky lines: for pictures
void edge(ImDrawList *draw, ImVec2 a, ImVec2 b, ImU32 color);                              // one calm line: for windows and controls
void dust(ImDrawList *draw, ImVec2 a, ImVec2 b, ImVec2 whole_a, ImVec2 whole_b);     // the part a..b of the big cloudy picture
void hill(ImDrawList *draw, ImVec2 a, ImVec2 b, bool figures);                      // the paper-cut hill along the bottom
void name(ImDrawList *draw, ImVec2 at, float height);                               // R, a rose, R

enum Mark { NO_MARK, GOOD, BROKEN, LOOK, OPEN };
void mark(ImDrawList *draw, ImVec2 at, float size, Mark what, ImU32 color = 0);
void doodle(ImDrawList *draw, ImVec2 at, float scale, ImU32 ink);                 // a rose and a dog, for the diary
void rose(ImDrawList *draw, ImVec2 at, float height);                               // in bloom, with stem and leaves; 0.84 as wide as high

/* The clouds once more, thin, over a sheet of paper: the part a..b of the sheet whole_a..whole_b. */
void sheet(ImDrawList *draw, ImVec2 a, ImVec2 b, ImVec2 whole_a, ImVec2 whole_b);
constexpr ImU32 PAPER = IM_COL32(217, 204, 176, 255), INK = IM_COL32(43, 42, 38, 255), FADED = IM_COL32(93, 85, 68, 255), ROSE = IM_COL32(162, 53, 64, 255),
                LEAF = IM_COL32(95, 122, 58, 255), OCHRE = IM_COL32(168, 112, 24, 255);
ImU32 tone(ImU32 color);                                        // on paper: ink for chalk, a pencil's colour for what glows
enum Icon { ALBUM, LIST, HEART, EYE, PIN, DOORWAY, HAND, BURST, MAP, SCREEN, GLASS, KNIFE, PENCIL, CHAIR, COAT, DOWN };
void icon(ImDrawList *draw, ImVec2 at, float size, Icon what, ImU32 color);
void photo(ImDrawList *draw, ImVec2 a, ImVec2 b, ImTextureData *what, int seed, bool hot);         // glued in, a little askew

/* ---- controls ---- */
/* Buttons on paper are drawn in ink. */
void onPaper(bool on);
void heading(const char *text);
void title(const char *text);                                   // smaller, between parts of a window
bool button(const char *label, bool chosen = false, float width = 0.0f);        // 0: as wide as its words, -1: all there is
bool page(const char *label, bool chosen);                      // the big words in the bar
bool row(const char *id, Mark what, const std::string &title, const std::string &below, const std::string &right, bool chosen);
bool tick(const char *label, bool *on, const char *id = nullptr);     // with an id every sign of the label is shown, "##" too
bool slider(const char *label, float *value, float low, float high, const char *help);      // true: let go after a change
bool field(const char *id, const char *hint, char *text, std::size_t size, float width = -1.0f);      // true: Enter

/* For the tests: where a control was drawn last, by its words. */
void spot(const char *label);
void spotAt(const char *label, ImVec2 a, ImVec2 b);             // something drawn by hand
bool findSpot(const std::string &label, ImVec2 *a, ImVec2 *b);
std::vector<std::string> spotsLike(const std::string &label);      /* the labels on the screen that say this word and more */

/* For a controller in the drawer (launcher.cpp): what stood there in the last picture, and a slider moved by a twentieth. */
struct Seen
{
    std::string label;
    ImVec2      a, b, clip_a, clip_b;           /* clip: the part of its page that is seen */
    bool        slides;
};
std::vector<Seen> seen();
void              nudge(const std::string &label, int by);

} // namespace ror15::crayon

#endif
