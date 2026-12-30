// made by Tangsang rai
// SNAKE ROYALE — tiny persistent player profile (name, skin, map, volumes).
//
// Header-only, no dependencies beyond raylib for the exe path. The file is a flat
// "key=value" text file called coil_profile.cfg and lives next to the game binary
// (or in the working directory when that is writable and already holds one).
#pragma once

#include "raylib.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace profile {

struct Data {
    std::string name;      // empty means "never set" -> the welcome popup will ask
    int skin{0};
    int map{-1};           // -1 = pick a random map on launch
    float music{0.45f};
    float sfx{0.8f};
    bool muted{false};
    bool shake{true};
};

inline const char* kFileName = "coil_profile.cfg";

inline std::string joinPath(const std::string& dir, const char* file) {
    if (dir.empty()) return std::string(file);
    const char last = dir.back();
    if (last == '/' || last == '\\') return dir + file;
    return dir + "/" + file;
}

// Where the profile is read from / written to. Existing files win so a profile that was
// saved in the project root keeps being used when the exe is launched from .build/.
inline std::string resolvePath() {
    const std::string exeDir = GetApplicationDirectory();
    const std::string candidates[] = {
        std::string("./") + kFileName,
        joinPath(exeDir, kFileName),
        std::string("../") + kFileName,
        std::string("../../") + kFileName,
    };
    for (const std::string& c : candidates) {
        if (FileExists(c.c_str())) return c;
    }
    // Nothing yet: write next to the executable (always writable on Windows/Linux user installs).
    if (!exeDir.empty()) return joinPath(exeDir, kFileName);
    return std::string(kFileName);
}

inline void trim(std::string& s) {
    std::size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
    std::size_t b = s.size();
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
    s = s.substr(a, b - a);
}

// Names are shown in the HUD, the kill feed and the lobby, so keep them printable ASCII
// and short. Empty result means "no name yet".
inline std::string cleanName(const std::string& raw) {
    std::string out;
    for (char c : raw) {
        if (c < 32 || c > 126) continue;
        out.push_back(c);
        if (out.size() >= 14) break;
    }
    trim(out);
    return out;
}

inline Data load() {
    Data d{};
    const std::string path = resolvePath();
    FILE* f = std::fopen(path.c_str(), "rb");
    if (f == nullptr) return d;
    char line[256];
    while (std::fgets(line, sizeof(line), f) != nullptr) {
        std::string s(line);
        const std::size_t eq = s.find('=');
        if (eq == std::string::npos) continue;
        std::string key = s.substr(0, eq);
        std::string val = s.substr(eq + 1);
        trim(key);
        trim(val);
        if (key == "name") d.name = cleanName(val);
        else if (key == "skin") d.skin = std::atoi(val.c_str());
        else if (key == "map") d.map = std::atoi(val.c_str());
        else if (key == "music") d.music = static_cast<float>(std::atof(val.c_str()));
        else if (key == "sfx") d.sfx = static_cast<float>(std::atof(val.c_str()));
        else if (key == "muted") d.muted = (val == "1");
        else if (key == "shake") d.shake = (val != "0");
    }
    std::fclose(f);
    if (d.music < 0.0f) d.music = 0.0f;
    if (d.music > 1.0f) d.music = 1.0f;
    if (d.sfx < 0.0f) d.sfx = 0.0f;
    if (d.sfx > 1.0f) d.sfx = 1.0f;
    return d;
}

inline bool save(const Data& d) {
    const std::string path = resolvePath();
    FILE* f = std::fopen(path.c_str(), "wb");
    if (f == nullptr) return false;
    std::fprintf(f, "name=%s\n", d.name.c_str());
    std::fprintf(f, "skin=%d\n", d.skin);
    std::fprintf(f, "map=%d\n", d.map);
    std::fprintf(f, "music=%.3f\n", d.music);
    std::fprintf(f, "sfx=%.3f\n", d.sfx);
    std::fprintf(f, "muted=%d\n", d.muted ? 1 : 0);
    std::fprintf(f, "shake=%d\n", d.shake ? 1 : 0);
    std::fclose(f);
    return true;
}

} // namespace profile
