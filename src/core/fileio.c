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

#else
#include <sys/stat.h>
#include <sys/types.h>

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
