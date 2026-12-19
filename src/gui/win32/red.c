/* red.c — descarga HTTPS con WinHTTP (Windows), para las tasas de las monedas.
 *
 * net_get se llama desde un hilo aparte (no toca ventanas). Usa la configuración de proxy del
 * sistema, sigue las redirecciones y corta a los 20 s o a los 4 MB. */
#include "gui.h"
#include "monedas.h"

#include <winhttp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int net_get(const char *url, char **body, size_t *len, char *err, size_t errsz)
{
    *body = NULL;
    *len = 0;
    wchar_t *wurl = u8_to_w(url);
    if (!wurl) { snprintf(err, errsz, "%s", "?"); return 0; }
    URL_COMPONENTS uc = { sizeof uc };
    wchar_t host[256], path[2048];
    uc.lpszHostName = host;
    uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = 2048;
    wchar_t extra[1024];
    uc.lpszExtraInfo = extra;
    uc.dwExtraInfoLength = 1024;
    int ok = WinHttpCrackUrl(wurl, 0, 0, &uc) && uc.nScheme == INTERNET_SCHEME_HTTPS;
    free(wurl);
    if (!ok) { snprintf(err, errsz, "%s", T("dirección no válida")); return 0; }
    wcsncat(path, extra, 2047 - wcslen(path));

    HINTERNET ses = WinHttpOpen(L"AmazingCalc", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
                                WINHTTP_NO_PROXY_BYPASS, 0);
    if (!ses)   /* Windows anterior a 8.1: el proxy de la configuración de WinHTTP */
        ses = WinHttpOpen(L"AmazingCalc", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    HINTERNET con = ses ? WinHttpConnect(ses, host, uc.nPort, 0) : NULL;
    HINTERNET req = con ? WinHttpOpenRequest(con, L"GET", path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                             WINHTTP_FLAG_SECURE) : NULL;
    if (req) WinHttpSetTimeouts(req, 10000, 10000, 20000, 20000);
    ok = req && WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
         WinHttpReceiveResponse(req, NULL);
    DWORD status = 0, ssz = sizeof status;
    if (ok && (!WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                                    &status, &ssz, WINHTTP_NO_HEADER_INDEX) || status != 200)) {
        snprintf(err, errsz, T("el servidor respondió %lu"), (unsigned long)status);
        ok = -1;
    }
    size_t cap = 0;
    char *buf = NULL;
    while (ok == 1) {
        DWORD avail = 0, got = 0;
        if (!WinHttpQueryDataAvailable(req, &avail)) { ok = 0; break; }
        if (!avail) break;
        if (*len + avail + 1 > 4u << 20) { snprintf(err, errsz, "%s", T("respuesta demasiado grande")); ok = -1; break; }
        if (*len + avail + 1 > cap) {
            cap = (*len + avail + 1) * 2;
            char *nb = realloc(buf, cap);
            if (!nb) { ok = 0; break; }
            buf = nb;
        }
        if (!WinHttpReadData(req, buf + *len, avail, &got)) { ok = 0; break; }
        *len += got;
    }
    if (ok == 0) {
        DWORD e = GetLastError();
        if (e == ERROR_WINHTTP_TIMEOUT) snprintf(err, errsz, "%s", T("se agotó el tiempo de espera"));
        else if (e == ERROR_WINHTTP_NAME_NOT_RESOLVED || e == ERROR_WINHTTP_CANNOT_CONNECT)
            snprintf(err, errsz, "%s", T("sin conexión con el servidor"));
        else snprintf(err, errsz, T("error de red %lu"), (unsigned long)e);
    }
    if (req) WinHttpCloseHandle(req);
    if (con) WinHttpCloseHandle(con);
    if (ses) WinHttpCloseHandle(ses);
    if (ok != 1 || !buf) {
        if (ok == 1) snprintf(err, errsz, "%s", T("respuesta vacía"));
        free(buf);
        *len = 0;
        return 0;
    }
    buf[*len] = 0;
    *body = buf;
    return 1;
}
