/* What stands in the file of a scene (tale.h): words into orders, and a mistake into plain words with its line. Nothing here plays anything. */
#include "ror15/tale.h"

#include "ror15/debug.h"
#include "ror15/ears.h"

#include "game/gamman.h"
#include "mag/magsystem.h"

#include <SDL3/SDL_stdinc.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <optional>

namespace ror15::tale
{
namespace
{
using Words = std::vector<std::string>;
constexpr float DOOR = 90.0f, BESIDE = 120.0f, HELD = 10.0f, SHOWS = 4.0f;     /* cm: from where she knocks; "near" without a number. Seconds: longest her hands are taken; a text without a voice */

struct Written                                                  /* a line of the file, and those that stand further in below it */
{
    int                  number = 0;
    std::string          words;
    std::vector<Written> inside;
};

struct Wrong
{
    std::string why;
};
[[noreturn]] void wrong(const std::string &why) { throw Wrong{ why }; }

std::string trimmed(const std::string &s)
{
    const std::size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == s.npos ? "" : s.substr(a, b - a + 1);
}

Words split(const std::string &s)
{
    std::istringstream in(s);
    Words              all;
    for (std::string word; in >> word;)
        all.push_back(word);
    return all;
}

std::vector<Words> parts(const std::string &s)                  /* what stands between the commas */
{
    std::vector<Words> all;
    std::istringstream in(s);
    for (std::string part; std::getline(in, part, ',');)
        if (Words words = split(part); !words.empty())
            all.push_back(std::move(words));
    return all;
}

std::string joined(const Words &w, std::size_t from, std::size_t to = 1000)
{
    std::string all;
    for (std::size_t i = from; i < std::min(to, w.size()); i++)
        all += (all.empty() ? "" : " ") + w[i];
    return all;
}

std::optional<float> number(const std::string &s)
{
    char       *end = nullptr;
    const float v = std::strtof(s.c_str(), &end);
    return s.empty() || *end != '\0' || !std::isfinite(v) || std::isalpha((unsigned char)s.back()) != 0 ? std::nullopt : std::optional<float>(v);
}

bool any(const std::string &word, std::initializer_list<const char *> of)
{
    return std::any_of(of.begin(), of.end(), [&](const char *one) { return word == one; });
}

/* The words of one line, taken one after the other. */
struct Reader
{
    const Words &w;
    std::size_t  i = 0;
    bool         more() const { return i < w.size(); }
    const std::string &next(const char *what)
    {
        if (!more())
            wrong("something is missing at its end: " + std::string(what));
        return w[i++];
    }
    bool takes(std::initializer_list<const char *> of)
    {
        if (!more() || !any(w[i], of))
            return false;
        i++;
        return true;
    }
    float counts(const char *what)
    {
        const std::string &s = next(what);
        const auto         v = number(s);
        if (!v)
            wrong("\"" + s + "\" isn't a number: " + what);
        return *v;
    }
    float counts(const char *what, float least, float most)
    {
        const float v = counts(what);
        if (v < least || v > most)
            wrong(w[i - 1] + " is too " + (v < least ? "small" : "big") + ": " + what + ", from " + std::to_string((int)least) + " to " + std::to_string((int)most));
        return v;
    }
    void over()
    {
        if (more())
            wrong("I don't know what \"" + joined(w, i) + "\" means here");
    }
};

int itemCalled(std::string name)                                /* "iron_pipe", "a39"; 0: nothing is */
{
    std::replace(name.begin(), name.end(), '_', ' ');
    for (const auto &[id, is] : debug::weapons())
        if (SDL_strcasecmp(is.c_str(), name.c_str()) == 0)
            return id;
    for (int id = 0xa01; id < 0xb00; id++)
        if (const auto *rec = (const GamSysRec *)g_gamMan.m_sysData.getRec((short)id); rec != nullptr && SDL_strncasecmp(rec->m_name_eng, name.c_str(), 32) == 0)
            return id;
    char      *end = nullptr;
    const long id = std::strtol(name.c_str(), &end, 16);
    return *end == '\0' && id > 0xa00 && id < 0xb00 && g_gamMan.m_sysData.getRec((short)id) != nullptr ? (int)id : 0;
}

bool figure(const std::string &name)                            /* the disc has a model with this name; as long as the disc isn't read, nobody says no */
{
    const MagLoaderIndex &all = g_magSystem.m_scene.m_chara_loader.m_index;
    return all.m_num == 0 || all.find(name.c_str()) >= 0;
}

/* ---- the whole file ---- */
class File
{
public:
    File(Tale &t, const Marks &marks) : m_t(t), m_marks(marks) {}

