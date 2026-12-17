/* editor.c — editor de programas (.ncp): barra de botones, área de código con sangría
 * automática, ejecución con F5 y panel de salida donde aparecen print() y los errores. */
#include "gui.h"

#include <commdlg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

/* identificadores de los controles */
enum { IDE_RUN = 100, IDE_NEW, IDE_OPEN, IDE_SAVE, IDE_SAVEAS, IDE_FILE, IDE_CODE, IDE_OUTLABEL, IDE_OUT };

static HWND h_run, h_new, h_open, h_save, h_saveas;   /* botones */
static HWND h_file;                 /* ruta del archivo abierto */
static HWND h_code;                 /* área de código */
static HWND h_outlabel, h_out;      /* rótulo y panel de salida */
static wchar_t file_path[MAX_PATH]; /* archivo abierto; vacío = programa nuevo */

/* programa de ejemplo que se muestra al abrir el editor (se traduce entero) */
static const char STARTER[] =
    "# Programa de AmazingCalc. Pulse F5 para ejecutarlo.\r\n"
    "# Las funciones y variables definidas aquí quedan disponibles en la calculadora.\r\n"
    "\r\n"
    "func cuadrado(x)\r\n"
    "    return x^2\r\n"
    "end\r\n"
    "\r\n"
    "for i = 1 to 5\r\n"
    "    print(i, cuadrado(i))\r\n"
    "end\r\n";

/* ---------- título y archivos ---------- */

/* nombre del archivo abierto, sin la carpeta */
static const wchar_t *file_name(void)
{
    if (!file_path[0]) return TW("sin título");
    const wchar_t *s = wcsrchr(file_path, L'\\');
    return s ? s + 1 : file_path;
}

/* título de la ventana (con * si hay cambios sin guardar) y ruta del archivo */
static void update_title(void)
{
    if (!g.editor) return;
    wchar_t t[MAX_PATH + 64];
    int mod = (int)SendMessageW(h_code, EM_GETMODIFY, 0, 0);
    _snwprintf(t, MAX_PATH + 64, L"%ls%ls — %ls", file_name(), mod ? L" *" : L"", TW("Editor de programas"));
    t[MAX_PATH + 63] = 0;
    SetWindowTextW(g.editor, t);
    SetWindowTextW(h_file, file_path[0] ? file_path : TW("(programa nuevo, sin guardar)"));
}

/* abre un archivo .ncp (UTF-8) en el área de código; 0 si falla */
static int load_file(const wchar_t *path)
{
    FILE *f = _wfopen(path, L"rb");
    if (!f) { MessageBoxW(g.editor, TW("No se pudo abrir el archivo."), APP_NAME, MB_OK | MB_ICONWARNING); return 0; }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n < 0 || n > 16 * 1024 * 1024) { fclose(f); return 0; }
    char *raw = malloc((size_t)n + 1);
    /* espacio para convertir cada \n en \r\n */
    char *crlf = malloc((size_t)n * 2 + 1);
    if (!raw || !crlf) { free(raw); free(crlf); fclose(f); return 0; }
    size_t got = fread(raw, 1, (size_t)n, f);
    fclose(f);
    raw[got] = 0;
    const char *s = raw;
    if (got >= 3 && (unsigned char)s[0] == 0xEF && (unsigned char)s[1] == 0xBB && (unsigned char)s[2] == 0xBF) s += 3;
    size_t j = 0;
    for (; *s; s++) {
        if (*s == '\r') continue;
        if (*s == '\n') crlf[j++] = '\r';
        crlf[j++] = *s;
    }
    crlf[j] = 0;
    wchar_t *w = u8_to_w(crlf);
    free(raw);
    free(crlf);
    if (!w) return 0;
    SetWindowTextW(h_code, w);
    free(w);
    wcsncpy(file_path, path, MAX_PATH - 1);
    file_path[MAX_PATH - 1] = 0;
    SendMessageW(h_code, EM_SETMODIFY, FALSE, 0);
    update_title();
    return 1;
}

