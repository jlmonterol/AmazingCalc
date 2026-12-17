/* fileio.c — acceso a archivos con rutas en UTF-8.
 * En Windows, fopen no entiende UTF-8 (p. ej. "C:\Users\José\..."), así que se
 * convierte la ruta a UTF-16 y se usa _wfopen. Es el único código dependiente
 * del sistema operativo dentro del motor. */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include "internal.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#include <wchar.h>

/* convierte una ruta UTF-8 a UTF-16 (Windows); 0 si no cabe */
static int to_wide(const char *s, wchar_t *out, int n)
{
    return MultiByteToWideChar(CP_UTF8, 0, s, -1, out, n) > 0;
}

/* fopen que acepta rutas UTF-8 con acentos también en Windows */
FILE *calc_fopen(const char *path, const char *mode)
{
    wchar_t wp[2048], wm[16];
    if (!to_wide(path, wp, 2048) || !to_wide(mode, wm, 16)) return NULL;
    return _wfopen(wp, wm);
}

/* crea una carpeta; 1 si se creó o ya existía */
int calc_mkdir(const char *path)
{
    wchar_t wp[2048];
    if (!to_wide(path, wp, 2048)) return 0;
    return CreateDirectoryW(wp, NULL) || GetLastError() == ERROR_ALREADY_EXISTS;
}

/* fecha de modificación de un archivo (en unidades de 100 ns), o -1 si no existe */
long long calc_file_mtime(const char *path)
{
    wchar_t wp[2048];
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!to_wide(path, wp, 2048) || !GetFileAttributesExW(wp, GetFileExInfoStandard, &fa)) return -1;
    return (long long)(((unsigned long long)fa.ftLastWriteTime.dwHighDateTime << 32) | fa.ftLastWriteTime.dwLowDateTime)
           ^ ((long long)fa.nFileSizeLow << 1);   /* el tamaño también cuenta: dos guardados en el mismo instante */
}

/* 1 si existe el archivo o la carpeta */
int calc_file_exists(const char *path)
{
    wchar_t wp[2048];
    return to_wide(path, wp, 2048) && GetFileAttributesW(wp) != INVALID_FILE_ATTRIBUTES;
}

/* borra una carpeta vacía */
int calc_rmdir(const char *path)
{
    wchar_t wp[2048];
    return to_wide(path, wp, 2048) && RemoveDirectoryW(wp);
}

/* cambia el nombre (o la carpeta) de un archivo; no reemplaza uno que ya exista */
int calc_rename(const char *from, const char *to)
{
    wchar_t a[2048], b[2048];
    return to_wide(from, a, 2048) && to_wide(to, b, 2048) && MoveFileW(a, b);
}

/* borra un archivo, aunque sea de sólo lectura; 1 si se borró o no existía */
int calc_remove(const char *path)
{
    wchar_t wp[2048];
    if (!to_wide(path, wp, 2048)) return 0;
    DWORD at = GetFileAttributesW(wp);
    if (at == INVALID_FILE_ATTRIBUTES) return 1;
    if (at & FILE_ATTRIBUTE_READONLY) SetFileAttributesW(wp, at & ~(DWORD)FILE_ATTRIBUTE_READONLY);
    return DeleteFileW(wp) != 0;
}

/* marca un archivo como de sólo lectura (on = 1) o lo desmarca */
int calc_set_readonly(const char *path, int on)
{
    wchar_t wp[2048];
    if (!to_wide(path, wp, 2048)) return 0;
    DWORD at = GetFileAttributesW(wp);
    if (at == INVALID_FILE_ATTRIBUTES) return 0;
    at = on ? (at | FILE_ATTRIBUTE_READONLY) : (at & ~(DWORD)FILE_ATTRIBUTE_READONLY);
    return SetFileAttributesW(wp, at) != 0;
}

