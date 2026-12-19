/* red.c — descarga HTTPS con libcurl (Linux), para las tasas de las monedas.
 *
 * net_get se llama desde un hilo aparte (no toca la interfaz). Sigue las redirecciones, usa el
 * proxy de las variables de entorno (https_proxy...) y corta a los 20 s o a los 4 MB. */
#include "gui.h"
#include "monedas.h"

#include <curl/curl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { char *buf; size_t len, cap; int too_big; } Body;

static size_t on_data(char *ptr, size_t size, size_t n, void *ud)
{
    Body *b = ud;
    size_t add = size * n;
    if (b->len + add + 1 > 4u << 20) { b->too_big = 1; return 0; }
    if (b->len + add + 1 > b->cap) {
        size_t cap = (b->len + add + 1) * 2;
        char *nb = realloc(b->buf, cap);
        if (!nb) return 0;
        b->buf = nb;
        b->cap = cap;
    }
    memcpy(b->buf + b->len, ptr, add);
    b->len += add;
    b->buf[b->len] = 0;
    return add;
}

int net_get(const char *url, char **body, size_t *len, char *err, size_t errsz)
{
    static int inited;
    if (!inited) { curl_global_init(CURL_GLOBAL_DEFAULT); inited = 1; }   /* la primera vez, en el hilo de descarga */
    *body = NULL;
    *len = 0;
    CURL *h = curl_easy_init();
    if (!h) { snprintf(err, errsz, "%s", "curl"); return 0; }
    Body b = { 0 };
    curl_easy_setopt(h, CURLOPT_URL, url);
#if LIBCURL_VERSION_NUM >= 0x075500   /* 7.85: las opciones con texto */
    curl_easy_setopt(h, CURLOPT_PROTOCOLS_STR, "https");
    curl_easy_setopt(h, CURLOPT_REDIR_PROTOCOLS_STR, "https");
#else
    curl_easy_setopt(h, CURLOPT_PROTOCOLS, (long)CURLPROTO_HTTPS);
    curl_easy_setopt(h, CURLOPT_REDIR_PROTOCOLS, (long)CURLPROTO_HTTPS);
#endif
    curl_easy_setopt(h, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(h, CURLOPT_MAXREDIRS, 5L);
    curl_easy_setopt(h, CURLOPT_USERAGENT, "AmazingCalc");
    curl_easy_setopt(h, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(h, CURLOPT_TIMEOUT, 20L);
    curl_easy_setopt(h, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, on_data);
    curl_easy_setopt(h, CURLOPT_WRITEDATA, &b);
    CURLcode rc = curl_easy_perform(h);
    long status = 0;
    curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &status);
    curl_easy_cleanup(h);
    if (rc != CURLE_OK || status != 200 || !b.buf) {
        if (b.too_big) snprintf(err, errsz, "%s", T("respuesta demasiado grande"));
        else if (rc == CURLE_OPERATION_TIMEDOUT) snprintf(err, errsz, "%s", T("se agotó el tiempo de espera"));
        else if (rc == CURLE_COULDNT_RESOLVE_HOST || rc == CURLE_COULDNT_CONNECT) snprintf(err, errsz, "%s", T("sin conexión con el servidor"));
        else if (rc != CURLE_OK) snprintf(err, errsz, T("error de red %lu"), (unsigned long)rc);
        else if (status != 200) snprintf(err, errsz, T("el servidor respondió %lu"), (unsigned long)status);
        else snprintf(err, errsz, "%s", T("respuesta vacía"));
        free(b.buf);
        return 0;
    }
    *body = b.buf;
    *len = b.len;
    return 1;
}