    void all(const std::vector<Written> &lines)
    {
        for (const Written &w : lines)                          /* first what things are called, so it doesn't matter where in the file that stands */
            tries(w, [&] { names(w); });
        std::vector<Written> plays;
        for (const Written &w : lines)
            if (const std::string first = split(w.words)[0]; !any(first, { "place", "person", "thing" }))
            {
                if (first == "begins")
                    tries(w, [&] { begins(w); });
                else
                    plays.push_back(w);
            }
        m_t.lines = block(plays);
        if (m_t.chapter < 1 || m_t.room < 0)
            m_t.wrong.push_back("it doesn't say where it begins: a line \"begins  chapter 1, room 168\" is needed");
        if (m_t.lines.empty() && m_t.wrong.empty())
            m_t.wrong.push_back("nothing happens in it");
        if (m_t.once)
        {
            m_t.mark = markCalled(m_t.name);
            if (m_t.mark < 0)
                m_t.wrong.push_back("\"once\" has to be remembered in her save. Write " + m_t.name + " as the last line into marks.txt (tools/scene.py does it by itself)");
            else
                m_t.leaves.push_back(m_t.mark);
        }
        else if (!m_t.left.empty())
            m_t.wrong.push_back("a thing can only be left behind by a scene that says \"once\": else it would lie there again and again");
    }

private:
    Tale                       &m_t;
    const Marks                &m_marks;
    std::map<std::string, Spot> m_places;
    std::map<int, Left>         m_last;                         /* where each thing was put last */

    template <class What> void tries(const Written &w, What what)
    {
        try
        {
            what();
        }
        catch (const Wrong &no)
        {
            m_t.wrong.push_back("line " + std::to_string(w.number) + ": " + no.why);
        }
    }

    int markCalled(const std::string &name) const
    {
        const auto it = std::find(m_marks.begin(), m_marks.end(), name);
        return it != m_marks.end() ? (int)(it - m_marks.begin()) : -1;
    }

    int mark(Reader &r) const
    {
        const std::string name = r.next("the mark's name");
        const int         no = markCalled(name);
        if (no < 0)
            wrong("the mark " + name + " isn't in marks.txt. Write it there as the last line (tools/scene.py does it by itself)");
        return no;
    }

    static int called(const std::vector<std::pair<std::string, std::string>> &all, const std::string &name)
    {
        const auto it = std::find_if(all.begin(), all.end(), [&](const auto &one) { return one.first == name; });
        return it != all.end() ? (int)(it - all.begin()) : -1;
    }

    void names(const Written &w)
    {
        const Words words = split(w.words);
        Reader      r{ words };
        const std::string kind = r.next("");
        if (!any(kind, { "place", "person", "thing" }))
            return;
        const std::string name = r.next("its name");
        if (any(name, { "her", "she", "behind", "before", "sound", "stops", "voice", "text", "light", "hands", "wait", "if", "unless", "otherwise", "when", "leaves", "ends", "begins" }) || number(name))
            wrong("nothing can be called \"" + name + "\": that word means something else already");
        if (m_places.count(name) != 0 || called(m_t.people, name) >= 0 || called(m_t.things, name) >= 0)
            wrong("there are two that are called " + name);
        if (kind == "place")
        {
            Spot s = spot(r);
            if (s.is != Spot::THERE)
                wrong("a place needs its two numbers, as \"where\" on the Debug page shows them: place " + name + " -230 410 high 120");
            m_places[name] = s;
        }
        else
        {
            const std::string is = r.next(kind == "person" ? "which figure of the disc, for example nic02" : "which model of the disc, for example toyplane");
            if (is.find('/') == is.npos && !figure(is))
                wrong("the disc has no figure called " + is);
            (kind == "person" ? m_t.people : m_t.things).emplace_back(name, is);
        }
        r.over();
    }