/* nombres de los archivos (no carpetas) de dir, hasta max; devuelve cuántos hay */
int calc_list_dir(const char *dir, char (*names)[256], int max)
{
    wchar_t wp[2048];
    char pat[2100];
    snprintf(pat, sizeof pat, "%s\\*", dir);
    if (!to_wide(pat, wp, 2048)) return 0;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(wp, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    int n = 0;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        char u[256];
        if (!WideCharToMultiByte(CP_UTF8, 0, fd.cFileName, -1, u, sizeof u, NULL, NULL)) continue;
        if (n < max) memcpy(names[n], u, sizeof u);
        n++;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return n;
}

#else
#include <dirent.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>

int calc_file_exists(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0;
}

int calc_rmdir(const char *path)
{
    return rmdir(path) == 0;
}

int calc_rename(const char *from, const char *to)
{
    if (calc_file_exists(to)) return 0;
    return rename(from, to) == 0;
}

int calc_remove(const char *path)
{
    return remove(path) == 0 || !calc_file_exists(path);
}

int calc_set_readonly(const char *path, int on)
{
    struct stat st;
    if (stat(path, &st) != 0) return 0;
    mode_t m = on ? (st.st_mode & ~(mode_t)0222) : (st.st_mode | S_IWUSR);
    return chmod(path, m) == 0;
}

int calc_list_dir(const char *dir, char (*names)[256], int max)
{
    DIR *d = opendir(dir);
    if (!d) return 0;
    int n = 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        char p[2400];
        struct stat st;
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        if (stat(p, &st) != 0 || !S_ISREG(st.st_mode) || strlen(e->d_name) >= 256) continue;
        if (n < max) snprintf(names[n], 256, "%s", e->d_name);
        n++;
    }
    closedir(d);
    return n;
}

/* fopen que acepta rutas UTF-8 con acentos también en Windows */
FILE *calc_fopen(const char *path, const char *mode)
{
    return fopen(path, mode);
}

/* crea una carpeta; 1 si se creó o ya existía */
int calc_mkdir(const char *path)
{
    return mkdir(path, 0777) == 0 || errno == EEXIST;
}

/* fecha de modificación de un archivo (en nanosegundos), o -1 si no existe */
long long calc_file_mtime(const char *path)
{
    struct stat st;
    if (stat(path, &st) != 0) return -1;
    return ((long long)st.st_mtim.tv_sec * 1000000000LL + st.st_mtim.tv_nsec) ^ ((long long)st.st_size << 1);
}
#endif

/* copia un archivo (reemplaza el destino; la copia no queda de sólo lectura); 1 si se pudo */
int calc_copy_file(const char *from, const char *to)
{
    FILE *a = calc_fopen(from, "rb");
    if (!a) return 0;
    calc_remove(to);
    FILE *b = calc_fopen(to, "wb");
    if (!b) { fclose(a); return 0; }
    char buf[65536];
    size_t n;
    int ok = 1;
    while ((n = fread(buf, 1, sizeof buf, a)) > 0)
        if (fwrite(buf, 1, n, b) != n) { ok = 0; break; }
    if (ferror(a)) ok = 0;
    fclose(a);
    if (fclose(b) != 0) ok = 0;
    if (!ok) calc_remove(to);
    return ok;
}

/* lee un archivo completo en memoria (terminado en 0); *len = bytes leídos. NULL si falla */
char *calc_read_file(const char *path, size_t *len)
{
    FILE *f = calc_fopen(path, "rb");
    if (!f) return NULL;
    char *buf = NULL;
    size_t n = 0, cap = 0, got;
    char chunk[8192];
    while ((got = fread(chunk, 1, sizeof chunk, f)) > 0) {
        if (n + got + 1 > cap) {
            size_t nc = (n + got + 1) * 2;
            char *nb = realloc(buf, nc);
            if (!nb) { free(buf); fclose(f); return NULL; }
            buf = nb;
            cap = nc;
        }
        memcpy(buf + n, chunk, got);
        n += got;
    }
    fclose(f);
    if (!buf) {
        buf = malloc(1);
        if (!buf) return NULL;
    }
    buf[n] = '\0';
    /* quita la marca BOM de UTF-8 (la agregan el Bloc de notas y Excel) */
    if (n >= 3 && (unsigned char)buf[0] == 0xEF && (unsigned char)buf[1] == 0xBB && (unsigned char)buf[2] == 0xBF) {
        memmove(buf, buf + 3, n - 2);
        n -= 3;
    }
    if (len) *len = n;
    return buf;
}
