/*
 * Vefurl GUI (included by vefurl_zip.c).
 *
 * A minimal light-themed archive manager in the spirit of Bandizip:
 * custom-drawn file list, toolbar, breadcrumb, drag & drop, add/delete/test,
 * preview-on-open, folder extraction and smooth hover/scroll animation.
 */
#include <time.h>
#include <math.h>

/* ------------------------------------------------------------------ */
/* GDI+ flat API (C, no C++ headers)                                   */
/* ------------------------------------------------------------------ */

typedef void VfgGraphics;
typedef void VfgBrush;
typedef void VfgPen;
typedef void VfgPath;
typedef void VfgImage;
typedef struct { UINT32 GdiplusVersion; void *DebugEventCallback; BOOL SuppressBackgroundThread; BOOL SuppressExternalCodecs; } VfgStartupInput;

extern int GdiplusStartup(ULONG_PTR *token, const VfgStartupInput *input, void *output);
extern int GdipCreateFromHDC(HDC hdc, VfgGraphics **graphics);
extern int GdipDeleteGraphics(VfgGraphics *graphics);
extern int GdipSetSmoothingMode(VfgGraphics *graphics, int mode);
extern int GdipSetPixelOffsetMode(VfgGraphics *graphics, int mode);
extern int GdipCreateSolidFill(DWORD color, VfgBrush **brush);
extern int GdipDeleteBrush(VfgBrush *brush);
extern int GdipFillRectangleI(VfgGraphics *graphics, VfgBrush *brush, INT x, INT y, INT width, INT height);
extern int GdipFillEllipseI(VfgGraphics *graphics, VfgBrush *brush, INT x, INT y, INT width, INT height);
extern int GdipCreatePath(int fillMode, VfgPath **path);
extern int GdipDeletePath(VfgPath *path);
extern int GdipAddPathArcI(VfgPath *path, INT x, INT y, INT width, INT height, float startAngle, float sweepAngle);
extern int GdipClosePathFigure(VfgPath *path);
extern int GdipFillPath(VfgGraphics *graphics, VfgBrush *brush, VfgPath *path);
extern int GdipDrawPath(VfgGraphics *graphics, VfgPen *pen, VfgPath *path);
extern int GdipCreatePen1(DWORD color, float width, int unit, VfgPen **pen);
extern int GdipDeletePen(VfgPen *pen);
extern int GdipDrawLine(VfgGraphics *graphics, VfgPen *pen, float x1, float y1, float x2, float y2);
extern int GdipCreateBitmapFromFile(const WCHAR *filename, VfgImage **bitmap);
extern int GdipCreateHBITMAPFromBitmap(VfgImage *bitmap, HBITMAP *hbm, unsigned int background);
extern int GdipCreateBitmapFromScan0(INT width, INT height, INT stride, int format, BYTE *scan0, VfgImage **bitmap);
extern int GdipDrawImageRectI(VfgGraphics *graphics, VfgImage *image, INT x, INT y, INT width, INT height);
extern int GdipDisposeImage(VfgImage *image);
extern int vef_svg_rasterize(const char *svg_text, int width, int height, unsigned char **out_pixels);

#define VFUI_ARGB(a, r, g, b) ((DWORD)(((DWORD)(a) << 24) | ((DWORD)(r) << 16) | ((DWORD)(g) << 8) | (DWORD)(b)))
#define GUI_COLOR(a, r, g, b) ((DWORD)(((DWORD)(a) << 24) | ((DWORD)(r) << 16) | ((DWORD)(g) << 8) | (DWORD)(b)))

static const DWORD GC_BG = 0xFFF4F7FB;
static const DWORD GC_CARD = 0xFFFFFFFF;
static const DWORD GC_TEXT = 0xFF172033;
static const DWORD GC_SUB = 0xFF6B7890;
static const DWORD GC_MUTED = 0xFF9AA7B8;
static const DWORD GC_BORDER = 0xFFE2E9F1;
static const DWORD GC_ACCENT = 0xFF0E8896;
static const DWORD GC_ACCENT_HOVER = 0xFF18A4B3;
static const DWORD GC_ACCENT_SOFT = 0xFFE6F5F7;
static const DWORD GC_SELECT = 0xFFDDF1F5;
static const DWORD GC_HOVER = 0xFFF1F8FA;
static const DWORD GC_ALT = 0xFFFAFCFE;
static const DWORD GC_DANGER = 0xFFC4515B;
static const DWORD GC_DISABLED_BG = 0xFFF1F4F8;
static const DWORD GC_DISABLED_FG = 0xFFADB7C5;

static COLORREF gui_rgb(DWORD c) { return RGB((c >> 16) & 255, (c >> 8) & 255, c & 255); }
static DWORD gui_lerp(DWORD a, DWORD b, float t)
{
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    int aa = (int)((a >> 24) & 255), ar = (int)((a >> 16) & 255), ag = (int)((a >> 8) & 255), ab = (int)(a & 255);
    int ba = (int)((b >> 24) & 255), br = (int)((b >> 16) & 255), bg = (int)((b >> 8) & 255), bb = (int)(b & 255);
    int ra = aa + (int)((ba - aa) * t), rr = ar + (int)((br - ar) * t);
    int rg = ag + (int)((bg - ag) * t), rb = ab + (int)((bb - ab) * t);
    return VFUI_ARGB(ra, rr, rg, rb);
}

/* ------------------------------------------------------------------ */
/* GDI+ shape helpers                                                  */
/* ------------------------------------------------------------------ */

static VfgPath *gui_round_path(int x, int y, int w, int h, int r)
{
    if (w <= 0 || h <= 0) return NULL;
    if (r < 1) r = 1;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    VfgPath *p = NULL;
    if (GdipCreatePath(1, &p) != 0 || !p) return NULL;
    int d = r * 2;
    GdipAddPathArcI(p, x, y, d, d, 180.0f, 90.0f);
    GdipAddPathArcI(p, x + w - d, y, d, d, 270.0f, 90.0f);
    GdipAddPathArcI(p, x + w - d, y + h - d, d, d, 0.0f, 90.0f);
    GdipAddPathArcI(p, x, y + h - d, d, d, 90.0f, 90.0f);
    GdipClosePathFigure(p);
    return p;
}

static void gui_gp_fill_round(VfgGraphics *g, int x, int y, int w, int h, int r, DWORD col)
{
    VfgPath *p = gui_round_path(x, y, w, h, r);
    if (!p) return;
    VfgBrush *br = NULL;
    if (GdipCreateSolidFill(col, &br) == 0 && br) {
        GdipFillPath(g, br, p);
        GdipDeleteBrush(br);
    }
    GdipDeletePath(p);
}

static void gui_gp_stroke_round(VfgGraphics *g, int x, int y, int w, int h, int r, DWORD col, float width)
{
    VfgPath *p = gui_round_path(x, y, w, h, r);
    if (!p) return;
    VfgPen *pen = NULL;
    if (GdipCreatePen1(col, width, 2, &pen) == 0 && pen) {
        GdipDrawPath(g, pen, p);
        GdipDeletePen(pen);
    }
    GdipDeletePath(p);
}

static void gui_gp_rect(VfgGraphics *g, int x, int y, int w, int h, DWORD col)
{
    if (w <= 0 || h <= 0) return;
    VfgBrush *br = NULL;
    if (GdipCreateSolidFill(col, &br) == 0 && br) {
        GdipFillRectangleI(g, br, x, y, w, h);
        GdipDeleteBrush(br);
    }
}

static void gui_gp_ellipse(VfgGraphics *g, int x, int y, int w, int h, DWORD col)
{
    if (w <= 0 || h <= 0) return;
    VfgBrush *br = NULL;
    if (GdipCreateSolidFill(col, &br) == 0 && br) {
        GdipFillEllipseI(g, br, x, y, w, h);
        GdipDeleteBrush(br);
    }
}

static void gui_gp_line(VfgGraphics *g, float x1, float y1, float x2, float y2, DWORD col, float width)
{
    VfgPen *pen = NULL;
    if (GdipCreatePen1(col, width, 2, &pen) == 0 && pen) {
        GdipDrawLine(g, pen, x1, y1, x2, y2);
        GdipDeletePen(pen);
    }
}

/* ------------------------------------------------------------------ */
/* Data model                                                          */
/* ------------------------------------------------------------------ */

typedef struct {
    mz_uint index;
    wchar_t *path;          /* normalized, '/', no trailing slash */
    int is_dir;
    uint64_t size;
    uint64_t comp;
    uint16_t method;
    uint32_t crc;
    time_t mtime;
    int encrypted;
    int supported;
    wchar_t method_label[32];
} VfGuiEntry;

typedef struct {
    wchar_t *name;
    int entry_index;        /* archive index, -1 for implicit folder */
    int is_dir;
    uint64_t size;
    uint64_t comp;
    uint16_t method;
    uint32_t crc;
    time_t mtime;
    int encrypted;
    int supported;
    wchar_t method_label[32];
    wchar_t date[32];
} VfGuiRow;

typedef struct {
    RECT r;
    int id;
    int style;             /* 0 secondary, 1 primary, 2 danger, 3 disabled */
    const wchar_t *label;
} VfGuiButton;

typedef struct {
    VfGuiButton buttons[16];
    int button_count;
    RECT drop_card;
    RECT list;
    RECT list_header;
    RECT rows;
    RECT up;
    RECT busy_card;
    RECT crumb[32];
    int crumb_count;
    int col_name_x, col_size_r, col_comp_r, col_method_r, col_date_r;
    int status_y;
    int row_h;
    int home;
} VfGuiLayout;

typedef struct {
    HWND hwnd;
    int quit;
    int dirty;
    int has_archive;
    int external;           /* non-ZIP archive handled by 7za.exe */
    int tar_backend;        /* RAR/ISO archive handled by Windows bsdtar */
    int cli_mode;           /* non-GUI CLI dispatch: print errors, never show MessageBox */
    VfArchive ar;
    wchar_t archive_path[4096];
    wchar_t extract_dest_override[2048];
    int auto_close_quick;
    int quick_extract_flag;
    int close_after_toast;
    int64_t toast_until;
    wchar_t toast_text[128];
    wchar_t password[256];
    int password_cached;
    VfGuiEntry *entries;
    int entry_count;
    int archive_count;
    VfGuiRow *rows;
    int row_count;
    wchar_t prefix[4096];
    wchar_t filter[256];
    int sort_col;           /* 0=name, 1=size, 2=packed, 3=method, 4=mtime */
    int sort_desc;
    unsigned char *selected;
    int anchor_row;
    int drag_armed;
    int drag_pending_row;
    int drag_start_x, drag_start_y;
    int scroll_target;
    float scroll_px;
    int hot_btn;
    int hot_row;
    int hot_crumb;
    float btn_hover[16];
    int client_w, client_h;
    int64_t last_tick;
    int gp_ready;
    ULONG_PTR gp_token;
    VfgImage *logo;
    HDC back_dc;
    HBITMAP back_bmp;
    HGDIOBJ back_old;
    int back_w, back_h;
    HFONT f_title, f_h1, f_h2, f_body, f_body_bold, f_small, f_small_bold;
    HBRUSH bg_brush;
    wchar_t status[1024];
    wchar_t summary[512];
    VfGuiLayout layout;
    int mouse_x, mouse_y;
    int tracking_leave;
    int busy;
    int paused;
    int cancel_requested;
    int busy_progress;          /* -1 indeterminate, else 0..100 */
    wchar_t busy_title[160];
    int64_t busy_start;
    int64_t busy_last_paint;
} VfGuiState;

static VfGuiState G;
static int gui_zip_comp_level = 6;
static int gui_drag_quiet = 0;

static int gui_load_auto_close(void)
{
    DWORD v = 0, sz = sizeof(v), type = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Vefurl", L"AutoCloseAfterQuickExtract",
                     RRF_RT_REG_DWORD, &type, &v, &sz) == ERROR_SUCCESS && v != 0)
        return 1;
    return 0;
}

static void gui_save_auto_close(int enabled)
{
    DWORD v = enabled ? 1 : 0;
    RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\Vefurl", L"AutoCloseAfterQuickExtract",
                    REG_DWORD, &v, sizeof(v));
}

static void gui_show_success_toast(const wchar_t *text, int allow_auto_close)
{
    wcsncpy(G.toast_text, text ? text : L"解压成功", 127);
    G.toast_text[127] = 0;
    G.toast_until = GetTickCount64() + 1500;
    G.close_after_toast = (allow_auto_close && G.auto_close_quick && G.quick_extract_flag) ? 1 : 0;
    G.dirty = 1;
}

static void gui_drag_log(const wchar_t *fmt, ...)
{
    wchar_t path[2048];
    DWORD n = GetTempPathW(2048, path);
    if (n == 0 || n + 20 >= 2048) return;
    wcscat(path, L"vefurl_drag.log");
    wchar_t buf[1024];
    va_list ap;
    va_start(ap, fmt);
    _vsnwprintf(buf, 1024, fmt, ap);
    va_end(ap);
    buf[1023] = 0;
    int bytes = WideCharToMultiByte(CP_UTF8, 0, buf, -1, NULL, 0, NULL, NULL);
    if (bytes <= 1) return;
    char *u = (char *)malloc((size_t)bytes);
    if (!u) return;
    WideCharToMultiByte(CP_UTF8, 0, buf, -1, u, bytes, NULL, NULL);
    HANDLE h = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                           OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        DWORD wr = 0;
        WriteFile(h, u, (DWORD)(bytes - 1), &wr, NULL);
        CloseHandle(h);
    }
    free(u);
}

static int gui_gp_started = 0;
static ULONG_PTR gui_gp_token = 0;

enum {
    VFIC_FOLDER, VFIC_FILE, VFIC_DOWNLOAD_ACCENT, VFIC_DOWNLOAD_WHITE,
    VFIC_FILE_PLUS, VFIC_FOLDER_PLUS, VFIC_TRASH, VFIC_CHECK,
    VFIC_UP, VFIC_ARCHIVE, VFIC_FOLDER_OPEN, VFIC_FOLDER_OPEN_WHITE,
    VFIC_REFRESH, VFIC_CHEVRON, VFIC_LOCK, VFIC_COUNT
};
static VfgImage *gui_icons[VFIC_COUNT];
static unsigned char *gui_icon_pixels[VFIC_COUNT];
static const wchar_t *gui_icon_files[VFIC_COUNT] = {
    L"folder.svg", L"file-text.svg", L"download.svg", L"download.svg",
    L"file-plus.svg", L"folder-plus.svg", L"trash.svg", L"circle-check-big.svg",
    L"arrow-up.svg", L"archive.svg", L"folder-open.svg", L"folder-open.svg",
    L"refresh-cw.svg", L"chevron-right.svg", L"lock.svg"
};
static const char *gui_icon_colors[VFIC_COUNT] = {
    "#0E8896", "#5B7890", "#0E8896", "#FFFFFF",
    "#0E8896", "#0E8896", "#C4515B", "#0E8896",
    "#0E8896", "#0E8896", "#0E8896", "#FFFFFF",
    "#0E8896", "#8695A7", "#0E8896"
};

static int gui_selected_count(void);
static void gui_rebuild_rows(void);
static void gui_free_rows(void);
static void gui_free_entries(void);
static void gui_load_archive_path(const wchar_t *path_in);
static void gui_add_inputs(wchar_t **inputs, int n);
static void gui_do_extract(int selected_only);
static void gui_delete_selected(void);
static void gui_test_archive(void);
static void gui_preview_row(int row);
static void gui_dlg_open_archive(void);
static void gui_dlg_new_archive(void);
static void gui_dlg_add_files(void);
static void gui_dlg_add_folder(void);
static void gui_navigate(const wchar_t *new_prefix);
static void gui_go_up(void);
static void gui_show_error(void);
static void gui_set_status(const wchar_t *fmt, ...);
static int gui_get_password(void);
static int gui_has_encrypted_entries(void);
static void gui_pump_busy(void);
static void gui_begin_busy(const wchar_t *title);
static void gui_end_busy(void);
static void gui_set_busy_progress(int done, int total);
static void gui_redraw(void);
static void gui_encrypt_compress_menu(void);
static int gui_7za_edit_supported(void);
static void gui_rename_selected(void);
static void gui_delete_selected_via_7za(void);
static int gui_add_inputs_via_7za(wchar_t **inputs, int n);
static void gui_search_prompt(void);

/* ------------------------------------------------------------------ */
/* Resources / helpers                                                 */
/* ------------------------------------------------------------------ */

static void gui_set_status(const wchar_t *fmt, ...)
{
    if (gui_drag_quiet) return;
    va_list ap;
    va_start(ap, fmt);
    _vsnwprintf(G.status, (sizeof(G.status) / sizeof(G.status[0])) - 1, fmt, ap);
    G.status[sizeof(G.status) / sizeof(G.status[0]) - 1] = 0;
    va_end(ap);
    G.dirty = 1;
}

static void gui_io_pump_cb(void)
{
    for (;;) {
        MSG msg;
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                G.quit = 1;
                G.cancel_requested = 1;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (G.cancel_requested) vf_io_cancel = 1;
        if (!G.paused || G.cancel_requested || G.quit) break;
        Sleep(15);
    }
}

static void gui_begin_busy(const wchar_t *title)
{
    if (!G.hwnd) return;
    if (gui_drag_quiet) return;
    G.busy = 1;
    G.paused = 0;
    G.cancel_requested = 0;
    vf_io_cancel = 0;
    G.busy_progress = -1;
    wcsncpy(G.busy_title, title ? title : L"正在处理…", (sizeof(G.busy_title) / sizeof(G.busy_title[0])) - 1);
    G.busy_title[(sizeof(G.busy_title) / sizeof(G.busy_title[0])) - 1] = 0;
    G.busy_start = GetTickCount64();
    G.busy_last_paint = 0;
    G.dirty = 1;
    gui_redraw();
    gui_io_pump_cb();
}

static void gui_pump_busy(void)
{
    if (!G.busy) return;
    gui_io_pump_cb();
    int64_t now = GetTickCount64();
    if (G.busy_progress < 0 && now - G.busy_last_paint >= 40) {
        G.busy_last_paint = now;
        G.dirty = 1;
        gui_redraw();
    }
}

static void gui_set_busy_progress(int done, int total)
{
    if (!G.busy) return;
    G.busy_progress = total > 0 ? (done * 100) / total : 0;
    if (G.busy_progress < 0) G.busy_progress = 0;
    if (G.busy_progress > 100) G.busy_progress = 100;
    gui_io_pump_cb();
    int64_t now = GetTickCount64();
    if (now - G.busy_last_paint >= 35) {
        G.busy_last_paint = now;
        G.dirty = 1;
        gui_redraw();
    }
}

static void gui_end_busy(void)
{
    if (!G.busy) return;
    G.busy = 0;
    G.paused = 0;
    G.cancel_requested = 0;
    vf_io_cancel = 0;
    G.busy_progress = -1;
    G.dirty = 1;
    if (G.hwnd) gui_redraw();
}

static void gui_fmt_size(uint64_t n, wchar_t *buf, size_t cap)
{
    if (n < 1024) {
        _snwprintf(buf, cap, L"%llu B", (unsigned long long)n);
    } else if (n < 1024ULL * 1024ULL) {
        _snwprintf(buf, cap, L"%.1f KB", (double)n / 1024.0);
    } else if (n < 1024ULL * 1024ULL * 1024ULL) {
        _snwprintf(buf, cap, L"%.1f MB", (double)n / (1024.0 * 1024.0));
    } else {
        _snwprintf(buf, cap, L"%.2f GB", (double)n / (1024.0 * 1024.0 * 1024.0));
    }
    buf[cap - 1] = 0;
}

static void gui_text(HDC dc, HFONT font, COLORREF color, int x, int y, int w, int h,
                     const wchar_t *text, UINT flags)
{
    if (!text || w <= 0 || h <= 0) return;
    HFONT old = NULL;
    if (font) old = (HFONT)SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    RECT r;
    r.left = x; r.top = y; r.right = x + w; r.bottom = y + h;
    DrawTextW(dc, text, -1, &r, flags | DT_NOPREFIX);
    if (old) SelectObject(dc, old);
}

static HICON gui_load_icon(int small)
{
    wchar_t path[2048];
    DWORD n = GetModuleFileNameW(NULL, path, 2048);
    if (n > 0 && n < 2048) {
        wchar_t *slash = wcsrchr(path, L'\\');
        if (slash) {
            wcscpy(slash + 1, L"vefurl.ico");
            HICON h = (HICON)LoadImageW(NULL, path, IMAGE_ICON,
                                        GetSystemMetrics(small ? SM_CXSMICON : SM_CXICON),
                                        GetSystemMetrics(small ? SM_CYSMICON : SM_CYICON),
                                        LR_LOADFROMFILE);
            if (h) return h;
        }
    }
    HICON h = (HICON)LoadImageW(GetModuleHandleW(NULL), (LPCWSTR)(ULONG_PTR)1, IMAGE_ICON,
                                GetSystemMetrics(small ? SM_CXSMICON : SM_CXICON),
                                GetSystemMetrics(small ? SM_CYSMICON : SM_CYICON), 0);
    if (h) return h;
    return LoadIconW(NULL, (LPCWSTR)(ULONG_PTR)IDI_APPLICATION);
}

static void gui_init_gdiplus(void)
{
    if (G.gp_ready) return;
    if (gui_gp_started) {
        G.gp_ready = 1;
        G.gp_token = gui_gp_token;
        return;
    }
    VfgStartupInput si;
    memset(&si, 0, sizeof(si));
    si.GdiplusVersion = 1;
    if (GdiplusStartup(&gui_gp_token, &si, NULL) == 0) {
        gui_gp_started = 1;
        G.gp_token = gui_gp_token;
        G.gp_ready = 1;
    }
}

static char *gui_read_utf8_file(const wchar_t *path)
{
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return NULL;
    LARGE_INTEGER sz;
    if (!GetFileSizeEx(f, &sz) || sz.QuadPart <= 0 || sz.QuadPart > 2 * 1024 * 1024) {
        CloseHandle(f);
        return NULL;
    }
    char *buf = (char *)malloc((size_t)sz.QuadPart + 1);
    if (!buf) { CloseHandle(f); return NULL; }
    DWORD got = 0, total = 0;
    while (total < (DWORD)sz.QuadPart) {
        if (!ReadFile(f, buf + total, (DWORD)sz.QuadPart - total, &got, NULL) || got == 0) break;
        total += got;
    }
    CloseHandle(f);
    buf[total] = 0;
    return buf;
}

static char *gui_replace_color_token(const char *svg, const char *color)
{
    const char *needle = "currentColor";
    size_t nl = strlen(needle), cl = strlen(color);
    size_t count = 0;
    const char *p = svg;
    while ((p = strstr(p, needle)) != NULL) { count++; p += nl; }
    size_t olen = strlen(svg);
    char *out = (char *)malloc(olen - count * nl + count * cl + 1);
    if (!out) return NULL;
    char *dst = out;
    p = svg;
    while (1) {
        const char *q = strstr(p, needle);
        if (!q) {
            strcpy(dst, p);
            break;
        }
        size_t chunk = (size_t)(q - p);
        memcpy(dst, p, chunk);
        dst += chunk;
        memcpy(dst, color, cl);
        dst += cl;
        p = q + nl;
    }
    return out;
}

static void gui_free_icons(void)
{
    for (int i = 0; i < VFIC_COUNT; i++) {
        if (gui_icons[i] && G.gp_ready) GdipDisposeImage(gui_icons[i]);
        gui_icons[i] = NULL;
        free(gui_icon_pixels[i]);
        gui_icon_pixels[i] = NULL;
    }
}

/* Load the bundled Lucide SVG icon files and rasterize them with nanosvg. */
static void gui_load_icons(void)
{
    if (!G.gp_ready) return;
    if (gui_icons[0]) return;
    wchar_t dir[2048];
    DWORD n = GetModuleFileNameW(NULL, dir, 2048);
    if (n == 0 || n >= 2048) return;
    wchar_t *slash = wcsrchr(dir, L'\\');
    if (slash) wcscpy(slash + 1, L"icons\\");
    for (int i = 0; i < VFIC_COUNT; i++) {
        wchar_t path[4096];
        _snwprintf(path, 4096, L"%ls%ls", dir, gui_icon_files[i]);
        path[4095] = 0;
        char *svg = gui_read_utf8_file(path);
        if (!svg) continue;
        char *colored = gui_replace_color_token(svg, gui_icon_colors[i]);
        free(svg);
        if (!colored) continue;
        unsigned char *rgba = NULL;
        if (!vef_svg_rasterize(colored, 48, 48, &rgba)) {
            free(colored);
            continue;
        }
        free(colored);
        /* nanosvg returns RGBA straight-alpha; GDI+ PARGB wants premultiplied BGRA. */
        for (int px = 0; px < 48 * 48; px++) {
            unsigned char r = rgba[px * 4], g = rgba[px * 4 + 1], b = rgba[px * 4 + 2], a = rgba[px * 4 + 3];
            rgba[px * 4] = (unsigned char)((b * a + 127) / 255);
            rgba[px * 4 + 1] = (unsigned char)((g * a + 127) / 255);
            rgba[px * 4 + 2] = (unsigned char)((r * a + 127) / 255);
            rgba[px * 4 + 3] = a;
        }
        VfgImage *img = NULL;
        if (GdipCreateBitmapFromScan0(48, 48, 48 * 4, 0x000E200B, rgba, &img) == 0 && img) {
            gui_icons[i] = img;
            gui_icon_pixels[i] = rgba;
        } else {
            free(rgba);
        }
    }
}

static VfgImage *gui_icon(int id)
{
    return (id >= 0 && id < VFIC_COUNT) ? gui_icons[id] : NULL;
}

static void gui_draw_svg_icon(VfgGraphics *g, int id, int x, int y, int size)
{
    VfgImage *img = gui_icon(id);
    if (img) GdipDrawImageRectI(g, img, x, y, size, size);
}

