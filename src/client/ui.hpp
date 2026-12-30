// made by Tangsang rai
#pragma once

// SNAKE ROYALE — client typography & widget kit.
// A tiny, self-contained UI layer on top of raylib: font loading with graceful fallbacks,
// aligned/outlined/gradient text, soft-shadow panels, chunky buttons, pills and keycaps.

#include "raylib.h"
#include "embedded_assets.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

namespace ui {

// --- Virtual-pixel scale ----------------------------------------------------------------
// The whole UI is authored for a 1280x720 canvas. `gScale` is set once per frame to the
// factor that canvas is stretched by to fill the real window, and the UI block draws inside
// an rlScalef() of that factor — so every widget below keeps working in authored pixels.
// Anything that bypasses the render matrix (scissor rects, mouse coordinates) has to be
// converted by hand: use clipBegin() and mouse().
inline float gScale = 1.0f;

// Mouse position in the same virtual pixels the UI draws in.
inline Vector2 mouse() {
    const Vector2 m = GetMousePosition();
    return {m.x / gScale, m.y / gScale};
}

// Scissor in virtual pixels (raylib's scissor is raw framebuffer pixels, so it needs the scale).
inline void clipBegin(float x, float y, float w, float h) {
    BeginScissorMode(static_cast<int>(std::floor(x * gScale)), static_cast<int>(std::floor(y * gScale)),
                     static_cast<int>(std::ceil(w * gScale)), static_cast<int>(std::ceil(h * gScale)));
}

// --- Colour helpers ---------------------------------------------------------------------
inline Color alpha(Color c, float a) noexcept {
    c.a = static_cast<unsigned char>(std::clamp(a, 0.0f, 1.0f) * 255.0f);
    return c;
}

inline Color mix(Color a, Color b, float t) noexcept {
    t = std::clamp(t, 0.0f, 1.0f);
    return Color{static_cast<unsigned char>(a.r + (b.r - a.r) * t),
                 static_cast<unsigned char>(a.g + (b.g - a.g) * t),
                 static_cast<unsigned char>(a.b + (b.b - a.b) * t),
                 static_cast<unsigned char>(a.a + (b.a - a.a) * t)};
}

inline Color fade(Color c, float amount) noexcept { return mix(c, Color{0, 0, 0, c.a}, amount); }
inline Color lift(Color c, float amount) noexcept { return mix(c, Color{255, 255, 255, c.a}, amount); }

// --- Fonts -------------------------------------------------------------------------------
struct Fonts {
    Font display{}; // Titan One  — logo, banners, big numbers
    Font ui{};      // Poppins Medium
    Font uiSemi{};  // Poppins SemiBold
    Font uiBold{};  // Poppins Bold
    Font mono{};    // Space Mono Bold — tabular digits
    bool ready{false};
};

inline Fonts g{};

inline std::vector<int> defaultCodepoints() {
    std::vector<int> cps;
    cps.reserve(160);
    for (int c = 32; c <= 126; ++c) cps.push_back(c);
    for (int c : {0x00B7, 0x2014, 0x2013, 0x2022, 0x2026, 0x2192, 0x00D7, 0x2713, 0x2715}) cps.push_back(c);
    return cps;
}

// "assets/fonts/Ui-Poppins-Bold.ttf" -> "Ui-Poppins-Bold.ttf".
inline const char* baseName(const char* path) {
    if (path == nullptr) return "";
    const char* slash = std::strrchr(path, '/');
    return slash != nullptr ? slash + 1 : path;
}

// Loads the first usable font: a baked copy first (the exe carries the whole family), then a
// real file, then a Windows system font. Falls back to raylib's built-in font last.
inline Font loadFirst(std::initializer_list<const char*> candidates, int baseSize, const std::vector<int>& cps) {
    for (const char* path : candidates) {
        if (path == nullptr) continue;
        const std::vector<unsigned char> baked = embasset::decodeNamed(baseName(path));
        Font f{};
        if (!baked.empty()) {
            f = LoadFontFromMemory(".ttf", baked.data(), static_cast<int>(baked.size()), baseSize,
                                   const_cast<int*>(cps.data()), static_cast<int>(cps.size()));
        } else if (FileExists(path)) {
            f = LoadFontEx(path, baseSize, const_cast<int*>(cps.data()), static_cast<int>(cps.size()));
        } else {
            continue;
        }
        if (f.texture.id != 0 && f.glyphCount > 0) {
            SetTextureFilter(f.texture, TEXTURE_FILTER_BILINEAR);
            return f;
        }
    }
    return GetFontDefault();
}

inline void loadFonts(const char* assetDir = "assets/fonts") {
    const std::vector<int> cps = defaultCodepoints();

    // The client may be launched from the project root or from .build/ — try both.
    const std::string dirs[] = {std::string(assetDir), std::string("../") + assetDir, std::string("../../") + assetDir};
    // No .ttf on disk (the shipped installer does not carry any) must NOT leave the candidate
    // empty: loadFirst() looks the baked copy up by bare file name, so hand it that name and
    // the font inside the exe is used instead of a Windows system font.
    auto find = [&](const std::string& file) -> std::string {
        for (const std::string& d : dirs) {
            const std::string full = d + "/" + file;
            if (FileExists(full.c_str())) return full;
        }
        return file;
    };
    auto sys = [](const char* file) { return std::string("C:/Windows/Fonts/") + file; };

    const std::string display = find("Display-TitanOne.ttf");
    const std::string poppinsM = find("Ui-Poppins-Medium.ttf");
    const std::string poppinsS = find("Ui-Poppins-SemiBold.ttf");
    const std::string poppinsB = find("Ui-Poppins-Bold.ttf");
    const std::string monoFile = find("Mono-SpaceMono-Bold.ttf");

    const std::string sDisplay = sys("ARLRDBD.TTF");
    const std::string sSemi = sys("segoeuib.ttf");
    const std::string sMono = sys("consolab.ttf");

    g.display = loadFirst({display.c_str(), sDisplay.c_str(), sSemi.c_str()}, 96, cps);
    g.ui = loadFirst({poppinsM.c_str(), sSemi.c_str()}, 48, cps);
    g.uiSemi = loadFirst({poppinsS.c_str(), sSemi.c_str()}, 48, cps);
    g.uiBold = loadFirst({poppinsB.c_str(), sSemi.c_str()}, 48, cps);
    g.mono = loadFirst({monoFile.c_str(), sMono.c_str()}, 40, cps);
    g.ready = true;
}

inline void unloadFonts() {
    if (!g.ready) return;
    Font all[] = {g.display, g.ui, g.uiSemi, g.uiBold, g.mono};
    for (Font& f : all) {
        if (f.texture.id != 0 && f.texture.id != GetFontDefault().texture.id) UnloadFont(f);
    }
    g.ready = false;
}

// --- Text ---------------------------------------------------------------------------------
enum class Align { Left, Center, Right };

// --- Sound hooks -------------------------------------------------------------------------
// The client sets these; every widget reports clicks and hover changes through them.
inline void (*onClickSound)() = nullptr;
inline void (*onHoverSound)() = nullptr;
inline int hoverWidgetId = 0;
inline bool gKeyboardMode = false; // true while the user is driving the menus with keys

inline void reportHover(int id, bool hover) {
    if (gKeyboardMode) return; // keyboard owns the highlight: the resting cursor must stay quiet
    if (hover) {
        if (hoverWidgetId != id) {
            hoverWidgetId = id;
            if (onHoverSound) onHoverSound();
        }
    } else if (hoverWidgetId == id) {
        hoverWidgetId = 0;
    }
}
inline int widgetId(Rectangle r) noexcept {
    return static_cast<int>(r.x * 3.0f) * 73856093 ^ static_cast<int>(r.y * 3.0f) * 19349663 ^
           static_cast<int>(r.width) * 83492791;
}

// --- Keyboard focus ----------------------------------------------------------------------
// Every interactive widget registers itself while it draws. Arrow keys then hop between the
// registered rects by on-screen position, and Enter/Space presses the focused one.
// Using the keyboard flips the whole UI into "keyboard mode": the mouse hover highlight and
// its blip are suppressed until the mouse actually moves or clicks again. That is what used to
// leave a button stuck under the cursor and machine-gun the hover sound.
struct Focusable {
    int id;
    Rectangle rect;
};

inline std::vector<Focusable> gFocusThisFrame;
inline std::vector<Focusable> gFocusPrevFrame;
inline int gFocusId = 0;

// Call once per frame BEFORE widgets draw / before arrow keys are read.
inline void focusBeginFrame() {
    gFocusThisFrame.clear();
    const Vector2 md = GetMouseDelta();
    if (md.x != 0.0f || md.y != 0.0f || IsMouseButtonPressed(MOUSE_BUTTON_LEFT) ||
        IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
        gKeyboardMode = false;
    }
}

// Call once per frame AFTER everything has drawn.
inline void focusEndFrame() { gFocusPrevFrame = gFocusThisFrame; }

inline void focusAdd(int id, Rectangle r) { gFocusThisFrame.push_back({id, r}); }
inline bool isFocused(int id) noexcept { return gKeyboardMode && gFocusId == id; }

// Move the focus one step in direction (dx, dy) — one of them is +-1, the other 0.
// Returns true when the focus actually changed (the caller plays the blip once).
inline bool focusMove(int dx, int dy) {
    const std::vector<Focusable>& list = gFocusPrevFrame;
    if (list.empty()) return false;

    const Focusable* cur = nullptr;
    for (const Focusable& f : list) {
        if (f.id == gFocusId) { cur = &f; break; }
    }
    if (cur == nullptr) {
        // Nothing focused yet on this screen: start at the top-most registered widget.
        const Focusable* top = &list.front();
        for (const Focusable& f : list) {
            if (f.rect.y < top->rect.y) top = &f;
        }
        gFocusId = top->id;
        gKeyboardMode = true;
        hoverWidgetId = 0;
        return true;
    }

    const Vector2 cc{cur->rect.x + cur->rect.width * 0.5f, cur->rect.y + cur->rect.height * 0.5f};
    const Focusable* best = nullptr;
    float bestScore = 0.0f;
    for (const Focusable& f : list) {
        if (f.id == gFocusId) continue;
        const Vector2 fc{f.rect.x + f.rect.width * 0.5f, f.rect.y + f.rect.height * 0.5f};
        const float ddx = fc.x - cc.x;
        const float ddy = fc.y - cc.y;
        const float along = (dx != 0) ? ddx * dx : ddy * dy;
        if (along <= 1.0f) continue;                      // not in the pressed direction
        const float off = (dx != 0) ? std::fabs(ddy) : std::fabs(ddx);
        const float score = along + off * 2.5f;           // strongly prefer the same row / column
        if (best == nullptr || score < bestScore) {
            best = &f;
            bestScore = score;
        }
    }
    if (best == nullptr) return false;
    gFocusId = best->id;
    gKeyboardMode = true;
    hoverWidgetId = 0;
    return true;
}

// Bright focus ring shared by every focusable widget.
inline void focusRing(Rectangle r, float roundness, int segments) {
    DrawRectangleRoundedLines({r.x - 3.0f, r.y - 3.0f, r.width + 6.0f, r.height + 6.0f}, roundness, segments, 2.4f,
                              Color{125, 211, 252, 245});
    DrawRectangleRoundedLines({r.x - 6.0f, r.y - 6.0f, r.width + 12.0f, r.height + 12.0f}, roundness, segments, 1.0f,
                              Color{125, 211, 252, 70});
}

inline bool confirmKey() {
    return IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_SPACE);
}