    Spot spot(Reader &r)
    {
        Spot              s;
        const std::string first = r.next("a place: two numbers, or a name");
        s.words = first;
        if (const auto x = number(first))
        {
            s.is = Spot::THERE, s.x = *x, s.z = r.counts("the second number of a place");
            s.words += " " + r.w[r.i - 1];
        }
        else if (first == "her")
            s.is = Spot::HER;
        else if (first == "behind" || first == "before")
        {
            s.is = first == "behind" ? Spot::BEHIND : Spot::BEFORE;
            if (!r.takes({ "her" }))
                wrong("\"" + first + "\" goes on with \"her\" and how far: " + first + " her 150");
            s.away = r.counts("how many cm", 10.0f, 2000.0f);
            s.words += " her " + r.w[r.i - 1];
        }
        else if (const auto it = m_places.find(first); it != m_places.end())
        {
            s = it->second;
            s.words = first;
        }
        else if (const int who = called(m_t.people, first); who >= 0)
            s.is = Spot::SOMEBODY, s.who = who;
        else if (const int what = called(m_t.things, first); what >= 0)
            s.is = Spot::THING, s.who = what;
        else
            wrong("I don't know the place " + first + ". It needs a line of its own: place " + first + " X Z");
        if (r.takes({ "high" }))
            s.high = r.counts("how many cm over the floor", 0.0f, 1000.0f);
        return s;
    }

    void begins(const Written &w)
    {
        for (const Words &part : parts(w.words.substr(w.words.find("begins") + 6)))
        {
            Reader r{ part };
            r.takes({ "in", "and" });
            if (r.takes({ "chapter" }))
            {
                m_t.chapter = (int)r.counts("the chapter", 1.0f, 12.0f);
                if (r.takes({ "room" }))
                    m_t.room = (int)r.counts("the room", 0.0f, 999.0f);
            }
            else if (r.takes({ "room" }))
                m_t.room = (int)r.counts("the room", 0.0f, 999.0f);
            else if (r.w[r.i] == "from" || r.w[r.i] == "step" || r.w[r.i] == "steps")
            {
                r.takes({ "from" });
                r.takes({ "step", "steps" });
                m_t.from = (int)r.counts("a step of the story", 0.0f, 99999.0f);
                if (r.takes({ "to" }))
                    m_t.until = (int)r.counts("the last step of the story", (float)m_t.from, 99999.0f);
            }
            else if (r.takes({ "once" }))
                m_t.once = true;
            else if (r.takes({ "each" }))
                r.takes({ "time" });
            else if (r.takes({ "only" }))
            {
                if (!r.takes({ "when" }) || !r.takes({ "asked" }))
                    wrong("\"only\" goes on with \"when asked\"");
                m_t.asked = true;
            }
            else if (r.takes({ "when" }))
            {
                const Asks more = asks(r);
                m_t.when.insert(m_t.when.end(), more.begin(), more.end());
            }
            else if (r.takes({ "mark" }))
                m_t.marks.emplace_back(mark(r), true);
            else if (r.takes({ "no" }) && r.takes({ "mark" }))
                m_t.marks.emplace_back(mark(r), false);
            else
                wrong("I don't know \"" + joined(part, 0) + "\" here. A scene begins with: chapter N, room N, step N to N, when she ..., mark NAME, no mark NAME, once, each time, only when asked");
            r.over();
        }
    }

    /* "she is near window 150 and boy is there" */
    Asks asks(Reader &r)
    {
        Asks all;
        do
        {
            Ask a;
            if (r.takes({ "she" }))
                her(r, &a);
            else if (r.takes({ "mark" }))
                a.is = Ask::MARK, a.what = mark(r);
            else if (r.takes({ "no" }))
            {
                if (!r.takes({ "mark" }))
                    wrong("\"no\" goes on with \"mark\" and its name");
                a.is = Ask::MARK, a.isnt = true, a.what = mark(r);
            }
            else
            {
                const std::string name = r.next("she, a person of the scene, a sound, or mark");
                const int         who = called(m_t.people, name);
                if (!r.takes({ "is" }))
                    wrong("\"" + name + "\" goes on with \"is\": " + (who >= 0 ? name + " is there, " + name + " is near her 200" : name + " is over"));
                a.isnt = r.takes({ "not" });
                if (who >= 0 && r.takes({ "there", "ready" }))
                    a.is = Ask::READY, a.what = who;
                else if (who >= 0 && r.takes({ "near" }) && r.takes({ "her" }))
                    a.is = Ask::CLOSE, a.what = who, a.much = r.more() && r.w[r.i] != "and" ? r.counts("how many cm", 10.0f, 5000.0f) : BESIDE;
                else if (r.takes({ "over" }))
                    a.is = Ask::OVER, a.name = name;
                else
                    wrong(who >= 0 ? name + " is ... what? there, or near her" : "I know nobody called " + name + ". (For a sound or a voice: " + name + " is over)");
            }
            all.push_back(a);
        } while (r.takes({ "and" }));
        return all;
    }