static void gui_create_resources(void)
{
    gui_init_gdiplus();
    if (!G.bg_brush) G.bg_brush = CreateSolidBrush(gui_rgb(GC_BG));
    if (!G.f_title)
        G.f_title = CreateFontW(-28, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei UI");
    if (!G.f_h1)
        G.f_h1 = CreateFontW(-22, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                             CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei UI");
    if (!G.f_h2)
        G.f_h2 = CreateFontW(-17, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                             CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei UI");
    if (!G.f_body)
        G.f_body = CreateFontW(-14, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                               CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei UI");
    if (!G.f_body_bold)
        G.f_body_bold = CreateFontW(-14, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                    CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei UI");
    if (!G.f_small)
        G.f_small = CreateFontW(-12, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei UI");
    if (!G.f_small_bold)
        G.f_small_bold = CreateFontW(-12, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                     CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei UI");
    if (!G.logo && G.gp_ready) {
        wchar_t path[2048];
        DWORD n = GetModuleFileNameW(NULL, path, 2048);
        if (n > 0 && n < 2048) {
            wchar_t *slash = wcsrchr(path, L'\\');
            if (slash) {
                wcscpy(slash + 1, L"vefurl_logo_1024.png");
                VfgImage *img = NULL;
                if (GdipCreateBitmapFromFile(path, &img) == 0)
                    G.logo = img;
            }
        }
    }
    if (G.gp_ready) gui_load_icons();
}

static void gui_release_backbuffer(void)
{
    if (G.back_dc) {
        if (G.back_old) SelectObject(G.back_dc, G.back_old);
        DeleteDC(G.back_dc);
        G.back_dc = NULL;
    }
    if (G.back_bmp) {
        DeleteObject(G.back_bmp);
        G.back_bmp = NULL;
    }
    G.back_old = NULL;
    G.back_w = G.back_h = 0;
}

static int gui_ensure_backbuffer(int w, int h)
{
    if (w <= 0 || h <= 0) return 0;
    if (G.back_dc && G.back_w == w && G.back_h == h) return 1;
    gui_release_backbuffer();
    HDC wdc = G.hwnd ? GetDC(G.hwnd) : GetDC(NULL);
    if (!wdc) return 0;
    G.back_dc = CreateCompatibleDC(wdc);
    G.back_bmp = CreateCompatibleBitmap(wdc, w, h);
    if (G.hwnd) ReleaseDC(G.hwnd, wdc); else ReleaseDC(NULL, wdc);
    if (!G.back_dc || !G.back_bmp) {
        gui_release_backbuffer();
        return 0;
    }
    G.back_old = SelectObject(G.back_dc, G.back_bmp);
    G.back_w = w;
    G.back_h = h;
    return 1;
}

static void gui_free_entries(void)
{
    if (G.entries) {
        for (int i = 0; i < G.entry_count; i++)
            free(G.entries[i].path);
        free(G.entries);
    }
    G.entries = NULL;
    G.entry_count = 0;
    G.archive_count = 0;
}

static void gui_free_rows(void)
{
    if (G.rows) {
        for (int i = 0; i < G.row_count; i++)
            free(G.rows[i].name);
        free(G.rows);
    }
    G.rows = NULL;
    G.row_count = 0;
    free(G.selected);
    G.selected = NULL;
    G.anchor_row = -1;
    G.hot_row = -1;
    G.scroll_target = 0;
    G.scroll_px = 0.0f;
}

static int gui_row_cmp(const void *pa, const void *pb)
{
    const VfGuiRow *a = (const VfGuiRow *)pa;
    const VfGuiRow *b = (const VfGuiRow *)pb;
    if (a->is_dir != b->is_dir)
        return a->is_dir ? -1 : 1;
    int c = 0;
    switch (G.sort_col) {
    case 1:
        c = (a->size > b->size) - (a->size < b->size);
        break;
    case 2:
        c = (a->comp > b->comp) - (a->comp < b->comp);
        break;
    case 3:
        c = _wcsicmp(a->method_label, b->method_label);
        break;
    case 4:
        c = (a->mtime > b->mtime) - (a->mtime < b->mtime);
        break;
    default:
        c = _wcsicmp(a->name, b->name);
        break;
    }
    if (G.sort_desc) c = -c;
    if (c != 0) return c;
    c = _wcsicmp(a->name, b->name);
    if (c != 0) return c;
    return wcscmp(a->name, b->name);
}

static int gui_rows_has_dir(const VfGuiRow *rows, int n, const wchar_t *name)
{
    for (int i = 0; i < n; i++) {
        if (rows[i].is_dir && _wcsicmp(rows[i].name, name) == 0)
            return 1;
    }
    return 0;
}

static int gui_wcs_contains_ci(const wchar_t *hay, const wchar_t *needle)
{
    if (!needle || !needle[0]) return 1;
    size_t nl = wcslen(needle);
    for (const wchar_t *p = hay; *p; p++) {
        size_t i = 0;
        while (i < nl && p[i] && towlower((wint_t)p[i]) == towlower((wint_t)needle[i])) i++;
        if (i == nl) return 1;
    }
    return 0;
}

static void gui_rebuild_rows(void)
{
    gui_free_rows();
    if (!G.has_archive) return;
    int cap = 128;
    VfGuiRow *rows = (VfGuiRow *)calloc((size_t)cap, sizeof(VfGuiRow));
    if (!rows) return;
    int n = 0;
    size_t plen = wcslen(G.prefix);
    for (int i = 0; i < G.entry_count; i++) {
        VfGuiEntry *e = &G.entries[i];
        const wchar_t *full = e->path;
        size_t flen = wcslen(full);
        if (plen > 0) {
            if (flen <= plen || _wcsnicmp(full, G.prefix, plen) != 0)
                continue;
        }
        const wchar_t *rem = full + plen;
        if (!*rem) continue;
        const wchar_t *slash = wcschr(rem, L'/');
        size_t nlen;
        int is_dir;
        int entry_index = -1;
        if (slash) {
            nlen = (size_t)(slash - rem);
            is_dir = 1;
        } else {
            nlen = wcslen(rem);
            is_dir = e->is_dir;
            entry_index = e->index;
        }
        if (nlen == 0 || nlen >= 512) continue;
        wchar_t name[512];
        wcsncpy(name, rem, nlen);
        name[nlen] = 0;
        if (G.filter[0] && !gui_wcs_contains_ci(name, G.filter))
            continue;
        if (is_dir && entry_index < 0) {
            if (gui_rows_has_dir(rows, n, name))
                continue;
        } else if (entry_index >= 0) {
            int duplicate = 0;
            for (int k = 0; k < n; k++) {
                if (rows[k].is_dir == is_dir && _wcsicmp(rows[k].name, name) == 0) {
                    duplicate = 1;
                    break;
                }
            }
            if (duplicate) continue;
        }
        if (n >= cap) {
            cap *= 2;
            VfGuiRow *nr = (VfGuiRow *)realloc(rows, (size_t)cap * sizeof(VfGuiRow));
            if (!nr) break;
            rows = nr;
            memset(rows + n, 0, (size_t)(cap - n) * sizeof(VfGuiRow));
        }
        VfGuiRow *r = &rows[n];
        memset(r, 0, sizeof(*r));
        r->name = vf_dup_w(name);
        if (!r->name) continue;
        r->entry_index = entry_index;
        r->is_dir = is_dir;
        if (entry_index >= 0) {
            r->size = e->size;
            r->comp = e->comp;
            r->method = e->method;
            r->crc = e->crc;
            r->mtime = e->mtime;
            r->encrypted = e->encrypted;
            r->supported = e->supported;
            wcsncpy(r->method_label, e->method_label, 31);
            r->method_label[31] = 0;
        }
        if (is_dir) wcscpy(r->method_label, L"—");
        struct tm *lt = (r->mtime >= 315532800) ? localtime(&r->mtime) : NULL;
        if (lt)
            _snwprintf(r->date, 32, L"%04d-%02d-%02d %02d:%02d", lt->tm_year + 1900, lt->tm_mon + 1, lt->tm_mday, lt->tm_hour, lt->tm_min);
        else
            _snwprintf(r->date, 32, L"—");
        r->date[31] = 0;
        n++;
    }
    if (n > 1) qsort(rows, (size_t)n, sizeof(VfGuiRow), gui_row_cmp);
    G.rows = rows;
    G.row_count = n;
    G.selected = (unsigned char *)calloc((size_t)(n > 0 ? n : 1), 1);
    G.anchor_row = -1;
    G.hot_row = -1;
    G.scroll_target = 0;
    G.scroll_px = 0.0f;
}

static void gui_update_summary(void)
{
    uint64_t total = 0, comp = 0;
    int files = 0, dirs = 0;
    for (int i = 0; i < G.entry_count; i++) {
        total += G.entries[i].size;
        comp += G.entries[i].comp;
        if (G.entries[i].is_dir) dirs++; else files++;
    }
    wchar_t ts[64], cs[64];
    gui_fmt_size(total, ts, 64);
    gui_fmt_size(comp, cs, 64);
    _snwprintf(G.summary, (sizeof(G.summary) / sizeof(G.summary[0])) - 1,
               L"%d 项 · 原始 %s · 压缩后 %s", files + dirs, ts, cs);
    G.summary[(sizeof(G.summary) / sizeof(G.summary[0])) - 1] = 0;
    (void)files; (void)dirs;
}

static int gui_load_entries_from_archive(void)
{
    gui_free_entries();
    mz_uint count = mz_zip_reader_get_num_files(&G.ar.zip);
    G.archive_count = (int)count;
    if (count > 2000000u) {
        vf_err("错误: 归档条目过多\n");
        return 0;
    }
    G.entries = (VfGuiEntry *)calloc((size_t)(count > 0 ? count : 1), sizeof(VfGuiEntry));
    if (!G.entries) {
        vf_err("错误: 内存不足（条目列表）\n");
        return 0;
    }
    int n = 0;
    for (mz_uint i = 0; i < count; i++) {
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&G.ar.zip, i, &st)) {
            vf_err("错误: 无法读取第 %u 个条目", (unsigned)i);
            return 0;
        }
        char *raw = vf_get_entry_name(&G.ar.zip, i);
        wchar_t *w = raw ? vf_entry_wide_name(raw) : NULL;
        free(raw);
        if (!w) continue;
        size_t wl = wcslen(w);
        int is_dir = st.m_is_directory || (wl > 0 && (w[wl - 1] == L'/' || w[wl - 1] == L'\\'));
        /* Normalize separators and collapse duplicate slashes; strip trailing slash. */
        wchar_t *norm = (wchar_t *)malloc((wl + 2) * sizeof(wchar_t));
        if (!norm) { free(w); continue; }
        size_t on = 0;
        for (size_t k = 0; k < wl; k++) {
            wchar_t c = w[k];
            if (c == L'\\') c = L'/';
            if (c == L'/' && on > 0 && norm[on - 1] == L'/')
                continue;
            norm[on++] = c;
        }
        while (on > 0 && norm[on - 1] == L'/') on--;
        norm[on] = 0;
        if (on == 0) { free(norm); free(w); continue; }
        VfGuiEntry *e = &G.entries[n];
        e->index = i;
        e->path = norm;
        e->is_dir = is_dir;
        e->size = st.m_uncomp_size;
        e->comp = st.m_comp_size;
        e->method = st.m_method;
        e->crc = st.m_crc32;
        e->mtime = (time_t)st.m_time;
        e->encrypted = st.m_is_encrypted;
        e->supported = st.m_is_supported;
        if (is_dir) wcscpy(e->method_label, L"—");
        else if (e->encrypted) wcscpy(e->method_label, L"加密");
        else if (e->method == MZ_DEFLATED) wcscpy(e->method_label, L"Deflate");
        else if (e->method == 0) wcscpy(e->method_label, L"Store");
        else _snwprintf(e->method_label, 32, L"Method %u", (unsigned)e->method);
        e->method_label[31] = 0;
        n++;
        free(w);
    }
    G.entry_count = n;
    return 1;
}

static void gui_show_error(void)
{
    char *msg = vf_dup_a(vf_last_error_msg[0] ? vf_last_error_msg : "操作失败");
    if (!msg) return;
    size_t len = strlen(msg);
    while (len > 0 && (msg[len - 1] == '\n' || msg[len - 1] == '\r')) msg[--len] = 0;
    if (G.cli_mode) {
        vf_err("%s\n", msg);
        free(msg);
        return;
    }
    char *u = vf_entry_display_name(msg);
    wchar_t *w = u ? vf_utf8_to_wide(u) : NULL;
    if (!w) w = vf_utf8_to_wide("操作失败");
    if (w) {
        MessageBoxW(G.hwnd, w, L"Vefurl", MB_OK | MB_ICONERROR);
        free(w);
    }
    free(u);
    free(msg);
}

/* ------------------------------------------------------------------ */
/* Password prompt (in-memory modal dialog template)                   */
/* ------------------------------------------------------------------ */

typedef struct {
    wchar_t *out;
    size_t cap;
    int accepted;
    const wchar_t *title;
    const wchar_t *label;
    const wchar_t *initial;
    int masked;
} VfPwContext;

static void gui_dlg_put_wstr(BYTE **pp, const wchar_t *s)
{
    size_t n = (wcslen(s) + 1) * sizeof(wchar_t);
    memcpy(*pp, s, n);
    *pp += n;
}

static void gui_dlg_align_bytes(BYTE **pp)
{
    *pp = (BYTE *)(((ULONG_PTR)(*pp) + 3) & ~(ULONG_PTR)3);
}

static void gui_dlg_put_word(BYTE **pp, WORD v)
{
    memcpy(*pp, &v, 2);
    *pp += 2;
}

static void gui_dlg_put_dword(BYTE **pp, DWORD v)
{
    memcpy(*pp, &v, 4);
    *pp += 4;
}

static void gui_dlg_item(BYTE **pp, DWORD style, short x, short y, short cx, short cy,
                         WORD id, WORD clsAtom, const wchar_t *text)
{
    gui_dlg_align_bytes(pp);
    BYTE *it = *pp;
    memcpy(it + 0, &style, 4);
    DWORD ex = 0;
    memcpy(it + 4, &ex, 4);
    memcpy(it + 8, &x, 2); memcpy(it + 10, &y, 2);
    memcpy(it + 12, &cx, 2); memcpy(it + 14, &cy, 2);
    memcpy(it + 16, &id, 2);
    *pp += 18;
    gui_dlg_put_word(pp, 0xFFFF);
    gui_dlg_put_word(pp, clsAtom);
    gui_dlg_put_wstr(pp, text);
    gui_dlg_put_word(pp, 0); /* no creation data */
}

static INT_PTR CALLBACK gui_pw_dlgproc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    VfPwContext *ctx = (VfPwContext *)(LONG_PTR)GetWindowLongPtrW(dlg, DWLP_USER);
    switch (msg) {
    case WM_INITDIALOG:
        ctx = (VfPwContext *)lp;
        SetWindowLongPtrW(dlg, DWLP_USER, (LONG_PTR)ctx);
        if (G.f_body) {
            HWND c = GetWindow(dlg, GW_CHILD);
            while (c) {
                SendMessageW(c, WM_SETFONT, (WPARAM)G.f_body, TRUE);
                c = GetWindow(c, GW_HWNDNEXT);
            }
        }
        if (ctx) {
            if (ctx->title) SetWindowTextW(dlg, ctx->title);
            SetDlgItemTextW(dlg, 102, ctx->label ? ctx->label : L"此归档受密码保护，请输入密码：");
        }
        if (ctx && ctx->initial) SetDlgItemTextW(dlg, 101, ctx->initial);
        if (ctx && !ctx->masked) SendDlgItemMessageW(dlg, 101, EM_SETPASSWORDCHAR, 0, 0);
        SetDlgItemTextW(dlg, 103, L"确定");
        SetDlgItemTextW(dlg, 104, L"取消");
        SetFocus(GetDlgItem(dlg, 101));
        if (ctx && ctx->initial) SendDlgItemMessageW(dlg, 101, EM_SETSEL, 0, -1);
        return FALSE;
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK) {
            if (ctx && ctx->out) {
                GetDlgItemTextW(dlg, 101, ctx->out, (int)ctx->cap);
                ctx->accepted = ctx->out[0] ? 1 : 0;
            }
            EndDialog(dlg, ctx && ctx->accepted ? IDOK : IDCANCEL);
            return TRUE;
        }
        if (LOWORD(wp) == IDCANCEL) {
            if (ctx) ctx->accepted = 0;
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
        return FALSE;
    case WM_CLOSE:
        if (ctx) ctx->accepted = 0;
        EndDialog(dlg, IDCANCEL);
        return TRUE;
    }
    return FALSE;
}

static int gui_prompt_text_ex(wchar_t *out, size_t cap, const wchar_t *title, const wchar_t *label,
                              const wchar_t *initial, int masked)
{
    BYTE buf[2048];
    memset(buf, 0, sizeof(buf));
    BYTE *p = buf;
    DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_CENTER;
    DWORD ex = 0;
    WORD cdit = 4;
    short x = 0, y = 0, cx = 236, cy = 96;
    gui_dlg_put_dword(&p, style);
    gui_dlg_put_dword(&p, ex);
    gui_dlg_put_word(&p, cdit);
    memcpy(p, &x, 2); p += 2; memcpy(p, &y, 2); p += 2;
    memcpy(p, &cx, 2); p += 2; memcpy(p, &cy, 2); p += 2;
    gui_dlg_put_word(&p, 0); /* no menu */
    gui_dlg_put_word(&p, 0); /* default dialog class */
    gui_dlg_put_wstr(&p, L"输入密码 · Vefurl");
    gui_dlg_item(&p, WS_CHILD | WS_VISIBLE | SS_LEFT, 12, 12, 210, 20, 102, 0x0082, L"此归档受密码保护，请输入密码：");
    gui_dlg_item(&p, WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | ES_PASSWORD | ES_AUTOHSCROLL, 12, 34, 210, 16, 101, 0x0081, L"");
    gui_dlg_item(&p, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 104, 62, 58, 16, IDOK, 0x0080, L"确定");
    gui_dlg_item(&p, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 168, 62, 54, 16, IDCANCEL, 0x0080, L"取消");
    VfPwContext ctx;
    ctx.out = out;
    ctx.cap = cap;
    ctx.accepted = 0;
    ctx.title = title;
    ctx.label = label;
    ctx.initial = initial;
    ctx.masked = masked;
    if (out && cap > 0) out[0] = 0;
    INT_PTR r = DialogBoxIndirectParamW(GetModuleHandleW(NULL), (LPCDLGTEMPLATEW)buf,
                                        G.hwnd, gui_pw_dlgproc, (LPARAM)&ctx);
    if (r == -1) {
        vf_err("错误: 无法显示密码输入对话框\n");
        return 0;
    }
    return ctx.accepted && out && out[0] ? 1 : 0;
}

static int gui_prompt_password(wchar_t *out, size_t cap)
{
    return gui_prompt_text_ex(out, cap, L"输入密码 · Vefurl", L"此归档受密码保护，请输入密码：", NULL, 1);
}

static INT_PTR CALLBACK gui_settings_dlgproc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    (void)lp;
    switch (msg) {
    case WM_INITDIALOG:
        if (G.f_body) {
            HWND c = GetWindow(dlg, GW_CHILD);
            while (c) {
                SendMessageW(c, WM_SETFONT, (WPARAM)G.f_body, TRUE);
                c = GetWindow(c, GW_HWNDNEXT);
            }
        }
        CheckDlgButton(dlg, 201, G.auto_close_quick ? BST_CHECKED : BST_UNCHECKED);
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK) {
            G.auto_close_quick = IsDlgButtonChecked(dlg, 201) == BST_CHECKED ? 1 : 0;
            gui_save_auto_close(G.auto_close_quick);
            gui_set_status(L"设置已保存：解压到当前文件夹完成后%s自动关闭",
                           G.auto_close_quick ? L"会" : L"不会");
            EndDialog(dlg, IDOK);
            return TRUE;
        }
        if (LOWORD(wp) == IDCANCEL) {
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
        return FALSE;
    case WM_CLOSE:
        EndDialog(dlg, IDCANCEL);
        return TRUE;
    }
    return FALSE;
}

static void gui_open_settings_dialog(void)
{
    BYTE buf[2048];
    memset(buf, 0, sizeof(buf));
    BYTE *p = buf;
    gui_dlg_put_dword(&p, WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_CENTER);
    gui_dlg_put_dword(&p, 0);
    gui_dlg_put_word(&p, 5);
    short x = 0, y = 0, cx = 380, cy = 172;
    memcpy(p, &x, 2); p += 2; memcpy(p, &y, 2); p += 2;
    memcpy(p, &cx, 2); p += 2; memcpy(p, &cy, 2); p += 2;
    gui_dlg_put_word(&p, 0);
    gui_dlg_put_word(&p, 0);
    gui_dlg_put_wstr(&p, L"设置 · Vefurl");
    gui_dlg_item(&p, WS_CHILD | WS_VISIBLE | SS_LEFT, 12, 10, 356, 20, 102, 0x0082, L"解压完成后行为");
    gui_dlg_item(&p, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, 12, 38, 356, 30, 201, 0x0080,
                 L"“解压到当前文件夹”完成后自动关闭 Vefurl");
    gui_dlg_item(&p, WS_CHILD | WS_VISIBLE | SS_LEFT, 12, 76, 356, 34, 103, 0x0082,
                 L"解压完成后会在窗口底部显示 1.5 秒“解压成功”提示。");
    gui_dlg_item(&p, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 206, 134, 68, 18, IDOK, 0x0080, L"确定");
    gui_dlg_item(&p, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 280, 134, 68, 18, IDCANCEL, 0x0080, L"取消");
    DialogBoxIndirectParamW(GetModuleHandleW(NULL), (LPCDLGTEMPLATEW)buf, G.hwnd,
                            gui_settings_dlgproc, 0);
}

static int gui_prompt_new_password(wchar_t *out, size_t cap)
{
    return gui_prompt_text_ex(out, cap, L"设置密码 · Vefurl", L"为加密归档设置密码（不会保存到磁盘）：", NULL, 1);
}

typedef struct {
    const wchar_t *title;
    const wchar_t *text;
} VfTextViewCtx;

static INT_PTR CALLBACK gui_textview_dlgproc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    VfTextViewCtx *ctx = (VfTextViewCtx *)(LONG_PTR)GetWindowLongPtrW(dlg, DWLP_USER);
    switch (msg) {
    case WM_INITDIALOG:
        ctx = (VfTextViewCtx *)lp;
        SetWindowLongPtrW(dlg, DWLP_USER, (LONG_PTR)ctx);
        if (ctx) {
            if (ctx->title) SetWindowTextW(dlg, ctx->title);
            if (G.f_body) {
                HWND c = GetWindow(dlg, GW_CHILD);
                while (c) {
                    SendMessageW(c, WM_SETFONT, (WPARAM)G.f_body, TRUE);
                    c = GetWindow(c, GW_HWNDNEXT);
                }
            }
            SetDlgItemTextW(dlg, 101, ctx->text ? ctx->text : L"");
        }
        SetDlgItemTextW(dlg, 103, L"关闭");
        SetDlgItemTextW(dlg, 102, L"只读文本预览（最多读取前 512 KB）");
        SetFocus(GetDlgItem(dlg, 101));
        return FALSE;
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL) {
            EndDialog(dlg, LOWORD(wp));
            return TRUE;
        }
        return FALSE;
    case WM_CLOSE:
        EndDialog(dlg, IDCANCEL);
        return TRUE;
    }
    return FALSE;
}

static void gui_show_text_dialog(const wchar_t *title, const wchar_t *text)
{
    BYTE buf[2048];
    memset(buf, 0, sizeof(buf));
    BYTE *p = buf;
    DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_CENTER;
    gui_dlg_put_dword(&p, style);
    gui_dlg_put_dword(&p, 0);
    gui_dlg_put_word(&p, 3); /* static, edit, button */
    short x = 0, y = 0, cx = 560, cy = 352;
    memcpy(p, &x, 2); p += 2; memcpy(p, &y, 2); p += 2;
    memcpy(p, &cx, 2); p += 2; memcpy(p, &cy, 2); p += 2;
    gui_dlg_put_word(&p, 0);
    gui_dlg_put_word(&p, 0);
    gui_dlg_put_wstr(&p, L"文本预览 · Vefurl");
    gui_dlg_item(&p, WS_CHILD | WS_VISIBLE | SS_LEFT, 8, 6, 540, 18, 102, 0x0082, L"只读文本预览（最多读取前 512 KB）");
    gui_dlg_item(&p, WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | WS_HSCROLL | WS_TABSTOP |
                    ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_NOHIDESEL,
                 8, 26, 544, 300, 101, 0x0081, L"");
    gui_dlg_item(&p, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 244, 330, 62, 16, IDOK, 0x0080, L"关闭");
    VfTextViewCtx ctx;
    ctx.title = title;
    ctx.text = text;
    DialogBoxIndirectParamW(GetModuleHandleW(NULL), (LPCDLGTEMPLATEW)buf, G.hwnd,
                            gui_textview_dlgproc, (LPARAM)&ctx);
}

typedef struct {
    wchar_t *out;
    size_t cap;
    const wchar_t *title;
    const wchar_t *initial;
    int accepted;
} VfEditTextCtx;

static INT_PTR CALLBACK gui_edittext_dlgproc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    VfEditTextCtx *ctx = (VfEditTextCtx *)(LONG_PTR)GetWindowLongPtrW(dlg, DWLP_USER);
    switch (msg) {
    case WM_INITDIALOG:
        ctx = (VfEditTextCtx *)lp;
        SetWindowLongPtrW(dlg, DWLP_USER, (LONG_PTR)ctx);
        if (ctx) {
            if (ctx->title) SetWindowTextW(dlg, ctx->title);
            if (G.f_body) {
                HWND c = GetWindow(dlg, GW_CHILD);
                while (c) {
                    SendMessageW(c, WM_SETFONT, (WPARAM)G.f_body, TRUE);
                    c = GetWindow(c, GW_HWNDNEXT);
                }
            }
            SetDlgItemTextW(dlg, 101, ctx->initial ? ctx->initial : L"");
            if (ctx->cap > 1)
                SendDlgItemMessageW(dlg, 101, EM_SETLIMITTEXT, (WPARAM)(ctx->cap - 1), 0);
        }
        SetDlgItemTextW(dlg, 103, L"取消");
        SetDlgItemTextW(dlg, 102, L"支持多行文本；UTF-8，最多 65535 字节（留空可清除）：");
        SetFocus(GetDlgItem(dlg, 101));
        return FALSE;
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK) {
            if (ctx && ctx->out && ctx->cap > 0) {
                GetDlgItemTextW(dlg, 101, ctx->out, (int)ctx->cap);
                ctx->accepted = 1;
            }
            EndDialog(dlg, IDOK);
            return TRUE;
        }
        if (LOWORD(wp) == IDCANCEL) {
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
        return FALSE;
    case WM_CLOSE:
        EndDialog(dlg, IDCANCEL);
        return TRUE;
    }
    return FALSE;
}

static int gui_prompt_multiline_text(const wchar_t *title, const wchar_t *initial,
                                     wchar_t *out, size_t cap)
{
    if (!out || cap == 0) return 0;
    out[0] = 0;
    BYTE buf[2048];
    memset(buf, 0, sizeof(buf));
    BYTE *p = buf;
    gui_dlg_put_dword(&p, WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_CENTER);
    gui_dlg_put_dword(&p, 0);
    gui_dlg_put_word(&p, 4);
    short x = 0, y = 0, cx = 560, cy = 352;
    memcpy(p, &x, 2); p += 2; memcpy(p, &y, 2); p += 2;
    memcpy(p, &cx, 2); p += 2; memcpy(p, &cy, 2); p += 2;
    gui_dlg_put_word(&p, 0);
    gui_dlg_put_word(&p, 0);
    gui_dlg_put_wstr(&p, L"ZIP 注释 · Vefurl");
    gui_dlg_item(&p, WS_CHILD | WS_VISIBLE | SS_LEFT, 8, 6, 540, 18, 102, 0x0082,
                 L"支持多行文本；UTF-8，最多 65535 字节（留空可清除）：");
    gui_dlg_item(&p, WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | WS_HSCROLL | WS_TABSTOP |
                    ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_WANTRETURN,
                 8, 26, 544, 300, 101, 0x0081, L"");
    gui_dlg_item(&p, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 184, 330, 62, 16, IDOK, 0x0080, L"保存");
    gui_dlg_item(&p, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 252, 330, 62, 16, IDCANCEL, 0x0080, L"取消");
    VfEditTextCtx ctx;
    ctx.out = out;
    ctx.cap = cap;
    ctx.title = title;
    ctx.initial = initial;
    ctx.accepted = 0;
    DialogBoxIndirectParamW(GetModuleHandleW(NULL), (LPCDLGTEMPLATEW)buf, G.hwnd,
                            gui_edittext_dlgproc, (LPARAM)&ctx);
    return ctx.accepted ? 1 : 0;
}

static int gui_is_text_preview_ext(const wchar_t *name)
{
    const wchar_t *dot = wcsrchr(name, L'.');
    if (!dot) return 0;
    static const wchar_t *exts[] = {
        L".txt", L".md", L".markdown", L".log", L".csv", L".tsv", L".json", L".xml",
        L".html", L".htm", L".css", L".js", L".ts", L".c", L".h", L".cpp", L".hpp",
        L".py", L".ps1", L".bat", L".cmd", L".ini", L".cfg", L".conf", L".yaml",
        L".yml", L".toml", L".sql", L".cs", L".java", L".go", L".rs", L".lua",
        L".sh", L".jsonl", L".properties", L".tex"
    };
    for (size_t i = 0; i < sizeof(exts) / sizeof(exts[0]); i++)
        if (_wcsicmp(dot, exts[i]) == 0) return 1;
    return 0;
}

static wchar_t *gui_read_text_preview_file(const wchar_t *path)
{
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    LARGE_INTEGER sz;
    if (!GetFileSizeEx(h, &sz) || sz.QuadPart < 0) { CloseHandle(h); return NULL; }
    DWORD want = sz.QuadPart > 512 * 1024 ? 512 * 1024 : (DWORD)sz.QuadPart;
    unsigned char *bytes = (unsigned char *)malloc((size_t)want + 2);
    if (!bytes) { CloseHandle(h); return NULL; }
    DWORD total = 0, got = 0;
    while (total < want) {
        if (!ReadFile(h, bytes + total, want - total, &got, NULL) || got == 0) break;
        total += got;
    }
    CloseHandle(h);
    size_t off = 0;
    int utf16 = 0;
    if (total >= 2 && bytes[0] == 0xFF && bytes[1] == 0xFE) { off = 2; utf16 = 1; }
    else if (total >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF) off = 3;
    wchar_t *w = NULL;
    if (utf16) {
        size_t wc = (total - off) / 2;
        w = (wchar_t *)malloc((wc + 2) * sizeof(wchar_t));
        if (w) {
            for (size_t i = 0; i < wc; i++) w[i] = (wchar_t)(bytes[off + i * 2] | ((wchar_t)bytes[off + i * 2 + 1] << 8));
            w[wc] = 0;
        }
    } else {
        int flags = off ? 0 : MB_ERR_INVALID_CHARS;
        int need = MultiByteToWideChar(CP_UTF8, flags, (const char *)bytes + off, (int)(total - off), NULL, 0);
        if (need <= 0) need = MultiByteToWideChar(CP_ACP, 0, (const char *)bytes + off, (int)(total - off), NULL, 0);
        if (need > 0) {
            w = (wchar_t *)malloc(((size_t)need + 2) * sizeof(wchar_t));
            if (w) {
                if (MultiByteToWideChar(CP_UTF8, flags, (const char *)bytes + off, (int)(total - off), w, need) <= 0)
                    MultiByteToWideChar(CP_ACP, 0, (const char *)bytes + off, (int)(total - off), w, need);
                w[need] = 0;
            }
        }
    }
    free(bytes);
    if (!w) return NULL;
    if (sz.QuadPart > want) {
        size_t wl = wcslen(w);
        wchar_t note[128];
        _snwprintf(note, 128, L"\n\n… 预览已截断（总共 %llu 字节）", (unsigned long long)sz.QuadPart);
        note[127] = 0;
        wchar_t *nw = (wchar_t *)realloc(w, (wl + wcslen(note) + 2) * sizeof(wchar_t));
        if (nw) { w = nw; wcscat(w, note); }
    }
    return w;
}

static int gui_try_text_preview(const wchar_t *path, const wchar_t *display_name)
{
    if (!gui_is_text_preview_ext(display_name)) return 0;
    wchar_t *text = gui_read_text_preview_file(path);
    if (!text) return 0;
    wchar_t title[640];
    _snwprintf(title, 640, L"文本预览 · %ls", display_name);
    title[639] = 0;
    gui_show_text_dialog(title, text);
    free(text);
    gui_set_status(L"已在内置文本预览中打开：%ls", display_name);
    return 1;
}

typedef struct {
    const wchar_t *title;
    VfgImage *image;
    HBITMAP src;
    HBITMAP scaled;
    int iw, ih;
} VfImageViewCtx;

static INT_PTR CALLBACK gui_imageview_dlgproc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    VfImageViewCtx *ctx = (VfImageViewCtx *)(LONG_PTR)GetWindowLongPtrW(dlg, DWLP_USER);
    switch (msg) {
    case WM_INITDIALOG:
        ctx = (VfImageViewCtx *)lp;
        SetWindowLongPtrW(dlg, DWLP_USER, (LONG_PTR)ctx);
        if (ctx) {
            if (ctx->title) SetWindowTextW(dlg, ctx->title);
            if (G.f_body) {
                HWND c = GetWindow(dlg, GW_CHILD);
                while (c) {
                    SendMessageW(c, WM_SETFONT, (WPARAM)G.f_body, TRUE);
                    c = GetWindow(c, GW_HWNDNEXT);
                }
            }
            HWND picture = GetDlgItem(dlg, 101);
            RECT rc;
            if (picture && GetClientRect(picture, &rc) && rc.right > 0 && rc.bottom > 0) {
                int maxw = rc.right, maxh = rc.bottom;
                double scale = 1.0;
                if (ctx->iw > maxw || ctx->ih > maxh) {
                    double sx = (double)maxw / (double)ctx->iw;
                    double sy = (double)maxh / (double)ctx->ih;
                    scale = sx < sy ? sx : sy;
                }
                int nw = (int)(ctx->iw * scale), nh = (int)(ctx->ih * scale);
                if (nw < 1) nw = 1;
                if (nh < 1) nh = 1;
                HDC scr = GetDC(NULL);
                HDC mem = CreateCompatibleDC(scr);
                HDC mem2 = CreateCompatibleDC(scr);
                HBITMAP scaled = CreateCompatibleBitmap(scr, nw, nh);
                HGDIOBJ o1 = SelectObject(mem, scaled);
                HGDIOBJ o2 = SelectObject(mem2, ctx->src);
                SetStretchBltMode(mem, HALFTONE);
                StretchBlt(mem, 0, 0, nw, nh, mem2, 0, 0, ctx->iw, ctx->ih, SRCCOPY);
                SelectObject(mem2, o2);
                SelectObject(mem, o1);
                DeleteDC(mem2);
                DeleteDC(mem);
                ReleaseDC(NULL, scr);
                ctx->scaled = scaled;
                SendMessageW(picture, STM_SETIMAGE, IMAGE_BITMAP, (LPARAM)scaled);
            }
        }
        SetDlgItemTextW(dlg, 102, L"关闭");
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL) {
            EndDialog(dlg, LOWORD(wp));
            return TRUE;
        }
        return FALSE;
    case WM_CLOSE:
        EndDialog(dlg, IDCANCEL);
        return TRUE;
    }
    return FALSE;
}

static int gui_show_image_dialog(const wchar_t *path, const wchar_t *display_name)
{
    VfgImage *img = NULL;
    if (!G.gp_ready || GdipCreateBitmapFromFile(path, &img) != 0 || !img)
        return 0;
    HBITMAP src = NULL;
    if (GdipCreateHBITMAPFromBitmap(img, &src, 0xFFFFFFFF) != 0 || !src) {
        GdipDisposeImage(img);
        return 0;
    }
    BITMAP bm;
    if (!GetObjectW(src, sizeof(bm), &bm) || bm.bmWidth <= 0 || bm.bmHeight <= 0) {
        DeleteObject(src);
        GdipDisposeImage(img);
        return 0;
    }
    BYTE buf[2048];
    memset(buf, 0, sizeof(buf));
    BYTE *p = buf;
    gui_dlg_put_dword(&p, WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_CENTER);
    gui_dlg_put_dword(&p, 0);
    gui_dlg_put_word(&p, 2);
    short x = 0, y = 0, cx = 560, cy = 352;
    memcpy(p, &x, 2); p += 2; memcpy(p, &y, 2); p += 2;
    memcpy(p, &cx, 2); p += 2; memcpy(p, &cy, 2); p += 2;
    gui_dlg_put_word(&p, 0);
    gui_dlg_put_word(&p, 0);
    gui_dlg_put_wstr(&p, L"图片预览 · Vefurl");
    gui_dlg_item(&p, WS_CHILD | WS_VISIBLE | SS_BITMAP | SS_CENTERIMAGE, 8, 8, 544, 306, 101, 0x0082, L"");
    gui_dlg_item(&p, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 244, 330, 62, 16, IDOK, 0x0080, L"关闭");
    wchar_t title[640];
    _snwprintf(title, 640, L"图片预览 · %ls", display_name);
    title[639] = 0;
    VfImageViewCtx ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.title = title;
    ctx.image = img;
    ctx.src = src;
    ctx.iw = bm.bmWidth;
    ctx.ih = bm.bmHeight;
    DialogBoxIndirectParamW(GetModuleHandleW(NULL), (LPCDLGTEMPLATEW)buf, G.hwnd,
                            gui_imageview_dlgproc, (LPARAM)&ctx);
    if (ctx.scaled) DeleteObject(ctx.scaled);
    DeleteObject(src);
    GdipDisposeImage(img);
    gui_set_status(L"已在内置图片预览中打开：%ls", display_name);
    return 1;
}

static int gui_is_image_preview_ext(const wchar_t *name)
{
    const wchar_t *dot = wcsrchr(name, L'.');
    if (!dot) return 0;
    static const wchar_t *exts[] = {
        L".png", L".jpg", L".jpeg", L".bmp", L".gif", L".tif", L".tiff", L".ico"
    };
    for (size_t i = 0; i < sizeof(exts) / sizeof(exts[0]); i++)
        if (_wcsicmp(dot, exts[i]) == 0) return 1;
    return 0;
}

static int gui_try_image_preview(const wchar_t *path, const wchar_t *display_name)
{
    if (!gui_is_image_preview_ext(display_name)) return 0;
    return gui_show_image_dialog(path, display_name);
}

static int gui_get_password(void)
{
    if (G.password_cached) return 1;
    if (!gui_prompt_password(G.password, sizeof(G.password) / sizeof(G.password[0])))
        return 0;
    G.password_cached = 1;
    return 1;
}

static int gui_has_encrypted_entries(void)
{
    for (int i = 0; i < G.entry_count; i++)
        if (G.entries[i].encrypted) return 1;
    return 0;
}

/* ------------------------------------------------------------------ */
/* Optional multi-format backend: 7za.exe (separate process, no console) */
/* ------------------------------------------------------------------ */

static int gui_7z_append_arg(wchar_t *dst, size_t cap, const wchar_t *arg)
{
    size_t used = wcslen(dst);
    if (used + 3 >= cap) return 0;
    dst[used++] = L' ';
    dst[used++] = L'"';
    for (const wchar_t *p = arg; *p; p++) {
        if (*p == L'"' || used + 3 >= cap) return 0;
        dst[used++] = *p;
    }
    size_t tb = 0;
    const wchar_t *q = arg + wcslen(arg);
    while (q > arg && q[-1] == L'\\') { tb++; q--; }
    while (tb--) {
        if (used + 3 >= cap) return 0;
        dst[used++] = L'\\';
    }
    dst[used++] = L'"';
    dst[used] = 0;
    return 1;
}

typedef LONG (WINAPI *VfNtProcessFn)(HANDLE);
static VfNtProcessFn gui_nt_suspend_proc = NULL;
static VfNtProcessFn gui_nt_resume_proc = NULL;
static int gui_nt_process_inited = 0;

static void gui_init_nt_process(void)
{
    if (gui_nt_process_inited) return;
    gui_nt_process_inited = 1;
    HMODULE h = GetModuleHandleW(L"ntdll.dll");
    if (!h) return;
    FARPROC fp = GetProcAddress(h, "NtSuspendProcess");
    if (fp) memcpy(&gui_nt_suspend_proc, &fp, sizeof(fp));
    fp = GetProcAddress(h, "NtResumeProcess");
    if (fp) memcpy(&gui_nt_resume_proc, &fp, sizeof(fp));
}

static int gui_suspend_process(HANDLE p)
{
    gui_init_nt_process();
    return gui_nt_suspend_proc && gui_nt_suspend_proc(p) >= 0;
}

static int gui_resume_process(HANDLE p)
{
    gui_init_nt_process();
    return gui_nt_resume_proc && gui_nt_resume_proc(p) >= 0;
}

static int gui_run_tool_args_ex(const wchar_t *exe, const wchar_t *tool_name, const wchar_t *args,
                                const wchar_t *cwd, char **out_utf8, DWORD *exit_code)
{
    if (out_utf8) *out_utf8 = NULL;
    if (exit_code) *exit_code = 1;
    wchar_t cmd[32768];
    int cn = _snwprintf(cmd, 32768, L"\"%ls\" %ls", exe, args);
    cmd[32767] = 0;
    if (cn < 0 || cn >= 32768) {
        vf_err("错误: 命令行过长\n");
        return 0;
    }
    wchar_t tempdir[1024];
    if (GetTempPathW(1024, tempdir) == 0) tempdir[0] = 0;
    static LONG seq = 0;
    seq++;
    wchar_t tempfile[2048];
    _snwprintf(tempfile, 2048, L"%lsvefurl7z-%lu-%ld.out", tempdir, (unsigned long)GetCurrentProcessId(), (long)seq);
    tempfile[2047] = 0;
    SECURITY_ATTRIBUTES sa;
    memset(&sa, 0, sizeof(sa));
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    HANDLE hout = CreateFileW(tempfile, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY, NULL);
    if (hout == INVALID_HANDLE_VALUE) {
        vf_err("错误: 无法创建 7za 临时输出文件\n");
        return 0;
    }
    HANDLE hnul = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              &sa, OPEN_EXISTING, 0, NULL);
    STARTUPINFOW si;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = hout;
    si.hStdError = hout;
    si.hStdInput = (hnul == INVALID_HANDLE_VALUE) ? NULL : hnul;
    PROCESS_INFORMATION pi;
    memset(&pi, 0, sizeof(pi));
    BOOL ok = CreateProcessW(exe, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, cwd, &si, &pi);
    if (!ok) {
        DWORD e = GetLastError();
        CloseHandle(hout);
        if (hnul != INVALID_HANDLE_VALUE) CloseHandle(hnul);
        DeleteFileW(tempfile);
        vf_err("错误: 无法启动 %ls（系统错误 %lu）\n", tool_name, e);
        return 0;
    }
    int suspended = 0;
    for (;;) {
        if (G.busy && G.paused && !suspended) {
            if (gui_suspend_process(pi.hProcess)) suspended = 1;
        } else if ((!G.busy || !G.paused) && suspended) {
            gui_resume_process(pi.hProcess);
            suspended = 0;
        }
        DWORD wr = WaitForSingleObject(pi.hProcess, 50);
        if (wr != WAIT_TIMEOUT) break;
        if (G.busy) {
            gui_pump_busy();
            if (G.dirty) gui_redraw();
        }
        if (G.busy && G.cancel_requested) {
            if (suspended) { gui_resume_process(pi.hProcess); suspended = 0; }
            TerminateProcess(pi.hProcess, 255);
            WaitForSingleObject(pi.hProcess, 2000);
            break;
        }
    }
    if (suspended) gui_resume_process(pi.hProcess);
    DWORD ec = 0;
    GetExitCodeProcess(pi.hProcess, &ec);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    if (hnul != INVALID_HANDLE_VALUE) CloseHandle(hnul);
    LARGE_INTEGER sz;
    LONGLONG total_readable = 0;
    if (GetFileSizeEx(hout, &sz) && sz.QuadPart > 0)
        total_readable = sz.QuadPart > 64LL * 1024 * 1024 ? 64LL * 1024 * 1024 : sz.QuadPart;
    SetFilePointer(hout, 0, NULL, FILE_BEGIN);
    char *buf = (char *)malloc((size_t)total_readable + 2);
    if (!buf) {
        CloseHandle(hout);
        DeleteFileW(tempfile);
        vf_err("错误: 内存不足\n");
        return 0;
    }
    DWORD total = 0, got = 0;
    while (total < (DWORD)total_readable) {
        if (!ReadFile(hout, buf + total, (DWORD)((DWORD)total_readable - total), &got, NULL) || got == 0) break;
        total += got;
    }
    buf[total] = 0;
    buf[total + 1] = 0;
    CloseHandle(hout);
    DeleteFileW(tempfile);
    if (out_utf8) *out_utf8 = buf; else free(buf);
    if (exit_code) *exit_code = ec;
    return 1;
}

static int gui_run_7za_args_ex(const wchar_t *args, const wchar_t *cwd, char **out_utf8, DWORD *exit_code)
{
    wchar_t exe[2048];
    DWORD n = GetModuleFileNameW(NULL, exe, 2048);
    if (n == 0 || n >= 2048) {
        vf_err("错误: 无法定位应用程序目录\n");
        return 0;
    }
    wchar_t *slash = wcsrchr(exe, L'\\');
    if (!slash) return 0;
    wcscpy(slash + 1, L"7za.exe");
    if (GetFileAttributesW(exe) == INVALID_FILE_ATTRIBUTES) {
        vf_err("错误: 缺少 7za.exe（位于 vefurl.exe 同目录），无法处理非 ZIP 格式\n");
        return 0;
    }
    return gui_run_tool_args_ex(exe, L"7za.exe", args, cwd, out_utf8, exit_code);
}

static int gui_run_tar_args(const wchar_t *args, char **out_utf8, DWORD *exit_code)
{
    wchar_t exe[2048];
    UINT n = GetSystemDirectoryW(exe, 2048);
    if (n == 0 || n >= 2048) {
        vf_err("错误: 无法定位系统目录\n");
        return 0;
    }
    wcscat(exe, L"\\tar.exe");
    if (GetFileAttributesW(exe) == INVALID_FILE_ATTRIBUTES) {
        vf_err("错误: 缺少系统 tar.exe（bsdtar），无法处理 RAR/ISO 归档\n");
        return 0;
    }
    return gui_run_tool_args_ex(exe, L"tar.exe", args, NULL, out_utf8, exit_code);
}

/* bsdtar switches to UTF-16LE with a BOM when its listing contains names
 * outside the active ANSI code page. Normalize that to UTF-8 for parsing. */
static char *gui_tar_output_to_utf8(char *raw)
{
    if (!raw) return NULL;
    unsigned char *b = (unsigned char *)raw;
    if (b[0] == 0xFF && b[1] == 0xFE) {
        const wchar_t *ws = (const wchar_t *)(raw + 2);
        size_t wl = wcslen(ws);
        int need = WideCharToMultiByte(CP_UTF8, 0, ws, (int)wl, NULL, 0, NULL, NULL);
        if (need < 0) return raw;
        char *u = (char *)malloc((size_t)need + 1);
        if (!u) return raw;
        if (need > 0)
            WideCharToMultiByte(CP_UTF8, 0, ws, (int)wl, u, need, NULL, NULL);
        u[need] = 0;
        free(raw);
        return u;
    }
    return raw;
}

static wchar_t *gui_tar_name_to_wide(const char *s)
{
    wchar_t *w = vf_utf8_to_wide(s);
    if (w) return w;
    int n = MultiByteToWideChar(CP_ACP, 0, s, -1, NULL, 0);
    if (n <= 0) return NULL;
    w = (wchar_t *)malloc((size_t)n * sizeof(wchar_t));
    if (!w) return NULL;
    if (!MultiByteToWideChar(CP_ACP, 0, s, -1, w, n)) {
        free(w);
        return NULL;
    }
    return w;
}

static int gui_run_7za_args(const wchar_t *args, char **out_utf8, DWORD *exit_code)
{
    return gui_run_7za_args_ex(args, NULL, out_utf8, exit_code);
}

static time_t gui_parse_7z_time(const wchar_t *s)
{
    int y, mo, d, h, mi, se;
    if (!s || swscanf(s, L"%d-%d-%d %d:%d:%d", &y, &mo, &d, &h, &mi, &se) < 6)
        return 0;
    struct tm t;
    memset(&t, 0, sizeof(t));
    t.tm_year = y - 1900; t.tm_mon = mo - 1; t.tm_mday = d;
    t.tm_hour = h; t.tm_min = mi; t.tm_sec = se;
    t.tm_isdst = -1;
    return mktime(&t);
}

static void gui_external_free_array(VfGuiEntry *arr, int n)
{
    if (!arr) return;
    for (int i = 0; i < n; i++) free(arr[i].path);
    free(arr);
}

static int gui_contains_ci(const char *hay, const char *needle)
{
    size_t nl = strlen(needle);
    if (!nl) return 1;
    for (const char *p = hay; *p; p++) {
        size_t i = 0;
        while (i < nl && p[i] && tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i])) i++;
        if (i == nl) return 1;
    }
    return 0;
}