/* guarda el código en path (UTF-8, con saltos de línea \n); 0 si falla */
static int write_file(const wchar_t *path)
{
    char *u = window_text_u8(h_code);
    if (!u) return 0;
    FILE *f = _wfopen(path, L"wb");
    if (!f) { free(u); MessageBoxW(g.editor, TW("No se pudo guardar el archivo."), APP_NAME, MB_OK | MB_ICONWARNING); return 0; }
    for (const char *p = u; *p; p++) if (*p != '\r') fputc(*p, f);
    int ok = fclose(f) == 0;
    free(u);
    if (!ok) return 0;
    if (path != file_path) {
        wcsncpy(file_path, path, MAX_PATH - 1);
        file_path[MAX_PATH - 1] = 0;
    }
    SendMessageW(h_code, EM_SETMODIFY, FALSE, 0);
    update_title();
    return 1;
}

/* cuadro Abrir o Guardar como; deja la ruta elegida en out (MAX_PATH) */
static int choose_file(int save, wchar_t *out)
{
    wchar_t filter[256];
    ncp_filter(filter, 256);
    OPENFILENAMEW of = { sizeof of };
    out[0] = 0;
    if (save && file_path[0]) wcscpy(out, file_path);
    of.hwndOwner = g.editor;
    of.lpstrFilter = filter;
    of.lpstrFile = out;
    of.nMaxFile = MAX_PATH;
    of.lpstrDefExt = L"ncp";
    if (save) {
        of.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
        return GetSaveFileNameW(&of);
    }
    of.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    return GetOpenFileNameW(&of);
}

/* Guardar (as = 0) o Guardar como (as = 1) */
static int save(int as)
{
    wchar_t path[MAX_PATH];
    if (!as && file_path[0]) return write_file(file_path);
    if (!choose_file(1, path)) return 0;
    return write_file(path);
}

/* si hay cambios sin guardar pregunta Sí / No / Cancelar; 0 si el usuario cancela */
int editor_confirm_close(void)
{
    if (!g.editor || !SendMessageW(h_code, EM_GETMODIFY, 0, 0)) return 1;
    wchar_t q[MAX_PATH + 64];
    _snwprintf(q, MAX_PATH + 64, TW("¿Guardar los cambios en %ls?"), file_name());
    q[MAX_PATH + 63] = 0;
    int r = MessageBoxW(g.editor, q, TW("Editor de programas"), MB_YESNOCANCEL | MB_ICONQUESTION);
    if (r == IDCANCEL) return 0;
    if (r == IDYES) return save(0);
    return 1;
}

/* ---------- ejecución ---------- */

void editor_append_output(const char *text)
{
    if (!g.editor) { app_print_line(text); return; }
    size_t n = strlen(text);
    char *crlf = malloc(n * 2 + 3);
    if (!crlf) return;
    size_t j = 0;
    for (size_t i = 0; i < n; i++) {
        if (text[i] == '\n') crlf[j++] = '\r';
        crlf[j++] = text[i];
    }
    crlf[j++] = '\r';
    crlf[j++] = '\n';
    crlf[j] = 0;
    wchar_t *w = u8_to_w(crlf);
    free(crlf);
    if (!w) return;
    int len = GetWindowTextLengthW(h_out);
    SendMessageW(h_out, EM_SETSEL, (WPARAM)len, len);
    SendMessageW(h_out, EM_REPLACESEL, FALSE, (LPARAM)w);
    free(w);
}

