/* What chain.def says, for the code: all her moves follow the same rules, the ones on her feet and the ones with a weapon.
 *
 *     chain::breath(chain::STEP)              petals
 *     chain::kept(chain::BLOW)                steps a button pressed too early is remembered
 *     chain::counts(chain::SPRINT)            steps in which a blow still grows out of it
 *     chain::from(chain::BLOW, chain::BLOW)   from when the next may follow
 *     chain::STEP_SAFE                        the other numbers, by their names
 *
 * All of it is known when the game is built: a line that is missing or stands there twice is an error then, not in play. */
#pragma once

namespace ror15::chain
{
enum Move
{
#define MOVE(name, breath, kept, counts, words) name,
#define THEN(after, next, from, words)
#define PART(name, number, words)
#include "ror15/chain.def"
    MOVES
};

struct Rules
{
    const char *name;
    float       breath;
    int         kept, counts;
    const char *words;
};
inline constexpr Rules RULES[] = {
#define MOVE(name, breath, kept, counts, words) { #name, breath, kept, counts, words },
#define THEN(after, next, from, words)
#define PART(name, number, words)
#include "ror15/chain.def"
};

struct Follows
{
    Move        after, next;
    float       from;
    const char *words;
};
inline constexpr Follows FOLLOWS[] = {
#define MOVE(name, breath, kept, counts, words)
#define THEN(after, next, from, words) { after, next, from, words },
#define PART(name, number, words)
#include "ror15/chain.def"
};

#define MOVE(name, breath, kept, counts, words)
#define THEN(after, next, from, words)
#define PART(name, number, words) inline constexpr float name = number;
#include "ror15/chain.def"

constexpr float breath(Move move)
{
    return RULES[move].breath;
}

constexpr int kept(Move move)
{
    return RULES[move].kept;
}

constexpr int counts(Move move)
{
    return RULES[move].counts;
}

constexpr float from(Move after, Move next)
{
    for (const Follows &line : FOLLOWS)
        if (line.after == after && line.next == next)
            return line.from;
    return 0.0f;
}

constexpr bool once()
{
    for (const Follows &a : FOLLOWS)
        for (const Follows &b : FOLLOWS)
            if (&a != &b && a.after == b.after && a.next == b.next)
                return false;
    return true;
}
static_assert(once(), "chain.def: two lines say from when the same move follows the same one");
} // namespace ror15::chain
