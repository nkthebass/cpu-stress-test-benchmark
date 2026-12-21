/* Win32 platform layer: window, OpenGL 1.1 context, input, timer and
   waveOut audio. Only APIs available on Windows XP SP2/SP3 are used. */
#include "game.h"
#include <mmsystem.h>

int  g_win_w = 800, g_win_h = 600;
int  g_keys[256], g_keys_hit[256];
int  g_mouse_dx, g_mouse_dy, g_mouse_l, g_mouse_l_hit, g_mouse_r;
int  g_mouse_captured, g_quit, g_lowdetail;
char g_datadir[260] = "data";
const char *g_test_script;

static HWND  hwnd;
static HDC   hdc;
static HGLRC hrc;
static int   fullscreen;
static RECT  saved_rect;
static int   active_app = 1;

/* ---------------- files ---------------- */
void *plat_read_file(const char *path, int *size) {
    char full[512];
    FILE *f;
    long n;
    char *buf;
    _snprintf(full, sizeof full, "%s/%s", g_datadir, path);
    full[sizeof full - 1] = 0;
    f = fopen(full, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
    buf = (char *)malloc(n + 1);
    if (fread(buf, 1, n, f) != (size_t)n) { fclose(f); free(buf); return NULL; }
    buf[n] = 0; fclose(f);
    if (size) *size = (int)n;
    return buf;
}

/* ---------------- audio: waveOut, 4 buffers, mixing thread ---------------- */
#define AUD_BUFS 4
#define AUD_FRAMES 1024
static HWAVEOUT wout;
static WAVEHDR  whdr[AUD_BUFS];
static short    wbuf[AUD_BUFS][AUD_FRAMES * 2];
static HANDLE   aud_event, aud_thread;
static CRITICAL_SECTION aud_cs;
static volatile int aud_running;

void plat_lock_audio(int lock) { if (lock) EnterCriticalSection(&aud_cs); else LeaveCriticalSection(&aud_cs); }

static FILE *aud_log;
static long aud_buffers;
static DWORD WINAPI audio_thread(LPVOID p) {
    int i;
    (void)p;
    while (aud_running) {
        WaitForSingleObject(aud_event, 100);
        for (i = 0; i < AUD_BUFS; i++) {
            if (whdr[i].dwFlags & WHDR_DONE) {
                EnterCriticalSection(&aud_cs);
                snd_mix(wbuf[i], AUD_FRAMES);
                LeaveCriticalSection(&aud_cs);
                whdr[i].dwFlags &= ~WHDR_DONE;
                waveOutWrite(wout, &whdr[i], sizeof(WAVEHDR));
                aud_buffers++;
                if (aud_log && aud_buffers % 20 == 0) {
                    int k, peak = 0;
                    for (k = 0; k < AUD_FRAMES * 2; k++) { int v = wbuf[i][k] < 0 ? -wbuf[i][k] : wbuf[i][k]; if (v > peak) peak = v; }
                    { extern int snd_debug_active(char *); static char b[1024]; int na = snd_debug_active(b);
                    fprintf(aud_log, "buf %ld peak %d voices %d %s\n", aud_buffers, peak, na, b); fflush(aud_log); }
                }
            }
        }
    }
    return 0;
}

static void audio_init(void) {
    WAVEFORMATEX wf;
    int i;
    DWORD tid;
    InitializeCriticalSection(&aud_cs);
    memset(&wf, 0, sizeof wf);
    wf.wFormatTag = WAVE_FORMAT_PCM; wf.nChannels = 2; wf.nSamplesPerSec = 22050;
    wf.wBitsPerSample = 16; wf.nBlockAlign = 4; wf.nAvgBytesPerSec = 22050 * 4;
    aud_event = CreateEvent(NULL, FALSE, FALSE, NULL);
    if (waveOutOpen(&wout, WAVE_MAPPER, &wf, (DWORD_PTR)aud_event, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
        wout = NULL; return;   /* no sound device: play silently */
    }
    for (i = 0; i < AUD_BUFS; i++) {
        memset(&whdr[i], 0, sizeof(WAVEHDR));
        whdr[i].lpData = (LPSTR)wbuf[i];
        whdr[i].dwBufferLength = AUD_FRAMES * 4;
        waveOutPrepareHeader(wout, &whdr[i], sizeof(WAVEHDR));
        memset(wbuf[i], 0, sizeof wbuf[i]);
        waveOutWrite(wout, &whdr[i], sizeof(WAVEHDR));
    }
    if (g_test_script && strstr(g_test_script, "audiolog")) aud_log = fopen("audio.log", "w");
    aud_running = 1;
    aud_thread = CreateThread(NULL, 0, audio_thread, NULL, 0, &tid);
    SetThreadPriority(aud_thread, THREAD_PRIORITY_ABOVE_NORMAL);
}

static void audio_shutdown(void) {
    int i;
    if (!wout) return;
    aud_running = 0;
    SetEvent(aud_event);
    WaitForSingleObject(aud_thread, 1000);
    waveOutReset(wout);
    for (i = 0; i < AUD_BUFS; i++) waveOutUnprepareHeader(wout, &whdr[i], sizeof(WAVEHDR));
    waveOutClose(wout);
}

/* ---------------- window ---------------- */
/* put the captured cursor back in the middle and forget how far it was from there */
static void centre_cursor(HWND h) {
    RECT r; POINT c;
    GetClientRect(h, &r);
    c.x = r.right / 2; c.y = r.bottom / 2;
    ClientToScreen(h, &c);
    SetCursorPos(c.x, c.y);
    g_mouse_dx = g_mouse_dy = 0;
}

void plat_set_mouse_capture(int on) {
    if (on == g_mouse_captured) return;
    g_mouse_captured = on;
    ShowCursor(on ? FALSE : TRUE);
    if (on) {
        centre_cursor(hwnd);
        SetCapture(hwnd);
    } else ReleaseCapture();
}

void plat_toggle_fullscreen(void) {
    if (!fullscreen) {
        DEVMODE dm;
        GetWindowRect(hwnd, &saved_rect);
        memset(&dm, 0, sizeof dm); dm.dmSize = sizeof dm;
        EnumDisplaySettings(NULL, ENUM_CURRENT_SETTINGS, &dm);
        SetWindowLong(hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
        SetWindowPos(hwnd, HWND_TOP, 0, 0, dm.dmPelsWidth, dm.dmPelsHeight, SWP_FRAMECHANGED);
        fullscreen = 1;
    } else {
        SetWindowLong(hwnd, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
        SetWindowPos(hwnd, HWND_NOTOPMOST, saved_rect.left, saved_rect.top,
                     saved_rect.right - saved_rect.left, saved_rect.bottom - saved_rect.top, SWP_FRAMECHANGED);
        fullscreen = 0;
    }
    if (g_mouse_captured) centre_cursor(hwnd);
}

static LRESULT CALLBACK wndproc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CLOSE: g_quit = 1; return 0;
    case WM_SIZE:
        g_win_w = LOWORD(l); g_win_h = HIWORD(l); if (g_win_h < 1) g_win_h = 1;
        if (g_mouse_captured) centre_cursor(h);   /* or the move of the centre reads as mouse movement */
        return 0;
    case WM_MOVE: if (g_mouse_captured) centre_cursor(h); return 0;
    case WM_ACTIVATEAPP:
        active_app = (int)w;
        if (!w) {   /* the key-ups will go to the other window, and the game must not run on unseen */
            plat_set_mouse_capture(0);
            memset(g_keys, 0, sizeof g_keys); memset(g_keys_hit, 0, sizeof g_keys_hit);
            g_mouse_l = g_mouse_l_hit = g_mouse_r = 0;
            if (!g_test_script) game_focus_lost();
        }
        return 0;
    case WM_SYSKEYDOWN:
        if (w == VK_RETURN) { plat_toggle_fullscreen(); return 0; }
        if (w == VK_F4) { g_quit = 1; return 0; }
        /* fall through */
    case WM_KEYDOWN:
        if (w < 256) { if (!g_keys[w]) g_keys_hit[w] = 1; g_keys[w] = 1; }
        if (w == VK_F11 && !(l & 0x40000000)) plat_toggle_fullscreen();
        return 0;
    case WM_SYSKEYUP:
    case WM_KEYUP:
        if (w < 256) g_keys[w] = 0;
        return 0;
    case WM_LBUTTONDOWN: g_mouse_l = 1; g_mouse_l_hit = 1; return 0;
    case WM_LBUTTONUP: g_mouse_l = 0; return 0;
    case WM_RBUTTONDOWN: g_mouse_r = 1; return 0;
    case WM_RBUTTONUP: g_mouse_r = 0; return 0;
    case WM_SETCURSOR:
        if (g_mouse_captured && LOWORD(l) == HTCLIENT) { SetCursor(NULL); return TRUE; }
        break;
    }
    return DefWindowProc(h, m, w, l);
}

static void poll_mouse(void) {
    RECT r; POINT c, p;
    if (!g_mouse_captured || !active_app) return;
    GetClientRect(hwnd, &r);
    c.x = r.right / 2; c.y = r.bottom / 2;
    ClientToScreen(hwnd, &c);
    GetCursorPos(&p);
    g_mouse_dx += p.x - c.x; g_mouse_dy += p.y - c.y;
    SetCursorPos(c.x, c.y);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show) {
    WNDCLASS wc;
    PIXELFORMATDESCRIPTOR pfd;
    int pf;
    LARGE_INTEGER freq, t0, t1;
    RECT wr = {0, 0, 1024, 768};
    char exe[MAX_PATH], *slash;
    MSG msg;
    (void)prev; (void)show;

    /* data directory next to the exe */
    GetModuleFileName(NULL, exe, MAX_PATH);
    slash = strrchr(exe, '\\');
    if (slash) { *slash = 0; _snprintf(g_datadir, sizeof g_datadir, "%s\\data", exe); }
    {
        DWORD a = GetFileAttributes(g_datadir);
        if (a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_DIRECTORY)) strcpy(g_datadir, "data");
    }
    if (cmd && strncmp(cmd, "-low", 4) == 0 && (!cmd[4] || cmd[4] == ' ')) {
        g_lowdetail = 1;
        for (cmd += 4; *cmd == ' '; cmd++) ;
        wr.right = 800; wr.bottom = 600;
    }
    if (cmd && strncmp(cmd, "-test ", 6) == 0) g_test_script = cmd + 6;
    else srand(GetTickCount());   /* test runs stay repeatable */

    memset(&wc, 0, sizeof wc);
    wc.style = CS_OWNDC; wc.lpfnWndProc = wndproc; wc.hInstance = inst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIcon(inst, MAKEINTRESOURCE(1));
    wc.lpszClassName = "BlackwaterSite09";
    RegisterClass(&wc);
    AdjustWindowRect(&wr, WS_OVERLAPPEDWINDOW, FALSE);
    {   /* centred on the desktop; on a small screen start at 800x600 so the HUD isn't under the taskbar */
        RECT wa;
        int x = CW_USEDEFAULT, y = CW_USEDEFAULT, ww = wr.right - wr.left, wh = wr.bottom - wr.top;
        if (!g_test_script && SystemParametersInfo(SPI_GETWORKAREA, 0, &wa, 0)) {
            int aw = wa.right - wa.left, ah = wa.bottom - wa.top;
            if (ww > aw || wh > ah) {
                SetRect(&wr, 0, 0, 800, 600);
                AdjustWindowRect(&wr, WS_OVERLAPPEDWINDOW, FALSE);
                ww = wr.right - wr.left < aw ? wr.right - wr.left : aw;
                wh = wr.bottom - wr.top < ah ? wr.bottom - wr.top : ah;
            }
            x = wa.left + (aw - ww) / 2; y = wa.top + (ah - wh) / 2;
        }
        hwnd = CreateWindow(wc.lpszClassName, "Blackwater - Site 09", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                            x, y, ww, wh, NULL, NULL, inst, NULL);
    }
    hdc = GetDC(hwnd);
    memset(&pfd, 0, sizeof pfd);
    pfd.nSize = sizeof pfd; pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA; pfd.cColorBits = 24; pfd.cDepthBits = 24; pfd.iLayerType = PFD_MAIN_PLANE;
    pf = ChoosePixelFormat(hdc, &pfd);
    SetPixelFormat(hdc, pf, &pfd);
    hrc = wglCreateContext(hdc);
    if (!hrc || !wglMakeCurrent(hdc, hrc)) {
        MessageBox(hwnd, "Could not create an OpenGL context.\nInstall your graphics driver.", "Blackwater", MB_ICONERROR);
        return 1;
    }
    {   /* XP without a vendor driver still hands out a context, rendered in software and very slowly */
        const char *gl = (const char *)glGetString(GL_RENDERER);
        if (gl && strstr(gl, "GDI Generic") && !g_test_script)
            MessageBox(hwnd, "Windows is drawing OpenGL in software, so the game will be very slow.\n"
                             "Install the driver for your graphics card.", "Blackwater", MB_ICONWARNING);
    }
    /* vsync if the driver offers it (WGL_EXT_swap_control) */
    {
        typedef BOOL (WINAPI *SWAPFN)(int);
        SWAPFN sw = (SWAPFN)wglGetProcAddress("wglSwapIntervalEXT");
        if (sw) sw(1);
    }
    {
        RECT cr; GetClientRect(hwnd, &cr); g_win_w = cr.right; g_win_h = cr.bottom > 0 ? cr.bottom : 1;
    }
    timeBeginPeriod(1);
    audio_init();
    game_init();

    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&t0);
    while (!g_quit) {
        float dt;
        while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessage(&msg); }
        poll_mouse();
        QueryPerformanceCounter(&t1);
        dt = (float)((double)(t1.QuadPart - t0.QuadPart) / (double)freq.QuadPart);
        t0 = t1;
        if (dt > 0.1f) dt = 0.1f;
        if (g_test_script) dt = 1.0f / 30.0f;
        game_frame(dt);
        SwapBuffers(hdc);
        memset(g_keys_hit, 0, sizeof g_keys_hit);
        g_mouse_l_hit = 0; g_mouse_dx = g_mouse_dy = 0;
        if (!active_app) Sleep(30);
    }
    audio_shutdown();
    timeEndPeriod(1);
    if (fullscreen) plat_toggle_fullscreen();
    wglMakeCurrent(NULL, NULL); wglDeleteContext(hrc);
    ReleaseDC(hwnd, hdc);
    DestroyWindow(hwnd);
    return 0;
}