inline Vector2 measure(const Font& font, const std::string& text, float size, float spacing = 0.0f) {
    return MeasureTextEx(font, text.c_str(), size, spacing);
}

inline float alignOffset(float width, Align align) noexcept {
    if (align == Align::Center) return -width * 0.5f;
    if (align == Align::Right) return -width;
    return 0.0f;
}

inline void text(const Font& font, const std::string& s, float x, float y, float size, Color color,
                 float spacing = 0.0f, Align align = Align::Left) {
    const Vector2 m = measure(font, s, size, spacing);
    DrawTextEx(font, s.c_str(), {std::round(x + alignOffset(m.x, align)), std::round(y)}, size, spacing, color);
}

// Text with a soft drop shadow — used for anything sitting on top of the arena.
inline void textShadow(const Font& font, const std::string& s, float x, float y, float size, Color color,
                       Color shadow, float spacing = 0.0f, Align align = Align::Left, float offset = 2.0f) {
    const Vector2 m = measure(font, s, size, spacing);
    const float px = std::round(x + alignOffset(m.x, align));
    DrawTextEx(font, s.c_str(), {px, std::round(y) + offset}, size, spacing, shadow);
    DrawTextEx(font, s.c_str(), {px, std::round(y)}, size, spacing, color);
}

// Chunky cartoon outline text (8-way ring + drop) — for titles and floating labels.
inline void textOutlined(const Font& font, const std::string& s, float x, float y, float size, Color fill,
                         Color outline, float thickness = 3.0f, Align align = Align::Left, float spacing = 0.0f) {
    const Vector2 m = measure(font, s, size, spacing);
    const float px = std::round(x + alignOffset(m.x, align));
    const float py = std::round(y);
    const float t = std::max(1.0f, thickness);
    for (int i = 0; i < 8; ++i) {
        const float a = static_cast<float>(i) * (2.0f * PI / 8.0f);
        DrawTextEx(font, s.c_str(), {px + std::cos(a) * t, py + std::sin(a) * t}, size, spacing, outline);
    }
    DrawTextEx(font, s.c_str(), {px, py + t + 1.0f}, size, spacing, outline);
    DrawTextEx(font, s.c_str(), {px, py}, size, spacing, fill);
}

