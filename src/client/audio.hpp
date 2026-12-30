// made by Tangsang rai
// SNAKE ROYALE — tiny audio manager (raylib audio, one music loop at a time).
//
// The sounds are baked into the binary by tools/embed_assets.py (embedded_assets.cpp); a
// WAV next to the exe in assets/audio is only used as a fallback. Nothing here is required for
// the game to run — if the audio device is missing, every call turns into a no-op.
#pragma once

#include "raylib.h"
#include "embedded_assets.hpp"

#include <cstdlib>
#include <string>
#include <vector>

namespace aud {

enum class Sfx : int {
    Click = 0, Hover, Confirm, Back, Error, Join, Create, Start,
    Eat1, Eat2, Eat3, Death, Kill, Count, Zone, Boost, Total
};

enum class Scene : int { None = 0, Menu, Game };

inline constexpr int kMapTracks = 5;              // one loop per map
inline constexpr int kTrackCount = 1 + kMapTracks; // 0 = title theme, 1..5 = map themes

struct Bank {
    Sound sfx[static_cast<int>(Sfx::Total)]{};
    Music music[kTrackCount]{};
    bool musicOk[kTrackCount]{};
    bool tried = false;   // init() already ran (success or failure)
    bool ready = false;   // audio device + at least one clip usable
    bool muted = false;
    Scene wantScene = Scene::None;
    int wantMap = 0;
    int wantTrack = -1;
    int playingTrack = -1;
    float sfxVolume = 0.8f;
    float musicVolume = 0.45f;
};

inline Bank& bank() {
    static Bank b;
    return b;
}

inline const char* sfxFile(Sfx s) {
    switch (s) {
        case Sfx::Click:   return "sfx_click.wav";
        case Sfx::Hover:   return "sfx_hover.wav";
        case Sfx::Confirm: return "sfx_confirm.wav";
        case Sfx::Back:    return "sfx_back.wav";
        case Sfx::Error:   return "sfx_error.wav";
        case Sfx::Join:    return "sfx_join.wav";
        case Sfx::Create:  return "sfx_create.wav";
        case Sfx::Start:   return "sfx_start.wav";
        case Sfx::Eat1:    return "sfx_eat1.wav";
        case Sfx::Eat2:    return "sfx_eat2.wav";
        case Sfx::Eat3:    return "sfx_eat3.wav";
        case Sfx::Death:   return "sfx_death.wav";
        case Sfx::Kill:    return "sfx_kill.wav";
        case Sfx::Count:   return "sfx_count.wav";
        case Sfx::Zone:    return "sfx_zone.wav";
        case Sfx::Boost:   return "sfx_boost.wav";
        default:           return "";
    }
}

inline const char* trackFile(int track) {
    static const char* names[kTrackCount] = {
        "music_menu.wav", "music_map_0.wav", "music_map_1.wav",
        "music_map_2.wav", "music_map_3.wav", "music_map_4.wav",
    };
    if (track < 0 || track >= kTrackCount) return "";
    return names[track];
}

// Baked blobs stay alive for the stream's lifetime; raylib reads them on refill.
inline std::vector<std::vector<unsigned char>>& embeddedMemory() {
    static std::vector<std::vector<unsigned char>> keep;
    return keep;
}

// Loads a baked sound, or returns a zeroed Sound when the clip is not in the table.
inline Sound soundFromMemory(const char* file) {
    const embasset::Blob* blob = embasset::find(file);
    if (blob == nullptr) return Sound{};
    const std::vector<unsigned char> wav = embasset::decode(*blob);
    if (wav.empty()) return Sound{};
    Wave wave = LoadWaveFromMemory(".wav", wav.data(), static_cast<int>(wav.size()));
    Sound snd = LoadSoundFromWave(wave); // makes its own copy of the samples
    UnloadWave(wave);
    return snd;
}

// Streams a baked music track, or returns a zeroed Music when it is not in the table.
inline Music musicFromMemory(const char* file) {
    const embasset::Blob* blob = embasset::find(file);
    if (blob == nullptr) return Music{};
    embeddedMemory().push_back(embasset::decode(*blob));
    const std::vector<unsigned char>& wav = embeddedMemory().back();
    if (wav.empty()) return Music{};
    return LoadMusicStreamFromMemory(".wav", wav.data(), static_cast<int>(wav.size()));
}

// Looks for the asset next to the exe, one and two folders up (same idea as the fonts).
inline std::string findAsset(const char* dir, const char* file) {
    const std::string d(dir ? dir : "assets/audio");
    const char* prefixes[] = {"", "../", "../../"};
    for (const char* p : prefixes) {
        const std::string path = std::string(p) + d + "/" + file;
        if (FileExists(path.c_str())) return path;
    }
    return {};
}

inline bool init(const char* dir = "assets/audio") {
    Bank& b = bank();
    if (b.tried) return b.ready;
    b.tried = true;

    if (!IsAudioDeviceReady()) InitAudioDevice();
    if (!IsAudioDeviceReady()) return b.ready; // headless / no sound card: stay silent

    for (int i = 0; i < static_cast<int>(Sfx::Total); ++i) {
        const char* file = sfxFile(static_cast<Sfx>(i));
        b.sfx[i] = soundFromMemory(file); // baked into the exe
        if (!IsSoundReady(b.sfx[i])) {
            const std::string path = findAsset(dir, file); // fallback: a WAV on disk
            if (!path.empty()) b.sfx[i] = LoadSound(path.c_str());
        }
        if (IsSoundReady(b.sfx[i])) SetSoundVolume(b.sfx[i], b.sfxVolume);
    }

    for (int t = 0; t < kTrackCount; ++t) {
        const char* file = trackFile(t);
        b.music[t] = musicFromMemory(file); // baked into the exe
        if (!IsMusicReady(b.music[t])) {
            const std::string m = findAsset(dir, file); // fallback: a WAV on disk
            if (!m.empty()) b.music[t] = LoadMusicStream(m.c_str());
        }
        b.musicOk[t] = IsMusicReady(b.music[t]);
        if (b.musicOk[t]) {
            b.music[t].looping = true;
            SetMusicVolume(b.music[t], b.musicVolume);
        }
    }

    b.ready = b.musicOk[0] || IsSoundReady(b.sfx[static_cast<int>(Sfx::Click)]);
    return b.ready;
}

inline void shutdown() {
    Bank& b = bank();
    if (!b.tried || !IsAudioDeviceReady()) return;
    for (int i = 0; i < static_cast<int>(Sfx::Total); ++i) {
        if (IsSoundReady(b.sfx[i])) UnloadSound(b.sfx[i]);
    }
    for (int t = 0; t < kTrackCount; ++t) {
        if (b.musicOk[t]) UnloadMusicStream(b.music[t]);
    }
    CloseAudioDevice();
    b.tried = false;
    b.ready = false;
    b.playingTrack = -1;
}

inline void play(Sfx s, float pitch = 1.0f, float volume = 1.0f) {
    Bank& b = bank();
    if (!b.ready || b.muted) return;
    Sound& snd = b.sfx[static_cast<int>(s)];
    if (!IsSoundReady(snd)) return;
    SetSoundVolume(snd, b.sfxVolume * volume);
    SetSoundPitch(snd, pitch);
    PlaySound(snd);
}

// Picks one of three different pickup bubbles and nudges the pitch each time, so a long
// feeding streak never sounds like a single sample on repeat.
inline void playEat() {
    const int variant = std::rand() % 3;
    const float jitter = 0.94f + 0.14f * (static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX));
    play(static_cast<Sfx>(static_cast<int>(Sfx::Eat1) + variant), jitter, 0.9f);
}