static int gui_parse_external_entries(const wchar_t *full_path, const wchar_t *password,
                                      VfGuiEntry **out_entries,
                                      int *out_count, int *out_encrypted)
{
    *out_entries = NULL;
    *out_count = 0;
    if (out_encrypted) *out_encrypted = 0;
    wchar_t args[32768];
    wcscpy(args, L"l -slt -ba -sccUTF-8");
    if (password && password[0]) {
        wchar_t pwopt[320];
        _snwprintf(pwopt, 320, L"-p%ls", password);
        pwopt[319] = 0;
        if (!gui_7z_append_arg(args, 32768, pwopt)) {
            vf_err("错误: 密码包含不支持的字符，无法调用 7za\n");
            return 0;
        }
    }
    if (!gui_7z_append_arg(args, 32768, full_path)) {
        vf_err("错误: 归档路径过长或不支持引号\n");
        return 0;
    }
    char *out = NULL;
    DWORD ec = 0;
    if (!gui_run_7za_args(args, &out, &ec))
        return 0;
    if (ec != 0) {
        if (gui_contains_ci(out, "password")) {
            vf_err("此归档需要密码才能列出条目\n");
            free(out);
            return -1;
        }
        vf_err("错误: 7za 无法列出归档（退出码 %lu）\n", (unsigned long)ec);
        free(out);
        return 0;
    }
    {
        size_t ol = strlen(out);
        char *grown = (char *)realloc(out, ol + 3);
        if (grown) {
            out = grown;
            if (ol == 0 || out[ol - 1] != '\n') out[ol++] = '\n';
            out[ol++] = '\n';
            out[ol] = 0;
        }
    }
    VfGuiEntry *arr = NULL;
    int n = 0, cap = 0;
    wchar_t cur_path[4096] = L"";
    wchar_t cur_method[32] = L"";
    uint64_t cur_size = 0, cur_comp = 0;
    int cur_dir = 0, cur_encrypted = 0;
    time_t cur_time = 0;
    char *p = out;
    int any_encrypted = 0;
    while (p) {
        char *line = p;
        char *nl = strchr(p, '\n');
        if (nl) { *nl = 0; p = nl + 1; } else { p = NULL; }
        size_t ll = strlen(line);
        while (ll > 0 && (line[ll - 1] == '\r')) line[--ll] = 0;
        if (ll == 0) {
            if (cur_path[0]) {
                if (n == cap) {
                    int nc = cap ? cap * 2 : 64;
                    VfGuiEntry *na = (VfGuiEntry *)realloc(arr, (size_t)nc * sizeof(VfGuiEntry));
                    if (!na) { gui_external_free_array(arr, n); free(out); vf_err("错误: 内存不足\n"); return 0; }
                    arr = na; cap = nc;
                }
                VfGuiEntry *e = &arr[n];
                memset(e, 0, sizeof(*e));
                e->index = (mz_uint)n;
                e->path = vf_dup_w(cur_path);
                if (!e->path) { gui_external_free_array(arr, n); free(out); vf_err("错误: 内存不足\n"); return 0; }
                e->is_dir = cur_dir;
                e->size = cur_size;
                e->comp = cur_comp;
                e->mtime = cur_time;
                e->encrypted = cur_encrypted;
                e->supported = !cur_encrypted;
                wcsncpy(e->method_label, cur_method[0] ? cur_method : (cur_dir ? L"—" : L"—"), 31);
                e->method_label[31] = 0;
                if (cur_encrypted) any_encrypted = 1;
                n++;
            }
            cur_path[0] = 0; cur_method[0] = 0; cur_size = cur_comp = 0;
            cur_dir = cur_encrypted = 0; cur_time = 0;
            continue;
        }
        char *sep = strstr(line, " = ");
        if (!sep) continue;
        *sep = 0;
        char *key = line;
        char *val = sep + 3;
        if (strcmp(key, "Path") == 0) {
            wchar_t *w = vf_utf8_to_wide(val);
            if (w) {
                size_t on = 0, wl = wcslen(w);
                for (size_t i = 0; i < wl; i++) {
                    wchar_t c = w[i];
                    if (c == L'\\') c = L'/';
                    if (c == L'/' && on > 0 && cur_path[on - 1] == L'/') continue;
                    if (on + 1 >= 4096) break;
                    cur_path[on++] = c;
                }
                while (on > 0 && cur_path[on - 1] == L'/') { cur_dir = 1; on--; }
                cur_path[on] = 0;
                free(w);
            }
        } else if (strcmp(key, "Size") == 0) {
            cur_size = (uint64_t)_atoi64(val);
        } else if (strcmp(key, "Packed Size") == 0) {
            if (val[0]) cur_comp = (uint64_t)_atoi64(val);
        } else if (strcmp(key, "Folder") == 0) {
            if (val[0] == '+') cur_dir = 1;
        } else if (strcmp(key, "Attributes") == 0) {
            if (val[0] == 'D' || val[0] == 'd') cur_dir = 1;
        } else if (strcmp(key, "Encrypted") == 0) {
            if (val[0] == '+') cur_encrypted = 1;
        } else if (strcmp(key, "Method") == 0) {
            wchar_t *w = vf_utf8_to_wide(val);
            if (w) {
                wcsncpy(cur_method, w, 31);
                cur_method[31] = 0;
                free(w);
            }
        } else if (strcmp(key, "Modified") == 0) {
            wchar_t *w = vf_utf8_to_wide(val);
            if (w) { cur_time = gui_parse_7z_time(w); free(w); }
        }
    }
    free(out);
    *out_entries = arr;
    *out_count = n;
    if (out_encrypted) *out_encrypted = any_encrypted;
    return 1;
}

static int gui_external_paths_safe(void)
{
    for (int i = 0; i < G.entry_count; i++) {
        wchar_t *rel = NULL;
        if (!vf_sanitize_entry(G.entries[i].path, G.entries[i].is_dir, &rel)) {
            vf_err("错误: 归档包含不安全的路径，已拒绝解压\n");
            return 0;
        }
        free(rel);
    }
    return 1;
}

static int gui_external_test_ok(const wchar_t *password)
{
    wchar_t args[32768];
    wcscpy(args, L"t -y -sccUTF-8");
    if (password && password[0]) {
        wchar_t pwopt[320];
        _snwprintf(pwopt, 320, L"-p%ls", password);
        pwopt[319] = 0;
        if (!gui_7z_append_arg(args, 32768, pwopt)) {
            vf_err("错误: 密码包含不支持的字符，无法调用 7za\n");
            return 0;
        }
    }
    if (!gui_7z_append_arg(args, 32768, G.archive_path)) {
        vf_err("错误: 归档路径过长，无法调用 7za\n");
        return 0;
    }
    char *out = NULL;
    DWORD ec = 0;
    gui_begin_busy(L"正在测试归档…");
    int ran = gui_run_7za_args(args, &out, &ec);
    int canceled = G.cancel_requested;
    gui_end_busy();
    if (!ran) return 0;
    if (canceled) {
        vf_err("已取消测试归档\n");
        return 0;
    }
    free(out);
    if (ec != 0) {
        vf_err("错误: 归档校验失败（7za 退出码 %lu）\n", (unsigned long)ec);
        return 0;
    }
    return 1;
}

static int gui_path_is_known_nonzip(const wchar_t *path)
{
    const wchar_t *dot = wcsrchr(path, L'.');
    if (!dot) return 0;
    static const wchar_t *exts[] = {
        L".7z", L".tar", L".gz", L".tgz", L".bz2", L".tbz2", L".tbz",
        L".xz", L".txz", L".zst", L".tzst", L".cab", L".lzma", L".lzma86",
        L".rar", L".iso", L".isz", L".z"
    };
    for (size_t i = 0; i < sizeof(exts) / sizeof(exts[0]); i++)
        if (_wcsicmp(dot, exts[i]) == 0) return 1;
    return 0;
}

static int gui_path_is_tar_candidate(const wchar_t *path)
{
    const wchar_t *dot = wcsrchr(path, L'.');
    if (!dot) return 0;
    return _wcsicmp(dot, L".rar") == 0 || _wcsicmp(dot, L".iso") == 0 ||
           _wcsicmp(dot, L".isz") == 0 || _wcsicmp(dot, L".z") == 0;
}

/* RAR / ISO via Windows 11 bsdtar (System32\tar.exe). Read-only fallback. */
static int gui_parse_tar_entries(const wchar_t *full_path, VfGuiEntry **out_entries, int *out_count)
{
    *out_entries = NULL;
    *out_count = 0;
    wchar_t args[32768];
    wcscpy(args, L"-tf");
    if (!gui_7z_append_arg(args, 32768, full_path)) return 0;
    char *names = NULL;
    DWORD ec = 0;
    if (!gui_run_tar_args(args, &names, &ec)) return 0;
    if (ec != 0) {
        vf_err("错误: tar.exe 无法列出归档（退出码 %lu）\n", (unsigned long)ec);
        free(names);
        return 0;
    }
    names = gui_tar_output_to_utf8(names);
    wcscpy(args, L"--numeric-owner -tvf");
    if (!gui_7z_append_arg(args, 32768, full_path)) { free(names); return 0; }
    char *verbose = NULL;
    if (!gui_run_tar_args(args, &verbose, &ec) || ec != 0) {
        if (ec != 0) vf_err("错误: tar.exe 无法读取归档元数据（退出码 %lu）\n", (unsigned long)ec);
        free(names);
        free(verbose);
        return 0;
    }
    verbose = gui_tar_output_to_utf8(verbose);
    int cap = 128, n = 0;
    VfGuiEntry *arr = (VfGuiEntry *)calloc((size_t)cap, sizeof(VfGuiEntry));
    if (!arr) { free(names); free(verbose); return 0; }
    char *np = names, *vp = verbose;
    int parse_ok = 1;
    while (np && *np) {
        char *nl = strchr(np, '\n');
        if (nl) *nl = 0;
        char *nline = np;
        np = nl ? nl + 1 : NULL;
        size_t nll = strlen(nline);
        if (nll && nline[nll - 1] == '\r') nline[--nll] = 0;
        if (nll == 0) continue;
        if (!vp || !*vp) { parse_ok = 0; break; }
        char *vl = strchr(vp, '\n');
        if (vl) *vl = 0;
        char *vline = vp;
        vp = vl ? vl + 1 : NULL;
        size_t vll = strlen(vline);
        if (vll && vline[vll - 1] == '\r') vline[--vll] = 0;
        char perms[32] = "", owner[64] = "", group[64] = "";
        unsigned long links = 0;
        unsigned long long sz = 0;
        if (sscanf(vline, "%31s %lu %63s %63s %llu", perms, &links, owner, group, &sz) < 5) {
            parse_ok = 0;
            break;
        }
        int trailing_slash = (nll > 0 && nline[nll - 1] == '/');
        wchar_t *w = gui_tar_name_to_wide(nline);
        if (!w) { parse_ok = 0; break; }
        wchar_t norm[4096];
        size_t on = 0;
        for (size_t i = 0; w[i] && on + 1 < 4096; i++) {
            wchar_t c = w[i];
            if (c == L'\\') c = L'/';
            if (c == L'/' && on > 0 && norm[on - 1] == L'/') continue;
            norm[on++] = c;
        }
        norm[on] = 0;
        free(w);
        wchar_t *name = norm;
        if (name[0] == L'.' && name[1] == L'/') name += 2;
        size_t nl2 = wcslen(name);
        while (nl2 > 0 && name[nl2 - 1] == L'/') name[--nl2] = 0;
        if (!name[0] || wcscmp(name, L".") == 0) continue;
        if (n == cap) {
            int nc = cap * 2;
            VfGuiEntry *na = (VfGuiEntry *)realloc(arr, (size_t)nc * sizeof(VfGuiEntry));
            if (!na) { parse_ok = 0; break; }
            arr = na;
            cap = nc;
        }
        VfGuiEntry *e = &arr[n];
        memset(e, 0, sizeof(*e));
        e->index = (mz_uint)n;
        e->path = vf_dup_w(name);
        if (!e->path) { parse_ok = 0; break; }
        e->is_dir = (perms[0] == 'd') || trailing_slash;
        e->size = (uint64_t)sz;
        e->encrypted = 0;
        e->supported = !(perms[0] == 'l' || perms[0] == 'p' || perms[0] == 's' || perms[0] == 'c' || perms[0] == 'b');
        wcscpy(e->method_label, e->is_dir ? L"—" : L"bsdtar");
        n++;
    }
    free(names);
    free(verbose);
    if (!parse_ok) {
        gui_external_free_array(arr, n);
        vf_err("错误: 无法解析 tar.exe 的归档列表\n");
        return 0;
    }
    *out_entries = arr;
    *out_count = n;
    return 1;
}

static void gui_cleanup_archive_state(void)
{
    vf_close_archive(&G.ar);
    memset(&G.ar, 0, sizeof(G.ar));
    gui_free_rows();
    gui_free_entries();
    G.has_archive = 0;
    G.external = 0;
    G.tar_backend = 0;
    G.password_cached = 0;
    G.password[0] = 0;
    G.filter[0] = 0;
    G.archive_path[0] = 0;
    G.prefix[0] = 0;
    G.summary[0] = 0;
}

static void gui_load_archive_path(const wchar_t *path_in)
{
    wchar_t *full = vf_full_path(path_in);
    if (!full) {
        vf_err("错误: 无效的归档路径\n");
        gui_show_error();
        return;
    }
    VfArchive na;
    memset(&na, 0, sizeof(na));
    vf_last_error_msg[0] = 0;
    wchar_t seed_pw[256];
    seed_pw[0] = 0;
    if (G.password_cached && G.password[0]) {
        wcsncpy(seed_pw, G.password, 255);
        seed_pw[255] = 0;
    }
    if (!gui_path_is_known_nonzip(full) && vf_open_archive(full, &na)) {
        gui_cleanup_archive_state();
        G.ar = na;
        G.ar.zip.m_pIO_opaque = &G.ar.zip;
        G.external = 0;
        G.tar_backend = 0;
        wcscpy(G.archive_path, full);
        G.has_archive = 1;
        G.prefix[0] = 0;
        if (!gui_load_entries_from_archive()) {
            gui_show_error();
            gui_cleanup_archive_state();
            free(full);
            return;
        }
    } else {
        /* miniz rejected the file: try the optional 7za multi-format backend. */
        VfGuiEntry *ext_entries = NULL;
        int ext_count = 0, ext_encrypted = 0;
        int used_tar = 0;
        int pr = gui_parse_external_entries(full, NULL, &ext_entries, &ext_count, &ext_encrypted);
        if (pr < 0 && seed_pw[0]) {
            vf_last_error_msg[0] = 0;
            pr = gui_parse_external_entries(full, seed_pw, &ext_entries, &ext_count, &ext_encrypted);
        }
        int prompt_canceled = 0;
        if (pr < 0 && G.hwnd) {
            for (int attempt = 0; attempt < 3 && pr < 0; attempt++) {
                wchar_t pw[256];
                pw[0] = 0;
                if (!gui_prompt_password(pw, 256)) {
                    prompt_canceled = 1;
                    break;
                }
                vf_last_error_msg[0] = 0;
                pr = gui_parse_external_entries(full, pw, &ext_entries, &ext_count, &ext_encrypted);
                if (pr == 1) {
                    wcsncpy(seed_pw, pw, 255);
                    seed_pw[255] = 0;
                }
            }
        }
        if (pr != 1 && gui_path_is_tar_candidate(full)) {
            VfGuiEntry *tar_entries = NULL;
            int tar_count = 0;
            vf_last_error_msg[0] = 0;
            if (gui_parse_tar_entries(full, &tar_entries, &tar_count)) {
                if (ext_entries) gui_external_free_array(ext_entries, ext_count);
                ext_entries = tar_entries;
                ext_count = tar_count;
                ext_encrypted = 0;
                pr = 1;
                used_tar = 1;
            }
        }
        if (pr != 1) {
            if (prompt_canceled) vf_last_error_msg[0] = 0;
            else if (vf_last_error_msg[0]) gui_show_error();
            free(full);
            return;
        }
        gui_cleanup_archive_state();
        G.entries = ext_entries;
        G.entry_count = ext_count;
        G.archive_count = ext_count;
        G.external = 1;
        G.tar_backend = used_tar;
        G.ar.opened = 0;
        wcscpy(G.archive_path, full);
        G.has_archive = 1;
        G.prefix[0] = 0;
        if (seed_pw[0] && !used_tar) {
            wcscpy(G.password, seed_pw);
            G.password_cached = 1;
        }
    }
    gui_rebuild_rows();
    gui_update_summary();
    int any_encrypted = gui_has_encrypted_entries();
    int editable_7za = gui_7za_edit_supported();
    if (G.external) {
        if (G.tar_backend)
            gui_set_status(L"RAR/ISO 归档（只读）· 支持浏览 / 解压 / 测试 / 预览（bsdtar）");
        else if (any_encrypted && editable_7za)
            gui_set_status(L"加密 7Z 归档 · 支持提取/测试/添加/删除/重命名（7za）");
        else if (any_encrypted)
            gui_set_status(L"加密归档（只读）· 提取/测试时会要求密码");
        else if (editable_7za)
            gui_set_status(L"7Z/TAR 归档 · 支持提取/测试/添加/删除/重命名（7za）");
        else
            gui_set_status(L"外部格式（只读）· 支持浏览 / 解压 / 测试 / 预览");
    } else {
        if (any_encrypted && editable_7za) {
            gui_set_status(L"加密 ZIP · 支持提取/测试/添加/删除/重命名（7za）");
        } else if (any_encrypted) {
            gui_set_status(L"加密 ZIP · 提取/测试时会要求密码");
        } else {
            gui_set_status(L"归档已打开 · 拖入文件或文件夹可直接添加");
        }
    }
    G.dirty = 1;
    free(full);
}

static void gui_navigate(const wchar_t *new_prefix)
{
    wcsncpy(G.prefix, new_prefix ? new_prefix : L"", (sizeof(G.prefix) / sizeof(G.prefix[0])) - 1);
    G.prefix[(sizeof(G.prefix) / sizeof(G.prefix[0])) - 1] = 0;
    G.filter[0] = 0;
    gui_rebuild_rows();
    G.dirty = 1;
}

static void gui_go_up(void)
{
    if (!G.has_archive || !G.prefix[0]) return;
    size_t n = wcslen(G.prefix);
    while (n > 0 && G.prefix[n - 1] == L'/') n--;
    while (n > 0 && G.prefix[n - 1] != L'/') n--;
    wchar_t tmp[4096];
    if (n >= sizeof(tmp) / sizeof(tmp[0])) n = sizeof(tmp) / sizeof(tmp[0]) - 1;
    wcsncpy(tmp, G.prefix, n);
    tmp[n] = 0;
    gui_navigate(tmp);
}

static void gui_search_prompt(void)
{
    if (!G.has_archive) return;
    wchar_t q[256];
    wcsncpy(q, G.filter, 255);
    q[255] = 0;
    if (!gui_prompt_text_ex(q, 256, L"搜索 · Vefurl",
                            L"输入当前文件夹名称筛选条件（按 Esc 可清除筛选）：", G.filter, 0))
        return;
    wchar_t *s = q;
    while (*s == L' ') s++;
    size_t l = wcslen(s);
    while (l > 0 && s[l - 1] == L' ') l--;
    s[l] = 0;
    wcscpy(G.filter, s);
    gui_rebuild_rows();
    if (G.row_count > 0 && G.selected) {
        memset(G.selected, 0, (size_t)G.row_count);
        G.selected[0] = 1;
        G.anchor_row = 0;
        G.hot_row = 0;
    }
    G.scroll_target = 0;
    G.scroll_px = 0.0f;
    if (G.filter[0]) gui_set_status(L"筛选“%ls”：%d 项", G.filter, G.row_count);
    else gui_set_status(L"已清除筛选");
    G.dirty = 1;
}

/* ------------------------------------------------------------------ */
/* Layout                                                              */
/* ------------------------------------------------------------------ */

static void gui_layout_button(VfGuiLayout *L, int x, int y, int w, int h, int id, int style, const wchar_t *label)
{
    if (L->button_count >= 16) return;
    VfGuiButton *b = &L->buttons[L->button_count++];
    b->r.left = x; b->r.top = y; b->r.right = x + w; b->r.bottom = y + h;
    b->id = id; b->style = style; b->label = label;
}

static void gui_compute_crumbs(VfGuiLayout *L, int cw)
{
    L->crumb_count = 0;
    if (!G.has_archive) return;
    if (G.prefix[0] == 0) {
        L->crumb[0].left = 58; L->crumb[0].right = 258;
        L->crumb[0].top = 134; L->crumb[0].bottom = 164;
        L->crumb_count = 1;
        return;
    }
    HDC dc = G.hwnd ? GetDC(G.hwnd) : GetDC(NULL);
    if (!dc) return;
    int bx = 58;
    SIZE rsz;
    const wchar_t *an = vf_basename_w(G.archive_path);
    HFONT oldf = (HFONT)SelectObject(dc, G.f_small_bold);
    GetTextExtentPoint32W(dc, an, (int)wcslen(an), &rsz);
    SelectObject(dc, oldf);
    int rootw = rsz.cx + 8;
    L->crumb[0].left = bx; L->crumb[0].right = bx + rootw;
    L->crumb[0].top = 134; L->crumb[0].bottom = 164;
    L->crumb_count = 1;
    bx += rootw;
    size_t plen = wcslen(G.prefix);
    size_t pos = 0;
    while (pos < plen && bx < cw - 80 && L->crumb_count < 32) {
        size_t start = pos;
        while (pos < plen && G.prefix[pos] != L'/') pos++;
        size_t seglen = pos - start;
        if (seglen == 0) { pos++; continue; }
        wchar_t part[512];
        if (seglen >= 512) seglen = 511;
        wcsncpy(part, G.prefix + start, seglen);
        part[seglen] = 0;
        bx += 16;
        SIZE sz;
        oldf = (HFONT)SelectObject(dc, G.f_small_bold);
        GetTextExtentPoint32W(dc, part, (int)wcslen(part), &sz);
        SelectObject(dc, oldf);
        int cwpart = sz.cx + 8;
        L->crumb[L->crumb_count].left = bx;
        L->crumb[L->crumb_count].right = bx + cwpart;
        L->crumb[L->crumb_count].top = 134;
        L->crumb[L->crumb_count].bottom = 164;
        L->crumb_count++;
        bx += cwpart;
        pos++;
    }
    if (G.hwnd) ReleaseDC(G.hwnd, dc); else ReleaseDC(NULL, dc);
}

static void gui_busy_layout(VfGuiLayout *L, int cw, int ch)
{
    if (!G.busy) return;
    int w = 460, h = 184;
    int l = cw / 2 - w / 2;
    int t = ch / 2 - h / 2;
    if (l < 12) l = 12;
    if (t < 80) t = 80;
    L->busy_card.left = l; L->busy_card.top = t;
    L->busy_card.right = l + w; L->busy_card.bottom = t + h;
    gui_layout_button(L, l + w / 2 - 94, t + h - 48, 88, 32, 12, 0, G.paused ? L"继续" : L"暂停");
    gui_layout_button(L, l + w / 2 + 6, t + h - 48, 88, 32, 10, 0, L"取消");
}

static void gui_compute_layout(int cw, int ch)
{
    VfGuiLayout *L = &G.layout;
    memset(L, 0, sizeof(*L));
    L->row_h = 38;
    L->home = G.has_archive ? 0 : 1;
    static wchar_t lvl_home[32], lvl_arch[32];
    int selected = gui_selected_count();
    int editable = (!G.external && !gui_has_encrypted_entries()) || gui_7za_edit_supported();
    int editable_delete = editable || gui_7za_edit_supported();
    int id0 = 0;
    if (L->home) {
        int logo_size = 116;
        int hero_h = logo_size + 30 + 36 + 34 + 132 + 22 + 44;
        int top = 72 + (ch - 72 - hero_h) / 2;
        if (top < 92) top = 92;
        int cx = cw / 2;
        L->drop_card.left = cx - (cw > 760 ? 300 : (cw - 80) / 2);
        L->drop_card.right = cx + (cw > 760 ? 300 : (cw - 80) / 2);
        L->drop_card.top = top + logo_size + 30 + 36 + 34;
        L->drop_card.bottom = L->drop_card.top + 132;
        int by = L->drop_card.bottom + 22;
        int bw = 146, bw2 = 136, bw3 = 118, bw4 = 118, bw5 = 88, gap = 10;
        int bx = cx - (bw + gap + bw2 + gap + bw3 + gap + bw4 + gap + bw5) / 2;
        gui_layout_button(L, bx, by, bw, 44, 0, 1, L"打开归档");
        gui_layout_button(L, bx + bw + gap, by, bw2, 44, 1, 0, L"新建压缩包");
        gui_layout_button(L, bx + bw + gap + bw2 + gap, by, bw3, 44, 11, 0, L"加密压缩…");
        _snwprintf(lvl_home, 32, L"压缩级别 %d", gui_zip_comp_level);
        lvl_home[31] = 0;
        gui_layout_button(L, bx + bw + gap + bw2 + gap + bw3 + gap, by, bw4, 44, 13, 0, lvl_home);
        gui_layout_button(L, bx + bw + gap + bw2 + gap + bw3 + gap + bw4 + gap, by, bw5, 44, 15, 0, L"设置");
        gui_busy_layout(L, cw, ch);
        return;
    }
    /* header: y 0..72 */
    int rx = cw - 16;
    gui_layout_button(L, rx - 82, 20, 82, 32, 0, 0, L"打开");
    gui_layout_button(L, rx - 82 - 8 - 122, 20, 122, 32, 1, 0, L"新建压缩包");
    gui_layout_button(L, rx - 82 - 8 - 122 - 8 - 118, 20, 118, 32, 11, 0, L"加密压缩…");
    /* toolbar: y 72..128 */
    int x = 16, y = 84, h = 36;
    gui_layout_button(L, x, y, 118, h, 2, 1, L"解压到…"); x += 118 + 8;
    gui_layout_button(L, x, y, 150, h, 14, 0, L"解压到当前文件夹"); x += 150 + 8;
    gui_layout_button(L, x, y, 98, h, 3, editable ? 0 : 3, L"添加文件"); x += 98 + 8;
    gui_layout_button(L, x, y, 110, h, 4, editable ? 0 : 3, L"添加文件夹"); x += 110 + 8;
    gui_layout_button(L, x, y, 76, h, 5, !editable_delete ? 3 : (selected > 0 ? 2 : 3), L"删除"); x += 76 + 8;
    gui_layout_button(L, x, y, 76, h, 6, 0, L"测试");
    x += 76 + 8;
    _snwprintf(lvl_arch, 32, L"级别 %d", gui_zip_comp_level);
    lvl_arch[31] = 0;
    gui_layout_button(L, x, y, 88, h, 13, 0, lvl_arch);
    (void)id0;
    /* breadcrumb row */
    L->up.left = 16; L->up.top = 136; L->up.right = 48; L->up.bottom = 164;
    gui_layout_button(L, 16, 136, 32, 28, 7, 0, L"");
    L->crumb_count = 0;
    L->list.left = 16;
    L->list.right = cw - 16;
    L->list.top = 168;
    L->list.bottom = ch - 46;
    if (L->list.bottom < L->list.top + 120) L->list.bottom = L->list.top + 120;
    L->list_header = L->list;
    L->list_header.bottom = L->list.top + 34;
    L->rows = L->list;
    L->rows.top = L->list.top + 34;
    L->rows.right = L->list.right - 14;
    L->rows.bottom = L->list.bottom - 2;
    L->col_date_r = L->list.right - 22;
    L->col_method_r = L->col_date_r - 142;
    L->col_comp_r = L->col_method_r - 84;
    L->col_size_r = L->col_comp_r - 100;
    L->col_name_x = L->list.left + 54;
    L->status_y = ch - 46;
    gui_compute_crumbs(L, cw);
    gui_busy_layout(L, cw, ch);
}

/* ------------------------------------------------------------------ */
/* Paint                                                               */
/* ------------------------------------------------------------------ */

static void gui_draw_logo(VfgGraphics *g, int x, int y, int size)
{
    if (G.logo) {
        GdipDrawImageRectI(g, G.logo, x, y, size, size);
        return;
    }
    gui_gp_fill_round(g, x, y, size, size, size / 5, GC_ACCENT);
    gui_gp_fill_round(g, x + size * 28 / 100, y + size * 18 / 100, size * 44 / 100, size * 64 / 100, size / 16, 0xFFF6FBFD);
    gui_gp_line(g, (float)(x + size * 42 / 100), (float)(y + size * 42 / 100),
                (float)(x + size * 50 / 100), (float)(y + size * 65 / 100), GC_ACCENT, (float)(size / 14));
    gui_gp_line(g, (float)(x + size * 50 / 100), (float)(y + size * 65 / 100),
                (float)(x + size * 58 / 100), (float)(y + size * 42 / 100), GC_ACCENT, (float)(size / 14));
}

static void gui_draw_button(VfgGraphics *g, const VfGuiButton *b, float hov, int is_home)
{
    (void)is_home;
    if (b->style == 1) {
        gui_gp_fill_round(g, b->r.left, b->r.top + 2, b->r.right - b->r.left, b->r.bottom - b->r.top, 12,
                          gui_lerp(GC_ACCENT, GC_ACCENT_HOVER, hov));
    } else if (b->style == 3) {
        gui_gp_fill_round(g, b->r.left, b->r.top, b->r.right - b->r.left, b->r.bottom - b->r.top, 12, GC_DISABLED_BG);
    } else {
        DWORD fill = b->style == 2 ? gui_lerp(0xFFFFF5F5, 0xFFFFE4E6, hov) : gui_lerp(GC_CARD, GC_ACCENT_SOFT, hov);
        gui_gp_fill_round(g, b->r.left, b->r.top, b->r.right - b->r.left, b->r.bottom - b->r.top, 12, fill);
        DWORD border = b->style == 2 ? gui_lerp(0xFFF0CDD0, 0xFFDF8A92, hov) : gui_lerp(GC_BORDER, 0xFF9ED7DD, hov);
        gui_gp_stroke_round(g, b->r.left, b->r.top, b->r.right - b->r.left, b->r.bottom - b->r.top, 12, border, 1.0f);
    }
}

static void gui_draw_file_icon(VfgGraphics *g, int x, int y, int is_dir)
{
    gui_gp_fill_round(g, x, y, 30, 30, 9, is_dir ? 0xFFE8F5F7 : 0xFFF1F5F9);
    gui_draw_svg_icon(g, is_dir ? VFIC_FOLDER : VFIC_FILE, x + 5, y + 5, 20);
}

static int gui_button_icon_id(const VfGuiButton *b)
{
    if (b->style == 3) return -1;
    switch (b->id) {
    case 0: return b->style == 1 ? VFIC_FOLDER_OPEN_WHITE : VFIC_FOLDER_OPEN;
    case 1: return VFIC_ARCHIVE;
    case 2: return VFIC_DOWNLOAD_WHITE;
    case 3: return VFIC_FILE_PLUS;
    case 4: return VFIC_FOLDER_PLUS;
    case 5: return VFIC_TRASH;
    case 6: return VFIC_CHECK;
    case 7: return VFIC_UP;
    case 11: return VFIC_LOCK;
    default: return -1;
    }
}