// Vertical gradient fill by clipping the glyphs into bands (screen-space, so call it outside BeginMode2D).
//
// Every band costs a scissor switch (which flushes the render batch) AND a full re-draw of
// the string, so the count is derived from the measured glyph height rather than fixed at
// 12: a 24 px heading needs ~5 bands, not 12, and reads exactly the same.
inline void textGradient(const Font& font, const std::string& s, float x, float y, float size, Color top,
                         Color bottom, float spacing = 0.0f, Align align = Align::Left, int bands = 0) {
    const Vector2 m = measure(font, s, size, spacing);
    const float px = std::round(x + alignOffset(m.x, align));
    const float py = std::round(y);
    const float h = m.y;
    if (h <= 0.0f) return;
    const int want = (bands > 0) ? bands : static_cast<int>(std::clamp(h / 5.0f, 3.0f, 12.0f));
    const int n = std::max(1, std::min(want, static_cast<int>(h)));
    for (int i = 0; i < n; ++i) {
        const float t0 = static_cast<float>(i) / static_cast<float>(n);
        const float t1 = static_cast<float>(i + 1) / static_cast<float>(n);
        clipBegin(px - 2.0f, py + h * t0, m.x + 4.0f, std::ceil(h * (t1 - t0)) + 1.0f);
        DrawTextEx(font, s.c_str(), {px, py}, size, spacing, mix(top, bottom, (t0 + t1) * 0.5f));
        EndScissorMode();
    }
}

