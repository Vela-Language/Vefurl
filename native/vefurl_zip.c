/*
 * Vefurl - native ZIP bridge.
 *
 * Vela shell (vefurl.vl) dispatches the command; this thin C bridge parses the
 * Unicode command line with CommandLineToArgvW and performs ZIP operations
 * using the statically linked miniz library. No external ZIP runtime is needed.
 */
#define PY_SSIZE_T_CLEAN
#include <Python.h>

#include <windows.h>
#include <shellapi.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>
#include <errno.h>
#include <ole2.h>
#include <shlobj.h>

#include "miniz.h"

#define VF_VERSION "0.27.1"
#define VF_MAX_ENTRIES 2000000

/* Last formatted diagnostic, used by the GUI to surface native errors. */
static char vf_last_error_msg[2048] = "";
/* GUI progress/cancel hooks; NULL in CLI builds. */
static void (*vf_io_pump)(void) = NULL;
static volatile int vf_io_cancel = 0;

/* ------------------------------------------------------------------ */
/* Console output (Unicode console or UTF-8 when redirected)          */
/* ------------------------------------------------------------------ */

static void vf_write_handle(HANDLE h, const char *utf8, size_t len)
{
    if (!h || h == INVALID_HANDLE_VALUE || len == 0)
        return;
    DWORD mode = 0;
    if (GetConsoleMode(h, &mode)) {
        int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8, (int)len, NULL, 0);
        if (wlen <= 0)
            return;
        wchar_t *w = (wchar_t *)malloc((size_t)wlen * sizeof(wchar_t));
        if (!w)
            return;
        MultiByteToWideChar(CP_UTF8, 0, utf8, (int)len, w, wlen);
        int off = 0;
        while (off < wlen) {
            DWORD chunk = (DWORD)(wlen - off);
            if (chunk > 8192) chunk = 8192;
            DWORD written = 0;
            if (!WriteConsoleW(h, w + off, chunk, &written, NULL) || written == 0)
                break;
            off += (int)written;
        }
        free(w);
    } else {
        size_t off = 0;
        while (off < len) {
            size_t rest = len - off;
            DWORD chunk = (DWORD)(rest > 0x100000 ? 0x100000 : rest);
            DWORD written = 0;
            if (!WriteFile(h, utf8 + off, chunk, &written, NULL) || written == 0)
                break;
            off += written;
        }
    }
}

static void vf_outv(HANDLE h, const char *fmt, va_list ap)
{
    char stackbuf[4096];
    int n = vsnprintf(stackbuf, sizeof(stackbuf), fmt, ap);
    if (n < 0)
        return;
    if ((size_t)n < sizeof(stackbuf)) {
        vf_write_handle(h, stackbuf, (size_t)n);
    } else {
        char *big = (char *)malloc((size_t)n + 1);
        if (big) {
            vsnprintf(big, (size_t)n + 1, fmt, ap);
            vf_write_handle(h, big, (size_t)n);
            free(big);
        }
    }
}

static void vf_out(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vf_outv(GetStdHandle(STD_OUTPUT_HANDLE), fmt, ap);
    va_end(ap);
}

static void vf_err(const char *fmt, ...)
{
    va_list ap;
    va_list ap2;
    va_start(ap, fmt);
    va_copy(ap2, ap);
    vsnprintf(vf_last_error_msg, sizeof(vf_last_error_msg), fmt, ap2);
    va_end(ap2);
    vf_outv(GetStdHandle(STD_ERROR_HANDLE), fmt, ap);
    va_end(ap);
}

/* ------------------------------------------------------------------ */
/* Wide/UTF-8 helpers                                                  */
/* ------------------------------------------------------------------ */

static wchar_t *vf_utf8_to_wide(const char *s)
{
    if (!s)
        return NULL;
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s, -1, NULL, 0);
    if (n <= 0)
        return NULL;
    wchar_t *w = (wchar_t *)malloc((size_t)n * sizeof(wchar_t));
    if (!w)
        return NULL;
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s, -1, w, n)) {
        free(w);
        return NULL;
    }
    return w;
}

static char *vf_wide_to_utf8(const wchar_t *w)
{
    if (!w)
        return NULL;
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
    if (n <= 0)
        return NULL;
    char *s = (char *)malloc((size_t)n);
    if (!s)
        return NULL;
    if (!WideCharToMultiByte(CP_UTF8, 0, w, -1, s, n, NULL, NULL)) {
        free(s);
        return NULL;
    }
    return s;
}

static wchar_t *vf_dup_w(const wchar_t *s)
{
    size_t n = wcslen(s) + 1;
    wchar_t *d = (wchar_t *)malloc(n * sizeof(wchar_t));
    if (d)
        memcpy(d, s, n * sizeof(wchar_t));
    return d;
}

static char *vf_dup_a(const char *s)
{
    size_t n = strlen(s) + 1;
    char *d = (char *)malloc(n);
    if (d)
        memcpy(d, s, n);
    return d;
}

static char *vf_u8_alloc(const wchar_t *w)
{
    char *u = vf_wide_to_utf8(w);
    return u ? u : vf_dup_a("(?)");
}

/* A UTF-8 entry name is valid UTF-8; otherwise legacy ZIPs are assumed to use
 * the active Windows ANSI code page (same fallback as Vela's argv bridge). */
static char *vf_entry_display_name(const char *raw)
{
    wchar_t *w = vf_utf8_to_wide(raw);
    if (!w) {
        int n = MultiByteToWideChar(CP_ACP, 0, raw, -1, NULL, 0);
        if (n > 0) {
            w = (wchar_t *)malloc((size_t)n * sizeof(wchar_t));
            if (w && MultiByteToWideChar(CP_ACP, 0, raw, -1, w, n)) {
                char *u = vf_wide_to_utf8(w);
                free(w);
                if (u)
                    return u;
            } else {
                free(w);
                w = NULL;
            }
        }
    }
    if (w) {
        char *u = vf_wide_to_utf8(w);
        free(w);
        if (u)
            return u;
    }
    /* Last resort: escape invalid bytes so listing never produces broken UTF-8. */
    size_t len = strlen(raw);
    char *out = (char *)malloc(len * 3 + 1);
    if (!out)
        return NULL;
    char *p = out;
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)raw[i];
        if (c < 0x20 || c >= 0x7F) {
            *p++ = '\\'; *p++ = 'x';
            static const char hex[] = "0123456789ABCDEF";
            *p++ = hex[(c >> 4) & 0xF];
            *p++ = hex[c & 0xF];
        } else {
            *p++ = (char)c;
        }
    }
    *p = 0;
    return out;
}

static wchar_t *vf_entry_wide_name(const char *raw)
{
    wchar_t *w = vf_utf8_to_wide(raw);
    if (w)
        return w;
    int n = MultiByteToWideChar(CP_ACP, 0, raw, -1, NULL, 0);
    if (n <= 0)
        return NULL;
    w = (wchar_t *)malloc((size_t)n * sizeof(wchar_t));
    if (!w)
        return NULL;
    if (!MultiByteToWideChar(CP_ACP, 0, raw, -1, w, n)) {
        free(w);
        return NULL;
    }
    return w;
}

static wchar_t *vf_full_path(const wchar_t *in)
{
    if (!in || !in[0])
        return NULL;
    DWORD need = GetFullPathNameW(in, 0, NULL, NULL);
    if (need == 0)
        return NULL;
    wchar_t *buf = (wchar_t *)malloc(((size_t)need + 1) * sizeof(wchar_t));
    if (!buf)
        return NULL;
    DWORD got = GetFullPathNameW(in, need + 1, buf, NULL);
    if (got == 0 || got > need) {
        free(buf);
        return NULL;
    }
    return buf;
}

static int vf_is_absolute_w(const wchar_t *p)
{
    if (!p)
        return 0;
    if (p[0] == L'\\' || p[0] == L'/')
        return 1;
    return iswalpha(p[0]) && p[1] == L':';
}

static const wchar_t *vf_basename_w(const wchar_t *p)
{
    const wchar_t *last = p;
    for (const wchar_t *q = p; *q; q++) {
        if (*q == L'\\' || *q == L'/')
            last = q + 1;
    }
    return last;
}

static int vf_ensure_parent_dirs(const wchar_t *file_path);