static void gui_paint(HDC dc, int cw, int ch)
{
    gui_compute_layout(cw, ch);
    VfGuiLayout *L = &G.layout;
    int home = L->home;
    /* ---------- GDI+ shapes and icons ---------- */
    if (G.gp_ready) {
        VfgGraphics *g = NULL;
        if (GdipCreateFromHDC(dc, &g) == 0 && g) {
            GdipSetSmoothingMode(g, 4);
            GdipSetPixelOffsetMode(g, 2);
            gui_gp_rect(g, 0, 0, cw, ch, GC_BG);
            if (home) {
                gui_gp_line(g, 0.0f, 72.0f, (float)cw, 72.0f, 0xFFE7EDF4, 1.0f);
                int logo_size = 116;
                int hero_h = logo_size + 30 + 36 + 34 + 132 + 22 + 44;
                int top = 72 + (ch - 72 - hero_h) / 2;
                if (top < 92) top = 92;
                gui_draw_logo(g, cw / 2 - logo_size / 2, top, logo_size);
                /* drop card */
                int l = L->drop_card.left, t = L->drop_card.top, w = L->drop_card.right - l, h = L->drop_card.bottom - t;
                gui_gp_fill_round(g, l, t + 4, w, h, 20, 0x141E3D55);
                gui_gp_fill_round(g, l, t, w, h, 20, GC_CARD);
                gui_gp_stroke_round(g, l, t, w, h, 20, 0xFFD9E6EE, 1.2f);
                /* standard download SVG icon in soft circle */
                int cx = cw / 2, cy = t + 46;
                gui_gp_ellipse(g, cx - 22, cy - 22, 44, 44, GC_ACCENT_SOFT);
                gui_draw_svg_icon(g, VFIC_DOWNLOAD_ACCENT, cx - 11, cy - 11, 22);
                for (int bi = 0; bi < L->button_count; bi++) {
                    VfGuiButton *b = &L->buttons[bi];
                    gui_draw_button(g, b, G.btn_hover[b->id], 1);
                    int iid = gui_button_icon_id(b);
                    if (iid >= 0 && b->label[0]) {
                        int bh = b->r.bottom - b->r.top;
                        int isz = bh >= 40 ? 20 : 16;
                        int ix = b->r.left + (bh >= 40 ? 14 : 10);
                        int iy = (b->r.top + b->r.bottom - isz) / 2;
                        gui_draw_svg_icon(g, iid, ix, iy, isz);
                    }
                }
            } else {
                /* header separator */
                gui_gp_line(g, 0.0f, 72.0f, (float)cw, 72.0f, 0xFFE7EDF4, 1.0f);
                gui_draw_logo(g, 18, 18, 36);
                /* toolbar soft background strip */
                gui_gp_rect(g, 0, 73, cw, 55, 0xFFF8FAFD);
                gui_gp_line(g, 0.0f, 128.0f, (float)cw, 128.0f, 0xFFE7EDF4, 1.0f);
                /* list card */
                int lx = L->list.left, ly = L->list.top, lw = L->list.right - lx, lh = L->list.bottom - ly;
                gui_gp_fill_round(g, lx, ly + 4, lw, lh, 16, 0x121E3D55);
                gui_gp_fill_round(g, lx, ly, lw, lh, 16, GC_CARD);
                gui_gp_stroke_round(g, lx, ly, lw, lh, 16, 0xFFE1E9F0, 1.0f);
                /* list header bottom line */
                gui_gp_line(g, (float)(lx + 14), (float)(L->list_header.bottom), (float)(L->list.right - 14), (float)(L->list_header.bottom), 0xFFEEF3F8, 1.0f);
                /* up-button arrow is drawn after the button backgrounds below */
                /* rows */
                int rows_top = L->rows.top;
                int rows_bottom = L->rows.bottom;
                int rh = L->row_h;
                int first = (int)(G.scroll_px / rh);
                float frac = G.scroll_px - (float)first * rh;
                int y = rows_top - (int)frac;
                int saved = SaveDC(dc);
                IntersectClipRect(dc, L->rows.left, rows_top, L->rows.right, rows_bottom);
                for (int i = first; i < G.row_count && y < rows_bottom; i++, y += rh) {
                    if (y + rh <= rows_top) continue;
                    int row = i;
                    int selected = G.selected && G.selected[row];
                    int hovered = (G.hot_row == row);
                    if (selected) {
                        gui_gp_fill_round(g, lx + 8, y + 2, lw - 16, rh - 4, 9, GC_SELECT);
                        gui_gp_fill_round(g, lx + 8, y + 9, 3, rh - 18, 2, GC_ACCENT);
                    } else if (hovered) {
                        gui_gp_fill_round(g, lx + 8, y + 2, lw - 16, rh - 4, 9, GC_HOVER);
                    }
                    gui_draw_file_icon(g, lx + 22, y + 4, G.rows[row].is_dir);
                }
                RestoreDC(dc, saved);
                /* scrollbar */
                int content_h = G.row_count * rh;
                int view_h = rows_bottom - rows_top;
                if (content_h > view_h) {
                    int track_x = L->list.right - 10;
                    int track_top = rows_top + 4, track_bot = rows_bottom - 4;
                    int track_h = track_bot - track_top;
                    int thumb_h = (int)((double)track_h * (double)view_h / (double)content_h);
                    if (thumb_h < 30) thumb_h = 30;
                    int max_scroll = content_h - view_h;
                    int thumb_y = track_top + (max_scroll > 0 ? (int)((double)(track_h - thumb_h) * (G.scroll_px / max_scroll)) : 0);
                    gui_gp_fill_round(g, track_x, track_top, 5, track_h, 2, 0x180E2638);
                    gui_gp_fill_round(g, track_x, thumb_y, 5, thumb_h, 2, 0x70809CA8);
                }
                /* buttons */
                for (int bi = 0; bi < L->button_count; bi++) {
                    VfGuiButton *b = &L->buttons[bi];
                    gui_draw_button(g, b, G.btn_hover[b->id], 0);
                    int iid = gui_button_icon_id(b);
                    if (iid >= 0) {
                        int isz = 16;
                        int ix = b->r.left + (b->id == 7 ? 8 : 10);
                        int iy = (b->r.top + b->r.bottom - isz) / 2;
                        gui_draw_svg_icon(g, iid, ix, iy, isz);
                    }
                }
                /* standard chevron SVG icons between breadcrumb segments */
                for (int ci = 1; ci < L->crumb_count; ci++)
                    gui_draw_svg_icon(g, VFIC_CHEVRON, L->crumb[ci].left - 14, 141, 12);
                /* status separator */
                gui_gp_line(g, 0.0f, (float)L->status_y, (float)cw, (float)L->status_y, 0xFFE7EDF4, 1.0f);
            }
            GdipDeleteGraphics(g);
        }
    }
    /* ---------- GDI text ---------- */
    if (home) {
        gui_text(dc, G.f_h1, gui_rgb(GC_TEXT), 18, 18, 400, 36, L"Vefurl", DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        gui_text(dc, G.f_small, gui_rgb(GC_SUB), 126, 24, 400, 24, L"极致轻量的归档工具", DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        int logo_size = 116;
        int hero_h = logo_size + 30 + 36 + 34 + 132 + 22 + 44;
        int top = 72 + (ch - 72 - hero_h) / 2;
        if (top < 92) top = 92;
        int title_y = top + logo_size + 22;
        gui_text(dc, G.f_title, gui_rgb(GC_TEXT), 0, title_y, cw, 42, L"压缩，也可以很轻。", DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        gui_text(dc, G.f_body, gui_rgb(GC_SUB), 0, title_y + 42, cw, 28, L"Bandizip 式归档管理，Vela 驱动的轻量体验", DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        int cy = L->drop_card.top + 76;
        gui_text(dc, G.f_body_bold, gui_rgb(GC_TEXT), 0, cy, cw, 30, L"拖入归档文件，或点击选择归档", DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        gui_text(dc, G.f_small, gui_rgb(GC_SUB), 0, cy + 30, cw, 24, L"ZIP · 7Z · TAR · 加密归档 · 本地处理，不上传任何文件", DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        for (int bi = 0; bi < L->button_count; bi++) {
            VfGuiButton *b = &L->buttons[bi];
            if (!b->label[0]) continue;
            COLORREF tc = b->style == 1 ? RGB(255, 255, 255) : gui_rgb(GC_TEXT);
            if (gui_button_icon_id(b) < 0)
                gui_text(dc, G.f_body_bold, tc, b->r.left, b->r.top, b->r.right - b->r.left, b->r.bottom - b->r.top,
                         b->label, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            else
                gui_text(dc, G.f_body_bold, tc, b->r.left + 40, b->r.top, b->r.right - b->r.left - 40, b->r.bottom - b->r.top,
                         b->label, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        }
        gui_text(dc, G.f_small, gui_rgb(GC_MUTED), 18, ch - 34, cw - 36, 22, L"Vefurl v0.27.1 · 极致简约的归档工具", DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    } else {
        gui_text(dc, G.f_h2, gui_rgb(GC_TEXT), 66, 16, 96, 38, L"Vefurl", DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        const wchar_t *an = vf_basename_w(G.archive_path);
        gui_text(dc, G.f_body_bold, gui_rgb(GC_TEXT), 162, 13, cw - 162 - 366, 28, an, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        gui_text(dc, G.f_small, gui_rgb(GC_SUB), 162, 37, cw - 162 - 366, 22, G.archive_path, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_PATH_ELLIPSIS);
        /* breadcrumb */
        int bx = 58;
        if (G.prefix[0] == 0) {
            gui_text(dc, G.f_small_bold, gui_rgb(GC_ACCENT), bx, 136, 400, 26, an, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            L->crumb[0].left = bx; L->crumb[0].right = bx + 200; L->crumb[0].top = 134; L->crumb[0].bottom = 164;
            L->crumb_count = 1;
        } else {
            wchar_t part[512];
            const wchar_t *an = vf_basename_w(G.archive_path);
            SIZE rsz;
            HFONT oldf = (HFONT)SelectObject(dc, G.f_small_bold);
            GetTextExtentPoint32W(dc, an, (int)wcslen(an), &rsz);
            SelectObject(dc, oldf);
            int rootw = rsz.cx + 8;
            gui_text(dc, G.f_small_bold, gui_rgb(GC_ACCENT), 58, 136, rootw, 26, an, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            int bx2 = 58 + rootw;
            L->crumb_count = 1;
            size_t plen = wcslen(G.prefix);
            size_t pos = 0;
            while (pos < plen) {
                size_t start = pos;
                while (pos < plen && G.prefix[pos] != L'/') pos++;
                size_t seglen = pos - start;
                if (seglen == 0) { pos++; continue; }
                if (seglen >= 512) seglen = 511;
                wcsncpy(part, G.prefix + start, seglen);
                part[seglen] = 0;
                bx2 += 16;
                SIZE sz;
                HFONT of = (HFONT)SelectObject(dc, G.f_small_bold);
                GetTextExtentPoint32W(dc, part, (int)wcslen(part), &sz);
                SelectObject(dc, of);
                int cwpart = sz.cx + 8;
                gui_text(dc, G.f_small_bold, gui_rgb(GC_TEXT), bx2, 136, cwpart, 26, part, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                if (L->crumb_count < 32) {
                    L->crumb[L->crumb_count].left = bx2;
                    L->crumb[L->crumb_count].right = bx2 + cwpart;
                    L->crumb[L->crumb_count].top = 134;
                    L->crumb[L->crumb_count].bottom = 164;
                    L->crumb_count++;
                }
                bx2 += cwpart;
                pos++;
                if (bx2 > cw - 80) break;
            }
        }
          if (G.filter[0]) {
              wchar_t fs[320];
              _snwprintf(fs, 320, L"筛选: %ls", G.filter);
              fs[319] = 0;
              gui_text(dc, G.f_small, gui_rgb(GC_ACCENT), cw - 360, 136, 340, 26, fs,
                       DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
          }
        /* columns header */
        int hy = L->list_header.top;
        wchar_t h0[64] = L"名称", h1[64] = L"大小", h2[64] = L"压缩后", h3[64] = L"方法", h4[64] = L"修改时间";
        if (G.sort_col == 0) wcscat(h0, G.sort_desc ? L" ▼" : L" ▲");
        if (G.sort_col == 1) wcscat(h1, G.sort_desc ? L" ▼" : L" ▲");
        if (G.sort_col == 2) wcscat(h2, G.sort_desc ? L" ▼" : L" ▲");
        if (G.sort_col == 3) wcscat(h3, G.sort_desc ? L" ▼" : L" ▲");
        if (G.sort_col == 4) wcscat(h4, G.sort_desc ? L" ▼" : L" ▲");
        gui_text(dc, G.f_small_bold, gui_rgb(GC_SUB), L->col_name_x, hy, L->col_size_r - L->col_name_x - 108, 34, h0, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        gui_text(dc, G.f_small_bold, gui_rgb(GC_SUB), L->col_size_r - 92, hy, 92, 34, h1, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        gui_text(dc, G.f_small_bold, gui_rgb(GC_SUB), L->col_comp_r - 92, hy, 92, 34, h2, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        gui_text(dc, G.f_small_bold, gui_rgb(GC_SUB), L->col_method_r - 78, hy, 78, 34, h3, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        gui_text(dc, G.f_small_bold, gui_rgb(GC_SUB), L->col_date_r - 136, hy, 136, 34, h4, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        /* rows text */
        int rows_top = L->rows.top;
        int rows_bottom = L->rows.bottom;
        int rh = L->row_h;
        int first = (int)(G.scroll_px / rh);
        float frac = G.scroll_px - (float)first * rh;
        int y = rows_top - (int)frac;
        int saved = SaveDC(dc);
        IntersectClipRect(dc, L->rows.left, rows_top, L->rows.right, rows_bottom);
        for (int i = first; i < G.row_count && y < rows_bottom; i++, y += rh) {
            if (y + rh <= rows_top) continue;
            VfGuiRow *r = &G.rows[i];
            COLORREF tc = gui_rgb(GC_TEXT);
            gui_text(dc, G.f_body, tc, L->col_name_x, y, L->col_size_r - L->col_name_x - 108, rh, r->name, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            wchar_t sz[64], cs[64];
            if (r->is_dir) {
                wcscpy(sz, L"—"); wcscpy(cs, L"—");
            } else {
                gui_fmt_size(r->size, sz, 64);
                gui_fmt_size(r->comp, cs, 64);
            }
            gui_text(dc, G.f_small, gui_rgb(GC_SUB), L->col_size_r - 92, y, 92, rh, sz, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            gui_text(dc, G.f_small, gui_rgb(GC_SUB), L->col_comp_r - 92, y, 92, rh, cs, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            const wchar_t *m = r->is_dir ? L"—" : (r->method_label[0] ? r->method_label : L"Other");
            if (r->encrypted) m = L"加密";
            gui_text(dc, G.f_small, r->is_dir ? gui_rgb(GC_MUTED) : gui_rgb(GC_ACCENT), L->col_method_r - 78, y, 78, rh, m, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            gui_text(dc, G.f_small, gui_rgb(GC_MUTED), L->col_date_r - 136, y, 136, rh, r->date, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        }
        RestoreDC(dc, saved);
        if (G.row_count == 0) {
            gui_text(dc, G.f_body, gui_rgb(GC_SUB), L->list.left, L->rows.top + 60, L->list.right - L->list.left, 32,
                     G.prefix[0] ? L"这个文件夹是空的" : L"归档中还没有条目", DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            gui_text(dc, G.f_small, gui_rgb(GC_MUTED), L->list.left, L->rows.top + 92, L->list.right - L->list.left, 24,
                     L"点击“添加文件”或“添加文件夹”，或者把文件拖进窗口", DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        /* button labels */
        for (int bi = 0; bi < L->button_count; bi++) {
            VfGuiButton *b = &L->buttons[bi];
            if (!b->label[0]) continue;
            COLORREF tc = gui_rgb(GC_TEXT);
            HFONT f = G.f_small_bold;
            if (b->style == 1) { tc = RGB(255, 255, 255); f = G.f_body_bold; }
            else if (b->style == 2) { tc = gui_rgb(GC_DANGER); }
            else if (b->style == 3) { tc = gui_rgb(GC_DISABLED_FG); }
            int bh = b->r.bottom - b->r.top;
            int pad = bh >= 40 ? 40 : 31;
            if (gui_button_icon_id(b) < 0)
                gui_text(dc, f, tc, b->r.left, b->r.top, b->r.right - b->r.left, bh, b->label, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            else
                gui_text(dc, f, tc, b->r.left + pad, b->r.top, b->r.right - b->r.left - pad, bh, b->label, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        }
        /* status */
        gui_text(dc, G.f_small, gui_rgb(GC_SUB), 20, L->status_y, cw - 40, 46, G.status[0] ? G.status : L"就绪", DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        gui_text(dc, G.f_small, gui_rgb(GC_MUTED), cw - 420, L->status_y, 400, 46, G.summary, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
    if (G.busy && G.gp_ready) {
        RECT c = L->busy_card;
        int w = c.right - c.left, h = c.bottom - c.top;
        VfgGraphics *og = NULL;
        if (GdipCreateFromHDC(dc, &og) == 0 && og) {
            GdipSetSmoothingMode(og, 4);
            GdipSetPixelOffsetMode(og, 2);
            gui_gp_fill_round(og, c.left + 3, c.top + 5, w, h, 18, 0x221A2D44);
            gui_gp_fill_round(og, c.left, c.top, w, h, 18, 0xFFFFFFFF);
            gui_gp_stroke_round(og, c.left, c.top, w, h, 18, GC_BORDER, 1.2f);
            int bx = c.left + 30, by = c.top + 78, bw = w - 60, bh = 8;
            gui_gp_fill_round(og, bx, by, bw, bh, 4, 0xFFE3EDF2);
            if (G.busy_progress < 0) {
                int span = 120;
                int travel = bw + span;
                int64_t t = GetTickCount64() - G.busy_start;
                int pos = (int)((t % 1600) * travel / 1600);
                int x0 = bx + pos - span;
                int x1 = bx + pos;
                if (x0 < bx) x0 = bx;
                if (x1 > bx + bw) x1 = bx + bw;
                if (x1 > x0)
                    gui_gp_fill_round(og, x0, by, x1 - x0, bh, 4, GC_ACCENT);
            } else {
                int fill = bw * G.busy_progress / 100;
                if (fill > 0)
                    gui_gp_fill_round(og, bx, by, fill, bh, 4, GC_ACCENT);
            }
            for (int bi = 0; bi < L->button_count; bi++) {
                VfGuiButton *b = &L->buttons[bi];
                if (b->id == 10 || b->id == 12)
                    gui_draw_button(og, b, G.btn_hover[b->id], 0);
            }
            GdipDeleteGraphics(og);
        }
        gui_text(dc, G.f_h2, gui_rgb(GC_TEXT), c.left + 20, c.top + 20, w - 40, 36,
                 G.busy_title, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        wchar_t pbuf[64];
        if (G.paused) wcscpy(pbuf, L"已暂停 · 点击“继续”恢复");
        else if (G.busy_progress >= 0) _snwprintf(pbuf, 64, L"%d%%", G.busy_progress);
        else wcscpy(pbuf, L"处理中…");
        gui_text(dc, G.f_small, gui_rgb(GC_SUB), c.left + 20, c.top + 92, w - 40, 24,
                 pbuf, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        gui_text(dc, G.f_small, gui_rgb(GC_MUTED), c.left + 20, c.top + 116, w - 40, 22,
                 L"可暂停/继续；Esc 或“取消”中止当前操作", DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        for (int bi = 0; bi < L->button_count; bi++) {
            VfGuiButton *b = &L->buttons[bi];
            if (b->id == 10 || b->id == 12)
                gui_text(dc, G.f_small_bold, gui_rgb(GC_TEXT), b->r.left, b->r.top, b->r.right - b->r.left, b->r.bottom - b->r.top,
                         b->label, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
    }
    if (!G.busy && G.toast_text[0] && G.toast_until > (int64_t)GetTickCount64()) {
        int tw = 300, th = 46;
        int tx = cw / 2 - tw / 2;
        int ty = ch - 46 - th - 20;
        VfgGraphics *tg = NULL;
        if (GdipCreateFromHDC(dc, &tg) == 0 && tg) {
            GdipSetSmoothingMode(tg, 4);
            gui_gp_fill_round(tg, tx, ty, tw, th, 23, 0xFF172033);
            GdipDeleteGraphics(tg);
        }
        gui_text(dc, G.f_body_bold, RGB(255, 255, 255), tx, ty, tw, th, G.toast_text,
                 DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
}

/* ------------------------------------------------------------------ */
/* Selection / navigation helpers                                      */
/* ------------------------------------------------------------------ */

static int gui_selected_count(void)
{
    int c = 0;
    if (!G.selected) return 0;
    for (int i = 0; i < G.row_count; i++)
        if (G.selected[i]) c++;
    return c;
}

static int gui_row_at_y(int my)
{
    VfGuiLayout *L = &G.layout;
    if (my < L->rows.top || my >= L->rows.bottom) return -1;
    float pos = (float)(my - L->rows.top) + G.scroll_px;
    int row = (int)(pos / (float)L->row_h);
    if (row < 0 || row >= G.row_count) return -1;
    return row;
}

static void gui_select_row(int row, int ctrl, int shift)
{
    if (row < 0 || row >= G.row_count || !G.selected) return;
    if (shift && G.anchor_row >= 0) {
        int lo = row < G.anchor_row ? row : G.anchor_row;
        int hi = row > G.anchor_row ? row : G.anchor_row;
        if (!ctrl) memset(G.selected, 0, (size_t)G.row_count);
        for (int i = lo; i <= hi; i++) G.selected[i] = 1;
    } else if (ctrl) {
        G.selected[row] = (unsigned char)!G.selected[row];
        G.anchor_row = row;
    } else {
        memset(G.selected, 0, (size_t)G.row_count);
        G.selected[row] = 1;
        G.anchor_row = row;
    }
    G.dirty = 1;
}

static void gui_clamp_scroll(void)
{
    VfGuiLayout *L = &G.layout;
    int view_h = L->rows.bottom - L->rows.top;
    int content_h = G.row_count * L->row_h;
    int max_scroll = content_h > view_h ? content_h - view_h : 0;
    if (G.scroll_target < 0) G.scroll_target = 0;
    if (G.scroll_target > max_scroll) G.scroll_target = max_scroll;
}

static void gui_ensure_row_visible(int row)
{
    if (row < 0 || row >= G.row_count) return;
    VfGuiLayout *L = &G.layout;
    int view_h = L->rows.bottom - L->rows.top;
    int top = row * L->row_h;
    int bottom = top + L->row_h;
    if (top < G.scroll_target) G.scroll_target = top;
    if (bottom > G.scroll_target + view_h) G.scroll_target = bottom - view_h;
    gui_clamp_scroll();
    G.dirty = 1;
}

/* ------------------------------------------------------------------ */
/* Archive modification helpers (GUI)                                  */
/* ------------------------------------------------------------------ */

static int gui_gather_inputs(VfGather *g, wchar_t **inputs, int ninputs, const wchar_t *prefix)
{
    memset(g, 0, sizeof(*g));
    g->out_full = (wchar_t *)G.archive_path;
    wchar_t *cwd = vf_full_path(L".");
    if (!cwd) {
        vf_err("错误: 无法获取当前目录\n");
        return 0;
    }
    size_t cl = wcslen(cwd);
    if (cl > 0 && cwd[cl - 1] != L'\\') {
        wchar_t *nc = (wchar_t *)realloc(cwd, (cl + 2) * sizeof(wchar_t));
        if (nc) { cwd = nc; wcscat(cwd, L"\\"); }
    }
    for (int i = 0; i < ninputs && !g->failed; i++) {
        wchar_t *full = vf_full_path(inputs[i]);
        if (!full) { vf_err("错误: 无效的输入路径\n"); g->failed = 1; break; }
        DWORD attrs = GetFileAttributesW(full);
        if (attrs == INVALID_FILE_ATTRIBUTES) {
            vf_err("错误: 输入不存在\n");
            free(full); g->failed = 1; break;
        }
        if (attrs & FILE_ATTRIBUTE_REPARSE_POINT) {
            vf_err("错误: 不支持添加重解析点/符号链接\n");
            free(full); g->failed = 1; break;
        }
        if (_wcsicmp(full, G.archive_path) == 0) {
            free(full); continue;
        }
        wchar_t *root = vf_input_arc_root(full, cwd, vf_is_absolute_w(inputs[i]));
        if (!root) { vf_err("错误: 无法生成归档内路径\n"); free(full); g->failed = 1; break; }
        int is_dir = (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0;
        uint64_t fsz = 0;
        if (!is_dir) {
            WIN32_FILE_ATTRIBUTE_DATA fad;
            if (!GetFileAttributesExW(full, GetFileExInfoStandard, &fad)) {
                vf_err("错误: 无法读取输入文件大小\n");
                free(root); free(full); g->failed = 1; break;
            }
            fsz = ((uint64_t)fad.nFileSizeHigh << 32) | fad.nFileSizeLow;
        }
        if (!vf_gather_walk(g, full, root, is_dir, fsz)) g->failed = 1;
        free(root);
        free(full);
    }
    free(cwd);
    if (g->failed || g->n == 0) {
        if (!g->failed) vf_err("错误: 没有可添加的文件或文件夹\n");
        vf_gather_free(g);
        return 0;
    }
    if (prefix && prefix[0]) {
        for (size_t i = 0; i < g->n; i++) {
            size_t pl = wcslen(prefix), al = wcslen(g->v[i].arc);
            wchar_t *na = (wchar_t *)malloc((pl + al + 2) * sizeof(wchar_t));
            if (!na) { g->failed = 1; break; }
            wcscpy(na, prefix);
            if (pl > 0 && na[pl - 1] != L'/') wcscat(na, L"/");
            wcscat(na, g->v[i].arc);
            free(g->v[i].arc);
            g->v[i].arc = na;
        }
    }
    if (g->failed) { vf_gather_free(g); return 0; }
    qsort(g->v, g->n, sizeof(VfAddEntry), vf_entry_cmp);
    for (size_t i = 1; i < g->n; i++) {
        if (vf_arc_keys_equal(g->v[i - 1].arc, g->v[i].arc)) {
            vf_err("错误: 归档内存在同名条目冲突\n");
            vf_gather_free(g);
            return 0;
        }
    }
    return 1;
}

static int gui_make_temp_path(const wchar_t *archive_full, wchar_t *out, size_t cap)
{
    _snwprintf(out, cap, L"%ls.vefurl-%lu.tmp", archive_full, (unsigned long)GetCurrentProcessId());
    out[cap - 1] = 0;
    return 1;
}

static int gui_conflicts_with_add(const VfArchive *old, mz_uint index, const VfGather *add)
{
    if (!add) return 0;
    char *raw = vf_get_entry_name((mz_zip_archive *)&old->zip, index);
    wchar_t *w = raw ? vf_entry_wide_name(raw) : NULL;
    free(raw);
    if (!w) return 0;
    for (wchar_t *p = w; *p; p++) if (*p == L'\\') *p = L'/';
    int conflict = 0;
    for (size_t i = 0; i < add->n; i++) {
        if (vf_arc_keys_equal(w, add->v[i].arc)) { conflict = 1; break; }
    }
    free(w);
    return conflict;
}

static int gui_add_entry_to_writer(mz_zip_archive *zip, const VfAddEntry *e, int level)
{
    char *arc_utf8 = vf_wide_to_utf8(e->arc);
    if (!arc_utf8) { vf_err("错误: 无法转换归档条目名称\n"); return 0; }
    mz_bool ok;
    if (e->is_dir) {
        time_t mt = e->mtime;
        ok = mz_zip_writer_add_mem_ex_v2(zip, arc_utf8, "", 0, NULL, 0, MZ_NO_COMPRESSION,
                                         0, 0, mt ? &mt : NULL, NULL, 0, NULL, 0);
    } else {
        HANDLE h = CreateFileW(e->disk, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                               NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (h == INVALID_HANDLE_VALUE) {
            vf_err("错误: 无法读取输入文件（系统错误 %lu）\n", GetLastError());
            free(arc_utf8);
            return 0;
        }
        ok = mz_zip_writer_add_read_buf_callback(zip, arc_utf8, vf_source_read_cb, h, e->size,
                                                 e->mtime ? &e->mtime : NULL, NULL, 0, (mz_uint)level,
                                                 NULL, 0, NULL, 0);
        CloseHandle(h);
    }
    if (!ok) {
        vf_err("错误: 添加条目失败（%s）\n", mz_zip_get_error_string(zip->m_last_error));
        free(arc_utf8);
        return 0;
    }
    free(arc_utf8);
    return 1;
}

static int gui_rewrite_archive(const wchar_t *archive_full, const unsigned char *remove_flags,
                               const VfGather *add, int level)
{
    VfArchive old;
    memset(&old, 0, sizeof(old));
    if (!vf_open_archive(archive_full, &old))
        return 0;
    mz_uint old_count = mz_zip_reader_get_num_files(&old.zip);
    wchar_t temp[4300];
    gui_make_temp_path(archive_full, temp, 4300);
    FILE *fp = _wfopen(temp, L"wb");
    if (!fp) {
        vf_err("错误: 无法创建临时归档文件（目录不可写？）\n");
        vf_close_archive(&old);
        return 0;
    }
    mz_zip_archive zip;
    memset(&zip, 0, sizeof(zip));
    if (!mz_zip_writer_init_cfile(&zip, fp, 0)) {
        vf_err("错误: 无法初始化 ZIP 写入器\n");
        fclose(fp);
        DeleteFileW(temp);
        vf_close_archive(&old);
        return 0;
    }
    int failed = 0;
    for (mz_uint i = 0; i < old_count && !failed; i++) {
        if (remove_flags && remove_flags[i]) continue;
        if (add && gui_conflicts_with_add(&old, i, add)) continue;
        if (!mz_zip_writer_add_from_zip_reader(&zip, &old.zip, i)) {
            vf_err("错误: 复制原有条目失败（%s）\n", mz_zip_get_error_string(zip.m_last_error));
            failed = 1;
            break;
        }
    }
    if (!failed && add) {
        for (size_t i = 0; i < add->n && !failed; i++) {
            if (!gui_add_entry_to_writer(&zip, &add->v[i], level))
                failed = 1;
        }
    }
    if (!failed) {
        if (!mz_zip_writer_finalize_archive(&zip)) {
            vf_err("错误: 完成归档写入失败（%s）\n", mz_zip_get_error_string(zip.m_last_error));
            failed = 1;
        }
    }
    if (!mz_zip_writer_end(&zip)) {
        if (!failed) {
            vf_err("错误: 关闭 ZIP 写入器失败\n");
            failed = 1;
        }
    }
    fclose(fp);
    vf_close_archive(&old);
    if (!failed) {
        if (!MoveFileExW(temp, archive_full, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            vf_err("错误: 无法替换归档文件（系统错误 %lu）\n", GetLastError());
            failed = 1;
        }
    }
    if (failed)
        DeleteFileW(temp);
    return failed ? 0 : 1;
}

static int gui_write_new_archive(const wchar_t *archive_full, const VfGather *add, int level)
{
    wchar_t temp[4300];
    gui_make_temp_path(archive_full, temp, 4300);
    FILE *fp = _wfopen(temp, L"wb");
    if (!fp) {
        vf_err("错误: 无法创建归档文件（目录不可写？）\n");
        return 0;
    }
    mz_zip_archive zip;
    memset(&zip, 0, sizeof(zip));
    if (!mz_zip_writer_init_cfile(&zip, fp, 0)) {
        vf_err("错误: 无法初始化 ZIP 写入器\n");
        fclose(fp);
        DeleteFileW(temp);
        return 0;
    }
    int failed = 0;
    if (add) {
        for (size_t i = 0; i < add->n && !failed; i++) {
            if (!gui_add_entry_to_writer(&zip, &add->v[i], level))
                failed = 1;
        }
    }
    if (!failed) {
        if (!mz_zip_writer_finalize_archive(&zip)) {
            vf_err("错误: 完成归档写入失败（%s）\n", mz_zip_get_error_string(zip.m_last_error));
            failed = 1;
        }
    }
    if (!mz_zip_writer_end(&zip)) {
        if (!failed) { vf_err("错误: 关闭 ZIP 写入器失败\n"); failed = 1; }
    }
    fclose(fp);
    if (!failed) {
        if (!MoveFileExW(temp, archive_full, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            vf_err("错误: 无法写入归档文件（系统错误 %lu）\n", GetLastError());
            failed = 1;
        }
    }
    if (failed) DeleteFileW(temp);
    return failed ? 0 : 1;
}

static void gui_add_inputs(wchar_t **inputs, int n)
{
    if (!G.has_archive) return;
    if (G.external || gui_has_encrypted_entries()) { gui_add_inputs_via_7za(inputs, n); return; }
    wchar_t saved_prefix[4096];
    wcscpy(saved_prefix, G.prefix);
    vf_last_error_msg[0] = 0;
    VfGather g;
    if (!gui_gather_inputs(&g, inputs, n, saved_prefix)) {
        vf_gather_free(&g);
        gui_show_error();
        return;
    }
    vf_close_archive(&G.ar);
    gui_begin_busy(L"正在更新归档…");
    int ok = gui_rewrite_archive(G.archive_path, NULL, &g, gui_zip_comp_level);
    int canceled = G.cancel_requested;
    gui_end_busy();
    size_t added = g.n;
    vf_gather_free(&g);
    /* Reload while preserving current folder. */
    VfArchive na;
    memset(&na, 0, sizeof(na));
    if (!vf_open_archive(G.archive_path, &na)) {
        gui_show_error();
        gui_cleanup_archive_state();
        return;
    }
    vf_close_archive(&G.ar);
    G.ar = na;
    G.ar.zip.m_pIO_opaque = &G.ar.zip;
    if (!gui_load_entries_from_archive()) {
        gui_show_error();
        gui_cleanup_archive_state();
        return;
    }
    wcscpy(G.prefix, saved_prefix);
    gui_rebuild_rows();
    gui_update_summary();
    if (ok) {
        gui_set_status(L"已添加 %llu 个条目", (unsigned long long)added);
    } else if (canceled) {
        gui_set_status(L"已取消添加，归档未改变");
    } else {
        gui_show_error();
        gui_set_status(L"添加失败，归档未改变");
    }
}

static int gui_7za_edit_supported(void)
{
    if (!G.has_archive) return 0;
    const wchar_t *dot = wcsrchr(G.archive_path, L'.');
    if (!dot) return 0;
    return _wcsicmp(dot, L".zip") == 0 || _wcsicmp(dot, L".7z") == 0 || _wcsicmp(dot, L".tar") == 0;
}

static const wchar_t *gui_7za_type_switch(void)
{
    const wchar_t *dot = wcsrchr(G.archive_path, L'.');
    if (dot && _wcsicmp(dot, L".zip") == 0) return L"-tzip";
    if (dot && _wcsicmp(dot, L".7z") == 0) return L"-t7z";
    if (dot && _wcsicmp(dot, L".tar") == 0) return L"-ttar";
    return NULL;
}

static int gui_edit_temp_copy(const wchar_t *archive_path, wchar_t *temp, size_t cap)
{
    _snwprintf(temp, cap, L"%ls.vefurl-edit-tmp", archive_path);
    temp[cap - 1] = 0;
    DeleteFileW(temp);
    if (!CopyFileW(archive_path, temp, FALSE)) {
        vf_err("错误: 无法创建归档临时副本（系统错误 %lu）\n", GetLastError());
        return 0;
    }
    return 1;
}

static void gui_after_7za_edit_reload(const wchar_t *archive_path, const wchar_t *prefix,
                                      const wchar_t *password, int was_encrypted)
{
    gui_load_archive_path(archive_path);
    if (!G.has_archive) return;
    if (prefix && prefix[0]) gui_navigate(prefix);
    else gui_rebuild_rows();
    if (was_encrypted && password && password[0]) {
        wcscpy(G.password, password);
        G.password_cached = 1;
    }
}

static int gui_rmtree(const wchar_t *dir)
{
    wchar_t pattern[4096];
    _snwprintf(pattern, 4096, L"%ls\\*", dir);
    pattern[4095] = 0;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pattern, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
            wchar_t child[4096];
            _snwprintf(child, 4096, L"%ls\\%ls", dir, fd.cFileName);
            child[4095] = 0;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_READONLY) SetFileAttributesW(child, FILE_ATTRIBUTE_NORMAL);
                gui_rmtree(child);
            } else {
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_READONLY) SetFileAttributesW(child, FILE_ATTRIBUTE_NORMAL);
                DeleteFileW(child);
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    return RemoveDirectoryW(dir) ? 1 : 0;
}

static int gui_make_stage_dir(wchar_t *out, size_t cap)
{
    wchar_t tmp[1024];
    if (GetTempPathW(1024, tmp) == 0) {
        vf_err("错误: 无法获取临时目录\n");
        return 0;
    }
    static LONG seq = 0;
    for (int tries = 0; tries < 20; tries++) {
        seq++;
        _snwprintf(out, cap, L"%lsvefurl-stage-%lu-%ld", tmp,
                   (unsigned long)GetCurrentProcessId(), (long)seq);
        out[cap - 1] = 0;
        if (CreateDirectoryW(out, NULL)) return 1;
        if (GetLastError() != ERROR_ALREADY_EXISTS) break;
    }
    vf_err("错误: 无法创建添加条目的暂存目录\n");
    return 0;
}

static int gui_tar_extract_to(const wchar_t *dest_full, int selected_only)
{
    if (!G.tar_backend) return 0;
    for (int i = 0; i < G.entry_count; i++) {
        if (!G.entries[i].supported) {
            vf_err("错误: 归档包含符号链接或特殊条目，当前版本暂不支持安全解压\n");
            return 0;
        }
    }
    wchar_t args[32768];
    wcscpy(args, L"-xf");
    if (!gui_7z_append_arg(args, 32768, G.archive_path) ||
        !gui_7z_append_arg(args, 32768, L"-C") ||
        !gui_7z_append_arg(args, 32768, dest_full))
        return 0;
    if (selected_only) {
        if (!gui_7z_append_arg(args, 32768, L"--")) return 0;
        int marked = 0;
        for (int r = 0; r < G.row_count; r++) {
            if (!G.selected || !G.selected[r]) continue;
            VfGuiRow *row = &G.rows[r];
            wchar_t pathbuf[4096];
            if (row->entry_index >= 0 && row->entry_index < G.entry_count) {
                wcsncpy(pathbuf, G.entries[row->entry_index].path, 4095);
                pathbuf[4095] = 0;
            } else {
                _snwprintf(pathbuf, 4096, L"%ls%ls", G.prefix, row->name);
                pathbuf[4095] = 0;
            }
            if (!gui_7z_append_arg(args, 32768, pathbuf)) {
                vf_err("错误: 所选条目过多或名称含不支持的字符\n");
                return 0;
            }
            marked++;
        }
        if (!marked) return 0;
    }
    vf_last_error_msg[0] = 0;
    gui_begin_busy(L"正在通过 Windows bsdtar 解压…");
    char *out = NULL;
    DWORD ec = 0;
    int ran = gui_run_tar_args(args, &out, &ec);
    int canceled = G.cancel_requested;
    gui_end_busy();
    free(out);
    if (!ran) return 0;
    if (canceled) {
        vf_err("已取消解压（部分文件可能已写入）\n");
        return 2;
    }
    if (ec != 0) {
        vf_err("错误: tar.exe 解压失败（退出码 %lu）\n", (unsigned long)ec);
        return 0;
    }
    return 1;
}

static int gui_tar_test_ok(void)
{
    wchar_t stage[4096];
    if (!gui_make_stage_dir(stage, 4096)) return 0;
    int r = gui_tar_extract_to(stage, 0);
    gui_rmtree(stage);
    return r == 1;
}

static int gui_stage_entry(const wchar_t *stage, const VfAddEntry *e)
{
    wchar_t target[8192];
    _snwprintf(target, 8192, L"%ls\\%ls", stage, e->arc);
    target[8191] = 0;
    for (wchar_t *p = target; *p; p++) if (*p == L'/') *p = L'\\';
    if (e->is_dir) {
        if (!vf_mkdirs(target)) {
            vf_err("错误: 无法创建暂存目录（系统错误 %lu）\n", GetLastError());
            return 0;
        }
        return 1;
    }
    if (!vf_ensure_parent_dirs(target)) {
        vf_err("错误: 无法创建暂存父目录（系统错误 %lu）\n", GetLastError());
        return 0;
    }
    if (CreateHardLinkW(target, e->disk, NULL)) return 1;
    if (CopyFileW(e->disk, target, FALSE)) return 1;
    vf_err("错误: 无法暂存要添加的文件（系统错误 %lu）\n", GetLastError());
    return 0;
}

static int gui_add_inputs_via_7za(wchar_t **inputs, int n)
{
    if (!G.has_archive) return 0;
    if (!gui_7za_edit_supported()) {
        MessageBoxW(G.hwnd, L"当前归档格式暂不支持添加条目。", L"Vefurl", MB_OK | MB_ICONINFORMATION);
        return 0;
    }
    int encrypted = gui_has_encrypted_entries();
    if (encrypted && !gui_get_password()) return 0;
    wchar_t saved_path[4096], saved_prefix[4096], saved_pw[256];
    wcscpy(saved_path, G.archive_path);
    wcscpy(saved_prefix, G.prefix);
    saved_pw[0] = 0;
    if (encrypted) {
        wcsncpy(saved_pw, G.password, 255);
        saved_pw[255] = 0;
    }
    VfGather g;
    if (!gui_gather_inputs(&g, inputs, n, saved_prefix)) {
        SecureZeroMemory(saved_pw, sizeof(saved_pw));
        gui_show_error();
        return 0;
    }
    size_t added = g.n;
    wchar_t stage[4096];
    if (!gui_make_stage_dir(stage, 4096)) {
        SecureZeroMemory(saved_pw, sizeof(saved_pw));
        vf_gather_free(&g);
        gui_show_error();
        return 0;
    }
    int ok = 1, canceled = 0;
    gui_begin_busy(L"正在准备添加条目…");
    for (size_t i = 0; i < g.n; i++) {
        if (G.cancel_requested) { canceled = 1; break; }
        if (!gui_stage_entry(stage, &g.v[i])) { ok = 0; break; }
        gui_pump_busy();
    }
    if (G.cancel_requested) canceled = 1;
    gui_end_busy();
    if (!ok || canceled) {
        gui_rmtree(stage);
        vf_gather_free(&g);
        SecureZeroMemory(saved_pw, sizeof(saved_pw));
        if (canceled) gui_set_status(L"已取消添加，归档未改变");
        else { gui_show_error(); gui_set_status(L"添加失败，归档未改变"); }
        return canceled ? 2 : 0;
    }
    wchar_t temp_arc[4096];
    if (!gui_edit_temp_copy(saved_path, temp_arc, 4096)) {
        gui_rmtree(stage);
        vf_gather_free(&g);
        SecureZeroMemory(saved_pw, sizeof(saved_pw));
        gui_show_error();
        return 0;
    }
    wchar_t args[32768];
    wcscpy(args, L"a -y -sccUTF-8");
    int argok = 1;
    const wchar_t *ts = gui_7za_type_switch();
    if (ts && !gui_7z_append_arg(args, 32768, ts)) argok = 0;
    if (encrypted && ts && _wcsicmp(ts, L"-tzip") == 0) {
        if (!gui_7z_append_arg(args, 32768, L"-mem=AES256")) argok = 0;
    }
    if (encrypted) {
        wchar_t pwopt[320];
        _snwprintf(pwopt, 320, L"-p%ls", saved_pw);
        pwopt[319] = 0;
        if (!gui_7z_append_arg(args, 32768, pwopt)) argok = 0;
        SecureZeroMemory(pwopt, sizeof(pwopt));
    }
    if (!gui_7z_append_arg(args, 32768, temp_arc) ||
        !gui_7z_append_arg(args, 32768, L"*"))
        argok = 0;
    if (!argok) {
        DeleteFileW(temp_arc);
        gui_rmtree(stage);
        vf_gather_free(&g);
        SecureZeroMemory(saved_pw, sizeof(saved_pw));
        MessageBoxW(G.hwnd, L"条目名称或密码包含不支持的字符，无法添加。", L"Vefurl", MB_OK | MB_ICONWARNING);
        return 0;
    }
    vf_close_archive(&G.ar);
    memset(&G.ar, 0, sizeof(G.ar));
    vf_last_error_msg[0] = 0;
    gui_begin_busy(L"正在向归档添加条目…");
    char *out = NULL;
    DWORD ec = 0;
    int ran = gui_run_7za_args_ex(args, stage, &out, &ec);
    canceled = G.cancel_requested;
    gui_end_busy();
    free(out);
    int moved = 0;
    if (!canceled && ran && ec == 0) {
        if (MoveFileExW(temp_arc, saved_path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) moved = 1;
        else vf_err("错误: 无法写入归档文件（系统错误 %lu）\n", GetLastError());
    } else if (!canceled && ran && ec != 0) {
        vf_err("错误: 7za 添加条目失败（退出码 %lu）\n", (unsigned long)ec);
    } else if (canceled) {
        vf_err("已取消添加，归档未改变\n");
    }
    if (!moved) DeleteFileW(temp_arc);
    gui_rmtree(stage);
    vf_gather_free(&g);
    gui_after_7za_edit_reload(saved_path, saved_prefix, saved_pw, encrypted);
    SecureZeroMemory(saved_pw, sizeof(saved_pw));
    if (canceled) gui_set_status(L"已取消添加，归档未改变");
    else if (moved) gui_set_status(L"已通过 7-Zip 后端添加 %llu 个条目", (unsigned long long)added);
    else { gui_show_error(); gui_set_status(L"添加失败，归档未改变"); }
    return moved ? 1 : (canceled ? 2 : 0);
}

static void gui_delete_selected_via_7za(void)
{
    int sel = gui_selected_count();
    if (sel <= 0) return;
    if (!gui_7za_edit_supported()) {
        MessageBoxW(G.hwnd, L"当前归档格式暂不支持在归档内删除条目。", L"Vefurl", MB_OK | MB_ICONINFORMATION);
        return;
    }
    wchar_t msg[256];
    _snwprintf(msg, 256, L"删除所选的 %d 个项目？\n这会重写归档文件，且无法撤销。", sel);
    msg[255] = 0;
    if (MessageBoxW(G.hwnd, msg, L"Vefurl", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
        return;
    wchar_t saved_path[4096], saved_prefix[4096], saved_pw[256];
    wcscpy(saved_path, G.archive_path);
    wcscpy(saved_prefix, G.prefix);
    saved_pw[0] = 0;
    int encrypted = gui_has_encrypted_entries();
    if (encrypted && !gui_get_password()) return;
    if (encrypted) {
        wcsncpy(saved_pw, G.password, 255);
        saved_pw[255] = 0;
    }
    wchar_t args[32768];
    wcscpy(args, L"d -y -sccUTF-8");
    int argok = 1;
    const wchar_t *ts = gui_7za_type_switch();
    if (ts && !gui_7z_append_arg(args, 32768, ts)) argok = 0;
    if (encrypted) {
        wchar_t pwopt[320];
        _snwprintf(pwopt, 320, L"-p%ls", saved_pw);
        pwopt[319] = 0;
        if (!gui_7z_append_arg(args, 32768, pwopt)) argok = 0;
        SecureZeroMemory(pwopt, sizeof(pwopt));
    }
    wchar_t temp_arc[4096];
    if (!argok || !gui_edit_temp_copy(saved_path, temp_arc, 4096)) {
        SecureZeroMemory(saved_pw, sizeof(saved_pw));
        if (vf_last_error_msg[0]) gui_show_error();
        return;
    }
    if (!gui_7z_append_arg(args, 32768, temp_arc)) argok = 0;
    for (int r = 0; r < G.row_count && argok; r++) {
        if (!G.selected || !G.selected[r]) continue;
        VfGuiRow *row = &G.rows[r];
        wchar_t pathbuf[4096];
        if (row->entry_index >= 0 && row->entry_index < G.entry_count) {
            wcsncpy(pathbuf, G.entries[row->entry_index].path, 4095);
            pathbuf[4095] = 0;
        } else {
            _snwprintf(pathbuf, 4096, L"%ls%ls", saved_prefix, row->name);
            pathbuf[4095] = 0;
        }
        if (!gui_7z_append_arg(args, 32768, pathbuf)) argok = 0;
    }
    if (!argok) {
        DeleteFileW(temp_arc);
        SecureZeroMemory(saved_pw, sizeof(saved_pw));
        MessageBoxW(G.hwnd, L"所选条目过多或名称含不支持的字符，无法删除。", L"Vefurl", MB_OK | MB_ICONWARNING);
        return;
    }
    vf_close_archive(&G.ar);
    memset(&G.ar, 0, sizeof(G.ar));
    vf_last_error_msg[0] = 0;
    gui_begin_busy(L"正在更新归档…");
    char *out = NULL;
    DWORD ec = 0;
    int ran = gui_run_7za_args(args, &out, &ec);
    int canceled = G.cancel_requested;
    gui_end_busy();
    free(out);
    int moved = 0;
    if (!canceled && ran && ec == 0) {
        if (MoveFileExW(temp_arc, saved_path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) moved = 1;
        else vf_err("错误: 无法写入归档文件（系统错误 %lu）\n", GetLastError());
    } else if (!canceled && ran && ec != 0) {
        vf_err("错误: 7za 删除失败（退出码 %lu）\n", (unsigned long)ec);
    } else if (canceled) {
        vf_err("已取消删除，归档未改变\n");
    }
    if (!moved) DeleteFileW(temp_arc);
    gui_after_7za_edit_reload(saved_path, saved_prefix, saved_pw, encrypted);
    SecureZeroMemory(saved_pw, sizeof(saved_pw));
    if (canceled) gui_set_status(L"已取消删除，归档未改变");
    else if (moved) gui_set_status(L"已通过 7-Zip 后端删除 %d 个项目", sel);
    else { gui_show_error(); gui_set_status(L"删除失败，归档未改变"); }
}

static void gui_rename_selected(void)
{
    if (!G.has_archive) return;
    if (gui_selected_count() != 1) {
        MessageBoxW(G.hwnd, L"请只选择一个要重命名的文件。", L"Vefurl", MB_OK | MB_ICONINFORMATION);
        return;
    }
    int r = -1;
    for (int i = 0; i < G.row_count; i++) if (G.selected && G.selected[i]) { r = i; break; }
    if (r < 0) return;
    VfGuiRow *row = &G.rows[r];
    if (!gui_7za_edit_supported()) {
        MessageBoxW(G.hwnd, L"当前格式暂不支持在归档内重命名。", L"Vefurl", MB_OK | MB_ICONINFORMATION);
        return;
    }
    wchar_t oldpath[4096];
    if (row->entry_index >= 0 && row->entry_index < G.entry_count) {
        wcsncpy(oldpath, G.entries[row->entry_index].path, 4095);
        oldpath[4095] = 0;
    } else {
        _snwprintf(oldpath, 4096, L"%ls%ls", G.prefix, row->name);
        oldpath[4095] = 0;
    }
    wchar_t newname[512];
    wcsncpy(newname, row->name, 511);
    newname[511] = 0;
    if (!gui_prompt_text_ex(newname, 512, L"重命名 · Vefurl",
                            L"输入新的名称（不能包含路径分隔符）：", row->name, 0))
        return;
    if (!newname[0] || wcscmp(newname, row->name) == 0) return;
    if (wcschr(newname, L'/') || wcschr(newname, L'\\')) {
        MessageBoxW(G.hwnd, L"新文件名不能包含路径分隔符。", L"Vefurl", MB_OK | MB_ICONWARNING);
        return;
    }
    wchar_t *rel = NULL;
    if (!vf_sanitize_entry(newname, row->is_dir, &rel) || _wcsicmp(rel, newname) != 0) {
        free(rel);
        MessageBoxW(G.hwnd, L"新文件名无效，或包含 Windows 不允许的字符/设备名。", L"Vefurl", MB_OK | MB_ICONWARNING);
        return;
    }
    free(rel);
    wchar_t newpath[4096];
    _snwprintf(newpath, 4096, L"%ls%ls", G.prefix, newname);
    newpath[4095] = 0;
    size_t nplen = wcslen(newpath);
    for (int i = 0; i < G.entry_count; i++) {
        if (_wcsicmp(G.entries[i].path, newpath) == 0 ||
            (_wcsnicmp(G.entries[i].path, newpath, nplen) == 0 && G.entries[i].path[nplen] == L'/')) {
            MessageBoxW(G.hwnd, L"当前文件夹中已存在同名条目。", L"Vefurl", MB_OK | MB_ICONWARNING);
            return;
        }
    }
    wchar_t saved_path[4096], saved_prefix[4096], saved_pw[256];
    wcscpy(saved_path, G.archive_path);
    wcscpy(saved_prefix, G.prefix);
    saved_pw[0] = 0;
    int encrypted = gui_has_encrypted_entries();
    if (encrypted && !gui_get_password()) return;
    if (encrypted) {
        wcsncpy(saved_pw, G.password, 255);
        saved_pw[255] = 0;
    }
    wchar_t args[32768];
    wcscpy(args, L"rn -y -sccUTF-8");
    int argok = 1;
    const wchar_t *ts = gui_7za_type_switch();
    if (ts && !gui_7z_append_arg(args, 32768, ts)) argok = 0;
    if (encrypted) {
        wchar_t pwopt[320];
        _snwprintf(pwopt, 320, L"-p%ls", saved_pw);
        pwopt[319] = 0;
        if (!gui_7z_append_arg(args, 32768, pwopt)) argok = 0;
        SecureZeroMemory(pwopt, sizeof(pwopt));
    }
    wchar_t temp_arc[4096];
    if (!argok || !gui_edit_temp_copy(saved_path, temp_arc, 4096)) {
        SecureZeroMemory(saved_pw, sizeof(saved_pw));
        if (vf_last_error_msg[0]) gui_show_error();
        return;
    }
    if (!gui_7z_append_arg(args, 32768, temp_arc) ||
        !gui_7z_append_arg(args, 32768, oldpath) ||
        !gui_7z_append_arg(args, 32768, newpath))
        argok = 0;
    if (!argok) {
        DeleteFileW(temp_arc);
        SecureZeroMemory(saved_pw, sizeof(saved_pw));
        MessageBoxW(G.hwnd, L"条目路径或新名称包含不支持的字符，无法重命名。", L"Vefurl", MB_OK | MB_ICONWARNING);
        return;
    }
    vf_close_archive(&G.ar);
    memset(&G.ar, 0, sizeof(G.ar));
    vf_last_error_msg[0] = 0;
    gui_begin_busy(L"正在重命名条目…");
    char *out = NULL;
    DWORD ec = 0;
    int ran = gui_run_7za_args(args, &out, &ec);
    int canceled = G.cancel_requested;
    gui_end_busy();
    free(out);
    int moved = 0;
    if (!canceled && ran && ec == 0) {
        if (MoveFileExW(temp_arc, saved_path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) moved = 1;
        else vf_err("错误: 无法写入归档文件（系统错误 %lu）\n", GetLastError());
    } else if (!canceled && ran && ec != 0) {
        vf_err("错误: 7za 重命名失败（退出码 %lu）\n", (unsigned long)ec);
    } else if (canceled) {
        vf_err("已取消重命名，归档未改变\n");
    }
    if (!moved) DeleteFileW(temp_arc);
    gui_after_7za_edit_reload(saved_path, saved_prefix, saved_pw, encrypted);
    SecureZeroMemory(saved_pw, sizeof(saved_pw));
    if (canceled) { gui_set_status(L"已取消重命名，归档未改变"); return; }
    if (!moved) {
        gui_show_error();
        gui_set_status(L"重命名失败，归档未改变");
        return;
    }
    for (int i = 0; i < G.row_count; i++) {
        if (_wcsicmp(G.rows[i].name, newname) == 0) {
            gui_select_row(i, 0, 0);
            break;
        }
    }
    gui_set_status(L"已重命名为 %ls", newname);
}

static void gui_delete_selected(void)
{
    if (!G.has_archive) return;
    if (G.external || gui_has_encrypted_entries()) {
        gui_delete_selected_via_7za();
        return;
    }
    int sel = gui_selected_count();
    if (sel <= 0) return;
    wchar_t msg[256];
    _snwprintf(msg, 256, L"删除所选的 %d 个项目？\n这会重写归档文件，且无法撤销。", sel);
    msg[255] = 0;
    if (MessageBoxW(G.hwnd, msg, L"Vefurl", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
        return;
    unsigned char *flags = (unsigned char *)calloc((size_t)(G.archive_count > 0 ? G.archive_count : 1), 1);
    if (!flags) return;
    for (int r = 0; r < G.row_count; r++) {
        if (!G.selected[r]) continue;
        VfGuiRow *row = &G.rows[r];
        if (!row->is_dir) {
            if (row->entry_index >= 0 && row->entry_index < G.entry_count)
                flags[row->entry_index] = 1;
        } else {
            wchar_t dirpath[4096];
            _snwprintf(dirpath, 4096, L"%ls%ls/", G.prefix, row->name);
            dirpath[4095] = 0;
            size_t dl = wcslen(dirpath);
            for (int i = 0; i < G.entry_count; i++) {
                const wchar_t *p = G.entries[i].path;
                size_t pl = wcslen(p);
                if (pl && _wcsnicmp(p, dirpath, pl) == 0 && pl == dl - 1) {
                    flags[G.entries[i].index] = 1;
                } else if (pl >= dl && _wcsnicmp(p, dirpath, dl) == 0) {
                    flags[G.entries[i].index] = 1;
                }
            }
        }
    }
    wchar_t saved_prefix[4096];
    wcscpy(saved_prefix, G.prefix);
    vf_last_error_msg[0] = 0;
    vf_close_archive(&G.ar);
    gui_begin_busy(L"正在更新归档…");
    int ok = gui_rewrite_archive(G.archive_path, flags, NULL, gui_zip_comp_level);
    gui_end_busy();
    free(flags);
    VfArchive na;
    memset(&na, 0, sizeof(na));
    if (!vf_open_archive(G.archive_path, &na)) {
        gui_show_error();
        gui_cleanup_archive_state();
        return;
    }
    vf_close_archive(&G.ar);
    G.ar = na;
    G.ar.zip.m_pIO_opaque = &G.ar.zip;
    if (!gui_load_entries_from_archive()) {
        gui_show_error();
        gui_cleanup_archive_state();
        return;
    }
    wcscpy(G.prefix, saved_prefix);
    gui_rebuild_rows();
    /* If the current folder disappeared, walk back to its parent. */
    if (G.row_count == 0 && G.prefix[0]) {
        gui_go_up();
    }
    gui_update_summary();
    if (ok) gui_set_status(L"已删除 %d 个项目", sel);
    else { gui_show_error(); gui_set_status(L"删除失败，归档未改变"); }
}

static size_t gui_discard_write_cb(void *opaque, mz_uint64 file_ofs, const void *buf, size_t n)
{
    (void)opaque; (void)file_ofs; (void)buf;
    if (vf_io_pump) vf_io_pump();
    if (vf_io_cancel) return 0;
    return n;
}

static void gui_test_archive(void)
{
    if (!G.has_archive) return;
    if (G.external || gui_has_encrypted_entries()) {
        if (G.tar_backend) {
            vf_last_error_msg[0] = 0;
            if (gui_tar_test_ok()) {
                MessageBoxW(G.hwnd, L"测试通过：RAR/ISO 归档由 Windows bsdtar 完整解压到临时目录校验。", L"Vefurl · 测试归档", MB_OK | MB_ICONINFORMATION);
                gui_set_status(L"测试通过（bsdtar）");
            } else {
                gui_show_error();
                gui_set_status(L"测试失败（bsdtar）");
            }
            return;
        }
        int encrypted = gui_has_encrypted_entries();
        if (encrypted && !gui_get_password()) return;
        vf_last_error_msg[0] = 0;
        if (gui_external_test_ok(encrypted ? G.password : NULL)) {
            MessageBoxW(G.hwnd, L"测试通过：归档由 7-Zip 25.01 校验，所有文件 CRC 正常。", L"Vefurl · 测试归档", MB_OK | MB_ICONINFORMATION);
            gui_set_status(L"测试通过（7-Zip 后端）");
        } else {
            if (encrypted) { G.password_cached = 0; G.password[0] = 0; }
            gui_show_error();
            gui_set_status(L"测试失败（7-Zip 后端）");
        }
        return;
    }
    int tested = 0, failed = 0;
    int canceled = 0;
    uint64_t bytes = 0;
    wchar_t first_fail[512];
    first_fail[0] = 0;
    int total = 0, done = 0;
    for (int i = 0; i < G.entry_count; i++)
        if (!G.entries[i].is_dir) total++;
    gui_begin_busy(L"正在测试归档…");
    for (int i = 0; i < G.entry_count; i++) {
        if (G.cancel_requested) { canceled = 1; break; }
        gui_pump_busy();
        VfGuiEntry *e = &G.entries[i];
        if (e->is_dir) continue;
        int bad = 0;
        if (e->encrypted || !e->supported) bad = 1;
        else if (!mz_zip_reader_extract_to_callback(&G.ar.zip, e->index, gui_discard_write_cb, NULL, 0)) bad = 1;
        if (G.cancel_requested) { canceled = 1; break; }
        if (bad) {
            failed++;
            if (!first_fail[0]) {
                wcsncpy(first_fail, e->path, 511);
                first_fail[511] = 0;
            }
        } else {
            tested++;
            bytes += e->size;
        }
        done++;
        gui_set_busy_progress(done, total);
    }
    if (G.cancel_requested) canceled = 1;
    gui_end_busy();
    if (canceled) {
        gui_set_status(L"已取消测试归档");
        return;
    }
    if (failed == 0) {
        wchar_t msg[256];
        _snwprintf(msg, 256, L"测试通过：%d 个文件，共 %llu 字节，全部 CRC 校验正常。", tested, (unsigned long long)bytes);
        msg[255] = 0;
        MessageBoxW(G.hwnd, msg, L"Vefurl · 测试归档", MB_OK | MB_ICONINFORMATION);
        gui_set_status(L"测试通过：%d 个文件", tested);
    } else {
        wchar_t msg[800];
        _snwprintf(msg, 800, L"测试失败：%d 个文件通过，%d 个文件失败。\n首个失败条目：%ls", tested, failed, first_fail);
        msg[799] = 0;
        MessageBoxW(G.hwnd, msg, L"Vefurl · 测试归档", MB_OK | MB_ICONWARNING);
        gui_set_status(L"测试失败：%d 个文件异常", failed);
    }
    G.dirty = 1;
}

/* -------- extraction -------- */

static int gui_execute_plan(VfExtractPlan *plan)
{
    int failed = 0;
    int canceled = 0;
    int total = 0, done = 0;
    for (size_t i = 0; i < plan->count; i++)
        if (!plan->items[i].is_dir) total++;
    gui_begin_busy(L"正在解压…");
    for (size_t i = 0; i < plan->count; i++) {
        if (G.cancel_requested) { canceled = 1; break; }
        gui_pump_busy();
        VfExtractItem *it = &plan->items[i];
        if (it->is_dir) {
            if (!vf_mkdirs(it->target)) {
                char *u = vf_u8_alloc(it->target);
                vf_err("错误: 无法创建目录: %s\n", u);
                free(u);
                failed = 1;
                break;
            }
            continue;
        }
        if (!vf_ensure_parent_dirs(it->target)) {
            char *u = vf_u8_alloc(it->target);
            vf_err("错误: 无法创建父目录: %s\n", u);
            free(u);
            failed = 1;
            break;
        }
        HANDLE h = CreateFileW(it->target, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (h == INVALID_HANDLE_VALUE) {
            vf_err("错误: 无法写入目标文件（系统错误 %lu）\n", GetLastError());
            failed = 1;
            break;
        }
        VfExtractSink sink;
        sink.h = h;
        sink.written = 0;
        mz_bool ok = mz_zip_reader_extract_to_callback(&G.ar.zip, it->index, vf_extract_write_cb, &sink, 0);
        CloseHandle(h);
        if (!ok) {
            DeleteFileW(it->target);
            if (G.cancel_requested) {
                canceled = 1;
            } else {
                vf_err("错误: 解压失败（CRC 或解压错误）\n");
                failed = 1;
            }
            break;
        }
        done++;
        gui_set_busy_progress(done, total);
    }
    if (G.cancel_requested) canceled = 1;
    gui_end_busy();
    if (canceled) {
        vf_err("已取消解压（部分文件可能已写入）\n");
        return 2;
    }
    return failed;
}

typedef struct {
    VfExtractPlan *plan;
    volatile LONG done;
    volatile LONG total;
    volatile LONG cancel;
    volatile LONG paused;
    volatile LONG finished;
    int failed;
    int canceled;
} VfExtractWorker;

typedef struct {
    VfExtractSink sink;
    VfExtractWorker *worker;
} VfWorkerSink;

static VfExtractWorker *gui_active_extract_worker = NULL;

static size_t gui_worker_write_cb(void *opaque, mz_uint64 file_ofs, const void *buf, size_t n)
{
    VfWorkerSink *ws = (VfWorkerSink *)opaque;
    while (InterlockedCompareExchange(&ws->worker->paused, 0, 0)) {
        if (InterlockedCompareExchange(&ws->worker->cancel, 0, 0)) return 0;
        Sleep(15);
    }
    if (InterlockedCompareExchange(&ws->worker->cancel, 0, 0)) return 0;
    VfExtractSink *s = &ws->sink;
    if (file_ofs != s->written) {
        LARGE_INTEGER li;
        li.QuadPart = (LONGLONG)file_ofs;
        if (!SetFilePointerEx(s->h, li, NULL, FILE_BEGIN)) return 0;
        s->written = file_ofs;
    }
    const unsigned char *p = (const unsigned char *)buf;
    size_t remain = n;
    while (remain > 0) {
        DWORD chunk = (DWORD)(remain > 0x100000 ? 0x100000 : remain);
        DWORD written = 0;
        if (!WriteFile(s->h, p, chunk, &written, NULL) || written == 0) return 0;
        p += written;
        remain -= written;
        s->written += written;
    }
    return n;
}

static DWORD WINAPI gui_extract_worker_thread(LPVOID arg)
{
    VfExtractWorker *w = (VfExtractWorker *)arg;
    for (size_t i = 0; i < w->plan->count; i++) {
        while (InterlockedCompareExchange(&w->paused, 0, 0)) {
            if (InterlockedCompareExchange(&w->cancel, 0, 0)) { w->canceled = 1; goto done; }
            Sleep(15);
        }
        if (InterlockedCompareExchange(&w->cancel, 0, 0)) { w->canceled = 1; goto done; }
        VfExtractItem *it = &w->plan->items[i];
        if (it->is_dir) {
            if (!vf_mkdirs(it->target)) { w->failed = 1; goto done; }
            continue;
        }
        if (!vf_ensure_parent_dirs(it->target)) { w->failed = 1; goto done; }
        HANDLE h = CreateFileW(it->target, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (h == INVALID_HANDLE_VALUE) { w->failed = 1; goto done; }
        VfWorkerSink ws;
        ws.sink.h = h;
        ws.sink.written = 0;
        ws.worker = w;
        mz_bool ok = mz_zip_reader_extract_to_callback(&G.ar.zip, it->index, gui_worker_write_cb, &ws, 0);
        CloseHandle(h);
        if (!ok) {
            DeleteFileW(it->target);
            if (InterlockedCompareExchange(&w->cancel, 0, 0)) w->canceled = 1;
            else w->failed = 1;
            goto done;
        }
        InterlockedIncrement(&w->done);
    }
done:
    InterlockedExchange(&w->finished, 1);
    return 0;
}

static int gui_execute_plan_threaded(VfExtractPlan *plan)
{
    int total = 0;
    for (size_t i = 0; i < plan->count; i++) if (!plan->items[i].is_dir) total++;
    if (total == 0) return 0;
    VfExtractWorker *w = (VfExtractWorker *)calloc(1, sizeof(VfExtractWorker));
    if (!w) return 1;
    w->plan = plan;
    w->total = total;
    gui_begin_busy(L"正在解压…");
    gui_active_extract_worker = w;
    HANDLE th = CreateThread(NULL, 0, gui_extract_worker_thread, w, 0, NULL);
    if (!th) {
        gui_active_extract_worker = NULL;
        gui_end_busy();
        free(w);
        vf_err("警告: 无法创建解压工作线程，回退到同步解压\n");
        return gui_execute_plan(plan);
    }
    for (;;) {
        DWORD wr = WaitForSingleObject(th, 40);
        if (wr == WAIT_OBJECT_0) break;
        InterlockedExchange(&w->paused, G.paused ? 1 : 0);
        if (G.cancel_requested) InterlockedExchange(&w->cancel, 1);
        LONG done = InterlockedCompareExchange(&w->done, 0, 0);
        if (G.busy && !G.paused) {
            G.busy_progress = total > 0 ? (int)(done * 100 / total) : 0;
            G.dirty = 1;
        }
        if (G.busy) gui_pump_busy();
        if (G.cancel_requested) InterlockedExchange(&w->cancel, 1);
    }
    InterlockedExchange(&w->paused, 0);
    CloseHandle(th);
    gui_active_extract_worker = NULL;
    int canceled = w->canceled || G.cancel_requested;
    int failed = w->failed;
    gui_end_busy();
    free(w);
    if (canceled) {
        vf_err("已取消解压（部分文件可能已写入）\n");
        return 2;
    }
    if (failed) {
        vf_err("错误: 解压失败（CRC 或解压错误）\n");
        return 1;
    }
    return 0;
}

static int gui_mark_selection_include(unsigned char *include)
{
    int marked = 0;
    for (int r = 0; r < G.row_count; r++) {
        if (!G.selected[r]) continue;
        VfGuiRow *row = &G.rows[r];
        if (!row->is_dir) {
            if (row->entry_index >= 0 && row->entry_index < G.entry_count) {
                include[row->entry_index] = 1;
                marked++;
            }
        } else {
            wchar_t dirpath[4096];
            _snwprintf(dirpath, 4096, L"%ls%ls/", G.prefix, row->name);
            dirpath[4095] = 0;
            size_t dl = wcslen(dirpath);
            for (int i = 0; i < G.entry_count; i++) {
                const wchar_t *p = G.entries[i].path;
                size_t pl = wcslen(p);
                if ((pl == dl - 1 && _wcsnicmp(p, dirpath, pl) == 0) ||
                    (pl >= dl && _wcsnicmp(p, dirpath, dl) == 0)) {
                    include[G.entries[i].index] = 1;
                    marked++;
                }
            }
        }
    }
    return marked;
}

static int gui_pick_folder(const wchar_t *title, wchar_t *out, size_t cap)
{
    BROWSEINFOW bi;
    memset(&bi, 0, sizeof(bi));
    bi.hwndOwner = G.hwnd;
    bi.lpszTitle = title;
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_EDITBOX;
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    if (!pidl) return 0;
    int ok = SHGetPathFromIDListW(pidl, out) ? 1 : 0;
    CoTaskMemFree(pidl);
    if (ok) out[cap - 1] = 0;
    return ok;
}

static int gui_external_extract_to(const wchar_t *dest_full, int selected_only, const wchar_t *password)
{
    wchar_t args[32768];
    wcscpy(args, L"x -y -spd -sccUTF-8");
    if (password && password[0]) {
        wchar_t pwopt[320];
        _snwprintf(pwopt, 320, L"-p%ls", password);
        pwopt[319] = 0;
        if (!gui_7z_append_arg(args, 32768, pwopt)) {
            vf_err("错误: 密码包含不支持的字符，无法调用 7za\n");
            return 0;
        }
    }
    wchar_t opt[4096];
    _snwprintf(opt, 4096, L"-o%ls", dest_full);
    opt[4095] = 0;
    if (!gui_7z_append_arg(args, 32768, opt) || !gui_7z_append_arg(args, 32768, G.archive_path)) {
        vf_err("错误: 归档路径过长，无法调用 7za\n");
        return 0;
    }
    if (selected_only) {
        for (int r = 0; r < G.row_count; r++) {
            if (!G.selected || !G.selected[r]) continue;
            VfGuiRow *row = &G.rows[r];
            wchar_t pathbuf[4096];
            if (row->entry_index >= 0) {
                if (row->entry_index >= G.entry_count) continue;
                wcsncpy(pathbuf, G.entries[row->entry_index].path, 4095);
                pathbuf[4095] = 0;
            } else {
                _snwprintf(pathbuf, 4096, L"%ls%ls", G.prefix, row->name);
                pathbuf[4095] = 0;
            }
            if (!gui_7z_append_arg(args, 32768, pathbuf)) {
                vf_err("错误: 所选条目过多或名称含引号，无法一次性解压\n");
                return 0;
            }
        }
    }
    gui_set_status(L"正在通过 7-Zip 后端解压…");
    G.dirty = 1;
    gui_begin_busy(L"正在通过 7-Zip 后端解压…");
    char *out = NULL;
    DWORD ec = 0;
    int ran = gui_run_7za_args(args, &out, &ec);
    int canceled = G.cancel_requested;
    gui_end_busy();
    free(out);
    if (!ran) return 0;
    if (canceled) {
        vf_err("已取消解压（部分文件可能已写入）\n");
        return 2;
    }
    if (ec != 0) {
        vf_err("错误: 7za 解压失败（退出码 %lu）\n", (unsigned long)ec);
        return 0;
    }
    return 1;
}

static void gui_external_extract(int selected_only)
{
    int encrypted = gui_has_encrypted_entries();
    if (encrypted && !gui_get_password()) return;
    if (!gui_external_paths_safe()) {
        gui_show_error();
        return;
    }
    if (selected_only && gui_selected_count() == 0) {
        MessageBoxW(G.hwnd, L"请先选择要解压的文件或文件夹。", L"Vefurl", MB_OK | MB_ICONINFORMATION);
        return;
    }
    wchar_t dest[2048];
    if (G.extract_dest_override[0]) {
        wcsncpy(dest, G.extract_dest_override, 2047);
        dest[2047] = 0;
        G.extract_dest_override[0] = 0;
    } else {
        dest[0] = 0;
        if (!gui_pick_folder(L"选择解压目标文件夹", dest, 2048)) return;
    }
    wchar_t *dest_full = vf_full_path(dest);
    if (!dest_full) return;
    if (!vf_mkdirs(dest_full)) {
        vf_err("错误: 无法创建解压目标文件夹\n");
        gui_show_error();
        free(dest_full);
        return;
    }
    if (G.tar_backend) {
        gui_set_status(L"正在通过 Windows bsdtar 解压…");
        G.dirty = 1;
        int tar_ok = gui_tar_extract_to(dest_full, selected_only);
        if (tar_ok == 2) {
            gui_set_status(L"已取消解压（部分文件可能已写入）");
        } else if (!tar_ok) {
            gui_show_error();
            gui_set_status(L"解压失败");
        } else {
            gui_set_status(L"解压完成（bsdtar）：%ls", dest_full);
            gui_show_success_toast(L"解压成功", 1);
        }
        free(dest_full);
        return;
    }
    gui_set_status(L"正在通过 7-Zip 后端解压…");
    G.dirty = 1;
    int ok = gui_external_extract_to(dest_full, selected_only, encrypted ? G.password : NULL);
    if (ok == 2) {
        gui_set_status(L"已取消解压（部分文件可能已写入）");
    } else if (!ok) {
        if (encrypted) { G.password_cached = 0; G.password[0] = 0; }
        gui_show_error();
        gui_set_status(L"解压失败");
    } else {
        gui_set_status(L"解压完成（7-Zip 后端）：%ls", dest_full);
        gui_show_success_toast(L"解压成功", 1);
    }
    free(dest_full);
}

static void gui_do_extract(int selected_only)
{
    if (!G.has_archive) return;
    if (G.external || gui_has_encrypted_entries()) { gui_external_extract(selected_only); return; }
    unsigned char *include = NULL;
    if (selected_only) {
        include = (unsigned char *)calloc((size_t)(G.archive_count > 0 ? G.archive_count : 1), 1);
        if (!include) return;
        if (gui_mark_selection_include(include) == 0) {
            free(include);
            MessageBoxW(G.hwnd, L"请先选择要解压的文件或文件夹。", L"Vefurl", MB_OK | MB_ICONINFORMATION);
            return;
        }
    }
    wchar_t dest[2048];
    if (G.extract_dest_override[0]) {
        wcsncpy(dest, G.extract_dest_override, 2047);
        dest[2047] = 0;
        G.extract_dest_override[0] = 0;
    } else {
        dest[0] = 0;
        if (!gui_pick_folder(L"选择解压目标文件夹", dest, 2048)) {
            free(include);
            return;
        }
    }
    wchar_t *dest_full = vf_full_path(dest);
    if (!dest_full) {
        free(include);
        return;
    }
    vf_last_error_msg[0] = 0;
    VfExtractPlan plan;
    int ok = vf_make_extract_plan_filtered(&G.ar, dest_full, 0, include, &plan);
    if (!ok && strstr(vf_last_error_msg, "覆盖已有文件")) {
        if (MessageBoxW(G.hwnd, L"目标文件夹里已有同名文件，是否覆盖？", L"Vefurl", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES) {
            vf_last_error_msg[0] = 0;
            ok = vf_make_extract_plan_filtered(&G.ar, dest_full, 1, include, &plan);
        }
    }
    free(include);
    if (!ok) {
        gui_show_error();
        free(dest_full);
        return;
    }
    if (!vf_mkdirs(dest_full)) {
        vf_err("错误: 无法创建解压目标文件夹\n");
        gui_show_error();
        vf_plan_free(&plan);
        free(dest_full);
        return;
    }
    gui_set_status(L"正在解压…");
    G.dirty = 1;
    int failed = gui_execute_plan_threaded(&plan);
    int nfiles = 0, ndirs = 0;
    for (size_t i = 0; i < plan.count; i++) {
        if (plan.items[i].is_dir) ndirs++; else nfiles++;
    }
    vf_plan_free(&plan);
    if (failed == 2) {
        gui_set_status(L"已取消解压（部分文件可能已写入）");
    } else if (failed) {
        gui_show_error();
        gui_set_status(L"解压中止，部分文件可能已写入");
        MessageBoxW(G.hwnd, L"解压过程中发生错误，已中止。详细信息请查看上一条错误提示。", L"Vefurl", MB_OK | MB_ICONERROR);
    } else {
        gui_set_status(L"已解压 %d 个文件、%d 个文件夹到 %ls", nfiles, ndirs, dest_full);
        gui_show_success_toast(L"解压成功", 1);
    }
    free(dest_full);
}

static void gui_quick_extract(int selected_only, int archive_subfolder)
{
    if (!G.has_archive || !G.archive_path[0]) return;
    wchar_t full[4096];
    wcsncpy(full, G.archive_path, 4095);
    full[4095] = 0;
    wchar_t *slash = wcsrchr(full, L'\\');
    if (!slash) return;
    wchar_t name[1024];
    wcsncpy(name, slash + 1, 1023);
    name[1023] = 0;
    *slash = 0;
    wchar_t dest[2048];
    if (archive_subfolder) {
        wchar_t *dot = wcsrchr(name, L'.');
        if (dot && dot > name) *dot = 0;
        _snwprintf(dest, 2048, L"%ls\\%ls", full, name);
        dest[2047] = 0;
    } else {
        wcsncpy(dest, full, 2047);
        dest[2047] = 0;
    }
    wcsncpy(G.extract_dest_override, dest, 2047);
    G.extract_dest_override[2047] = 0;
    G.quick_extract_flag = (archive_subfolder == 0) ? 1 : 0;
    gui_do_extract(selected_only);
    G.quick_extract_flag = 0;
    G.extract_dest_override[0] = 0;
}

static int gui_zip_read_comment(const wchar_t *path, wchar_t *out, size_t cap)
{
    if (!out || cap == 0) return 0;
    out[0] = 0;
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    LARGE_INTEGER sz;
    if (!GetFileSizeEx(h, &sz) || sz.QuadPart < 22) { CloseHandle(h); return 0; }
    DWORD tail = (DWORD)(sz.QuadPart > 65557 ? 65557 : sz.QuadPart);
    LARGE_INTEGER pos;
    pos.QuadPart = sz.QuadPart - tail;
    SetFilePointerEx(h, pos, NULL, FILE_BEGIN);
    unsigned char *buf = (unsigned char *)malloc(tail);
    if (!buf) { CloseHandle(h); return 0; }
    DWORD got = 0;
    BOOL rd = ReadFile(h, buf, tail, &got, NULL);
    CloseHandle(h);
    if (!rd || got < 22) { free(buf); return 0; }
    int found = -1;
    for (int i = (int)got - 22; i >= 0; i--) {
        if (buf[i] == 'P' && buf[i + 1] == 'K' && buf[i + 2] == 5 && buf[i + 3] == 6) {
            unsigned cl = buf[i + 20] | ((unsigned)buf[i + 21] << 8);
            if (i + 22 + (int)cl == (int)got) { found = i; break; }
        }
    }
    if (found < 0) { free(buf); return 0; }
    unsigned clen = buf[found + 20] | ((unsigned)buf[found + 21] << 8);
    if (clen == 0) { free(buf); return 1; }
    char *tmp = (char *)malloc(clen + 1);
    if (!tmp) { free(buf); return 0; }
    memcpy(tmp, buf + found + 22, clen);
    tmp[clen] = 0;
    free(buf);
    wchar_t *w = vf_utf8_to_wide(tmp);
    if (!w) {
        int n = MultiByteToWideChar(CP_ACP, 0, tmp, (int)clen, NULL, 0);
        if (n > 0) {
            w = (wchar_t *)malloc(((size_t)n + 1) * sizeof(wchar_t));
            if (w) {
                MultiByteToWideChar(CP_ACP, 0, tmp, (int)clen, w, n);
                w[n] = 0;
            }
        }
    }
    free(tmp);
    if (!w) return 0;
    wcsncpy(out, w, cap - 1);
    out[cap - 1] = 0;
    free(w);
    return 1;
}

static int gui_zip_write_comment(const wchar_t *path, const wchar_t *comment)
{
    int blen = WideCharToMultiByte(CP_UTF8, 0, comment, (int)wcslen(comment), NULL, 0, NULL, NULL);
    if (blen < 0) return 0;
    if (blen > 65535) {
        vf_err("错误: ZIP 注释超过 65535 字节\n");
        return 0;
    }
    HANDLE h = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ,
                           NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        vf_err("错误: 无法打开归档写入注释（系统错误 %lu）\n", GetLastError());
        return 0;
    }
    LARGE_INTEGER sz;
    if (!GetFileSizeEx(h, &sz) || sz.QuadPart < 22) { CloseHandle(h); return 0; }
    DWORD tail = (DWORD)(sz.QuadPart > 65557 ? 65557 : sz.QuadPart);
    LARGE_INTEGER pos;
    pos.QuadPart = sz.QuadPart - tail;
    SetFilePointerEx(h, pos, NULL, FILE_BEGIN);
    unsigned char *buf = (unsigned char *)malloc(tail);
    if (!buf) { CloseHandle(h); return 0; }
    DWORD got = 0;
    BOOL rd = ReadFile(h, buf, tail, &got, NULL);
    if (!rd || got < 22) { free(buf); CloseHandle(h); return 0; }
    int found = -1;
    for (int i = (int)got - 22; i >= 0; i--) {
        if (buf[i] == 'P' && buf[i + 1] == 'K' && buf[i + 2] == 5 && buf[i + 3] == 6) {
            unsigned cl = buf[i + 20] | ((unsigned)buf[i + 21] << 8);
            if (i + 22 + (int)cl == (int)got) { found = i; break; }
        }
    }
    if (found < 0) {
        free(buf);
        CloseHandle(h);
        vf_err("错误: 未找到 ZIP 结束记录\n");
        return 0;
    }
    LARGE_INTEGER epos;
    epos.QuadPart = sz.QuadPart - tail + found;
    unsigned char *tail2 = (unsigned char *)malloc((size_t)22 + (size_t)blen);
    if (!tail2) { free(buf); CloseHandle(h); return 0; }
    memcpy(tail2, buf + found, 20);
    tail2[20] = (unsigned char)(blen & 255);
    tail2[21] = (unsigned char)((blen >> 8) & 255);
    if (blen > 0)
        WideCharToMultiByte(CP_UTF8, 0, comment, (int)wcslen(comment),
                            (char *)tail2 + 22, blen, NULL, NULL);
    SetFilePointerEx(h, epos, NULL, FILE_BEGIN);
    DWORD wr = 0;
    BOOL ok = WriteFile(h, tail2, (DWORD)(22 + blen), &wr, NULL) && wr == (DWORD)(22 + blen);
    if (ok) ok = SetEndOfFile(h);
    if (!ok) vf_err("错误: 写入 ZIP 注释失败（系统错误 %lu）\n", GetLastError());
    free(buf);
    free(tail2);
    CloseHandle(h);
    return ok ? 1 : 0;
}

static void gui_zip_comment_edit(void)
{
    if (!G.has_archive) return;
    if (G.external) {
        MessageBoxW(G.hwnd, L"仅 ZIP 归档支持编辑注释。", L"Vefurl", MB_OK | MB_ICONINFORMATION);
        return;
    }
    wchar_t *current = (wchar_t *)calloc(65536, sizeof(wchar_t));
    wchar_t *edited = (wchar_t *)calloc(65536, sizeof(wchar_t));
    if (!current || !edited) {
        free(current);
        free(edited);
        return;
    }
    gui_zip_read_comment(G.archive_path, current, 65536);
    wcsncpy(edited, current, 65535);
    edited[65535] = 0;
    if (!gui_prompt_multiline_text(L"ZIP 注释 · Vefurl", current, edited, 65536)) {
        free(current);
        free(edited);
        return;
    }
    if (wcscmp(edited, current) == 0) {
        gui_set_status(L"ZIP 注释未修改");
        free(current);
        free(edited);
        return;
    }
    int blen = WideCharToMultiByte(CP_UTF8, 0, edited, (int)wcslen(edited), NULL, 0, NULL, NULL);
    if (blen > 65535) {
        vf_err("错误: ZIP 注释超过 65535 字节\n");
        gui_show_error();
        free(current);
        free(edited);
        return;
    }
    wchar_t path[4096];
    wcsncpy(path, G.archive_path, 4095);
    path[4095] = 0;
    gui_cleanup_archive_state();
    vf_last_error_msg[0] = 0;
    int ok = gui_zip_write_comment(path, edited);
    gui_load_archive_path(path);
    if (ok) gui_set_status(L"已更新 ZIP 归档注释");
    else {
        gui_show_error();
        gui_set_status(L"ZIP 注释写入失败");
    }
    free(current);
    free(edited);
}

/* -------- drag selected rows out to Explorer / Desktop (CF_HDROP) -------- */

typedef struct {
    IEnumFORMATETC iface;
    LONG ref;
    UINT pos;
    FORMATETC fmts[2];
    UINT count;
} VfEnumFmt;

static HRESULT STDMETHODCALLTYPE VfEnumFmt_QueryInterface(IEnumFORMATETC *self, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IEnumFORMATETC)) {
        *ppv = self;
        VfEnumFmt *e = (VfEnumFmt *)self;
        InterlockedIncrement(&e->ref);
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE VfEnumFmt_AddRef(IEnumFORMATETC *self)
{
    VfEnumFmt *e = (VfEnumFmt *)self;
    return (ULONG)InterlockedIncrement(&e->ref);
}

static ULONG STDMETHODCALLTYPE VfEnumFmt_Release(IEnumFORMATETC *self)
{
    VfEnumFmt *e = (VfEnumFmt *)self;
    ULONG r = (ULONG)InterlockedDecrement(&e->ref);
    if (r == 0) free(e);
    return r;
}

static HRESULT STDMETHODCALLTYPE VfEnumFmt_Next(IEnumFORMATETC *self, ULONG celt,
                                                FORMATETC *rgelt, ULONG *pceltFetched)
{
    VfEnumFmt *e = (VfEnumFmt *)self;
    ULONG n = 0;
    if (!rgelt) return E_POINTER;
    while (n < celt && e->pos < e->count) {
        rgelt[n] = e->fmts[e->pos];
        e->pos++;
        n++;
    }
    if (pceltFetched) *pceltFetched = n;
    return n == celt ? S_OK : S_FALSE;
}

static HRESULT STDMETHODCALLTYPE VfEnumFmt_Skip(IEnumFORMATETC *self, ULONG celt)
{
    VfEnumFmt *e = (VfEnumFmt *)self;
    UINT rem = e->count - e->pos;
    if (celt > rem) { e->pos = e->count; return S_FALSE; }
    e->pos += celt;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE VfEnumFmt_Reset(IEnumFORMATETC *self)
{
    ((VfEnumFmt *)self)->pos = 0;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE VfEnumFmt_Clone(IEnumFORMATETC *self, IEnumFORMATETC **ppenum)
{
    if (!ppenum) return E_POINTER;
    VfEnumFmt *src = (VfEnumFmt *)self;
    VfEnumFmt *dst = (VfEnumFmt *)calloc(1, sizeof(VfEnumFmt));
    if (!dst) return E_OUTOFMEMORY;
    *dst = *src;
    dst->ref = 1;
    *ppenum = &dst->iface;
    return S_OK;
}

static IEnumFORMATETCVtbl VfEnumFmtVtbl = {
    VfEnumFmt_QueryInterface, VfEnumFmt_AddRef, VfEnumFmt_Release,
    VfEnumFmt_Next, VfEnumFmt_Skip, VfEnumFmt_Reset, VfEnumFmt_Clone
};

typedef struct {
    IDataObject iface;
    LONG ref;
    HGLOBAL hDrop;
    UINT cfEffect;
    int lazy;
    int prepared_count;
} VfDataObject;

static int gui_prepare_drag_paths(wchar_t ***out_paths, int *out_count);
static HGLOBAL gui_build_hdrop(wchar_t **paths, int count);

static HRESULT STDMETHODCALLTYPE VfDO_QueryInterface(IDataObject *self, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IDataObject)) {
        *ppv = self;
        VfDataObject *d = (VfDataObject *)self;
        InterlockedIncrement(&d->ref);
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE VfDO_AddRef(IDataObject *self)
{
    return (ULONG)InterlockedIncrement(&((VfDataObject *)self)->ref);
}

static ULONG STDMETHODCALLTYPE VfDO_Release(IDataObject *self)
{
    VfDataObject *d = (VfDataObject *)self;
    ULONG r = (ULONG)InterlockedDecrement(&d->ref);
    if (r == 0) {
        if (d->hDrop) GlobalFree(d->hDrop);
        free(d);
    }
    return r;
}

static int VfDO_IsFormat(VfDataObject *d, const FORMATETC *pfe)
{
    if (!pfe || pfe->lindex != -1 || pfe->ptd != NULL) return 0;
    if ((pfe->tymed & TYMED_HGLOBAL) == 0) return 0;
    return pfe->cfFormat == CF_HDROP || (d->cfEffect && pfe->cfFormat == (CLIPFORMAT)d->cfEffect);
}

static HRESULT STDMETHODCALLTYPE VfDO_GetData(IDataObject *self, FORMATETC *pfe, STGMEDIUM *pmed)
{
    VfDataObject *d = (VfDataObject *)self;
    if (!pfe || !pmed) return E_POINTER;
    if (!VfDO_IsFormat(d, pfe)) return DV_E_FORMATETC;
    HGLOBAL src = NULL;
    SIZE_T size = 0;
    if (pfe->cfFormat == CF_HDROP) {
        if (!d->hDrop && d->lazy) {
            gui_drag_log(L"GetData CF_HDROP lazy extraction\n");
            wchar_t **paths = NULL;
            int count = 0;
            if (!gui_prepare_drag_paths(&paths, &count)) return E_FAIL;
            HGLOBAL built = gui_build_hdrop(paths, count);
            for (int i = 0; i < count; i++) free(paths[i]);
            free(paths);
            if (!built) return E_OUTOFMEMORY;
            d->hDrop = built;
            d->prepared_count = count;
        }
        if (!d->hDrop) return DV_E_FORMATETC;
        src = d->hDrop;
        size = GlobalSize(src);
    } else {
        size = sizeof(DWORD);
    }
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, size);
    if (!h) return E_OUTOFMEMORY;
    void *dstp = GlobalLock(h);
    if (!dstp) { GlobalFree(h); return E_OUTOFMEMORY; }
    if (pfe->cfFormat == CF_HDROP) {
        void *srcp = GlobalLock(src);
        if (!srcp) { GlobalUnlock(h); GlobalFree(h); return E_OUTOFMEMORY; }
        memcpy(dstp, srcp, size);
        GlobalUnlock(src);
    } else {
        *(DWORD *)dstp = DROPEFFECT_COPY;
    }
    GlobalUnlock(h);
    pmed->tymed = TYMED_HGLOBAL;
    pmed->hGlobal = h;
    pmed->pUnkForRelease = NULL;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE VfDO_GetDataHere(IDataObject *self, FORMATETC *pfe, STGMEDIUM *pmed)
{
    (void)self; (void)pfe; (void)pmed;
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE VfDO_QueryGetData(IDataObject *self, FORMATETC *pfe)
{
    return VfDO_IsFormat((VfDataObject *)self, pfe) ? S_OK : DV_E_FORMATETC;
}

static HRESULT STDMETHODCALLTYPE VfDO_GetCanonicalFormatEtc(IDataObject *self, FORMATETC *in, FORMATETC *out)
{
    (void)self; (void)in; (void)out;
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE VfDO_SetData(IDataObject *self, FORMATETC *pfe, STGMEDIUM *pmed, WINBOOL release)
{
    (void)self; (void)pfe; (void)pmed; (void)release;
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE VfDO_EnumFormatEtc(IDataObject *self, DWORD dir, IEnumFORMATETC **ppenum)
{
    if (!ppenum) return E_POINTER;
    *ppenum = NULL;
    if (dir != DATADIR_GET) return E_NOTIMPL;
    VfDataObject *d = (VfDataObject *)self;
    VfEnumFmt *e = (VfEnumFmt *)calloc(1, sizeof(VfEnumFmt));
    if (!e) return E_OUTOFMEMORY;
    e->iface.lpVtbl = &VfEnumFmtVtbl;
    e->ref = 1;
    e->fmts[0].cfFormat = CF_HDROP;
    e->fmts[0].ptd = NULL;
    e->fmts[0].dwAspect = DVASPECT_CONTENT;
    e->fmts[0].lindex = -1;
    e->fmts[0].tymed = TYMED_HGLOBAL;
    e->count = 1;
    if (d->cfEffect) {
        e->fmts[1].cfFormat = (CLIPFORMAT)d->cfEffect;
        e->fmts[1].ptd = NULL;
        e->fmts[1].dwAspect = DVASPECT_CONTENT;
        e->fmts[1].lindex = -1;
        e->fmts[1].tymed = TYMED_HGLOBAL;
        e->count = 2;
    }
    *ppenum = &e->iface;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE VfDO_DAdvise(IDataObject *self, FORMATETC *pfe, DWORD advf,
                                              IAdviseSink *sink, DWORD *conn)
{
    (void)self; (void)pfe; (void)advf; (void)sink; (void)conn;
    return OLE_E_ADVISENOTSUPPORTED;
}

static HRESULT STDMETHODCALLTYPE VfDO_DUnadvise(IDataObject *self, DWORD conn)
{
    (void)self; (void)conn;
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE VfDO_EnumDAdvise(IDataObject *self, IEnumSTATDATA **ppenum)
{
    (void)self; (void)ppenum;
    return E_NOTIMPL;
}

static IDataObjectVtbl VfDataObjectVtbl = {
    VfDO_QueryInterface, VfDO_AddRef, VfDO_Release, VfDO_GetData, VfDO_GetDataHere,
    VfDO_QueryGetData, VfDO_GetCanonicalFormatEtc, VfDO_SetData, VfDO_EnumFormatEtc,
    VfDO_DAdvise, VfDO_DUnadvise, VfDO_EnumDAdvise
};

typedef struct {
    IDropSource iface;
    LONG ref;
} VfDropSource;

static HRESULT STDMETHODCALLTYPE VfDS_QueryInterface(IDropSource *self, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IDropSource)) {
        *ppv = self;
        InterlockedIncrement(&((VfDropSource *)self)->ref);
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE VfDS_AddRef(IDropSource *self)
{
    return (ULONG)InterlockedIncrement(&((VfDropSource *)self)->ref);
}

static ULONG STDMETHODCALLTYPE VfDS_Release(IDropSource *self)
{
    VfDropSource *s = (VfDropSource *)self;
    ULONG r = (ULONG)InterlockedDecrement(&s->ref);
    if (r == 0) free(s);
    return r;
}

static HRESULT STDMETHODCALLTYPE VfDS_QueryContinueDrag(IDropSource *self, WINBOOL esc, DWORD keys)
{
    (void)self;
    if (esc) return DRAGDROP_S_CANCEL;
    if (!(keys & (MK_LBUTTON | MK_RBUTTON))) return DRAGDROP_S_DROP;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE VfDS_GiveFeedback(IDropSource *self, DWORD effect)
{
    (void)self; (void)effect;
    return DRAGDROP_S_USEDEFAULTCURSORS;
}

static IDropSourceVtbl VfDropSourceVtbl = {
    VfDS_QueryInterface, VfDS_AddRef, VfDS_Release, VfDS_QueryContinueDrag, VfDS_GiveFeedback
};

static HGLOBAL gui_build_hdrop(wchar_t **paths, int count)
{
    size_t chars = 1;
    for (int i = 0; i < count; i++) chars += wcslen(paths[i]) + 1;
    SIZE_T bytes = sizeof(DROPFILES) + chars * sizeof(wchar_t);
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, bytes);
    if (!h) return NULL;
    DROPFILES *df = (DROPFILES *)GlobalLock(h);
    if (!df) { GlobalFree(h); return NULL; }
    df->pFiles = (DWORD)sizeof(DROPFILES);
    df->fWide = TRUE;
    wchar_t *p = (wchar_t *)((BYTE *)df + sizeof(DROPFILES));
    for (int i = 0; i < count; i++) {
        size_t l = wcslen(paths[i]);
        memcpy(p, paths[i], (l + 1) * sizeof(wchar_t));
        p += l + 1;
    }
    *p = 0;
    GlobalUnlock(h);
    return h;
}

static void gui_start_lazy_file_drag(void)
{
    if (gui_selected_count() == 0) return;
    gui_drag_log(L"start_lazy_drag selected=%d\n", gui_selected_count());
    VfDataObject *d = (VfDataObject *)calloc(1, sizeof(VfDataObject));
    VfDropSource *s = (VfDropSource *)calloc(1, sizeof(VfDropSource));
    if (!d || !s) {
        free(d); free(s);
        vf_err("错误: 无法创建拖放对象\n");
        gui_show_error();
        return;
    }
    d->iface.lpVtbl = &VfDataObjectVtbl;
    d->ref = 1;
    d->lazy = 1;
    d->cfEffect = RegisterClipboardFormatW(L"Preferred DropEffect");
    s->iface.lpVtbl = &VfDropSourceVtbl;
    s->ref = 1;
    DWORD effect = DROPEFFECT_COPY;
    HRESULT hr = DoDragDrop(&d->iface, &s->iface, DROPEFFECT_COPY, &effect);
    int count = d->prepared_count;
    gui_drag_log(L"DoDragDrop hr=0x%08lX effect=%lu count=%d\n",
                 (unsigned long)hr, (unsigned long)effect, count);
    s->iface.lpVtbl->Release(&s->iface);
    d->iface.lpVtbl->Release(&d->iface);
    if (hr == DRAGDROP_S_DROP && effect != DROPEFFECT_NONE) {
        wchar_t toast[64];
        if (count > 0) _snwprintf(toast, 64, L"已拖出 %d 个项目", count);
        else wcscpy(toast, L"已拖出项目");
        toast[63] = 0;
        if (count > 0) gui_set_status(L"已拖出 %d 个项目", count);
        else gui_set_status(L"已拖出项目");
        gui_show_success_toast(toast, 0);
    } else {
        gui_set_status(L"已取消拖出");
    }
}

static int gui_prepare_drag_paths(wchar_t ***out_paths, int *out_count)
{
    *out_paths = NULL;
    *out_count = 0;
    if (!G.has_archive || gui_selected_count() == 0) return 0;
    wchar_t tempdir[2048];
    GetTempPathW(2048, tempdir);
    size_t tl = wcslen(tempdir);
    if (tl > 0 && tempdir[tl - 1] != L'\\' && tl + 1 < 2048) {
        tempdir[tl] = L'\\';
        tempdir[tl + 1] = 0;
    }
    static unsigned long drag_seq = 0;
    drag_seq++;
    wchar_t temp_root[4096];
    _snwprintf(temp_root, 4096, L"%lsVefurlDrag\\%lu_%lu", tempdir,
               (unsigned long)GetCurrentProcessId(), drag_seq);
    temp_root[4095] = 0;
    if (!vf_mkdirs(temp_root)) {
        vf_err("错误: 无法创建拖出临时目录\n");
        gui_show_error();
        return 0;
    }
    int ok = 0;
    gui_drag_quiet = 1;
    if (G.external || gui_has_encrypted_entries()) {
        int encrypted = gui_has_encrypted_entries();
        if (encrypted && !gui_get_password()) { gui_drag_quiet = 0; return 0; }
        if (!gui_external_paths_safe()) {
            gui_drag_quiet = 0;
            gui_show_error();
            return 0;
        }
        if (G.tar_backend) {
            int r = gui_tar_extract_to(temp_root, 1);
            if (r == 1) ok = 1;
            else if (r == 2) gui_set_status(L"已取消拖出");
            else { gui_show_error(); gui_set_status(L"拖出解压失败"); }
        } else {
            int r = gui_external_extract_to(temp_root, 1, encrypted ? G.password : NULL);
            if (r == 1) ok = 1;
            else if (r == 2) gui_set_status(L"已取消拖出");
            else { gui_show_error(); gui_set_status(L"拖出解压失败"); }
        }
    } else {
        unsigned char *include = (unsigned char *)calloc((size_t)(G.archive_count > 0 ? G.archive_count : 1), 1);
        if (include && gui_mark_selection_include(include) > 0) {
            VfExtractPlan plan;
            vf_last_error_msg[0] = 0;
            if (vf_make_extract_plan_filtered(&G.ar, temp_root, 1, include, &plan)) {
                int failed = gui_execute_plan_threaded(&plan);
                vf_plan_free(&plan);
                if (failed == 0) ok = 1;
                else if (failed == 2) gui_set_status(L"已取消拖出");
                else { gui_show_error(); gui_set_status(L"拖出解压失败"); }
            } else {
                gui_show_error();
            }
        }
        free(include);
    }
    gui_drag_quiet = 0;
    if (!ok) return 0;
    wchar_t **paths = NULL;
    int count = 0, cap = 0;
    for (int r = 0; r < G.row_count; r++) {
        if (!G.selected || !G.selected[r]) continue;
        VfGuiRow *row = &G.rows[r];
        wchar_t rel[4096];
        _snwprintf(rel, 4096, L"%ls%ls", G.prefix, row->name);
        rel[4095] = 0;
        for (wchar_t *p = rel; *p; p++) if (*p == L'/') *p = L'\\';
        wchar_t full[8192];
        _snwprintf(full, 8192, L"%ls\\%ls", temp_root, rel);
        full[8191] = 0;
        if (GetFileAttributesW(full) == INVALID_FILE_ATTRIBUTES) continue;
        if (count == cap) {
            int nc = cap ? cap * 2 : 8;
            wchar_t **np = (wchar_t **)realloc(paths, (size_t)nc * sizeof(wchar_t *));
            if (!np) break;
            paths = np;
            cap = nc;
        }
        wchar_t *dup = vf_dup_w(full);
        if (!dup) break;
        paths[count++] = dup;
    }
    if (count <= 0) {
        gui_set_status(L"没有可拖出的选中条目");
        for (int i = 0; i < count; i++) free(paths[i]);
        free(paths);
        return 0;
    }
    *out_paths = paths;
    *out_count = count;
    return 1;
}

static void gui_begin_drag_out(void)
{
    if (!G.has_archive || gui_selected_count() == 0) return;
    gui_drag_log(L"begin_drag_out\n");
    gui_start_lazy_file_drag();
}

/* -------- preview -------- */

static void gui_preview_row(int row)
{
    if (row < 0 || row >= G.row_count) return;
    VfGuiRow *r = &G.rows[row];
    if (r->is_dir) {
        wchar_t np[4096];
        _snwprintf(np, 4096, L"%ls%ls/", G.prefix, r->name);
        np[4095] = 0;
        gui_navigate(np);
        return;
    }
    if (G.external || gui_has_encrypted_entries()) {
        if (G.tar_backend) {
            if (r->entry_index < 0 || r->entry_index >= G.entry_count) return;
            const wchar_t *ep = G.entries[r->entry_index].path;
            wchar_t *safe_ep = NULL;
            if (!vf_sanitize_entry(ep, 0, &safe_ep)) {
                MessageBoxW(G.hwnd, L"该条目的路径不适合直接预览。", L"Vefurl", MB_OK | MB_ICONWARNING);
                return;
            }
            wchar_t tempdir[2048];
            GetTempPathW(2048, tempdir);
            wchar_t preview_dir[4096];
            _snwprintf(preview_dir, 4096, L"%lsVefurlPreview\\%lu\\tar_%d", tempdir,
                       (unsigned long)GetCurrentProcessId(), (int)r->entry_index);
            preview_dir[4095] = 0;
            if (!vf_mkdirs(preview_dir)) {
                free(safe_ep);
                MessageBoxW(G.hwnd, L"无法创建预览临时目录。", L"Vefurl", MB_OK | MB_ICONERROR);
                return;
            }
            wchar_t args[32768];
            wcscpy(args, L"-xf");
            if (!gui_7z_append_arg(args, 32768, G.archive_path) ||
                !gui_7z_append_arg(args, 32768, L"-C") ||
                !gui_7z_append_arg(args, 32768, preview_dir) ||
                !gui_7z_append_arg(args, 32768, L"--") ||
                !gui_7z_append_arg(args, 32768, safe_ep)) {
                free(safe_ep);
                return;
            }
            char *out = NULL;
            DWORD ec = 0;
            int ran = gui_run_tar_args(args, &out, &ec);
            free(out);
            if (!ran || ec != 0) {
                free(safe_ep);
                MessageBoxW(G.hwnd, L"无法用 Windows bsdtar 解压该条目进行预览。", L"Vefurl", MB_OK | MB_ICONERROR);
                return;
            }
            wchar_t target[8192];
            _snwprintf(target, 8192, L"%ls\\%ls", preview_dir, safe_ep);
            target[8191] = 0;
            for (wchar_t *p = target; *p; p++) if (*p == L'/') *p = L'\\';
            free(safe_ep);
            if (GetFileAttributesW(target) == INVALID_FILE_ATTRIBUTES) {
                MessageBoxW(G.hwnd, L"预览文件没有生成。", L"Vefurl", MB_OK | MB_ICONERROR);
                return;
            }
            if (gui_try_text_preview(target, r->name)) return;
            if (gui_try_image_preview(target, r->name)) return;
            HINSTANCE res = ShellExecuteW(G.hwnd, L"open", target, NULL, NULL, SW_SHOWNORMAL);
            if ((INT_PTR)res <= 32)
                MessageBoxW(G.hwnd, L"没有找到可打开该文件的程序。", L"Vefurl", MB_OK | MB_ICONINFORMATION);
            else
                gui_set_status(L"已用系统默认程序打开预览：%ls", r->name);
            return;
        }
        int encrypted = gui_has_encrypted_entries();
        if (encrypted && !gui_get_password()) return;
        if (r->entry_index < 0 || r->entry_index >= G.entry_count) return;
        const wchar_t *ep = G.entries[r->entry_index].path;
        const wchar_t *base = wcsrchr(ep, L'/');
        base = base ? base + 1 : ep;
        wchar_t *rel = NULL;
        if (!vf_sanitize_entry(base, 0, &rel)) {
            MessageBoxW(G.hwnd, L"该条目的名称不适合直接预览。", L"Vefurl", MB_OK | MB_ICONWARNING);
            return;
        }
        wchar_t tempdir[2048];
        GetTempPathW(2048, tempdir);
        wchar_t preview_dir[4096];
        _snwprintf(preview_dir, 4096, L"%lsVefurlPreview\\%lu\\ext_%d", tempdir, (unsigned long)GetCurrentProcessId(), (int)r->entry_index);
        preview_dir[4095] = 0;
        if (!vf_mkdirs(preview_dir)) {
            free(rel);
            MessageBoxW(G.hwnd, L"无法创建预览临时目录。", L"Vefurl", MB_OK | MB_ICONERROR);
            return;
        }
        wchar_t args[32768];
        wcscpy(args, L"e -y -sccUTF-8");
        if (encrypted) {
            wchar_t pwopt[320];
            _snwprintf(pwopt, 320, L"-p%ls", G.password);
            pwopt[319] = 0;
            if (!gui_7z_append_arg(args, 32768, pwopt)) {
                free(rel);
                return;
            }
        }
        wchar_t opt[4096];
        _snwprintf(opt, 4096, L"-o%ls", preview_dir);
        opt[4095] = 0;
        if (!gui_7z_append_arg(args, 32768, opt) || !gui_7z_append_arg(args, 32768, G.archive_path) ||
            !gui_7z_append_arg(args, 32768, ep)) {
            free(rel);
            return;
        }
        char *out = NULL;
        DWORD ec = 0;
        int ran = gui_run_7za_args(args, &out, &ec);
        free(out);
        if (!ran || ec != 0) {
            if (encrypted) { G.password_cached = 0; G.password[0] = 0; }
            free(rel);
            MessageBoxW(G.hwnd, L"无法用 7-Zip 后端解压该条目进行预览。", L"Vefurl", MB_OK | MB_ICONERROR);
            return;
        }
        wchar_t target[8192];
        _snwprintf(target, 8192, L"%ls\\%ls", preview_dir, rel);
        target[8191] = 0;
        free(rel);
        if (GetFileAttributesW(target) == INVALID_FILE_ATTRIBUTES) {
            MessageBoxW(G.hwnd, L"预览文件没有生成。", L"Vefurl", MB_OK | MB_ICONERROR);
            return;
        }
        if (gui_try_text_preview(target, r->name)) return;
        if (gui_try_image_preview(target, r->name)) return;
        HINSTANCE res = ShellExecuteW(G.hwnd, L"open", target, NULL, NULL, SW_SHOWNORMAL);
        if ((INT_PTR)res <= 32)
            MessageBoxW(G.hwnd, L"没有找到可打开该文件的程序。", L"Vefurl", MB_OK | MB_ICONINFORMATION);
        else
            gui_set_status(L"已用系统默认程序打开预览：%ls", r->name);
        return;
    }
    if (r->entry_index < 0) return;
    VfGuiEntry *e = &G.entries[r->entry_index];
    wchar_t *rel = NULL;
    if (!vf_sanitize_entry(e->path, 0, &rel)) {
        MessageBoxW(G.hwnd, L"该条目的路径不适合直接打开预览。", L"Vefurl", MB_OK | MB_ICONWARNING);
        return;
    }
    wchar_t tempdir[2048];
    GetTempPathW(2048, tempdir);
    wchar_t base[4096];
    _snwprintf(base, 4096, L"%lsVefurlPreview\\%lu\\%d\\%ls", tempdir, (unsigned long)GetCurrentProcessId(), (int)e->index, rel);
    base[4095] = 0;
    free(rel);
    if (!vf_ensure_parent_dirs(base)) {
        MessageBoxW(G.hwnd, L"无法创建预览临时目录。", L"Vefurl", MB_OK | MB_ICONERROR);
        return;
    }
    HANDLE h = CreateFileW(base, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        MessageBoxW(G.hwnd, L"无法写入预览临时文件。", L"Vefurl", MB_OK | MB_ICONERROR);
        return;
    }
    VfExtractSink sink;
    sink.h = h;
    sink.written = 0;
    mz_bool ok = mz_zip_reader_extract_to_callback(&G.ar.zip, e->index, vf_extract_write_cb, &sink, 0);
    CloseHandle(h);
    if (!ok) {
        DeleteFileW(base);
        MessageBoxW(G.hwnd, L"无法解压该条目进行预览（可能已损坏或不受支持）。", L"Vefurl", MB_OK | MB_ICONERROR);
        return;
    }
    if (gui_try_text_preview(base, r->name)) return;
    if (gui_try_image_preview(base, r->name)) return;
    HINSTANCE res = ShellExecuteW(G.hwnd, L"open", base, NULL, NULL, SW_SHOWNORMAL);
    if ((INT_PTR)res <= 32)
        MessageBoxW(G.hwnd, L"没有找到可打开该文件的程序。", L"Vefurl", MB_OK | MB_ICONINFORMATION);
    else
        gui_set_status(L"已用系统默认程序打开预览：%ls", r->name);
}

/* -------- dialogs -------- */

static void gui_dlg_open_archive(void)
{
    wchar_t buf[4096];
    buf[0] = 0;
    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = G.hwnd;
    ofn.lpstrFilter = L"归档文件 (*.zip;*.7z;*.tar;*.gz;*.bz2;*.xz;*.zst;*.cab)\0*.zip;*.7z;*.tar;*.gz;*.tgz;*.bz2;*.tbz2;*.xz;*.txz;*.zst;*.cab\0ZIP 归档 (*.zip)\0*.zip\0所有文件 (*.*)\0*.*\0";
    ofn.lpstrFile = buf;
    ofn.nMaxFile = 4096;
    ofn.lpstrTitle = L"打开归档";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;
    if (GetOpenFileNameW(&ofn))
        gui_load_archive_path(buf);
}

static void gui_dlg_new_archive(void)
{
    wchar_t buf[4096];
    wcscpy(buf, L"新建压缩包.zip");
    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = G.hwnd;
    ofn.lpstrFilter = L"ZIP 归档 (*.zip)\0*.zip\0";
    ofn.lpstrFile = buf;
    ofn.nMaxFile = 4096;
    ofn.lpstrTitle = L"新建压缩包";
    ofn.lpstrDefExt = L"zip";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;
    if (!GetSaveFileNameW(&ofn)) return;
    wchar_t *full = vf_full_path(buf);
    if (!full) return;
    vf_last_error_msg[0] = 0;
    if (!gui_write_new_archive(full, NULL, gui_zip_comp_level)) {
        gui_show_error();
        free(full);
        return;
    }
    gui_load_archive_path(full);
    gui_set_status(L"已创建空归档，可添加文件或拖入文件/文件夹");
    free(full);
}

static void gui_dlg_add_files(void)
{
    if (!G.has_archive) return;
    wchar_t *buf = (wchar_t *)calloc(65536, sizeof(wchar_t));
    if (!buf) return;
    buf[0] = 0;
    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = G.hwnd;
    ofn.lpstrFilter = L"所有文件 (*.*)\0*.*\0";
    ofn.lpstrFile = buf;
    ofn.nMaxFile = 65536;
    ofn.lpstrTitle = L"添加文件到归档";
    ofn.Flags = OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetOpenFileNameW(&ofn)) {
        wchar_t **paths = (wchar_t **)calloc(4096, sizeof(wchar_t *));
        int n = 0;
        if (paths) {
            wchar_t *p = buf;
            wchar_t *first = p;
            while (*p) p++;
            p++;
            if (*p == 0) {
                paths[n++] = first;
            } else {
                while (*p && n < 4096) {
                    size_t dl = wcslen(first), fl = wcslen(p);
                    wchar_t *full = (wchar_t *)malloc((dl + fl + 2) * sizeof(wchar_t));
                    if (!full) break;
                    wcscpy(full, first);
                    if (dl > 0 && full[dl - 1] != L'\\') wcscat(full, L"\\");
                    wcscat(full, p);
                    paths[n++] = full;
                    p += fl + 1;
                }
                gui_add_inputs(paths, n);
                for (int i = 0; i < n; i++) free(paths[i]);
                free(paths);
                free(buf);
                return;
            }
            gui_add_inputs(paths, n);
            free(paths);
        }
    }
    free(buf);
}

static void gui_dlg_add_folder(void)
{
    if (!G.has_archive) return;
    wchar_t folder[2048];
    folder[0] = 0;
    if (gui_pick_folder(L"选择要添加到归档的文件夹", folder, 2048)) {
        wchar_t *p = vf_full_path(folder);
        if (p) {
            wchar_t *arr[1] = { p };
            gui_add_inputs(arr, 1);
            free(p);
        }
    }
}

static int gui_encrypt_compress_run(const wchar_t *target, int is_zip, const wchar_t *cwd,
                                    const wchar_t *const *names, int nnames, const wchar_t *pw)
{
    wchar_t args[32768];
    wcscpy(args, L"a -y -sccUTF-8");
    int argok = 1;
    if (!gui_7z_append_arg(args, 32768, is_zip ? L"-tzip" : L"-t7z")) argok = 0;
    wchar_t mxopt[32];
    _snwprintf(mxopt, 32, L"-mx=%d", gui_zip_comp_level);
    if (!gui_7z_append_arg(args, 32768, mxopt)) argok = 0;
    if (is_zip && !gui_7z_append_arg(args, 32768, L"-mem=AES256")) argok = 0;
    wchar_t pwopt[320];
    _snwprintf(pwopt, 320, L"-p%ls", pw);
    pwopt[319] = 0;
    if (!gui_7z_append_arg(args, 32768, pwopt)) argok = 0;
    if (!is_zip && pw && pw[0]) {
        if (!gui_7z_append_arg(args, 32768, L"-mhe=on")) argok = 0;
    }
    wchar_t temp_target[4096];
    _snwprintf(temp_target, 4096, L"%ls.vefurl-tmp", target);
    temp_target[4095] = 0;
    DeleteFileW(temp_target);
    if (!gui_7z_append_arg(args, 32768, temp_target)) argok = 0;
    for (int i = 0; i < nnames && argok; i++)
        if (!gui_7z_append_arg(args, 32768, names[i])) argok = 0;
    if (!argok || nnames <= 0) {
        vf_err("错误: 路径或密码包含不支持的字符，无法创建加密归档\n");
        SecureZeroMemory(pwopt, sizeof(pwopt));
        return 0;
    }
    gui_begin_busy(L"正在创建加密归档…");
    char *out = NULL;
    DWORD ec = 0;
    int ran = gui_run_7za_args_ex(args, cwd, &out, &ec);
    int canceled = G.cancel_requested;
    gui_end_busy();
    free(out);
    SecureZeroMemory(pwopt, sizeof(pwopt));
    if (canceled) {
        DeleteFileW(temp_target);
        vf_err("已取消创建加密归档\n");
        return 2;
    }
    if (!ran || ec != 0) {
        DeleteFileW(temp_target);
        vf_err("错误: 7za 创建加密归档失败（退出码 %lu）\n", (unsigned long)ec);
        return 0;
    }
    if (!MoveFileExW(temp_target, target, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DWORD e = GetLastError();
        DeleteFileW(temp_target);
        vf_err("错误: 无法保存加密归档（系统错误 %lu）\n", e);
        return 0;
    }
    return 1;
}

static void gui_encrypt_compress_flow(int folder_mode)
{
    wchar_t buf[4096];
    wcscpy(buf, folder_mode ? L"加密压缩文件夹.7z" : L"加密压缩文件.7z");
    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = G.hwnd;
    ofn.lpstrFilter = L"7Z 归档 (*.7z)\0*.7z\0ZIP 归档（AES-256） (*.zip)\0*.zip\0";
    ofn.lpstrFile = buf;
    ofn.nMaxFile = 4096;
    ofn.lpstrTitle = L"保存加密压缩包";
    ofn.lpstrDefExt = L"7z";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;
    if (!GetSaveFileNameW(&ofn)) return;
    int is_zip = 0;
    const wchar_t *ext = wcsrchr(buf, L'.');
    if (ext && _wcsicmp(ext, L".zip") == 0) is_zip = 1;
    wchar_t *target = vf_full_path(buf);
    if (!target) return;
    wchar_t pw[256];
    pw[0] = 0;
    if (!gui_prompt_new_password(pw, sizeof(pw) / sizeof(pw[0]))) {
        free(target);
        return;
    }
    wchar_t cwd[4096];
    cwd[0] = 0;
    wchar_t *names[4096];
    int nnames = 0;
    wchar_t *selbuf = NULL;
    wchar_t single_cwd[4096];
    wchar_t single_base[1024];
    int collected = 0;
    if (folder_mode) {
        wchar_t folder[2048];
        folder[0] = 0;
        if (gui_pick_folder(L"选择要加密压缩的文件夹", folder, 2048)) {
            wchar_t *fp = vf_full_path(folder);
            if (fp) {
                wcscpy(cwd, fp);
                free(fp);
                wchar_t *slash = wcsrchr(cwd, L'\\');
                if (slash && slash[1]) {
                    wcscpy(single_base, slash + 1);
                    *slash = 0;
                    names[0] = single_base;
                    nnames = 1;
                    collected = 1;
                }
            }
        }
    } else {
        selbuf = (wchar_t *)calloc(65536, sizeof(wchar_t));
        if (selbuf) {
            OPENFILENAMEW fox;
            memset(&fox, 0, sizeof(fox));
            fox.lStructSize = sizeof(fox);
            fox.hwndOwner = G.hwnd;
            fox.lpstrFilter = L"所有文件 (*.*)\0*.*\0";
            fox.lpstrFile = selbuf;
            fox.nMaxFile = 65536;
            fox.lpstrTitle = L"选择要加密压缩的文件";
            fox.Flags = OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST |
                        OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
            if (GetOpenFileNameW(&fox)) {
                wchar_t *p = selbuf;
                wchar_t *first = p;
                while (*p) p++;
                p++;
                if (*p == 0) {
                    wcscpy(single_cwd, first);
                    wchar_t *slash = wcsrchr(single_cwd, L'\\');
                    if (slash && slash[1]) {
                        wcscpy(single_base, slash + 1);
                        *slash = 0;
                        wcscpy(cwd, single_cwd);
                        names[0] = single_base;
                        nnames = 1;
                        collected = 1;
                    }
                } else {
                    wcscpy(cwd, first);
                    while (*p && nnames < 4096) {
                        names[nnames++] = p;
                        p += wcslen(p) + 1;
                    }
                    collected = nnames > 0;
                }
            }
        }
    }
    if (!collected) {
        SecureZeroMemory(pw, sizeof(pw));
        free(selbuf);
        free(target);
        return;
    }
    int result = gui_encrypt_compress_run(target, is_zip, cwd, (const wchar_t *const *)names, nnames, pw);
    if (result == 1 && !is_zip && pw[0]) {
        wcsncpy(G.password, pw, 255);
        G.password[255] = 0;
        G.password_cached = 1;
    }
    SecureZeroMemory(pw, sizeof(pw));
    if (result == 1) {
        gui_load_archive_path(target);
        if (G.has_archive) {
            gui_set_status(L"已创建加密归档（AES-256，7za）");
            G.dirty = 1;
        }
    } else if (result == 2) {
        gui_set_status(L"已取消创建加密归档");
    } else {
        gui_show_error();
        gui_set_status(L"创建加密归档失败");
    }
    free(selbuf);
    free(target);
}

static void gui_encrypt_compress_menu(void)
{
    HMENU m = CreatePopupMenu();
    if (!m) return;
    AppendMenuW(m, MF_STRING, 1, L"加密压缩文件…");
    AppendMenuW(m, MF_STRING, 2, L"加密压缩文件夹…");
    POINT pt;
    GetCursorPos(&pt);
    int cmd = (int)TrackPopupMenuEx(m, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN,
                                    pt.x, pt.y, G.hwnd, NULL);
    DestroyMenu(m);
    if (cmd == 1) gui_encrypt_compress_flow(0);
    else if (cmd == 2) gui_encrypt_compress_flow(1);
}

static void gui_create_from_inputs(wchar_t **inputs, int n)
{
    wchar_t buf[4096];
    wcscpy(buf, L"新建压缩包.zip");
    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = G.hwnd;
    ofn.lpstrFilter = L"ZIP 归档 (*.zip)\0*.zip\0";
    ofn.lpstrFile = buf;
    ofn.nMaxFile = 4096;
    ofn.lpstrTitle = L"新建压缩包";
    ofn.lpstrDefExt = L"zip";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;
    if (!GetSaveFileNameW(&ofn)) return;
    wchar_t *full = vf_full_path(buf);
    if (!full) return;
    vf_last_error_msg[0] = 0;
    VfGather g;
    if (!gui_gather_inputs(&g, inputs, n, L"")) {
        gui_show_error();
        free(full);
        return;
    }
    gui_begin_busy(L"正在创建归档…");
    int ok = gui_write_new_archive(full, &g, gui_zip_comp_level);
    int canceled = G.cancel_requested;
    gui_end_busy();
    size_t cnt = g.n;
    vf_gather_free(&g);
    if (!ok) {
        if (canceled) {
            gui_set_status(L"已取消创建归档");
            free(full);
            return;
        }
        gui_show_error();
        free(full);
        return;
    }
    gui_load_archive_path(full);
    gui_set_status(L"已创建归档：%llu 个条目", (unsigned long long)cnt);
    free(full);
}

/* ------------------------------------------------------------------ */
/* Window events                                                       */
/* ------------------------------------------------------------------ */

static void gui_present(HDC target)
{
    RECT rc;
    GetClientRect(G.hwnd, &rc);
    int cw = rc.right - rc.left, ch = rc.bottom - rc.top;
    if (cw <= 0 || ch <= 0) return;
    if (!gui_ensure_backbuffer(cw, ch)) return;
    gui_paint(G.back_dc, cw, ch);
    BitBlt(target, 0, 0, cw, ch, G.back_dc, 0, 0, SRCCOPY);
}

static void gui_redraw(void)
{
    HDC dc = GetDC(G.hwnd);
    if (dc) {
        gui_present(dc);
        ReleaseDC(G.hwnd, dc);
    }
    G.dirty = 0;
}

static void gui_hover_update(void)
{
    RECT rc;
    GetClientRect(G.hwnd, &rc);
    POINT pt;
    GetCursorPos(&pt);
    ScreenToClient(G.hwnd, &pt);
    G.mouse_x = pt.x;
    G.mouse_y = pt.y;
    gui_compute_layout(rc.right - rc.left, rc.bottom - rc.top);
    VfGuiLayout *L = &G.layout;
    if (G.busy) {
        int bhot = -1;
        for (int i = 0; i < L->button_count; i++) {
            if ((L->buttons[i].id == 10 || L->buttons[i].id == 12) && PtInRect(&L->buttons[i].r, pt)) {
                bhot = L->buttons[i].id;
                break;
            }
        }
        if (bhot != G.hot_btn) { G.hot_btn = bhot; G.dirty = 1; }
        if (G.hot_row != -1) { G.hot_row = -1; G.dirty = 1; }
        if (G.hot_crumb != -1) { G.hot_crumb = -1; G.dirty = 1; }
        return;
    }
    int hot = -1;
    for (int i = 0; i < L->button_count; i++) {
        if (L->buttons[i].style != 3 && PtInRect(&L->buttons[i].r, pt)) {
            hot = L->buttons[i].id;
            break;
        }
    }
    if (hot < 0 && L->home && PtInRect(&L->drop_card, pt)) hot = 8;
    if (hot != G.hot_btn) {
        G.hot_btn = hot;
        G.dirty = 1;
    }
    int hr = -1;
    if (!L->home && PtInRect(&L->rows, pt))
        hr = gui_row_at_y(pt.y);
    if (hr != G.hot_row) {
        G.hot_row = hr;
        G.dirty = 1;
    }
    int hc = -1;
    if (!L->home) {
        for (int i = 0; i < L->crumb_count; i++) {
            if (PtInRect(&L->crumb[i], pt)) { hc = i; break; }
        }
    }
    if (hc != G.hot_crumb) { G.hot_crumb = hc; G.dirty = 1; }
}

static void gui_trigger_button(int id)
{
    switch (id) {
    case 0: gui_dlg_open_archive(); break;
    case 1: gui_dlg_new_archive(); break;
    case 2: gui_do_extract(0); break;
    case 3: gui_dlg_add_files(); break;
    case 4: gui_dlg_add_folder(); break;
    case 5: gui_delete_selected(); break;
    case 6: gui_test_archive(); break;
    case 7: gui_go_up(); break;
    case 8: gui_dlg_open_archive(); break;
    case 11: gui_encrypt_compress_menu(); break;
    case 13:
        gui_zip_comp_level++;
        if (gui_zip_comp_level > 9) gui_zip_comp_level = 0;
        gui_set_status(L"ZIP 压缩级别: %d%s", gui_zip_comp_level,
                       gui_zip_comp_level == 0 ? L"（仅存储）" : L"");
        G.dirty = 1;
        break;
    case 14: gui_quick_extract(0, 0); break;
    case 15: gui_open_settings_dialog(); break;
    default: break;
    }
}

static void gui_on_context_command(int cmd)
{
    switch (cmd) {
    case 5001: gui_do_extract(gui_selected_count() > 0 ? 1 : 0); break;
    case 5008: gui_quick_extract(gui_selected_count() > 0 ? 1 : 0, 0); break;
    case 5009: gui_quick_extract(gui_selected_count() > 0 ? 1 : 0, 1); break;
    case 5002: {
        int first = -1;
        for (int i = 0; i < G.row_count; i++) if (G.selected && G.selected[i]) { first = i; break; }
        if (first >= 0) gui_preview_row(first);
        break;
    }
    case 5003: gui_delete_selected(); break;
    case 5004:
        if (G.selected && G.row_count > 0) {
            memset(G.selected, 1, (size_t)G.row_count);
            G.dirty = 1;
        }
        break;
    case 5005:
        if (G.has_archive) {
            wchar_t saved[4096];
            wcscpy(saved, G.prefix);
            gui_load_archive_path(G.archive_path);
            if (saved[0]) { gui_navigate(saved); }
        }
        break;
    case 5006: gui_rename_selected(); break;
    case 5007: gui_search_prompt(); break;
    case 5010: gui_zip_comment_edit(); break;
    case 5011: gui_open_settings_dialog(); break;
    default: break;
    }
}

static int gui_header_col_at(const VfGuiLayout *L, POINT pt)
{
    if (!PtInRect(&L->list_header, pt)) return -1;
    if (pt.x < L->col_size_r - 100) return 0;
    if (pt.x < L->col_comp_r - 100) return 1;
    if (pt.x < L->col_method_r - 84) return 2;
    if (pt.x < L->col_date_r - 142) return 3;
    return 4;
}

static void gui_toggle_sort_col(int col)
{
    if (col < 0 || col > 4) return;
    if (G.sort_col == col) G.sort_desc = !G.sort_desc;
    else { G.sort_col = col; G.sort_desc = 0; }
    gui_rebuild_rows();
    G.scroll_target = 0;
    G.scroll_px = 0.0f;
    G.dirty = 1;
}

static LRESULT CALLBACK gui_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        if (hdc) gui_present(hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_SIZE:
        G.dirty = 1;
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mmi = (MINMAXINFO *)lp;
        mmi->ptMinTrackSize.x = 840;
        mmi->ptMinTrackSize.y = 560;
        return 0;
    }
    case WM_MOUSEMOVE:
        if (!G.tracking_leave) {
            TRACKMOUSEEVENT tme;
            tme.cbSize = sizeof(tme);
            tme.dwFlags = TME_LEAVE;
            tme.hwndTrack = hwnd;
            tme.dwHoverTime = 0;
            TrackMouseEvent(&tme);
            G.tracking_leave = 1;
        }
        gui_hover_update();
        if (G.drag_armed) {
            int mx = (short)LOWORD(lp);
            int my = (short)HIWORD(lp);
            gui_drag_log(L"move armed wp=0x%X x=%d y=%d start=%d,%d\n",
                         (unsigned)wp, mx, my, G.drag_start_x, G.drag_start_y);
            if (!(wp & MK_LBUTTON)) {
                ReleaseCapture();
                G.drag_armed = 0;
                G.drag_pending_row = -1;
            } else if (abs(mx - G.drag_start_x) >= GetSystemMetrics(SM_CXDRAG) ||
                       abs(my - G.drag_start_y) >= GetSystemMetrics(SM_CYDRAG)) {
                gui_drag_log(L"drag threshold reached\n");
                G.drag_armed = 0;
                G.drag_pending_row = -1;
                ReleaseCapture();
                gui_begin_drag_out();
            }
        }
        return 0;
    case WM_MOUSELEAVE:
        G.tracking_leave = 0;
        G.hot_btn = -1;
        G.hot_row = -1;
        G.hot_crumb = -1;
        G.dirty = 1;
        return 0;
    case WM_LBUTTONDOWN: {
        SetFocus(hwnd);
        RECT rc;
        GetClientRect(hwnd, &rc);
        gui_compute_layout(rc.right - rc.left, rc.bottom - rc.top);
        VfGuiLayout *L = &G.layout;
        POINT pt;
        pt.x = (short)LOWORD(lp);
        pt.y = (short)HIWORD(lp);
        if (G.busy) {
            for (int i = 0; i < L->button_count; i++) {
                if (!PtInRect(&L->buttons[i].r, pt)) continue;
                if (L->buttons[i].id == 10) {
                    G.cancel_requested = 1;
                    vf_io_cancel = 1;
                    if (gui_active_extract_worker)
                        InterlockedExchange(&gui_active_extract_worker->cancel, 1);
                    G.dirty = 1;
                    break;
                }
                if (L->buttons[i].id == 12) {
                    G.paused = !G.paused;
                    if (gui_active_extract_worker)
                        InterlockedExchange(&gui_active_extract_worker->paused, G.paused ? 1 : 0);
                    G.dirty = 1;
                    gui_redraw();
                    break;
                }
            }
            return 0;
        }
        for (int i = 0; i < L->button_count; i++) {
            if (L->buttons[i].style != 3 && PtInRect(&L->buttons[i].r, pt)) {
                int id = L->buttons[i].id;
                gui_trigger_button(id);
                return 0;
            }
        }
        {
            int hcol = gui_header_col_at(L, pt);
            if (hcol >= 0) {
                gui_toggle_sort_col(hcol);
                return 0;
            }
        }
        if (L->home) {
            if (PtInRect(&L->drop_card, pt)) gui_dlg_open_archive();
            return 0;
        }
        for (int i = 0; i < L->crumb_count; i++) {
            if (PtInRect(&L->crumb[i], pt)) {
                if (i == 0) {
                    gui_navigate(L"");
                    return 0;
                }
                size_t pos = 0, count = 0;
                wchar_t np[4096];
                while (pos < wcslen(G.prefix)) {
                    if (G.prefix[pos] == L'/') {
                        count++;
                        if (count > (size_t)(i - 1)) break;
                    }
                    pos++;
                }
                size_t n = pos + 1;
                if (n >= sizeof(np) / sizeof(np[0])) n = sizeof(np) / sizeof(np[0]) - 1;
                wcsncpy(np, G.prefix, n);
                np[n] = 0;
                gui_navigate(np);
                return 0;
            }
        }
        if (PtInRect(&L->rows, pt)) {
            int row = gui_row_at_y(pt.y);
            if (row >= 0) {
                int ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
                int shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                int preserve = (!ctrl && !shift && G.selected && G.selected[row] &&
                                gui_selected_count() > 1);
                if (!preserve) gui_select_row(row, ctrl, shift);
                G.drag_armed = 1;
                G.drag_pending_row = preserve ? row : -1;
                G.drag_start_x = pt.x;
                G.drag_start_y = pt.y;
                SetCapture(hwnd);
                gui_drag_log(L"down row=%d pt=%d,%d drag_armed=1\n", row, pt.x, pt.y);
                return 0;
            }
        }
        if (G.selected && G.row_count > 0 && GetKeyState(VK_CONTROL) >= 0) {
            memset(G.selected, 0, (size_t)G.row_count);
            G.anchor_row = -1;
            G.dirty = 1;
        }
        return 0;
    }
    case WM_LBUTTONUP:
        if (G.drag_armed) {
            gui_drag_log(L"up armed pending=%d\n", G.drag_pending_row);
            int pending = G.drag_pending_row;
            G.drag_armed = 0;
            G.drag_pending_row = -1;
            ReleaseCapture();
            if (pending >= 0) gui_select_row(pending, 0, 0);
        }
        return 0;
    case WM_LBUTTONDBLCLK: {
        RECT rc;
        GetClientRect(hwnd, &rc);
        gui_compute_layout(rc.right - rc.left, rc.bottom - rc.top);
        VfGuiLayout *L = &G.layout;
        if (!L->home && PtInRect(&L->rows, (POINT){(short)LOWORD(lp), (short)HIWORD(lp)})) {
            int row = gui_row_at_y((short)HIWORD(lp));
            if (row >= 0) gui_preview_row(row);
        }
        return 0;
    }
    case WM_RBUTTONUP: {
        if (G.busy) return 0;
        if (!G.has_archive) return 0;
        RECT rc;
        GetClientRect(hwnd, &rc);
        gui_compute_layout(rc.right - rc.left, rc.bottom - rc.top);
        int row = gui_row_at_y((short)HIWORD(lp));
        if (row >= 0 && (!G.selected || !G.selected[row]))
            gui_select_row(row, 0, 0);
        HMENU menu = CreatePopupMenu();
        if (!menu) return 0;
        int sel = gui_selected_count();
        AppendMenuW(menu, MF_STRING, 5001, sel > 0 ? L"解压所选…" : L"解压全部…");
        AppendMenuW(menu, MF_STRING, 5008, sel > 0 ? L"解压所选到当前文件夹" : L"解压全部到当前文件夹");
        AppendMenuW(menu, MF_STRING, 5009, sel > 0 ? L"解压所选到归档同名文件夹" : L"解压全部到归档同名文件夹");
        AppendMenuW(menu, MF_STRING, 5002, L"打开 / 预览");
        AppendMenuW(menu, MF_STRING | (sel > 0 ? 0 : MF_GRAYED), 5003, L"删除所选");
        AppendMenuW(menu, MF_STRING | (sel == 1 && gui_7za_edit_supported() ? 0 : MF_GRAYED), 5006, L"重命名…");
        AppendMenuW(menu, MF_STRING | (G.external ? MF_GRAYED : 0), 5010, L"编辑 ZIP 注释…");
        AppendMenuW(menu, MF_STRING, 5007, L"搜索…");
        AppendMenuW(menu, MF_STRING, 5011, L"设置…");
        AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
        AppendMenuW(menu, MF_STRING, 5004, L"全选");
        AppendMenuW(menu, MF_STRING, 5005, L"刷新");
        POINT pt;
        pt.x = (short)LOWORD(lp);
        pt.y = (short)HIWORD(lp);
        ClientToScreen(hwnd, &pt);
        int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, NULL);
        DestroyMenu(menu);
        if (cmd) gui_on_context_command(cmd);
        return 0;
    }
    case WM_MOUSEWHEEL: {
        if (G.busy) return 0;
        if (!G.has_archive) return 0;
        RECT rc;
        GetClientRect(hwnd, &rc);
        gui_compute_layout(rc.right - rc.left, rc.bottom - rc.top);
        POINT pt;
        pt.x = (short)LOWORD(lp);
        pt.y = (short)HIWORD(lp);
        ScreenToClient(hwnd, &pt);
        if (PtInRect(&G.layout.rows, pt)) {
            int delta = (int)(short)HIWORD(wp);
            int steps = delta / WHEEL_DELTA;
            if (steps == 0) steps = delta > 0 ? 1 : -1;
            G.scroll_target -= steps * G.layout.row_h * 3;
            gui_clamp_scroll();
            G.dirty = 1;
        }
        return 0;
    }
    case WM_KEYDOWN: {
        int vk = (int)(wp & 0xFF);
        if (G.busy) {
            if (vk == VK_ESCAPE) {
                G.cancel_requested = 1;
                vf_io_cancel = 1;
                G.dirty = 1;
            }
            return 0;
        }
        int ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        int shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        if (vk == 'O' && ctrl) { gui_dlg_open_archive(); return 0; }
        if (vk == 'N' && ctrl) { gui_dlg_new_archive(); return 0; }
        if (!G.has_archive) return 0;
        if (vk == 'F' && ctrl) { gui_search_prompt(); return 0; }
        if (vk == 'A' && ctrl) {
            if (G.selected && G.row_count > 0) {
                memset(G.selected, 1, (size_t)G.row_count);
                G.anchor_row = 0;
                G.dirty = 1;
            }
            return 0;
        }
        if (vk == VK_DELETE) { gui_delete_selected(); return 0; }
        if (vk == VK_BACK) { gui_go_up(); return 0; }
        if (vk == VK_F5) {
            wchar_t saved[4096];
            wcscpy(saved, G.prefix);
            gui_load_archive_path(G.archive_path);
            if (saved[0]) gui_navigate(saved);
            return 0;
        }
        if (vk == VK_RETURN) {
            for (int i = 0; i < G.row_count; i++) if (G.selected && G.selected[i]) { gui_preview_row(i); break; }
            return 0;
        }
        if (vk == VK_ESCAPE) {
            if (G.filter[0]) {
                G.filter[0] = 0;
                gui_rebuild_rows();
                gui_set_status(L"已清除筛选");
                G.dirty = 1;
            } else if (gui_selected_count() > 0) {
                memset(G.selected, 0, (size_t)G.row_count);
                G.anchor_row = -1;
                G.dirty = 1;
            } else if (G.prefix[0]) {
                gui_go_up();
            }
            return 0;
        }
        int move = 0;
        if (vk == VK_UP) move = -1;
        else if (vk == VK_DOWN) move = 1;
        else if (vk == VK_PRIOR) move = -10;
        else if (vk == VK_NEXT) move = 10;
        else if (vk == VK_HOME) move = -G.row_count;
        else if (vk == VK_END) move = G.row_count;
        if (move != 0) {
            if (G.row_count <= 0) return 0;
            int cur = -1;
            for (int i = 0; i < G.row_count; i++) if (G.selected && G.selected[i]) { cur = i; break; }
            int next;
            if (vk == VK_HOME) next = 0;
            else if (vk == VK_END) next = G.row_count - 1;
            else next = (cur < 0 ? 0 : cur + move);
            if (next < 0) next = 0;
            if (next >= G.row_count) next = G.row_count - 1;
            if (shift && G.anchor_row >= 0) {
                int anchor = G.anchor_row;
                gui_select_row(next, 0, 1);
                G.anchor_row = anchor;
            } else {
                memset(G.selected, 0, (size_t)G.row_count);
                G.selected[next] = 1;
                G.anchor_row = next;
            }
            gui_ensure_row_visible(next);
            G.dirty = 1;
            return 0;
        }
        return 0;
    }
    case WM_DROPFILES: {
        HDROP hd = (HDROP)wp;
        if (G.busy) { DragFinish(hd); return 0; }
        UINT n = DragQueryFileW(hd, 0xFFFFFFFF, NULL, 0);
        wchar_t **paths = (wchar_t **)calloc((size_t)(n > 0 ? n : 1), sizeof(wchar_t *));
        if (paths) {
            for (UINT i = 0; i < n; i++) {
                UINT len = DragQueryFileW(hd, i, NULL, 0);
                paths[i] = (wchar_t *)malloc(((size_t)len + 1) * sizeof(wchar_t));
                if (paths[i]) DragQueryFileW(hd, i, paths[i], len + 1);
            }
            if (!G.has_archive) {
                if (n == 1 && paths[0]) {
                    size_t l = wcslen(paths[0]);
                    if (l > 4 && _wcsicmp(paths[0] + l - 4, L".zip") == 0)
                        gui_load_archive_path(paths[0]);
                    else
                        gui_create_from_inputs(paths, (int)n);
                } else if (n > 0) {
                    gui_create_from_inputs(paths, (int)n);
                }
            } else {
                gui_add_inputs(paths, (int)n);
            }
            for (UINT i = 0; i < n; i++) free(paths[i]);
            free(paths);
        }
        DragFinish(hd);
        return 0;
    }
    case WM_CLOSE:
        if (G.busy) { G.cancel_requested = 1; vf_io_cancel = 1; return 0; }
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        G.quit = 1;
        return 0;
    default:
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

static int gui_register_class(void)
{
    static int registered = 0;
    if (registered) return 1;
    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = gui_wndproc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)(ULONG_PTR)IDC_ARROW);
    wc.hIcon = gui_load_icon(0);
    wc.hIconSm = gui_load_icon(1);
    wc.hbrBackground = NULL;
    wc.lpszClassName = L"VefurlGuiWindow";
    if (!RegisterClassExW(&wc)) return 0;
    registered = 1;
    return 1;
}

static int gui_create_window(void)
{
    if (!gui_register_class()) return 0;
    RECT wa;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int ww = 1020, wh = 700;
    if (ww > wa.right - wa.left - 60) ww = wa.right - wa.left - 60;
    if (wh > wa.bottom - wa.top - 60) wh = wa.bottom - wa.top - 60;
    if (ww < 860) ww = 860;
    if (wh < 580) wh = 580;
    int x = wa.left + (wa.right - wa.left - ww) / 2;
    int y = wa.top + (wa.bottom - wa.top - wh) / 2;
    HWND hwnd = CreateWindowExW(0, L"VefurlGuiWindow", L"Vefurl", WS_OVERLAPPEDWINDOW,
                                x, y, ww, wh, NULL, NULL, GetModuleHandleW(NULL), NULL);
    if (!hwnd) return 0;
    G.hwnd = hwnd;
    DragAcceptFiles(hwnd, TRUE);
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    SetFocus(hwnd);
    return 1;
}

/* ------------------------------------------------------------------ */
/* Python methods                                                      */
/* ------------------------------------------------------------------ */

static void gui_open_initial_archive_from_args(void)
{
    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return;
    for (int i = 1; i < argc; i++) {
        if (wcscmp(argv[i], L"--gui") == 0) continue;
        if (argv[i][0] == L'-') continue;
        DWORD attrs = GetFileAttributesW(argv[i]);
        if (attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_DIRECTORY)) {
            gui_load_archive_path(argv[i]);
            break;
        }
    }
    LocalFree(argv);
}

static PyObject *m_gui_open(PyObject *self, PyObject *args)
{
    (void)self;
    long long a = 0, b = 0;
    if (!PyArg_ParseTuple(args, "LL", &a, &b)) return NULL;
    if (G.hwnd) return PyLong_FromLong(0);
    SetProcessDPIAware();
    HRESULT ci = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    gui_drag_log(L"gui_open CoInitializeEx hr=0x%08lX\n", (unsigned long)ci);
    memset(&G, 0, sizeof(G));
    G.auto_close_quick = gui_load_auto_close();
    G.hot_btn = -1;
    G.hot_row = -1;
    G.hot_crumb = -1;
    gui_create_resources();
    vf_io_pump = gui_io_pump_cb;
    vf_io_cancel = 0;
    if (!gui_create_window()) {
        gui_set_status(L"无法创建窗口");
        return PyLong_FromLong(-1);
    }
    G.last_tick = GetTickCount64();
    gui_open_initial_archive_from_args();
    G.dirty = 1;
    return PyLong_FromLong(0);
}

static PyObject *m_gui_tick(PyObject *self, PyObject *args)
{
    (void)self;
    long long a = 0, b = 0;
    if (!PyArg_ParseTuple(args, "LL", &a, &b)) return NULL;
    if (!G.hwnd) return PyLong_FromLong(1);
    MSG msg;
    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            G.quit = 1;
            break;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (G.quit) return PyLong_FromLong(1);
    int64_t now = GetTickCount64();
    if (G.toast_until && now >= G.toast_until) {
        G.toast_until = 0;
        G.toast_text[0] = 0;
        G.dirty = 1;
        if (G.close_after_toast) {
            G.close_after_toast = 0;
            G.quit = 1;
            return PyLong_FromLong(1);
        }
    }
    int dt = (int)(now - G.last_tick);
    if (dt < 0) dt = 0;
    if (dt > 50) dt = 50;
    G.last_tick = now;
    int changed = 0;
    float step = (float)dt / 95.0f;
    if (step > 1.0f) step = 1.0f;
    for (int i = 0; i < 16; i++) {
        float target = (G.hot_btn == i) ? 1.0f : 0.0f;
        float d = target - G.btn_hover[i];
        if (d > step) d = step;
        if (d < -step) d = -step;
        if (fabsf(d) > 0.0005f) {
            G.btn_hover[i] += d;
            if (G.btn_hover[i] < 0) G.btn_hover[i] = 0;
            if (G.btn_hover[i] > 1) G.btn_hover[i] = 1;
            changed = 1;
        }
    }
    if (fabsf((float)G.scroll_target - G.scroll_px) > 0.15f) {
        float k = (float)dt / 72.0f;
        if (k > 0.5f) k = 0.5f;
        G.scroll_px += ((float)G.scroll_target - G.scroll_px) * k;
        changed = 1;
    } else if (G.scroll_px != (float)G.scroll_target) {
        G.scroll_px = (float)G.scroll_target;
        changed = 1;
    }
    if (changed) G.dirty = 1;
    if (G.dirty) gui_redraw();
    Sleep(3);
    return PyLong_FromLong(0);
}

static PyObject *m_gui_close(PyObject *self, PyObject *args)
{
    (void)self;
    long long a = 0, b = 0;
    if (!PyArg_ParseTuple(args, "LL", &a, &b)) return NULL;
    if (G.hwnd && IsWindow(G.hwnd)) DestroyWindow(G.hwnd);
    MSG msg;
    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    G.hwnd = NULL;
    vf_io_pump = NULL;
    vf_io_cancel = 0;
    gui_cleanup_archive_state();
    gui_release_backbuffer();
    gui_free_icons();
    if (G.logo && G.gp_ready) { GdipDisposeImage(G.logo); G.logo = NULL; }
    if (G.f_title) DeleteObject(G.f_title);
    if (G.f_h1) DeleteObject(G.f_h1);
    if (G.f_h2) DeleteObject(G.f_h2);
    if (G.f_body) DeleteObject(G.f_body);
    if (G.f_body_bold) DeleteObject(G.f_body_bold);
    if (G.f_small) DeleteObject(G.f_small);
    if (G.f_small_bold) DeleteObject(G.f_small_bold);
    if (G.bg_brush) DeleteObject(G.bg_brush);
    memset(&G, 0, sizeof(G));
    return PyLong_FromLong(0);
}

/* Headless renderer for development checks: no window is created. */
static int gui_write_bmp(const wchar_t *path, HBITMAP bmp, HDC dc, int w, int h)
{
    BITMAPINFO bmi;
    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    DWORD size = (DWORD)(w * h * 4);
    unsigned char *pixels = (unsigned char *)malloc(size);
    if (!pixels) return 0;
    if (GetDIBits(dc, bmp, 0, h, pixels, &bmi, DIB_RGB_COLORS) <= 0) {
        free(pixels);
        return 0;
    }
    BITMAPFILEHEADER bf;
    memset(&bf, 0, sizeof(bf));
    bf.bfType = 0x4D42;
    bf.bfOffBits = sizeof(bf) + sizeof(BITMAPINFOHEADER);
    bf.bfSize = bf.bfOffBits + size;
    int ok = 0;
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f != INVALID_HANDLE_VALUE) {
        DWORD wr = 0;
        WriteFile(f, &bf, sizeof(bf), &wr, NULL);
        WriteFile(f, &bmi.bmiHeader, sizeof(BITMAPINFOHEADER), &wr, NULL);
        WriteFile(f, pixels, size, &wr, NULL);
        CloseHandle(f);
        ok = 1;
    }
    free(pixels);
    return ok;
}

static PyObject *m_gui_selftest(PyObject *self, PyObject *args)
{
    (void)self;
    long long a = 0, b = 0;
    if (!PyArg_ParseTuple(args, "LL", &a, &b)) return NULL;
    int argc = 0;
    LPWSTR *argv = vf_get_argv(&argc);
    if (!argv) return PyLong_FromLong(-2);
    if (argc < 4) {
        vf_err("用法: --gui-selftest <archive.zip|-> <out.bmp> [prefix]\n");
        LocalFree(argv);
        return PyLong_FromLong(-2);
    }
    memset(&G, 0, sizeof(G));
    G.hot_btn = -1;
    G.hot_row = -1;
    G.hot_crumb = -1;
    SetProcessDPIAware();
    gui_create_resources();
    if (wcscmp(argv[2], L"-") != 0) {
        gui_load_archive_path(argv[2]);
        if (!G.has_archive) {
            LocalFree(argv);
            return PyLong_FromLong(-1);
        }
        if (argc >= 5) {
            wcsncpy(G.prefix, argv[4], (sizeof(G.prefix) / sizeof(G.prefix[0])) - 1);
            G.prefix[(sizeof(G.prefix) / sizeof(G.prefix[0])) - 1] = 0;
        }
        gui_rebuild_rows();
        gui_update_summary();
        if (G.row_count > 0 && G.selected) {
            G.selected[0] = 1;
            G.anchor_row = 0;
            G.hot_row = 0;
        }
        G.hot_btn = 2;
    }
    if (argc >= 7) {
        wcsncpy(G.filter, argv[6], 255);
        G.filter[255] = 0;
        gui_rebuild_rows();
        if (G.row_count > 0 && G.selected) {
            G.selected[0] = 1;
            G.anchor_row = 0;
            G.hot_row = 0;
        }
    }
    if (argc >= 6 && wcsncmp(argv[5], L"sort:", 5) == 0) {
        int col = 0, desc = 0;
        if (swscanf(argv[5] + 5, L"%d:%d", &col, &desc) == 2 && col >= 0 && col <= 4) {
            G.sort_col = col;
            G.sort_desc = desc ? 1 : 0;
            gui_rebuild_rows();
            if (G.row_count > 0 && G.selected) {
                G.selected[0] = 1;
                G.anchor_row = 0;
                G.hot_row = 0;
            }
        }
    }
    if (argc >= 6 && wcsncmp(argv[5], L"level:", 6) == 0) {
        int lv = _wtoi(argv[5] + 6);
        if (lv >= 0 && lv <= 9) gui_zip_comp_level = lv;
    }
    if (argc >= 6 && wcscmp(argv[5], L"toast") == 0) {
        wcscpy(G.toast_text, L"解压成功");
        G.toast_until = GetTickCount64() + 1500;
        G.close_after_toast = 0;
    }
    if (argc >= 6 && (wcscmp(argv[5], L"busy") == 0 || wcscmp(argv[5], L"paused") == 0)) {
        G.busy = 1;
        G.busy_progress = 42;
        wcscpy(G.busy_title, L"正在解压…");
        G.busy_start = GetTickCount64();
        if (wcscmp(argv[5], L"paused") == 0) G.paused = 1;
    }
    int cw = 1020, ch = 700;
    gui_compute_layout(cw, ch);
    if (G.hot_btn == 2) G.btn_hover[2] = 1.0f;
    if (G.row_count > 12) {
        G.scroll_target = G.layout.row_h * 4;
        G.scroll_px = (float)G.scroll_target;
    }
    HDC scr = GetDC(NULL);
    HDC dc = CreateCompatibleDC(scr);
    HBITMAP bmp = CreateCompatibleBitmap(scr, cw, ch);
    HGDIOBJ old = SelectObject(dc, bmp);
    gui_paint(dc, cw, ch);
    int ok = gui_write_bmp(argv[3], bmp, dc, cw, ch);
    SelectObject(dc, old);
    DeleteObject(bmp);
    DeleteDC(dc);
    ReleaseDC(NULL, scr);
    LocalFree(argv);
    return PyLong_FromLong(ok ? 0 : -1);
}

/* Headless test for the GUI rewrite path: copy an archive to a scratch path
 * first, then add one input and/or remove one entry path. */
static PyObject *m_gui_selftest_rewrite(PyObject *self, PyObject *args)
{
    (void)self;
    long long a = 0, b = 0;
    if (!PyArg_ParseTuple(args, "LL", &a, &b)) return NULL;
    int argc = 0;
    LPWSTR *argv = vf_get_argv(&argc);
    if (!argv) return PyLong_FromLong(-2);
    if (argc < 5) {
        vf_err("用法: --gui-selftest-rewrite <archive.zip> <add-input|-> <remove-entry|->\n");
        LocalFree(argv);
        return PyLong_FromLong(-2);
    }
    memset(&G, 0, sizeof(G));
    G.hot_btn = -1;
    G.hot_row = -1;
    G.hot_crumb = -1;
    wchar_t *full = vf_full_path(argv[2]);
    if (!full) { LocalFree(argv); return PyLong_FromLong(-1); }
    wcsncpy(G.archive_path, full, (sizeof(G.archive_path) / sizeof(G.archive_path[0])) - 1);
    G.archive_path[(sizeof(G.archive_path) / sizeof(G.archive_path[0])) - 1] = 0;
    int has_add = wcscmp(argv[3], L"-") != 0;
    int has_remove = wcscmp(argv[4], L"-") != 0;
    int level = gui_zip_comp_level;
    if (argc >= 6) {
        int lv = _wtoi(argv[5]);
        if (lv >= 0 && lv <= 9) { gui_zip_comp_level = lv; level = lv; }
    }
    VfGather g;
    memset(&g, 0, sizeof(g));
    if (has_add) {
        wchar_t *arr[1] = { argv[3] };
        if (!gui_gather_inputs(&g, arr, 1, L"")) {
            gui_show_error();
            free(full);
            LocalFree(argv);
            return PyLong_FromLong(-1);
        }
    }
    unsigned char *flags = NULL;
    if (has_remove) {
        VfArchive old;
        memset(&old, 0, sizeof(old));
        if (!vf_open_archive(full, &old)) {
            gui_show_error();
            vf_gather_free(&g);
            free(full);
            LocalFree(argv);
            return PyLong_FromLong(-1);
        }
        mz_uint cnt = mz_zip_reader_get_num_files(&old.zip);
        flags = (unsigned char *)calloc((size_t)(cnt > 0 ? cnt : 1), 1);
        for (mz_uint i = 0; i < cnt; i++) {
            char *raw = vf_get_entry_name(&old.zip, i);
            wchar_t *w = raw ? vf_entry_wide_name(raw) : NULL;
            free(raw);
            if (!w) continue;
            for (wchar_t *p = w; *p; p++) if (*p == L'\\') *p = L'/';
            size_t l = wcslen(w);
            while (l > 0 && w[l - 1] == L'/') w[--l] = 0;
            if (_wcsicmp(w, argv[4]) == 0) flags[i] = 1;
            free(w);
        }
        vf_close_archive(&old);
    }
    int ok = gui_rewrite_archive(full, flags, has_add ? &g : NULL, level);
    if (!ok) gui_show_error();
    free(flags);
    vf_gather_free(&g);
    free(full);
    LocalFree(argv);
    return PyLong_FromLong(ok ? 0 : -1);
}

static PyObject *m_gui_selftest_external(PyObject *self, PyObject *args)
{
    (void)self;
    long long a = 0, b = 0;
    if (!PyArg_ParseTuple(args, "LL", &a, &b)) return NULL;
    int argc = 0;
    LPWSTR *argv = vf_get_argv(&argc);
    if (!argv) return PyLong_FromLong(-2);
    if (argc < 4) {
        vf_err("用法: --gui-selftest-external <test|extract> <archive> [dest] [entry]\n");
        LocalFree(argv);
        return PyLong_FromLong(-2);
    }
    memset(&G, 0, sizeof(G));
    G.hot_btn = -1;
    G.hot_row = -1;
    G.hot_crumb = -1;
    vf_last_error_msg[0] = 0;
    gui_load_archive_path(argv[3]);
    if (!G.has_archive || !G.external) {
        LocalFree(argv);
        return PyLong_FromLong(-1);
    }
    if (wcscmp(argv[2], L"test") == 0) {
        int ok = G.tar_backend ? gui_tar_test_ok() : gui_external_test_ok(NULL);
        LocalFree(argv);
        return PyLong_FromLong(ok ? 0 : 1);
    }
    if (wcscmp(argv[2], L"extract") != 0 || argc < 5) {
        LocalFree(argv);
        return PyLong_FromLong(-2);
    }
    wchar_t *dest_full = vf_full_path(argv[4]);
    if (!dest_full) { LocalFree(argv); return PyLong_FromLong(-1); }
    if (!vf_mkdirs(dest_full)) {
        vf_err("错误: 无法创建解压目标文件夹\n");
        free(dest_full);
        LocalFree(argv);
        return PyLong_FromLong(-1);
    }
    int selected_only = 0;
    if (argc >= 6) {
        wchar_t ep[4096];
        wcsncpy(ep, argv[5], 4095);
        ep[4095] = 0;
        for (wchar_t *p = ep; *p; p++) if (*p == L'\\') *p = L'/';
        size_t l = wcslen(ep);
        while (l > 0 && ep[l - 1] == L'/') ep[--l] = 0;
        wchar_t *last = wcsrchr(ep, L'/');
        if (last) {
            *last = 0;
            wcscpy(G.prefix, ep);
            wcsncat(G.prefix, L"/", 4095 - wcslen(G.prefix));
            gui_rebuild_rows();
            const wchar_t *nm = last + 1;
            for (int r = 0; r < G.row_count; r++) {
                if (_wcsicmp(G.rows[r].name, nm) == 0) {
                    gui_select_row(r, 0, 0);
                    selected_only = 1;
                    break;
                }
            }
        } else {
            wcscpy(G.prefix, L"");
            gui_rebuild_rows();
            for (int r = 0; r < G.row_count; r++) {
                if (_wcsicmp(G.rows[r].name, ep) == 0) {
                    gui_select_row(r, 0, 0);
                    selected_only = 1;
                    break;
                }
            }
        }
    }
    int ok = G.tar_backend ? gui_tar_extract_to(dest_full, selected_only)
                           : gui_external_extract_to(dest_full, selected_only, NULL);
    free(dest_full);
    LocalFree(argv);
    return PyLong_FromLong(ok ? 0 : 1);
}

static PyObject *m_gui_selftest_password(PyObject *self, PyObject *args)
{
    (void)self;
    long long a = 0, b = 0;
    if (!PyArg_ParseTuple(args, "LL", &a, &b)) return NULL;
    int argc = 0;
    LPWSTR *argv = vf_get_argv(&argc);
    if (!argv) return PyLong_FromLong(-2);
    if (argc < 5) {
        vf_err("用法: --gui-selftest-password <test|extract> <archive> <password> [dest] [entry]\n");
        LocalFree(argv);
        return PyLong_FromLong(-2);
    }
    memset(&G, 0, sizeof(G));
    G.hot_btn = -1;
    G.hot_row = -1;
    G.hot_crumb = -1;
    vf_last_error_msg[0] = 0;
    wcsncpy(G.password, argv[4], (sizeof(G.password) / sizeof(G.password[0])) - 1);
    G.password[sizeof(G.password) / sizeof(G.password[0]) - 1] = 0;
    G.password_cached = 1;
    gui_load_archive_path(argv[3]);
    if (!G.has_archive) {
        LocalFree(argv);
        return PyLong_FromLong(-1);
    }
    wcsncpy(G.password, argv[4], (sizeof(G.password) / sizeof(G.password[0])) - 1);
    G.password[sizeof(G.password) / sizeof(G.password[0]) - 1] = 0;
    G.password_cached = 1;
    int encrypted = gui_has_encrypted_entries();
    if (wcscmp(argv[2], L"test") == 0) {
        int ok = gui_external_test_ok(encrypted ? G.password : NULL);
        LocalFree(argv);
        return PyLong_FromLong(ok ? 0 : 1);
    }
    if (wcscmp(argv[2], L"extract") != 0 || argc < 6) {
        LocalFree(argv);
        return PyLong_FromLong(-2);
    }
    wchar_t *dest_full = vf_full_path(argv[5]);
    if (!dest_full) { LocalFree(argv); return PyLong_FromLong(-1); }
    if (!vf_mkdirs(dest_full)) {
        vf_err("错误: 无法创建解压目标文件夹\n");
        free(dest_full);
        LocalFree(argv);
        return PyLong_FromLong(-1);
    }
    int selected_only = 0;
    if (argc >= 7) {
        wchar_t ep[4096];
        wcsncpy(ep, argv[6], 4095);
        ep[4095] = 0;
        for (wchar_t *p = ep; *p; p++) if (*p == L'\\') *p = L'/';
        size_t l = wcslen(ep);
        while (l > 0 && ep[l - 1] == L'/') ep[--l] = 0;
        wchar_t *last = wcsrchr(ep, L'/');
        if (last) {
            *last = 0;
            wcscpy(G.prefix, ep);
            wcsncat(G.prefix, L"/", 4095 - wcslen(G.prefix));
            gui_rebuild_rows();
            const wchar_t *nm = last + 1;
            for (int r = 0; r < G.row_count; r++) {
                if (_wcsicmp(G.rows[r].name, nm) == 0) {
                    gui_select_row(r, 0, 0);
                    selected_only = 1;
                    break;
                }
            }
        }
    }
    int ok = gui_external_extract_to(dest_full, selected_only, encrypted ? G.password : NULL);
    free(dest_full);
    LocalFree(argv);
    return PyLong_FromLong(ok ? 0 : 1);
}

static PyObject *m_gui_selftest_encrypt(PyObject *self, PyObject *args)
{
    (void)self;
    long long a = 0, b = 0;
    if (!PyArg_ParseTuple(args, "LL", &a, &b)) return NULL;
    int argc = 0;
    LPWSTR *argv = vf_get_argv(&argc);
    if (!argv) return PyLong_FromLong(-2);
    if (argc < 7) {
        vf_err("用法: --gui-selftest-encrypt <zip|7z> <target> <password> <cwd> <name> [name...]\n");
        LocalFree(argv);
        return PyLong_FromLong(-2);
    }
    int is_zip = wcscmp(argv[2], L"zip") == 0;
    if (!is_zip && wcscmp(argv[2], L"7z") != 0) {
        LocalFree(argv);
        return PyLong_FromLong(-2);
    }
    wchar_t *target = vf_full_path(argv[3]);
    if (!target) { LocalFree(argv); return PyLong_FromLong(-1); }
    wchar_t *names[4096];
    int n = 0;
    for (int i = 6; i < argc && n < 4096; i++) names[n++] = argv[i];
    vf_last_error_msg[0] = 0;
    int result = gui_encrypt_compress_run(target, is_zip, argv[5],
                                          (const wchar_t *const *)names, n, argv[4]);
    free(target);
    LocalFree(argv);
    return PyLong_FromLong(result == 1 ? 0 : (result == 2 ? 2 : 1));
}

static PyObject *m_gui_selftest_edit(PyObject *self, PyObject *pyargs)
{
    (void)self;
    long long a = 0, b = 0;
    if (!PyArg_ParseTuple(pyargs, "LL", &a, &b)) return NULL;
    int argc = 0;
    LPWSTR *argv = vf_get_argv(&argc);
    if (!argv) return PyLong_FromLong(-2);
    if (argc < 6) {
        vf_err("用法: --gui-selftest-edit <rename|delete> <archive> <password|-> <entry> [newentry...]\n");
        LocalFree(argv);
        return PyLong_FromLong(-2);
    }
    int is_rename = wcscmp(argv[2], L"rename") == 0;
    int is_delete = wcscmp(argv[2], L"delete") == 0;
    if (!is_rename && !is_delete) { LocalFree(argv); return PyLong_FromLong(-2); }
    if (is_rename && argc < 7) { LocalFree(argv); return PyLong_FromLong(-2); }
    memset(&G, 0, sizeof(G));
    G.hot_btn = -1;
    G.hot_row = -1;
    G.hot_crumb = -1;
    vf_last_error_msg[0] = 0;
    int has_password = wcscmp(argv[4], L"-") != 0;
    if (has_password) {
        wcsncpy(G.password, argv[4], 255);
        G.password[255] = 0;
        G.password_cached = 1;
    }
    gui_load_archive_path(argv[3]);
    if (!G.has_archive) { LocalFree(argv); return PyLong_FromLong(-1); }
    if (has_password) {
        wcsncpy(G.password, argv[4], 255);
        G.password[255] = 0;
        G.password_cached = 1;
    }
    int encrypted = gui_has_encrypted_entries();
    wchar_t saved_path[4096];
    wcscpy(saved_path, G.archive_path);
    wchar_t args[32768];
    wcscpy(args, is_rename ? L"rn -y -sccUTF-8" : L"d -y -sccUTF-8");
    int argok = 1;
    const wchar_t *ts = gui_7za_type_switch();
    if (ts && !gui_7z_append_arg(args, 32768, ts)) argok = 0;
    if (encrypted) {
        wchar_t pwopt[320];
        _snwprintf(pwopt, 320, L"-p%ls", G.password);
        pwopt[319] = 0;
        if (!gui_7z_append_arg(args, 32768, pwopt)) argok = 0;
        SecureZeroMemory(pwopt, sizeof(pwopt));
    }
    wchar_t temp_arc[4096];
    if (!argok || !gui_edit_temp_copy(saved_path, temp_arc, 4096)) {
        if (vf_last_error_msg[0]) gui_show_error();
        LocalFree(argv);
        return PyLong_FromLong(-1);
    }
    if (!gui_7z_append_arg(args, 32768, temp_arc)) argok = 0;
    int first_operand = 5;
    for (int i = first_operand; i < argc && argok; i++) {
        if (is_rename && i > 6) break;
        if (!gui_7z_append_arg(args, 32768, argv[i])) argok = 0;
    }
    if (!argok) {
        DeleteFileW(temp_arc);
        LocalFree(argv);
        return PyLong_FromLong(-1);
    }
    vf_close_archive(&G.ar);
    memset(&G.ar, 0, sizeof(G.ar));
    char *out = NULL;
    DWORD ec = 0;
    int ran = gui_run_7za_args(args, &out, &ec);
    free(out);
    int moved = 0;
    if (ran && ec == 0 &&
        MoveFileExW(temp_arc, saved_path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        moved = 1;
    else
        DeleteFileW(temp_arc);
    if (moved) {
        gui_load_archive_path(saved_path);
        if (G.has_archive && has_password) {
            wcsncpy(G.password, argv[4], 255);
            G.password[255] = 0;
            G.password_cached = 1;
        }
    }
    LocalFree(argv);
    return PyLong_FromLong(moved ? 0 : 1);
}

static PyObject *m_gui_selftest_add(PyObject *self, PyObject *pyargs)
{
    (void)self;
    long long a = 0, b = 0;
    if (!PyArg_ParseTuple(pyargs, "LL", &a, &b)) return NULL;
    int argc = 0;
    LPWSTR *argv = vf_get_argv(&argc);
    if (!argv) return PyLong_FromLong(-2);
    if (argc < 5) {
        vf_err("用法: --gui-selftest-add <archive> <password|-> <input>...\n");
        LocalFree(argv);
        return PyLong_FromLong(-2);
    }
    memset(&G, 0, sizeof(G));
    G.hot_btn = -1;
    G.hot_row = -1;
    G.hot_crumb = -1;
    vf_last_error_msg[0] = 0;
    int has_password = wcscmp(argv[3], L"-") != 0;
    if (has_password) {
        wcsncpy(G.password, argv[3], 255);
        G.password[255] = 0;
        G.password_cached = 1;
    }
    gui_load_archive_path(argv[2]);
    if (!G.has_archive) { LocalFree(argv); return PyLong_FromLong(-1); }
    if (has_password) {
        wcsncpy(G.password, argv[3], 255);
        G.password[255] = 0;
        G.password_cached = 1;
    }
    int result = gui_add_inputs_via_7za(&argv[4], argc - 4);
    LocalFree(argv);
    return PyLong_FromLong(result == 1 ? 0 : 1);
}

static PyObject *m_gui_selftest_textpreview(PyObject *self, PyObject *pyargs)
{
    (void)self;
    long long a = 0, b = 0;
    if (!PyArg_ParseTuple(pyargs, "LL", &a, &b)) return NULL;
    int argc = 0;
    LPWSTR *argv = vf_get_argv(&argc);
    if (!argv) return PyLong_FromLong(-2);
    if (argc < 4) {
        vf_err("用法: --gui-selftest-textpreview <input-text-file> <output-utf8-file>\n");
        LocalFree(argv);
        return PyLong_FromLong(-2);
    }
    if (!gui_is_text_preview_ext(argv[2])) {
        LocalFree(argv);
        return PyLong_FromLong(2);
    }
    wchar_t *text = gui_read_text_preview_file(argv[2]);
    if (!text) { LocalFree(argv); return PyLong_FromLong(-1); }
    int need = WideCharToMultiByte(CP_UTF8, 0, text, (int)wcslen(text), NULL, 0, NULL, NULL);
    int ok = 0;
    if (need > 0) {
        char *utf8 = (char *)malloc((size_t)need);
        if (utf8) {
            WideCharToMultiByte(CP_UTF8, 0, text, (int)wcslen(text), utf8, need, NULL, NULL);
            HANDLE h = CreateFileW(argv[3], GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
            if (h != INVALID_HANDLE_VALUE) {
                DWORD written = 0;
                ok = WriteFile(h, utf8, (DWORD)need, &written, NULL) && written == (DWORD)need;
                CloseHandle(h);
            }
            free(utf8);
        }
    }
    free(text);
    LocalFree(argv);
    return PyLong_FromLong(ok ? 0 : -1);
}

static PyObject *m_gui_selftest_imagepreview(PyObject *self, PyObject *pyargs)
{
    (void)self;
    long long a = 0, b = 0;
    if (!PyArg_ParseTuple(pyargs, "LL", &a, &b)) return NULL;
    int argc = 0;
    LPWSTR *argv = vf_get_argv(&argc);
    if (!argv) return PyLong_FromLong(-2);
    if (argc < 3) {
        vf_err("用法: --gui-selftest-imagepreview <image-file>\n");
        LocalFree(argv);
        return PyLong_FromLong(-2);
    }
    if (!gui_is_image_preview_ext(argv[2])) {
        LocalFree(argv);
        return PyLong_FromLong(2);
    }
    gui_init_gdiplus();
    VfgImage *img = NULL;
    if (!G.gp_ready || GdipCreateBitmapFromFile(argv[2], &img) != 0 || !img) {
        LocalFree(argv);
        return PyLong_FromLong(1);
    }
    HBITMAP hb = NULL;
    int ok = 0;
    if (GdipCreateHBITMAPFromBitmap(img, &hb, 0xFFFFFFFF) == 0 && hb) {
        BITMAP bm;
        if (GetObjectW(hb, sizeof(bm), &bm) && bm.bmWidth > 0 && bm.bmHeight > 0) ok = 1;
        DeleteObject(hb);
    }
    GdipDisposeImage(img);
    LocalFree(argv);
    return PyLong_FromLong(ok ? 0 : 1);
}

static PyObject *m_gui_selftest_quick(PyObject *self, PyObject *pyargs)
{
    (void)self;
    long long a = 0, b = 0;
    if (!PyArg_ParseTuple(pyargs, "LL", &a, &b)) return NULL;
    int argc = 0;
    LPWSTR *argv = vf_get_argv(&argc);
    if (!argv) return PyLong_FromLong(-2);
    if (argc < 4) {
        vf_err("用法: --gui-selftest-quick <archive> <0|1> [autoclose]\n");
        LocalFree(argv);
        return PyLong_FromLong(-2);
    }
    memset(&G, 0, sizeof(G));
    G.cli_mode = 1;
    G.hot_btn = -1;
    G.hot_row = -1;
    G.hot_crumb = -1;
    vf_io_pump = gui_io_pump_cb;
    gui_load_archive_path(argv[2]);
    if (!G.has_archive) {
        LocalFree(argv);
        return PyLong_FromLong(-1);
    }
    int mode = _wtoi(argv[3]);
    int check_autoclose = (argc >= 5 && wcscmp(argv[4], L"autoclose") == 0);
    if (check_autoclose) G.auto_close_quick = 1;
    gui_quick_extract(0, mode);
    if (check_autoclose) {
        int pending = G.close_after_toast;
        int toast = G.toast_until > 0 && G.toast_text[0] != 0;
        vf_out("auto_close_pending=%d toast=%d\n", pending, toast);
        LocalFree(argv);
        return PyLong_FromLong((pending && toast) ? 0 : 1);
    }
    LocalFree(argv);
    return PyLong_FromLong(0);
}

static PyObject *m_gui_selftest_comment(PyObject *self, PyObject *pyargs)
{
    (void)self;
    long long a = 0, b = 0;
    if (!PyArg_ParseTuple(pyargs, "LL", &a, &b)) return NULL;
    int argc = 0;
    LPWSTR *argv = vf_get_argv(&argc);
    if (!argv) return PyLong_FromLong(-2);
    if (argc < 4) {
        vf_err("用法: --gui-selftest-comment <archive.zip> <comment|->\n");
        LocalFree(argv);
        return PyLong_FromLong(-2);
    }
    memset(&G, 0, sizeof(G));
    G.cli_mode = 1;
    G.hot_btn = -1;
    G.hot_row = -1;
    G.hot_crumb = -1;
    gui_load_archive_path(argv[2]);
    if (!G.has_archive || G.external) {
        LocalFree(argv);
        return PyLong_FromLong(-1);
    }
    wchar_t path[4096];
    wcsncpy(path, G.archive_path, 4095);
    path[4095] = 0;
    const wchar_t *newc = (wcscmp(argv[3], L"-") == 0) ? L"" : argv[3];
    gui_cleanup_archive_state();
    vf_last_error_msg[0] = 0;
    int ok = gui_zip_write_comment(path, newc);
    if (ok) {
        gui_load_archive_path(path);
        if (!G.has_archive) ok = 0;
    } else {
        gui_show_error();
    }
    LocalFree(argv);
    return PyLong_FromLong(ok ? 0 : 1);
}

static PyObject *m_gui_selftest_drag(PyObject *self, PyObject *pyargs)
{
    (void)self;
    long long a = 0, b = 0;
    if (!PyArg_ParseTuple(pyargs, "LL", &a, &b)) return NULL;
    int argc = 0;
    LPWSTR *argv = vf_get_argv(&argc);
    if (!argv) return PyLong_FromLong(-2);
    if (argc < 4) {
        vf_err("用法: --gui-selftest-drag <archive> <entry>\n");
        LocalFree(argv);
        return PyLong_FromLong(-2);
    }
    memset(&G, 0, sizeof(G));
    G.cli_mode = 1;
    G.hot_btn = -1;
    G.hot_row = -1;
    G.hot_crumb = -1;
    vf_io_pump = gui_io_pump_cb;
    gui_load_archive_path(argv[2]);
    if (!G.has_archive) {
        LocalFree(argv);
        return PyLong_FromLong(-1);
    }
    wchar_t ep[4096];
    wcsncpy(ep, argv[3], 4095);
    ep[4095] = 0;
    for (wchar_t *p = ep; *p; p++) if (*p == L'\\') *p = L'/';
    size_t el = wcslen(ep);
    while (el > 0 && ep[el - 1] == L'/') ep[--el] = 0;
    wchar_t *last = wcsrchr(ep, L'/');
    const wchar_t *nm = ep;
    if (last) {
        *last = 0;
        wcsncpy(G.prefix, ep, 4095);
        G.prefix[4095] = 0;
        wcsncat(G.prefix, L"/", 4095 - wcslen(G.prefix));
        nm = last + 1;
    } else {
        G.prefix[0] = 0;
    }
    gui_rebuild_rows();
    int row = -1;
    for (int r = 0; r < G.row_count; r++) {
        if (_wcsicmp(G.rows[r].name, nm) == 0) { row = r; break; }
    }
    if (row < 0) {
        LocalFree(argv);
        return PyLong_FromLong(-2);
    }
    gui_select_row(row, 0, 0);
    wchar_t **paths = NULL;
    int count = 0;
    int ok = gui_prepare_drag_paths(&paths, &count);
    if (!ok || count <= 0) {
        LocalFree(argv);
        return PyLong_FromLong(1);
    }
    int all_exist = 1;
    for (int i = 0; i < count; i++)
        if (GetFileAttributesW(paths[i]) == INVALID_FILE_ATTRIBUTES) all_exist = 0;
    HGLOBAL h = gui_build_hdrop(paths, count);
    VfDataObject *d = (VfDataObject *)calloc(1, sizeof(VfDataObject));
    int ole_ok = 0;
    if (h && d) {
        d->iface.lpVtbl = &VfDataObjectVtbl;
        d->ref = 1;
        d->hDrop = h;
        d->cfEffect = RegisterClipboardFormatW(L"Preferred DropEffect");
        FORMATETC fe;
        memset(&fe, 0, sizeof(fe));
        fe.cfFormat = CF_HDROP;
        fe.dwAspect = DVASPECT_CONTENT;
        fe.lindex = -1;
        fe.tymed = TYMED_HGLOBAL;
        if (d->iface.lpVtbl->QueryGetData(&d->iface, &fe) == S_OK) {
            STGMEDIUM med;
            memset(&med, 0, sizeof(med));
            if (d->iface.lpVtbl->GetData(&d->iface, &fe, &med) == S_OK) {
                DROPFILES *df = (DROPFILES *)GlobalLock(med.hGlobal);
                if (df) {
                    wchar_t *dp = (wchar_t *)((BYTE *)df + df->pFiles);
                    if (df->fWide && dp[0] && _wcsicmp(dp, paths[0]) == 0) ole_ok = 1;
                    GlobalUnlock(med.hGlobal);
                }
                ReleaseStgMedium(&med);
            }
        }
        d->iface.lpVtbl->Release(&d->iface);
    } else {
        if (h) GlobalFree(h);
        free(d);
    }
    int lazy_ok = 0;
    VfDataObject *lz = (VfDataObject *)calloc(1, sizeof(VfDataObject));
    if (lz) {
        lz->iface.lpVtbl = &VfDataObjectVtbl;
        lz->ref = 1;
        lz->lazy = 1;
        lz->cfEffect = RegisterClipboardFormatW(L"Preferred DropEffect");
        FORMATETC lfe;
        memset(&lfe, 0, sizeof(lfe));
        lfe.cfFormat = CF_HDROP;
        lfe.dwAspect = DVASPECT_CONTENT;
        lfe.lindex = -1;
        lfe.tymed = TYMED_HGLOBAL;
        if (lz->iface.lpVtbl->QueryGetData(&lz->iface, &lfe) == S_OK) {
            STGMEDIUM med;
            memset(&med, 0, sizeof(med));
            if (lz->iface.lpVtbl->GetData(&lz->iface, &lfe, &med) == S_OK) {
                DROPFILES *df = (DROPFILES *)GlobalLock(med.hGlobal);
                if (df) {
                    wchar_t *dp = (wchar_t *)((BYTE *)df + df->pFiles);
                    if (df->fWide && dp[0] && GetFileAttributesW(dp) != INVALID_FILE_ATTRIBUTES)
                        lazy_ok = 1;
                    GlobalUnlock(med.hGlobal);
                }
                ReleaseStgMedium(&med);
            }
        }
        lz->iface.lpVtbl->Release(&lz->iface);
    }
    vf_out("drag_items=%d ole_ok=%d all_exist=%d lazy_ok=%d\n", count, ole_ok, all_exist, lazy_ok);
    for (int i = 0; i < count; i++) free(paths[i]);
    free(paths);
    LocalFree(argv);
    return PyLong_FromLong((all_exist && ole_ok && lazy_ok) ? 0 : 1);
}

static int gui_cli_parse_archive_args(LPWSTR *argv, int argc, wchar_t **archive,
                                      wchar_t **dest, wchar_t **password)
{
    *archive = NULL;
    *dest = NULL;
    *password = NULL;
    int seen = 0;
    for (int i = 2; i < argc; i++) {
        const wchar_t *a = argv[i];
        if (wcscmp(a, L"-p") == 0 && i + 1 < argc) {
            if (!*password) *password = argv[++i];
            else i++;
            continue;
        }
        if (wcsncmp(a, L"-p", 2) == 0) {
            if (!*password) *password = (wchar_t *)(a + 2);
            continue;
        }
        if (wcscmp(a, L"-f") == 0 || wcscmp(a, L"--force") == 0 ||
            wcscmp(a, L"-q") == 0 || wcscmp(a, L"--quiet") == 0) continue;
        if (a[0] == L'-') continue;
        if (!seen) { *archive = (wchar_t *)a; seen = 1; }
        else if (!*dest) { *dest = (wchar_t *)a; }
    }
    return seen;
}

static PyObject *m_cmd_external_candidate(PyObject *self, PyObject *args)
{
    (void)self; (void)args;
    int argc = 0;
    LPWSTR *argv = vf_get_argv(&argc);
    if (!argv) return PyLong_FromLong(0);
    int candidate = 0;
    wchar_t *archive = NULL, *dest = NULL, *password = NULL;
    if (gui_cli_parse_archive_args(argv, argc, &archive, &dest, &password) && archive) {
        int is_create = (wcscmp(argv[1], L"create") == 0 || wcscmp(argv[1], L"c") == 0 ||
                         wcscmp(argv[1], L"add") == 0);
        const wchar_t *dot = wcsrchr(archive, L'.');
        if (is_create) {
            if (dot && _wcsicmp(dot, L".7z") == 0) candidate = 1;
            else if (dot && _wcsicmp(dot, L".zip") == 0 && password) candidate = 1;
        } else if (gui_path_is_known_nonzip(archive) || gui_path_is_tar_candidate(archive)) {
            candidate = 1;
        } else if (password) {
            if (dot && _wcsicmp(dot, L".zip") == 0) candidate = 1;
        }
    }
    LocalFree(argv);
    return PyLong_FromLong(candidate);
}

static int gui_cli_external_create(LPWSTR *argv, int argc)
{
    wchar_t *archive = NULL, *password = NULL;
    wchar_t *inputs[4096];
    int ninputs = 0, seen = 0, level = 6, quiet = 0;
    for (int i = 2; i < argc; i++) {
        wchar_t *a = argv[i];
        if (wcscmp(a, L"-p") == 0 && i + 1 < argc) { password = argv[++i]; continue; }
        if (wcsncmp(a, L"-p", 2) == 0) { password = a + 2; continue; }
        if (wcscmp(a, L"-q") == 0 || wcscmp(a, L"--quiet") == 0) { quiet = 1; continue; }
        if (wcscmp(a, L"--store") == 0) { level = 0; continue; }
        if (wcscmp(a, L"--best") == 0) { level = 9; continue; }
        if (wcslen(a) == 2 && a[0] == L'-' && a[1] >= L'0' && a[1] <= L'9') {
            level = (int)(a[1] - L'0');
            continue;
        }
        if (a[0] == L'-') {
            char *u = vf_wide_to_utf8(a);
            vf_err("错误: create 未知选项 '%s'\n", u ? u : "?");
            free(u);
            return 2;
        }
        if (!seen) { archive = a; seen = 1; }
        else if (ninputs < 4096) inputs[ninputs++] = a;
    }
    if (!seen || ninputs == 0) {
        vf_err("错误: create 需要 <archive.zip|archive.7z> 和至少一个输入文件或目录\n");
        return 2;
    }
    const wchar_t *dot = wcsrchr(archive, L'.');
    int is_zip = dot && _wcsicmp(dot, L".zip") == 0;
    int is_7z = dot && _wcsicmp(dot, L".7z") == 0;
    if (!is_zip && !is_7z) {
        vf_err("错误: CLI create 的加密/7Z 路径只支持 .zip（带 -p）或 .7z\n");
        return 2;
    }
    wchar_t *archive_full = vf_full_path(archive);
    if (!archive_full) return 1;
    wcscpy(G.archive_path, archive_full);
    VfGather g;
    if (!gui_gather_inputs(&g, inputs, ninputs, L"")) {
        gui_show_error();
        free(archive_full);
        return 1;
    }
    size_t count = g.n;
    wchar_t stage[4096];
    if (!gui_make_stage_dir(stage, 4096)) {
        vf_gather_free(&g);
        free(archive_full);
        gui_show_error();
        return 1;
    }
    int ok = 1, canceled = 0;
    gui_begin_busy(L"正在准备创建归档…");
    for (size_t i = 0; i < g.n; i++) {
        if (G.cancel_requested) { canceled = 1; break; }
        if (!gui_stage_entry(stage, &g.v[i])) { ok = 0; break; }
        gui_pump_busy();
    }
    if (G.cancel_requested) canceled = 1;
    gui_end_busy();
    if (!ok || canceled) {
        gui_rmtree(stage);
        vf_gather_free(&g);
        free(archive_full);
        if (canceled) vf_err("已取消创建归档\n");
        else if (vf_last_error_msg[0]) gui_show_error();
        return canceled ? 2 : 1;
    }
    wchar_t temp_arc[4096];
    _snwprintf(temp_arc, 4096, L"%ls.vefurl-tmp", archive_full);
    temp_arc[4095] = 0;
    DeleteFileW(temp_arc);
    wchar_t args[32768];
    wcscpy(args, L"a -y -sccUTF-8");
    int argok = 1;
    if (!gui_7z_append_arg(args, 32768, is_zip ? L"-tzip" : L"-t7z")) argok = 0;
    wchar_t levelopt[32];
    _snwprintf(levelopt, 32, L"-mx=%d", level);
    if (!gui_7z_append_arg(args, 32768, levelopt)) argok = 0;
    if (is_zip && password && password[0]) {
        if (!gui_7z_append_arg(args, 32768, L"-mem=AES256")) argok = 0;
    }
    if (password && password[0]) {
        wchar_t pwopt[320];
        _snwprintf(pwopt, 320, L"-p%ls", password);
        pwopt[319] = 0;
        if (!gui_7z_append_arg(args, 32768, pwopt)) argok = 0;
        SecureZeroMemory(pwopt, sizeof(pwopt));
    }
    if (is_7z && password && password[0]) {
        if (!gui_7z_append_arg(args, 32768, L"-mhe=on")) argok = 0;
    }
    if (!gui_7z_append_arg(args, 32768, temp_arc) ||
        !gui_7z_append_arg(args, 32768, L"*"))
        argok = 0;
    if (!argok) {
        gui_rmtree(stage);
        vf_gather_free(&g);
        free(archive_full);
        vf_err("错误: 路径或密码包含不支持的字符，无法创建归档\n");
        return 1;
    }
    vf_last_error_msg[0] = 0;
    gui_begin_busy(L"正在通过 7-Zip 创建归档…");
    char *out = NULL;
    DWORD ec = 0;
    int ran = gui_run_7za_args_ex(args, stage, &out, &ec);
    canceled = G.cancel_requested;
    gui_end_busy();
    free(out);
    int moved = 0;
    if (!canceled && ran && ec == 0) {
        if (MoveFileExW(temp_arc, archive_full, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) moved = 1;
        else vf_err("错误: 无法写入归档文件（系统错误 %lu）\n", GetLastError());
    } else if (!canceled && ran && ec != 0) {
        vf_err("错误: 7za 创建归档失败（退出码 %lu）\n", (unsigned long)ec);
    } else if (canceled) {
        vf_err("已取消创建归档\n");
    }
    if (!moved) DeleteFileW(temp_arc);
    gui_rmtree(stage);
    vf_gather_free(&g);
    if (moved) {
        if (!quiet) {
            char *u = vf_u8_alloc(archive_full);
            vf_out("已创建归档: %s（%llu 个条目，%s）\n", u ? u : "",
                   (unsigned long long)count, password && password[0] ? "AES-256" : "未加密");
            free(u);
        }
        free(archive_full);
        return 0;
    }
    if (vf_last_error_msg[0]) gui_show_error();
    free(archive_full);
    return canceled ? 2 : 1;
}

static PyObject *m_cmd_external(PyObject *self, PyObject *args)
{
    (void)self; (void)args;
    int argc = 0;
    LPWSTR *argv = vf_get_argv(&argc);
    if (!argv) return PyLong_FromLong(1);
    wchar_t *archive = NULL, *dest_arg = NULL, *password = NULL;
    if (!gui_cli_parse_archive_args(argv, argc, &archive, &dest_arg, &password) || !archive) {
        vf_err("用法: vefurl_cli <list|info|test|extract> <archive> [destination] [-p<password>] [-f] [-q]\n");
        LocalFree(argv);
        return PyLong_FromLong(1);
    }
    memset(&G, 0, sizeof(G));
    G.cli_mode = 1;
    G.hot_btn = -1;
    G.hot_row = -1;
    G.hot_crumb = -1;
    const wchar_t *cmd = argv[1];
    if (wcscmp(cmd, L"create") == 0 || wcscmp(cmd, L"c") == 0 || wcscmp(cmd, L"add") == 0) {
        int code = gui_cli_external_create(argv, argc);
        LocalFree(argv);
        return PyLong_FromLong(code);
    }
    if (password) {
        wcsncpy(G.password, password, 255);
        G.password[255] = 0;
        G.password_cached = 1;
    }
    vf_last_error_msg[0] = 0;
    gui_load_archive_path(archive);
    if (!G.has_archive) {
        LocalFree(argv);
        return PyLong_FromLong(1);
    }
    if (password) {
        wcsncpy(G.password, password, 255);
        G.password[255] = 0;
        G.password_cached = 1;
    }
    int ret = 1;
    if (wcscmp(cmd, L"list") == 0 || wcscmp(cmd, L"l") == 0 || wcscmp(cmd, L"ls") == 0) {
        vf_out("归档: %s\n", "");
        char *au = vf_u8_alloc(archive);
        if (au) { vf_out("%s\n", au); free(au); }
        vf_out("    Length  Method   Name\n");
        for (int i = 0; i < G.entry_count; i++) {
            VfGuiEntry *e = &G.entries[i];
            char *u = vf_u8_alloc(e->path);
            char *m = vf_u8_alloc(e->is_dir ? L"Dir" : e->method_label);
            if (u) vf_out("%10llu  %-8s %s\n", (unsigned long long)e->size, m ? m : "-", u);
            free(u); free(m);
        }
        ret = 0;
    } else if (wcscmp(cmd, L"info") == 0 || wcscmp(cmd, L"i") == 0) {
        int files = 0, dirs = 0;
        uint64_t total = 0, comp = 0;
        for (int i = 0; i < G.entry_count; i++) {
            if (G.entries[i].is_dir) dirs++; else files++;
            total += G.entries[i].size;
            comp += G.entries[i].comp;
        }
        vf_out("归档: %s\n", "");
        char *au = vf_u8_alloc(archive);
        if (au) { vf_out("%s\n", au); free(au); }
        vf_out("条目: %d (文件 %d, 目录 %d)\n原始大小: %llu 字节\n压缩后大小: %llu 字节\n",
               files + dirs, files, dirs, (unsigned long long)total, (unsigned long long)comp);
        ret = 0;
    } else if (wcscmp(cmd, L"test") == 0 || wcscmp(cmd, L"t") == 0) {
        int ok = G.tar_backend ? gui_tar_test_ok()
                               : gui_external_test_ok(password ? G.password : NULL);
        if (ok) {
            int files = 0;
            for (int i = 0; i < G.entry_count; i++) if (!G.entries[i].is_dir) files++;
            vf_out("测试通过: %d 个文件（%s）\n", files,
                   G.tar_backend ? "bsdtar" : "7-Zip");
            ret = 0;
        } else {
            ret = 1;
        }
    } else if (wcscmp(cmd, L"extract") == 0 || wcscmp(cmd, L"x") == 0 || wcscmp(cmd, L"unzip") == 0) {
        wchar_t default_dest[4096];
        wcsncpy(default_dest, archive, 4095);
        default_dest[4095] = 0;
        wchar_t *dot = wcsrchr(default_dest, L'.');
        wchar_t *slash = wcsrchr(default_dest, L'\\');
        if (dot && (!slash || dot > slash)) *dot = 0;
        const wchar_t *dest = dest_arg ? dest_arg : default_dest;
        wchar_t *dest_full = vf_full_path(dest);
        if (!dest_full) { LocalFree(argv); return PyLong_FromLong(1); }
        if (!vf_mkdirs(dest_full)) {
            char *u = vf_u8_alloc(dest_full);
            vf_err("错误: 无法创建解压目标文件夹: %s\n", u ? u : "");
            free(u); free(dest_full); LocalFree(argv);
            return PyLong_FromLong(1);
        }
        int ok = G.tar_backend ? gui_tar_extract_to(dest_full, 0)
                               : gui_external_extract_to(dest_full, 0, password ? G.password : NULL);
        if (ok == 1) {
            char *u = vf_u8_alloc(dest_full);
            vf_out("已解压到 %s\n", u ? u : "");
            free(u);
            ret = 0;
        } else {
            ret = 1;
        }
        free(dest_full);
    } else {
        vf_err("错误: 外部归档只支持 list / info / test / extract\n");
    }
    LocalFree(argv);
    return PyLong_FromLong(ret);
}