// --- Shapes -------------------------------------------------------------------------------
// Rounded rectangle filled with a vertical gradient.
//
// NOTE: the bands need one scissor switch each, and a scissor switch flushes raylib's render
// batch. Chunkier bands therefore mean far fewer batch flushes per frame, so each band is at
// least 4 px tall (a 60 px button drops from 28 bands to 15, a 98 px card from 28 to 24) —
// the gradient still reads as smooth, but the UI stops paying ~340 batch flushes per menu.
inline void roundedGradient(Rectangle r, float roundness, int segments, Color top, Color bottom, int bands = 0) {
    if (r.width <= 0.0f || r.height <= 0.0f) return;
    const int want = (bands > 0) ? bands
                                 : static_cast<int>(std::clamp(r.height / 4.0f, 2.0f, 28.0f));
    const int n = std::max(1, std::min(want, static_cast<int>(r.height)));

    DrawRectangleRounded(r, roundness, segments, bottom);
    for (int i = 0; i < n; ++i) {
        const float t0 = static_cast<float>(i) / static_cast<float>(n);
        const float t1 = static_cast<float>(i + 1) / static_cast<float>(n);
        clipBegin(r.x, r.y + r.height * t0, std::ceil(r.width), std::ceil(r.height * (t1 - t0)) + 1.0f);
        DrawRectangleRounded(r, roundness, segments, mix(top, bottom, (t0 + t1) * 0.5f));
        EndScissorMode();
    }
}

// Soft multi-layer drop shadow.
inline void shadow(Rectangle r, float roundness, int segments, float spread = 6.0f, float strength = 0.35f) {
    // Soft stacked shadow: a dozen thin layers with a quadratic alpha falloff read as a
    // blur. The old 3-layer version drew three hard steps that were obvious under a panel
    // that sits off the screen edge (the menu dock now does).
    const int layers = 14;
    for (int i = layers; i >= 1; --i) {
        const float t = static_cast<float>(i) / static_cast<float>(layers); // 1 = outermost
        const float s = spread * (0.35f + 1.15f * t);
        const float falloff = (1.0f - t) * (1.0f - t);
        const float a = strength * 255.0f * falloff * 0.34f;
        if (a < 1.0f) continue;
        DrawRectangleRounded({r.x - s * 0.35f, r.y + s, r.width + s * 0.7f, r.height + s * 0.4f}, roundness, segments,
                             Color{0, 0, 0, static_cast<unsigned char>(a)});
    }
}