    void her(Reader &r, Ask *a)
    {
        const std::string does = r.next("what she does");
        const auto        cm = [&](float usual) { return r.more() && number(r.w[r.i]) ? r.counts("how many cm", 10.0f, 5000.0f) : usual; };
        if (does == "is" || does == "isn't")
        {
            a->isnt = does == "isn't" || r.takes({ "not" });
            if (r.takes({ "near" }))
                a->is = Ask::NEAR, a->at = spot(r), a->much = cm(BESIDE);
            else if (r.takes({ "away" }) && r.takes({ "from" }))
                a->is = Ask::AWAY, a->at = spot(r), a->much = cm(BESIDE);
            else
                wrong("she is ... what? near PLACE CM, or away from PLACE CM");
        }
        else if (does == "stands")
        {
            r.takes({ "still" });
            r.takes({ "for" });
            a->is = Ask::STILL, a->much = r.more() && number(r.w[r.i]) ? r.counts("seconds", 0.0f, 600.0f) : 0.5f;
            r.takes({ "seconds", "second" });
        }
        else if (does == "turns")
        {
            if (!r.takes({ "round" }))
                wrong("she turns ... round?");
            a->is = Ask::TURNS;
        }
        else if (does == "looks")
        {
            if (!r.takes({ "at" }))
                wrong("she looks ... at what?");
            a->is = Ask::LOOKS, a->at = spot(r);
        }
        else if (does == "moves" || does == "walks")
            a->is = Ask::WALKS;
        else if (does == "runs")
            a->is = Ask::RUNS;
        else if (does == "knocks")
        {
            if (!r.takes({ "at" }))
                wrong("she knocks ... at what? she knocks at PLACE");
            a->is = Ask::KNOCKS, a->at = spot(r), a->much = cm(DOOR);
        }
        else if (does == "holds" || does == "has" || does == "hasn't")
        {
            a->is = does == "holds" ? Ask::HOLDS : Ask::HAS, a->isnt = does == "hasn't";
            const std::string name = r.next("the thing's name, with _ for a space: iron_pipe");
            a->what = itemCalled(name);
            if (a->what == 0)
                wrong("the game has no thing called " + name);
        }
        else
            wrong("I don't know \"she " + does + "\". She: is near, is away from, stands still for, turns round, looks at, walks, runs, knocks at, holds, has, hasn't");
    }

    std::vector<Line> block(const std::vector<Written> &lines)
    {
        std::vector<Line> all;
        for (const Written &w : lines)
            tries(w, [&] {
                Line l = line(w);
                if (l.does == Line::OTHERWISE && (all.empty() || all.back().does != Line::IF))
                    wrong("\"otherwise\" stands right after the lines of an \"if\", as far in as that");
                const bool holds = any_of(l.does, { Line::IF, Line::OTHERWISE, Line::WHEN });
                if (holds && w.inside.empty())
                    wrong("nothing stands below it. What happens then is written on the lines below, a little further in");
                if (!holds && !w.inside.empty())
                    m_t.wrong.push_back("line " + std::to_string(w.inside.front().number) + ": it stands further in than the line above it, and that one is no \"if\", \"otherwise\" or \"when\"");
                l.inside = block(w.inside);
                all.push_back(std::move(l));
            });
        return all;
    }
    static bool any_of(Line::Does d, std::initializer_list<Line::Does> of) { return std::find(of.begin(), of.end(), d) != of.end(); }