static int vf_mkdirs(const wchar_t *path)
{
    size_t len = wcslen(path);
    if (len == 0)
        return 0;
    wchar_t *tmp = vf_dup_w(path);
    if (!tmp)
        return 0;
    for (size_t i = 1; i < len; i++) {
        if (tmp[i] == L'\\' || tmp[i] == L'/') {
            wchar_t saved = tmp[i];
            tmp[i] = 0;
            if (tmp[1] == L':' && i == 2) {
                tmp[i] = saved;
                continue;
            }
            DWORD attrs = GetFileAttributesW(tmp);
            if (attrs == INVALID_FILE_ATTRIBUTES) {
                if (!CreateDirectoryW(tmp, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) {
                    free(tmp);
                    return 0;
                }
            } else if (!(attrs & FILE_ATTRIBUTE_DIRECTORY)) {
                free(tmp);
                return 0;
            }
            tmp[i] = saved;
        }
    }
    DWORD attrs = GetFileAttributesW(tmp);
    if (attrs == INVALID_FILE_ATTRIBUTES) {
        if (!CreateDirectoryW(tmp, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) {
            free(tmp);
            return 0;
        }
    } else if (!(attrs & FILE_ATTRIBUTE_DIRECTORY)) {
        free(tmp);
        return 0;
    }
    free(tmp);
    return 1;
}

static int vf_ensure_parent_dirs(const wchar_t *file_path)
{
    wchar_t *tmp = vf_dup_w(file_path);
    if (!tmp)
        return 0;
    wchar_t *slash = wcsrchr(tmp, L'\\');
    wchar_t *slash2 = wcsrchr(tmp, L'/');
    if (slash2 > slash)
        slash = slash2;
    if (!slash) {
        free(tmp);
        return 0;
    }
    *slash = 0;
    int ok = vf_mkdirs(tmp);
    free(tmp);
    return ok;
}

static int vf_wide_is_reserved(const wchar_t *comp)
{
    wchar_t base[32];
    size_t n = 0;
    for (size_t i = 0; comp[i] && comp[i] != L'.' && n + 1 < sizeof(base) / sizeof(base[0]); i++)
        base[n++] = towupper(comp[i]);
    while (n > 0 && base[n - 1] == L' ')
        n--;
    base[n] = 0;
    if (wcscmp(base, L"CON") == 0 || wcscmp(base, L"PRN") == 0 ||
        wcscmp(base, L"AUX") == 0 || wcscmp(base, L"NUL") == 0)
        return 1;
    if (n == 4 && (wcsncmp(base, L"COM", 3) == 0 || wcsncmp(base, L"LPT", 3) == 0) &&
        base[3] >= L'1' && base[3] <= L'9')
        return 1;
    return 0;
}

/* Validate an archive entry name and produce a safe Windows relative path.
 * Rejects absolute paths, drive prefixes, ADS colons, "..", device names,
 * trailing dots/spaces and characters Windows cannot store. */
static int vf_sanitize_entry(const wchar_t *raw_name, int stat_is_dir, wchar_t **out_rel)
{
    if (!raw_name || !raw_name[0])
        return 0;
    wchar_t *work = vf_dup_w(raw_name);
    if (!work)
        return 0;
    size_t len = wcslen(work);
    int is_dir = stat_is_dir || (len > 0 && (work[len - 1] == L'/' || work[len - 1] == L'\\'));
    for (size_t i = 0; i < len; i++) {
        if (work[i] == L'/')
            work[i] = L'\\';
        else if (work[i] == L'\0')
            break;
    }
    /* remove trailing separators */
    while (len > 0 && work[len - 1] == L'\\')
        work[--len] = 0;
    if (len == 0) {
        free(work);
        return 0;
    }
    if (work[0] == L'\\' || work[0] == L'/' || (iswalpha(work[0]) && work[1] == L':')) {
        free(work);
        return 0;
    }
    for (size_t i = 0; i < len; i++) {
        wchar_t c = work[i];
        if (c == L':' || c == L'<' || c == L'>' || c == L'"' || c == L'|' || c == L'?' || c == L'*' || c < 0x20) {
            free(work);
            return 0;
        }
    }
    wchar_t *out = (wchar_t *)malloc((len + 1) * sizeof(wchar_t));
    if (!out) {
        free(work);
        return 0;
    }
    size_t outn = 0;
    wchar_t *p = work;
    while (*p) {
        while (*p == L'\\')
            p++;
        if (!*p)
            break;
        wchar_t *start = p;
        while (*p && *p != L'\\')
            p++;
        size_t clen = (size_t)(p - start);
        if (clen == 0)
            continue;
        if (clen == 1 && start[0] == L'.')
            continue;
        if ((clen == 2 && start[0] == L'.' && start[1] == L'.') ||
            (clen > 0 && (start[clen - 1] == L'.' || start[clen - 1] == L' ')) ||
            clen > 255) {
            free(work); free(out);
            return 0;
        }
        wchar_t saved = start[clen];
        start[clen] = 0;
        int reserved = vf_wide_is_reserved(start);
        start[clen] = saved;
        if (reserved) {
            free(work); free(out);
            return 0;
        }
        if (outn > 0)
            out[outn++] = L'\\';
        memcpy(out + outn, start, clen * sizeof(wchar_t));
        outn += clen;
        if (outn >= 32700) {
            free(work); free(out);
            return 0;
        }
    }
    if (outn == 0) {
        free(work); free(out);
        return 0;
    }
    out[outn] = 0;
    free(work);
    (void)is_dir;
    *out_rel = out;
    return 1;
}

/* ------------------------------------------------------------------ */
/* Argument helpers                                                    */
/* ------------------------------------------------------------------ */

static LPWSTR *vf_get_argv(int *argc_out)
{
    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) {
        vf_err("错误: 无法解析命令行参数\n");
        return NULL;
    }
    *argc_out = argc;
    return argv;
}

static int vf_streq_ci(const wchar_t *a, const wchar_t *b)
{
    return _wcsicmp(a, b) == 0;
}

/* ------------------------------------------------------------------ */
/* Archive reader wrapper                                              */
/* ------------------------------------------------------------------ */

typedef struct {
    mz_zip_archive zip;
    FILE *fp;
    uint64_t size;
    int opened;
} VfArchive;

static int vf_open_archive(const wchar_t *path, VfArchive *a)
{
    memset(a, 0, sizeof(*a));
    a->fp = _wfopen(path, L"rb");
    if (!a->fp) {
        vf_err("错误: 无法打开归档文件（检查文件是否存在、是否有读取权限）\n");
        return 0;
    }
    if (_fseeki64(a->fp, 0, SEEK_END) != 0) {
        vf_err("错误: 无法读取归档文件大小\n");
        fclose(a->fp);
        a->fp = NULL;
        return 0;
    }
    __int64 sz = _ftelli64(a->fp);
    if (sz < 0) {
        vf_err("错误: 无法读取归档文件大小\n");
        fclose(a->fp);
        a->fp = NULL;
        return 0;
    }
    _fseeki64(a->fp, 0, SEEK_SET);
    a->size = (uint64_t)sz;
    if (!mz_zip_reader_init_cfile(&a->zip, a->fp, a->size, 0)) {
        vf_err("错误: 不是有效的 ZIP 归档（%s）\n", mz_zip_get_error_string(a->zip.m_last_error));
        fclose(a->fp);
        a->fp = NULL;
        return 0;
    }
    a->opened = 1;
    return 1;
}

static void vf_close_archive(VfArchive *a)
{
    if (a->opened) {
        mz_zip_reader_end(&a->zip);
        a->opened = 0;
    }
    if (a->fp) {
        fclose(a->fp);
        a->fp = NULL;
    }
}

static char *vf_get_entry_name(mz_zip_archive *zip, mz_uint index)
{
    mz_uint need = mz_zip_reader_get_filename(zip, index, NULL, 0);
    if (need == 0)
        return NULL;
    char *buf = (char *)malloc((size_t)need + 1);
    if (!buf)
        return NULL;
    mz_uint got = mz_zip_reader_get_filename(zip, index, buf, need + 1);
    if (got == 0) {
        free(buf);
        return NULL;
    }
    buf[need] = 0;
    return buf;
}

static const char *vf_method_name(mz_uint16 method)
{
    switch (method) {
    case MZ_DEFLATED: return "Deflate";
    case 0: return "Store";
    default: return "Other";
    }
}

static void vf_zip_error_detail(mz_zip_archive *zip)
{
    if (zip->m_last_error)
        vf_err("（%s）", mz_zip_get_error_string(zip->m_last_error));
}

/* ------------------------------------------------------------------ */
/* Commands                                                            */
/* ------------------------------------------------------------------ */

static void vf_print_help(void)
{
    vf_out("Vefurl %s - 极致轻量的归档工具（Vela + miniz / 7za / bsdtar）\n\n", VF_VERSION);
    vf_out("图形界面: 不带参数运行 vefurl.exe，或 vefurl.exe <archive.zip>\n");
    vf_out("命令行:   使用 vefurl_cli.exe（本帮助即来自 CLI 构建）\n\n");
    vf_out("GUI 额外支持: 7Z / TAR / GZIP / BZIP2 / XZ / ZSTD / CAB（7Z/TAR 可添加、删除、重命名）；加密归档操作时输入密码。\n\n");
    vf_out("CLI 外部格式: list / info / test / extract 支持 7Z / TAR / GZIP / BZIP2 / XZ / ZSTD / CAB / RAR / ISO；\n");
    vf_out("              加密 ZIP 与外部 7Z 的 list / info / test / extract 可用 -p<password>；create 只创建未加密 ZIP。\n\n");
    vf_out("用法:\n");
    vf_out("  vefurl create  <archive.zip|archive.7z> <file|folder>... [-p<password>] [-0..-9] [-q]\n");
    vf_out("  vefurl extract <archive> [destination] [-p<password>] [-f|--force] [-q]\n");
    vf_out("  vefurl list    <archive> [-p<password>]\n");
    vf_out("  vefurl test    <archive> [-p<password>]\n");
    vf_out("  vefurl info    <archive> [-p<password>]\n");
    vf_out("  vefurl version | help\n\n");
    vf_out("命令别名: c=create  x=extract  l=list  t=test  i=info\n\n");
    vf_out("说明:\n");
    vf_out("  create   递归添加文件/目录；目录内相对路径与顶层目录名会被保留。\n");
    vf_out("           默认压缩级别 6；-0 仅存储，-9 最大压缩；-q 只输出摘要。\n");
    vf_out("           未加密 ZIP 由内建 miniz 创建；.7z 或带 -p 的 ZIP 由 7za 创建（ZIP 用 AES-256）。\n");
    vf_out("           带 -p 的 7Z 同时加 -mhe=on（加密文件名，打开/列出需要密码）。\n");
    vf_out("  extract  未指定 destination 时解压到归档旁的 <归档名>\\ 目录。\n");
    vf_out("           默认不覆盖已有文件，使用 -f 覆盖；拒绝 ..、绝对路径等越界条目。\n");
    vf_out("  list     列出条目、大小、压缩方式与名称。\n");
    vf_out("  test     逐个解压并校验 CRC-32。\n");
    vf_out("  info     显示条目数量、总大小与压缩率。\n\n");
    vf_out("外部格式说明: list/info/test/extract 对非 ZIP 自动分派到 7za (7Z/TAR/GZIP/BZIP2/XZ/ZSTD/CAB) 或\n");
    vf_out("              Windows bsdtar (RAR/ISO)；外部 extract 未指定目的地时去掉最后扩展名作为目录，\n");
    vf_out("              覆盖已有文件不询问；RAR/ISO 依赖 Windows 11 自带 tar.exe。\n");
    vf_out("限制: ZIP create 不支持加密；ZIP 条目仍仅支持 Store/Deflate、Deflate64/bzip2/LZMA 等只可解压；\n");
    vf_out("      不支持分卷 ZIP；ZIP64 读写由 miniz 处理（超大归档未实测）。\n");
}

static int vf_cmd_help(void)
{
    vf_print_help();
    return 0;
}

static int vf_cmd_version(void)
{
    vf_out("Vefurl %s\n", VF_VERSION);
    return 0;
}

static int vf_cmd_unknown(void)
{
    int argc = 0;
    LPWSTR *argv = vf_get_argv(&argc);
    if (argv) {
        if (argc > 1) {
            char *u = vf_wide_to_utf8(argv[1]);
            if (u) {
                vf_err("错误: 未知命令 '%s'\n\n", u);
                free(u);
            }
        }
        LocalFree(argv);
    } else {
        vf_err("错误: 未知命令\n\n");
    }
    vf_print_help();
    return 2;
}

typedef struct {
    int entries;
    int files;
    int dirs;
    int encrypted;
    int unsupported;
    uint64_t total_uncomp;
    uint64_t total_comp;
} VfSummary;

static void vf_accumulate(VfSummary *s, const mz_zip_archive_file_stat *st)
{
    s->entries++;
    if (st->m_is_directory)
        s->dirs++;
    else
        s->files++;
    s->total_uncomp += st->m_uncomp_size;
    s->total_comp += st->m_comp_size;
    if (st->m_is_encrypted)
        s->encrypted++;
    if (!st->m_is_supported && !st->m_is_directory && !st->m_is_encrypted)
        s->unsupported++;
}

static void vf_print_summary(const VfSummary *s)
{
    double ratio = s->total_uncomp > 0 ? 100.0 * (double)s->total_comp / (double)s->total_uncomp : 0.0;
    vf_out("%d 个条目（%d 个文件，%d 个目录），原始 %llu 字节，压缩后 %llu 字节，压缩后占比 %.1f%%\n",
           s->entries, s->files, s->dirs,
           (unsigned long long)s->total_uncomp, (unsigned long long)s->total_comp, ratio);
    if (s->encrypted > 0)
        vf_out("警告: 发现 %d 个加密条目（当前版本不支持解密）\n", s->encrypted);
    if (s->unsupported > 0)
        vf_out("警告: 发现 %d 个不支持的压缩方法条目\n", s->unsupported);
}

static int vf_cmd_list(void)
{
    int argc = 0;
    LPWSTR *argv = vf_get_argv(&argc);
    if (!argv)
        return 1;
    if (argc != 3) {
        vf_err("错误: list 需要且只需要一个 <archive.zip> 参数\n");
        LocalFree(argv);
        return 2;
    }
    wchar_t *path = vf_full_path(argv[2]);
    if (!path) {
        vf_err("错误: 无效的归档路径\n");
        LocalFree(argv);
        return 1;
    }
    VfArchive a;
    if (!vf_open_archive(path, &a)) {
        free(path);
        LocalFree(argv);
        return 1;
    }
    mz_uint count = mz_zip_reader_get_num_files(&a.zip);
    VfSummary sum;
    memset(&sum, 0, sizeof(sum));
    {
        char *u = vf_u8_alloc(path);
        vf_out("归档: %s\n", u);
        free(u);
    }
    vf_out("%10s  %12s  %-7s  %-8s  %s\n", "Length", "Packed", "Method", "CRC-32", "Name");
    for (mz_uint i = 0; i < count; i++) {
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&a.zip, i, &st)) {
            vf_err("错误: 无法读取第 %u 个条目的中央目录信息", (unsigned)i);
            vf_zip_error_detail(&a.zip);
            vf_err("\n");
            vf_close_archive(&a);
            free(path);
            LocalFree(argv);
            return 1;
        }
        char *raw = vf_get_entry_name(&a.zip, i);
        char *name = raw ? vf_entry_display_name(raw) : NULL;
        if (!name)
            name = vf_dup_a("(invalid name)");
        vf_out("%10llu  %12llu  %-7s  %08X  %s", (unsigned long long)st.m_uncomp_size,
               (unsigned long long)st.m_comp_size, vf_method_name(st.m_method), st.m_crc32,
               name ? name : "");
        if (st.m_is_encrypted)
            vf_out(" [encrypted]");
        else if (!st.m_is_supported && !st.m_is_directory)
            vf_out(" [unsupported]");
        vf_out("\n");
        free(raw);
        free(name);
        vf_accumulate(&sum, &st);
    }
    vf_out("\n");
    vf_print_summary(&sum);
    vf_close_archive(&a);
    free(path);
    LocalFree(argv);
    return 0;
}