// Same layered falloff as shadow(), but for round widgets: a rect shadow under a circle is
// a square with a bite taken out of the corners, which is exactly what the settings gear was
// sitting on. `radius` is the disc's own radius, so the shadow hugs it.
inline void shadowCircle(Vector2 center, float radius, float spread = 8.0f, float strength = 0.45f) {
    const int layers = 14;
    for (int i = layers; i >= 1; --i) {
        const float t = static_cast<float>(i) / static_cast<float>(layers); // 1 = outermost
        const float s = spread * (0.35f + 1.15f * t);
        const float falloff = (1.0f - t) * (1.0f - t);
        const float a = strength * 255.0f * falloff * 0.34f;
        if (a < 1.0f) continue;
        DrawCircleV({center.x, center.y + s * 0.55f}, radius + s * 0.5f, Color{0, 0, 0, static_cast<unsigned char>(a)});
    }
}

// Glass panel: soft shadow, vertical gradient body, hairline border and a top highlight.
inline void panel(Rectangle r, float roundness = 0.14f, int segments = 12, Color top = Color{22, 32, 56, 232},
                  Color bottom = Color{10, 17, 32, 238}, Color border = Color{255, 255, 255, 60}) {
    shadow(r, roundness, segments, 10.0f, 0.55f);
    roundedGradient(r, roundness, segments, top, bottom);
    DrawRectangleRoundedLines(r, roundness, segments, 1.6f, border);
    // Top hairline highlight
    const float inset = r.width * 0.06f;
    DrawRectangleRounded({r.x + inset, r.y + 2.0f, r.width - inset * 2.0f, 2.0f}, 1.0f, 2, Color{255, 255, 255, 26});
}

// Small rounded label ("pill").
inline void pill(Rectangle r, Color face, Color border = Color{255, 255, 255, 40}, float roundness = 0.5f) {
    DrawRectangleRounded(r, roundness, 8, face);
    if (border.a > 0) DrawRectangleRoundedLines(r, roundness, 8, 1.4f, border);
}

// Simple text field: click to focus, type to append, backspace to delete.
// `focusId`/`id` let a screen manage several fields; `blink` is a 0..1 caret phase.
inline bool textField(Rectangle r, std::string& value, int id, int& focusId, std::size_t maxLen,
                      const char* placeholder, float blink) {
    const bool hover = CheckCollisionPointRec(mouse(), r);
    if (hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) focusId = id;
    const bool focused = focusId == id;

    if (focused) {
        int ch = 0;
        while ((ch = GetCharPressed()) > 0) {
            if (ch >= 32 && ch < 127 && value.size() < maxLen) value.push_back(static_cast<char>(ch));
        }
        if (IsKeyPressed(KEY_BACKSPACE) && !value.empty()) value.pop_back();
    }

    DrawRectangleRounded(r, 0.28f, 8, Color{10, 17, 32, 225});
    DrawRectangleRoundedLines(r, 0.28f, 8, focused ? 2.0f : 1.2f,
                              focused ? Color{96, 165, 250, 220} : Color{255, 255, 255, 42});

    const float fs = r.height * 0.46f;
    const bool empty = value.empty();
    const std::string shown = empty ? std::string(placeholder ? placeholder : "") : value;
    const Color col = empty ? Color{100, 116, 139, 220} : Color{226, 232, 240, 255};
    const Vector2 tm = measure(g.ui, shown, fs, 0.3f);
    text(g.ui, shown, r.x + 12.0f, r.y + (r.height - tm.y) * 0.5f, fs, col, 0.3f);

    if (focused && blink > 0.5f) {
        const float caretX = r.x + 12.0f + measure(g.ui, value, fs, 0.3f).x;
        DrawRectangle(static_cast<int>(caretX), static_cast<int>(r.y + r.height * 0.22f), 2,
                      static_cast<int>(r.height * 0.56f), Color{96, 165, 250, 230});
    }
    return focused;
}