/* selecciona la línea indicada en un mensaje de error "... (línea N...)" (o "(line N...)") */
static void select_error_line(const char *err)
{
    const char *word = "línea ";
    const char *p = strstr(err, word);
    if (!p) { word = "line "; p = strstr(err, word); }
    if (!p) return;
    int line = atoi(p + strlen(word));
    if (line < 1) return;
    int start = (int)SendMessageW(h_code, EM_LINEINDEX, (WPARAM)(line - 1), 0);
    if (start < 0) return;
    int len = (int)SendMessageW(h_code, EM_LINELENGTH, (WPARAM)start, 0);
    SendMessageW(h_code, EM_SETSEL, (WPARAM)start, start + len);
    SendMessageW(h_code, EM_SCROLLCARET, 0, 0);
}

/* ejecuta el código del editor y muestra el resultado o el error en la salida */
static void run_program(void)
{
    char *src = window_text_u8(h_code);
    if (!src) return;
    SetWindowTextW(h_out, L"");
    HCURSOR old = SetCursor(LoadCursorW(NULL, (LPCWSTR)IDC_WAIT));

    char out[1024], err[512];
    /* los programas se escriben en decimal, como los archivos .ncp, aunque la calculadora esté en hexadecimal */
    int in_base = calc_get_input_base(g.calc);
    calc_set_input_base(g.calc, 10);
    g.print_target = PRINT_EDITOR;
    CalcStatus st = calc_eval_text(g.calc, src, out, sizeof out, err, sizeof err);
    g.print_target = PRINT_MAIN;
    calc_set_input_base(g.calc, in_base);
    SetCursor(old);

    char line[1200];
    switch (st) {
    case CALC_VALUE: snprintf(line, sizeof line, "= %s", out); break;
    case CALC_TEXT:  snprintf(line, sizeof line, "= \"%s\"", out); break;
    case CALC_NOVALUE: snprintf(line, sizeof line, "\xE2\x9C\x93 %s", T("Programa ejecutado.")); break;
    default: snprintf(line, sizeof line, "\xE2\x9C\x97 %s: %s", T("Error"), err); break;
    }
    editor_append_output(line);
    free(src);
    SetFocus(h_code);
    if (st == CALC_ERROR) select_error_line(err);
    app_after_run();
}

/* ---------- edición: Tab, sangría automática y atajos ---------- */

/* 1 si la línea abre un bloque (func, if, elif, else, while, for): la siguiente lleva más sangría */
static int starts_block(const wchar_t *line)
{
    while (*line == L' ' || *line == L'\t') line++;
    static const wchar_t *const kw[] = { L"func", L"if", L"elif", L"else", L"while", L"for", NULL };
    for (int i = 0; kw[i]; i++) {
        size_t n = wcslen(kw[i]);
        if (wcsncmp(line, kw[i], n) == 0 && (line[n] == 0 || line[n] == L' ' || line[n] == L'(' || line[n] == L'\t'))
            return 1;
    }
    return 0;
}

/* subclase del área de código: F5, Ctrl+S/O/N/A, Tab de 4 espacios y sangría al pulsar Enter */
static LRESULT CALLBACK code_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR ref)
{
    (void)id; (void)ref;
    if (msg == WM_KEYDOWN) {
        int ctrl = GetKeyState(VK_CONTROL) < 0;
        if (wp == VK_F5) { run_program(); return 0; }
        if (ctrl && wp == 'S') { save(0); return 0; }
        if (ctrl && wp == 'O') { SendMessageW(g.editor, WM_COMMAND, IDE_OPEN, 0); return 0; }
        if (ctrl && wp == 'N') { SendMessageW(g.editor, WM_COMMAND, IDE_NEW, 0); return 0; }
        if (ctrl && wp == 'A') { SendMessageW(h, EM_SETSEL, 0, -1); return 0; }
        if (wp == VK_TAB && !ctrl) { SendMessageW(h, EM_REPLACESEL, TRUE, (LPARAM)L"    "); return 0; }
    }
    if (msg == WM_CHAR) {
        if (wp == L'\t' || wp == 1 /* Ctrl+A */) return 0;
        if (wp == L'\r') {
            /* copia la sangría de la línea actual y agrega un nivel tras func/if/while/for */
            DWORD s, e;
            SendMessageW(h, EM_GETSEL, (WPARAM)&s, (LPARAM)&e);
            int line = (int)SendMessageW(h, EM_LINEFROMCHAR, s, 0);
            wchar_t buf[1024];
            *(WORD *)buf = 1023;
            int n = (int)SendMessageW(h, EM_GETLINE, (WPARAM)line, (LPARAM)buf);
            buf[n] = 0;
            int lstart = (int)SendMessageW(h, EM_LINEINDEX, (WPARAM)line, 0);
            if ((int)s - lstart < n) buf[(int)s - lstart] = 0;   /* sólo lo que queda antes del cursor */
            wchar_t indent[256];
            int k = 0;
            while (k < 200 && (buf[k] == L' ' || buf[k] == L'\t')) { indent[k] = buf[k]; k++; }
            if (starts_block(buf)) for (int i = 0; i < 4; i++) indent[k++] = L' ';
            indent[k] = 0;
            LRESULT r = DefSubclassProc(h, msg, wp, lp);
            if (k) SendMessageW(h, EM_REPLACESEL, TRUE, (LPARAM)indent);
            return r;
        }
    }
    return DefSubclassProc(h, msg, wp, lp);
}