static int vf_cmd_info(void)
{
    int argc = 0;
    LPWSTR *argv = vf_get_argv(&argc);
    if (!argv)
        return 1;
    if (argc != 3) {
        vf_err("错误: info 需要且只需要一个 <archive.zip> 参数\n");
        LocalFree(argv);
        return 2;
    }
    wchar_t *path = vf_full_path(argv[2]);
    if (!path) {
        vf_err("错误: 无效的归档路径\n");
        LocalFree(argv);
        return 1;
    }
    VfArchive a;
    if (!vf_open_archive(path, &a)) {
        free(path);
        LocalFree(argv);
        return 1;
    }
    mz_uint count = mz_zip_reader_get_num_files(&a.zip);
    VfSummary sum;
    memset(&sum, 0, sizeof(sum));
    for (mz_uint i = 0; i < count; i++) {
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&a.zip, i, &st)) {
            vf_err("错误: 无法读取第 %u 个条目", (unsigned)i);
            vf_zip_error_detail(&a.zip);
            vf_err("\n");
            vf_close_archive(&a);
            free(path);
            LocalFree(argv);
            return 1;
        }
        vf_accumulate(&sum, &st);
    }
    double ratio = sum.total_uncomp > 0 ? 100.0 * (double)sum.total_comp / (double)sum.total_uncomp : 0.0;
    {
        char *u = vf_u8_alloc(path);
        vf_out("归档: %s\n", u);
        free(u);
    }
    vf_out("归档大小: %llu 字节\n", (unsigned long long)a.size);
    vf_out("条目: %d（%d 个文件，%d 个目录）\n", sum.entries, sum.files, sum.dirs);
    vf_out("原始大小: %llu 字节\n", (unsigned long long)sum.total_uncomp);
    vf_out("压缩后条目大小: %llu 字节\n", (unsigned long long)sum.total_comp);
    vf_out("压缩后占比: %.1f%%\n", ratio);
    vf_out("加密条目: %d\n", sum.encrypted);
    vf_out("不支持的条目: %d\n", sum.unsupported);
    vf_close_archive(&a);
    free(path);
    LocalFree(argv);
    return 0;
}