// Keycap hint, e.g. [SPACE].
inline void keycap(float x, float y, const std::string& key, float h = 22.0f) {
    const float size = h * 0.56f;
    const Vector2 m = measure(g.uiSemi, key, size, 0.5f);
    const Rectangle r{x, y, m.x + h * 0.62f, h};
    DrawRectangleRounded({r.x, r.y + 2.0f, r.width, r.height}, 0.32f, 6, Color{0, 0, 0, 120});
    DrawRectangleRounded(r, 0.32f, 6, Color{241, 245, 249, 245});
    DrawRectangleRoundedLines(r, 0.32f, 6, 1.0f, Color{148, 163, 184, 255});
    text(g.uiSemi, key, r.x + r.width * 0.5f, r.y + (h - m.y) * 0.5f - 0.5f, size, Color{30, 41, 59, 255}, 0.5f,
         Align::Center);
}

// --- Buttons ------------------------------------------------------------------------------
struct ButtonStyle {
    Color top{253, 224, 71, 255};
    Color bottom{217, 119, 6, 255};
    Color lip{166, 88, 4, 255};
    Color text{28, 25, 23, 255};
    bool outlined{true};
};

// Chunky, springy button. Returns true on the frame it is clicked.
inline bool button(Rectangle r, const std::string& label, float fontSize, const ButtonStyle& style,
                   bool enabled = true, const Font* fontOverride = nullptr) {
    const Font& f = fontOverride ? *fontOverride : g.uiBold;
    const int id = widgetId(r);
    if (enabled) focusAdd(id, r);
    const bool focused = enabled && isFocused(id);
    const Vector2 mp = ui::mouse();
    const bool hover = enabled && !gKeyboardMode && CheckCollisionPointRec(mp, r);
    const bool down = hover && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    const bool mouseClick = hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
    const bool keyClick = focused && confirmKey();
    const bool clicked = mouseClick || keyClick;
    const bool lit = hover || focused;
    reportHover(id, hover);
    if (clicked && onClickSound) onClickSound();

    const float lipH = down ? 2.0f : 5.0f;
    const float liftY = (!down && lit) ? -1.5f : 0.0f;
    const Rectangle face{r.x, r.y + liftY + (down ? 3.0f : 0.0f), r.width, r.height};

    // Lip (3D underside) + soft shadow
    DrawRectangleRounded({r.x, r.y + lipH + 3.0f, r.width, r.height}, 0.34f, 12, alpha(style.lip, 0.55f));
    DrawRectangleRounded({r.x, r.y + lipH, r.width, r.height}, 0.34f, 12, enabled ? style.lip : Color{25, 34, 52, 255});

    // Face with vertical gradient
    const Color top = !enabled ? Color{40, 52, 76, 255} : (lit ? lift(style.top, 0.10f) : style.top);
    const Color bottom = !enabled ? Color{30, 40, 60, 255} : (lit ? lift(style.bottom, 0.08f) : style.bottom);
    roundedGradient(face, 0.34f, 12, top, bottom);

    // Glossy top highlight
    const Rectangle gloss{face.x + 6.0f, face.y + 3.0f, face.width - 12.0f, face.height * 0.42f};
    DrawRectangleRounded(gloss, 0.45f, 10, Color{255, 255, 255, static_cast<unsigned char>(enabled ? 38 : 16)});

    if (style.outlined) {
        DrawRectangleRoundedLines(face, 0.34f, 12, 2.2f, enabled ? Color{16, 24, 40, 210} : Color{255, 255, 255, 45});
    }
    if (focused) {
        focusRing(face, 0.34f, 12);
        // Small pointer so keyboard focus reads at a glance.
        const float my = face.y + face.height * 0.5f;
        DrawTriangle({face.x - 10.0f, my + 7.0f}, {face.x - 10.0f, my - 7.0f}, {face.x - 1.0f, my}, Color{125, 211, 252, 255});
    }

    const Vector2 m = measure(f, label, fontSize, 0.6f);
    const Color txt = enabled ? style.text : Color{148, 163, 184, 255};
    // Label shadow for extra punch
    DrawTextEx(f, label.c_str(), {std::round(face.x + (face.width - m.x) * 0.5f), std::round(face.y + (face.height - m.y) * 0.5f) + 1.2f},
               fontSize, 0.6f, alpha(style.text, 0.35f));
    DrawTextEx(f, label.c_str(), {std::round(face.x + (face.width - m.x) * 0.5f), std::round(face.y + (face.height - m.y) * 0.5f)},
               fontSize, 0.6f, txt);
    return clicked;
}

