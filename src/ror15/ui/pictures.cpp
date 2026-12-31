/* Pictures from files on this PC: the diary's photo, a room's card. Each place on the screen holds one at a time. */
#include "ror15/ui/ui.h"

#include <SDL3/SDL_surface.h>
#include <imgui_internal.h>

#include <cstring>
#include <map>
#include <filesystem>

namespace ror15::ui
{
namespace
{
struct Shown
{
    std::string                     path;
    std::filesystem::file_time_type time;
    ImTextureData                  *texture = nullptr;
};
Shown                                       s_shown[PICTURE_PLACES];
std::vector<std::pair<ImTextureData *, int>> s_old;
} // namespace

/* What isn't shown any more waits here for the next picture of its size. Making and destroying one every time isn't free: on the Team page the photo of
 * the own game is a new one every 20 seconds, and each left a buffer of the graphics card behind, which was looked at again for every picture: after
 * half an hour the game ran at two thirds of its speed. Only what is too much for the stock is really given up. */
void settlePictures()
{
    constexpr std::size_t STOCK = 40;
    std::size_t           waiting = s_old.size();
    std::erase_if(s_old, [&](const auto &o) {
        ImTextureData *t = o.first;
        if (t->Status == ImTextureStatus_Destroyed)
        {
            ImGui::UnregisterUserTexture(t);
            IM_DELETE(t);
            return true;
        }
        if (waiting > STOCK && ImGui::GetFrameCount() > o.second + 3 && t->Status == ImTextureStatus_OK)       /* the oldest are first */
        {
            t->UnusedFrames = 1;
            t->SetStatus(ImTextureStatus_WantDestroy);
            waiting--;
        }
        return false;
    });
}

/* One of that size, out of the stock or new. Write its pixels, then say filled(). */
ImTextureData *textureOf(int width, int height)
{
    for (auto it = s_old.begin(); it != s_old.end(); ++it)
        if (ImTextureData *t = it->first; t->Width == width && t->Height == height && t->Status == ImTextureStatus_OK && ImGui::GetFrameCount() > it->second + 3)
        {
            s_old.erase(it);
            return t;
        }
    ImTextureData *t = IM_NEW(ImTextureData)();
    t->Create(ImTextureFormat_RGBA32, width, height);
    ImGui::RegisterUserTexture(t);
    return t;
}

void filled(ImTextureData *t)
{
    if (t->Status != ImTextureStatus_OK)
    {
        t->SetStatus(ImTextureStatus_WantCreate);
        return;
    }
    t->UpdateRect = { 0, 0, (unsigned short)t->Width, (unsigned short)t->Height };
    t->Updates.resize(0);
    t->Updates.push_back(t->UpdateRect);
    t->SetStatus(ImTextureStatus_WantUpdates);
}

ImTextureData *pictureFile(PicturePlace place, const std::string &path)
{
    Shown          &s = s_shown[place];
    std::error_code ec;
    const auto      time = std::filesystem::last_write_time(path, ec);
    if (ec)
        return nullptr;
    if (s.path == path && s.time == time)
        return s.texture;
    if (s.texture != nullptr)
        s_old.emplace_back(s.texture, ImGui::GetFrameCount());
    s = { path, time, nullptr };
    SDL_Surface *file = SDL_LoadPNG(path.c_str()), *image = file != nullptr ? SDL_ConvertSurface(file, SDL_PIXELFORMAT_RGBA32) : nullptr;
    if (image != nullptr && image->w > 0 && image->h > 0 && image->w <= 4096 && image->h <= 4096)
    {
        s.texture = textureOf(image->w, image->h);
        for (int y = 0; y < image->h; y++)
            std::memcpy(s.texture->GetPixelsAt(0, y), static_cast<unsigned char *>(image->pixels) + y * image->pitch, (std::size_t)image->w * 4);
        filled(s.texture);
    }
    SDL_DestroySurface(image);
    SDL_DestroySurface(file);
    return s.texture;
}

void giveBack(ImTextureData *texture)
{
    if (ImGui::GetCurrentContext() == nullptr)          /* closed with a film open: the drawing part has gone before it, and took the picture with it */
        return;
    s_old.emplace_back(texture, ImGui::GetFrameCount());
}

/* Many at once, for an album: small photos, each kept as long as it is looked at now and then. */
ImTextureData *photo(const std::string &path)
{
    struct Kept
    {
        std::filesystem::file_time_type time;
        ImTextureData                  *texture = nullptr;
        int                             frame = 0;
    };
    static std::map<std::string, Kept> s_kept;
    static int                         s_read;                      /* one a picture: a whole album at once would be felt */
    if (path.empty())
        return nullptr;
    std::error_code ec;
    const int       now = ImGui::GetFrameCount();
    const auto      time = std::filesystem::last_write_time(path, ec);
    const auto      drop = [&](Kept &k) {
        if (k.texture != nullptr)
            s_old.emplace_back(k.texture, now);
        k.texture = nullptr;
    };
    for (auto it = s_kept.begin(); it != s_kept.end();)
        if (now - it->second.frame > 1800)
        {
            drop(it->second);
            it = s_kept.erase(it);
        }
        else
            ++it;
    if (ec)
        return nullptr;
    Kept &k = s_kept[path];
    k.frame = now;
    if (k.texture != nullptr && k.time == time)
        return k.texture;
    if (s_read == now)
        return k.texture;
    s_read = now;
    SDL_Surface *file = SDL_LoadPNG(path.c_str()), *image = file != nullptr ? SDL_ConvertSurface(file, SDL_PIXELFORMAT_RGBA32) : nullptr;
    if (image != nullptr && image->w > 0 && image->h > 0 && image->w <= 1024 && image->h <= 1024)
    {
        drop(k);
        k.time = time;
        k.texture = textureOf(image->w, image->h);
        for (int y = 0; y < image->h; y++)
            std::memcpy(k.texture->GetPixelsAt(0, y), static_cast<unsigned char *>(image->pixels) + y * image->pitch, (std::size_t)image->w * 4);
        filled(k.texture);
    }
    SDL_DestroySurface(image);
    SDL_DestroySurface(file);
    return k.texture;
}

} // namespace ror15::ui