static int vf_cmd_test(void)
{
    int argc = 0;
    LPWSTR *argv = vf_get_argv(&argc);
    if (!argv)
        return 1;
    if (argc != 3) {
        vf_err("错误: test 需要且只需要一个 <archive.zip> 参数\n");
        LocalFree(argv);
        return 2;
    }
    wchar_t *path = vf_full_path(argv[2]);
    if (!path) {
        vf_err("错误: 无效的归档路径\n");
        LocalFree(argv);
        return 1;
    }
    VfArchive a;
    if (!vf_open_archive(path, &a)) {
        free(path);
        LocalFree(argv);
        return 1;
    }
    mz_uint count = mz_zip_reader_get_num_files(&a.zip);
    int tested = 0, failed = 0, skipped_dirs = 0;
    uint64_t tested_bytes = 0;
    {
        char *u = vf_u8_alloc(path);
        vf_out("测试: %s\n", u);
        free(u);
    }
    for (mz_uint i = 0; i < count; i++) {
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&a.zip, i, &st)) {
            vf_err("错误: 无法读取第 %u 个条目", (unsigned)i);
            vf_zip_error_detail(&a.zip);
            vf_err("\n");
            failed++;
            continue;
        }
        if (st.m_is_directory) {
            skipped_dirs++;
            continue;
        }
        char *raw = vf_get_entry_name(&a.zip, i);
        char *name = raw ? vf_entry_display_name(raw) : NULL;
        const char *show = name ? name : "(invalid name)";
        if (st.m_is_encrypted) {
            vf_err("失败: %s（加密 ZIP 不支持）\n", show);
            failed++;
            free(raw); free(name);
            continue;
        }
        if (!st.m_is_supported) {
            vf_err("失败: %s（不支持的压缩方法 %u）\n", show, (unsigned)st.m_method);
            failed++;
            free(raw); free(name);
            continue;
        }
        if (!mz_zip_validate_file(&a.zip, i, 0)) {
            vf_err("失败: %s（解压/CRC 校验失败）", show);
            vf_zip_error_detail(&a.zip);
            vf_err("\n");
            failed++;
        } else {
            tested++;
            tested_bytes += st.m_uncomp_size;
        }
        free(raw);
        free(name);
    }
    if (failed == 0)
        vf_out("测试通过: %d 个文件，%llu 字节（%d 个目录条目已跳过）\n", tested, (unsigned long long)tested_bytes, skipped_dirs);
    else
        vf_err("测试失败: %d 个文件校验失败，%d 个文件通过\n", failed, tested);
    vf_close_archive(&a);
    free(path);
    LocalFree(argv);
    return failed == 0 ? 0 : 1;
}

/* -------- extraction -------- */

typedef struct {
    mz_uint index;
    wchar_t *rel;
    wchar_t *target;
    int is_dir;
} VfExtractItem;

typedef struct {
    VfExtractItem *items;
    size_t count;
    size_t cap;
    wchar_t *dest;
} VfExtractPlan;

static void vf_plan_free(VfExtractPlan *p)
{
    for (size_t i = 0; i < p->count; i++) {
        free(p->items[i].rel);
        free(p->items[i].target);
    }
    free(p->items);
    free(p->dest);
    memset(p, 0, sizeof(*p));
}

static int vf_plan_add(VfExtractPlan *p, const VfExtractItem *it)
{
    if (p->count == p->cap) {
        size_t ncap = p->cap ? p->cap * 2 : 64;
        VfExtractItem *ni = (VfExtractItem *)realloc(p->items, ncap * sizeof(VfExtractItem));
        if (!ni)
            return 0;
        p->items = ni;
        p->cap = ncap;
    }
    p->items[p->count++] = *it;
    return 1;
}

typedef struct {
    HANDLE h;
    uint64_t written;
} VfExtractSink;

static size_t vf_source_read_cb(void *opaque, mz_uint64 file_ofs, void *buf, size_t n)
{
    if (vf_io_pump) vf_io_pump();
    if (vf_io_cancel) return 0;
    HANDLE h = (HANDLE)opaque;
    LARGE_INTEGER li;
    li.QuadPart = (LONGLONG)file_ofs;
    if (!SetFilePointerEx(h, li, NULL, FILE_BEGIN))
        return 0;
    unsigned char *p = (unsigned char *)buf;
    size_t remain = n;
    while (remain > 0) {
        DWORD chunk = (DWORD)(remain > 0x100000 ? 0x100000 : remain);
        DWORD got = 0;
        if (!ReadFile(h, p, chunk, &got, NULL) || got == 0)
            return n - remain;
        p += got;
        remain -= got;
        if (vf_io_pump) vf_io_pump();
        if (vf_io_cancel) return n - remain;
    }
    return n;
}

static size_t vf_extract_write_cb(void *opaque, mz_uint64 file_ofs, const void *buf, size_t n)
{
    if (vf_io_pump) vf_io_pump();
    if (vf_io_cancel) return 0;
    VfExtractSink *s = (VfExtractSink *)opaque;
    if (file_ofs != s->written) {
        LARGE_INTEGER li;
        li.QuadPart = (LONGLONG)file_ofs;
        if (!SetFilePointerEx(s->h, li, NULL, FILE_BEGIN))
            return 0;
        s->written = file_ofs;
    }
    const unsigned char *p = (const unsigned char *)buf;
    size_t remain = n;
    while (remain > 0) {
        DWORD chunk = (DWORD)(remain > 0x100000 ? 0x100000 : remain);
        DWORD written = 0;
        if (!WriteFile(s->h, p, chunk, &written, NULL) || written == 0)
            return 0;
        p += written;
        remain -= written;
        s->written += written;
        if (vf_io_pump) vf_io_pump();
        if (vf_io_cancel) return 0;
    }
    return n;
}

static int vf_make_extract_plan_filtered(VfArchive *a, const wchar_t *dest_full, int force,
                                         const unsigned char *include, VfExtractPlan *plan)
{
    memset(plan, 0, sizeof(*plan));
    plan->dest = vf_dup_w(dest_full);
    if (!plan->dest)
        return 0;
    mz_uint count = mz_zip_reader_get_num_files(&a->zip);
    for (mz_uint i = 0; i < count; i++) {
        if (include && !include[i])
            continue;
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&a->zip, i, &st)) {
            vf_err("错误: 无法读取第 %u 个条目", (unsigned)i);
            vf_zip_error_detail(&a->zip);
            vf_err("\n");
            vf_plan_free(plan);
            return 0;
        }
        char *raw = vf_get_entry_name(&a->zip, i);
        if (!raw) {
            vf_err("错误: 无法读取第 %u 个条目的名称\n", (unsigned)i);
            vf_plan_free(plan);
            return 0;
        }
        char *disp = vf_entry_display_name(raw);
        wchar_t *wname = vf_entry_wide_name(raw);
        free(raw);
        if (!wname) {
            vf_err("错误: 条目名称编码无效: %s\n", disp ? disp : "(?)");
            free(disp);
            vf_plan_free(plan);
            return 0;
        }
        if (st.m_is_encrypted) {
            vf_err("错误: 归档包含加密条目 '%s'，当前版本不支持密码/加密 ZIP\n", disp ? disp : "?");
            free(wname); free(disp);
            vf_plan_free(plan);
            return 0;
        }
        if (!st.m_is_supported && !st.m_is_directory) {
            vf_err("错误: 条目 '%s' 使用不支持的压缩方法 %u（仅支持 Store/Deflate）\n", disp ? disp : "?", (unsigned)st.m_method);
            free(wname); free(disp);
            vf_plan_free(plan);
            return 0;
        }
        wchar_t *rel = NULL;
        if (!vf_sanitize_entry(wname, st.m_is_directory, &rel)) {
            vf_err("错误: 拒绝不安全的条目路径 '%s'（绝对路径、..、设备名或 Windows 非法字符）\n", disp ? disp : "?");
            free(wname); free(disp);
            vf_plan_free(plan);
            return 0;
        }
        int is_dir = st.m_is_directory || (wname[wcslen(wname) - 1] == L'/' || wname[wcslen(wname) - 1] == L'\\');
        free(wname);
        size_t dlen = wcslen(dest_full);
        size_t rlen = wcslen(rel);
        if (dlen + 1 + rlen + 1 >= 32700) {
            vf_err("错误: 解压路径过长: %s\n", disp ? disp : "?");
            free(rel); free(disp);
            vf_plan_free(plan);
            return 0;
        }
        wchar_t *target = (wchar_t *)malloc((dlen + rlen + 2) * sizeof(wchar_t));
        if (!target) {
            free(rel); free(disp);
            vf_plan_free(plan);
            return 0;
        }
        wcscpy(target, dest_full);
        if (dlen > 0 && target[dlen - 1] != L'\\')
            wcscat(target, L"\\");
        wcscat(target, rel);
        for (size_t k = 0; k < plan->count; k++) {
            if (_wcsicmp(plan->items[k].target, target) == 0) {
                vf_err("错误: 归档内包含重复的目标路径 '%s'\n", disp ? disp : "?");
                free(rel); free(target); free(disp);
                vf_plan_free(plan);
                return 0;
            }
        }
        DWORD attrs = GetFileAttributesW(target);
        if (attrs != INVALID_FILE_ATTRIBUTES) {
            if (is_dir) {
                if (!(attrs & FILE_ATTRIBUTE_DIRECTORY)) {
                    char *u = vf_u8_alloc(target);
                    vf_err("错误: 目标位置已存在同名文件，无法创建目录: %s\n", u);
                    free(u);
                    free(rel); free(target); free(disp);
                    vf_plan_free(plan);
                    return 0;
                }
            } else {
                if (attrs & FILE_ATTRIBUTE_DIRECTORY) {
                    char *u = vf_u8_alloc(target);
                    vf_err("错误: 目标位置已存在同名目录，无法写入文件: %s\n", u);
                    free(u);
                    free(rel); free(target); free(disp);
                    vf_plan_free(plan);
                    return 0;
                }
                if (!force) {
                    char *u = vf_u8_alloc(target);
                    vf_err("错误: 目标文件已存在: %s\n      使用 -f 或 --force 覆盖已有文件\n", u);
                    free(u);
                    free(rel); free(target); free(disp);
                    vf_plan_free(plan);
                    return 0;
                }
            }
        }
        VfExtractItem it;
        it.index = i;
        it.rel = rel;
        it.target = target;
        it.is_dir = is_dir;
        if (!vf_plan_add(plan, &it)) {
            free(rel); free(target); free(disp);
            vf_plan_free(plan);
            return 0;
        }
        free(disp);
    }
    return 1;
}