    Line line(const Written &w)
    {
        Line l;
        l.number = w.number, l.words = w.words;
        std::string words = w.words;
        if (const auto all = split(words); number(all[0]))                                 /* its time */
        {
            l.at = *number(all[0]);
            if (l.at < 0.0f || l.at > 3600.0f)
                wrong("a time is so many seconds after the last \"wait\", and never less than 0");
            words = trimmed(words.substr(words.find(all[0]) + all[0].size()));
            l.words = words;
            if (words.empty())
                wrong("what happens at " + all[0] + "?");
        }
        const std::string first = split(words)[0];
        if (first == "voice" || first == "text" || first == "text:")
        {
            const std::size_t colon = words.find(':');
            if (colon != words.npos)
                l.text = trimmed(words.substr(colon + 1)), words = words.substr(0, colon);
            else if (first == "text")
                wrong("what stands there? text 3: Do you remember me?");
            for (char &c : l.text)
                if (c == '|')
                    c = '\n';
            if (std::any_of(l.text.begin(), l.text.end(), [](unsigned char c) { return c > 126; }))
                wrong("the letters of the game have no such sign: only plain English letters, and ' for an apostrophe");
        }
        else if (!words.empty() && words.back() == ':')         /* "if she knocks:" */
            words.pop_back();
        const std::vector<Words> all = parts(words);
        if (all.empty())
            wrong("it is empty");
        Reader r{ all[0] };
        r.next("");
        std::size_t rest = 1;                                   /* the first part after a comma that nobody has taken yet */
        if (first == "sound")
            sound(r, &l);
        else if (first == "stops")
            l.does = Line::STOPS, l.name = r.next("which one: the name after \"called\", or the sound's own");
        else if (first == "voice")
        {
            l.does = Line::VOICE, l.loud = 110.0f, l.far = 2500.0f;
            l.what = (int)r.counts("the number of the line: tools/scene.py voices shows them", 1.0f, 99999.0f);
            if (g_gamMan.m_sndMan.m_strTable != nullptr && !ears::voice(l.what))
                wrong("the disc has no voice with the number " + std::to_string(l.what) + ". tools/scene.py voices shows them");
            l.name = "voice";
            if (r.takes({ "at" }))
                l.spot = spot(r);
        }
        else if (first == "text")
            l.does = Line::TEXT, l.seconds = r.more() ? r.counts("seconds", 0.5f, 30.0f) : SHOWS;
        else if (first == "light")
            light(r, &l);
        else if (first == "hands")
        {
            l.does = Line::HANDS;
            if (!r.takes({ "free" }))
            {
                if (!r.takes({ "taken" }))
                    wrong("hands taken 2, or hands free");
                r.takes({ "for" });
                l.seconds = r.counts("for how many seconds", 0.1f, HELD);
                r.takes({ "seconds", "second" });
            }
        }
        else if (first == "wait")
        {
            l.does = Line::WAIT;
            if (r.takes({ "until" }))
                l.asks = asks(r);
            else
                l.seconds = r.counts("how many seconds, or \"until she ...\"", 0.0f, 3600.0f);
            r.takes({ "seconds", "second" });
        }
        else if (first == "if" || first == "unless" || first == "when")
        {
            l.does = first == "when" ? Line::WHEN : Line::IF;
            l.loops = first == "unless";
            l.asks = asks(r);
        }
        else if (first == "otherwise")
            l.does = Line::OTHERWISE;
        else if (first == "leaves")
        {
            if (const int thing = r.more() ? called(m_t.things, r.w[r.i]) : -1; thing >= 0)
            {
                r.i++;
                l.does = Line::LEAVES_THING, l.who = thing;
                const auto last = m_last.find(thing);
                if (last == m_last.end() || last->second.at.is != Spot::THERE)
                    wrong("to stay when the scene is over, " + m_t.things[(std::size_t)thing].first + " needs a place in the room before that: two numbers, or a \"place\"");
                m_t.left.push_back(last->second);
            }
            else
            {
                r.takes({ "mark" });
                l.does = Line::LEAVES, l.what = mark(r);
                m_t.leaves.push_back(l.what);
            }
        }
        else if (first == "ends")
            l.does = Line::ENDS;
        else if (const int who = called(m_t.people, first); who >= 0)
            l.who = who, person(r, &l, all, &rest);
        else if (const int what = called(m_t.things, first); what >= 0)
            l.who = what, thing(r, &l);
        else
            wrong("I don't know \"" + first + "\". A line begins with sound, stops, voice, text, light, hands, wait, if, unless, otherwise, when, leaves, ends, or with a person or a thing that has a line of its own above");
        r.over();
        for (; rest < all.size(); rest++)
        {
            Reader more{ all[rest] };
            option(more, &l);
            more.over();
        }
        if (any_of(l.does, { Line::APPEARS, Line::MOVES }))
            m_last[l.who] = { l.who, l.spot, l.turned > -999.0f ? l.turned : m_last.count(l.who) != 0 ? m_last[l.who].turned : 0.0f };
        return l;
    }

