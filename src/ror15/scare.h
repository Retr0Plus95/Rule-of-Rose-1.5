/* A scare that viewers of the stream asked for (scare.cpp). */
#pragma once

#include <vector>

namespace ror15::scare
{
/* Around the drawing of one picture: the light is down for a moment. */
class Light
{
public:
    Light();
    ~Light();
    Light(const Light &) = delete;
    Light &operator=(const Light &) = delete;

private:
    struct Was
    {
        float *at, color[3];
    };
    bool             m_on = false;
    std::vector<Was> m_was;
};
void dims(float part);                          /* something of the game's own wants it darker, or lighter: 1 is as always (seize.cpp) */
} // namespace ror15::scare