static int vf_make_extract_plan(VfArchive *a, const wchar_t *dest_full, int force, VfExtractPlan *plan)
{
    return vf_make_extract_plan_filtered(a, dest_full, force, NULL, plan);
}

static int vf_cmd_extract(void)
{
    int argc = 0;
    LPWSTR *argv = vf_get_argv(&argc);
    if (!argv)
        return 1;
    int force = 0, quiet = 0, endopts = 0;
    wchar_t *archive_arg = NULL, *dest_arg = NULL;
    for (int i = 2; i < argc; i++) {
        wchar_t *a = argv[i];
        if (!endopts && wcscmp(a, L"--") == 0) {
            endopts = 1;
            continue;
        }
        if (!endopts && a[0] == L'-' && a[1]) {
            if (vf_streq_ci(a, L"-f") || vf_streq_ci(a, L"--force")) {
                force = 1;
            } else if (vf_streq_ci(a, L"-q") || vf_streq_ci(a, L"--quiet")) {
                quiet = 1;
            } else {
                char *u = vf_u8_alloc(a);
                vf_err("错误: extract 未知选项 '%s'\n", u);
                free(u);
                LocalFree(argv);
                return 2;
            }
        } else if (!archive_arg) {
            archive_arg = a;
        } else if (!dest_arg) {
            dest_arg = a;
        } else {
            vf_err("错误: extract 参数过多（应为 <archive.zip> [destination]）\n");
            LocalFree(argv);
            return 2;
        }
    }
    if (!archive_arg) {
        vf_err("错误: extract 需要 <archive.zip>\n");
        LocalFree(argv);
        return 2;
    }
    wchar_t *archive_full = vf_full_path(archive_arg);
    if (!archive_full) {
        vf_err("错误: 无效的归档路径\n");
        LocalFree(argv);
        return 1;
    }
    wchar_t *dest_full = NULL;
    if (dest_arg) {
        dest_full = vf_full_path(dest_arg);
    } else {
        wchar_t *stem = vf_dup_w(archive_full);
        if (stem) {
            wchar_t *dot = wcsrchr(stem, L'.');
            wchar_t *slash = wcsrchr(stem, L'\\');
            if (dot && (!slash || dot > slash) && _wcsicmp(dot, L".zip") == 0)
                *dot = 0;
            size_t need = wcslen(stem) + 1;
            dest_full = (wchar_t *)malloc(need * sizeof(wchar_t));
            if (dest_full)
                wcscpy(dest_full, stem);
            free(stem);
        }
    }
    if (!dest_full) {
        vf_err("错误: 无效的解压目标路径\n");
        free(archive_full);
        LocalFree(argv);
        return 1;
    }
    DWORD dattrs = GetFileAttributesW(dest_full);
    if (dattrs != INVALID_FILE_ATTRIBUTES && !(dattrs & FILE_ATTRIBUTE_DIRECTORY)) {
        char *u = vf_u8_alloc(dest_full);
        vf_err("错误: 解压目标已存在同名文件: %s\n", u);
        free(u);
        free(archive_full); free(dest_full);
        LocalFree(argv);
        return 1;
    }
    if (_wcsicmp(archive_full, dest_full) == 0) {
        vf_err("错误: 解压目标不能与归档文件相同\n");
        free(archive_full); free(dest_full);
        LocalFree(argv);
        return 1;
    }
    VfArchive a;
    if (!vf_open_archive(archive_full, &a)) {
        free(archive_full); free(dest_full);
        LocalFree(argv);
        return 1;
    }
    VfExtractPlan plan;
    if (!vf_make_extract_plan(&a, dest_full, force, &plan)) {
        vf_close_archive(&a);
        free(archive_full); free(dest_full);
        LocalFree(argv);
        return 1;
    }
    if (!vf_mkdirs(dest_full)) {
        char *u = vf_u8_alloc(dest_full);
        vf_err("错误: 无法创建解压目标目录: %s\n", u);
        free(u);
        vf_plan_free(&plan);
        vf_close_archive(&a);
        free(archive_full); free(dest_full);
        LocalFree(argv);
        return 1;
    }
    int extracted = 0, failed = 0;
    uint64_t extracted_bytes = 0;
    if (!quiet) {
        char *u = vf_u8_alloc(dest_full);
        vf_out("解压到: %s\n", u);
        free(u);
    }
    for (size_t i = 0; i < plan.count; i++) {
        VfExtractItem *it = &plan.items[i];
        if (it->is_dir) {
            if (!vf_mkdirs(it->target)) {
                char *u = vf_u8_alloc(it->target);
                vf_err("错误: 无法创建目录: %s\n", u);
                free(u);
                failed++;
                break;
            }
            if (!quiet) {
                char *u = vf_u8_alloc(it->rel);
                vf_out("  创建目录: %s\n", u);
                free(u);
            }
            continue;
        }
        if (!vf_ensure_parent_dirs(it->target)) {
            char *u = vf_u8_alloc(it->target);
            vf_err("错误: 无法创建父目录: %s\n", u);
            free(u);
            failed++;
            break;
        }
        HANDLE h = CreateFileW(it->target, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                               FILE_ATTRIBUTE_NORMAL, NULL);
        if (h == INVALID_HANDLE_VALUE) {
            char *u = vf_u8_alloc(it->target);
            vf_err("错误: 无法写入文件: %s（系统错误 %lu）\n", u, GetLastError());
            free(u);
            failed++;
            break;
        }
        VfExtractSink sink;
        sink.h = h;
        sink.written = 0;
        mz_bool ok = mz_zip_reader_extract_to_callback(&a.zip, it->index, vf_extract_write_cb, &sink, 0);
        CloseHandle(h);
        if (!ok) {
            char *u = vf_u8_alloc(it->rel);
            vf_err("错误: 解压失败: %s", u);
            free(u);
            vf_zip_error_detail(&a.zip);
            vf_err("\n");
            DeleteFileW(it->target);
            failed++;
            break;
        }
        extracted++;
        extracted_bytes += sink.written;
        if (!quiet) {
            char *u = vf_u8_alloc(it->rel);
            vf_out("  解压: %s（%llu 字节）\n", u, (unsigned long long)sink.written);
            free(u);
        }
    }
    if (failed == 0)
        vf_out("完成: 解压 %d 个文件，共 %llu 字节，%d 个目录条目\n", extracted, (unsigned long long)extracted_bytes, (int)plan.count - extracted);
    else
        vf_err("解压中止: 已成功解压 %d 个文件，%d 个条目失败\n", extracted, failed);
    vf_plan_free(&plan);
    vf_close_archive(&a);
    free(archive_full);
    free(dest_full);
    LocalFree(argv);
    return failed == 0 ? 0 : 1;
}

/* -------- creation -------- */

typedef struct {
    wchar_t *disk;
    wchar_t *arc;
    int is_dir;
    uint64_t size;
    time_t mtime;
} VfAddEntry;

typedef struct {
    VfAddEntry *v;
    size_t n;
    size_t cap;
    wchar_t *out_full;
    int failed;
} VfGather;

static void vf_gather_free(VfGather *g)
{
    for (size_t i = 0; i < g->n; i++) {
        free(g->v[i].disk);
        free(g->v[i].arc);
    }
    free(g->v);
    memset(g, 0, sizeof(*g));
}