/* ---------- ventana ---------- */

/* coloca botones, código (68 % del alto) y salida */
static void layout(HWND hwnd)
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    int m = S(8), bh = S(30), x = m;
    HWND btns[] = { h_run, h_new, h_open, h_save, h_saveas };
    int widths[] = { S(130), S(70), S(80), S(80), S(110) };
    for (int i = 0; i < 5; i++) {
        MoveWindow(btns[i], x, m, widths[i], bh, TRUE);
        x += widths[i] + S(6);
    }
    MoveWindow(h_file, x + S(6), m, rc.right - x - S(6) - m, bh, TRUE);

    int top = m + bh + m;
    int avail = rc.bottom - top - m;
    int code_h = avail * 68 / 100;
    int label_h = S(22);
    MoveWindow(h_code, m, top, rc.right - 2 * m, code_h, TRUE);
    MoveWindow(h_outlabel, m, top + code_h + S(4), rc.right - 2 * m, label_h, TRUE);
    int oy = top + code_h + S(4) + label_h;
    MoveWindow(h_out, m, oy, rc.right - 2 * m, rc.bottom - oy - m, TRUE);
}

/* cambió el DPI: aplica las fuentes nuevas */
void editor_fonts_changed(void)
{
    if (!g.editor) return;
    set_font_tree(g.editor, g.font_ui);
    SendMessageW(h_code, WM_SETFONT, (WPARAM)g.font_mono, TRUE);
    SendMessageW(h_out, WM_SETFONT, (WPARAM)g.font_mono, TRUE);
    layout(g.editor);
}

/* cambio de idioma: botones, título y ruta */
void editor_relabel(void)
{
    if (!g.editor) return;
    SetWindowTextW(h_run, TW("▶  Ejecutar (F5)"));
    SetWindowTextW(h_new, TW("Nuevo"));
    SetWindowTextW(h_open, TW("Abrir..."));
    SetWindowTextW(h_save, TW("Guardar"));
    SetWindowTextW(h_saveas, TW("Guardar como..."));
    SetWindowTextW(h_outlabel, TW("Salida"));
    update_title();
}

