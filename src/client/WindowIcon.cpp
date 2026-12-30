// made by Tangsang rai
#include "coil/platform/WindowIcon.hpp"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace {
// Must match the icon id in res/icon.rc.
constexpr int kIconResourceId = 1;
// ICON_SMALL2 (2): the extra slot Windows 10/11 Explorer asks for first when it draws
// the taskbar button. It is not in the public headers as a constant, so define it here.
// (SetWindowLong's GWL_HICONSM / GLFW both write this slot; leaving it empty is exactly
// what makes the title bar show the icon while the taskbar falls back to the default one.)
constexpr WPARAM kIconSmall2 = 2;
} // namespace

bool plat::applyEmbeddedWindowIcon(void* hwnd) {
    if (hwnd == nullptr) return false;
    const HINSTANCE module = GetModuleHandleW(nullptr);
    if (module == nullptr) return false;

    const int bigW = GetSystemMetrics(SM_CXICON);
    const int bigH = GetSystemMetrics(SM_CYICON);
    const int smallW = GetSystemMetrics(SM_CXSMICON);
    const int smallH = GetSystemMetrics(SM_CYSMICON);

    const auto load = [module](int cx, int cy) {
        return static_cast<HICON>(LoadImageW(module, MAKEINTRESOURCEW(kIconResourceId), IMAGE_ICON,
                                             cx, cy, LR_DEFAULTCOLOR));
    };

    HICON big = load(bigW, bigH);
    HICON small = load(smallW, smallH);
    if (big == nullptr && small == nullptr) return false;

    const HWND window = static_cast<HWND>(hwnd);
    const auto set = [window](WPARAM slot, HICON icon) {
        if (icon != nullptr) {
            SendMessageW(window, WM_SETICON, slot, reinterpret_cast<LPARAM>(icon));
        }
    };

    set(ICON_BIG, big);    // alt-tab / window switcher
    set(ICON_SMALL, small); // title bar
    set(kIconSmall2, small); // taskbar button (Win10/11 asks for this one first)

    // The window class is shared by every window GLFW creates, so put the icon there too.
    // That covers windows opened later by the same class (dialogs, re-created windows) and
    // is what Windows falls back to when a window has no icon of its own.
    if (small != nullptr) SetClassLongPtrW(window, GCLP_HICONSM, reinterpret_cast<LONG_PTR>(small));
    if (big != nullptr) SetClassLongPtrW(window, GCLP_HICON, reinterpret_cast<LONG_PTR>(big));
    return true;
}

#else

bool plat::applyEmbeddedWindowIcon(void*) { return false; }

#endif