static time_t vf_path_mtime(const wchar_t *path)
{
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!GetFileAttributesExW(path, GetFileExInfoStandard, &fad))
        return 0;
    ULONGLONG ticks = ((ULONGLONG)fad.ftLastWriteTime.dwHighDateTime << 32) |
                      (ULONGLONG)fad.ftLastWriteTime.dwLowDateTime;
    if (ticks < 116444736000000000ULL)
        return 0;
    return (time_t)((ticks - 116444736000000000ULL) / 10000000ULL);
}

static int vf_gather_push(VfGather *g, const wchar_t *disk, const wchar_t *arc, int is_dir, uint64_t size)
{
    if (g->n >= VF_MAX_ENTRIES) {
        vf_err("错误: 文件数量超过上限 %d\n", VF_MAX_ENTRIES);
        return 0;
    }
    if (g->n == g->cap) {
        size_t ncap = g->cap ? g->cap * 2 : 128;
        VfAddEntry *nv = (VfAddEntry *)realloc(g->v, ncap * sizeof(VfAddEntry));
        if (!nv) {
            vf_err("错误: 内存不足（条目列表）\n");
            return 0;
        }
        g->v = nv;
        g->cap = ncap;
    }
    VfAddEntry *e = &g->v[g->n];
    e->disk = vf_dup_w(disk);
    e->arc = vf_dup_w(arc);
    e->is_dir = is_dir;
    e->size = size;
    e->mtime = vf_path_mtime(disk);
    if (!e->disk || !e->arc) {
        free(e->disk);
        free(e->arc);
        vf_err("错误: 内存不足\n");
        return 0;
    }
    g->n++;
    return 1;
}

static int vf_gather_walk(VfGather *g, const wchar_t *disk, const wchar_t *arc, int is_dir, uint64_t size);

static int vf_gather_dir(VfGather *g, const wchar_t *disk, const wchar_t *arc)
{
    size_t dlen = wcslen(disk);
    size_t alen = wcslen(arc);
    wchar_t *pattern = (wchar_t *)malloc((dlen + 4) * sizeof(wchar_t));
    wchar_t *arc_dir = (wchar_t *)malloc((alen + 2) * sizeof(wchar_t));
    if (!pattern || !arc_dir) {
        free(pattern); free(arc_dir);
        vf_err("错误: 内存不足\n");
        return 0;
    }
    wcscpy(pattern, disk);
    if (dlen > 0 && pattern[dlen - 1] != L'\\')
        wcscat(pattern, L"\\");
    wcscat(pattern, L"*");
    wcscpy(arc_dir, arc);
    if (alen == 0 || arc_dir[alen - 1] != L'/')
        wcscat(arc_dir, L"/");
    if (!vf_gather_push(g, disk, arc_dir, 1, 0)) {
        free(pattern); free(arc_dir);
        return 0;
    }
    WIN32_FIND_DATAW fd;
    HANDLE fh = FindFirstFileW(pattern, &fd);
    if (fh == INVALID_HANDLE_VALUE) {
        DWORD err = GetLastError();
        if (err == ERROR_FILE_NOT_FOUND) {
            free(pattern); free(arc_dir);
            return 1; /* empty directory */
        }
        {
            char *u = vf_u8_alloc(disk);
            vf_err("错误: 无法枚举目录 %s（系统错误 %lu）\n", u, err);
            free(u);
        }
        free(pattern); free(arc_dir);
        return 0;
    }
    int ok = 1;
    do {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0)
            continue;
        size_t need = dlen + wcslen(fd.cFileName) + 2;
        wchar_t *child = (wchar_t *)malloc(need * sizeof(wchar_t));
        size_t aneed = wcslen(arc_dir) + wcslen(fd.cFileName) + 2;
        wchar_t *carc = (wchar_t *)malloc(aneed * sizeof(wchar_t));
        if (!child || !carc) {
            free(child); free(carc);
            vf_err("错误: 内存不足\n");
            ok = 0;
            break;
        }
        wcscpy(child, disk);
        if (child[wcslen(child) - 1] != L'\\')
            wcscat(child, L"\\");
        wcscat(child, fd.cFileName);
        wcscpy(carc, arc_dir);
        wcscat(carc, fd.cFileName);
        if (g->out_full && _wcsicmp(child, g->out_full) == 0) {
            free(child); free(carc);
            continue;
        }
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) {
            char *u = vf_wide_to_utf8(carc);
            if (u) {
                vf_err("警告: 跳过重解析点/符号链接 %s\n", u);
                free(u);
            }
            free(child); free(carc);
            continue;
        }
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (!vf_gather_walk(g, child, carc, 1, 0)) {
                free(child); free(carc);
                ok = 0;
                break;
            }
        } else {
            uint64_t fsz = ((uint64_t)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
            if (!vf_gather_walk(g, child, carc, 0, fsz)) {
                free(child); free(carc);
                ok = 0;
                break;
            }
        }
        free(child); free(carc);
    } while (FindNextFileW(fh, &fd));
    if (ok && GetLastError() != ERROR_NO_MORE_FILES) {
        vf_err("错误: 枚举目录时出错（系统错误 %lu）\n", GetLastError());
        ok = 0;
    }
    FindClose(fh);
    free(pattern);
    free(arc_dir);
    return ok;
}

static int vf_gather_walk(VfGather *g, const wchar_t *disk, const wchar_t *arc, int is_dir, uint64_t size)
{
    if (is_dir)
        return vf_gather_dir(g, disk, arc);
    if (!vf_gather_push(g, disk, arc, 0, size))
        return 0;
    return 1;
}

static int vf_entry_cmp(const void *pa, const void *pb)
{
    const VfAddEntry *a = (const VfAddEntry *)pa;
    const VfAddEntry *b = (const VfAddEntry *)pb;
    int c = _wcsicmp(a->arc, b->arc);
    if (c != 0)
        return c;
    return wcscmp(a->arc, b->arc);
}

static int vf_arc_keys_equal(const wchar_t *a, const wchar_t *b)
{
    size_t la = wcslen(a), lb = wcslen(b);
    while (la > 0 && a[la - 1] == L'/') la--;
    while (lb > 0 && b[lb - 1] == L'/') lb--;
    if (la != lb)
        return 0;
    return _wcsnicmp(a, b, la) == 0;
}

static wchar_t *vf_input_arc_root(const wchar_t *input_full, const wchar_t *cwd_full, int arg_was_absolute)
{
    size_t clen = wcslen(cwd_full);
    wchar_t *root = NULL;
    if (!arg_was_absolute && clen > 0 && _wcsnicmp(input_full, cwd_full, clen) == 0) {
        const wchar_t *rest = input_full + clen;
        while (*rest == L'\\' || *rest == L'/')
            rest++;
        if (*rest)
            root = vf_dup_w(rest);
    }
    if (!root) {
        const wchar_t *base = vf_basename_w(input_full);
        root = vf_dup_w(*base ? base : L"root");
    }
    if (!root)
        return NULL;
    for (wchar_t *p = root; *p; p++) {
        if (*p == L'\\')
            *p = L'/';
    }
    size_t len = wcslen(root);
    while (len > 0 && root[len - 1] == L'/')
        root[--len] = 0;
    if (len == 0 || root[0] == L'/' || wcschr(root, L':')) {
        free(root);
        return NULL;
    }
    return root;
}