/* procedimiento de la ventana del editor (mensajes de Windows) */
static LRESULT CALLBACK editor_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE: {
        g.editor = hwnd;
        HINSTANCE in = g.inst;
        h_run    = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDE_RUN, in, NULL);
        h_new    = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDE_NEW, in, NULL);
        h_open   = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDE_OPEN, in, NULL);
        h_save   = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDE_SAVE, in, NULL);
        h_saveas = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDE_SAVEAS, in, NULL);
        tr_tooltip(h_run, "Ejecuta el programa (F5). Lo que define queda disponible en la calculadora.");
        tr_tooltip(h_new, "Empieza un programa nuevo.");
        tr_tooltip(h_open, "Abre un programa .ncp.");
        tr_tooltip(h_save, "Guarda el programa (Ctrl+S).");
        tr_tooltip(h_saveas, "Guarda el programa con otro nombre.");
        h_file   = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE | SS_PATHELLIPSIS | SS_NOPREFIX, 0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDE_FILE, in, NULL);
        h_code   = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                       WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE | ES_AUTOVSCROLL |
                       ES_AUTOHSCROLL | ES_WANTRETURN | ES_NOHIDESEL,
                       0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDE_CODE, in, NULL);
        h_outlabel = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE, 0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDE_OUTLABEL, in, NULL);
        h_out    = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                       WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY,
                       0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDE_OUT, in, NULL);
        SendMessageW(h_code, EM_SETLIMITTEXT, 0, 0);
        SendMessageW(h_out, EM_SETLIMITTEXT, 0, 0);
        SetWindowSubclass(h_code, code_proc, 1, 0);
        editor_fonts_changed();
        file_path[0] = 0;   /* el ejemplo no pertenece al archivo que se editó antes */
        SetWindowTextW(h_code, TW(STARTER));
        SendMessageW(h_code, EM_SETMODIFY, FALSE, 0);
        editor_relabel();
        return 0;
    }
    case WM_SIZE:
        layout(hwnd);
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mm = (MINMAXINFO *)lp;
        mm->ptMinTrackSize.x = S(560);
        mm->ptMinTrackSize.y = S(320);
        return 0;
    }
    case WM_SETFOCUS:
        SetFocus(h_code);
        return 0;
    case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORBTN:
        /* la salida (de sólo lectura) va sobre el color de panel, como el código */
        return theme_ctlcolor(msg, wp, lp);
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDE_RUN: run_program(); break;
        case IDE_NEW:
            if (editor_confirm_close()) {
                SetWindowTextW(h_code, L"");
                file_path[0] = 0;
                SendMessageW(h_code, EM_SETMODIFY, FALSE, 0);
                update_title();
            }
            SetFocus(h_code);
            break;
        case IDE_OPEN: {
            wchar_t path[MAX_PATH];
            if (editor_confirm_close() && choose_file(0, path)) load_file(path);
            SetFocus(h_code);
            break;
        }
        case IDE_SAVE:   save(0); SetFocus(h_code); break;
        case IDE_SAVEAS: save(1); SetFocus(h_code); break;
        case IDE_CODE:
            if (HIWORD(wp) == EN_CHANGE) update_title();
            break;
        }
        return 0;
    case WM_DPICHANGED: {
        RECT *r = (RECT *)lp;
        SetWindowPos(hwnd, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_CLOSE:
        if (editor_confirm_close()) DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        g.editor = NULL;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* abre el editor de programas (o lo trae al frente) */
void editor_show(void)
{
    if (g.editor) {
        if (IsIconic(g.editor)) ShowWindow(g.editor, SW_RESTORE);
        SetForegroundWindow(g.editor);
        return;
    }
    static int registered;
    if (!registered) {
        WNDCLASSEXW wc = { sizeof wc };
        wc.lpfnWndProc = editor_proc;
        wc.hInstance = g.inst;
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"AmazingCalcEditor";
        wc.hIcon = LoadIconW(g.inst, MAKEINTRESOURCEW(1));
        RegisterClassExW(&wc);
        registered = 1;
    }
    HWND h = CreateWindowExW(0, L"AmazingCalcEditor", TW("Editor de programas"), WS_OVERLAPPEDWINDOW,
                             CW_USEDEFAULT, CW_USEDEFAULT, S(760), S(600), NULL, NULL, g.inst, NULL);
    if (!h) return;
    theme_apply(h);
    ShowWindow(h, SW_SHOWNORMAL);
    SetFocus(h_code);
}
