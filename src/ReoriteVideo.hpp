/*
PS VIBE CODE NOTICE
- This file is Vibe Coded
  Cause developer forgot
  how to make Video Player
*/

#include "ReoriteVN/Video.hpp"

#include <algorithm>
#include <cstring>
#include <limits>
#include <cstdlib>

#ifdef _MSC_VER
#include <malloc.h>
#endif

namespace ReoriteVN {

namespace {

size_t Align32(size_t value) {
    return (value + 31) & ~size_t(31);
}

void* AllocateAligned(size_t size) {
#ifdef _MSC_VER
    return _aligned_malloc(size, 32);
#else
    return std::aligned_alloc(32, Align32(size));
#endif
}

void FreeAligned(void* memory) {
#ifdef _MSC_VER
    _aligned_free(memory);
#else
    std::free(memory);
#endif
}

}

// Constructor
Video::Video(SDL_Renderer* renderer)
    : m_renderer(renderer) {

    if (!m_renderer) {
        m_error = "SDL_Renderer is null.";
        return;
    }

    // Initialize libVLC.
    m_instance = libvlc_new(0, nullptr);

    if (!m_instance) {
        SetVLCError("Failed to initialize libVLC.");
        return;
    }

    // Create media player.
    m_player = libvlc_media_player_new(m_instance);

    if (!m_player) {
        SetVLCError("Failed to create media player.");
        return;
    }

    // Configure custom video output.
    libvlc_video_set_callbacks(
        m_player,
        Lock,
        Unlock,
        Display,
        this
    );

    libvlc_video_set_format_callbacks(
        m_player,
        Setup,
        Cleanup
    );

    // Listen for playback completion.
    auto* manager =
        libvlc_media_player_event_manager(m_player);

    if (manager) {
        libvlc_event_attach(
            manager,
            libvlc_MediaPlayerEndReached,
            OnEndReached,
            this
        );
    }
}

// Destructor
Video::~Video() {
    Unload();

    if (m_player) {
        auto* manager =
            libvlc_media_player_event_manager(m_player);

        if (manager) {
            libvlc_event_detach(
                manager,
                libvlc_MediaPlayerEndReached,
                OnEndReached,
                this
            );
        }

        libvlc_media_player_release(m_player);
        m_player = nullptr;
    }

    if (m_instance) {
        libvlc_release(m_instance);
        m_instance = nullptr;
    }

    {
        std::lock_guard<std::mutex> lock(m_frameMutex);

        if (m_frameData) {
            FreeAligned(m_frameData);
            m_frameData = nullptr;
        }
    }
}

// Load video
bool Video::Load(const std::string& path) {
    if (!IsValid())
        return false;

    Unload();

    m_media = libvlc_media_new_path(
        m_instance,
        path.c_str()
    );

    if (!m_media) {
        SetVLCError("Failed to load media.");
        return false;
    }

    libvlc_media_player_set_media(
        m_player,
        m_media
    );

    return true;
}

// Unload video
void Video::Unload() {
    if (m_player) {
        libvlc_media_player_stop(m_player);
        libvlc_media_player_set_media(m_player, nullptr);
    }

    if (m_media) {
        libvlc_media_release(m_media);
        m_media = nullptr;
    }

    if (m_texture) {
        SDL_DestroyTexture(m_texture);
        m_texture = nullptr;
    }

    m_textureWidth = 0;
    m_textureHeight = 0;

    m_frameReady.store(false);
    m_endReached.store(false);
}

// Playback
bool Video::Play() {
    if (!m_player || !m_media)
        return false;

    if (libvlc_media_player_play(m_player) != 0) {
        SetVLCError("Playback failed.");
        return false;
    }

    return true;
}

void Video::Pause() {
    if (m_player)
        libvlc_media_player_set_pause(m_player, 1);
}

void Video::Resume() {
    if (m_player)
        libvlc_media_player_set_pause(m_player, 0);
}

void Video::Stop() {
    if (m_player)
        libvlc_media_player_stop(m_player);

    m_endReached.store(false);
}

// Playback settings
void Video::SetLoop(bool enabled) {
    m_loop = enabled;
}

void Video::SetVolume(int volume) {
    if (!m_player)
        return;

    volume = std::clamp(volume, 0, 100);

    libvlc_audio_set_volume(m_player, volume);
}

bool Video::IsPlaying() const {
    return m_player &&
        libvlc_media_player_is_playing(m_player);
}

int64_t Video::GetTime() const {
    return m_player
        ? libvlc_media_player_get_time(m_player)
        : 0;
}

int64_t Video::GetLength() const {
    return m_player
        ? libvlc_media_player_get_length(m_player)
        : 0;
}

// Video format configuration
unsigned Video::Setup(
    void** opaque,
    char* chroma,
    unsigned* width,
    unsigned* height,
    unsigned* pitches,
    unsigned* lines
) {
    auto* self = static_cast<Video*>(*opaque);

    if (!self || !width || !height ||
        *width == 0 || *height == 0)
        return 0;

    if (*width > std::numeric_limits<size_t>::max() / 4)
        return 0;

    // Request 32-bit RGB output.
    std::memcpy(chroma, "RV32", 4);

    const size_t pitch = Align32(size_t(*width) * 4);
    const size_t lineCount = Align32(*height);

    if (pitch > std::numeric_limits<size_t>::max() / lineCount)
        return 0;

    const size_t bufferSize = pitch * lineCount;

    std::lock_guard<std::mutex> lock(self->m_frameMutex);

    void* buffer = AllocateAligned(bufferSize);

    if (!buffer)
        return 0;

    if (self->m_frameData)
        FreeAligned(self->m_frameData);

    self->m_frameData = buffer;
    self->m_frameWidth = *width;
    self->m_frameHeight = *height;
    self->m_framePitch = static_cast<unsigned>(pitch);

    *pitches = static_cast<unsigned>(pitch);
    *lines = static_cast<unsigned>(lineCount);

    return 1;
}

// Release video buffers
void Video::Cleanup(void* opaque) {
    auto* self = static_cast<Video*>(opaque);

    if (!self)
        return;

    std::lock_guard<std::mutex> lock(self->m_frameMutex);

    if (self->m_frameData) {
        FreeAligned(self->m_frameData);
        self->m_frameData = nullptr;
    }

    self->m_frameReady.store(false);
}

// Video callbacks
void* Video::Lock(void* opaque, void** planes) {
    auto* self = static_cast<Video*>(opaque);

    if (!self)
        return nullptr;

    self->m_frameMutex.lock();

    if (!self->m_frameData) {
        self->m_frameMutex.unlock();
        return nullptr;
    }

    planes[0] = self->m_frameData;

    return self->m_frameData;
}

void Video::Unlock(
    void* opaque,
    void* picture,
    void* const* planes
) {
    auto* self = static_cast<Video*>(opaque);

    if (self)
        self->m_frameMutex.unlock();
}

void Video::Display(void* opaque, void* picture) {
    auto* self = static_cast<Video*>(opaque);

    if (self)
        self->m_frameReady.store(true);
}

// Playback completion callback
void Video::OnEndReached(
    const libvlc_event_t* event,
    void* opaque
) {
    auto* self = static_cast<Video*>(opaque);

    if (self)
        self->m_endReached.store(true);
}

// Main-thread update
void Video::Update() {
    if (!m_endReached.exchange(false))
        return;

    if (m_loop && m_media) {
        libvlc_media_player_stop(m_player);
        Play();
    }
}

// Render video
void Video::Draw(const SDL_Rect* destination) {
    if (!m_renderer)
        return;

    if (m_frameReady.exchange(false)) {
        std::lock_guard<std::mutex> lock(m_frameMutex);

        if (m_frameData && m_frameWidth && m_frameHeight) {
            const int width = static_cast<int>(m_frameWidth);
            const int height = static_cast<int>(m_frameHeight);

            // Recreate texture when video dimensions change.
            if (!m_texture ||
                m_textureWidth != width ||
                m_textureHeight != height) {

                if (m_texture)
                    SDL_DestroyTexture(m_texture);

                m_texture = SDL_CreateTexture(
                    m_renderer,
                    SDL_PIXELFORMAT_RGB888,
                    SDL_TEXTUREACCESS_STREAMING,
                    width,
                    height
                );

                m_textureWidth = m_texture ? width : 0;
                m_textureHeight = m_texture ? height : 0;

                if (!m_texture) {
                    m_error = SDL_GetError();
                    return;
                }
            }

            // Upload decoded frame to SDL texture.
            if (SDL_UpdateTexture(
                m_texture,
                nullptr,
                m_frameData,
                static_cast<int>(m_framePitch)
            ) != 0) {
                m_error = SDL_GetError();
                return;
            }
        }
    }

    if (m_texture) {
        SDL_RenderCopy(
            m_renderer,
            m_texture,
            nullptr,
            destination
        );
    }
}

// Utility
bool Video::IsValid() const {
    return m_renderer && m_instance && m_player;
}

const std::string& Video::GetError() const {
    return m_error;
}

void Video::SetVLCError(const char* fallback) {
    const char* error = libvlc_errmsg();

    m_error = error ? error : fallback;
}

}