// Segmented toggle (one option highlighted). Returns the clicked index, or -1.
inline int segmented(Rectangle r, const std::vector<std::string>& options, int selected, float fontSize = 17.0f) {
    const int count = static_cast<int>(options.size());
    if (count <= 0) return -1;
    const float segW = r.width / static_cast<float>(count);
    const Vector2 mp = ui::mouse();

    DrawRectangleRounded(r, 0.5f, 14, Color{8, 14, 26, 210});
    DrawRectangleRoundedLines(r, 0.5f, 14, 1.2f, Color{255, 255, 255, 32});

    int clicked = -1;
    for (int i = 0; i < count; ++i) {
        const Rectangle seg{r.x + segW * static_cast<float>(i) + 3.0f, r.y + 3.0f, segW - 6.0f, r.height - 6.0f};
        const int id = widgetId(seg);
        focusAdd(id, seg);
        const bool active = (i == selected);
        const bool focused = isFocused(id);
        const bool hover = !gKeyboardMode && CheckCollisionPointRec(mp, seg);
        reportHover(id, hover);
        if ((hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) || (focused && confirmKey())) {
            clicked = i;
            if (onClickSound) onClickSound();
        }

        if (active) {
            roundedGradient(seg, 0.5f, 10, Color{56, 189, 248, 255}, Color{2, 132, 199, 255});
            DrawRectangleRoundedLines(seg, 0.5f, 10, 1.2f, Color{186, 230, 253, 150});
        } else if (hover || focused) {
            DrawRectangleRounded(seg, 0.5f, 10, Color{255, 255, 255, 18});
        }
        if (focused) {
            DrawRectangleRoundedLines({seg.x - 2.0f, seg.y - 2.0f, seg.width + 4.0f, seg.height + 4.0f}, 0.5f, 10, 2.4f,
                                      Color{125, 211, 252, 245});
        }

        const Vector2 m = measure(g.uiSemi, options[static_cast<std::size_t>(i)], fontSize, 0.4f);
        const Color col = active ? Color{4, 16, 31, 255} : Color{203, 213, 225, 255};
        text(g.uiSemi, options[static_cast<std::size_t>(i)], seg.x + seg.width * 0.5f,
             seg.y + (seg.height - m.y) * 0.5f, fontSize, col, 0.4f, Align::Center);
    }
    return clicked;
}

