/*
PS VIBE CODE NOTICE
- This file is Vibe Coded
  Cause developer forgot
  how to make Video Player
*/

#pragma once

#include <SDL2/SDL.h>
#include "vlcpp/vlc.hpp"

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>

namespace ReoriteVN {

class Video final {
public:
    explicit Video(SDL_Renderer* renderer);
    ~Video();

    Video(const Video&) = delete;
    Video& operator=(const Video&) = delete;

    bool Load(const std::string& path);
    void Unload();

    bool Play();
    void Pause();
    void Resume();
    void Stop();

    void SetLoop(bool enabled);
    void SetVolume(int volume);

    bool IsPlaying() const;
    int64_t GetTime() const;
    int64_t GetLength() const;

    void Update();
    void Draw(const SDL_Rect* destination = nullptr);

    bool IsValid() const;
    const std::string& GetError() const;

private:
    static unsigned Setup(void** opaque, char* chroma,
        unsigned* width, unsigned* height,
        unsigned* pitches, unsigned* lines);

    static void Cleanup(void* opaque);

    static void* Lock(void* opaque, void** planes);
    static void Unlock(void* opaque, void* picture,
        void* const* planes);
    static void Display(void* opaque, void* picture);

    static void OnEndReached(
        const libvlc_event_t* event, void* opaque);

    void SetVLCError(const char* fallback);

private:
    SDL_Renderer* m_renderer = nullptr;
    SDL_Texture* m_texture = nullptr;

    libvlc_instance_t* m_instance = nullptr;
    libvlc_media_player_t* m_player = nullptr;
    libvlc_media_t* m_media = nullptr;

    std::mutex m_frameMutex;

    void* m_frameData = nullptr;
    unsigned m_frameWidth = 0;
    unsigned m_frameHeight = 0;
    unsigned m_framePitch = 0;

    std::atomic<bool> m_frameReady{false};
    std::atomic<bool> m_endReached{false};

    bool m_loop = false;

    int m_textureWidth = 0;
    int m_textureHeight = 0;

    std::string m_error;
};

}