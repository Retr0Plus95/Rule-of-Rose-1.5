/* An image of the disc (.iso) read as if it were a folder: "/games/Rose.iso/DATA/CH/CHARA.RPK" (no ROM counterpart). Nothing is unpacked or copied, and nothing in it is ever written. */
#pragma once

#include <cstdint>
#include <string>

struct SDL_IOStream;

namespace ror15::image
{
enum class Is { NOTHING, DISC, RAW, PACKED };                   /* RAW: a .bin with 2352 bytes a sector; PACKED: .chd, .cso, .zip and the like */
Is            looks(const std::string &file);                   /* what this file is; a folder is NOTHING */
bool          has(const std::string &path);                     /* a folder in an image */
SDL_IOStream *open(const char *path, const char *mode);         /* as SDL_IOFromFile, which it also is for every other path */
std::string   program(const std::string &file);                 /* SLUS_214.48, or that of another country; "" without one */
std::string   within(const std::string &folder);                /* the only image in this folder; "" without one or with several */
std::string   part(const char *path, std::uint64_t from, std::size_t size);     /* bytes of a file, fewer at its end */
} // namespace ror15::image
