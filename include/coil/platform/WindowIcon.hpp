// made by Tangsang rai
// SNAKE ROYALE — native window icon helper.
//
// The taskbar, alt-tab switcher and window title bar take their artwork from the
// window's own icons (WM_SETICON). On Windows the copy baked into the executable
// (res/icon.rc, resource ID 1) is loaded here, so the icon is correct even when the
// game is started from another working directory or when assets/ sits elsewhere.
#pragma once

namespace plat {

// Hands the executable's embedded icon to the given native window handle
// (raylib's GetWindowHandle()). Returns true when the icon was applied.
// Always returns false on platforms without an embedded icon resource.
bool applyEmbeddedWindowIcon(void* hwnd);

} // namespace plat