static int vf_cmd_create(void)
{
    int argc = 0;
    LPWSTR *argv = vf_get_argv(&argc);
    if (!argv)
        return 1;
    int level = 6, quiet = 0, endopts = 0;
    wchar_t *archive_arg = NULL;
    wchar_t **inputs = (wchar_t **)calloc((size_t)(argc > 0 ? argc : 1), sizeof(wchar_t *));
    int ninputs = 0;
    if (!inputs) {
        LocalFree(argv);
        vf_err("错误: 内存不足\n");
        return 1;
    }
    for (int i = 2; i < argc; i++) {
        wchar_t *a = argv[i];
        if (!endopts && wcscmp(a, L"--") == 0) {
            endopts = 1;
            continue;
        }
        if (!endopts && a[0] == L'-' && a[1]) {
            if (vf_streq_ci(a, L"-q") || vf_streq_ci(a, L"--quiet")) {
                quiet = 1;
            } else if (vf_streq_ci(a, L"--store")) {
                level = 0;
            } else if (vf_streq_ci(a, L"--best")) {
                level = 9;
            } else if (wcslen(a) == 2 && a[1] >= L'0' && a[1] <= L'9') {
                level = (int)(a[1] - L'0');
            } else {
                char *u = vf_u8_alloc(a);
                vf_err("错误: create 未知选项 '%s'\n", u);
                free(u);
                free(inputs); LocalFree(argv);
                return 2;
            }
        } else if (!archive_arg) {
            archive_arg = a;
        } else {
            inputs[ninputs++] = a;
        }
    }
    if (!archive_arg || ninputs == 0) {
        vf_err("错误: create 需要 <archive.zip> 和至少一个输入文件或目录\n");
        free(inputs); LocalFree(argv);
        return 2;
    }
    wchar_t *archive_full = vf_full_path(archive_arg);
    if (!archive_full) {
        vf_err("错误: 无效的归档路径\n");
        free(inputs); LocalFree(argv);
        return 1;
    }
    DWORD aattrs = GetFileAttributesW(archive_full);
    if (aattrs != INVALID_FILE_ATTRIBUTES && (aattrs & FILE_ATTRIBUTE_DIRECTORY)) {
        char *u = vf_u8_alloc(archive_full);
        vf_err("错误: 归档路径是一个目录: %s\n", u);
        free(u);
        free(archive_full); free(inputs); LocalFree(argv);
        return 1;
    }
    wchar_t *cwd = vf_full_path(L".");
    if (!cwd) {
        vf_err("错误: 无法获取当前目录\n");
        free(archive_full); free(inputs); LocalFree(argv);
        return 1;
    }
    size_t cl = wcslen(cwd);
    if (cl > 0 && cwd[cl - 1] != L'\\') {
        wchar_t *nc = (wchar_t *)realloc(cwd, (cl + 2) * sizeof(wchar_t));
        if (nc) {
            cwd = nc;
            wcscat(cwd, L"\\");
        }
    }
    VfGather g;
    memset(&g, 0, sizeof(g));
    g.out_full = archive_full;
    for (int i = 0; i < ninputs && !g.failed; i++) {
        wchar_t *input_full = vf_full_path(inputs[i]);
        if (!input_full) {
            char *u = vf_u8_alloc(inputs[i]);
            vf_err("错误: 无效的输入路径: %s\n", u);
            free(u);
            g.failed = 1;
            break;
        }
        DWORD attrs = GetFileAttributesW(input_full);
        if (attrs == INVALID_FILE_ATTRIBUTES) {
            char *u = vf_u8_alloc(input_full);
            vf_err("错误: 输入不存在: %s\n", u);
            free(u);
            free(input_full);
            g.failed = 1;
            break;
        }
        if (attrs & FILE_ATTRIBUTE_REPARSE_POINT) {
            char *u = vf_u8_alloc(input_full);
            vf_err("错误: 不支持添加重解析点/符号链接: %s\n", u);
            free(u);
            free(input_full);
            g.failed = 1;
            break;
        }
        if (_wcsicmp(input_full, archive_full) == 0) {
            char *u = vf_u8_alloc(input_full);
            vf_err("错误: 输入不能是归档文件自身: %s\n", u);
            free(u);
            free(input_full);
            g.failed = 1;
            break;
        }
        int arg_was_absolute = vf_is_absolute_w(inputs[i]);
        wchar_t *root = vf_input_arc_root(input_full, cwd, arg_was_absolute);
        if (!root) {
            char *u = vf_u8_alloc(input_full);
            vf_err("错误: 无法为输入生成安全的归档内路径: %s\n", u);
            free(u);
            free(input_full);
            g.failed = 1;
            break;
        }
        int is_dir = (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0;
        uint64_t fsz = 0;
        if (!is_dir) {
            HANDLE h = CreateFileW(input_full, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                   NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
            if (h == INVALID_HANDLE_VALUE) {
                char *u = vf_u8_alloc(input_full);
                vf_err("错误: 无法读取输入文件: %s（系统错误 %lu）\n", u, GetLastError());
                free(u);
                free(root); free(input_full);
                g.failed = 1;
                break;
            }
            LARGE_INTEGER li;
            if (!GetFileSizeEx(h, &li) || li.QuadPart < 0) {
                CloseHandle(h);
                char *u = vf_u8_alloc(input_full);
                vf_err("错误: 无法读取输入文件大小: %s\n", u);
                free(u);
                free(root); free(input_full);
                g.failed = 1;
                break;
            }
            CloseHandle(h);
            fsz = (uint64_t)li.QuadPart;
        }
        if (!vf_gather_walk(&g, input_full, root, is_dir, fsz))
            g.failed = 1;
        free(root);
        free(input_full);
    }
    free(cwd);
    if (g.failed || g.n == 0) {
        if (!g.failed && g.n == 0)
            vf_err("错误: 没有可添加的文件或目录\n");
        vf_gather_free(&g);
        free(archive_full); free(inputs); LocalFree(argv);
        return 1;
    }
    qsort(g.v, g.n, sizeof(VfAddEntry), vf_entry_cmp);
    for (size_t i = 1; i < g.n; i++) {
        if (vf_arc_keys_equal(g.v[i - 1].arc, g.v[i].arc)) {
            char *u = vf_wide_to_utf8(g.v[i].arc);
            vf_err("错误: 压缩包内路径冲突（大小写不敏感）: %s\n", u ? u : "?");
            free(u);
            vf_gather_free(&g);
            free(archive_full); free(inputs); LocalFree(argv);
            return 1;
        }
    }
    size_t tlen = wcslen(archive_full) + 64;
    wchar_t *temp_full = (wchar_t *)malloc(tlen * sizeof(wchar_t));
    if (!temp_full) {
        vf_gather_free(&g);
        free(archive_full); free(inputs); LocalFree(argv);
        vf_err("错误: 内存不足\n");
        return 1;
    }
    _snwprintf(temp_full, tlen, L"%ls.vefurl-%lu.tmp", archive_full, (unsigned long)GetCurrentProcessId());
    temp_full[tlen - 1] = 0;
    FILE *fp = _wfopen(temp_full, L"wb");
    if (!fp) {
        vf_err("错误: 无法创建归档文件（检查目录是否存在、是否有写入权限）\n");
        free(temp_full); vf_gather_free(&g);
        free(archive_full); free(inputs); LocalFree(argv);
        return 1;
    }
    mz_zip_archive zip;
    memset(&zip, 0, sizeof(zip));
    if (!mz_zip_writer_init_cfile(&zip, fp, 0)) {
        vf_err("错误: 无法初始化 ZIP 写入器（%s）\n", mz_zip_get_error_string(zip.m_last_error));
        fclose(fp);
        DeleteFileW(temp_full);
        free(temp_full); vf_gather_free(&g);
        free(archive_full); free(inputs); LocalFree(argv);
        return 1;
    }
    int failed = 0;
    for (size_t i = 0; i < g.n && !failed; i++) {
        VfAddEntry *e = &g.v[i];
        char *arc_utf8 = vf_wide_to_utf8(e->arc);
        if (!arc_utf8) {
            vf_err("错误: 无法转换归档条目名称\n");
            failed = 1;
            break;
        }
        mz_bool ok;
        if (e->is_dir) {
            time_t mt = e->mtime;
            ok = mz_zip_writer_add_mem_ex_v2(&zip, arc_utf8, "", 0, NULL, 0, MZ_NO_COMPRESSION,
                                             0, 0, mt ? &mt : NULL, NULL, 0, NULL, 0);
        } else {
            HANDLE h = CreateFileW(e->disk, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                   NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
            if (h == INVALID_HANDLE_VALUE) {
                char *u = vf_u8_alloc(e->disk);
                vf_err("错误: 无法读取输入文件: %s（系统错误 %lu）\n", u, GetLastError());
                free(u);
                free(arc_utf8);
                failed = 1;
                break;
            }
            ok = mz_zip_writer_add_read_buf_callback(&zip, arc_utf8, vf_source_read_cb, h, e->size,
                                                     e->mtime ? &e->mtime : NULL, NULL, 0, (mz_uint)level,
                                                     NULL, 0, NULL, 0);
            CloseHandle(h);
        }
        if (!ok) {
            vf_err("错误: 添加条目失败: %s", arc_utf8);
            vf_zip_error_detail(&zip);
            vf_err("\n");
            free(arc_utf8);
            failed = 1;
            break;
        }
        if (!quiet)
            vf_out("%s: %s\n", e->is_dir ? "目录" : "添加", arc_utf8);
        free(arc_utf8);
    }
    if (!failed) {
        if (!mz_zip_writer_finalize_archive(&zip)) {
            vf_err("错误: 完成归档写入失败");
            vf_zip_error_detail(&zip);
            vf_err("\n");
            failed = 1;
        }
    }
    if (!mz_zip_writer_end(&zip)) {
        if (!failed) {
            vf_err("错误: 关闭归档写入器失败");
            vf_zip_error_detail(&zip);
            vf_err("\n");
        }
        failed = 1;
    }
    fclose(fp);
    if (!failed) {
        if (!MoveFileExW(temp_full, archive_full, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            char *u = vf_u8_alloc(archive_full);
            vf_err("错误: 无法替换归档文件（系统错误 %lu）: %s\n", GetLastError(), u);
            free(u);
            failed = 1;
        }
    }
    if (failed) {
        DeleteFileW(temp_full);
        vf_err("创建失败，未替换已有归档\n");
        free(temp_full);
        vf_gather_free(&g);
        free(archive_full); free(inputs); LocalFree(argv);
        return 1;
    }
    HANDLE out_h = CreateFileW(archive_full, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                               NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    uint64_t out_size = 0;
    if (out_h != INVALID_HANDLE_VALUE) {
        LARGE_INTEGER li;
        if (GetFileSizeEx(out_h, &li) && li.QuadPart >= 0)
            out_size = (uint64_t)li.QuadPart;
        CloseHandle(out_h);
    }
    uint64_t total = 0;
    int files = 0, dirs = 0;
    for (size_t i = 0; i < g.n; i++) {
        if (g.v[i].is_dir) dirs++; else { files++; total += g.v[i].size; }
    }
    {
        char *u = vf_u8_alloc(archive_full);
        vf_out("已创建: %s\n", u);
        free(u);
    }
    vf_out("%d 个条目（%d 个文件，%d 个目录），原始 %llu 字节，归档 %llu 字节\n",
           (int)g.n, files, dirs, (unsigned long long)total, (unsigned long long)out_size);
    free(temp_full);
    vf_gather_free(&g);
    free(archive_full); free(inputs); LocalFree(argv);
    return 0;
}

/* ------------------------------------------------------------------ */
/* GUI (vefurl_gui.inc)                                                */
/* ------------------------------------------------------------------ */
#include "vefurl_gui.inc"

/* ------------------------------------------------------------------ */
/* Module methods                                                      */
/* ------------------------------------------------------------------ */

static PyObject *m_cmd_create(PyObject *self, PyObject *args)
{
    (void)self;
    long long a = 0, b = 0;
    if (!PyArg_ParseTuple(args, "LL", &a, &b)) return NULL;
    return PyLong_FromLong(vf_cmd_create());
}
static PyObject *m_cmd_extract(PyObject *self, PyObject *args)
{
    (void)self;
    long long a = 0, b = 0;
    if (!PyArg_ParseTuple(args, "LL", &a, &b)) return NULL;
    return PyLong_FromLong(vf_cmd_extract());
}
static PyObject *m_cmd_list(PyObject *self, PyObject *args)
{
    (void)self;
    long long a = 0, b = 0;
    if (!PyArg_ParseTuple(args, "LL", &a, &b)) return NULL;
    return PyLong_FromLong(vf_cmd_list());
}
static PyObject *m_cmd_info(PyObject *self, PyObject *args)
{
    (void)self;
    long long a = 0, b = 0;
    if (!PyArg_ParseTuple(args, "LL", &a, &b)) return NULL;
    return PyLong_FromLong(vf_cmd_info());
}
static PyObject *m_cmd_test(PyObject *self, PyObject *args)
{
    (void)self;
    long long a = 0, b = 0;
    if (!PyArg_ParseTuple(args, "LL", &a, &b)) return NULL;
    return PyLong_FromLong(vf_cmd_test());
}
static PyObject *m_cmd_help(PyObject *self, PyObject *args)
{
    (void)self;
    long long a = 0, b = 0;
    if (!PyArg_ParseTuple(args, "LL", &a, &b)) return NULL;
    return PyLong_FromLong(vf_cmd_help());
}
static PyObject *m_cmd_version(PyObject *self, PyObject *args)
{
    (void)self;
    long long a = 0, b = 0;
    if (!PyArg_ParseTuple(args, "LL", &a, &b)) return NULL;
    return PyLong_FromLong(vf_cmd_version());
}
static PyObject *m_cmd_unknown(PyObject *self, PyObject *args)
{
    (void)self;
    long long a = 0, b = 0;
    if (!PyArg_ParseTuple(args, "LL", &a, &b)) return NULL;
    return PyLong_FromLong(vf_cmd_unknown());
}
static PyObject *m_finish(PyObject *self, PyObject *args)
{
    (void)self;
    long long code = 0, b = 0;
    if (!PyArg_ParseTuple(args, "LL", &code, &b)) return NULL;
    fflush(stdout);
    fflush(stderr);
    ExitProcess((UINT)(code & 0xFFFFFFFF));
    Py_RETURN_NONE;
}

static PyObject *m_gui_open_py(PyObject *self, PyObject *args) { return m_gui_open(self, args); }
static PyObject *m_gui_tick_py(PyObject *self, PyObject *args) { return m_gui_tick(self, args); }
static PyObject *m_gui_close_py(PyObject *self, PyObject *args) { return m_gui_close(self, args); }

static PyObject *m_is_gui_build(PyObject *self, PyObject *args)
{
    (void)self;
    long long a = 0, b = 0;
    if (!PyArg_ParseTuple(args, "LL", &a, &b)) return NULL;
    wchar_t path[2048];
    DWORD n = GetModuleFileNameW(NULL, path, 2048);
    if (n == 0 || n >= 2048) return PyLong_FromLong(0);
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return PyLong_FromLong(0);
    unsigned char hdr[4096];
    DWORD got = 0;
    BOOL ok = ReadFile(f, hdr, sizeof(hdr), &got, NULL);
    CloseHandle(f);
    if (!ok || got < 0x100) return PyLong_FromLong(0);
    if (hdr[0] != 'M' || hdr[1] != 'Z') return PyLong_FromLong(0);
    int pe = (int)(hdr[0x3C] | (hdr[0x3D] << 8) | (hdr[0x3E] << 16) | ((unsigned)hdr[0x3F] << 24));
    if (pe < 0 || pe + 24 + 70 > (int)got) return PyLong_FromLong(0);
    if (hdr[pe] != 'P' || hdr[pe + 1] != 'E' || hdr[pe + 2] != 0 || hdr[pe + 3] != 0) return PyLong_FromLong(0);
    unsigned magic = (unsigned)hdr[pe + 24] | ((unsigned)hdr[pe + 25] << 8);
    if (magic != 0x20B && magic != 0x10B) return PyLong_FromLong(0);
    unsigned sub = (unsigned)hdr[pe + 24 + 68] | ((unsigned)hdr[pe + 24 + 69] << 8);
    return PyLong_FromLong(sub == 2 ? 1 : 0);
}

static PyMethodDef vf_methods[] = {
    {"cmd_create", m_cmd_create, METH_VARARGS, "create zip archive"},
    {"cmd_extract", m_cmd_extract, METH_VARARGS, "extract zip archive"},
    {"cmd_list", m_cmd_list, METH_VARARGS, "list zip archive"},
    {"cmd_info", m_cmd_info, METH_VARARGS, "archive info"},
    {"cmd_test", m_cmd_test, METH_VARARGS, "test archive integrity"},
    {"cmd_help", m_cmd_help, METH_VARARGS, "print help"},
    {"cmd_version", m_cmd_version, METH_VARARGS, "print version"},
    {"cmd_unknown", m_cmd_unknown, METH_VARARGS, "unknown command"},
    {"cmd_external_candidate", m_cmd_external_candidate, METH_VARARGS, "check whether CLI archive is external"},
    {"cmd_external", m_cmd_external, METH_VARARGS, "external-format CLI dispatch (7za/bsdtar)"},
    {"finish", m_finish, METH_VARARGS, "exit with code"},
    {"gui_open", m_gui_open_py, METH_VARARGS, "open GUI window"},
    {"gui_tick", m_gui_tick_py, METH_VARARGS, "pump GUI messages and animate"},
    {"gui_close", m_gui_close_py, METH_VARARGS, "close GUI window and release resources"},
    {"is_gui_build", m_is_gui_build, METH_VARARGS, "check whether this exe is the GUI build"},
    {"gui_selftest", m_gui_selftest, METH_VARARGS, "headless GUI render self-test"},
    {"gui_selftest_rewrite", m_gui_selftest_rewrite, METH_VARARGS, "headless GUI rewrite self-test"},
    {"gui_selftest_external", m_gui_selftest_external, METH_VARARGS, "headless external-format backend self-test"},
    {"gui_selftest_password", m_gui_selftest_password, METH_VARARGS, "headless password archive self-test"},
    {"gui_selftest_encrypt", m_gui_selftest_encrypt, METH_VARARGS, "headless encrypted archive creation self-test"},
    {"gui_selftest_edit", m_gui_selftest_edit, METH_VARARGS, "headless 7za edit self-test"},
    {"gui_selftest_add", m_gui_selftest_add, METH_VARARGS, "headless 7za add self-test"},
    {"gui_selftest_textpreview", m_gui_selftest_textpreview, METH_VARARGS, "headless text preview decoder self-test"},
    {"gui_selftest_imagepreview", m_gui_selftest_imagepreview, METH_VARARGS, "headless image preview decode self-test"},
    {"gui_selftest_quick", m_gui_selftest_quick, METH_VARARGS, "headless quick-extract self-test"},
    {"gui_selftest_comment", m_gui_selftest_comment, METH_VARARGS, "headless ZIP comment self-test"},
    {"gui_selftest_drag", m_gui_selftest_drag, METH_VARARGS, "headless drag-out extraction/CF_HDROP self-test"},
    {NULL, NULL, 0, NULL}
};

static struct PyModuleDef vf_module = {
    PyModuleDef_HEAD_INIT,
    "vefurl_zip",
    "Vefurl ZIP bridge (miniz + Win32 Unicode file I/O)",
    -1,
    vf_methods,
    NULL, NULL, NULL, NULL
};

PyMODINIT_FUNC PyInit_vefurl_zip(void)
{
    return PyModule_Create(&vf_module);
}