// The title theme scores the menu, lobby and results; each map brings its own loop.
inline void setScene(Scene scene, int mapIndex = 0) {
    Bank& b = bank();
    b.wantScene = scene;
    b.wantMap = mapIndex;
    if (scene == Scene::Game) {
        int map = mapIndex % kMapTracks;
        if (map < 0) map += kMapTracks;
        b.wantTrack = 1 + map;
    } else {
        b.wantTrack = (scene == Scene::Menu) ? 0 : -1;
    }
}

inline void setVolume(float sfx, float music) {
    Bank& b = bank();
    b.sfxVolume = sfx;
    b.musicVolume = music;
    if (!b.ready) return;
    for (int i = 0; i < static_cast<int>(Sfx::Total); ++i) {
        if (IsSoundReady(b.sfx[i])) SetSoundVolume(b.sfx[i], sfx);
    }
    for (int t = 0; t < kTrackCount; ++t) {
        if (b.musicOk[t]) SetMusicVolume(b.music[t], music);
    }
}

inline void toggleMute() {
    Bank& b = bank();
    b.muted = !b.muted;
    if (!b.ready) return;
    for (int t = 0; t < kTrackCount; ++t) {
        if (b.musicOk[t]) SetMusicVolume(b.music[t], b.muted ? 0.0f : b.musicVolume);
    }
}

inline bool muted() { return bank().muted; }

// Call once per frame: swaps loops when the scene/map changes and streams the track.
inline void update() {
    Bank& b = bank();
    if (!b.ready) return;

    if (b.wantTrack != b.playingTrack) {
        if (b.playingTrack >= 0 && b.musicOk[b.playingTrack]) StopMusicStream(b.music[b.playingTrack]);
        b.playingTrack = (b.wantTrack >= 0 && b.musicOk[b.wantTrack]) ? b.wantTrack : -1;
        if (b.playingTrack >= 0) {
            SeekMusicStream(b.music[b.playingTrack], 0.0f);
            PlayMusicStream(b.music[b.playingTrack]);
        }
    }
    if (b.playingTrack >= 0) UpdateMusicStream(b.music[b.playingTrack]);
}

} // namespace aud