// --- Sliders & toggles --------------------------------------------------------------------
// Horizontal volume slider. Drag with the mouse (the grab zone is taller than the track) or
// nudge it with the arrow keys once it has keyboard focus. Returns true while changing.
inline bool slider(Rectangle r, float& value, int id, float minV = 0.0f, float maxV = 1.0f) {
    focusAdd(id, r);
    const bool focused = isFocused(id);
    const Vector2 mp = ui::mouse();
    const Rectangle grab{r.x - 10.0f, r.y - 10.0f, r.width + 20.0f, r.height + 20.0f};
    const bool hover = !gKeyboardMode && CheckCollisionPointRec(mp, grab);
    reportHover(id, hover);

    bool changed = false;
    if ((hover || focused) && IsMouseButtonDown(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(mp, grab)) {
        const float t = std::clamp((mp.x - r.x) / std::max(1.0f, r.width), 0.0f, 1.0f);
        const float next = minV + (maxV - minV) * t;
        if (std::fabs(next - value) > 1e-4f) changed = true;
        value = next;
        gKeyboardMode = false;
    } else if (focused) {
        const float step = (maxV - minV) * 0.05f;
        if (IsKeyPressed(KEY_LEFT)) { value -= step; changed = true; }
        if (IsKeyPressed(KEY_RIGHT)) { value += step; changed = true; }
    }
    value = std::clamp(value, minV, maxV);

    const float t = (maxV > minV) ? (value - minV) / (maxV - minV) : 0.0f;
    const float trackH = 10.0f;
    const Rectangle track{r.x, r.y + (r.height - trackH) * 0.5f, r.width, trackH};
    DrawRectangleRounded({track.x, track.y + 1.0f, track.width, track.height + 1.0f}, 0.5f, 8, Color{0, 0, 0, 120});
    DrawRectangleRounded(track, 0.5f, 8, Color{15, 23, 42, 235});
    if (t > 0.001f) {
        const Rectangle fill{track.x, track.y, std::max(trackH, track.width * t), track.height};
        roundedGradient(fill, 0.5f, 8, Color{125, 211, 252, 255}, Color{2, 132, 199, 255});
    }

    const float kx = r.x + r.width * t;
    const float ky = r.y + r.height * 0.5f;
    const float kr = (hover || focused) ? 9.5f : 8.5f;
    DrawCircleV({kx, ky + 2.0f}, kr + 1.0f, Color{0, 0, 0, 110});
    DrawCircleV({kx, ky}, kr, Color{241, 245, 249, 255});
    DrawCircleV({kx, ky}, kr - 3.5f, (hover || focused) ? Color{125, 211, 252, 255} : Color{56, 189, 248, 255});
    if (focused) DrawRing({kx, ky}, 12.0f, 13.5f, 0.0f, 360.0f, 28, Color{125, 211, 252, 220});
    return changed;
}

// Pill-shaped on/off switch. Returns true on the frame it is flipped.
inline bool toggle(Rectangle r, bool& on, int id) {
    focusAdd(id, r);
    const bool focused = isFocused(id);
    const Vector2 mp = ui::mouse();
    const bool hover = !gKeyboardMode && CheckCollisionPointRec(mp, r);
    reportHover(id, hover);
    bool flipped = false;
    if ((hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) || (focused && confirmKey())) {
        on = !on;
        flipped = true;
        if (onClickSound) onClickSound();
    }

    const bool lit = hover || focused;
    DrawRectangleRounded(r, 0.5f, 12, on ? Color{3, 105, 161, 255} : Color{15, 23, 42, 235});
    DrawRectangleRoundedLines(r, 0.5f, 12, 1.4f,
                              on ? Color{125, 211, 252, 200} : Color{255, 255, 255, static_cast<unsigned char>(lit ? 110 : 45)});
    const float kr = r.height * 0.5f - 4.0f;
    const float kx = on ? (r.x + r.width - kr - 4.0f) : (r.x + kr + 4.0f);
    const float ky = r.y + r.height * 0.5f;
    DrawCircleV({kx, ky + 1.5f}, kr + 0.5f, Color{0, 0, 0, 90});
    DrawCircleV({kx, ky}, kr, on ? Color{186, 230, 253, 255} : Color{203, 213, 225, 255});
    if (focused) DrawRing({r.x + r.width * 0.5f, ky}, r.width * 0.5f + 3.0f, r.width * 0.5f + 4.5f, 0.0f, 360.0f, 28,
                          Color{125, 211, 252, 245});
    return flipped;
}

// Thin divider line.
inline void divider(float x, float y, float width, float height = 1.0f) {
    DrawRectangleRounded({x, y, width, height}, 1.0f, 2, Color{255, 255, 255, 28});
}

// Screen-edge vignette. Uses hardware-interpolated gradients (one quad per edge) so there are
// no visible bands — the previous banded version read as stray dark stripes across the screen.
inline void vignette(int w, int h, float strength = 0.5f, bool withSides = true) {
    const unsigned char a = static_cast<unsigned char>(std::clamp(strength, 0.0f, 1.0f) * 255.0f);
    const int bandH = static_cast<int>(static_cast<float>(h) * 0.34f);
    DrawRectangleGradientV(0, 0, w, bandH, Color{0, 0, 0, a}, Color{0, 0, 0, 0});
    DrawRectangleGradientV(0, h - bandH, w, bandH, Color{0, 0, 0, 0}, Color{0, 0, 0, a});
    if (withSides) {
        const int bandW = static_cast<int>(static_cast<float>(w) * 0.18f);
        const unsigned char sa = static_cast<unsigned char>(static_cast<float>(a) * 0.7f);
        DrawRectangleGradientH(0, 0, bandW, h, Color{0, 0, 0, sa}, Color{0, 0, 0, 0});
        DrawRectangleGradientH(w - bandW, 0, bandW, h, Color{0, 0, 0, 0}, Color{0, 0, 0, sa});
    }
}

// Progress bar with rounded track and gradient fill.
inline void progressBar(Rectangle r, float t, Color fillA, Color fillB) {
    t = std::clamp(t, 0.0f, 1.0f);
    DrawRectangleRounded(r, 0.5f, 8, Color{0, 0, 0, 130});
    if (t <= 0.001f) return;
    const Rectangle fill{r.x, r.y, std::max(r.height, r.width * t), r.height};
    roundedGradient(fill, 0.5f, 8, fillA, fillB);
}

} // namespace ui