    void sound(Reader &r, Line *l)
    {
        l->does = Line::SOUND, l->loud = 80.0f;
        const std::string names = r.next("its name on the disc: tools/sounds.py shows them");
        std::istringstream in(names);
        for (std::string one; std::getline(in, one, '|');)
            if (g_gamMan.m_sndMan.m_table != nullptr && ears::called(one) == 0)
                wrong("the disc has no sound called " + one + ". tools/sounds.py WORD shows those with that word in it");
        l->text = names, l->name = names;
        if (r.takes({ "at" }))
            l->spot = spot(r);
    }

    void light(Reader &r, Line *l)
    {
        l->does = Line::LIGHT, l->seconds = 0.0f;
        if (r.takes({ "goes" }) && r.takes({ "out" }))
            l->part = 0.1f;                                     /* the night outside is still there: "light at 0" is as black as a cellar */
        else if (r.takes({ "comes" }) && r.takes({ "back" }))
            l->part = 1.0f;
        else if (r.takes({ "at" }))
            l->part = r.counts("percent of what it always is", 0.0f, 200.0f) / 100.0f;
        else
            wrong("light goes out in 0.5, light comes back in 2, or light at 40 in 1");
        if (r.takes({ "in" }))
            l->seconds = r.counts("seconds", 0.0f, 60.0f);
    }

    void person(Reader &r, Line *l, const std::vector<Words> &all, std::size_t *rest)
    {
        const std::string does = r.next("what that one does");
        if (does == "appears" || does == "comes")
        {
            l->does = Line::COMES;
            if (!r.takes({ "at" }))
                wrong("where? " + m_t.people[(std::size_t)l->who].first + " appears at PLACE, looking PLACE");
            l->spot = spot(r);
        }
        else if (does == "walks" || does == "runs")
        {
            l->does = does == "walks" ? Line::WALKS : Line::RUNS;
            if (!r.takes({ "to" }))
                wrong("where to? " + does + " to PLACE, PLACE, PLACE");
            l->way.push_back(spot(r));
            for (; *rest < all.size(); ++*rest)
            {
                Reader more{ all[*rest] };
                l->way.push_back(spot(more));
                more.over();
            }
        }
        else if (does == "turns" || does == "looks")
        {
            l->does = does == "turns" ? Line::TURNS : Line::LOOKS;
            if (does == "looks" && r.takes({ "ahead" }))
                return;
            if (!r.takes({ "to", "at" }))
                wrong(does == "turns" ? "turns ... to what? turns to PLACE, or to her" : "looks ... at what? looks at PLACE, at her, or looks ahead");
            l->spot = spot(r);
        }
        else if (does == "does")
            l->does = Line::ACTS, l->name = r.next("the move's name on the disc without the figure's: tools/motions.py shows them");
        else if (does == "stands")
            l->does = Line::STANDS;
        else if (does == "goes")
            l->does = Line::GOES;
        else
            wrong("somebody appears at, walks to, runs to, turns to, looks at, does MOVE, stands, or goes. I don't know \"" + does + "\"");
    }

    void thing(Reader &r, Line *l)
    {
        const std::string does = r.next("what happens with it");
        if (does == "goes")
        {
            l->does = Line::VANISHES;
            return;
        }
        if (does != "appears" && does != "moves")
            wrong("a thing appears at, moves to, or goes. I don't know \"" + does + "\"");
        l->does = does == "appears" ? Line::APPEARS : Line::MOVES;
        if (!r.takes({ "at", "to" }))
            wrong(does == "appears" ? "where? appears at PLACE" : "where to? moves to PLACE in 2");
        l->spot = spot(r);
        if (r.takes({ "in" }))
            l->seconds = r.counts("seconds", 0.0f, 600.0f);
    }

