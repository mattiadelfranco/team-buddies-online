// Repro: does a window that invalidates itself after every paint still get WM_TIMER? mode 0: InvalidateRect at the
// end of each paint (the launcher before); mode 1: the next frame from a one-shot timer (the fix).
#include <windows.h>
#include <stdio.h>
static int g_mode, g_frames, g_ticks;
static void CALLBACK next_frame(HWND h, UINT, UINT_PTR id, DWORD) { KillTimer(h, id); InvalidateRect(h, nullptr, FALSE); }
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_PAINT) {
        PAINTSTRUCT ps; BeginPaint(h, &ps); Sleep(2); EndPaint(h, &ps); g_frames++;
        if (g_mode == 1) SetTimer(h, 0x7F00, USER_TIMER_MINIMUM, next_frame);
        else {
            if (g_mode == 2) { MSG t; while (PeekMessageW(&t, h, WM_TIMER, WM_TIMER, PM_REMOVE)) DispatchMessageW(&t); }
            InvalidateRect(h, nullptr, FALSE);
        }
        return 0;
    }
    if (m == WM_TIMER && w == 7) { g_ticks++; return 0; }
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(h, m, w, l);
}
int main(int argc, char** argv) {
    g_mode = argc > 1 ? atoi(argv[1]) : 0;
    WNDCLASSW wc = {}; wc.lpfnWndProc = wp; wc.hInstance = GetModuleHandleW(nullptr); wc.lpszClassName = L"starve";
    RegisterClassW(&wc);
    HWND h = CreateWindowW(L"starve", L"starve", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 300, 200, nullptr, nullptr, wc.hInstance, nullptr);
    SetTimer(h, 7, 200, nullptr);
    const DWORD t0 = GetTickCount();
    MSG msg;
    while (GetTickCount() - t0 < 3000) { // the loop checks the clock after every message; mode 0 always has one
        if (!GetMessageW(&msg, nullptr, 0, 0)) break;
        TranslateMessage(&msg); DispatchMessageW(&msg);
        if (g_mode == 3 && msg.message == WM_PAINT) { MSG t; while (PeekMessageW(&t, nullptr, WM_TIMER, WM_TIMER, PM_REMOVE)) DispatchMessageW(&t); }
    }
    printf("mode %d: %d frames, %d ticks of a 200 ms timer in 3 s\n", g_mode, g_frames, g_ticks);
    return (g_mode == 1 && g_ticks < 10) ? 1 : 0;
}