    /* What stands behind a comma. */
    void option(Reader &r, Line *l)
    {
        const std::string word = r.next("");
        const bool        heard = any_of(l->does, { Line::SOUND, Line::VOICE });
        if (heard && word == "loud")
            l->loud = r.counts("how loud", 1.0f, 127.0f);
        else if (heard && word == "far")
            l->far = r.counts("from how many cm on it isn't heard any more", 10.0f, 20000.0f), l->near = std::min(l->near, l->far * 0.5f);
        else if (heard && word == "near")
            l->near = r.counts("up to how many cm it is as loud as that", 0.0f, 20000.0f);
        else if (l->does == Line::SOUND && word == "pitch")
            l->pitch = r.counts("1 is as it is on the disc", 0.25f, 4.0f);
        else if (l->does == Line::SOUND && word == "again")
        {
            r.takes({ "every", "after" });
            l->again = r.counts("after how many seconds", 0.05f, 600.0f);
        }
        else if (heard && word == "called")
            l->name = r.next("its name");
        else if (l->does == Line::WAIT && !l->asks.empty() && word == "at")
        {
            if (!r.takes({ "most" }))
                wrong("at most 20");
            l->most = r.counts("for how many seconds at most", 0.1f, 3600.0f);
            r.takes({ "seconds", "second" });
        }
        else if (l->does == Line::COMES && word == "looking")
        {
            r.takes({ "at", "to" });
            l->way.push_back(spot(r));
        }
        else if (l->does == Line::ACTS && word == "again")
        {
            r.takes({ "and" });
            r.takes({ "again" });
            l->loops = true;
        }
        else if (any_of(l->does, { Line::APPEARS, Line::MOVES }) && word == "turned")
            l->turned = r.counts("degrees", -720.0f, 720.0f);
        else if (l->does == Line::MOVES && word == "in")
            l->seconds = r.counts("seconds", 0.0f, 600.0f);
        else
            wrong("I don't know what \"" + joined(r.w, 0) + "\" means here");
        r.takes({ "seconds", "second" });
    }
};

std::vector<Written> nested(std::istream &in, std::vector<std::string> *wrongs)
{
    struct Raw { std::size_t in; Written w; };
    std::vector<Raw> all;
    int              number = 0;
    for (std::string line; std::getline(in, line);)
    {
        number++;
        for (std::size_t at = line.find('#'); at != line.npos; at = line.find('#', at + 1))
            if (at == 0 || line[at - 1] == ' ' || line[at - 1] == '\t')
            {
                line.resize(at);
                break;
            }
        const std::string words = trimmed(line);
        if (words.empty())
            continue;
        std::size_t far = 0;
        for (std::size_t i = 0; i < line.size() && (line[i] == ' ' || line[i] == '\t'); i++)
            far += line[i] == '\t' ? 4 : 1;
        all.push_back({ far, { number, words, {} } });
    }
    std::vector<Written>                       top;
    std::vector<std::pair<std::size_t, std::vector<Written> *>> open;
    if (all.empty())
        return top;
    open.emplace_back(all.front().in, &top);
    for (const Raw &one : all)
    {
        while (open.size() > 1 && one.in < open.back().first)
            open.pop_back();
        if (one.in > open.back().first && !open.back().second->empty())
            open.emplace_back(one.in, &open.back().second->back().inside);
        else if (one.in != open.back().first)
            wrongs->push_back("line " + std::to_string(one.w.number) + ": it stands as far in as no line above it");
        open.back().second->push_back(one.w);
    }
    return top;
}
} // namespace

std::string itemName(int id)
{
    char out[8];
    std::snprintf(out, sizeof(out), "%x", (unsigned)id);
    return out;
}

Marks marks(std::istream &in, std::vector<std::string> *wrongs)
{
    Marks all;
    int   number = 0;
    for (std::string line; std::getline(in, line);)
    {
        number++;
        line = trimmed(line.substr(0, line.find('#')));
        if (line.empty())
            continue;
        const std::string where = "marks.txt, line " + std::to_string(number) + ": ";
        if (line.find(' ') != line.npos)
            wrongs->push_back(where + "a mark is one word: pocket-torn");
        else if (std::find(all.begin(), all.end(), line) != all.end())
            wrongs->push_back(where + line + " stands there twice");
        else if ((int)all.size() == MOST_MARKS)
            wrongs->push_back(where + "her save has only room for " + std::to_string(MOST_MARKS));
        else
        {
            all.push_back(line);
            continue;
        }
        all.push_back("?" + std::to_string(number));            /* the ones after it keep their numbers */
    }
    all.resize(std::min(all.size(), (std::size_t)MOST_MARKS));
    return all;
}

Tale read(const std::string &name, std::istream &in, const Marks &marks)
{
    Tale t;
    t.name = name;
    const std::vector<Written> lines = nested(in, &t.wrong);
    File(t, marks).all(lines);
    const auto of = [](const std::string &w) { return w.compare(0, 5, "line ") == 0 ? std::atoi(w.c_str() + 5) : 1 << 30; };
    std::stable_sort(t.wrong.begin(), t.wrong.end(), [&](const std::string &a, const std::string &b) { return of(a) < of(b); });
    return t;
}
} // namespace ror15::tale
