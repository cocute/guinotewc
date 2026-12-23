/*
 * Guiñote de Sobremesa CE - guiñote a 101 contra rivales con voz
 * para la radio del coche: Windows Embedded Compact 7 (Win32 nativo, ARM).
 * También compila para Windows de PC (ventana de 800x480).
 *
 * Es la adaptación del juego web "Guiñote de Sobremesa" (carpeta original/):
 * mismas reglas, misma inteligencia del rival, mismas frases y voces.
 *
 *   graficos.bin  cartas, reverso y retratos (lo genera herramientas/graficos.py);
 *                 va dentro del .exe como recurso.
 *   voces\        frases de los rivales en WAV (herramientas/voces.sh); opcional.
 *   Guinote.ini   configuración (volumen, voces...).
 *   Guinote.dat   lo escribe la app: ranking, preferencias y partida a medias.
 *
 * Compilando con -DPREVIEW (Linux + cairo) genera capturas PNG con el mismo
 * código de dibujo y simula partidas para probar las reglas:
 *     ./preview 800 480 salida.png ESCENA [semilla]
 *     ./preview prueba [partidas]
 *
 * Igual que EstacionCE y ResultadosCE: solo primitivas GDI que existen en
 * Windows CE (nada de Arc/Pie/GradientFill/MoveToEx) y nada de swprintf.
 * Los textos son UTF-8 en el código y se convierten al dibujar.
 */

#include <string.h>
#include <stdlib.h>
#include <math.h>

#ifdef PREVIEW
#include <stdio.h>
#include <cairo/cairo.h>
typedef unsigned long COLORREF;
typedef unsigned long DWORD;
#define RGB(r,g,b) ((COLORREF)(((r)&255)|(((g)&255)<<8)|(((b)&255)<<16)))
#define GetRValue(c) ((int)((c)&255))
#define GetGValue(c) ((int)(((c)>>8)&255))
#define GetBValue(c) ((int)(((c)>>16)&255))
#else
#include <windows.h>
#include <mmsystem.h>
#endif

#include "frases.h"
#include "textos.h"

#define PI 3.14159265358979

/* ======================= colores (los del juego web) ======================= */

#define C_FONDO1   RGB(38, 61, 50)
#define C_FONDO2   RGB(14, 25, 21)
#define C_PANEL    RGB(25, 48, 40)
#define C_PANEL2   RGB(19, 36, 30)
#define C_PULSADO  RGB(52, 84, 70)
#define C_BORDE    RGB(78, 88, 66)
#define C_CREMA    RGB(252, 241, 218)
#define C_PAPEL    RGB(246, 236, 215)
#define C_TINTA    RGB(32, 52, 43)
#define C_ORO      RGB(240, 199, 122)
#define C_ORO2     RGB(214, 173, 102)
#define C_SUAVE    RGB(198, 214, 201)
#define C_GRIS     RGB(140, 160, 150)
#define C_BUENAS   RGB(143, 227, 154)
#define C_ROJO     RGB(214, 84, 70)
#define C_VERDE    RGB(80, 170, 100)
#define C_NEGRO    RGB(8, 14, 12)
#define C_DORSO    RGB(138, 51, 56)

static const char *PALO_NOMBRE[4] = { "Oros", "Copas", "Espadas", "Bastos" };
static const COLORREF PALO_COLOR[4] = { RGB(193, 138, 22), RGB(164, 45, 45), RGB(64, 107, 122), RGB(81, 119, 58) };
static const char *RANGO_NOMBRE[10] = { "As", "Dos", "Tres", "Cuatro", "Cinco", "Seis", "Siete", "Sota", "Caballo", "Rey" };

/* ======================= cadenas UTF-8 ======================= */

static void cat(char *d, const char *s) { strcat(d, s); }
static void catInt(char *d, int v)
{
    char t[16]; int i = 0, neg = v < 0;
    unsigned u = neg ? (unsigned)(-v) : (unsigned)v;
    do { t[i++] = (char)('0' + u % 10); u /= 10; } while (u);
    d += strlen(d);
    if (neg) *d++ = '-';
    while (i) *d++ = t[--i];
    *d = 0;
}
/* número de letras (no de bytes) de un texto UTF-8 */
/* rellena los huecos {1} {2} {3} de una plantilla de textos.h */
static void txf(char *d, const char *p, const char *a, const char *b, const char *c)
{
    while (*p) {
        if (p[0] == '{' && p[1] >= '1' && p[1] <= '3' && p[2] == '}') {
            const char *v = p[1] == '1' ? a : p[1] == '2' ? b : c;
            if (v) { strcpy(d, v); d += strlen(d); }
            p += 3;
        } else *d++ = *p++;
    }
    *d = 0;
}
/* número como texto (4 huecos que se van turnando) */
static const char *num(int v)
{
    static char b[4][16];
    static int k = 0;
    k = (k + 1) & 3; b[k][0] = 0; catInt(b[k], v);
    return b[k];
}
#define PALO_TX(p) (TXT[g_ui][TX_PALO1 + (p)])
#define RANGO_TX(i) (TXT[g_ui][TX_RANGO1 + (i)])
#define PAPEL_TX(r) (TXT[g_ui][TX_PAPEL1 + (r)])
static char g_nombre[64] = "";   /* nombre del jugador (Ajustes); vacío = "Tú" */
static const char *nombreYo(void) { return g_nombre[0] ? g_nombre : TX(TU); }
static const char *mas(int p) { static char b[60]; txf(b, TX(MAS_TANTOS), num(p), 0, 0); return b; }
static void nCartas(char *d, int n) { if (n == 1) strcpy(d, TX(UNA_CARTA)); else txf(d, TX(N_CARTAS), num(n), 0, 0); }
static int letras(const char *s) { int n = 0; while (*s) { if ((*s & 0xC0) != 0x80) n++; s++; } return n; }

/* ======================= capa de dibujo ======================= */

static int g_W = 800, g_H = 480;
static int g_esc = 100;                 /* escala en % respecto a 800x480 */
#define S(v) ((v) * g_esc / 100)

/* píxeles del fondo de pantalla (RGB565) para pintar imágenes y sombras a mano */
static unsigned short *g_px = NULL;     /* fila 0 */
static int g_paso = 0;                  /* píxeles por fila (negativo si el DIB va de abajo a arriba) */
#define RGB565(c) ((unsigned short)(((GetRValue(c) >> 3) << 11) | ((GetGValue(c) >> 2) << 5) | (GetBValue(c) >> 3)))
#define CLAVE 0xF81F

#ifdef PREVIEW
static cairo_t *cr;
static cairo_surface_t *g_sf;
static void pix_ini(void) { cairo_surface_flush(g_sf); }
static void pix_fin(void) { cairo_surface_mark_dirty(g_sf); }
static void col(COLORREF c)
{ cairo_set_source_rgb(cr, GetRValue(c)/255.0, GetGValue(c)/255.0, GetBValue(c)/255.0); }
static void d_rect(int x, int y, int w, int h, COLORREF c)
{ if (w <= 0 || h <= 0) return; cairo_new_path(cr); col(c); cairo_rectangle(cr, x, y, w, h); cairo_fill(cr); }
static void d_rrect(int x, int y, int w, int h, int r, COLORREF c)
{
    if (w <= 0 || h <= 0) return;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    if (r < 1) { d_rect(x, y, w, h, c); return; }
    cairo_new_path(cr); col(c); cairo_new_sub_path(cr);
    cairo_arc(cr, x+w-r, y+r, r, -PI/2, 0);   cairo_arc(cr, x+w-r, y+h-r, r, 0, PI/2);
    cairo_arc(cr, x+r, y+h-r, r, PI/2, PI);   cairo_arc(cr, x+r, y+r, r, PI, 3*PI/2);
    cairo_close_path(cr); cairo_fill(cr);
}
static void d_ellipse(int x, int y, int w, int h, COLORREF c)
{
    if (w <= 0 || h <= 0) return;
    cairo_new_path(cr); col(c); cairo_save(cr); cairo_translate(cr, x + w/2.0, y + h/2.0);
    cairo_scale(cr, w/2.0, h/2.0); cairo_arc(cr, 0, 0, 1, 0, 2*PI); cairo_restore(cr); cairo_fill(cr);
}
static void d_ring(int cx, int cy, int r, int t, COLORREF c)
{ cairo_new_path(cr); col(c); cairo_set_line_width(cr, t); cairo_arc(cr, cx, cy, r, 0, 2*PI); cairo_stroke(cr); }
static void d_poly(const int *px, const int *py, int n, COLORREF c)
{
    int i; cairo_new_path(cr); col(c); cairo_move_to(cr, px[0], py[0]);
    for (i = 1; i < n; i++) cairo_line_to(cr, px[i], py[i]);
    cairo_close_path(cr); cairo_fill(cr);
}
static void d_line(int x1, int y1, int x2, int y2, int t, COLORREF c)
{
    cairo_new_path(cr); col(c); cairo_set_line_width(cr, t); cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_move_to(cr, x1, y1); cairo_line_to(cr, x2, y2); cairo_stroke(cr);
}
static void fuente(int alto, int negrita)
{
    cairo_select_font_face(cr, "DejaVu Sans", CAIRO_FONT_SLANT_NORMAL,
                           negrita ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, alto);
}
static int d_medirN(const char *s, int n, int alto, int negrita)
{
    char u[1024]; cairo_text_extents_t e;
    if (n > 1000) n = 1000;
    memcpy(u, s, n); u[n] = 0;
    fuente(alto, negrita);
    cairo_text_extents(cr, u, &e);
    return (int)(e.x_advance + 0.5);
}
static void d_text1(int x, int y, int w, int h, const char *s, int alto, int negrita, COLORREF c, int al)
{
    cairo_text_extents_t e; cairo_font_extents_t fe; double tx;
    fuente(alto, negrita);
    cairo_text_extents(cr, s, &e); cairo_font_extents(cr, &fe);
    tx = al == 0 ? x : al == 1 ? x + (w - e.x_advance)/2 : x + w - e.x_advance;
    cairo_new_path(cr); col(c); cairo_move_to(cr, tx, y + h/2.0 + (fe.ascent - fe.descent)/2);
    cairo_show_text(cr, s);
}
#else
static HDC g_dc;
static void pix_ini(void)
{
#ifndef UNDER_CE
    GdiFlush();
#endif
}
static void pix_fin(void) { }
static void d_rect(int x, int y, int w, int h, COLORREF c)
{
    RECT r; HBRUSH b;
    if (w <= 0 || h <= 0) return;
    b = CreateSolidBrush(c);
    r.left = x; r.top = y; r.right = x + w; r.bottom = y + h;
    FillRect(g_dc, &r, b); DeleteObject(b);
}
static void selFill(COLORREF c, HBRUSH *b, HGDIOBJ *ob, HGDIOBJ *op)
{
    *b = CreateSolidBrush(c);
    *ob = SelectObject(g_dc, *b);
    *op = SelectObject(g_dc, GetStockObject(NULL_PEN));
}
static void unselFill(HBRUSH b, HGDIOBJ ob, HGDIOBJ op)
{ SelectObject(g_dc, ob); SelectObject(g_dc, op); DeleteObject(b); }
static void d_rrect(int x, int y, int w, int h, int r, COLORREF c)
{
    HBRUSH b; HGDIOBJ ob, op;
    if (w <= 0 || h <= 0) return;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    if (r < 1) { d_rect(x, y, w, h, c); return; }
    selFill(c, &b, &ob, &op); RoundRect(g_dc, x, y, x+w+1, y+h+1, 2*r, 2*r); unselFill(b, ob, op);
}
static void d_ellipse(int x, int y, int w, int h, COLORREF c)
{
    HBRUSH b; HGDIOBJ ob, op;
    if (w <= 0 || h <= 0) return;
    selFill(c, &b, &ob, &op); Ellipse(g_dc, x, y, x+w+1, y+h+1); unselFill(b, ob, op);
}
static void d_poly(const int *px, const int *py, int n, COLORREF c)
{
    POINT p[64]; int i; HBRUSH b; HGDIOBJ ob, op;
    for (i = 0; i < n && i < 64; i++) { p[i].x = px[i]; p[i].y = py[i]; }
    selFill(c, &b, &ob, &op); Polygon(g_dc, p, i); unselFill(b, ob, op);
}
static void d_ring(int cx, int cy, int r, int t, COLORREF c)
{
    HPEN p = CreatePen(PS_SOLID, t, c);
    HGDIOBJ op = SelectObject(g_dc, p), ob = SelectObject(g_dc, GetStockObject(NULL_BRUSH));
    Ellipse(g_dc, cx - r, cy - r, cx + r, cy + r);
    SelectObject(g_dc, op); SelectObject(g_dc, ob); DeleteObject(p);
}
static void d_line(int x1, int y1, int x2, int y2, int t, COLORREF c)
{
    POINT p[2]; HPEN pen = CreatePen(PS_SOLID, t, c); HGDIOBJ op = SelectObject(g_dc, pen);
    p[0].x = x1; p[0].y = y1; p[1].x = x2; p[1].y = y2;
    Polyline(g_dc, p, 2);
    SelectObject(g_dc, op); DeleteObject(pen);
}
/* UTF-8 -> UTF-16 */
static int u8a16(const char *s, int n, WCHAR *d, int max)
{
    int o = 0;
    const unsigned char *p = (const unsigned char *)s, *fin = p + n;
    while (p < fin && o < max - 1) {
        unsigned c = *p++;
        if (c >= 0xE0 && p + 2 <= fin) { c = ((c & 15) << 12) | ((p[0] & 63) << 6) | (p[1] & 63); p += 2; }
        else if (c >= 0xC0 && p < fin) { c = ((c & 31) << 6) | (*p & 63); p++; }
        d[o++] = (WCHAR)c;
    }
    d[o] = 0;
    return o;
}
/* cache de fuentes: crear una fuente en cada texto es lento en la radio */
static struct { int alto, negrita; HFONT f; } g_fuentes[24];
static int g_nfuentes = 0;
static HFONT fuente(int alto, int negrita)
{
    int i;
    LOGFONTW lf;
    for (i = 0; i < g_nfuentes; i++)
        if (g_fuentes[i].alto == alto && g_fuentes[i].negrita == negrita) return g_fuentes[i].f;
    memset(&lf, 0, sizeof(lf));
    lf.lfHeight = -alto; lf.lfWeight = negrita ? FW_BOLD : FW_NORMAL;
    lf.lfQuality = ANTIALIASED_QUALITY; wcscpy(lf.lfFaceName, L"Tahoma");
    if (g_nfuentes == 24) { DeleteObject(g_fuentes[0].f); memmove(g_fuentes, g_fuentes + 1, sizeof(g_fuentes[0]) * 23); g_nfuentes--; }
    g_fuentes[g_nfuentes].alto = alto; g_fuentes[g_nfuentes].negrita = negrita;
    g_fuentes[g_nfuentes].f = CreateFontIndirectW(&lf);
    return g_fuentes[g_nfuentes++].f;
}
static int d_medirN(const char *s, int n, int alto, int negrita)
{
    WCHAR w[512]; SIZE sz; HGDIOBJ of; int k = u8a16(s, n, w, 512);
    of = SelectObject(g_dc, fuente(alto, negrita));
    sz.cx = 0;
    GetTextExtentPoint32W(g_dc, w, k, &sz);
    SelectObject(g_dc, of);
    return sz.cx;
}
static void d_text1(int x, int y, int w, int h, const char *s, int alto, int negrita, COLORREF c, int al)
{
    WCHAR t[512]; RECT r; HGDIOBJ of = SelectObject(g_dc, fuente(alto, negrita));
    u8a16(s, (int)strlen(s), t, 512);
    r.left = x; r.top = y; r.right = x + w; r.bottom = y + h;
    SetTextColor(g_dc, c); SetBkMode(g_dc, TRANSPARENT);
    DrawTextW(g_dc, t, -1, &r, (al == 0 ? DT_LEFT : al == 1 ? DT_CENTER : DT_RIGHT) |
              DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    SelectObject(g_dc, of);
}
#endif

static int d_medir(const char *s, int alto, int negrita) { return d_medirN(s, (int)strlen(s), alto, negrita); }

/* texto en una línea; si no cabe se recorta con "..."  (al: 0 izq, 1 centro, 2 dcha) */
static void d_text(int x, int y, int w, int h, const char *s, int alto, int negrita, COLORREF c, int al)
{
    char t[400];
    int n = (int)strlen(s), lo, hi;
    if (w <= 0 || !*s) return;
    if (n > 390) n = 390;
    if (d_medirN(s, n, alto, negrita) <= w) { memcpy(t, s, n); t[n] = 0; d_text1(x, y, w, h, t, alto, negrita, c, al); return; }
    {   /* no cabe: primero se encoge la letra (hasta un 75 %) */
        int a2;
        for (a2 = alto - 1; a2 * 4 >= alto * 3; a2--)
            if (d_medirN(s, n, a2, negrita) <= w) { memcpy(t, s, n); t[n] = 0; d_text1(x, y, w, h, t, a2, negrita, c, al); return; }
        alto = alto * 3 / 4;
    }
    lo = 0; hi = n;
    while (lo < hi) {
        int m = (lo + hi + 1) / 2;
        while (m > 0 && (s[m] & 0xC0) == 0x80) m--;
        memcpy(t, s, m); t[m] = 0; strcat(t, "...");
        if (m > lo && d_medir(t, alto, negrita) <= w) lo = m; else hi = m - 1;
    }
    while (lo > 0 && (s[lo] & 0xC0) == 0x80) lo--;
    while (lo > 0 && s[lo - 1] == ' ') lo--;
    if (lo == 0) return;
    memcpy(t, s, lo); t[lo] = 0; strcat(t, "...");
    d_text1(x, y, w, h, t, alto, negrita, c, al);
}

/* párrafo: parte en líneas por palabras. Devuelve las líneas que ocupa (pinta si pintar). */
static int d_parrafo(int x, int y, int w, int alto_linea, const char *s, int alto, int negrita, COLORREF c,
                     int al, int maxl, int pintar)
{
    int nl = 0;
    char t[400];
    while (*s && nl < maxl) {
        int fin = 0, ultimo = 0, n;
        while (*s == ' ') s++;
        if (!*s) break;
        n = (int)strlen(s);
        /* avanza palabra a palabra mientras quepa */
        while (fin < n) {
            int sig = fin;
            while (sig < n && s[sig] == ' ') sig++;
            while (sig < n && s[sig] != ' ') sig++;
            if (d_medirN(s, sig, alto, negrita) > w && ultimo > 0) break;
            ultimo = sig; fin = sig;
            if (d_medirN(s, sig, alto, negrita) > w) break;
        }
        if (ultimo == 0) ultimo = n;
        if (nl == maxl - 1 && ultimo < n) {          /* última línea: lo que quede, con "..." */
            if (pintar) d_text(x, y + nl * alto_linea, w, alto_linea, s, alto, negrita, c, al);
            return nl + 1;
        }
        if (pintar) {
            int k = ultimo > 390 ? 390 : ultimo;
            memcpy(t, s, k); t[k] = 0;
            d_text1(x, y + nl * alto_linea, w, alto_linea, t, alto, negrita, c, al);
        }
        nl++;
        s += ultimo;
    }
    return nl;
}

static COLORREF mezcla(COLORREF a, COLORREF b, int t /*0..255*/)
{
    return RGB(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * t / 255,
               GetGValue(a) + (GetGValue(b) - GetGValue(a)) * t / 255,
               GetBValue(a) + (GetBValue(b) - GetBValue(a)) * t / 255);
}

/* arco con segmentos (Windows CE no tiene Arc) */
static void d_arco(int cx, int cy, int rx, int ry, double a0, double a1, int t, COLORREF c)
{
    int i, n = 10, x0 = cx + (int)(cos(a0) * rx), y0 = cy + (int)(sin(a0) * ry);
    for (i = 1; i <= n; i++) {
        double a = a0 + (a1 - a0) * i / n;
        int x1 = cx + (int)(cos(a) * rx), y1 = cy + (int)(sin(a) * ry);
        d_line(x0, y0, x1, y1, t, c);
        x0 = x1; y0 = y1;
    }
}
static void d_marco(int x, int y, int w, int h, int r, int t, COLORREF borde, COLORREF dentro)
{
    d_rrect(x, y, w, h, r, borde);
    d_rrect(x + t, y + t, w - 2 * t, h - 2 * t, r > t ? r - t : 0, dentro);
}

/* ======================= imágenes (RGB565, 0xF81F transparente) ======================= */

typedef struct { int w, h; unsigned short *p; } IMG;
#define IMG_DORSO 40
#define IMG_RETRATO 41
#define NIMG 44
static IMG g_orig[NIMG];      /* tal como vienen en graficos.bin (para 800x480) */
static IMG g_img[NIMG];       /* a la escala de la pantalla */
static IMG g_dorsoPeq, g_dorsoMazo, g_retratoPeq[NRIVALES], g_imgP[40];   /* g_imgP: cartas pequeñas (2 contra 2) */
static int g_imgEsc = 0;

/* reescalado bilineal (sin mezclar con lo transparente) */
static void img_escala(const IMG *o, IMG *d, int w, int h)
{
    int x, y;
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    d->w = w; d->h = h;
    d->p = (unsigned short *)malloc(sizeof(unsigned short) * w * h);
    if (!d->p) { d->w = d->h = 0; return; }
    for (y = 0; y < h; y++) {
        int fy = (int)(((long)y * 2 + 1) * o->h * 128 / h) - 128, y0, y1, ty;
        if (fy < 0) fy = 0;
        y0 = fy >> 8; ty = fy & 255; y1 = y0 + 1 < o->h ? y0 + 1 : y0;
        if (o->h > h * 2) { y0 = y * o->h / h; ty = 0; y1 = y0; }
        for (x = 0; x < w; x++) {
            int fx = (int)(((long)x * 2 + 1) * o->w * 128 / w) - 128, x0, x1, tx, k;
            unsigned short q[4]; int pr = 0, pg = 0, pb = 0, peso = 0, pw[4];
            if (fx < 0) fx = 0;
            x0 = fx >> 8; tx = fx & 255; x1 = x0 + 1 < o->w ? x0 + 1 : x0;
            if (x0 >= o->w) x0 = x1 = o->w - 1;
            if (y0 >= o->h) y0 = y1 = o->h - 1;
            q[0] = o->p[y0 * o->w + x0]; q[1] = o->p[y0 * o->w + x1];
            q[2] = o->p[y1 * o->w + x0]; q[3] = o->p[y1 * o->w + x1];
            pw[0] = (256 - tx) * (256 - ty); pw[1] = tx * (256 - ty); pw[2] = (256 - tx) * ty; pw[3] = tx * ty;
            for (k = 0; k < 4; k++) {
                if (q[k] == CLAVE) continue;
                pr += (q[k] >> 11) * pw[k]; pg += ((q[k] >> 5) & 63) * pw[k]; pb += (q[k] & 31) * pw[k];
                peso += pw[k];
            }
            if (peso * 2 < 65536) d->p[y * w + x] = CLAVE;
            else {
                unsigned short v = (unsigned short)(((pr / peso) << 11) | ((pg / peso) << 5) | (pb / peso));
                d->p[y * w + x] = v == CLAVE ? 0xF81E : v;
            }
        }
    }
}

static int img_carga(const unsigned char *b, int n)
{
    int k, num, pos = 6;
    if (n < 6 || memcmp(b, "GUI1", 4)) return 0;
    num = b[4] | (b[5] << 8);
    for (k = 0; k < num && pos + 5 <= n; k++) {
        int id = b[pos], w = b[pos + 1] | (b[pos + 2] << 8), h = b[pos + 3] | (b[pos + 4] << 8), i;
        pos += 5;
        if (pos + w * h * 2 > n) return 0;
        if (id < NIMG) {
            g_orig[id].w = w; g_orig[id].h = h;
            g_orig[id].p = (unsigned short *)malloc(sizeof(unsigned short) * w * h);
            if (!g_orig[id].p) return 0;
            for (i = 0; i < w * h; i++) g_orig[id].p[i] = (unsigned short)(b[pos + 2 * i] | (b[pos + 2 * i + 1] << 8));
        }
        pos += w * h * 2;
    }
    return 1;
}

/* prepara las imágenes a la escala actual */
static void img_prepara(void)
{
    int i;
    if (g_imgEsc == g_esc) return;
    for (i = 0; i < NIMG; i++) {
        if (g_img[i].p && g_img[i].p != g_orig[i].p) free(g_img[i].p);
        g_img[i].p = NULL;
        if (!g_orig[i].p) continue;
        if (g_esc == 100) g_img[i] = g_orig[i];
        else img_escala(&g_orig[i], &g_img[i], S(g_orig[i].w), S(g_orig[i].h));
    }
    if (g_dorsoPeq.p) free(g_dorsoPeq.p);
    if (g_dorsoMazo.p) free(g_dorsoMazo.p);
    g_dorsoPeq.p = g_dorsoMazo.p = NULL;
    if (g_orig[IMG_DORSO].p) {
        img_escala(&g_orig[IMG_DORSO], &g_dorsoPeq, S(36), S(55));
        img_escala(&g_orig[IMG_DORSO], &g_dorsoMazo, S(60), S(92));
    }
    for (i = 0; i < 40; i++) {
        if (g_imgP[i].p) free(g_imgP[i].p);
        g_imgP[i].p = NULL;
        if (g_orig[i].p) img_escala(&g_orig[i], &g_imgP[i], S(56), S(86));
    }
    for (i = 0; i < NRIVALES; i++) {
        if (g_retratoPeq[i].p) free(g_retratoPeq[i].p);
        g_retratoPeq[i].p = NULL;
        if (g_orig[IMG_RETRATO + i].p) img_escala(&g_orig[IMG_RETRATO + i], &g_retratoPeq[i], S(34), S(34));
    }
    g_imgEsc = g_esc;
}

static unsigned short osc565(unsigned short v, int t /* 0..256: cuánto queda */)
{
    int r = (v >> 11) * t >> 8, g = ((v >> 5) & 63) * t >> 8, b = (v & 31) * t >> 8;
    return (unsigned short)((r << 11) | (g << 5) | b);
}

/* pinta una imagen; oscuro: 256 = normal, menos = más oscura */
static void d_img(const IMG *m, int x, int y, int oscuro)
{
    int i, j, x0 = 0, y0 = 0, x1 = m->w, y1 = m->h;
    if (!m->p || !g_px) return;
    if (x < 0) x0 = -x;
    if (y < 0) y0 = -y;
    if (x + x1 > g_W) x1 = g_W - x;
    if (y + y1 > g_H) y1 = g_H - y;
    if (x0 >= x1 || y0 >= y1) return;
    pix_ini();
    for (j = y0; j < y1; j++) {
        const unsigned short *o = m->p + j * m->w;
        unsigned short *d = g_px + (y + j) * g_paso + x;
        if (oscuro >= 256) { for (i = x0; i < x1; i++) if (o[i] != CLAVE) d[i] = o[i]; }
        else { for (i = x0; i < x1; i++) if (o[i] != CLAVE) d[i] = osc565(o[i], oscuro); }
    }
    pix_fin();
}

/* veladura: mezcla un rectángulo con un color (a: 0..256) */
static void d_velo(int x, int y, int w, int h, COLORREF c, int a)
{
    int i, j, cr_ = GetRValue(c) >> 3, cg = GetGValue(c) >> 2, cb = GetBValue(c) >> 3;
    if (!g_px) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > g_W) w = g_W - x;
    if (y + h > g_H) h = g_H - y;
    if (w <= 0 || h <= 0) return;
    pix_ini();
    for (j = 0; j < h; j++) {
        unsigned short *d = g_px + (y + j) * g_paso + x;
        for (i = 0; i < w; i++) {
            unsigned v = d[i];
            int r = v >> 11, g = (v >> 5) & 63, b = v & 31;
            r += (cr_ - r) * a >> 8; g += (cg - g) * a >> 8; b += (cb - b) * a >> 8;
            d[i] = (unsigned short)((r << 11) | (g << 5) | b);
        }
    }
    pix_fin();
}

/* ======================= tiempo, azar y tareas ======================= */

#ifdef PREVIEW
static DWORD g_reloj = 100000;            /* reloj simulado */
static DWORD ahora(void) { return g_reloj; }
#else
static DWORD ahora(void) { return GetTickCount(); }
#endif

static unsigned long g_semilla = 12345;
static int azar(int n)          /* 0..n-1 */
{
    g_semilla = g_semilla * 1103515245UL + 12345UL;
    return (int)(((g_semilla >> 8) & 0xFFFFFF) % (unsigned long)n);
}
static double azar01(void) { return azar(1000000) / 1000000.0; }
static void baraja(int *a, int n)
{
    int i;
    for (i = n - 1; i > 0; i--) { int j = azar(i + 1), t = a[i]; a[i] = a[j]; a[j] = t; }
}

/* "later" del juego web: funciones que se ejecutan pasado un rato */
typedef void (*TAREAFN)(int);
typedef struct { DWORD t; TAREAFN f; int a; } TAREA;
static TAREA g_tareas[24];
static int g_ntareas = 0;
static void later(TAREAFN f, int a, int ms)
{
    if (g_ntareas < 24) { g_tareas[g_ntareas].t = ahora() + ms; g_tareas[g_ntareas].f = f; g_tareas[g_ntareas].a = a; g_ntareas++; }
}
static void resetTimers(void) { g_ntareas = 0; }
static int ejecutaTareas(void)
{
    int hecho = 0;
    for (;;) {
        int i, mejor = -1;
        DWORD t = ahora();
        TAREA k;
        for (i = 0; i < g_ntareas; i++)
            if ((long)(t - g_tareas[i].t) >= 0 && (mejor < 0 || (long)(g_tareas[i].t - g_tareas[mejor].t) < 0)) mejor = i;
        if (mejor < 0) return hecho;
        k = g_tareas[mejor];
        memmove(g_tareas + mejor, g_tareas + mejor + 1, sizeof(TAREA) * (g_ntareas - mejor - 1));
        g_ntareas--;
        k.f(k.a);
        hecho = 1;
    }
}

/* ======================= audio (declaraciones; ver más abajo) ======================= */

enum { EF_CARD, EF_DRAW, EF_WIN, EF_COINS, EF_CUT, EF_SAD, EF_ZERO, EF_SWAP, EF_TWENTY, EF_FORTY,
       EF_ARRASTRE, EF_VUELTAS, EF_FANFARE, NEFECTOS };
#define TU NRIVALES                 /* tu propia voz (solo cuando cantas) */
static void efecto(int ef, double retraso);
static void voz(int rival, int ev, int idx, int importancia, int palo);
static void paraVoz(void);
static int g_mudo = 0, g_sinVoces = 0;

/* ======================= estado del juego ======================= */

/* Asientos. En el 1 contra 1: tú (YO) y el rival (EL). En el 2 contra 2 se juega hacia la derecha:
   tú, el rival de la derecha, tu pareja (enfrente) y el rival de la izquierda.
   Los tantos van por bandos: el 0 es el tuyo (tú y tu pareja) y el 1 el de los rivales. */
enum { YO = 0, EL = 1, DER = 1, PAR = 2, IZQ = 3 };
#define NS (E.pairs ? 4 : 2)
#define LADO(w) ((w) & 1)
#define COMPA(w) ((w) ^ 2)
#define PALO(c) ((c) / 10)
#define IDX(c) ((c) % 10)
static const int PUNTOS[10] = { 11, 0, 10, 0, 0, 0, 0, 3, 2, 4 };
static const int PODER[10]  = { 10, 1, 9, 2, 3, 4, 5, 7, 6, 8 };
static const char *PALO_ID[4] = { "oros", "copas", "espadas", "bastos" };
#define I_AS 0
#define I_SIETE 6
#define I_SOTA 7
#define I_REY 9
#define P(c) PUNTOS[IDX(c)]
#define POW(c) PODER[IDX(c)]
#define META 101
#define BUENAS 51
#define HURRY_AFTER 17000
typedef unsigned long long U64;
#define BIT(c) (((U64)1) << (c))
#define MASCARA_PALO(s) (((U64)1023) << ((s) * 10))

typedef struct {
    int pairs, cast[4], rival;          /* cast: quién se sienta en cada asiento (índice de rival) */
    int bolsa[4][NEVENTOS][MAXFRASES], nbolsa[4][NEVENTOS], ultimaFrase[4][NEVENTOS];
    int lastSpoke, buenasSaid[2];
    int scores[2], hand, vueltas, leader, matchOver;
    int mano[4][8], n[4];
    int mazo[40], nmazo;
    int triunfo, paloTriunfo;           /* triunfo: la muestra (-1 si ya se robó) */
    int mesa[4], mesaQuien[4], nmesa;
    unsigned char visto[40];
    int vistos[40], nvistos;
    U64 known[4];                       /* 2 contra 2: cartas que todos saben que tiene cada uno */
    int voids[4];                       /* 2 contra 2: palos que se sabe que no tiene (máscara) */
    int turno, lastTrickWinner, lastTrickPoints, canteRight;
    int tricksWon[2], handScores[2], cantados[4];
    int pendingCante, pendingWinner, pendingSwap, pendingStage, pendingPossible[4], npending;
    int canteDeclined, swapSkipped, oops;
    int trick, busy, ended, betweenHands, arrastreAnnounced;
    int pairNotified, cpuLostRun, crossedBuenas, hurried;
    DWORD turnSince;
    int frase, evento, hablaSeat, fraseSuit;   /* lo último que se ha dicho en la mesa */
    int selfLine;
} ESTADO;
static ESTADO E;
static int g_hayPartida = 0, g_modo = 0;      /* g_modo: el último elegido (0 1 contra 1, 1 2 contra 2) */

static int nfrases(int rival, int ev) { int n = 0; while (n < MAXFRASES && FRASES[rival][ev][n]) n++; return n; }
/* la frase con el palo puesto en {palo} */
static void ponPalo(char *d, const char *s, int palo)
{
    const char *p = strstr(s, "{palo}");
    if (!p || palo < 0) { strcpy(d, s); return; }
    memcpy(d, s, p - s); d[p - s] = 0;
    strcat(d, PALO_NOMBRE[palo]); strcat(d, p + 6);
}
static const char *lineaRival(void)
{
    static char b[400];
    int r = E.cast[E.hablaSeat];
    if (r < 0 || r >= NRIVALES) r = 0;
    ponPalo(b, FRASES[r][E.evento][E.frase], E.fraseSuit);
    return b;
}
static const char *quienHabla(void) { int r = E.cast[E.hablaSeat]; return RIVAL_NOMBRE[r >= 0 && r < NRIVALES ? r : 0]; }

/* ======================= estado de la pantalla ======================= */

enum { OV_NADA, OV_RESULTADO, OV_REGLAS, OV_RANKING, OV_ABANDONAR, OV_BORRAR, OV_AJUSTES, OV_MODO };
enum { IC_TROFEO, IC_PLUMA, IC_VUELTAS };
static int g_sucio = 1;
static char g_msg1[160], g_msg2[200];
static int g_msgCante = 0;
static char g_toast[300];
static DWORD g_toastT = 0, g_toastDur = 0;
static int g_ov = OV_NADA;
static int g_resIcono, g_resFinal[2];
static char g_resTitulo[100], g_resTexto[700], g_resRecord[200], g_resBoton[40];
static int g_fx = 0;                    /* 1 lluvia de oros, 2 chaparrón */
static DWORD g_fxT = 0;
static int g_gesto = 0, g_gestoGrande = 0, g_gestoSeat = 1;
static DWORD g_gestoT = 0, g_emoteT = 0, g_lineaT = 0;
static DWORD g_hablaHasta = 0;          /* el retrato "habla" hasta entonces (sin voz) */
static int g_hablaVoz = 0;              /* habla mientras suena la voz */
typedef struct { int who, pts; DWORD t; } CHIP;
static CHIP g_chips[6];
typedef struct { int carta, x0, y0, x1, y1, dur, activo, recoger, mini; DWORD t0; } VUELO;
static VUELO g_vuelo[8];

/* ======================= posiciones (base 800x480) ======================= */

#define CX 514
#define CW S(88)
#define CH S(135)
#define Y_MANO 326
#define Y_MESA 120
/* 2 contra 2: cartas pequeñas en cruz */
#define PX 392
#define CWP S(56)
#define CHP S(86)
static void posManoYo(int i, int n, int *x, int *y)
{
    int total = n * 88 + (n - 1) * 5;
    *x = S(CX - total / 2 + i * 93); *y = S(Y_MANO);
}
static void posManoEl(int i, int n, int *x, int *y)
{
    int total = 36 + (n - 1) * 22;
    *x = S(CX - total / 2 + i * 22); *y = S(54);
}
static void posHueco(int who, int *x, int *y)
{
    if (!E.pairs) { *x = S(who == YO ? CX + 108 : CX - 196); *y = S(Y_MESA); return; }
    switch (who) {
    case YO:  *x = S(PX - 28); *y = S(238); break;
    case PAR: *x = S(PX - 28); *y = S(54); break;
    case IZQ: *x = S(PX - 100); *y = S(146); break;
    default:  *x = S(PX + 44); *y = S(146); break;
    }
}
/* retrato pequeño de cada asiento en el 2 contra 2 (esquina de arriba a la izquierda) */
static void posAsiento(int who, int *x, int *y)
{
    switch (who) {
    case PAR: *x = S(PX + 38); *y = S(60); break;
    case IZQ: *x = S(PX - 147); *y = S(150); break;
    case DER: *x = S(PX + 119); *y = S(150); break;
    default:  *x = S(PX - 17); *y = S(420); break;
    }
}

/* ======================= reglas ======================= */

static int nextSeat(int w) { return (w + 1) % NS; }
static int stockLive(void) { return E.nmazo > 0 || E.triunfo >= 0; }
static int beatsOnTable(int c, int best)
{
    return PALO(c) == PALO(best) ? POW(c) > POW(best) : PALO(c) == E.paloTriunfo;
}
/* la jugada que va ganando la baza (índice en la mesa) */
static int ganadoraMesa(const int *mesa, int n)
{
    int i, b = 0;
    for (i = 1; i < n; i++) if (beatsOnTable(mesa[i], mesa[b])) b = i;
    return b;
}
static int winnerOfTrick(void) { return E.mesaQuien[ganadoraMesa(E.mesa, E.nmesa)]; }
static int cantePoints(int palo) { return palo == E.paloTriunfo ? 40 : 20; }
static int tiene(const int *m, int n, int c) { int i; for (i = 0; i < n; i++) if (m[i] == c) return 1; return 0; }
/* palos (máscara) con Rey y Sota */
static int canteSuits(const int *m, int n)
{
    int s, r = 0;
    for (s = 0; s < 4; s++) if (tiene(m, n, s * 10 + I_REY) && tiene(m, n, s * 10 + I_SOTA)) r |= 1 << s;
    return r;
}
static int legalDragHand(const int *m, int n, int lead, int *out)
{
    int i, k = 0, h = 0, t = 0;
    for (i = 0; i < n; i++) if (PALO(m[i]) == PALO(lead) && POW(m[i]) > POW(lead)) h++;
    for (i = 0; i < n; i++) if (PALO(m[i]) == E.paloTriunfo) t++;
    /* asistir y montar; si no, asistir; si no, fallar; si no, cualquiera (como en el juego web) */
    if (h) { for (i = 0; i < n; i++) if (PALO(m[i]) == PALO(lead) && POW(m[i]) > POW(lead)) out[k++] = m[i]; return k; }
    for (i = 0; i < n; i++) if (PALO(m[i]) == PALO(lead)) out[k++] = m[i];
    if (k) return k;
    if (t) { for (i = 0; i < n; i++) if (PALO(m[i]) == E.paloTriunfo) out[k++] = m[i]; return k; }
    for (i = 0; i < n; i++) out[k++] = m[i];
    return k;
}
/* Arrastre por parejas (con máscaras). Si la baza va ganada por tu pareja, basta con asistir; si no tienes
   el palo, juegas lo que quieras. Si la van ganando los contrarios: asistir y montar; sin el palo, fallar;
   y si ya han fallado, pisar con triunfo mayor si se puede. */
static U64 legalPairMask(U64 hand, const int *mesa, const int *quien, int n, int who)
{
    U64 same, higher = 0, trumps, over = 0;
    int b, best, c, ours;
    if (!n) return hand;
    b = ganadoraMesa(mesa, n); best = mesa[b];
    ours = LADO(quien[b]) == LADO(who);
    same = hand & MASCARA_PALO(PALO(mesa[0]));
    if (same) {
        if (ours || PALO(best) != PALO(mesa[0])) return same;   /* ya es nuestra, o está fallada y no se puede montar */
        for (c = 0; c < 40; c++) if ((same & BIT(c)) && POW(c) > POW(best)) higher |= BIT(c);
        return higher ? higher : same;
    }
    if (ours) return hand;
    trumps = hand & MASCARA_PALO(E.paloTriunfo);
    if (PALO(best) != E.paloTriunfo) return trumps ? trumps : hand;
    for (c = 0; c < 40; c++) if ((trumps & BIT(c)) && POW(c) > POW(best)) over |= BIT(c);
    return over ? over : hand;
}
static U64 maskDe(const int *m, int n) { U64 r = 0; int i; for (i = 0; i < n; i++) r |= BIT(m[i]); return r; }
static int legalCards(int who, int *out)
{
    int i, k = 0;
    if (!E.nmesa || stockLive()) {
        for (i = 0; i < E.n[who]; i++) out[i] = E.mano[who][i];
        return E.n[who];
    }
    if (!E.pairs) return legalDragHand(E.mano[who], E.n[who], E.mesa[0], out);
    {
        U64 m = legalPairMask(maskDe(E.mano[who], E.n[who]), E.mesa, E.mesaQuien, E.nmesa, who);
        for (i = 0; i < E.n[who]; i++) if (m & BIT(E.mano[who][i])) out[k++] = E.mano[who][i];
        return k;
    }
}
static int eligibleCantes(int who)       /* máscara de palos que puede cantar */
{
    return canteSuits(E.mano[who], E.n[who]) & ~E.cantados[who];
}
/* lista ordenada: primero las 40 */
static int listaCantes(int mask, int *out)
{
    int s, k = 0;
    if (mask & (1 << E.paloTriunfo)) out[k++] = E.paloTriunfo;
    for (s = 0; s < 4; s++) if ((mask & (1 << s)) && s != E.paloTriunfo) out[k++] = s;
    return k;
}
/* Quien gana una baza (o su pareja) puede cantar antes de salir a la siguiente. */
static int hasCanteRight(int who)
{
    int side = LADO(who);
    return E.tricksWon[side] > 0 && E.lastTrickWinner >= 0 && LADO(E.lastTrickWinner) == side
        && E.canteRight >= 0 && LADO(E.canteRight) == side && E.nmesa == 0;
}
static int holdsTrumpSeven(int who) { return tiene(E.mano[who], E.n[who], E.paloTriunfo * 10 + I_SIETE); }
static int canSwapAfterTrick(int who)
{
    return E.triunfo >= 0 && E.nmazo > 0 && POW(E.triunfo) > PODER[I_SIETE] && holdsTrumpSeven(who);
}
static int canSwapSeven(int who) { return hasCanteRight(who) && canSwapAfterTrick(who); }
static void quitaDeMano(int who, int c)
{
    int i;
    for (i = 0; i < E.n[who]; i++) if (E.mano[who][i] == c) {
        memmove(E.mano[who] + i, E.mano[who] + i + 1, sizeof(int) * (E.n[who] - i - 1));
        E.n[who]--;
        return;
    }
}
static void marcaVista(int c) { if (!E.visto[c]) { E.visto[c] = 1; E.vistos[E.nvistos++] = c; } }
static int handsEmpty(void) { int w; for (w = 0; w < NS; w++) if (E.n[w]) return 0; return 1; }

/* orden de la mano del jugador: triunfo primero, luego oros, copas, espadas, bastos; de más a menos */
static int compareCards(int a, int b)
{
    int ga = PALO(a) == E.paloTriunfo ? -1 : PALO(a), gb = PALO(b) == E.paloTriunfo ? -1 : PALO(b);
    if (ga != gb) return ga - gb;
    if (P(b) != P(a)) return P(b) - P(a);
    return POW(b) - POW(a);
}
static int manoOrdenada(int *out)
{
    int i, j, n = E.n[YO];
    for (i = 0; i < n; i++) out[i] = E.mano[YO][i];
    for (i = 1; i < n; i++) for (j = i; j > 0 && compareCards(out[j - 1], out[j]) > 0; j--) { int t = out[j]; out[j] = out[j - 1]; out[j - 1] = t; }
    return n;
}

/* ======================= inteligencia de los rivales (la del juego web) ======================= */

static int popc(U64 m) { int n = 0; while (m) { m &= m - 1; n++; } return n; }
static int primera(U64 m) { int c; for (c = 0; c < 40; c++) if (m & BIT(c)) return c; return -1; }
static int sgn(double v) { return v > 0 ? 1 : v < 0 ? -1 : 0; }
#define LEJOS 100000                     /* "infinito" para lo que falta a 101 fuera de las vueltas */
/* palos con Rey y Sota en una mano (máscara), sin los ya cantados */
static int canteSuitsMask(U64 h)
{
    int s, r = 0;
    for (s = 0; s < 4; s++) if ((h & BIT(s * 10 + I_REY)) && (h & BIT(s * 10 + I_SOTA))) r |= 1 << s;
    return r;
}
static int worthSuit(int s) { return s == E.paloTriunfo ? 40 : 20; }

/* Lo que cuesta soltar un triunfo grande en una baza que no lo vale. El as de triunfo gana siempre: se guarda
   para cazar un as o un tres, para rematar la partida o para el arrastre, salvo que echarlo sea claramente mejor. */
static double bigTrumpCost(int card, const int *mesa, int n, int ours, int missing)
{
    int pot = 0, i;
    double coste = IDX(card) == I_AS ? 0.12 : IDX(card) == 2 ? 0.07 : IDX(card) == I_REY ? 0.03 : 0;
    if (PALO(card) != E.paloTriunfo || coste == 0) return 0;
    for (i = 0; i < n; i++) pot += P(mesa[i]);
    if (pot + P(card) >= missing || (pot >= 10 && !ours)) return 0;
    return coste;
}

/* ---- 1 contra 1 con mazo: imagina repartos de lo que no ha visto (nunca mira tu mano), juega el resto
   de la mano con cada carta y se queda con la que mejor acaba ---- */
#define IMAGINED_DEALS 60
static int winsCard(int card, int first) { return PALO(card) == PALO(first) ? POW(card) > POW(first) : PALO(card) == E.paloTriunfo; }
static U64 legalDragM(U64 hand, int lead)
{
    U64 same = hand & MASCARA_PALO(PALO(lead)), higher = 0, tr;
    int c;
    if (same) {
        for (c = 0; c < 40; c++) if ((same & BIT(c)) && POW(c) > POW(lead)) higher |= BIT(c);
        return higher ? higher : same;
    }
    tr = hand & MASCARA_PALO(E.paloTriunfo);
    return tr ? tr : hand;
}
/* reglas sencillas para las jugadas imaginadas */
static int imagineCard(U64 hand, int first, int sung, int stockLeft, int gap, int theirGap)
{
    int cantes = canteSuitsMask(hand) & ~sung, ncantes = 0, s, c, best = -1;
    U64 legal = first >= 0 && !stockLeft ? legalDragM(hand, first) : hand;
    double bestValue = -1e18;
    for (s = 0; s < 4; s++) if (cantes & (1 << s)) ncantes++;
    for (c = 0; c < 40; c++) if (legal & BIT(c)) {
        int trump = PALO(c) == E.paloTriunfo, points = P(c), takes, pot;
        int breaks = (IDX(c) == I_REY || IDX(c) == I_SOTA) && (cantes & (1 << PALO(c)));
        double keep = (trump ? 5 + POW(c) * 0.9 : POW(c) * 0.3) + (breaks ? worthSuit(PALO(c)) * 0.6 : 0), value;
        if (first >= 0) {
            value = winsCard(c, first)
                ? P(first) + (trump ? 0 : points) + (ncantes > breaks ? 12 : 1.5) - keep
                : -points - P(first) * 0.2 - keep;
        } else if (stockLeft) value = -points * 1.2 - keep;
        else value = trump ? POW(c) - 4 : (points >= 10 ? 1 : -points);
        /* de vueltas: rematar si con esta baza se llega a 101 y no regalarla si con ella se va el otro */
        pot = points + (first >= 0 ? P(first) : 0);
        takes = first >= 0 ? winsCard(c, first) : trump && IDX(c) == I_AS;
        if (takes && pot >= gap) value += 60;
        else if (first >= 0 && !takes && pot >= theirGap) value -= 60;
        if (value > bestValue) { best = c; bestValue = value; }
    }
    return best;
}
static int mejorCante(int mask)
{
    int s;
    if (mask & (1 << E.paloTriunfo)) return E.paloTriunfo;
    for (s = 0; s < 4; s++) if (mask & (1 << s)) return s;
    return -1;
}
/* juega la mano hasta el final con reglas sencillas para los dos y devuelve cómo le ha ido al rival */
static double imagineHand(int firstCard, int firstLead, U64 cpu, U64 player, const int *stock0, int nst0)
{
    U64 hands[2];
    int stock[40], nst = nst0, scores[2], sung[2], tricks = 0, leader, opening = firstLead, planned = firstCard;
    int vueltas = E.vueltas, margin;
    memcpy(stock, stock0, sizeof(int) * nst0);
    hands[EL] = cpu; hands[YO] = player;
    scores[0] = E.scores[0]; scores[1] = E.scores[1];
    sung[YO] = E.cantados[YO]; sung[EL] = E.cantados[EL];
    leader = firstLead >= 0 ? YO : EL;
    for (;;) {
        int first, second, follower, song;
        tricks++;
        if (!hands[0] && !hands[1]) break;
        if (opening >= 0) first = opening;
        else {
            int w = leader;
            first = (w == EL && planned >= 0) ? planned : imagineCard(hands[w], -1, sung[w], nst,
                vueltas ? META - scores[w] : LEJOS, vueltas ? META - scores[1 - w] : LEJOS);
            if (w == EL) planned = -1;
            if (first < 0) break;
            hands[w] &= ~BIT(first);
        }
        opening = -1;
        follower = 1 - leader;
        second = (follower == EL && planned >= 0) ? planned : imagineCard(hands[follower], first, sung[follower], nst,
            vueltas ? META - scores[follower] : LEJOS, vueltas ? META - scores[1 - follower] : LEJOS);
        if (follower == EL) planned = -1;
        if (second < 0) break;
        hands[follower] &= ~BIT(second);
        if (winsCard(second, first)) leader = follower;
        scores[leader] += P(first) + P(second);
        if (vueltas && scores[leader] >= META) break;
        if (nst > 1 && POW(stock[0]) > PODER[I_SIETE] && (hands[leader] & BIT(E.paloTriunfo * 10 + I_SIETE))) {
            int siete = E.paloTriunfo * 10 + I_SIETE;
            hands[leader] = (hands[leader] & ~BIT(siete)) | BIT(stock[0]);
            stock[0] = siete;
        }
        if (nst > 1) { hands[leader] |= BIT(stock[--nst]); hands[1 - leader] |= BIT(stock[--nst]); }
        if (!hands[EL] || !hands[YO]) { scores[leader] += 10; break; }
        song = mejorCante(canteSuitsMask(hands[leader]) & ~sung[leader]);
        if (song >= 0) {
            sung[leader] |= 1 << song;
            scores[leader] += worthSuit(song);
            if (vueltas && scores[leader] >= META) break;
        }
    }
    margin = scores[EL] - scores[YO];
    /* de vueltas solo importa llegar antes a 101, y mejor cuanto antes */
    if (vueltas) return sgn(margin) * (1 - tricks * 0.005);
    /* en la ida cuentan los tantos de ventaja y, si alguien llega a 101, la partida entera */
    return tanh(margin / 45.0) + ((scores[EL] > scores[YO] ? scores[EL] : scores[YO]) >= META ? sgn(margin) * 0.6 : 0);
}
static int weighStockCard(const int *cards, int nc, int lead /* -1 si sale */)
{
    U64 own = maskDe(cards, nc), shown = 0, hidden = 0, seen = 0;
    int i, c, d, s, missing = E.vueltas ? META - E.scores[EL] : LEJOS, opponentCards = E.n[YO], nshown, choice = 0;
    int lista[40], nl = 0;
    double totals[8];
    if (nc == 1) return cards[0];
    own = maskDe(E.mano[EL], E.n[EL]);
    for (i = 0; i < E.nvistos; i++) seen |= BIT(E.vistos[i]);
    /* lo que has cantado se sabe que lo tienes mientras no lo juegues */
    for (s = 0; s < 4; s++) if (E.cantados[YO] & (1 << s)) {
        int k = s * 10 + I_REY, j = s * 10 + I_SOTA;
        if (!(seen & BIT(k)) && k != lead) shown |= BIT(k);
        if (!(seen & BIT(j)) && j != lead) shown |= BIT(j);
    }
    for (c = 0; c < 40; c++)
        if (!(seen & BIT(c)) && !(own & BIT(c)) && c != lead && c != E.triunfo && !(shown & BIT(c))) lista[nl++] = c;
    hidden = 0; (void)hidden;
    nshown = popc(shown);
    for (i = 0; i < nc; i++) totals[i] = -IMAGINED_DEALS * bigTrumpCost(cards[i], &lead, lead >= 0, 0, missing);
    for (d = 0; d < IMAGINED_DEALS; d++) {
        int mix[40], stock[41], nst = 0, k;
        U64 player = shown;
        memcpy(mix, lista, sizeof(int) * nl);
        baraja(mix, nl);
        for (k = 0; k < opponentCards - nshown && k < nl; k++) player |= BIT(mix[k]);
        if (E.triunfo >= 0) stock[nst++] = E.triunfo;     /* la muestra es la primera: se roba la última */
        for (; k < nl; k++) stock[nst++] = mix[k];
        for (i = 0; i < nc; i++) totals[i] += imagineHand(cards[i], lead, own & ~BIT(cards[i]), player, stock, nst);
    }
    for (i = 1; i < nc; i++) if (totals[i] > totals[choice]) choice = i;
    return cards[choice];
}

/* ---- 1 contra 1 en el arrastre: se conocen todas las cartas; minimax completo con memoria ---- */
#define INF 1000000000
typedef struct { U64 a, b; int v, gen; } MEMO;
#define NMEMO (1 << 16)
static MEMO *g_memo = NULL;
static int g_memoGen = 0, g_race = 0;

static U64 legalDragMask(U64 hand, int lead) { return legalDragM(hand, lead); }
static int solve(const U64 *pos, int leader, const int *cantes, const int *scores);
static int outcome(int who, const U64 *rest) { return (who == EL ? 1 : -1) * (1000 + popc(rest[EL]) * 10); }

static int trickValue(const U64 *rest, int leader, int first, int second, const int *cantes, const int *scores)
{
    int winner = winsCard(second, first) ? 1 - leader : leader;
    int sign = winner == EL ? 1 : -1, points = P(first) + P(second), options, s;
    options = canteSuitsMask(rest[winner]) & ~cantes[winner];
    if (g_race) {
        int after[2], value = winner == EL ? -INF : INF, k;
        after[0] = scores[0]; after[1] = scores[1];
        after[winner] += points + (rest[EL] ? 0 : 10);
        if (after[winner] >= META) return outcome(winner, rest);
        if (!rest[EL]) {
            int best = after[EL] == after[YO] ? winner : after[EL] > after[YO] ? EL : YO;
            return outcome(best, rest);
        }
        for (k = -1; k < 4; k++) {
            int sung[2], total[2], next;
            if (k >= 0 && !(options & (1 << k))) continue;
            sung[0] = cantes[0]; sung[1] = cantes[1]; total[0] = after[0]; total[1] = after[1];
            if (k >= 0) { sung[winner] |= 1 << k; total[winner] += cantePoints(k); }
            next = total[winner] >= META ? outcome(winner, rest) : solve(rest, winner, sung, total);
            if (winner == EL ? next > value : next < value) value = next;
        }
        return value;
    }
    if (!rest[EL]) return sign * (points + 10);
    if (!options) return sign * points + solve(rest, winner, cantes, scores);
    if (winner == EL) {
        int pref = (options & (1 << E.paloTriunfo)) ? E.paloTriunfo : -1, sung[2];
        if (pref < 0) for (s = 0; s < 4; s++) if (options & (1 << s)) { pref = s; break; }
        sung[0] = cantes[0]; sung[1] = cantes[1] | (1 << pref);
        return points + cantePoints(pref) + solve(rest, winner, sung, scores);
    } else {
        int reply = solve(rest, winner, cantes, scores);
        for (s = 0; s < 4; s++) if (options & (1 << s)) {
            int sung[2], v;
            sung[0] = cantes[0] | (1 << s); sung[1] = cantes[1];
            v = solve(rest, winner, sung, scores) - cantePoints(s);
            if (v < reply) reply = v;
        }
        return reply - points;
    }
}
static int leadValue(const U64 *pos, int leader, int first, const int *cantes, const int *scores)
{
    int follower = 1 - leader, c, best = follower == EL ? -INF : INF;
    U64 rest[2], opts = legalDragMask(pos[follower], first);
    for (c = 0; c < 40; c++) if (opts & BIT(c)) {
        int v;
        rest[leader] = pos[leader] & ~BIT(first);
        rest[follower] = pos[follower] & ~BIT(c);
        v = trickValue(rest, leader, first, c, cantes, scores);
        if (follower == EL ? v > best : v < best) best = v;
    }
    return best;
}
static int solve(const U64 *pos, int leader, const int *cantes, const int *scores)
{
    U64 a = pos[YO] | ((U64)leader << 40) | ((U64)cantes[0] << 41) | ((U64)cantes[1] << 45);
    U64 b = pos[EL] | (g_race ? ((U64)(scores[0] & 1023) << 40) | ((U64)(scores[1] & 1023) << 50) : 0);
    unsigned h = (unsigned)((a * 0x9E3779B97F4A7C15ULL) ^ (b * 0xC2B2AE3D27D4EB4FULL) ^ ((a ^ b) >> 29)) & (NMEMO - 1);
    int k, c, best = leader == EL ? -INF : INF, libre = -1;
    if (g_memo) for (k = 0; k < 24; k++) {
        MEMO *m = &g_memo[(h + k) & (NMEMO - 1)];
        if (m->gen != g_memoGen) { libre = (int)((h + k) & (NMEMO - 1)); break; }
        if (m->a == a && m->b == b) return m->v;
    }
    for (c = 0; c < 40; c++) if (pos[leader] & BIT(c)) {
        int v = leadValue(pos, leader, c, cantes, scores);
        if (leader == EL ? v > best : v < best) best = v;
    }
    if (libre >= 0) { g_memo[libre].a = a; g_memo[libre].b = b; g_memo[libre].v = best; g_memo[libre].gen = g_memoGen; }
    return best;
}
static int chooseDragCard(const int *cards, int nc, int lead)
{
    U64 hands[2] = { 0, 0 }, known = 0;
    int c, i, sung[2], choice = cards[0], best = -INF - 1;
    for (i = 0; i < E.nvistos; i++) known |= BIT(E.vistos[i]);
    for (i = 0; i < E.n[EL]; i++) { known |= BIT(E.mano[EL][i]); hands[EL] |= BIT(E.mano[EL][i]); }
    if (lead >= 0) known |= BIT(lead);
    for (c = 0; c < 40; c++) if (!(known & BIT(c))) hands[YO] |= BIT(c);
    sung[0] = E.cantados[YO]; sung[1] = E.cantados[EL];
    g_race = E.vueltas;
    if (!g_memo) g_memo = (MEMO *)calloc(NMEMO, sizeof(MEMO));
    g_memoGen++;
    for (i = 0; i < nc; i++) {
        int card = cards[i], v;
        if (lead >= 0) {
            U64 rest[2];
            rest[YO] = hands[YO]; rest[EL] = hands[EL] & ~BIT(card);
            v = trickValue(rest, YO, lead, card, sung, E.scores);
        } else v = leadValue(hands, EL, card, sung, E.scores);
        if (v > best || (v == best && POW(card) < POW(choice))) { choice = card; best = v; }
    }
    return choice;
}

/* ---- 2 contra 2: cada uno solo sabe lo que ve (su mano, lo jugado, lo cantado y cuántas cartas tiene
   cada uno). Imagina repartos posibles del resto, juega la mano hasta el final con cada carta y elige la
   que mejor acaba para su pareja. Al final (sin mazo y con 3 cartas o menos) lo calcula entero. ---- */
#define PAIR_DEALS 70
static int g_pSide, g_pVueltas;          /* el bando que decide y si se juega de vueltas */
static double worthOf(const int *scores, int tricks)
{
    int margin = scores[g_pSide] - scores[1 - g_pSide];
    if (g_pVueltas) return sgn(margin) * (1 - tricks * 0.005) + tanh(margin / 45.0) * 0.02;
    return tanh(margin / 45.0) + ((scores[0] > scores[1] ? scores[0] : scores[1]) >= META ? sgn(margin) * 0.6 : 0);
}
/* el mejor cante que puede hacer la pareja que ha ganado la baza */
static int bestSong(const U64 *hands, int winner, int sung)
{
    return mejorCante((canteSuitsMask(hands[winner]) | canteSuitsMask(hands[COMPA(winner)])) & ~sung);
}
/* reglas sencillas para rellenar las jugadas imaginadas: cargar la baza de la pareja, matar lo gordo y guardar lo bueno */
static int simplePairCard(U64 cards, const int *mesa, const int *quien, int n, int who, int stockLeft, int sung, const int *scores)
{
    U64 legal = n && !stockLeft ? legalPairMask(cards, mesa, quien, n, who) : cards;
    int pairs = canteSuitsMask(cards) & ~sung, npairs = 0, s, c, choice = -1, b = -1, best = -1, ours = 0, pot = 0, i;
    double sure = n == 3 ? 1 : n == 2 ? 0.6 : 0.35, top = -1e18;
    int gap = g_pVueltas ? META - scores[LADO(who)] : LEJOS, theirGap = g_pVueltas ? META - scores[1 - LADO(who)] : LEJOS;
    if (popc(legal) == 1) return primera(legal);
    for (s = 0; s < 4; s++) if (pairs & (1 << s)) npairs++;
    if (n) { b = ganadoraMesa(mesa, n); best = mesa[b]; ours = LADO(quien[b]) == LADO(who); }
    for (i = 0; i < n; i++) pot += P(mesa[i]);
    for (c = 0; c < 40; c++) if (legal & BIT(c)) {
        int trump = PALO(c) == E.paloTriunfo, points = P(c), wins = best >= 0 && beatsOnTable(c, best);
        int breaks = (IDX(c) == I_REY || IDX(c) == I_SOTA) && (pairs & (1 << PALO(c)));
        double keep = (trump ? 5 + POW(c) * 0.9 : POW(c) * 0.3) + (breaks ? worthSuit(PALO(c)) * 0.6 : 0), value, safe;
        if (best < 0) value = stockLeft ? -points * 1.2 - keep : trump ? POW(c) - 4 : points >= 10 ? 1 : -points;
        else if (ours && !wins) value = points * (sure * 2 - 1) - keep;
        else if (wins) value = (ours ? 0 : pot) + (trump ? 0 : points * (sure * 2 - 1)) + (npairs > breaks ? 12 : 1.5) - keep;
        else value = -points - pot * 0.2 - keep;
        /* de vueltas: rematar si con esta baza se llega a 101 y no regalarla si con ella se van los otros */
        safe = trump && IDX(c) == I_AS ? 1 : best >= 0 ? sure : 0;
        if ((best < 0 || wins || ours) && pot + points >= gap) value += 60 * safe;
        if (best >= 0 && !ours && !wins && pot + points >= theirGap) value -= 60;
        if (value > top) { choice = c; top = value; }
    }
    return choice;
}
static double playOut(const U64 *dealt, const int *stock0, int nst0, const int *mesa0, const int *quien0, int n0, int seat, int firstCard)
{
    U64 hands[4];
    int stock[40], nst = nst0, scores[2], sung = 0, mesa[4], quien[4], n = n0, turn = seat, planned = firstCard, tricks, w;
    memcpy(hands, dealt, sizeof(hands));
    memcpy(stock, stock0, sizeof(int) * nst0);
    memcpy(mesa, mesa0, sizeof(int) * n0); memcpy(quien, quien0, sizeof(int) * n0);
    scores[0] = E.scores[0]; scores[1] = E.scores[1];
    for (w = 0; w < 4; w++) sung |= E.cantados[w];
    for (tricks = 1; ; tricks++) {
        int winner, team, i, song;
        while (n < 4) {
            int card = planned >= 0 ? planned : simplePairCard(hands[turn], mesa, quien, n, turn, nst, sung, scores);
            planned = -1;
            if (card < 0) return worthOf(scores, tricks);       /* reparto incompleto: no se sigue */
            hands[turn] &= ~BIT(card);
            mesa[n] = card; quien[n] = turn; n++;
            turn = (turn + 1) & 3;
        }
        winner = quien[ganadoraMesa(mesa, 4)];
        team = LADO(winner);
        for (i = 0; i < 4; i++) scores[team] += P(mesa[i]);
        if (g_pVueltas && scores[team] >= META) return worthOf(scores, tricks);
        if (nst > 1 && POW(stock[0]) > PODER[I_SIETE]) {
            int siete = E.paloTriunfo * 10 + I_SIETE, k;
            for (k = 0; k < 2; k++) {
                int who = k ? COMPA(winner) : winner;
                if (hands[who] & BIT(siete)) { hands[who] = (hands[who] & ~BIT(siete)) | BIT(stock[0]); stock[0] = siete; break; }
            }
        }
        turn = winner;
        for (i = 0; i < 4 && nst; i++, turn = (turn + 1) & 3) hands[turn] |= BIT(stock[--nst]);
        if (!hands[winner]) { scores[team] += 10; return worthOf(scores, tricks); }
        song = bestSong(hands, winner, sung);
        if (song >= 0) {
            sung |= 1 << song;
            scores[team] += worthSuit(song);
            if (g_pVueltas && scores[team] >= META) return worthOf(scores, tricks);
        }
        n = 0;
        turn = winner;
    }
}
/* cálculo exacto del final (alfa-beta) */
static double pSolve(const U64 *hands, const int *mesa, const int *quien, int n, int who, const int *scores, int sung, double low, double high);
static double pStep(const U64 *hands, const int *mesa, const int *quien, int n, int who, const int *scores, int sung, int card, double low, double high)
{
    U64 next[4];
    int m2[4], q2[4], winner, team, total[2], i, song;
    memcpy(next, hands, sizeof(next));
    next[who] &= ~BIT(card);
    memcpy(m2, mesa, sizeof(int) * n); memcpy(q2, quien, sizeof(int) * n);
    m2[n] = card; q2[n] = who;
    if (n + 1 < 4) return pSolve(next, m2, q2, n + 1, (who + 1) & 3, scores, sung, low, high);
    winner = q2[ganadoraMesa(m2, 4)];
    team = LADO(winner);
    total[0] = scores[0]; total[1] = scores[1];
    for (i = 0; i < 4; i++) total[team] += P(m2[i]);
    if (g_pVueltas && total[team] >= META) return worthOf(total, 0);
    if (!next[winner]) { total[team] += 10; return worthOf(total, 0); }
    song = bestSong(next, winner, sung);
    if (song >= 0) {
        total[team] += worthSuit(song);
        if (g_pVueltas && total[team] >= META) return worthOf(total, 0);
    }
    return pSolve(next, m2, q2, 0, winner, total, song >= 0 ? sung | (1 << song) : sung, low, high);
}
static double pSolve(const U64 *hands, const int *mesa, const int *quien, int n, int who, const int *scores, int sung, double low, double high)
{
    int mine = LADO(who) == g_pSide, c;
    double value = mine ? -9 : 9;
    U64 legal = legalPairMask(hands[who], mesa, quien, n, who);
    if (!legal) return worthOf(scores, 0);
    for (c = 0; c < 40; c++) if (legal & BIT(c)) {
        double next = pStep(hands, mesa, quien, n, who, scores, sung, c, low, high);
        if (mine) { if (next > value) value = next; if (value > low) low = value; }
        else { if (next < value) value = next; if (value < high) high = value; }
        if (low >= high) break;
    }
    return value;
}
/* reparte al azar lo que no se ve, respetando lo que se sabe (cartas conocidas y palos que faltan) */
static int imagineDeal(int seat, const int *hidden, int nh, int stockCount, U64 *hands, int *stock)
{
    int attempt;
    for (attempt = 0; ; attempt++) {
        int mix[40], homes[40], i, j, w, nst = 0, stockRoom = stockCount - (E.triunfo >= 0), fits = 1, cuenta[4];
        for (w = 0; w < 4; w++) { hands[w] = w == seat ? maskDe(E.mano[seat], E.n[seat]) : E.known[w]; cuenta[w] = popc(hands[w]); }
        memcpy(mix, hidden, sizeof(int) * nh);
        baraja(mix, nh);
        /* primero se colocan los palos que menos manos pueden tener */
        for (i = 0; i < nh; i++) {
            homes[i] = 0;
            for (w = 0; w < 4; w++) if (w != seat && (attempt > 20 || !(E.voids[w] & (1 << PALO(mix[i]))))) homes[i]++;
        }
        for (i = 1; i < nh; i++) for (j = i; j > 0 && homes[j - 1] > homes[j]; j--) {
            int t = mix[j]; mix[j] = mix[j - 1]; mix[j - 1] = t; t = homes[j]; homes[j] = homes[j - 1]; homes[j - 1] = t;
        }
        for (i = 0; i < nh; i++) {
            int room = 0, spot, home = -1, c = mix[i];
            for (w = 0; w < 4; w++)
                if (w != seat && (attempt > 20 || !(E.voids[w] & (1 << PALO(c)))) && cuenta[w] < E.n[w]) room += E.n[w] - cuenta[w];
            if (!(room + stockRoom)) { fits = attempt > 40; break; }   /* nunca se queda buscando sin fin */
            spot = azar(room + stockRoom);
            for (w = 0; w < 4; w++)
                if (w != seat && (attempt > 20 || !(E.voids[w] & (1 << PALO(c)))) && cuenta[w] < E.n[w]) {
                    spot -= E.n[w] - cuenta[w];
                    if (spot < 0) { home = w; break; }
                }
            if (home >= 0) { hands[home] |= BIT(c); cuenta[home]++; }
            else { stock[nst++] = c; stockRoom--; }
        }
        if (!fits) continue;
        if (E.triunfo >= 0) { memmove(stock + 1, stock, sizeof(int) * nst); stock[0] = E.triunfo; nst++; }   /* la muestra se roba la última */
        return nst;
    }
}
static int choosePairCard(int seat)
{
    int stockCount = E.nmazo + (E.triunfo >= 0), cards[8], nc = 0, i, c, w, hidden[40], nh = 0, deals = PAIR_DEALS, choice = 0;
    int exact, missing, holding = 0, leadsDrag;
    U64 hand = maskDe(E.mano[seat], E.n[seat]), placed, legal;
    double totals[8];
    g_pSide = LADO(seat); g_pVueltas = E.vueltas;
    legal = stockCount ? hand : legalPairMask(hand, E.mesa, E.mesaQuien, E.nmesa, seat);
    for (i = 0; i < E.n[seat]; i++) if (legal & BIT(E.mano[seat][i])) cards[nc++] = E.mano[seat][i];
    if (nc == 1) return cards[0];
    placed = hand;
    for (i = 0; i < E.nvistos; i++) placed |= BIT(E.vistos[i]);
    for (i = 0; i < E.nmesa; i++) placed |= BIT(E.mesa[i]);
    if (E.triunfo >= 0) placed |= BIT(E.triunfo);
    for (w = 0; w < 4; w++) if (w != seat) placed |= E.known[w];
    for (c = 0; c < 40; c++) if (!(placed & BIT(c))) hidden[nh++] = c;
    exact = !stockCount && E.n[seat] <= 3;
    missing = E.vueltas ? META - E.scores[g_pSide] : LEJOS;
    if (E.nmesa) holding = LADO(E.mesaQuien[ganadoraMesa(E.mesa, E.nmesa)]) == g_pSide;
    leadsDrag = !E.nmesa && !stockCount;          /* salir de triunfo en el arrastre sí es jugada normal */
    if (!nh) deals = 1;                           /* ya se sabe dónde está todo */
    for (i = 0; i < nc; i++) totals[i] = leadsDrag ? 0 : -deals * bigTrumpCost(cards[i], E.mesa, E.nmesa, holding, missing);
    for (i = 0; i < deals; i++) {
        U64 hands[4];
        int stock[41], nst = imagineDeal(seat, hidden, nh, stockCount, hands, stock), k, sung = 0;
        for (w = 0; w < 4; w++) sung |= E.cantados[w];
        for (k = 0; k < nc; k++)
            totals[k] += exact ? pStep(hands, E.mesa, E.mesaQuien, E.nmesa, seat, E.scores, sung, cards[k], -9, 9)
                               : playOut(hands, stock, nst, E.mesa, E.mesaQuien, E.nmesa, seat, cards[k]);
    }
    for (i = 1; i < nc; i++) {
        double gain = totals[i] - totals[choice];
        if (gain > 1e-6 || (gain > -1e-6 && POW(cards[i]) < POW(cards[choice]))) choice = i;
    }
    return cards[choice];
}

/* ======================= ranking y guardado ======================= */

typedef struct { int fecha, rival, win, you, them, abandoned; } PARTIDA;
typedef struct { int wins, losses, streak, best, w[NRIVALES], l[NRIVALES], nhist; PARTIDA hist[15]; } RANKING;
static RANKING g_rk[2];                  /* uno por modo: 0 el 1 contra 1, 1 el 2 contra 2 */
static int g_rankVer = 0;                /* el que se está viendo */
static void guarda(void);
static int fechaHoy(void);

/* en el 2 contra 2 se apunta con qué pareja jugabas */
static void rankRecord(int win, int you, int them, int abandoned)
{
    RANKING *d = &g_rk[E.pairs ? 1 : 0];
    int r = E.pairs ? E.cast[PAR] : E.rival;
    if (win) { d->wins++; d->w[r]++; d->streak = (d->streak > 0 ? d->streak : 0) + 1; }
    else { d->losses++; d->l[r]++; d->streak = (d->streak < 0 ? d->streak : 0) - 1; }
    if (d->streak > d->best) d->best = d->streak;
    memmove(d->hist + 1, d->hist, sizeof(PARTIDA) * 14);
    d->hist[0].fecha = fechaHoy(); d->hist[0].rival = r; d->hist[0].win = win;
    d->hist[0].you = you; d->hist[0].them = them; d->hist[0].abandoned = abandoned;
    if (d->nhist < 15) d->nhist++;
}
static void rankSummary(char *t)
{
    RANKING *d = &g_rk[E.pairs ? 1 : 0];
    txf(t, TX(RANK_RESUMEN), num(d->wins), num(d->losses), 0);
    if (d->streak > 1) { cat(t, " · "); txf(t + strlen(t), TX(RACHA_V), num(d->streak), 0, 0); }
    else if (d->streak < -1) { cat(t, " · "); txf(t + strlen(t), TX(RACHA_D), num(-d->streak), 0, 0); }
}

/* ======================= reacciones de los personajes ======================= */

enum { G_NADA, G_HELLO, G_THINK, G_WIN, G_CHEER, G_CUT, G_CHAMP, G_SLY, G_TWENTY, G_FORTY, G_OUCH,
       G_ANGRY, G_LOSE, G_MEH, G_SKEPTIC, G_HURRY, G_COOL };
static const int GESTO_EV[NEVENTOS] = {
    G_HELLO, G_THINK, G_WIN, G_CHEER, G_CUT, G_LOSE, G_OUCH, G_ANGRY, G_MEH, G_TWENTY,
    G_FORTY, G_SKEPTIC, G_SLY, G_THINK, G_CHEER, G_LOSE, G_CHEER, G_CHAMP, G_LOSE,
    G_HURRY, G_COOL, G_SKEPTIC, G_OUCH,
    /* mateHello mateWin mateLoad mateOops mateLose mateSing mateVictory mateDefeat */
    G_HELLO, G_CHEER, G_WIN, G_ANGRY, G_OUCH, G_CHEER, G_CHAMP, G_LOSE };

static void refresca(void);
static void toast(const char *t);

static int anyRival(void) { return E.pairs ? (azar(2) ? DER : IZQ) : EL; }
static const char *nameOf(int who) { return who == YO ? TX(TU_MIN) : RIVAL_NOMBRE[E.cast[who]]; }
/* los rivales: "Julián" o "Julián y Darío" */
static void sideName(char *d)
{
    if (E.pairs) txf(d, TX(Y_CONJ), RIVAL_NOMBRE[E.cast[DER]], RIVAL_NOMBRE[E.cast[IZQ]], 0);
    else strcpy(d, RIVAL_NOMBRE[E.rival]);
}

/* Saca las frases como de un saco: no repite ninguna hasta haber dicho todas las de esa situación.
   En el 2 contra 2 cada personaje lleva su saco. */
static int pickLine(int seat, int ev)
{
    int count = nfrases(E.cast[seat], ev), i, idx, *bolsa = E.bolsa[seat][ev];
    if (!E.nbolsa[seat][ev]) {
        int previous = E.ultimaFrase[seat][ev];
        for (i = 0; i < count; i++) bolsa[i] = i;
        baraja(bolsa, count);
        E.nbolsa[seat][ev] = count;
        if (count > 1 && bolsa[count - 1] == previous) {
            int t = bolsa[count - 1];
            memmove(bolsa + 1, bolsa, sizeof(int) * (count - 1));
            bolsa[0] = t;
        }
    }
    idx = bolsa[--E.nbolsa[seat][ev]];
    E.ultimaFrase[seat][ev] = idx;
    return idx;
}

/* En las veinte se dice el palo («¡Veinte en oros!»); las cuarenta son siempre en triunfo. seat -1: un rival cualquiera. */
static void reactRival(int ev, int speak, int importance, int suit, int seat)
{
    int idx;
    if (seat < 0) seat = anyRival();
    idx = pickLine(seat, ev);
    g_gesto = GESTO_EV[ev];
    g_gestoSeat = seat;
    g_gestoGrande = importance >= 2;
    g_gestoT = g_emoteT = g_lineaT = ahora();
    E.hablaSeat = seat; E.evento = ev; E.frase = idx; E.fraseSuit = suit;
    if (speak) { voz(E.cast[seat], ev, idx, importance, suit); E.lastSpoke = E.trick; }
    g_sucio = 1;
}

static void setMessage(const char *a, const char *b, int cante)
{
    strncpy(g_msg1, a, sizeof(g_msg1) - 1); g_msg1[sizeof(g_msg1) - 1] = 0;
    strncpy(g_msg2, b, sizeof(g_msg2) - 1); g_msg2[sizeof(g_msg2) - 1] = 0;
    g_msgCante = cante;
    g_sucio = 1;
}

static void addPoints(int side, int points)
{
    int i;
    if (!points) return;
    if (E.scores[side] < BUENAS && E.scores[side] + points >= BUENAS && !E.buenasSaid[side]) {
        E.buenasSaid[side] = 1;
        E.crossedBuenas = side;
    }
    E.scores[side] += points;
    E.handScores[side] += points;
    for (i = 0; i < 6; i++) if (!g_chips[i].pts || ahora() - g_chips[i].t > 1400) break;
    if (i < 6) { g_chips[i].who = side; g_chips[i].pts = points; g_chips[i].t = ahora(); }
}

static void vuela(int carta, int x0, int y0, int x1, int y1, int dur, int recoger)
{
    int i;
    for (i = 0; i < 8; i++) if (!g_vuelo[i].activo) break;
    if (i == 8) i = 0;
    g_vuelo[i].carta = carta; g_vuelo[i].x0 = x0; g_vuelo[i].y0 = y0; g_vuelo[i].x1 = x1; g_vuelo[i].y1 = y1;
    g_vuelo[i].dur = dur; g_vuelo[i].t0 = ahora(); g_vuelo[i].activo = 1; g_vuelo[i].recoger = recoger;
    g_vuelo[i].mini = E.pairs;
}

/* ======================= desarrollo de la partida ======================= */

static int g_rotacion[NRIVALES], g_nrotacion = 0;
static int nextRival(int previous)
{
    int i;
    if (!g_nrotacion) {
        for (i = 0; i < NRIVALES; i++) g_rotacion[i] = i;
        baraja(g_rotacion, NRIVALES);
        if (g_rotacion[0] == previous) { int t = g_rotacion[0]; memmove(g_rotacion, g_rotacion + 1, sizeof(int) * (NRIVALES - 1)); g_rotacion[NRIVALES - 1] = t; }
        g_nrotacion = NRIVALES;
    }
    i = g_rotacion[0];
    memmove(g_rotacion, g_rotacion + 1, sizeof(int) * (NRIVALES - 1));
    g_nrotacion--;
    return i;
}

static void hideCanteOptions(void) { E.pendingCante = 0; E.npending = 0; E.pendingSwap = 0; g_sucio = 1; }

static void dealHand(void)
{
    int deck[40], i, k = 0, w;
    for (i = 0; i < 40; i++) deck[i] = i;
    baraja(deck, 40);
    E.triunfo = deck[39]; E.paloTriunfo = PALO(E.triunfo);
    for (w = 0; w < NS; w++) { for (i = 0; i < 6; i++) E.mano[w][i] = deck[k++]; E.n[w] = 6; }
    for (w = NS; w < 4; w++) E.n[w] = 0;
    for (i = 0; k < 39; k++) E.mazo[i++] = deck[k];
    E.nmazo = i;
    E.nmesa = 0; memset(E.visto, 0, sizeof(E.visto)); E.nvistos = 0;
    memset(E.known, 0, sizeof(E.known)); memset(E.voids, 0, sizeof(E.voids));
    E.turno = E.leader; E.lastTrickWinner = -1; E.lastTrickPoints = 0; E.canteRight = -1;
    E.tricksWon[0] = E.tricksWon[1] = 0; E.handScores[0] = E.handScores[1] = 0;
    memset(E.cantados, 0, sizeof(E.cantados));
    E.canteDeclined = E.swapSkipped = E.oops = 0;
    E.trick = 1; E.busy = 0; E.ended = 0; E.betweenHands = 0; E.arrastreAnnounced = 0;
    E.pairNotified = 0; E.cpuLostRun = 0; E.crossedBuenas = -1; E.turnSince = 0; E.hurried = 0;
    hideCanteOptions();
    g_ov = OV_NADA;
}

/* Nueva partida completa: personajes nuevos y marcador a cero. En el 2 contra 2 va rotando quién es tu pareja. */
static void newGame(int speak, int pairs)
{
    int picked, otros[NRIVALES], no = 0, i;
    char t[160];
    resetTimers();
    g_fx = 0;
    paraVoz();
    picked = nextRival(g_hayPartida ? (E.pairs ? E.cast[PAR] : E.rival) : -1);
    memset(&E, 0, sizeof(E));
    memset(E.ultimaFrase, -1, sizeof(E.ultimaFrase));
    E.pairs = pairs; g_modo = pairs;
    E.cast[0] = -1;
    if (pairs) {
        for (i = 0; i < NRIVALES; i++) if (i != picked) otros[no++] = i;
        baraja(otros, no);
        E.cast[PAR] = picked; E.cast[DER] = otros[0]; E.cast[IZQ] = otros[1];
        E.rival = otros[0];
    } else { E.rival = picked; E.cast[EL] = picked; E.cast[2] = E.cast[3] = picked; }
    E.lastSpoke = -9; E.hand = 1; E.leader = YO; E.selfLine = 1;
    g_hayPartida = 1;
    dealHand();
    if (pairs) reactRival(EV_MATEHELLO, speak, 1, -1, PAR); else reactRival(EV_HELLO, speak, 1, -1, EL);
    if (pairs) { txf(t, TX(VAS_CON), RIVAL_NOMBRE[picked], 0, 0); setMessage(TX(TU_TURNO), t, 0); }
    else setMessage(TX(TU_TURNO), TX(ELIGE_CARTA), 0);
    refresca();
}

static void cpuPlay(int a);
/* Nadie llegó a 101: se juega otra mano «de vueltas» con los puntos acumulados. Sale el siguiente. */
static void startNextHand(void)
{
    char t[160];
    resetTimers();
    E.hand++;
    E.vueltas = 1;
    E.leader = nextSeat(E.leader);
    dealHand();
    refresca();
    if (E.turno != YO) {
        txf(t, TX(DV_SALE), nameOf(E.turno), 0, 0);
        setMessage(t, TX(GANA_ANTES), 0);
        later(cpuPlay, 0, 1100);
    } else setMessage(TX(DV_SALES), TX(GANA_ANTES), 0);
}

/* Apunta lo que todos ven: palos que no tiene, cartas conocidas que ya ha soltado y si te comes sin necesidad
   la baza de tu pareja. */
static void notePairPlay(int who, int card, const int *legal, int nl)
{
    int b, i;
    if (!stockLive() && E.nmesa && PALO(card) != PALO(E.mesa[0])) {
        int best;
        b = ganadoraMesa(E.mesa, E.nmesa); best = E.mesa[b];
        E.voids[who] |= 1 << PALO(E.mesa[0]);
        /* quien no falla debiendo, no tiene triunfos */
        if (LADO(E.mesaQuien[b]) != LADO(who) && PALO(best) != E.paloTriunfo && PALO(card) != E.paloTriunfo)
            E.voids[who] |= 1 << E.paloTriunfo;
    }
    E.known[who] &= ~BIT(card);
    if (who != YO || E.nmesa != 3) return;
    b = ganadoraMesa(E.mesa, E.nmesa);
    E.oops = 0;
    if (E.mesaQuien[b] == PAR && beatsOnTable(card, E.mesa[b]))
        for (i = 0; i < nl; i++) if (!beatsOnTable(legal[i], E.mesa[b])) E.oops = 1;
}

static void resolveTrick(int a);
static void playCard(int who, int card)
{
    int legal[8], nl, i, x0, y0, x1, y1;
    if (E.busy || E.ended || E.turno != who) return;
    nl = legalCards(who, legal);
    if (!tiene(legal, nl, card)) { toast(E.pairs ? TX(ERR_ARRASTRE_P) : TX(ERR_ARRASTRE)); return; }
    if (E.pairs) notePairPlay(who, card, legal, nl);
    /* animación: de la mano al hueco de la mesa */
    if (who == YO) {
        int orden[8], n = manoOrdenada(orden);
        for (i = 0; i < n && orden[i] != card; i++) ;
        posManoYo(i, n, &x0, &y0); y0 -= S(8);
    } else if (E.pairs) posAsiento(who, &x0, &y0);
    else {
        for (i = 0; i < E.n[EL] && E.mano[EL][i] != card; i++) ;
        posManoEl(i, E.n[EL], &x0, &y0);
    }
    posHueco(who, &x1, &y1);
    vuela(card, x0, y0, x1, y1, 200, 0);
    quitaDeMano(who, card);
    E.mesa[E.nmesa] = card; E.mesaQuien[E.nmesa] = who; E.nmesa++;
    if (who == YO) E.turnSince = 0;
    efecto(EF_CARD, 0);
    if (E.nmesa == NS) {
        E.busy = 1;
        setMessage(TX(BAZA_EN_JUEGO), "", 0);
        later(resolveTrick, 0, E.pairs ? 1100 : 800);
    } else {
        E.turno = nextSeat(who);
        if (E.turno != YO) {
            int tough = P(card) >= 10 || PALO(card) == E.paloTriunfo;
            char t[100];
            g_gesto = G_THINK; g_gestoT = ahora(); g_gestoSeat = E.turno;
            if (!E.pairs && E.trick > 1 && E.trick - E.lastSpoke > 2 && azar01() < (tough ? 0.3 : 0.08)) reactRival(EV_THINK, 1, 1, -1, EL);
            txf(t, TX(TURNO_DE), nameOf(E.turno), 0, 0);
            setMessage(t, TX(PENSANDO), 0);
            later(cpuPlay, 0, tough ? 950 : 650);
        } else setMessage(TX(TU_TURNO), E.pairs && LADO(E.mesaQuien[ganadoraMesa(E.mesa, E.nmesa)]) == 0 ? TX(BAZA_VUESTRA) : TX(RESPONDE), 0);
    }
    refresca();
}

static void cpuPlay(int a)
{
    int cards[8], nc, lead, pick, who = E.turno;
    (void)a;
    if (E.ended || E.busy || who == YO) return;
    if (E.pairs) { playCard(who, choosePairCard(who)); return; }
    nc = legalCards(EL, cards);
    if (!nc) return;
    lead = E.nmesa ? E.mesa[0] : -1;
    pick = stockLive() ? weighStockCard(cards, nc, lead) : chooseDragCard(cards, nc, lead);
    playCard(EL, pick);
}

/* Sonido y comentario del rival según lo que ha pasado de verdad en la baza (1 contra 1). */
static void reactToTrick(int winner, int points, int lastTrick, int aboutToSing)
{
    int rivalWins = winner == EL, first = E.mesa[0], second = E.mesa[1], firstWho = E.mesaQuien[0];
    int won = firstWho == winner ? first : second, lost = firstWho == winner ? second : first;
    int cut = winner != firstWho && PALO(won) == E.paloTriunfo && PALO(lost) != E.paloTriunfo;
    int juicy = P(lost) >= 10, crossed, ev, importance, resting;
    double chance;
    if (cut) efecto(EF_CUT, 0);
    if (rivalWins && juicy) efecto(EF_SAD, cut ? 0.26 : 0);
    else if (!rivalWins && points >= 10) efecto(EF_COINS, cut ? 0.2 : 0);
    else if (!rivalWins && points) efecto(EF_WIN, 0);
    else if (!points) efecto(EF_ZERO, 0);

    E.cpuLostRun = rivalWins ? 0 : E.cpuLostRun + 1;
    crossed = E.crossedBuenas;
    E.crossedBuenas = -1;
    if (lastTrick || aboutToSing) return;
    if (rivalWins) {
        if (cut && juicy) { ev = EV_CUT; chance = 1; importance = 2; }
        else if (points >= 20) { ev = EV_BIGWIN; chance = 0.75; importance = 2; }
        else if (cut) { ev = EV_CUT; chance = 0.3; importance = 1; }
        else if (!points) { ev = EV_ZERO; chance = 0.22; importance = 1; }
        else { ev = EV_WIN; chance = 0.22; importance = 1; }
    } else {
        int rivalLostBig = lost == first && juicy;
        if (cut && rivalLostBig) { ev = EV_TRUMPED; chance = 1; importance = 2; }
        else if (juicy || points >= 20) { ev = EV_BIGLOSE; chance = 0.8; importance = 2; }
        else if (cut) { ev = EV_TRUMPED; chance = 0.35; importance = 1; }
        else if (!points) { ev = EV_ZERO; chance = 0.22; importance = 1; }
        else { ev = EV_LOSE; chance = 0.22; importance = 1; }
    }
    if (importance < 2 && crossed >= 0) { ev = crossed == EL ? EV_BUENAS : EV_PLAYERBUENAS; chance = 0.85; importance = 2; }
    else if (importance < 2 && (E.cpuLostRun == 3 || E.cpuLostRun == 6)) { ev = EV_STREAK; chance = 0.8; importance = 2; }
    resting = importance < 2 && (E.trick < 2 || E.trick - E.lastSpoke < 3);
    reactRival(ev, !resting && azar01() < chance, importance, -1, EL);
}

/* En el 2 contra 2 comenta uno solo: tu pareja o el rival al que le toca de cerca. */
static void reactToPairTrick(int winner, int points, int lastTrick, int aboutToSing)
{
    int ours = LADO(winner) == 0, i, ntaken = 0, takenWho = -1, cut, loaded = 0, oops = E.oops, crossed = E.crossedBuenas;
    int winCard = -1, ev, importance, seat, coin, rival, resting;
    double chance;
    for (i = 0; i < 4; i++) {
        if (LADO(E.mesaQuien[i]) != LADO(winner) && P(E.mesa[i]) >= 10) { if (takenWho < 0) takenWho = E.mesaQuien[i]; ntaken++; }
        if (E.mesaQuien[i] == winner) winCard = E.mesa[i];
        if (winner == PAR && E.mesaQuien[i] == YO && P(E.mesa[i]) >= 10) loaded = 1;
    }
    cut = PALO(E.mesa[0]) != E.paloTriunfo && PALO(winCard) == E.paloTriunfo;
    E.oops = 0;
    E.crossedBuenas = -1;
    if (cut) efecto(EF_CUT, 0);
    if (!points) efecto(EF_ZERO, 0);
    else if (ours) efecto(points >= 10 ? EF_COINS : EF_WIN, cut ? 0.2 : 0);
    else if (ntaken) efecto(EF_SAD, cut ? 0.26 : 0);
    if (lastTrick || aboutToSing) return;
    coin = azar01() < 0.5;
    rival = ours ? anyRival() : winner;
    if (oops) { ev = EV_MATEOOPS; chance = 0.85; importance = 2; seat = PAR; }
    else if (loaded) { ev = EV_MATELOAD; chance = 0.85; importance = 2; seat = PAR; }
    else if (ours && (ntaken || points >= 20)) {
        if (coin || !ntaken) { ev = EV_MATEWIN; seat = PAR; } else { ev = EV_BIGLOSE; seat = takenWho; }
        chance = 0.85; importance = 2;
    } else if (!ours && (ntaken || points >= 20)) {
        if (coin) { ev = EV_MATELOSE; seat = PAR; } else { ev = cut ? EV_CUT : EV_BIGWIN; seat = winner; }
        chance = 0.85; importance = 2;
    } else if (crossed >= 0) { ev = crossed == 1 ? EV_BUENAS : EV_PLAYERBUENAS; chance = 0.85; importance = 2; seat = rival; }
    else { ev = points ? (ours ? EV_LOSE : EV_WIN) : EV_ZERO; chance = 0.22; importance = 1; seat = rival; }
    resting = importance < 2 && (E.trick < 2 || E.trick - E.lastSpoke < 3);
    reactRival(ev, !resting && azar01() < chance, importance, -1, seat);
}

static void finishMatch(int side, int reason);
static void finishOut(int side) { finishMatch(side, 0); }
static int reachedTarget(int side) { return E.vueltas && E.scores[side] >= META; }
static void trasBaza(int winner);

static void resolveTrick(int a)
{
    int winner = winnerOfTrick(), side = LADO(winner), points = 0, lastTrick, aboutToSing = 0, i, k;
    char t[100], u[80];
    (void)a;
    for (i = 0; i < E.nmesa; i++) points += P(E.mesa[i]);
    addPoints(side, points);
    E.tricksWon[side]++;
    for (i = 0; i < E.nmesa; i++) marcaVista(E.mesa[i]);
    E.lastTrickWinner = winner;
    E.lastTrickPoints = points;
    E.turno = winner;
    lastTrick = handsEmpty();
    if (!lastTrick)
        for (k = 0; k < (E.pairs ? 2 : 1); k++) {
            int who = k ? COMPA(winner) : winner;
            if (who != YO && (eligibleCantes(who) || canSwapAfterTrick(who))) aboutToSing = 1;
        }
    if (E.pairs) reactToPairTrick(winner, points, lastTrick, aboutToSing);
    else reactToTrick(winner, points, lastTrick, aboutToSing);
    if (winner == YO) strcpy(t, TX(BAZA_TI)); else txf(t, TX(BAZA_PARA), nameOf(winner), 0, 0);
    if (winner == PAR && E.pairs) txf(u, points ? TX(MAS_VOSOTROS) : TX(SIN_VOSOTROS), num(points), 0, 0);
    else if (points) strcpy(u, mas(points)); else strcpy(u, TX(SIN_TANTOS));
    setMessage(t, u, 0);
    refresca();
    if (reachedTarget(side)) { later(finishOut, side, 1100); return; }
    later(trasBaza, winner, E.pairs ? 1050 : 850);
}

/* Tras ganar una baza: primero se puede cambiar el siete (antes de robar, mientras quede mazo), luego se roba
   y, ya con la carta nueva, quien ganó la baza puede cantar (en el 2 contra 2, cualquiera de la pareja).
   Quien ha perdido la baza no puede cantar. */
static void drawCards(int winner);
static void checkCante(int winner);
static void nextTrick(int winner);

static void swapSeven(int who)
{
    int seven = E.paloTriunfo * 10 + I_SIETE, taken = E.triunfo, i;
    char t[100], u[100];
    if (!canSwapSeven(who)) return;
    for (i = 0; i < E.n[who]; i++) if (E.mano[who][i] == seven) E.mano[who][i] = taken;
    E.triunfo = seven;
    efecto(EF_SWAP, 0);
    if (E.pairs) E.known[who] |= BIT(taken);
    if (who != YO) reactRival(EV_SWAP, 1, 2, -1, who);
    if (who == YO) strcpy(t, TX(CAMBIAS_7)); else txf(t, TX(CAMBIA_7), nameOf(who), 0, 0);
    txf(u, who == YO ? TX(TE_LLEVAS) : TX(SE_LLEVA), RANGO_TX(IDX(taken)), 0, 0);
    setMessage(t, u, 1);
    refresca();
}

static void trasBaza(int winner)
{
    int i, tx, ty;
    if (E.pairs) {
        posAsiento(winner, &tx, &ty);
        if (winner == YO) { tx = S(PX - 28); ty = S(400); }
    } else { tx = S(CX - 44); ty = winner == EL ? S(10) : S(400); }
    for (i = 0; i < E.nmesa; i++) {   /* las cartas se van hacia quien gana la baza */
        int x, y;
        posHueco(E.mesaQuien[i], &x, &y);
        vuela(E.mesa[i], x, y, tx, ty, 260, 1);
    }
    E.nmesa = 0;
    E.canteRight = winner;
    if (E.ended) return;
    /* cambiar el siete antes de robar (robar puede llevarse la última carta del mazo); en el 2 contra 2
       vale también si la baza la ha ganado tu pareja */
    for (i = 0; i < (E.pairs ? 2 : 1); i++) {
        int who = i ? COMPA(winner) : winner;
        if (!canSwapSeven(who)) continue;
        if (who != YO) { swapSeven(who); later(drawCards, winner, 1500); return; }
        E.pendingCante = 1; E.pendingWinner = winner; E.pendingSwap = 1; E.pendingStage = 0; E.npending = 0;
        setMessage(TX(PUEDES_CAMBIAR), winner == YO ? TX(GANASTE) : TX(BAZA_ES_VUESTRA), 0);
        refresca();
        return;
    }
    drawCards(winner);
}

/* Ya robadas las cartas, quien ganó la baza puede cantar antes de salir, también si la pareja se la ha dado el robo.
   Si acaba de robar el siete de triunfo y aún hay mazo, también puede cambiarlo.
   En el 2 contra 2 puede cantar cualquiera de la pareja que ganó, uno solo por baza: primero quien tenga el cante mayor. */
static void announceCante(int who, int suit);
static void checkCante(int winner)
{
    int k, mejor = -1, mejorValor = -1, possible = 0, swap = 0, lista[4];
    if (E.ended) return;
    for (k = 0; k < (E.pairs ? 2 : 1); k++) {
        int who = k ? COMPA(winner) : winner, pos, sw, valor;
        if (who == YO && E.canteDeclined) continue;
        pos = hasCanteRight(who) ? eligibleCantes(who) : 0;
        sw = canSwapSeven(who) && !E.swapSkipped;
        if (!pos && !sw) continue;
        valor = sw ? 100 : (pos & (1 << E.paloTriunfo)) ? 40 : 20;
        if (valor > mejorValor) { mejor = who; mejorValor = valor; possible = pos; swap = sw; }
    }
    if (mejor < 0) { nextTrick(winner); return; }
    if (mejor != YO) {
        if (swap) { swapSeven(mejor); later(checkCante, winner, 1500); return; }
        listaCantes(possible, lista);
        announceCante(mejor, lista[0]);
        return;
    }
    E.pendingCante = 1; E.pendingWinner = winner; E.pendingSwap = swap; E.pendingStage = 1;
    E.npending = listaCantes(possible, E.pendingPossible);
    setMessage(E.npending ? TX(PUEDES_CANTAR) : TX(PUEDES_CAMBIAR), winner == YO ? TX(GANASTE_ULTIMA) : TX(ULTIMA_VUESTRA), 0);
    refresca();
}

static void announceCante(int who, int suit)
{
    int points, ev;
    char t[120], u[100];
    if (!hasCanteRight(who) || !(eligibleCantes(who) & (1 << suit))) return;
    points = cantePoints(suit);
    ev = points == 40 ? EV_FORTY : EV_TWENTY;
    E.canteRight = -1;
    E.cantados[who] |= 1 << suit;
    if (E.pairs) E.known[who] |= BIT(suit * 10 + I_REY) | BIT(suit * 10 + I_SOTA);
    addPoints(LADO(who), points);
    hideCanteOptions();
    efecto(points == 40 ? EF_FORTY : EF_TWENTY, 0);
    /* tú también cantas de viva voz; los demás contestan cuando acabas */
    if (who == YO) {
        E.selfLine = 1 - E.selfLine;
        voz(TU, ev, E.selfLine, 3, ev == EV_TWENTY ? suit : -1);
    }
    if (who != YO) reactRival(ev, 1, 3, ev == EV_TWENTY ? suit : -1, who);
    else if (E.pairs && azar01() < 0.7) reactRival(EV_MATESING, 1, 2, -1, PAR);
    else reactRival(EV_YOUSING, azar01() < 0.85, 2, -1, -1);
    if (points == 40) {
        if (who == YO) txf(t, TX(CANTAS_N), "40", 0, 0); else txf(t, TX(CANTA_N), nameOf(who), "40", 0);
    } else {
        if (who == YO) txf(t, TX(CANTAS_20), PALO_TX(suit), 0, 0); else txf(t, TX(CANTA_20), nameOf(who), PALO_TX(suit), 0);
    }
    if (suit == E.paloTriunfo) strcpy(u, TX(REY_SOTA_TRIUNFO)); else txf(u, TX(REY_SOTA_DE), PALO_TX(suit), 0, 0);
    setMessage(t, u, 1);
    refresca();
    if (reachedTarget(LADO(who))) { later(finishOut, LADO(who), 1600); return; }
    later(nextTrick, E.lastTrickWinner, who == YO ? 1900 : points == 40 ? 2300 : 1750);
}

static void playerSwap(void)
{
    int stage = E.pendingStage, winner = E.pendingWinner;
    if (!E.pendingCante || !E.pendingSwap) return;
    hideCanteOptions();
    swapSeven(YO);
    later(stage == 0 ? drawCards : checkCante, winner, 900);
}
static void singCante(int suit)
{
    int i, ok = 0;
    if (!E.pendingCante) return;
    for (i = 0; i < E.npending; i++) if (E.pendingPossible[i] == suit) ok = 1;
    if (ok) announceCante(YO, suit);
}
static void declineCante(void)
{
    int stage = E.pendingStage, winner = E.pendingWinner;
    if (!E.pendingCante) return;
    hideCanteOptions();
    if (stage == 0) { E.swapSkipped = 1; drawCards(winner); return; }   /* no cambia el siete: roba y aún puede cantar */
    E.canteDeclined = 1;
    checkCante(winner);                     /* en el 2 contra 2 aún puede cantar tu pareja */
}

static void drawOne(int who)
{
    int c = -1;
    if (E.nmazo) c = E.mazo[--E.nmazo];
    else if (E.triunfo >= 0) {
        c = E.triunfo; E.triunfo = -1;
        if (E.pairs) E.known[who] |= BIT(c);      /* la muestra la han visto todos */
    }
    if (c >= 0) E.mano[who][E.n[who]++] = c;
}

static void endHand(int a);
static void drawCards(int winner)
{
    char t[100];
    int i, who;
    E.pendingCante = 0;
    if (E.ended) return;
    if (stockLive()) {
        for (i = 0, who = winner; i < NS; i++, who = nextSeat(who)) drawOne(who);
        efecto(EF_DRAW, 0);
        if (winner == YO) setMessage(TX(ROBANDO), TX(ROBAS_PRIMERO), 0);
        else { txf(t, TX(ROBA_PRIMERO), nameOf(winner), 0, 0); setMessage(TX(ROBANDO), t, 0); }
        if (!stockLive() && !E.arrastreAnnounced) {
            E.arrastreAnnounced = 1;
            efecto(EF_ARRASTRE, 0.35);
            reactRival(EV_ARRASTRE, 1, 2, -1, -1);
            toast(E.pairs ? TX(ARRASTRE_YA_P) : TX(ARRASTRE_YA));
        }
    }
    if (handsEmpty()) {
        /* las diez de últimas */
        E.canteRight = -1;
        addPoints(LADO(winner), 10);
        E.lastTrickPoints += 10;
        if (LADO(winner) == 1) reactRival(EV_LAST, 1, 2, -1, winner);
        else if (E.pairs) reactRival(EV_MATEWIN, 1, 2, -1, PAR);
        else reactRival(EV_LASTLOST, 1, 2, -1, EL);
        if (winner == YO) setMessage(TX(DIEZ_TI), mas(10), 0);
        else { txf(t, TX(DIEZ_DE), nameOf(winner), 0, 0); setMessage(t, mas(10), 0); }
        refresca();
        later(endHand, 0, 1300);
        return;
    }
    refresca();
    checkCante(winner);
}

static void sigueTurno(int winner);
static void nextTrick(int winner)
{
    E.canteRight = -1;
    E.swapSkipped = 0;
    E.canteDeclined = 0;
    hideCanteOptions();
    E.trick++;
    refresca();
    later(sigueTurno, winner, 550);
}
static void sigueTurno(int winner)
{
    char t[100];
    E.busy = 0;
    E.turno = winner;
    if (winner != YO) {
        txf(t, TX(TURNO_DE), nameOf(winner), 0, 0);
        setMessage(t, TX(PENSANDO), 0);
        cpuPlay(0);
    } else {
        setMessage(TX(TU_TURNO), TX(ABRE_BAZA), 0);
        refresca();
    }
}

static void citaResultado(void)
{
    cat(g_resTexto, " "); cat(g_resTexto, quienHabla()); cat(g_resTexto, ": «"); cat(g_resTexto, lineaRival()); cat(g_resTexto, "»");
}
/* Fin de una mano: si alguien llega a 101 gana quien más tenga; si no, se juega de vueltas. */
static void endHand(int a)
{
    int player = E.scores[0], cpu = E.scores[1];
    (void)a;
    E.ended = 1;
    if ((player > cpu ? player : cpu) >= META) {
        int winner = player == cpu ? LADO(E.lastTrickWinner) : player > cpu ? 0 : 1;
        finishMatch(winner, player == cpu ? 1 : 2);
        return;
    }
    E.betweenHands = 1;
    guarda();
    g_fx = 0;
    reactRival(EV_VUELTAS, 1, 2, -1, -1);
    efecto(EF_VUELTAS, 0);
    g_resIcono = IC_VUELTAS;
    strcpy(g_resTitulo, TX(RES_VUELTAS));
    g_resFinal[0] = player; g_resFinal[1] = cpu;
    strcpy(g_resTexto, TX(RES_VUELTAS_TXT));
    citaResultado();
    g_resRecord[0] = 0;
    strcpy(g_resBoton, TX(JUGAR_VUELTAS));
    g_ov = OV_RESULTADO;
    g_sucio = 1;
}

static void borraPartida(void);
/* reason: 0 se va de vueltas, 1 empate, 2 fin de mano */
static void finishMatch(int side, int reason)
{
    int win = side == 0, player = E.scores[0], cpu = E.scores[1];
    char nom[100];
    sideName(nom);
    resetTimers();
    E.ended = 1; E.matchOver = 1; E.busy = 1;
    hideCanteOptions();
    g_resIcono = win ? IC_TROFEO : IC_PLUMA;
    if (win) strcpy(g_resTitulo, E.pairs ? TX(HABEIS_GANADO) : TX(PARTIDA_TI));
    else txf(g_resTitulo, TX(PARTIDA_PARA), nom, 0, 0);
    g_resFinal[0] = player; g_resFinal[1] = cpu;
    if (E.pairs && (win || azar01() < 0.5)) reactRival(win ? EV_MATEVICTORY : EV_MATEDEFEAT, 1, 2, -1, PAR);
    else reactRival(win ? EV_ENDLOSE : EV_ENDWIN, 1, 2, -1, -1);
    efecto(win ? EF_FANFARE : EF_SAD, 0);
    rankRecord(win, player, cpu, 0);
    borraPartida();
    g_fx = win ? 1 : 2; g_fxT = ahora();
    g_resTexto[0] = 0;
    if (E.pairs) {
        if (reason == 0) { if (win) cat(g_resTexto, TX(LLEGAIS_VUELTAS)); else txf(g_resTexto, TX(LLEGAN_VUELTAS), nom, 0, 0); }
        else if (reason == 1) cat(g_resTexto, TX(EMPATE_101));
        else if (E.vueltas) cat(g_resTexto, TX(SE_CIERRA));
        else cat(g_resTexto, win ? TX(GANAIS_BUENAS) : TX(GANAN_BUENAS));
    } else {
        if (reason == 0) { if (win) cat(g_resTexto, TX(LLEGAS_VUELTAS)); else txf(g_resTexto, TX(LLEGA_VUELTAS), nom, 0, 0); }
        else if (reason == 1) cat(g_resTexto, TX(EMPATE_101));
        else if (E.vueltas) cat(g_resTexto, TX(SE_CIERRA));
        else if (win) cat(g_resTexto, TX(GANAS_BUENAS));
        else txf(g_resTexto, TX(GANA_BUENAS), nom, 0, 0);
    }
    citaResultado();
    rankSummary(g_resRecord);
    strcpy(g_resBoton, TX(NUEVA_PARTIDA));
    g_ov = OV_RESULTADO;
    g_sucio = 1;
}

/* Avisa una vez por palo cuando tienes Rey y Sota sin cantar. */
static void notifyPairs(void)
{
    int fresh, suit;
    char t[300];
    if (E.ended || !g_hayPartida) return;
    fresh = eligibleCantes(YO) & ~E.pairNotified;
    if (!fresh) return;
    E.pairNotified |= fresh;
    if (E.pendingCante || (hasCanteRight(YO) && !E.canteDeclined)) return;   /* ya se le está ofreciendo (o se le va a ofrecer) cantar */
    suit = mejorCante(fresh);
    txf(t, E.pairs ? TX(TIENES_CANTE_P) : TX(TIENES_CANTE), num(cantePoints(suit)), cantePoints(suit) == 40 ? TX(TRIUNFO_MIN) : PALO_TX(suit), 0);
    toast(t);
}

static void refresca(void)
{
    g_sucio = 1;
    notifyPairs();
    if (!E.busy && !E.ended && E.turno == YO && !E.pendingCante) guarda();
}

static void toast(const char *t)
{
    double d = letras(t) / 18.0;
    strncpy(g_toast, t, sizeof(g_toast) - 1); g_toast[sizeof(g_toast) - 1] = 0;
    g_toastT = ahora();
    g_toastDur = (DWORD)((d > 2.6 ? d : 2.6) * 1000);
    g_sucio = 1;
}

static void checkIdle(void)
{
    if (E.turno != YO || E.busy || E.ended || E.pendingCante || E.hurried || !g_hayPartida) return;
    if (g_ov != OV_NADA) { E.turnSince = 0; return; }
    if (!E.turnSince) E.turnSince = ahora();
    else if (ahora() - E.turnSince > HURRY_AFTER) {
        E.hurried = 1;
        reactRival(EV_HURRY, 1, 1, -1, E.pairs && azar01() < 0.4 ? PAR : -1);
    }
}

/* Al empezar se elige modo. Si hay una partida a medias, avisa de que contará como perdida. */
static int matchStarted(void)
{
    return g_hayPartida && !E.matchOver && (E.hand > 1 || E.scores[0] + E.scores[1] > 0 || E.trick > 1);
}
static void nuevaPartida(void) { g_ov = OV_MODO; g_sucio = 1; }
static void startMode(int pairs)
{
    g_ov = OV_NADA;
    if (matchStarted()) rankRecord(0, E.scores[0], E.scores[1], 1);
    newGame(1, pairs);
    guarda();
}
static void abandonar(void) { startMode(E.pairs); }
static void botonResultado(void)
{
    g_fx = 0;
    g_ov = OV_NADA;
    if (E.matchOver) newGame(1, E.pairs); else startNextHand();
}

/* ======================= guardado en Guinote.dat ======================= */

static int leeArchivo(const char *nombre, char *buf, int max);
static int escribeArchivo(const char *nombre, const char *buf, int n);

static void lista(char *t, const char *clave, const int *v, int n)
{
    int i;
    cat(t, clave); cat(t, "=");
    for (i = 0; i < n; i++) { if (i) cat(t, ","); catInt(t, v[i]); }
    cat(t, "\n");
}
static void par(char *t, const char *clave, int v) { cat(t, clave); cat(t, "="); catInt(t, v); cat(t, "\n"); }
static int g_hayGuardada = 0;            /* hay partida a medias que guardar */
static int cartasDe(U64 m, int *v) { int c, n = 0; for (c = 0; c < 40; c++) if (m & BIT(c)) v[n++] = c; return n; }

static void guarda(void)
{
    static char t[12000];
    int i, k;
    t[0] = 0;
    cat(t, "# Guiñote de Sobremesa CE: ranking y partida a medias (lo escribe la app)\n");
    par(t, "mudo", g_mudo); par(t, "sinvoces", g_sinVoces); par(t, "modo", g_modo);
    for (k = 0; k < 2; k++) {          /* el ranking de cada modo; el del 2 contra 2 lleva un 2 */
        RANKING *d = &g_rk[k];
        char c[20];
        const char *s = k ? "2" : "";
        strcpy(c, "ganadas"); cat(c, s); par(t, c, d->wins);
        strcpy(c, "perdidas"); cat(c, s); par(t, c, d->losses);
        strcpy(c, "racha"); cat(c, s); par(t, c, d->streak);
        strcpy(c, "mejor"); cat(c, s); par(t, c, d->best);
        strcpy(c, "rival_g"); cat(c, s); lista(t, c, d->w, NRIVALES);
        strcpy(c, "rival_p"); cat(c, s); lista(t, c, d->l, NRIVALES);
        strcpy(c, "historia"); cat(c, s);
        for (i = 0; i < d->nhist; i++) {
            int v[6];
            v[0] = d->hist[i].fecha; v[1] = d->hist[i].rival; v[2] = d->hist[i].win;
            v[3] = d->hist[i].you; v[4] = d->hist[i].them; v[5] = d->hist[i].abandoned;
            lista(t, c, v, 6);
        }
    }
    if (g_hayPartida && !E.matchOver && (g_hayGuardada = 1)) {
        int v[40];
        par(t, "p_rival", E.rival);
        par(t, "p_parejas", E.pairs);
        lista(t, "p_reparto", E.cast, 4);
        lista(t, "p_tantos", E.scores, 2);
        par(t, "p_mano", E.hand); par(t, "p_vueltas", E.vueltas); par(t, "p_sale", E.leader);
        par(t, "p_entre", E.betweenHands);
        lista(t, "p_tantosmano", E.handScores, 2);
        lista(t, "p_yo", E.mano[YO], E.n[YO]); lista(t, "p_el", E.mano[EL], E.n[EL]);
        lista(t, "p_m2", E.mano[2], E.n[2]); lista(t, "p_m3", E.mano[3], E.n[3]);
        lista(t, "p_mazo", E.mazo, E.nmazo);
        par(t, "p_triunfo", E.triunfo); par(t, "p_palo", E.paloTriunfo);
        lista(t, "p_vistas", E.vistos, E.nvistos);
        for (i = 0; i < E.nmesa; i++) { v[2 * i] = E.mesa[i]; v[2 * i + 1] = E.mesaQuien[i]; }
        lista(t, "p_mesa", v, E.nmesa * 2);
        par(t, "p_ultima", E.lastTrickWinner); par(t, "p_ultimapts", E.lastTrickPoints);
        lista(t, "p_bazas", E.tricksWon, 2);
        par(t, "p_baza", E.trick); par(t, "p_arrastre", E.arrastreAnnounced);
        lista(t, "p_cantados4", E.cantados, 4);
        lista(t, "p_faltan", E.voids, 4);
        for (k = 0; k < 4; k++) { char c[12]; strcpy(c, "p_sabe"); catInt(c, k); lista(t, c, v, cartasDe(E.known[k], v)); }
    }
    escribeArchivo("Guinote.dat", t, (int)strlen(t));
}
static void borraPartida(void) { int h = g_hayPartida; g_hayPartida = 0; guarda(); g_hayPartida = h; }

/* lee "clave=1,2,3" */
static int valores(const char *txt, const char *clave, int *v, int max, int desde)
{
    const char *p = txt;
    int kl = (int)strlen(clave), n = 0, vez = 0;
    while (*p) {
        if ((p == txt || p[-1] == '\n') && !strncmp(p, clave, kl) && p[kl] == '=') {
            if (vez++ == desde) {
                p += kl + 1;
                while (*p && *p != '\n' && *p != '\r' && n < max) {
                    v[n++] = atoi(p);
                    while (*p && *p != ',' && *p != '\n') p++;
                    if (*p == ',') p++;
                }
                return n;
            }
        }
        p++;
    }
    return -1;
}
static int valor(const char *txt, const char *clave, int def) { int v; return valores(txt, clave, &v, 1, 0) == 1 ? v : def; }

static int cargaDatos(void)
{
    static char t[12000];
    int n = leeArchivo("Guinote.dat", t, sizeof(t) - 1), i, v[48], k, w;
    if (n <= 0) return 0;
    t[n] = 0;
    g_mudo = valor(t, "mudo", 0); g_sinVoces = valor(t, "sinvoces", 0); g_modo = valor(t, "modo", 0) ? 1 : 0;
    for (k = 0; k < 2; k++) {
        RANKING *d = &g_rk[k];
        char c[20];
        const char *s = k ? "2" : "";
        strcpy(c, "ganadas"); cat(c, s); d->wins = valor(t, c, 0);
        strcpy(c, "perdidas"); cat(c, s); d->losses = valor(t, c, 0);
        strcpy(c, "racha"); cat(c, s); d->streak = valor(t, c, 0);
        strcpy(c, "mejor"); cat(c, s); d->best = valor(t, c, 0);
        strcpy(c, "rival_g"); cat(c, s); valores(t, c, d->w, NRIVALES, 0);
        strcpy(c, "rival_p"); cat(c, s); valores(t, c, d->l, NRIVALES, 0);
        strcpy(c, "historia"); cat(c, s);
        for (i = 0; i < 15 && valores(t, c, v, 6, i) == 6; i++) {
            d->hist[i].fecha = v[0]; d->hist[i].rival = v[1] % NRIVALES; d->hist[i].win = v[2];
            d->hist[i].you = v[3]; d->hist[i].them = v[4]; d->hist[i].abandoned = v[5];
        }
        d->nhist = i;
    }
    /* partida a medias */
    k = valor(t, "p_rival", -1);
    if (k < 0 || k >= NRIVALES) return 0;
    memset(&E, 0, sizeof(E));
    memset(E.ultimaFrase, -1, sizeof(E.ultimaFrase));
    E.rival = k; E.lastSpoke = -9; E.selfLine = 1;
    E.pairs = valor(t, "p_parejas", 0) ? 1 : 0;
    E.cast[0] = -1; E.cast[1] = E.cast[2] = E.cast[3] = k;
    if (E.pairs) {
        if (valores(t, "p_reparto", v, 4, 0) != 4) return 0;
        for (w = 1; w < 4; w++) { if (v[w] < 0 || v[w] >= NRIVALES) return 0; E.cast[w] = v[w]; }
    }
    if (valores(t, "p_tantos", E.scores, 2, 0) != 2) return 0;
    E.buenasSaid[0] = E.scores[0] >= BUENAS; E.buenasSaid[1] = E.scores[1] >= BUENAS;
    E.hand = valor(t, "p_mano", 1); E.vueltas = valor(t, "p_vueltas", 0); E.leader = valor(t, "p_sale", 0) % NS;
    g_hayPartida = 1;
    if (E.pairs) reactRival(EV_MATEHELLO, 0, 1, -1, PAR); else reactRival(EV_HELLO, 0, 1, -1, EL);
    if (valor(t, "p_entre", 0)) {
        E.hand--;
        E.leader = (E.leader + NS - 1) % NS;
        startNextHand();
        toast(TX(PARTIDA_RECUPERADA));
        return 1;
    }
    valores(t, "p_tantosmano", E.handScores, 2, 0);
    E.n[YO] = valores(t, "p_yo", E.mano[YO], 6, 0);
    E.n[EL] = valores(t, "p_el", E.mano[EL], 6, 0);
    if (E.pairs) { E.n[2] = valores(t, "p_m2", E.mano[2], 6, 0); E.n[3] = valores(t, "p_m3", E.mano[3], 6, 0); }
    E.nmazo = valores(t, "p_mazo", E.mazo, 40, 0);
    for (w = 0; w < NS; w++) if (E.n[w] < 0) { g_hayPartida = 0; return 0; }
    if (E.nmazo < 0) { g_hayPartida = 0; return 0; }
    E.triunfo = valor(t, "p_triunfo", -1); E.paloTriunfo = valor(t, "p_palo", 0) & 3;
    n = valores(t, "p_vistas", v, 40, 0);
    for (i = 0; i < n; i++) if (v[i] >= 0 && v[i] < 40) marcaVista(v[i]);
    n = valores(t, "p_mesa", v, 8, 0);
    E.nmesa = n > 0 ? n / 2 : 0;
    for (i = 0; i < E.nmesa; i++) { E.mesa[i] = v[2 * i]; E.mesaQuien[i] = v[2 * i + 1] % NS; }
    E.turno = YO;
    E.lastTrickWinner = valor(t, "p_ultima", -1); E.lastTrickPoints = valor(t, "p_ultimapts", 0);
    E.canteRight = -1;
    valores(t, "p_bazas", E.tricksWon, 2, 0);
    if (valores(t, "p_cantados4", E.cantados, 4, 0) != 4) valores(t, "p_cantados", E.cantados, 2, 0);
    valores(t, "p_faltan", E.voids, 4, 0);
    for (k = 0; k < 4; k++) {
        char c[12];
        strcpy(c, "p_sabe"); catInt(c, k);
        n = valores(t, c, v, 40, 0);
        for (i = 0; i < n; i++) if (v[i] >= 0 && v[i] < 40) E.known[k] |= BIT(v[i]);
    }
    E.trick = valor(t, "p_baza", 1); E.arrastreAnnounced = valor(t, "p_arrastre", 0);
    E.crossedBuenas = -1;
    /* comprobación: tienen que estar las 40 cartas una sola vez */
    {
        int cuenta[40], ok = 1;
        memset(cuenta, 0, sizeof(cuenta));
        for (w = 0; w < NS; w++) for (i = 0; i < E.n[w]; i++) cuenta[E.mano[w][i] % 40]++;
        for (i = 0; i < E.nmazo; i++) cuenta[E.mazo[i] % 40]++;
        for (i = 0; i < E.nmesa; i++) cuenta[E.mesa[i] % 40]++;
        for (i = 0; i < E.nvistos; i++) cuenta[E.vistos[i]]++;
        if (E.triunfo >= 0) cuenta[E.triunfo % 40]++;
        for (i = 0; i < 40; i++) if (cuenta[i] != 1) ok = 0;
        if (!ok) { g_hayPartida = 0; return 0; }
    }
    g_ov = OV_NADA;
    hideCanteOptions();
    setMessage(TX(PARTIDA_RECUPERADA), E.nmesa ? TX(RESPONDE) : TX(TU_TURNO), 0);
    refresca();
    return 1;
}

/* ======================= voces ======================= */

static int g_vozSonando = 0, g_vozPrio = 0, g_hayCola = 0, g_cola[5];
static DWORD g_hushHasta = 0;            /* tras el toc toc de las cuarenta nadie habla hasta que acaba */
static int g_hush[6][5], g_nhush = 0;
static int vozReproduce(int rival, int ev, int idx, int palo);   /* según plataforma: 1 si suena */
static void vozCorta(void);

static void hablaSinVoz(int rival, int ev, int idx)
{
    double s = letras(FRASES[rival][ev][idx]) * 0.055;
    if (s < 1.2) s = 1.2;
    if (s > 4) s = 4;
    g_hablaHasta = ahora() + (DWORD)(s * 1000);
}
static void vozPlay(int rival, int ev, int idx, int imp, int palo)
{
    vozCorta();
    g_hablaVoz = 0;
    if (vozReproduce(rival, ev, idx, palo)) { g_vozSonando = 1; g_vozPrio = imp; g_hablaVoz = rival != TU; g_hablaHasta = 0; }
    else { g_vozSonando = 0; g_vozPrio = 0; if (rival != TU) hablaSinVoz(rival, ev, idx); }
}
/* durante el toc toc se calla quien esté hablando; después van, por orden, los que tenían algo que decir */
static void vozHush(int a)
{
    int i, n = g_nhush, q[6][5];
    (void)a;
    memcpy(q, g_hush, sizeof(q));
    g_nhush = 0;
    g_hushHasta = 0;
    for (i = 0; i < n; i++) voz(q[i][0], q[i][1], q[i][2], q[i][3], q[i][4]);
}
/* Más importante interrumpe; igual o menos importante espera turno si importa (>= 2) o se descarta. */
static void voz(int rival, int ev, int idx, int imp, int palo)
{
    long espera = (long)(g_hushHasta - ahora());
    if (g_nhush && espera <= 0) vozHush(0);          /* por si se perdió la tarea */
    if (g_hushHasta && espera > 0) {
        if (g_vozSonando) { vozCorta(); g_vozSonando = 0; g_vozPrio = 0; g_hablaVoz = 0; }
        if (g_nhush < 6) {
            g_hush[g_nhush][0] = rival; g_hush[g_nhush][1] = ev; g_hush[g_nhush][2] = idx; g_hush[g_nhush][3] = imp; g_hush[g_nhush][4] = palo;
            if (!g_nhush++) later(vozHush, 0, (int)espera);
        }
        return;
    }
    if (g_mudo || g_sinVoces) { if (rival != TU) hablaSinVoz(rival, ev, idx); return; }
    if (!g_vozSonando || imp > g_vozPrio) { g_hayCola = 0; vozPlay(rival, ev, idx, imp, palo); return; }
    if (imp >= 2) { g_hayCola = 1; g_cola[0] = rival; g_cola[1] = ev; g_cola[2] = idx; g_cola[3] = imp; g_cola[4] = palo; }
}
static void vozTerminada(void)
{
    g_vozSonando = 0; g_vozPrio = 0; g_hablaVoz = 0;
    g_sucio = 1;
    if (g_hayCola) {
        g_hayCola = 0;
        if (!g_mudo && !g_sinVoces) vozPlay(g_cola[0], g_cola[1], g_cola[2], g_cola[3], g_cola[4]);
    }
}
static void paraVoz(void)
{
    g_hayCola = 0; g_nhush = 0; g_hushHasta = 0;
    vozCorta();
    g_vozSonando = 0; g_vozPrio = 0; g_hablaVoz = 0; g_hablaHasta = 0;
}

#ifdef PREVIEW
static int vozReproduce(int rival, int ev, int idx, int palo) { (void)rival; (void)ev; (void)idx; (void)palo; return 0; }
static void vozCorta(void) { }
static void efecto(int ef, double retraso) { (void)ef; (void)retraso; }
#else

/* ======================= audio: mezclador propio con waveOut =======================
   La voz y los efectos se mezclan a 22050 Hz mono y se mandan a la salida en el formato que
   acepte la radio (prueba 44100 estéreo, 48000 estéreo, 22050...). Por defecto la salida se abre
   solo mientras suena algo; con audio_siempre=1 en Guinote.ini se queda abierta.
   Lo que pasa al abrir el audio se apunta en Guinote-audio.txt (para averiguar fallos). */

#define FREC 22050
#define NBUF 4
#define BUFM 1024
typedef struct { short *pcm; int n, pos, propio; } CANAL;
static CANAL g_cvoz, g_cef[6];
static short *g_efPcm[NEFECTOS];
static int g_efN[NEFECTOS];
static HWAVEOUT g_wo = NULL;
static WAVEHDR g_wh[NBUF];
static short g_wbuf[NBUF][BUFM * 5];
static int g_wlibre[NBUF];
static int g_silencio = 0, g_volumen = 100, g_audioMal = 0;
static int g_outFrec = 0, g_outCan = 0, g_outFrames = BUFM;      /* formato con el que se abrió */
static int g_iniFrec = 0, g_iniCan = 0, g_audioSiempre = 0;      /* de Guinote.ini */
static int g_iniSalida = -1, g_audioPrueba = 0;                 /* audio_salida, audio_prueba */
static unsigned g_fase = 65536;
static short g_mAnt = 0, g_mAct = 0;
static DWORD g_audioMalT = 0;
static char g_audioLog[3000];
static int g_audioLogHecho = 0;
static HWND g_hwnd;

/* --- síntesis de los efectos (los mismos sonidos del juego web) --- */
static float *g_sint = NULL;
static int g_sintN = 0;
#define SINTMAX (FREC * 3)
static int segs(double s) { return (int)(s * FREC); }
static void tono(double f, double ini, double dur, double vol, int tipo /*0 seno 1 triángulo 2 sierra*/, double hasta)
{
    int a = segs(ini), n = segs(dur), i, sub = segs(0.012);
    double fase = 0, kf = hasta > 0 ? pow(hasta / f, 1.0 / n) : 1, g = 0.001;
    double kUp = pow(vol / 0.001, 1.0 / (sub > 0 ? sub : 1)), kDown = pow(0.001 / vol, 1.0 / (n - sub > 0 ? n - sub : 1));
    for (i = 0; i < n && a + i < SINTMAX; i++) {
        double s;
        if (tipo == 0) s = sin(fase * 2 * PI);
        else if (tipo == 1) s = fase < 0.5 ? 4 * fase - 1 : 3 - 4 * fase;
        else s = 2 * fase - 1;
        g_sint[a + i] += (float)(s * g);
        g = i < sub ? g * kUp : g * kDown;
        fase += f / FREC; if (fase >= 1) fase -= 1;
        f *= kf;
    }
    if (a + i > g_sintN) g_sintN = a + i;
}
static void papel(double ini, double dur, double vol, double f, int paso_bajo)
{
    int a = segs(ini), n = segs(dur), i;
    double w0 = 2 * PI * f / FREC, al = sin(w0) / 2, cw = cos(w0), b0, b1, b2, a0, a1, a2;
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0, g = vol, k = pow(0.001 / vol, 1.0 / n);
    if (paso_bajo) { b0 = (1 - cw) / 2; b1 = 1 - cw; b2 = (1 - cw) / 2; }
    else { b0 = al; b1 = 0; b2 = -al; }
    a0 = 1 + al; a1 = -2 * cw; a2 = 1 - al;
    for (i = 0; i < n && a + i < SINTMAX; i++) {
        double x = azar(20001) / 10000.0 - 1, y = (b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2) / a0;
        x2 = x1; x1 = x; y2 = y1; y1 = y;
        g_sint[a + i] += (float)(y * g);
        g *= k;
    }
    if (a + i > g_sintN) g_sintN = a + i;
}
static void notas(const int *f, int n, double paso, double largo, double vol, int tipo)
{ int i; for (i = 0; i < n; i++) tono(f[i], paso * i, largo, vol, tipo, 0); }

static void sintetiza(int ef)
{
    int i;
    if (!g_sint) g_sint = (float *)malloc(sizeof(float) * SINTMAX);
    if (!g_sint) return;
    memset(g_sint, 0, sizeof(float) * SINTMAX);
    g_sintN = 0;
    switch (ef) {
    case EF_CARD: papel(0, 0.09, 0.19, 1700, 0); tono(130, 0, 0.065, 0.075, 0, 0); break;
    case EF_DRAW: papel(0, 0.10, 0.12, 1250, 0); papel(0.11, 0.09, 0.10, 1850, 0); break;
    case EF_WIN: { static const int f[] = { 392, 523 }; notas(f, 2, 0.085, 0.18, 0.065, 0); break; }
    case EF_COINS: {
        static const double d[] = { 0, 0.07, 0.15, 0.26 };
        for (i = 0; i < 4; i++) { tono(1760 + i * 140, d[i], 0.12, 0.05, 1, 0); tono(2637 + i * 90, d[i] + 0.01, 0.08, 0.025, 0, 0); }
        break; }
    case EF_CUT: papel(0, 0.16, 0.5, 300, 1); tono(95, 0, 0.2, 0.16, 0, 50); papel(0.015, 0.06, 0.25, 2400, 0); break;
    case EF_SAD: {
        static const int f[4][2] = { { 311, 294 }, { 294, 277 }, { 277, 262 }, { 262, 220 } };
        for (i = 0; i < 4; i++) tono(f[i][0], i * 0.32, i == 3 ? 0.75 : 0.28, 0.05, 2, f[i][1]);
        break; }
    case EF_ZERO: tono(220, 0, 0.14, 0.04, 1, 180); tono(165, 0.13, 0.2, 0.04, 1, 140); break;
    case EF_SWAP: papel(0, 0.08, 0.14, 2000, 0); papel(0.09, 0.08, 0.14, 1500, 0);
        tono(660, 0.17, 0.12, 0.045, 1, 0); tono(990, 0.24, 0.16, 0.045, 1, 0); break;
    case EF_TWENTY: { static const int f[] = { 440, 554, 659 }; notas(f, 3, 0.085, 0.18, 0.065, 0); break; }
    case EF_FORTY: {    /* toc toc en la mesa y luego la musiquilla */
        static const int f[] = { 392, 494, 587, 784 };
        for (i = 0; i < 2; i++) {
            double d = i * 0.24;
            tono(165, d, 0.14, 0.4, 0, 80); tono(430, d, 0.08, 0.32, 1, 230); tono(860, d, 0.035, 0.1, 1, 520);
            papel(d, 0.05, 0.6, 1100, 1);
        }
        for (i = 0; i < 4; i++) tono(f[i], 0.62 + i * 0.09, 0.22, 0.05, 1, 0);
        break; }
    case EF_ARRASTRE: { static const int f[] = { 392, 370, 349, 330 }; notas(f, 4, 0.11, 0.2, 0.045, 1); break; }
    case EF_VUELTAS: { static const int f[] = { 262, 330, 392, 330, 392, 523 }; notas(f, 6, 0.09, 0.16, 0.055, 1); break; }
    case EF_FANFARE: { static const int f[] = { 523, 523, 523, 659, 784 }; notas(f, 5, 0.1, 0.22, 0.06, 1);
        tono(1047, 0.55, 0.6, 0.06, 1, 0); break; }
    }
    g_efPcm[ef] = (short *)malloc(sizeof(short) * (g_sintN + 1));
    if (!g_efPcm[ef]) return;
    for (i = 0; i < g_sintN; i++) {
        double v = g_sint[i] * 2.4 * 32767;     /* en el coche, los efectos algo más fuertes */
        g_efPcm[ef][i] = (short)(v > 32767 ? 32767 : v < -32767 ? -32767 : v);
    }
    g_efN[ef] = g_sintN;
}

static int audioActivo(void)
{
    int i;
    if (g_cvoz.pcm && g_cvoz.pos < g_cvoz.n) return 1;
    for (i = 0; i < 6; i++) if (g_cef[i].pcm && g_cef[i].pos < g_cef[i].n) return 1;
    return 0;
}
static void mezclaAudio(short *o, int n)
{
    int i, k, vv = 236 * g_volumen / 100, ve = 256 * g_volumen / 100, acabaVoz = 0;
    for (i = 0; i < n; i++) {
        int s = 0;
        CANAL *c = &g_cvoz;
        if (c->pcm && c->pos < c->n) {
            if (c->pos >= 0) s += c->pcm[c->pos] * vv >> 8;
            if (++c->pos >= c->n) acabaVoz = 1;
        }
        for (k = 0; k < 6; k++) {
            c = &g_cef[k];
            if (c->pcm && c->pos < c->n) { if (c->pos >= 0) s += c->pcm[c->pos] * ve >> 8; c->pos++; }
        }
        o[i] = (short)(s > 32767 ? 32767 : s < -32767 ? -32767 : s);
    }
    if (audioActivo()) g_silencio = 0; else g_silencio += n;
    if (acabaVoz) {
        if (g_cvoz.propio) free(g_cvoz.pcm);
        g_cvoz.pcm = NULL; g_cvoz.n = g_cvoz.pos = 0;
        PostMessageW(g_hwnd, WM_APP + 2, 0, 0);     /* aviso: la voz ha terminado */
    }
}
static void audioCierra(void)
{
    int i;
    if (!g_wo) return;
    waveOutReset(g_wo);
    for (i = 0; i < NBUF; i++) waveOutUnprepareHeader(g_wo, &g_wh[i], sizeof(WAVEHDR));
    waveOutClose(g_wo);
    g_wo = NULL;
}
/* llena un trozo de salida: mezcla a 22050 Hz y lo pasa a la frecuencia y canales abiertos */
static void audioEscribe(int i)
{
    int f, paso = (int)((double)FREC * 65536 / g_outFrec);
    short *o = g_wbuf[i];
    for (f = 0; f < g_outFrames; f++) {
        int v;
        while (g_fase >= 65536) { g_mAnt = g_mAct; mezclaAudio(&g_mAct, 1); g_fase -= 65536; }
        v = g_mAnt + (int)(((long)(g_mAct - g_mAnt) * (long)g_fase) >> 16);
        o[f * g_outCan] = (short)v;
        if (g_outCan == 2) o[f * 2 + 1] = (short)v;
        g_fase += paso;
    }
    g_wlibre[i] = 0;
    if (waveOutWrite(g_wo, &g_wh[i], sizeof(WAVEHDR)) != MMSYSERR_NOERROR) g_wlibre[i] = 1;
}
static void logAudio(const char *a, int n)
{
    if (strlen(g_audioLog) > sizeof(g_audioLog) - 200) return;
    cat(g_audioLog, a);
    if (n != -99999) catInt(g_audioLog, n);
}
static int abreFormato(UINT disp, int frec, int can)
{
    WAVEFORMATEX f;
    MMRESULT r;
    memset(&f, 0, sizeof(f));
    f.wFormatTag = WAVE_FORMAT_PCM; f.nChannels = (WORD)can; f.nSamplesPerSec = frec;
    f.wBitsPerSample = 16; f.nBlockAlign = (WORD)(2 * can); f.nAvgBytesPerSec = frec * 2 * can;
#ifdef UNDER_CE
    r = waveOutOpen(&g_wo, disp, &f, (DWORD)g_hwnd, 0, CALLBACK_WINDOW);
#else
    r = waveOutOpen(&g_wo, disp, &f, (DWORD_PTR)g_hwnd, 0, CALLBACK_WINDOW);
#endif
    if (!g_audioLogHecho) {
        if (disp == WAVE_MAPPER) logAudio("  abrir (mapper) ", -99999);
        else { logAudio("  abrir (salida ", (int)disp); logAudio(") ", -99999); }
        logAudio("", frec); logAudio(" Hz, canales ", can); logAudio(" -> resultado ", (int)r);
        logAudio(r == MMSYSERR_NOERROR ? " (bien)\r\n" : " (error)\r\n", -99999);
    }
    if (r != MMSYSERR_NOERROR) { g_wo = NULL; return 0; }
    g_outFrec = frec; g_outCan = can;
    g_outFrames = BUFM * frec / FREC;
    return 1;
}
static int abreEn(UINT disp)
{
    static const int fmt[6][2] = { { 44100, 2 }, { 48000, 2 }, { 22050, 1 }, { 22050, 2 }, { 44100, 1 }, { 16000, 1 } };
    int k;
    if (g_iniFrec > 0 && abreFormato(disp, g_iniFrec, g_iniCan == 1 ? 1 : 2)) return 1;
    for (k = 0; k < 6; k++) if (abreFormato(disp, fmt[k][0], fmt[k][1])) return 1;
    return 0;
}
static void audioArranca(void)
{
    int i;
    if (g_audioMal) {
        if (ahora() - g_audioMalT < 15000) return;      /* vuelve a intentarlo de vez en cuando */
        g_audioMal = 0;
    }
    if (!g_wo) {
        int k, ok = 0;
        UINT nd = waveOutGetNumDevs();
        if (!g_audioLogHecho) {
            g_audioLog[0] = 0;
            logAudio("Guiñote CE - prueba del audio\r\nDispositivos de salida: ", (int)nd);
            logAudio("\r\n", -99999);
            for (k = 0; k < (int)nd && k < 4; k++) {
                WAVEOUTCAPS c;
                memset(&c, 0, sizeof(c));
                if (waveOutGetDevCaps(k, &c, sizeof(c)) == MMSYSERR_NOERROR) {
                    char nombre[100]; int j;
                    for (j = 0; j < 31 && c.szPname[j]; j++) nombre[j] = c.szPname[j] < 128 ? (char)c.szPname[j] : '?';
                    nombre[j] = 0;
                    logAudio("  ", k); logAudio(": ", -99999); logAudio(nombre, -99999);
                    logAudio(" formatos=", (int)c.dwFormats); logAudio(" soporte=", (int)c.dwSupport);
                }
                {   /* volumen general de cada salida: lo anota y lo pone al máximo */
                    DWORD v = 0;
                    if (waveOutGetVolume((HWAVEOUT)(UINT_PTR)k, &v) == MMSYSERR_NOERROR) logAudio(" volumen=", (int)(v & 0xFFFF));
                    waveOutSetVolume((HWAVEOUT)(UINT_PTR)k, 0xFFFFFFFF);
                }
                logAudio("\r\n", -99999);
            }
            logAudio("audio_salida=", g_iniSalida); logAudio(g_iniSalida < 0 ? " (la que elija la radio)\r\n" : "\r\n", -99999);
        }
        if (g_iniSalida >= 0 && g_iniSalida < (int)nd) ok = abreEn((UINT)g_iniSalida);
        if (!ok) ok = abreEn(WAVE_MAPPER) || abreEn(0);
        if (!ok) {
            g_audioMal = 1; g_audioMalT = ahora();
            if (!g_audioLogHecho) {
                logAudio("No se pudo abrir el audio con ningún formato.\r\n", -99999);
                escribeArchivo("Guinote-audio.txt", g_audioLog, (int)strlen(g_audioLog));
                g_audioLogHecho = 1;
                toast(TX(SIN_SONIDO));
            }
            return;
        }
        {   /* volumen de esta salida al máximo (algunas radios lo tienen a cero) */
            DWORD v = 0;
            waveOutGetVolume(g_wo, &v);
            if (!g_audioLogHecho) { logAudio("Volumen de la salida al abrir: ", (int)(v & 0xFFFF)); logAudio(" de 65535\r\n", -99999); }
            waveOutSetVolume(g_wo, 0xFFFFFFFF);
        }
        if (!g_audioLogHecho) {
            logAudio(g_audioSiempre ? "audio_siempre=1 (salida siempre abierta)\r\n" : "audio_siempre=0\r\n", -99999);
            escribeArchivo("Guinote-audio.txt", g_audioLog, (int)strlen(g_audioLog));
            g_audioLogHecho = 1;
        }
        for (i = 0; i < NBUF; i++) {
            memset(&g_wh[i], 0, sizeof(WAVEHDR));
            g_wh[i].lpData = (LPSTR)g_wbuf[i];
            g_wh[i].dwBufferLength = g_outFrames * g_outCan * 2;
            waveOutPrepareHeader(g_wo, &g_wh[i], sizeof(WAVEHDR));
            g_wlibre[i] = 1;
        }
    }
    g_silencio = 0;
    for (i = 0; i < NBUF; i++) if (g_wlibre[i]) audioEscribe(i);
}
/* MM_WOM_DONE: un trozo ya ha sonado */
static void audioHecho(WAVEHDR *h)
{
    int i, pendientes = 0;
    if (!(h->dwFlags & WHDR_DONE)) return;   /* aviso viejo de una salida ya cerrada */
    for (i = 0; i < NBUF; i++) if (h == &g_wh[i]) g_wlibre[i] = 1;
    if (!g_wo) return;
    if (g_audioSiempre || audioActivo() || g_silencio < FREC) {
        for (i = 0; i < NBUF; i++) if (h == &g_wh[i]) audioEscribe(i);
    }
    for (i = 0; i < NBUF; i++) if (!g_wlibre[i]) pendientes++;
    if (!pendientes) audioCierra();
}

static void efecto(int ef, double retraso)
{
    int i, k = -1;
    if (g_mudo || ef < 0 || ef >= NEFECTOS) return;
    if (ef == EF_FORTY) g_hushHasta = ahora() + 700;
    if (!g_efPcm[ef]) sintetiza(ef);
    if (!g_efPcm[ef]) return;
    for (i = 0; i < 6; i++) if (!g_cef[i].pcm || g_cef[i].pos >= g_cef[i].n) { k = i; break; }
    if (k < 0) k = 0;
    g_cef[k].pcm = g_efPcm[ef]; g_cef[k].n = g_efN[ef]; g_cef[k].pos = -(int)(retraso * FREC); g_cef[k].propio = 0;
    audioArranca();
}
/* audio_prueba=1: suena por cada salida de la radio, una tras otra.
   La salida N da N+1 pitidos; la que se oiga se pone en audio_salida. */
static int g_salidaIni = -1;
static void pruebaSalida(int k)
{
    int n = (int)waveOutGetNumDevs(), i;
    char t[160]; WAVEOUTCAPS c;
    if (k == 0) g_salidaIni = g_iniSalida;
    audioCierra();
    g_audioMal = 0;
    if (k >= n || k > 7) {
        g_iniSalida = g_salidaIni;
        toast("Prueba terminada. Pon en Guinote.ini audio_salida= el número de la salida que se oyó, y audio_prueba=0");
        return;
    }
    g_iniSalida = k;
    memset(&c, 0, sizeof(c));
    t[0] = 0; cat(t, "Prueba de sonido: salida "); catInt(t, k);
    if (waveOutGetDevCaps(k, &c, sizeof(c)) == MMSYSERR_NOERROR) {
        char nombre[40]; int j;
        for (j = 0; j < 31 && c.szPname[j]; j++) nombre[j] = c.szPname[j] < 128 ? (char)c.szPname[j] : '?';
        nombre[j] = 0;
        cat(t, " ("); cat(t, nombre); cat(t, ")");
    }
    cat(t, ", "); catInt(t, k + 1); cat(t, k ? " pitidos" : " pitido");
    toast(t);
    for (i = 0; i <= k; i++) efecto(EF_COINS, 0.3 + 0.7 * i);
    later(pruebaSalida, k + 1, 6000);
}

/* --- ficheros WAV de las voces: PCM de 16 bits o IMA ADPCM --- */
static const int IMA_PASO[89] = { 7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
    50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408,
    449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499,
    2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635,
    13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767 };
static const int IMA_IND[16] = { -1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8 };
static int le16(const unsigned char *p) { return p[0] | (p[1] << 8); }
static long le32(const unsigned char *p) { return (long)(p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned long)p[3] << 24)); }

static int leeArchivoBin(const char *nombre, unsigned char **buf);
static short *cargaWav(const char *nombre, int *n)
{
    unsigned char *b = NULL, *fmt = NULL, *dat = NULL;
    long tam = leeArchivoBin(nombre, &b), pos = 12, ndat = 0;
    int tag, canales, frec, alin, bits, i;
    short *pcm = NULL;
    *n = 0;
    if (tam < 44 || memcmp(b, "RIFF", 4) || memcmp(b + 8, "WAVE", 4)) { free(b); return NULL; }
    while (pos + 8 <= tam) {
        long l = le32(b + pos + 4);
        if (!memcmp(b + pos, "fmt ", 4)) fmt = b + pos + 8;
        if (!memcmp(b + pos, "data", 4)) { dat = b + pos + 8; ndat = l < tam - pos - 8 ? l : tam - pos - 8; break; }
        pos += 8 + l + (l & 1);
    }
    if (!fmt || !dat) { free(b); return NULL; }
    tag = le16(fmt); canales = le16(fmt + 2); frec = (int)le32(fmt + 4); alin = le16(fmt + 12); bits = le16(fmt + 14);
    if (canales != 1 || frec < 8000) { free(b); return NULL; }
    if (tag == 1 && bits == 16) {
        int m = (int)(ndat / 2);
        pcm = (short *)malloc(sizeof(short) * (m + 1));
        if (pcm) { for (i = 0; i < m; i++) pcm[i] = (short)le16(dat + 2 * i); *n = m; }
    } else if (tag == 0x11 && bits == 4 && alin > 4) {
        int porBloque = (alin - 4) * 2 + 1, bloques = (int)(ndat / alin), m = bloques * porBloque, o = 0, bl;
        pcm = (short *)malloc(sizeof(short) * (m + 1));
        for (bl = 0; pcm && bl < bloques; bl++) {
            const unsigned char *p = dat + (long)bl * alin;
            int pred = (short)le16(p), ind = p[2], j;
            if (ind > 88) ind = 88;
            pcm[o++] = (short)pred;
            for (j = 4; j < alin; j++) {
                int h;
                for (h = 0; h < 2; h++) {
                    int nib = h ? p[j] >> 4 : p[j] & 15, paso = IMA_PASO[ind], dif = paso >> 3;
                    if (nib & 4) dif += paso;
                    if (nib & 2) dif += paso >> 1;
                    if (nib & 1) dif += paso >> 2;
                    pred += (nib & 8) ? -dif : dif;
                    if (pred > 32767) pred = 32767;
                    if (pred < -32768) pred = -32768;
                    ind += IMA_IND[nib];
                    if (ind < 0) ind = 0;
                    if (ind > 88) ind = 88;
                    pcm[o++] = (short)pred;
                }
            }
        }
        *n = o;
    }
    free(b);
    if (pcm && frec != FREC && *n > 1) {            /* a 22050 Hz */
        int m = (int)((double)*n * FREC / frec), j;
        short *r = (short *)malloc(sizeof(short) * (m + 1));
        if (r) {
            for (j = 0; j < m; j++) {
                double x = (double)j * frec / FREC;
                int a = (int)x;
                double t = x - a;
                r[j] = (short)(a + 1 < *n ? pcm[a] * (1 - t) + pcm[a + 1] * t : pcm[*n - 1]);
            }
            free(pcm); pcm = r; *n = m;
        }
    }
    return pcm;
}
/* voces\<rival>-<evento>-<n>.wav; las veinte llevan el palo (julian-twenty-oros-0.wav) y tu voz es "tu" */
static int vozReproduce(int rival, int ev, int idx, int palo)
{
    char nombre[80];
    int n;
    short *pcm;
    strcpy(nombre, "voces\\"); cat(nombre, rival == TU ? "tu" : RIVAL_ID[rival]); cat(nombre, "-"); cat(nombre, EV_NOMBRE[ev]);
    if (ev == EV_TWENTY && palo >= 0) { cat(nombre, "-"); cat(nombre, PALO_ID[palo]); }
    cat(nombre, "-"); catInt(nombre, idx); cat(nombre, ".wav");
    pcm = cargaWav(nombre, &n);
    if (!pcm || n < 10) { free(pcm); return 0; }
    g_cvoz.pcm = pcm; g_cvoz.n = n; g_cvoz.pos = 0; g_cvoz.propio = 1;
    audioArranca();
    if (!g_wo) vozCorta();
    return g_wo != NULL;
}
static void vozCorta(void)
{
    if (g_cvoz.pcm && g_cvoz.propio) free(g_cvoz.pcm);
    g_cvoz.pcm = NULL; g_cvoz.n = g_cvoz.pos = 0;
}
#endif

/* ======================= ficheros (junto al .exe) ======================= */

#ifdef PREVIEW
static char g_carpeta[400] = "";
static FILE *abre(const char *nombre, const char *modo)
{
    char r[600]; strcpy(r, g_carpeta); strcat(r, nombre);
    return fopen(r, modo);
}
static int leeArchivo(const char *nombre, char *buf, int max)
{ FILE *f = abre(nombre, "rb"); int n; if (!f) return -1; n = (int)fread(buf, 1, max, f); fclose(f); return n; }
static int escribeArchivo(const char *nombre, const char *buf, int n)
{ FILE *f; if (!g_carpeta[0]) return 0; f = abre(nombre, "wb"); if (!f) return 0; fwrite(buf, 1, n, f); fclose(f); return 1; }
static int fechaHoy(void) { return 20261217; }
#else
static void ruta(const char *nombre, WCHAR *r)
{
    WCHAR *barra;
    GetModuleFileNameW(NULL, r, MAX_PATH);
    barra = wcsrchr(r, L'\\');
    if (barra) barra[1] = 0; else r[0] = 0;
    u8a16(nombre, (int)strlen(nombre), r + wcslen(r), 120);
}
static int leeArchivoBin(const char *nombre, unsigned char **buf)
{
    WCHAR r[MAX_PATH + 130];
    HANDLE f;
    DWORD tam, n = 0;
    *buf = NULL;
    ruta(nombre, r);
    f = CreateFileW(r, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return -1;
    tam = GetFileSize(f, NULL);
    if (tam == 0xFFFFFFFF || tam > 32 * 1024 * 1024) { CloseHandle(f); return -1; }
    *buf = (unsigned char *)malloc(tam + 1);
    if (*buf && !ReadFile(f, *buf, tam, &n, NULL)) n = 0;
    CloseHandle(f);
    return (int)n;
}
static int leeArchivo(const char *nombre, char *buf, int max)
{
    unsigned char *b;
    int n = leeArchivoBin(nombre, &b);
    if (n > max) n = max;
    if (n > 0) memcpy(buf, b, n);
    free(b);
    return n;
}
static int escribeArchivo(const char *nombre, const char *buf, int n)
{
    WCHAR r[MAX_PATH + 130];
    HANDLE f;
    DWORD hecho = 0;
    ruta(nombre, r);
    f = CreateFileW(r, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    WriteFile(f, buf, n, &hecho, NULL);
    CloseHandle(f);
    return (int)hecho == n;
}
static int fechaHoy(void)
{
    SYSTEMTIME st;
    GetLocalTime(&st);
    return st.wYear * 10000 + st.wMonth * 100 + st.wDay;
}
#endif

/* ======================= pantalla ======================= */

enum { B_VOZ = 1, B_SONIDO, B_RANKING, B_REGLAS, B_AJUSTES, B_NUEVA, B_SALIR, B_CARTA = 20, B_OPC = 30,
       B_OK = 50, B_SI, B_NO, B_BORRAR, B_NOMBRE, B_PITIDO, B_OCULTAR, B_TEC_IDIOMA, B_TEC_SIM, B_ESPACIO, B_LISTO_TEC,
       B_MODO1 = 60, B_MODO2, B_RK1, B_RK2,
       B_IDIOMA0 = 70, B_IDI = 90, B_TECLA = 110 };
typedef struct { int x, y, w, h, id; } BOTON;
static BOTON g_bot[120];
static int g_nbot = 0, g_botPulsado = 0;
static void boton(int x, int y, int w, int h, int id)
{ if (g_nbot < 120) { g_bot[g_nbot].x = x; g_bot[g_nbot].y = y; g_bot[g_nbot].w = w; g_bot[g_nbot].h = h; g_bot[g_nbot].id = id; g_nbot++; } }
static int botonEn(int x, int y)
{
    int i;
    for (i = g_nbot - 1; i >= 0; i--)
        if (x >= g_bot[i].x && x < g_bot[i].x + g_bot[i].w && y >= g_bot[i].y && y < g_bot[i].y + g_bot[i].h) return g_bot[i].id;
    return 0;
}

/* opciones tras ganar una baza: 0 cambiar el siete, 1 cantar (palo), 2 seguir */
static int opciones(int *tipo, int *palo)
{
    int n = 0, i;
    if (!E.pendingCante) return 0;
    if (E.pendingSwap) { tipo[n] = 0; palo[n] = -1; n++; }
    for (i = 0; i < E.npending; i++) { tipo[n] = 1; palo[n] = E.pendingPossible[i]; n++; }
    tipo[n] = 2; palo[n] = -1; n++;
    return n;
}

static unsigned short *g_fondo = NULL;
static int g_fondoW = 0, g_fondoH = 0;
static void pintaFondo(void)
{
    int y;
    if (!g_px) return;
    if (g_fondo && g_fondoW == g_W && g_fondoH == g_H) {
        pix_ini();
        for (y = 0; y < g_H; y++) memcpy(g_px + y * g_paso, g_fondo + y * g_W, g_W * 2);
        pix_fin();
        return;
    }
    for (y = 0; y < g_H; y += 4) {
        int t = y * 255 / g_H;
        d_rect(0, y, g_W, 4, mezcla(C_FONDO1, C_FONDO2, t > 255 ? 255 : t));
    }
    {   /* luz central sobre el tapete */
        int i;
        for (i = 0; i < 6; i++)
            d_ellipse(S(CX - 260 + i * 30), S(70 + i * 12), S(520 - i * 60), S(330 - i * 24), mezcla(C_FONDO2, C_FONDO1, 70 + i * 22));
    }
    free(g_fondo);
    g_fondo = (unsigned short *)malloc(sizeof(unsigned short) * g_W * g_H);
    if (!g_fondo) return;
    pix_ini();
    for (y = 0; y < g_H; y++) memcpy(g_fondo + y * g_W, g_px + y * g_paso, g_W * 2);
    pix_fin();
    g_fondoW = g_W; g_fondoH = g_H;
}

/* ---- iconos dibujados por código ---- */
static void ico_altavoz(int cx, int cy, int s, int mudo, COLORREF c)
{
    int px[6] = { cx - s, cx - s / 2, cx + s / 6, cx + s / 6, cx - s / 2, cx - s };
    int py[6] = { cy - s / 3, cy - s / 3, cy - s, cy + s, cy + s / 3, cy + s / 3 };
    d_poly(px, py, 6, c);
    if (mudo) { d_line(cx + s / 2, cy - s / 2, cx + s + s / 3, cy + s / 2, S(2), C_ROJO); d_line(cx + s / 2, cy + s / 2, cx + s + s / 3, cy - s / 2, S(2), C_ROJO); }
    else { d_arco(cx + s / 4, cy, s / 2, s / 2, -0.9, 0.9, S(2), c); d_arco(cx + s / 4, cy, s, s, -0.9, 0.9, S(2), c); }
}
static void ico_bocadillo(int cx, int cy, int s, int off, COLORREF c, COLORREF fondo)
{
    int px[3] = { cx - s / 2, cx - s / 2, cx }, py[3] = { cy + s / 2, cy + s + s / 4, cy + s / 2 };
    d_rrect(cx - s, cy - s * 3 / 4, 2 * s, s * 3 / 2, s / 3, c);
    d_poly(px, py, 3, c);
    if (!off) { int i; for (i = -1; i <= 1; i++) d_ellipse(cx + i * s * 2 / 3 - S(2), cy - S(2), S(5), S(5), fondo); }
    else d_line(cx - s - S(2), cy - s, cx + s + S(2), cy + s, S(3), C_ROJO);
}
static void ico_trofeo(int cx, int cy, int s, COLORREF c)
{
    int px[4] = { cx - s, cx + s, cx + s * 2 / 3, cx - s * 2 / 3 }, py[4] = { cy - s, cy - s, cy + s / 6, cy + s / 6 };
    d_poly(px, py, 4, c);
    d_ring(cx - s, cy - s / 2, s / 2, S(2), c); d_ring(cx + s, cy - s / 2, s / 2, S(2), c);
    d_rect(cx - s / 6, cy + s / 6, s / 3 + 1, s / 2, c);
    d_rrect(cx - s / 2, cy + s * 2 / 3, s + 1, s / 3 + 1, S(2), c);
}
static void ico_nueva(int cx, int cy, int r, COLORREF c)
{
    int px[3], py[3];
    d_arco(cx, cy, r, r, -2.6, 2.0, S(3), c);
    px[0] = cx + (int)(cos(2.0) * r) - S(5); py[0] = cy + (int)(sin(2.0) * r) - S(1);
    px[1] = cx + (int)(cos(2.0) * r) + S(5); py[1] = cy + (int)(sin(2.0) * r) - S(5);
    px[2] = cx + (int)(cos(2.0) * r) + S(2); py[2] = cy + (int)(sin(2.0) * r) + S(5);
    d_poly(px, py, 3, c);
}
static void ico_x(int cx, int cy, int s, int t, COLORREF c) { d_line(cx - s, cy - s, cx + s, cy + s, t, c); d_line(cx - s, cy + s, cx + s, cy - s, t, c); }
static void ico_pluma(int cx, int cy, int s, COLORREF c)
{
    int px[4] = { cx + s, cx + s / 3, cx - s, cx - s / 4 }, py[4] = { cy - s, cy + s / 4, cy + s, cy - s / 4 };
    d_poly(px, py, 4, c);
    d_line(cx - s, cy + s, cx + s * 2 / 3, cy - s * 2 / 3, S(2), C_FONDO2);
}
static void ico_vueltas(int cx, int cy, int r, COLORREF c)
{
    int px[3], py[3];
    d_arco(cx, cy, r, r, PI + 0.4, 2 * PI - 0.2, S(4), c); d_arco(cx, cy, r, r, 0.4, PI - 0.2, S(4), c);
    px[0] = cx + r - S(7); px[1] = cx + r + S(7); px[2] = cx + r; py[0] = py[1] = cy - S(2); py[2] = cy + S(8);
    d_poly(px, py, 3, c);
    px[0] = cx - r - S(7); px[1] = cx - r + S(7); px[2] = cx - r; py[0] = py[1] = cy + S(2); py[2] = cy - S(8);
    d_poly(px, py, 3, c);
}
static void ico_nota(int x, int y, int s, COLORREF c)
{
    d_ellipse(x - s / 2, y - s / 3, s, s * 2 / 3 + 1, c);
    d_line(x + s / 2 - S(1), y, x + s / 2 - S(1), y - s * 2, S(2), c);
    d_line(x + s / 2 - S(1), y - s * 2, x + s + S(2), y - s * 3 / 2, S(2), c);
}
static void ico_estrella(int cx, int cy, int r, int puntas, COLORREF c)
{
    int px[24], py[24], i;
    for (i = 0; i < puntas * 2 && i < 24; i++) {
        double a = -PI / 2 + i * PI / puntas, rr = (i & 1) ? r * 0.45 : r;
        px[i] = cx + (int)(cos(a) * rr); py[i] = cy + (int)(sin(a) * rr);
    }
    d_poly(px, py, puntas * 2, c);
}
/* cara para el emoticono del rival */
static void cara(int cx, int cy, int r, int boca /*0 sonrisa 1 risa 2 o 3 recta 4 triste*/, int ojos /*0 normal 1 cerrados 2 grandes*/,
                 int cejas /*0 no 1 enfado 2 una alzada*/, COLORREF piel)
{
    int e = r / 3, ox = cx - r / 3, ox2 = cx + r / 3, oy = cy - r / 5;
    COLORREF tinta = RGB(60, 40, 20);
    d_ellipse(cx - r, cy - r, 2 * r, 2 * r, piel);
    if (ojos == 1) { d_arco(ox, oy + S(2), e / 2 + 1, e / 2 + 1, PI + 0.3, 2 * PI - 0.3, S(2), tinta); d_arco(ox2, oy + S(2), e / 2 + 1, e / 2 + 1, PI + 0.3, 2 * PI - 0.3, S(2), tinta); }
    else { int t = ojos == 2 ? e / 2 + S(2) : e / 2; d_ellipse(ox - t / 2, oy - t, t, t * 2, tinta); d_ellipse(ox2 - t / 2, oy - t, t, t * 2, tinta); }
    if (cejas == 1) { d_line(ox - e, oy - e - S(2), ox + e / 2, oy - e / 2 - S(1), S(2), tinta); d_line(ox2 + e, oy - e - S(2), ox2 - e / 2, oy - e / 2 - S(1), S(2), tinta); }
    if (cejas == 2) d_line(ox2 - e / 2, oy - e - S(3), ox2 + e, oy - e - S(5), S(2), tinta);
    switch (boca) {
    case 0: d_arco(cx, cy + r / 8, r / 2, r / 3, 0.3, PI - 0.3, S(2), tinta); break;
    case 1: { int px[3] = { cx - r / 2, cx + r / 2, cx }, py[3] = { cy + r / 5, cy + r / 5, cy + r * 3 / 5 };
              d_poly(px, py, 3, tinta); break; }
    case 2: d_ellipse(cx - r / 6, cy + r / 4, r / 3, r / 3 + S(2), tinta); break;
    case 3: d_line(cx - r / 3, cy + r / 2 - S(2), cx + r / 3, cy + r / 2 - S(2), S(2), tinta); break;
    case 4: d_arco(cx, cy + r * 3 / 4, r / 2, r / 3, PI + 0.4, 2 * PI - 0.4, S(2), tinta); break;
    }
}
static void emoticono(int g, int cx, int cy, int r)
{
    COLORREF piel = RGB(250, 205, 80);
    d_ellipse(cx - r - S(3), cy - r - S(3), 2 * r + S(6), 2 * r + S(6), C_FONDO2);
    switch (g) {
    case G_HELLO: case G_WIN: cara(cx, cy, r, 0, g == G_WIN, 0, piel); break;
    case G_CHEER: cara(cx, cy, r, 1, 1, 0, piel); break;
    case G_CUT: ico_estrella(cx, cy, r + S(2), 8, RGB(255, 150, 40)); ico_estrella(cx, cy, r / 2, 8, RGB(255, 230, 90)); break;
    case G_CHAMP: d_ellipse(cx - r, cy - r, 2 * r, 2 * r, C_PANEL); ico_trofeo(cx, cy - S(2), r * 2 / 3, C_ORO); break;
    case G_SLY: cara(cx, cy, r, 0, 1, 2, piel); break;
    case G_TWENTY: case G_FORTY:
        d_ellipse(cx - r, cy - r, 2 * r, 2 * r, C_PANEL);
        ico_nota(cx - r / 3, cy + r / 3, r / 2, C_ORO);
        if (g == G_FORTY) { ico_nota(cx + r / 3, cy + r / 4, r / 2, C_ORO); ico_estrella(cx + r * 2 / 3, cy - r * 2 / 3, r / 3, 4, C_CREMA); }
        break;
    case G_OUCH: cara(cx, cy, r, 2, 2, 0, RGB(200, 220, 250)); break;
    case G_ANGRY: cara(cx, cy, r, 3, 0, 1, RGB(240, 110, 80)); break;
    case G_LOSE: cara(cx, cy, r, 4, 0, 0, piel); d_ellipse(cx + r * 2 / 3, cy - r, r / 3, r / 2, RGB(120, 190, 250)); break;
    case G_MEH: cara(cx, cy, r, 3, 1, 0, piel); break;
    case G_SKEPTIC: case G_THINK:
        cara(cx, cy, r, 3, 0, 2, piel);
        if (g == G_THINK) d_text(cx + r / 2, cy - r - S(10), S(20), S(20), "?", S(18), 1, C_CREMA, 1);
        break;
    case G_HURRY:
        d_ellipse(cx - r, cy - r, 2 * r, 2 * r, C_CREMA); d_ring(cx, cy, r - S(2), S(2), C_ROJO);
        d_line(cx, cy, cx, cy - r * 2 / 3, S(2), C_TINTA); d_line(cx, cy, cx + r / 2, cy, S(2), C_TINTA);
        break;
    case G_COOL: cara(cx, cy, r, 0, 0, 0, piel);
        d_rrect(cx - r * 3 / 4, cy - r / 2, r * 3 / 4, r / 2, S(3), C_NEGRO); d_rrect(cx + S(1), cy - r / 2, r * 3 / 4, r / 2, S(3), C_NEGRO);
        break;
    }
}

static int hablando(void) { return g_hablaVoz || (long)(g_hablaHasta - ahora()) > 0; }

/* carta en la mano, en la mesa, volando... */
/* el salto o el temblor del que habla */
static void gestoOffset(int *ox, int *oy)
{
    long dt = (long)(ahora() - g_gestoT);
    double f;
    *ox = *oy = 0;
    if (dt < 0 || dt >= 800) return;
    f = 1 - dt / 800.0;
    switch (g_gesto) {
    case G_CHEER: case G_CHAMP: case G_TWENTY: case G_FORTY: case G_HELLO: case G_COOL: case G_WIN:
        *oy = -(int)(fabs(sin(dt / 800.0 * PI * (g_gesto == G_WIN || g_gesto == G_HELLO ? 1 : 3))) * S(g_gestoGrande ? 10 : 6)); break;
    case G_OUCH: case G_ANGRY: case G_CUT: case G_HURRY:
        *ox = (int)(sin(dt / 25.0) * S(g_gestoGrande ? 6 : 4) * f); break;
    case G_LOSE: case G_MEH: *oy = (int)(sin(dt / 800.0 * PI) * S(5)); break;
    }
}
/* carta pequeña (la mesa del 2 contra 2) */
static void pintaCartaP(int c, int x, int y, int oscuro)
{
    if (g_imgP[c].p) { d_img(&g_imgP[c], x, y, oscuro); return; }
    d_marco(x, y, CWP, CHP, S(5), S(2), PALO_COLOR[PALO(c)], C_PAPEL);
    d_text(x, y + S(6), CWP, S(22), RANGO_NOMBRE[IDX(c)], S(11), 1, PALO_COLOR[PALO(c)], 1);
    d_text(x, y + S(30), CWP, S(22), PALO_NOMBRE[PALO(c)], S(10), 0, PALO_COLOR[PALO(c)], 1);
}
static void pintaCarta(int c, int x, int y, int oscuro)
{
    if (g_img[c].p) { d_img(&g_img[c], x, y, oscuro); return; }
    /* sin graficos.bin: carta sencilla */
    d_marco(x, y, CW, CH, S(6), S(2), PALO_COLOR[PALO(c)], C_PAPEL);
    d_text(x, y + S(8), CW, S(30), RANGO_NOMBRE[IDX(c)], S(14), 1, PALO_COLOR[PALO(c)], 1);
    d_text(x, y + S(40), CW, S(30), PALO_NOMBRE[PALO(c)], S(13), 0, PALO_COLOR[PALO(c)], 1);
}
static void pintaDorso(const IMG *m, int x, int y, int w, int h)
{
    if (m->p) d_img(m, x, y, 256);
    else d_marco(x, y, w, h, S(4), S(2), C_ORO2, C_DORSO);
}
static int volando(int c)
{
    int i;
    for (i = 0; i < 8; i++) if (g_vuelo[i].activo && !g_vuelo[i].recoger && g_vuelo[i].carta == c && (long)(ahora() - g_vuelo[i].t0) < g_vuelo[i].dur) return 1;
    return 0;
}

static void boton_pinta(int x, int y, int w, int h, int id, const char *t, int principal)
{
    COLORREF f = principal ? C_ORO : C_PANEL, tx = principal ? C_TINTA : C_CREMA;
    if (g_botPulsado == id) f = principal ? C_ORO2 : C_PULSADO;
    d_rrect(x, y, w, h, S(10), principal ? C_ORO2 : C_BORDE);
    d_rrect(x + S(1), y + S(1), w - S(2), h - S(2), S(9), f);
    d_text(x + S(6), y, w - S(12), h, t, S(15), 1, tx, 1);
    boton(x, y, w, h, id);
}


/* ======================= ajustes: idioma, nombre, teclado y pitido ======================= */
/* El teclado en pantalla es el de ArchivosCE / Podcast CE (13 distribuciones).
   En las filas: \x01 mayúsculas, \x02 tilde (circunflejo en francés, tonos en griego), \x03 háček (checo) */
typedef unsigned short W16;
enum { T_ES, T_EN, T_FR, T_DE, T_CS, T_SL, T_DA, T_TR, T_IT, T_PL, T_SV, T_EL, T_RU, NTECLADOS };
static const W16 *TEC_SIM[3] = { u"!\"#$%&/()=?", u":;\\'@*+<>[]", u"-_.,\u00BF\u00A1{}|~\u20AC" };
static const W16 *TEC_IDIOMAS[NTECLADOS][4] = {
    { u"1234567890\x08", u"qwertyuiop-", u"asdfghjkl\u00F1_", u"\x01zxcvbnm,.\x02" },
    { u"1234567890\x08", u"qwertyuiop-", u"asdfghjkl'_", u"\x01zxcvbnm,.;" },
    { u"1234567890\x08", u"azertyuiop\u00E9", u"qsdfghjklm\u00E8", u"\x01wxcvbn\u00E0\u00E7\u00F9\x02" },
    { u"1234567890\x08", u"qwertzuiop\u00FC", u"asdfghjkl\u00F6\u00E4", u"\x01yxcvbnm\u00DF,." },
    { u"1234567890\x08", u"qwertzuiop\u00FA", u"asdfghjkl\u016F\x03", u"\x01yxcvbnm,.\x02" },
    { u"1234567890\x08", u"qwertzuiop\u0161", u"asdfghjkl\u010D\u017E", u"\x01yxcvbnm,.-" },
    { u"1234567890\x08", u"qwertyuiop\u00E5", u"asdfghjkl\u00E6\u00F8", u"\x01zxcvbnm,.-" },
    { u"1234567890\x08", u"qwertyu\u0131op\u011F", u"asdfghjkl\u015Fi", u"\x01zxcvbnm\u00F6\u00E7\u00FC" },
    { u"1234567890\x08", u"qwertyuiop\u00E8", u"asdfghjkl\u00F2\u00E0", u"\x01zxcvbnm\u00EC\u00F9\x02" },
    { u"1234567890\x08", u"qwertyuiop\u0119", u"asdfghjkl\u0142\u0105", u"\x01zxcvbnm\u017C,\x02" },
    { u"1234567890\x08", u"qwertyuiop\u00E5", u"asdfghjkl\u00F6\u00E4", u"\x01zxcvbnm,.-" },
    { u"1234567890\x08", u";\u03C2\u03B5\u03C1\u03C4\u03C5\u03B8\u03B9\u03BF\u03C0-", u"\u03B1\u03C3\u03B4\u03C6\u03B3\u03B7\u03BE\u03BA\u03BB'_", u"\x01\u03B6\u03C7\u03C8\u03C9\u03B2\u03BD\u03BC,.\x02" },
    { u"1234567890\x08", u"\u0439\u0446\u0443\u043A\u0435\u043D\u0433\u0448\u0449\u0437\u0445", u"\u0444\u044B\u0432\u0430\u043F\u0440\u043E\u043B\u0434\u0436\u044D", u"\x01\u044F\u0447\u0441\u043C\u0438\u0442\u044C\u0431\u044E\u044A" }
};
static const W16 *TEC_TECLA[NTECLADOS] = { u"ES", u"EN", u"FR", u"DE", u"CS", u"SL", u"DA", u"TR", u"IT", u"PL", u"SV", u"\u0395\u039B", u"\u0420\u0423" };
static int g_idioma = -1, g_uiAuto = U_ES, g_tecIni = -1, g_pitido = 1;   /* -1: automático */
static int g_tec = 0, g_mayus = 0, g_acento = 0, g_simbolos = 0, g_eligeTec = 0, g_editando = 0;
static W16 g_ed[24];
static int g_ned = 0;
#define MAX_NOMBRE 18
static void iniPon(const char *clave, const char *valor);   /* guarda un ajuste en Guinote.ini */
static void panel(int x, int y, int w, int h);

static int tecladoDeIdioma(int u) { return u < NTECLADOS ? u : u == U_PT ? T_ES : T_EN; }
static void aplicaIdioma(void)
{
    g_ui = g_idioma >= 0 && g_idioma < NIDIOMAS_UI ? g_idioma : g_uiAuto;
    g_tec = g_tecIni >= 0 && g_tecIni < NTECLADOS ? g_tecIni : tecladoDeIdioma(g_ui);
}
static int idiomaDeCodigo(const char *v)
{
    int k;
    for (k = 0; k < NIDIOMAS_UI; k++) if (!strncmp(v, IDIOMA_UI_COD[k], 2) && (v[2] == 0 || v[2] == ' ' || v[2] == '\r')) return k;
    return -1;
}

/* UTF-16 <-> UTF-8 (solo el plano básico, que es lo que tiene el teclado) */
static void w8(const W16 *s, int n, char *d)
{
    int i;
    for (i = 0; i < n && s[i]; i++) {
        unsigned c = s[i];
        if (c < 0x80) *d++ = (char)c;
        else if (c < 0x800) { *d++ = (char)(0xC0 | (c >> 6)); *d++ = (char)(0x80 | (c & 63)); }
        else { *d++ = (char)(0xE0 | (c >> 12)); *d++ = (char)(0x80 | ((c >> 6) & 63)); *d++ = (char)(0x80 | (c & 63)); }
    }
    *d = 0;
}
static int a16(const char *s, W16 *d, int max)
{
    const unsigned char *p = (const unsigned char *)s;
    int n = 0;
    while (*p && n < max) {
        unsigned c = *p++;
        if (c >= 0xE0 && p[0] && p[1]) { c = ((c & 15) << 12) | ((p[0] & 63) << 6) | (p[1] & 63); p += 2; }
        else if (c >= 0xC0 && p[0]) { c = ((c & 31) << 6) | (p[0] & 63); p++; }
        d[n++] = (W16)c;
    }
    return n;
}

static const W16 *filaTec(int f) { return (g_simbolos && f > 0) ? TEC_SIM[f - 1] : TEC_IDIOMAS[g_tec][f]; }
static int largo16(const W16 *s) { int n = 0; while (s[n]) n++; return n; }

/* mayúscula de una letra latina, griega o cirílica */
static W16 mayusc(W16 c)
{
    if (c >= 'a' && c <= 'z') return (W16)(c - 32);
    if (c >= 0xE0 && c <= 0xFE && c != 0xF7) return (W16)(c - 32);
    if (c == 0x3C2) return 0x3A3;                                   /* sigma final */
    if (c >= 0x3B1 && c <= 0x3C9) return (W16)(c - 0x20);
    switch (c) {                                                    /* griego con tilde */
    case 0x3AC: return 0x386; case 0x3AD: return 0x388; case 0x3AE: return 0x389; case 0x3AF: return 0x38A;
    case 0x3CC: return 0x38C; case 0x3CD: return 0x38E; case 0x3CE: return 0x38F;
    }
    if (c >= 0x430 && c <= 0x44F) return (W16)(c - 0x20);
    if (c >= 0x450 && c <= 0x45F) return (W16)(c - 0x50);
    if (c == 0x131) return 'I';                                     /* i sin punto (turco) */
    if (((c >= 0x100 && c <= 0x137) || (c >= 0x14A && c <= 0x177)) && (c & 1)) return (W16)(c - 1);
    if (((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E)) && !(c & 1)) return (W16)(c - 1);
    return c;
}
static W16 mayuscT(W16 c) { return (g_tec == T_TR && c == 'i') ? 0x130 : mayusc(c); }

/* qué acento pone la tecla muerta k (2 o 3): 1 tilde, 2 tonos, 3 circunflejo, 4 háček */
static int tipoAcento(int k)
{
    if (k == 3) return 4;
    if (g_tec == T_EL) return 2;
    if (g_tec == T_FR) return 3;
    return 1;
}
static W16 simboloAcento(int k)
{
    switch (tipoAcento(k)) { case 2: return 0x384; case 3: return '^'; case 4: return 0x2C7; }
    return 0xB4;
}
static W16 conAcento(W16 c, int tipo)
{
    if (tipo == 3) switch (c) {                                     /* circunflejo */
    case 'a': return 0xE2; case 'e': return 0xEA; case 'i': return 0xEE; case 'o': return 0xF4; case 'u': return 0xFB;
    case 'A': return 0xC2; case 'E': return 0xCA; case 'I': return 0xCE; case 'O': return 0xD4; case 'U': return 0xDB;
    default: return c;
    }
    if (tipo == 4) switch (c) {                                     /* háček */
    case 'c': return 0x10D; case 'd': return 0x10F; case 'e': return 0x11B; case 'n': return 0x148; case 'r': return 0x159;
    case 's': return 0x161; case 't': return 0x165; case 'z': return 0x17E;
    case 'C': return 0x10C; case 'D': return 0x10E; case 'E': return 0x11A; case 'N': return 0x147; case 'R': return 0x158;
    case 'S': return 0x160; case 'T': return 0x164; case 'Z': return 0x17D;
    default: return c;
    }
    if (tipo == 2) switch (c) {                                     /* tonos del griego */
    case 0x3B1: return 0x3AC; case 0x3B5: return 0x3AD; case 0x3B7: return 0x3AE; case 0x3B9: return 0x3AF;
    case 0x3BF: return 0x3CC; case 0x3C5: return 0x3CD; case 0x3C9: return 0x3CE;
    case 0x391: return 0x386; case 0x395: return 0x388; case 0x397: return 0x389; case 0x399: return 0x38A;
    case 0x39F: return 0x38C; case 0x3A5: return 0x38E; case 0x3A9: return 0x38F;
    }
    switch (c) {
    case 'a': return 0xE1; case 'e': return 0xE9; case 'i': return 0xED; case 'o': return 0xF3; case 'u': return 0xFA;
    case 'A': return 0xC1; case 'E': return 0xC9; case 'I': return 0xCD; case 'O': return 0xD3; case 'U': return 0xDA;
    case 'y': return 0xFD; case 'Y': return 0xDD;
    case 'c': return 0x107; case 'C': return 0x106; case 'n': return 0x144; case 'N': return 0x143;   /* polaco */
    case 's': return 0x15B; case 'S': return 0x15A; case 'z': return 0x17A; case 'Z': return 0x179;
    }
    return c;
}

/* tecla de las 4 filas pulsada -> carácter a escribir (0 si era mayúsculas o acento) */
static W16 teclaPulsada(int id)
{
    int f = (id - B_TECLA) / 11, c = (id - B_TECLA) % 11;
    const W16 *fila;
    W16 k;
    if (f < 0 || f > 3) return 0;
    fila = filaTec(f);
    if (c >= largo16(fila)) return 0;
    k = fila[c];
    if (k == 1) { g_mayus = !g_mayus; return 0; }
    if (k == 2 || k == 3) { g_acento = g_acento == k ? 0 : k; return 0; }
    if (k == 8) return k;
    if (g_mayus && mayuscT(k) != k) { k = mayuscT(k); g_mayus = 0; }
    if (g_acento) { k = conAcento(k, tipoAcento(g_acento)); g_acento = 0; }
    return k;
}

static void ico_globo(int cx, int cy, int r, COLORREF c, COLORREF fondo)
{
    int g = r / 5 > 1 ? r / 5 : 1;
    d_ring(cx, cy, r, g, c);
    d_ellipse(cx - r / 3, cy - r, r * 2 / 3, r * 2, fondo);
    d_ring(cx, cy, r, g, c);
    d_line(cx - r / 3, cy - r + 2, cx - r / 3, cy + r - 2, 1, c);
    d_line(cx + r / 3, cy - r + 2, cx + r / 3, cy + r - 2, 1, c);
    d_line(cx - r, cy, cx + r, cy, 1, c);
    d_line(cx, cy - r, cx, cy + r, 1, c);
}
static void ico_engranaje(int cx, int cy, int r, COLORREF c, COLORREF fondo)
{
    int i;
    static const int dx[8] = { 100, 71, 0, -71, -100, -71, 0, 71 }, dy[8] = { 0, 71, 100, 71, 0, -71, -100, -71 };
    for (i = 0; i < 8; i++)
        d_line(cx + dx[i] * r * 55 / 10000, cy + dy[i] * r * 55 / 10000, cx + dx[i] * r / 100, cy + dy[i] * r / 100, r / 3 > 2 ? r / 3 : 2, c);
    d_ellipse(cx - r * 3 / 4, cy - r * 3 / 4, r * 3 / 2, r * 3 / 2, c);
    d_ellipse(cx - r / 3, cy - r / 3, r * 2 / 3, r * 2 / 3, fondo);
}
static void tecla(int x, int y, int w, int h, int id, COLORREF fondo)
{
    d_rrect(x, y, w, h, S(8), g_botPulsado == id ? C_PULSADO : fondo);
    boton(x, y, w, h, id);
}
static void ico_flecha(int cx, int cy, int r, int arriba, COLORREF c)
{
    int px[3], py[3];
    if (arriba) { px[0] = cx; py[0] = cy - r; px[1] = cx + r; py[1] = cy + r / 2; px[2] = cx - r; py[2] = cy + r / 2; }
    else { px[0] = cx - r; py[0] = cy; px[1] = cx + r / 2; py[1] = cy - r * 3 / 4; px[2] = cx + r / 2; py[2] = cy + r * 3 / 4; }
    d_poly(px, py, 3, c);
}

#define C_TECLA RGB(40, 58, 50)
#define C_TECLA2 RGB(30, 44, 38)
static void pintaTeclado(int x0, int y0, int W, int h)
{
    int m = S(4), hk = (h - m) / 5 - m, wk = (W - m) / 11, f, c, y, fs = hk * 50 / 100 < S(26) ? hk * 50 / 100 : S(26);
    char t[8];
    d_rect(x0, y0, W, h, RGB(12, 22, 18));
    if (g_eligeTec) {           /* lista de teclados para elegir */
        int col = 5, filas = (NTECLADOS + col - 1) / col, bw = (W - m) / col, bh = (4 * (hk + m)) / filas, k;
        for (k = 0; k < NTECLADOS; k++) {
            int x = x0 + m + (k % col) * bw, yy = y0 + m + (k / col) * bh, u = k;
            tecla(x, yy, bw - m, bh - m, B_IDI + k, k == g_tec ? C_ORO2 : C_TECLA);
            w8(TEC_TECLA[k], 4, t);
            d_text(x, yy + S(4), bw - m, bh / 2 - S(4), t, S(20), 1, k == g_tec ? C_TINTA : C_ORO, 1);
            d_text(x, yy + bh / 2 - S(4), bw - m, bh / 2 - S(4), IDIOMA_UI_NOMBRE[u], S(15), 0, k == g_tec ? C_TINTA : C_CREMA, 1);
        }
    } else for (f = 0; f < 4; f++) {
        const W16 *fila = filaTec(f);
        y = y0 + m + f * (hk + m);
        for (c = 0; fila[c]; c++) {
            int id = B_TECLA + f * 11 + c, x = x0 + m + c * wk, w = c == 10 ? x0 + W - m - x : wk - m;
            W16 k = fila[c], u[2];
            COLORREF fondo = C_TECLA;
            if (k == 8) fondo = RGB(80, 48, 44);
            if (k == 1) fondo = g_mayus ? C_ORO2 : C_TECLA2;
            if (k == 2 || k == 3) fondo = g_acento == k ? C_ORO2 : C_TECLA2;
            tecla(x, y, w, hk, id, fondo);
            if (k == 8) { ico_flecha(x + w / 2 - S(6), y + hk / 2, S(10), 0, C_CREMA); d_rect(x + w / 2 - S(2), y + hk / 2 - S(3), S(16), S(6), C_CREMA); }
            else if (k == 1) ico_flecha(x + w / 2, y + hk / 2, S(11), 1, g_mayus ? C_TINTA : C_CREMA);
            else {
                u[0] = (k == 2 || k == 3) ? simboloAcento(k) : (g_mayus ? mayuscT(k) : k); u[1] = 0;
                w8(u, 1, t);
                d_text(x, y, w, hk, t, fs, 1, (k == 2 || k == 3) && g_acento == k ? C_TINTA : C_CREMA, 1);
            }
        }
    }
    {   /* fila de abajo: cancelar, teclado, símbolos, espacio, listo */
        int x = x0 + m, wh = wk * 2 - m, wi = wk * 3 / 2 - m, ws = wk * 3 / 2 - m, wo = wk * 2 + wk / 2 - m;
        int we = x0 + W - m - x - wh - wi - ws - wo - 4 * m;
        y = y0 + m + 4 * (hk + m);
        tecla(x, y, wh, hk, B_OCULTAR, C_TECLA);
        d_text(x + S(4), y, wh - S(8), hk, TX(CANCELAR), S(15), 1, C_SUAVE, 1);
        x += wh + m;
        tecla(x, y, wi, hk, B_TEC_IDIOMA, g_eligeTec ? C_ORO2 : RGB(52, 70, 60));
        ico_globo(x + S(20), y + hk / 2, S(10), g_eligeTec ? C_TINTA : C_CREMA, g_eligeTec ? C_ORO2 : RGB(52, 70, 60));
        w8(TEC_TECLA[g_tec], 4, t);
        d_text(x + S(32), y, wi - S(34), hk, t, S(17), 1, g_eligeTec ? C_TINTA : C_CREMA, 1);
        x += wi + m;
        tecla(x, y, ws, hk, B_TEC_SIM, g_simbolos ? C_ORO2 : C_TECLA2);
        d_text(x, y, ws, hk, g_simbolos ? "abc" : "#+=", S(17), 1, g_simbolos ? C_TINTA : C_CREMA, 1);
        x += ws + m;
        tecla(x, y, we, hk, B_ESPACIO, C_TECLA);
        d_text(x + S(4), y, we - S(8), hk, TX(ESPACIO), S(15), 0, C_SUAVE, 1);
        x += we + m;
        tecla(x, y, wo, hk, B_LISTO_TEC, C_ORO);
        d_text(x + S(4), y, wo - S(8), hk, TX(LISTO), S(17), 1, C_TINTA, 1);
    }
}

static void pintaAjustes(void)
{
    int x = S(10), y = S(8), w = g_W - S(20), h = g_H - S(16), k;
    char t[160];
    if (g_editando) {           /* escribiendo el nombre: campo arriba y teclado abajo */
        int fy = y + S(44);
        panel(x, y, w, S(112));
        d_text(x + S(18), y + S(6), w - S(36), S(34), TX(TU_NOMBRE), S(20), 1, C_ORO, 0);
        d_rrect(x + S(16), fy, w - S(32), S(54), S(10), C_ORO2);
        d_rrect(x + S(18), fy + S(2), w - S(36), S(50), S(9), RGB(250, 244, 228));
        w8(g_ed, g_ned, t); cat(t, "|");
        d_text(x + S(32), fy, w - S(64), S(54), t, S(24), 1, C_TINTA, 0);
        pintaTeclado(0, S(134), g_W, g_H - S(134));
        return;
    }
    panel(x, y, w, h);
    d_text(x + S(18), y + S(6), w - S(80), S(34), TX(AJUSTES), S(22), 1, C_ORO, 0);
    d_ellipse(x + w - S(46), y + S(6), S(36), S(36), C_PANEL2);
    ico_x(x + w - S(28), y + S(24), S(7), S(3), C_SUAVE);
    boton(x + w - S(54), y, S(54), S(48), B_OK);
    d_text(x + S(18), y + S(46), w - S(36), S(24), TX(IDIOMA), S(15), 1, C_CREMA, 0);
    for (k = 0; k <= NIDIOMAS_UI; k++) {     /* 0: automático; 1..15: cada idioma */
        int cw = (w - S(36) - 3 * S(8)) / 4, bx = x + S(18) + (k % 4) * (cw + S(8)), by = y + S(74) + (k / 4) * S(46);
        int sel = (k == 0 && g_idioma < 0) || (k > 0 && g_idioma == k - 1), id = B_IDIOMA0 + k;
        d_rrect(bx, by, cw, S(40), S(9), sel ? C_ORO2 : C_BORDE);
        d_rrect(bx + S(1), by + S(1), cw - S(2), S(38), S(8), g_botPulsado == id ? C_PULSADO : sel ? C_ORO : C_PANEL2);
        if (k == 0) { strcpy(t, TX(AUTOMATICO)); cat(t, " ("); cat(t, IDIOMA_UI_NOMBRE[g_uiAuto]); cat(t, ")"); }
        else strcpy(t, IDIOMA_UI_NOMBRE[k - 1]);
        d_text(bx + S(6), by, cw - S(12), S(40), t, S(15), sel, sel ? C_TINTA : C_CREMA, 1);
        boton(bx, by, cw, S(40), id);
    }
    {   /* nombre */
        int by = y + S(74) + 4 * S(46) + S(14), fx = x + S(250), fw = w - S(268);
        d_text(x + S(18), by, S(226), S(48), TX(TU_NOMBRE), S(16), 1, C_CREMA, 0);
        d_rrect(fx, by, fw, S(48), S(10), C_BORDE);
        d_rrect(fx + S(1), by + S(1), fw - S(2), S(46), S(9), g_botPulsado == B_NOMBRE ? C_PULSADO : C_PANEL2);
        if (g_nombre[0]) d_text(fx + S(14), by, fw - S(28), S(48), g_nombre, S(18), 1, C_CREMA, 0);
        else d_text(fx + S(14), by, fw - S(28), S(48), TX(TOCA_NOMBRE), S(15), 0, C_GRIS, 0);
        boton(fx, by, fw, S(48), B_NOMBRE);
        /* pitido al tocar */
        by += S(60);
        d_text(x + S(18), by, S(226), S(48), TX(PITIDO), S(16), 1, C_CREMA, 0);
        d_rrect(fx, by, S(130), S(48), S(10), g_pitido ? C_ORO2 : C_BORDE);
        d_rrect(fx + S(1), by + S(1), S(128), S(46), S(9), g_botPulsado == B_PITIDO ? C_PULSADO : g_pitido ? C_ORO : C_PANEL2);
        d_text(fx, by, S(130), S(48), g_pitido ? TX(SI) : TX(NO), S(17), 1, g_pitido ? C_TINTA : C_CREMA, 1);
        boton(fx, by, S(130), S(48), B_PITIDO);
        /* teclado elegido */
        w8(TEC_TECLA[g_tec], 4, t);
        { char u[120]; strcpy(u, TX(TECLADO)); cat(u, ": "); cat(u, t); cat(u, " · "); cat(u, IDIOMA_UI_NOMBRE[g_tec]);
          d_text(fx + S(150), by, fw - S(150) - S(200), S(48), u, S(13), 0, C_SUAVE, 0); }
        boton_pinta(x + w - S(196), by, S(180), S(48), B_OK, TX(LISTO), 1);
    }
}

/* nombre escrito con el teclado -> g_nombre (sin espacios a los lados) y al ini */
static void guardaNombre(void)
{
    int a = 0, b = g_ned;
    while (a < b && g_ed[a] == ' ') a++;
    while (b > a && g_ed[b - 1] == ' ') b--;
    w8(g_ed + a, b - a, g_nombre);
    iniPon("nombre", g_nombre);
}
static void accionAjustes(int id)
{
    if (id >= B_IDIOMA0 && id <= B_IDIOMA0 + NIDIOMAS_UI) {
        g_idioma = id - B_IDIOMA0 - 1;
        aplicaIdioma();
        iniPon("idioma", g_idioma < 0 ? "auto" : IDIOMA_UI_COD[g_idioma]);
    } else if (id == B_NOMBRE) {
        g_ned = a16(g_nombre, g_ed, MAX_NOMBRE);
        g_editando = 1; g_eligeTec = 0; g_simbolos = 0; g_mayus = g_ned == 0; g_acento = 0;
    } else if (id == B_PITIDO) {
        g_pitido = !g_pitido;
        iniPon("pitido_al_tocar", g_pitido ? "1" : "0");
    } else if (id >= B_TECLA && id < B_TECLA + 44) {
        W16 c = teclaPulsada(id);
        if (c == 8) { if (g_ned) g_ned--; }
        else if (c && g_ned < MAX_NOMBRE) g_ed[g_ned++] = c;
    } else if (id >= B_IDI && id < B_IDI + NTECLADOS) {
        g_tec = id - B_IDI; g_eligeTec = 0; g_mayus = g_acento = 0;
        g_tecIni = g_tec == tecladoDeIdioma(g_ui) ? -1 : g_tec;    /* el del idioma: automático */
        iniPon("teclado", g_tecIni < 0 ? "auto" : IDIOMA_UI_COD[g_tecIni]);
    } else if (id == B_ESPACIO) { if (g_ned && g_ned < MAX_NOMBRE && g_ed[g_ned - 1] != ' ') g_ed[g_ned++] = ' '; }
    else if (id == B_TEC_IDIOMA) g_eligeTec = !g_eligeTec;
    else if (id == B_TEC_SIM) { g_simbolos = !g_simbolos; g_eligeTec = 0; }
    else if (id == B_OCULTAR) g_editando = 0;
    else if (id == B_LISTO_TEC) { guardaNombre(); g_editando = 0; }
}

/* cambia (o añade) la línea "clave=valor" de Guinote.ini, respetando el resto */
static void iniPon(const char *clave, const char *valor)
{
    static char t[8192], o[8400];
    int n = leeArchivo("Guinote.ini", t, sizeof(t) - 1), l = (int)strlen(clave), puesto = 0;
    char *p = t, *d = o;
    if (n < 0) n = 0;
    t[n] = 0;
    while (*p) {
        char *fin = p, *q = p;
        while (*fin && *fin != '\n') fin++;
        while (*q == ' ' || *q == '\t') q++;
        if (!puesto && !strncmp(q, clave, l) && (q[l] == '=' || q[l] == ' ')) {
            strcpy(d, clave); strcat(d, "="); strcat(d, valor); strcat(d, "\r"); d += strlen(d);
            puesto = 1;
        } else { memcpy(d, p, fin - p); d += fin - p; }
        if (*fin) *d++ = *fin++;
        p = fin;
    }
    if (!puesto) {
        if (d > o && d[-1] != '\n') { *d++ = '\r'; *d++ = '\n'; }
        strcpy(d, clave); strcat(d, "="); strcat(d, valor); strcat(d, "\r\n"); d += strlen(d);
    }
    escribeArchivo("Guinote.ini", o, (int)(d - o));
}
/* idioma, teclado, nombre y pitido de Guinote.ini */
static void leeAjustes(void)
{
    static char t[8192];
    int n = leeArchivo("Guinote.ini", t, sizeof(t) - 1);
    char *p = t;
    if (n > 0) {
        t[n] = 0;
        while (*p) {
            char *fin = p, *v;
            while (*fin && *fin != '\n') fin++;
            if (*fin) *fin++ = 0;
            while (*p == ' ' || *p == '\t') p++;
            v = strchr(p, '=');
            if (*p != '#' && *p != ';' && v) {
                int j;
                v++;
                while (*v == ' ') v++;
                for (j = (int)strlen(v); j > 0 && (v[j - 1] == '\r' || v[j - 1] == ' ' || v[j - 1] == '\t'); j--) v[j - 1] = 0;
                if (!strncmp(p, "idioma", 6) && (p[6] == '=' || p[6] == ' ')) g_idioma = idiomaDeCodigo(v);
                else if (!strncmp(p, "teclado", 7) && (p[7] == '=' || p[7] == ' ')) { j = idiomaDeCodigo(v); g_tecIni = j >= 0 && j < NTECLADOS ? j : -1; }
                else if (!strncmp(p, "nombre", 6) && (p[6] == '=' || p[6] == ' ')) {
                    W16 w[MAX_NOMBRE + 1];
                    w8(w, a16(v, w, MAX_NOMBRE), g_nombre);
                }
                else if (!strncmp(p, "pitido_al_tocar", 15)) g_pitido = atoi(v) != 0;
            }
            p = fin;
        }
    }
    aplicaIdioma();
}

static void pintaBarra(void)
{
    int bx = S(800 - 6 - 7 * 42 - 6 * 5), by = S(4), bw = S(42), bh = S(40), i;
    char t[80];
    /* marca */
    d_rrect(S(10), S(5), S(38), S(38), S(10), C_ORO2);
    d_rrect(S(11), S(6), S(36), S(36), S(9), C_PANEL);
    d_ring(S(29), S(24), S(13), S(1) > 0 ? S(1) : 1, C_ORO2);
    d_text(S(10), S(5), S(38), S(38), "G", S(20), 1, C_ORO, 1);
    d_text(S(56), S(3), S(170), S(28), "Guiñote", S(23), 1, C_CREMA, 0);
    d_text(S(57), S(30), S(170), S(14), TX(MARCA_SUB), S(9), 1, C_ORO, 0);
    {   /* autor, a continuación */
        int ax = S(57) + d_medir(TX(MARCA_SUB), S(9), 1) + S(6);
        d_text(ax, S(29), S(240) - ax, S(15), TX(POR_AUTOR), S(11), 0, C_SUAVE, 0);
    }
    /* baza y fase */
    if (g_hayPartida) {
        int quedan = E.nmazo + (E.triunfo >= 0), total = E.pairs ? 10 : 20;
        t[0] = 0;
        if (E.vueltas) { if (E.hand > 2) txf(t + strlen(t), TX(VUELTAS_N), num(E.hand - 1), 0, 0); else cat(t, TX(DE_VUELTAS)); cat(t, " · "); }
        txf(t + strlen(t), TX(BAZA_N), num(E.trick > total ? total : E.trick), num(total), 0);
        d_text(S(246), S(4), bx - S(252), S(22), t, S(16), 1, C_ORO, 1);
        d_text(S(246), S(25), bx - S(252), S(18), quedan ? TX(FASE_LIBRE) : E.pairs ? TX(FASE_ARRASTRE_P) : TX(FASE_ARRASTRE),
               S(12), 0, quedan ? C_SUAVE : C_ORO, 1);
    }
    for (i = 0; i < 7; i++) {
        int id = B_VOZ + i, x = bx + i * S(47), cx = x + bw / 2, cy = by + bh / 2;
        d_rrect(x, by, bw, bh, S(10), C_BORDE);
        d_rrect(x + S(1), by + S(1), bw - S(2), bh - S(2), S(9), g_botPulsado == id ? C_PULSADO : id == B_SALIR ? RGB(90, 34, 34) : C_PANEL);
        switch (id) {
        case B_VOZ: ico_bocadillo(cx, cy - S(2), S(10), g_sinVoces, g_sinVoces ? C_GRIS : C_ORO, C_PANEL); break;
        case B_SONIDO: ico_altavoz(cx - S(3), cy, S(9), g_mudo, g_mudo ? C_GRIS : C_ORO); break;
        case B_RANKING: ico_trofeo(cx, cy - S(3), S(9), C_ORO); break;
        case B_REGLAS: d_text(x, by, bw, bh, "?", S(22), 1, C_ORO, 1); break;
        case B_AJUSTES: ico_engranaje(cx, cy, S(10), C_ORO, g_botPulsado == id ? C_PULSADO : C_PANEL); break;
        case B_NUEVA: ico_nueva(cx, cy, S(10), C_ORO); break;
        case B_SALIR: ico_x(cx, cy, S(8), S(3), RGB(255, 200, 190)); break;
        }
        boton(x, by, bw, bh, id);
    }
}

/* el panel de la izquierda: el rival (1 contra 1) o, en el 2 contra 2, quien acaba de hablar */
static void pintaRival(void)
{
    DWORD t = ahora();
    int ox, oy, x = S(14), y = S(62), seat = E.pairs ? (g_gestoSeat > 0 && g_gestoSeat < 4 ? g_gestoSeat : PAR) : EL;
    int r = E.cast[seat], nombreW, habla = hablando() && (!E.pairs || seat == E.hablaSeat);
    if (r < 0 || r >= NRIVALES) r = 0;
    d_rrect(S(8), S(54), S(220), S(118), S(14), C_BORDE);
    d_rrect(S(9), S(55), S(218), S(116), S(13), C_PANEL);
    gestoOffset(&ox, &oy);
    if (g_img[IMG_RETRATO + r].p) d_img(&g_img[IMG_RETRATO + r], x + ox, y + oy, 256);
    else { d_rrect(x + ox, y + oy, S(100), S(100), S(14), C_DORSO); d_text(x + ox, y + oy, S(100), S(100), RIVAL_INICIAL[r], S(48), 1, C_CREMA, 1); }
    if (habla) d_rrect(x - S(2), y + S(100) + S(2), S(104), S(3), S(1), C_ORO);
    /* emoticono */
    if ((long)(t - g_emoteT) >= 0 && t - g_emoteT < 2400 && g_gesto != G_NADA) emoticono(g_gesto, x + S(92) + ox, y + S(8) + oy, S(14));
    /* nombre, barras de habla, papel */
    d_text(S(124), S(60), S(98), S(26), RIVAL_NOMBRE[r], S(20), 1, C_CREMA, 0);
    nombreW = d_medir(RIVAL_NOMBRE[r], S(20), 1);
    if (habla) {
        int i;
        for (i = 0; i < 3; i++) {
            int h = S(4) + (int)(fabs(sin(t / 110.0 + i * 1.3)) * S(12));
            d_rect(S(130) + nombreW + i * S(6), S(73) - h / 2, S(3), h, C_ORO);
        }
    }
    if (E.pairs) {
        d_text(S(124), S(86), S(98), S(18), seat == PAR ? TX(TU_PAREJA) : TX(RIVAL), S(13), 1, seat == PAR ? C_BUENAS : RGB(240, 140, 120), 0);
        d_parrafo(S(124), S(105), S(98), S(15), PAPEL_TX(r), S(11), 0, C_ORO, 0, 2, 1);
    } else d_parrafo(S(124), S(87), S(98), S(16), PAPEL_TX(r), S(12), 0, C_ORO, 0, 3, 1);
    {
        char c[30];
        nCartas(c, E.n[seat]);
        d_text(S(124), S(140), S(98), S(20), c, S(12), 0, C_GRIS, 0);
    }
    /* bocadillo con la frase */
    {
        int bx = S(8), by = S(184), bw = S(220), bh = S(136);
        int px[3] = { S(40), S(58), S(52) }, py[3] = { by + S(1), by + S(1), by - S(10) };
        int pop = (long)(t - g_lineaT) >= 0 && t - g_lineaT < 450;
        int nl;
        d_rrect(bx, by, bw, bh, S(12), pop ? C_ORO : C_ORO2);
        d_poly(px, py, 3, pop ? C_ORO : C_ORO2);
        d_rrect(bx + S(2), by + S(2), bw - S(4), bh - S(4), S(10), C_PAPEL);
        px[0] += S(3); px[1] -= S(3); py[0] = py[1] = by + S(3); py[2] = by - S(6);
        d_poly(px, py, 3, C_PAPEL);
        nl = d_parrafo(bx + S(12), 0, bw - S(24), S(19), lineaRival(), S(15), 0, C_TINTA, 0, 6, 0);
        d_parrafo(bx + S(12), by + (bh - nl * S(19)) / 2, bw - S(24), S(19), lineaRival(), S(15), 0, C_TINTA, 0, 6, 1);
    }
}

static void pintaMarcador(void)
{
    int i, y0 = S(328);
    DWORD t = ahora();
    d_rrect(S(8), y0, S(220), S(146), S(14), C_BORDE);
    d_rrect(S(9), y0 + S(1), S(218), S(144), S(13), C_PANEL);
    for (i = 0; i < 2; i++) {
        int who = i == 0 ? EL : YO, y = y0 + S(8) + i * S(70), sc = E.scores[who], k, barra;
        char tal[60], n[12];
        COLORREF ct = sc >= BUENAS ? C_BUENAS : C_SUAVE;
        const char *nom = E.pairs ? (who == EL ? TX(ELLOS) : TX(NOSOTROS)) : who == EL ? RIVAL_NOMBRE[E.rival] : nombreYo();
        d_text(S(20), y, S(110), S(20), nom, S(14), 1, C_SUAVE, 0);
        n[0] = 0; catInt(n, sc);
        d_text(S(120), y - S(2), S(96), S(34), n, S(30), 1, C_CREMA, 2);
        if (sc >= META) strcpy(tal, TX(CIENTOUNO));
        else txf(tal, sc >= BUENAS ? TX(BUENAS_FALTAN) : TX(MALAS_FALTAN), num(META - sc), 0, 0);
        d_text(S(20), y + S(22), S(140), S(16), tal, S(12), sc >= BUENAS, ct, 0);
        barra = S(196) * (sc > META ? META : sc) / META;
        d_rrect(S(20), y + S(44), S(196), S(7), S(3), C_PANEL2);
        if (barra > 0) d_rrect(S(20), y + S(44), barra, S(7), S(3), sc >= BUENAS ? C_BUENAS : C_ORO2);
        d_rect(S(20) + S(196) * BUENAS / META, y + S(42), S(2), S(11), C_GRIS);
        for (k = 0; k < 6; k++) {
            long dt = (long)(t - g_chips[k].t);
            if (g_chips[k].pts && g_chips[k].who == who && dt >= 0 && dt < 1400) {
                char c[12];
                c[0] = '+'; c[1] = 0; catInt(c, g_chips[k].pts);
                d_rrect(S(84), y - (int)(dt * S(16) / 1400) - S(2), S(46), S(22), S(10), C_ORO);
                d_text(S(84), y - (int)(dt * S(16) / 1400) - S(2), S(46), S(22), c, S(14), 1, C_TINTA, 1);
            }
        }
    }
}

/* en el 2 contra 2: retrato pequeño, nombre y cartas de cada uno alrededor de la mesa */
static void pintaAsiento(int who)
{
    int x, y, ox = 0, oy = 0, r = E.cast[who], tx, tw, al;
    char c[30];
    if (r < 0 || r >= NRIVALES) return;
    posAsiento(who, &x, &y);
    if (who == g_gestoSeat) gestoOffset(&ox, &oy);
    if (E.turno == who && !E.busy && !E.ended) d_rrect(x - S(3) + ox, y - S(3) + oy, S(40), S(40), S(9), C_ORO);
    if (g_retratoPeq[r].p) d_img(&g_retratoPeq[r], x + ox, y + oy, 256);
    else { d_rrect(x + ox, y + oy, S(34), S(34), S(7), C_DORSO); d_text(x + ox, y + oy, S(34), S(34), RIVAL_INICIAL[r], S(16), 1, C_CREMA, 1); }
    if (who == E.hablaSeat && hablando()) d_rrect(x, y + S(36), S(34), S(3), S(1), C_ORO);
    nCartas(c, E.n[who]);
    if (who == PAR) {
        tx = x + S(42); tw = S(560) - tx;
        d_text(tx, y - S(2), tw, S(18), RIVAL_NOMBRE[r], S(14), 1, C_CREMA, 0);
        d_text(tx, y + S(15), tw, S(14), TX(TU_PAREJA), S(11), 1, C_BUENAS, 0);
        d_text(tx, y + S(29), tw, S(14), c, S(10), 0, C_GRIS, 0);
        return;
    }
    tx = who == IZQ ? S(236) : S(496); tw = who == IZQ ? S(54) : S(66); al = 1;
    d_text(tx, y + S(40), tw, S(16), RIVAL_NOMBRE[r], S(12), 1, C_CREMA, al);
    d_text(tx, y + S(56), tw, S(14), TX(RIVAL), S(10), 1, RGB(240, 140, 120), al);
    d_text(tx, y + S(70), tw, S(14), c, S(10), 0, C_GRIS, al);
}
static void pintaMuestra(int x, int y)
{
    int i, quedan = E.nmazo + (E.triunfo >= 0);
    char t[60];
    if (E.triunfo >= 0) pintaCarta(E.triunfo, x + S(68), y, 256);
    else d_rrect(x + S(68), y, CW, CH, S(7), RGB(30, 52, 43));
    if (E.nmazo) {
        int capas = E.nmazo > 20 ? 3 : E.nmazo > 8 ? 2 : 1, yy = y + (CH - S(92)) / 2;
        for (i = capas - 1; i >= 0; i--) pintaDorso(&g_dorsoMazo, x - i * S(3), yy + i * S(3), S(60), S(92));
        t[0] = 0; catInt(t, quedan);
        d_ellipse(x + S(14), yy + S(30), S(32), S(32), C_FONDO2);
        d_ring(x + S(30), yy + S(46), S(16), S(2), C_ORO);
        d_text(x + S(14), yy + S(30), S(32), S(32), t, S(15), 1, C_CREMA, 1);
    }
    txf(t, TX(TRIUNFO_DE), PALO_TX(E.paloTriunfo), 0, 0);
    d_text(x - S(32), y + CH + S(4), S(220), S(18), t, S(13), 1, C_ORO, 1);
}
static void pintaMesa(void)
{
    int i, x, y, n = E.n[EL];
    if (E.pairs) {
        int b = E.nmesa > 1 ? ganadoraMesa(E.mesa, E.nmesa) : -1;
        for (i = 0; i < 4; i++) {
            int k, hay = -1, gana = 0;
            posHueco(i, &x, &y);
            d_rrect(x - S(2), y - S(2), CWP + S(4), CHP + S(4), S(8), RGB(46, 74, 60));
            d_rrect(x, y, CWP, CHP, S(6), RGB(30, 52, 43));
            d_text(x, y, CWP, CHP, i == YO ? nombreYo() : RIVAL_NOMBRE[E.cast[i]], S(10), 0, RGB(90, 120, 104), 1);
            for (k = 0; k < E.nmesa; k++) if (E.mesaQuien[k] == i) { hay = E.mesa[k]; gana = k == b; }
            if (hay >= 0 && !volando(hay)) {
                if (gana) d_rrect(x - S(4), y - S(4), CWP + S(8), CHP + S(8), S(9), C_ORO);   /* la que va ganando */
                pintaCartaP(hay, x, y, 256);
            }
        }
        for (i = 1; i < 4; i++) pintaAsiento(i);
        pintaMuestra(S(610), S(56));
        return;
    }
    /* mano del rival (bocabajo) */
    for (i = 0; i < n; i++) { posManoEl(i, n, &x, &y); pintaDorso(&g_dorsoPeq, x, y, S(36), S(55)); }
    /* huecos de la mesa */
    for (i = 0; i < 2; i++) {
        int who = i == 0 ? EL : YO, k, hay = -1;
        posHueco(who, &x, &y);
        d_rrect(x - S(2), y - S(2), CW + S(4), CH + S(4), S(9), RGB(46, 74, 60));
        d_rrect(x, y, CW, CH, S(7), RGB(30, 52, 43));
        d_text(x, y, CW, CH, who == EL ? RIVAL_NOMBRE[E.rival] : nombreYo(), S(13), 0, RGB(90, 120, 104), 1);
        for (k = 0; k < E.nmesa; k++) if (E.mesaQuien[k] == who) hay = E.mesa[k];
        if (hay >= 0 && !volando(hay)) pintaCarta(hay, x, y, 256);
        d_text(x - S(10), y + CH + S(4), CW + S(20), S(18), who == EL ? RIVAL_NOMBRE[E.rival] : nombreYo(), S(12), 1, C_SUAVE, 1);
    }
    /* mazo y muestra */
    pintaMuestra(S(CX - 78), S(Y_MESA));
}

static void pintaMensaje(void)
{
    int y = S(280), w = S(540), x = S(CX - 270);
    if (E.pairs) {     /* a la derecha, bajo el mazo */
        x = S(566); w = S(228); y = S(222);
        if (g_msgCante) {
            d_rrect(x, y - S(4), w, S(88), S(12), C_ORO2);
            d_rrect(x + S(1), y - S(3), w - S(2), S(86), S(11), RGB(84, 64, 30));
        }
        d_parrafo(x + S(6), y, w - S(12), S(22), g_msg1, S(18), 1, C_ORO, 1, 2, 1);
        d_parrafo(x + S(6), y + S(46), w - S(12), S(16), g_msg2, S(12), 0, C_SUAVE, 1, 2, 1);
        return;
    }
    if (g_msgCante) {
        d_rrect(x + S(60), y - S(2), w - S(120), S(44), S(12), C_ORO2);
        d_rrect(x + S(61), y - S(1), w - S(122), S(42), S(11), RGB(84, 64, 30));
    }
    d_text(x, y, w, S(24), g_msg1, S(20), 1, C_ORO, 1);
    d_text(x, y + S(23), w, S(16), g_msg2, S(12), 0, C_SUAVE, 1);
}

static void pintaMano(void)
{
    int orden[8], n = manoOrdenada(orden), legal[8], nl = 0, i, pares = eligibleCantes(YO);
    int miTurno = E.turno == YO && !E.busy && !E.ended && !E.pendingCante && g_ov == OV_NADA;
    if (miTurno) nl = legalCards(YO, legal);
    for (i = 0; i < n; i++) {
        int c = orden[i], x, y, esLegal = miTurno && tiene(legal, nl, c), osc;
        posManoYo(i, n, &x, &y);
        if (esLegal && g_botPulsado == B_CARTA + i) y -= S(10);
        else if (esLegal && nl < n) y -= S(5);          /* en arrastre, las que se pueden jugar, un poco arriba */
        osc = esLegal ? 256 : miTurno ? 170 : 215;
        if (PALO(c) == E.paloTriunfo) d_rrect(x + S(4), y + CH - S(4), CW - S(8), S(9), S(4), C_ORO);
        if ((IDX(c) == I_REY || IDX(c) == I_SOTA) && (pares & (1 << PALO(c)))) d_rrect(x - S(3), y - S(3), CW + S(6), CH + S(6), S(9), RGB(255, 224, 138));
        pintaCarta(c, x, y, osc);
        if ((IDX(c) == I_REY || IDX(c) == I_SOTA) && (pares & (1 << PALO(c)))) {
            char p[6]; p[0] = 0; catInt(p, cantePoints(PALO(c)));
            d_ellipse(x + CW - S(20), y - S(8), S(28), S(28), RGB(255, 224, 138));
            d_text(x + CW - S(20), y - S(8), S(28), S(28), p, S(13), 1, C_TINTA, 1);
        }
        boton(x, y, CW, CH + S(10), B_CARTA + i);
    }
    {
        char t[120];
        t[0] = 0;
        { char cc[60]; nCartas(cc, n); txf(t, TX(TU_MANO), cc, 0, 0); }
        d_text(S(244), S(464), S(200), S(16), t, S(11), 0, C_GRIS, 0);
        if (E.lastTrickWinner >= 0) {
            txf(t, TX(ULTIMA_BAZA), nameOf(E.lastTrickWinner), num(E.lastTrickPoints), 0);
            d_text(S(450), S(464), S(340), S(16), t, S(11), 0, C_GRIS, 2);
        }
    }
}

static void pintaOpciones(void)
{
    int tipo[8], palo[8], n = opciones(tipo, palo), i, w = S(310), h = S(44), gap = S(8), y0, x = S(E.pairs ? PX : CX) - w / 2;
    if (!n) return;
    y0 = E.pairs ? S(190) - (n * h + (n - 1) * gap) / 2 : S(Y_MESA) + (CH + S(20) - (n * h + (n - 1) * gap)) / 2 - S(8);
    d_velo(x - S(14), y0 - S(14), w + S(28), n * h + (n - 1) * gap + S(28), C_NEGRO, 150);
    for (i = 0; i < n; i++) {
        char t[80];
        if (tipo[i] == 0) txf(t, TX(CAMBIAR_7), RANGO_TX(IDX(E.triunfo)), 0, 0);
        else if (tipo[i] == 1) {
            if (cantePoints(palo[i]) == 40) strcpy(t, TX(CANTAR_40)); else txf(t, TX(CANTAR_20), PALO_TX(palo[i]), 0, 0);
        } else strcpy(t, tipo[0] == 0 && n == 2 ? TX(NO_SEGUIR) : TX(SEGUIR));
        boton_pinta(x, y0 + i * (h + gap), w, h, B_OPC + i, t, tipo[i] != 2);
    }
}

static void pintaVuelos(void)
{
    int i;
    DWORD t = ahora();
    for (i = 0; i < 8; i++) {
        VUELO *v = &g_vuelo[i];
        long dt;
        double f;
        int x, y, osc;
        if (!v->activo) continue;
        dt = (long)(t - v->t0);
        if (dt >= v->dur) { v->activo = 0; continue; }
        if (dt < 0) dt = 0;
        f = (double)dt / v->dur;
        f = 1 - (1 - f) * (1 - f);                       /* frena al llegar */
        x = v->x0 + (int)((v->x1 - v->x0) * f); y = v->y0 + (int)((v->y1 - v->y0) * f);
        osc = v->recoger ? 256 - (int)(f * 90) : 256;
        if (v->mini) pintaCartaP(v->carta, x, y, osc); else pintaCarta(v->carta, x, y, osc);
    }
}

static void pintaToast(void)
{
    int w, nl, x, h;
    if (!g_toast[0] || (long)(ahora() - g_toastT) < 0 || ahora() - g_toastT > g_toastDur) return;
    w = d_medir(g_toast, S(14), 1) + S(28);
    if (w > S(520)) w = S(520);
    nl = d_parrafo(0, 0, w - S(28), S(18), g_toast, S(14), 1, C_TINTA, 1, 3, 0);
    h = nl * S(18) + S(18);
    x = S(CX) - w / 2;
    d_rrect(x - S(1), S(56) - S(1), w + S(2), h + S(2), S(9), C_ORO2);
    d_rrect(x, S(56), w, h, S(8), C_PAPEL);
    d_parrafo(x + S(14), S(56) + S(9), w - S(28), S(18), g_toast, S(14), 1, C_TINTA, 1, 3, 1);
}

/* ---- ventanas ---- */
static void panel(int x, int y, int w, int h)
{
    d_rrect(x - S(2), y - S(2), w + S(4), h + S(4), S(18), C_ORO2);
    d_rrect(x, y, w, h, S(16), C_PANEL);
}
static void pintaFx(void)
{
    long dt = (long)(ahora() - g_fxT);
    int i;
    if (!g_fx || dt < 0 || dt > 6000) return;
    for (i = 0; i < 46; i++) {
        unsigned s = (unsigned)(i * 2654435761u);
        int x = (int)(s % (unsigned)g_W), vel = 90 + (int)((s >> 8) % 120), retraso = (int)((s >> 16) % 1800);
        int y = (int)((dt - retraso) * S(vel) / 1000) - S(30);
        if (dt < retraso || y > g_H) continue;
        x += (int)(sin((dt + i * 300) / 300.0) * S(12));
        if (g_fx == 1) {
            if (i % 3 == 0) { d_ellipse(x, y, S(18), S(18), RGB(217, 166, 46)); d_ring(x + S(9), y + S(9), S(5), S(2), RGB(255, 240, 168)); }
            else {
                static const COLORREF conf[5] = { RGB(240, 199, 122), RGB(214, 84, 70), RGB(143, 227, 154), RGB(110, 170, 230), RGB(252, 241, 218) };
                d_rect(x, y, S(7), S(12), conf[i % 5]);
            }
        } else d_rect(x, y, S(2), S(16), RGB(150, 165, 160));
    }
}
static void pintaResultado(void)
{
    int w = S(470), h = S(330), x = (g_W - w) / 2, y = (g_H - h) / 2 + S(4), nl;
    char t[200];
    pintaFx();
    panel(x, y, w, h);
    if (g_resIcono == IC_TROFEO) ico_trofeo(x + w / 2, y + S(34), S(18), C_ORO);
    else if (g_resIcono == IC_PLUMA) ico_pluma(x + w / 2, y + S(32), S(16), C_SUAVE);
    else ico_vueltas(x + w / 2, y + S(32), S(16), C_ORO);
    d_text(x + S(10), y + S(58), w - S(20), S(34), g_resTitulo, S(26), 1, C_ORO, 1);
    strcpy(t, E.pairs ? TX(NOSOTROS) : nombreYo()); cat(t, " "); catInt(t, g_resFinal[YO]); cat(t, "  —  "); catInt(t, g_resFinal[EL]);
    cat(t, " "); cat(t, E.pairs ? TX(ELLOS) : RIVAL_NOMBRE[E.rival]);
    d_text(x + S(10), y + S(94), w - S(20), S(28), t, S(20), 1, C_CREMA, 1);
    nl = d_parrafo(x + S(24), y + S(128), w - S(48), S(18), g_resTexto, S(14), 0, C_SUAVE, 1, 5, 1);
    (void)nl;
    d_parrafo(x + S(24), y + S(222), w - S(48), S(16), g_resRecord, S(12), 1, C_ORO, 1, 2, 1);
    boton_pinta(x + (w - S(240)) / 2, y + h - S(62), S(240), S(46), B_OK, g_resBoton, 1);
}
static void pintaReglas(void)
{
    int x = S(10), y = S(8), w = g_W - S(20), h = g_H - S(16), i, cw = (w - S(36)) / 2, chh = S(94);
    panel(x, y, w, h);
    d_text(x + S(18), y + S(6), S(330), S(34), TX(COMO_SE_JUEGA), S(22), 1, C_ORO, 0);
    boton_pinta(x + w - S(300), y + S(6), S(240), S(34), B_OK, TX(ENTENDIDO), 1);
    d_ellipse(x + w - S(46), y + S(6), S(36), S(36), C_PANEL2);
    ico_x(x + w - S(28), y + S(24), S(7), S(3), C_SUAVE);
    boton(x + w - S(54), y, S(54), S(48), B_OK);
    for (i = 0; i < 8; i++) {
        int bx = x + S(12) + (i % 2) * (cw + S(12)), by = y + S(46) + (i / 2) * (chh + S(6));
        const char *txt = i < 7 ? TXT[g_ui][TX_R_TXT1 + i] : TX(R_TXT8), *tit = i < 7 ? TXT[g_ui][TX_R_TIT1 + i] : TX(R_TIT8);
        int fl = S(12), al = S(15), ml = 4;
        d_rrect(bx, by, cw, chh, S(10), C_PANEL2);
        /* los idiomas largos no caben en 4 líneas: letra más pequeña */
        if (d_parrafo(0, 0, cw - S(20), al, txt, fl, 0, 0, 0, 99, 0) > 4) { fl = S(11); al = S(13); ml = 5; }
        if (d_parrafo(0, 0, cw - S(20), al, txt, fl, 0, 0, 0, 99, 0) > 5) { fl = S(10); al = S(12); ml = 6; }
        d_text(bx + S(10), by + S(3), cw - S(20), S(20), tit, S(14), 1, C_ORO, 0);
        d_parrafo(bx + S(10), by + S(22), cw - S(20), al, txt, fl, 0, C_CREMA, 0, ml, 1);
    }
}
static void pintaRanking(void)
{
    RANKING *d = &g_rk[g_rankVer];
    int x = S(10), y = S(8), w = g_W - S(20), h = g_H - S(16), i, jugadas = d->wins + d->losses, orden[NRIVALES], k;
    char t[120];
    panel(x, y, w, h);
    d_text(x + S(18), y + S(6), S(250), S(34), TX(TU_RANKING), S(22), 1, C_ORO, 0);
    for (k = 0; k < 2; k++)       /* un ranking por modo */
        boton_pinta(x + S(300) + k * S(160), y + S(7), S(150), S(32), B_RK1 + k, k ? TX(MODO_2) : TX(MODO_1), g_rankVer == k);
    d_ellipse(x + w - S(46), y + S(6), S(36), S(36), C_PANEL2);
    ico_x(x + w - S(28), y + S(24), S(7), S(3), C_SUAVE);
    boton(x + w - S(54), y, S(54), S(48), B_OK);
    for (i = 0; i < 4; i++) {
        int bx = x + S(16) + i * S(94), by = y + S(46);
        COLORREF c = i == 0 ? C_BUENAS : i == 1 ? RGB(240, 140, 120) : C_ORO;
        t[0] = 0;
        if (i == 0) catInt(t, d->wins);
        else if (i == 1) catInt(t, d->losses);
        else if (i == 2) { catInt(t, jugadas ? (d->wins * 100 + jugadas / 2) / jugadas : 0); cat(t, "%"); }
        else catInt(t, d->best);
        d_rrect(bx, by, S(86), S(62), S(10), C_PANEL2);
        d_text(bx, by + S(4), S(86), S(32), t, S(24), 1, c, 1);
        d_text(bx, by + S(38), S(86), S(18), i == 0 ? TX(GANADAS) : i == 1 ? TX(PERDIDAS) : i == 2 ? TX(VICTORIAS) : TX(MEJOR_RACHA), S(11), 0, C_SUAVE, 1);
    }
    d_text(x + S(16), y + S(116), S(360), S(22), g_rankVer ? TX(CON_PAREJA) : TX(CONTRA_RIVAL), S(15), 1, C_ORO, 0);
    for (i = 0; i < NRIVALES; i++) orden[i] = i;
    for (i = 1; i < NRIVALES; i++) {
        int j;
        for (j = i; j > 0; j--) {
            int a = orden[j - 1], b = orden[j];
            int da = d->w[a] - d->l[a], db = d->w[b] - d->l[b];
            if (db > da || (db == da && d->w[b] > d->w[a])) { orden[j - 1] = b; orden[j] = a; } else break;
        }
    }
    for (i = 0; i < NRIVALES; i++) {
        int r = orden[i], by = y + S(142) + i * S(52), wv = d->w[r], lv = d->l[r];
        const char *veredicto = !wv && !lv ? TX(SIN_JUGAR) : wv == lv ? TX(IGUALADOS)
            : g_rankVer ? (wv > lv ? TX(OS_ENTENDEIS) : TX(OS_FALTA)) : (wv > lv ? TX(LE_TIENES) : TX(TE_TIENE));
        d_rrect(x + S(16), by, S(370), S(46), S(10), C_PANEL2);
        if (g_retratoPeq[r].p) d_img(&g_retratoPeq[r], x + S(22), by + S(6), 256);
        d_text(x + S(64), by + S(4), S(220), S(20), RIVAL_NOMBRE[r], S(15), 1, C_CREMA, 0);
        d_text(x + S(64), by + S(24), S(230), S(16), veredicto, S(11), 0, C_SUAVE, 0);
        t[0] = 0; catInt(t, wv); d_text(x + S(296), by, S(40), S(46), t, S(18), 1, C_BUENAS, 1);
        t[0] = 0; catInt(t, lv); d_text(x + S(338), by, S(40), S(46), t, S(18), 1, RGB(240, 140, 120), 1);
    }
    {
        int hx = x + S(404), hw = w - S(420);
        d_text(hx, y + S(46), hw, S(22), TX(ULTIMAS_PARTIDAS), S(15), 1, C_ORO, 0);
        if (!d->nhist) d_parrafo(hx, y + S(76), hw, S(18), TX(SIN_PARTIDAS), S(13), 0, C_SUAVE, 0, 2, 1);
        for (i = 0; i < d->nhist && i < 9; i++) {
            PARTIDA *p = &d->hist[i];
            int by = y + S(72) + i * S(34), m = (p->fecha / 100) % 100;
            d_rrect(hx, by, hw, S(30), S(8), C_PANEL2);
            d_rect(hx, by + S(4), S(4), S(22), p->win ? C_BUENAS : RGB(240, 140, 120));
            d_text(hx + S(10), by, S(90), S(30), p->win ? TX(GANADA) : p->abandoned ? TX(ABANDONADA) : TX(PERDIDA), S(12), 1, p->win ? C_BUENAS : RGB(240, 140, 120), 0);
            txf(t, g_rankVer ? TX(CON) : TX(CONTRA), RIVAL_NOMBRE[p->rival], 0, 0);
            d_text(hx + S(96), by, S(90), S(30), t, S(12), 0, C_CREMA, 0);
            t[0] = 0; catInt(t, p->you); cat(t, "–"); catInt(t, p->them);
            d_text(hx + S(180), by, S(60), S(30), t, S(12), 1, C_CREMA, 0);
            t[0] = 0; if (p->fecha) { catInt(t, p->fecha % 100); cat(t, "/"); catInt(t, m); }
            d_text(hx + hw - S(64), by, S(56), S(30), t, S(11), 0, C_GRIS, 2);
        }
    }
    boton_pinta(x + S(16), y + h - S(58), S(170), S(44), B_BORRAR, TX(BORRAR_RANKING), 0);
    boton_pinta(x + w - S(236), y + h - S(58), S(220), S(44), B_NO, TX(SEGUIR_JUGANDO), 1);
}
static void pintaPregunta(const char *tit, const char *txt, const char *si, const char *no)
{
    int w = S(440), h = S(200), x = (g_W - w) / 2, y = (g_H - h) / 2;
    panel(x, y, w, h);
    d_text(x + S(16), y + S(18), w - S(32), S(32), tit, S(20), 1, C_ORO, 1);
    d_parrafo(x + S(24), y + S(60), w - S(48), S(18), txt, S(14), 0, C_SUAVE, 1, 3, 1);
    boton_pinta(x + S(20), y + h - S(66), S(190), S(48), B_SI, si, 0);
    boton_pinta(x + w - S(210), y + h - S(66), S(190), S(48), B_NO, no, 1);
}

/* elegir modo al empezar una partida nueva */
static void pintaModo(void)
{
    int w = S(560), h = S(300), x = (g_W - w) / 2, y = (g_H - h) / 2, k, aviso = matchStarted();
    panel(x, y, w, h);
    d_text(x + S(20), y + S(14), w - S(90), S(32), TX(MODO_TIT), S(22), 1, C_ORO, 0);
    d_ellipse(x + w - S(50), y + S(12), S(36), S(36), C_PANEL2);
    ico_x(x + w - S(32), y + S(30), S(7), S(3), C_SUAVE);
    boton(x + w - S(60), y, S(60), S(56), B_NO);
    if (aviso) d_parrafo(x + S(24), y + S(52), w - S(48), S(18), TX(MODO_AVISO), S(13), 0, RGB(240, 160, 140), 0, 2, 1);
    for (k = 0; k < 2; k++) {
        int bx = x + S(24) + k * S(264), by = y + S(96), bw = S(248), bh = S(176), id = B_MODO1 + k, i, n = k ? 4 : 2;
        COLORREF f = g_botPulsado == id ? C_PULSADO : C_PANEL2;
        d_rrect(bx, by, bw, bh, S(14), g_modo == k ? C_ORO : C_BORDE);
        d_rrect(bx + S(2), by + S(2), bw - S(4), bh - S(4), S(12), f);
        /* la mesa vista desde arriba: tú abajo, tu pareja enfrente */
        d_ellipse(bx + bw / 2 - S(34), by + S(14), S(68), S(68), RGB(30, 52, 43));
        for (i = 0; i < n; i++) {
            int a = k ? i : i * 2;   /* 0 abajo, 1 derecha, 2 arriba, 3 izquierda */
            int cx = bx + bw / 2 + (a == 1 ? S(34) : a == 3 ? -S(34) : 0), cy = by + S(48) + (a == 0 ? S(34) : a == 2 ? -S(34) : 0);
            d_ellipse(cx - S(10), cy - S(10), S(20), S(20), a == 0 ? C_ORO : (k && a == 2) ? C_BUENAS : RGB(240, 140, 120));
        }
        d_text(bx, by + S(94), bw, S(32), k ? TX(MODO_2) : TX(MODO_1), S(22), 1, C_CREMA, 1);
        d_parrafo(bx + S(14), by + S(128), bw - S(28), S(17), k ? TX(MODO_2_SUB) : TX(MODO_1_SUB), S(13), 0, C_SUAVE, 1, 2, 1);
        boton(bx, by, bw, bh, id);
    }
}
static void pinta(int W, int H)
{
    g_W = W; g_H = H;
    g_nbot = 0;
    img_prepara();
    pintaFondo();
    pintaBarra();
    if (!g_hayPartida && g_ov != OV_AJUSTES) return;
    pintaRival();
    pintaMarcador();
    pintaMesa();
    pintaMensaje();
    pintaMano();
    pintaVuelos();
    if (g_ov == OV_NADA) pintaOpciones();
    pintaToast();
    if (g_ov != OV_NADA) {
        g_nbot = 0;                 /* con una ventana abierta solo valen sus botones */
        d_velo(0, 0, W, H, C_NEGRO, g_ov == OV_RESULTADO ? 140 : 170);
        if (g_ov == OV_RESULTADO) pintaResultado();
        else if (g_ov == OV_REGLAS) pintaReglas();
        else if (g_ov == OV_AJUSTES) pintaAjustes();
        else if (g_ov == OV_MODO) pintaModo();
        else if (g_ov == OV_RANKING || g_ov == OV_BORRAR) {
            pintaRanking();
            if (g_ov == OV_BORRAR) {
                g_nbot = 0;
                d_velo(0, 0, W, H, C_NEGRO, 120);
                pintaPregunta(TX(P_BORRAR), TX(P_BORRAR_TXT), TX(BORRAR), TX(CANCELAR));
            }
        } else if (g_ov == OV_ABANDONAR)
            pintaPregunta(TX(P_ABANDONAR), TX(P_ABANDONAR_TXT), TX(ABANDONAR), TX(SEGUIR_JUGANDO));
    }
}

/* ¿hay algo moviéndose? (para repintar seguido) */
static int animando(void)
{
    DWORD t = ahora();
    int i;
    for (i = 0; i < 8; i++) if (g_vuelo[i].activo) return 1;
    for (i = 0; i < 6; i++) if (g_chips[i].pts && t - g_chips[i].t < 1500) return 1;
    if (t - g_gestoT < 900 || t - g_lineaT < 500) return 1;
    if (g_fx && t - g_fxT < 6100 && g_ov == OV_RESULTADO) return 1;
    return 0;
}
static int lento(void) { return hablando(); }
/* lo que se ve u oculta con el tiempo: si cambia, hay que repintar */
static int firmaVisible(void)
{
    DWORD t = ahora();
    return (g_toast[0] && t - g_toastT <= g_toastDur) | ((t - g_emoteT < 2400) << 1) | (hablando() << 2);
}

/* ======================= acciones ======================= */

static void accion(int id)
{
    if (id >= B_CARTA && id < B_CARTA + 8) {
        int orden[8], n = manoOrdenada(orden), i = id - B_CARTA;
        if (i < n && E.turno == YO && !E.busy && !E.ended && !E.pendingCante) playCard(YO, orden[i]);
        return;
    }
    if (id >= B_OPC && id < B_OPC + 8) {
        int tipo[8], palo[8], n = opciones(tipo, palo), i = id - B_OPC;
        if (i >= n) return;
        if (tipo[i] == 0) playerSwap(); else if (tipo[i] == 1) singCante(palo[i]); else declineCante();
        return;
    }
    if (g_ov == OV_AJUSTES && id != B_OK && id != B_NO) { accionAjustes(id); g_sucio = 1; return; }
    switch (id) {
    case B_VOZ:
        g_sinVoces = !g_sinVoces;
        if (g_sinVoces) paraVoz();
        toast(g_sinVoces ? TX(VOCES_OFF) : TX(VOCES_ON));
        guarda();
        break;
    case B_SONIDO:
        g_mudo = !g_mudo;
        if (g_mudo) paraVoz();
        toast(g_mudo ? TX(SONIDO_OFF) : TX(SONIDO_ON));
        if (!g_mudo) efecto(EF_WIN, 0);
        guarda();
        break;
    case B_RANKING: g_ov = OV_RANKING; g_rankVer = g_hayPartida ? E.pairs : g_modo; break;
    case B_RK1: case B_RK2: g_rankVer = id - B_RK1; break;
    case B_REGLAS: g_ov = OV_REGLAS; break;
    case B_AJUSTES: g_ov = OV_AJUSTES; g_editando = 0; break;
    case B_NUEVA: nuevaPartida(); break;
    case B_MODO1: case B_MODO2: startMode(id - B_MODO1); break;
    case B_OK:
        if (g_ov == OV_RESULTADO) botonResultado();
        else g_ov = OV_NADA;
        break;
    case B_BORRAR: g_ov = OV_BORRAR; break;
    case B_SI:
        if (g_ov == OV_ABANDONAR) abandonar();
        else if (g_ov == OV_BORRAR) { memset(&g_rk[g_rankVer], 0, sizeof(RANKING)); guarda(); g_ov = OV_RANKING; }
        break;
    case B_NO:
        if (g_ov == OV_MODO && !g_hayPartida) startMode(g_modo);
        else g_ov = g_ov == OV_BORRAR ? OV_RANKING : OV_NADA;
        break;
    }
    g_sucio = 1;
}

/* ======================= PREVIEW (Linux): capturas y pruebas ======================= */
#ifdef PREVIEW

static int cuentaCartas(void)
{
    int cuenta[40], i, w, ok = 1;
    memset(cuenta, 0, sizeof(cuenta));
    for (w = 0; w < NS; w++) for (i = 0; i < E.n[w]; i++) cuenta[E.mano[w][i]]++;
    for (i = 0; i < E.nmazo; i++) cuenta[E.mazo[i]]++;
    for (i = 0; i < E.nmesa; i++) if (!E.visto[E.mesa[i]]) cuenta[E.mesa[i]]++;
    for (i = 0; i < E.nvistos; i++) cuenta[E.vistos[i]]++;
    if (E.triunfo >= 0) cuenta[E.triunfo]++;
    for (i = 0; i < 40; i++) if (cuenta[i] != 1) ok = 0;
    for (w = 0; w < NS; w++) if (E.n[w] > 6) ok = 0;
    return ok;
}

static int g_manoComprobada = 0, g_errores = 0, g_cantesYo = 0;
/* un paso de la simulación: el jugador elige al azar entre lo que puede hacer */
static int simPaso(void)
{
    if (!cuentaCartas()) { fprintf(stderr, "ERROR: cartas descuadradas\n"); g_errores++; return 0; }
    if (E.ended && handsEmpty() && g_manoComprobada != E.hand) {
        int s, cantes = 0, w;
        for (w = 0; w < NS; w++) for (s = 0; s < 4; s++) if (E.cantados[w] & (1 << s)) cantes += cantePoints(s);
        g_manoComprobada = E.hand;
        if (E.handScores[0] + E.handScores[1] != 130 + cantes) {
            fprintf(stderr, "ERROR: la mano suma %d (cantes %d)\n", E.handScores[0] + E.handScores[1], cantes);
            g_errores++;
        }
    }
    if (g_ov == OV_RESULTADO) { if (E.matchOver) return 0; botonResultado(); return 1; }
    if (E.pendingCante) {
        int tipo[8], palo[8], n = opciones(tipo, palo), k = azar(4) ? 0 : azar(n);
        if (tipo[k] == 1) g_cantesYo++;
        accion(B_OPC + k);
        return 1;
    }
    if (E.turno == YO && !E.busy && !E.ended) {
        int legal[8], n = legalCards(YO, legal);
        playCard(YO, legal[azar(n)]);
        return 1;
    }
    g_reloj += 50;
    ejecutaTareas();
    return 1;
}

static void asienta(int ms) { g_reloj += ms; }

static int buscaEscena(const char *esc)
{
    int pasos;
    if (!strncmp(esc, "parejas", 7)) esc = esc[7] == '-' ? esc + 8 : "parejas";
    for (pasos = 0; pasos < 20000; pasos++) {
        int ok = 0;
        if (!strcmp(esc, "juego")) ok = E.trick >= 4 && E.turno == YO && !E.busy && E.nmesa == 1 && g_ov == OV_NADA && !E.pendingCante;
        else if (!strcmp(esc, "parejas")) ok = E.trick >= 3 && E.turno == YO && !E.busy && E.nmesa == 2 && g_ov == OV_NADA && !E.pendingCante;
        else if (!strcmp(esc, "cante")) ok = E.pendingCante && E.npending > 0;
        else if (!strcmp(esc, "cambio")) ok = E.pendingCante && E.pendingSwap;
        else if (!strcmp(esc, "arrastre")) ok = !E.nmazo && E.triunfo < 0 && E.turno == YO && !E.busy && E.nmesa >= 1 && g_ov == OV_NADA && E.n[YO] >= 3;
        else if (!strcmp(esc, "vueltas")) ok = g_ov == OV_RESULTADO && !E.matchOver;
        else if (!strcmp(esc, "victoria")) ok = g_ov == OV_RESULTADO && E.matchOver && g_resIcono == IC_TROFEO;
        else if (!strcmp(esc, "derrota")) ok = g_ov == OV_RESULTADO && E.matchOver && g_resIcono == IC_PLUMA;
        if (ok) return 1;
        if (!simPaso()) return 0;
    }
    return 0;
}

int main(int argc, char **argv)
{
    int W, H, semilla, ok = 1, pares;
    const char *esc;
    FILE *f = fopen(getenv("GRAFICOS") ? getenv("GRAFICOS") : "app/graficos.bin", "rb");
    if (f) {
        static unsigned char b[3000000];
        int n = (int)fread(b, 1, sizeof(b), f);
        fclose(f);
        if (!img_carga(b, n)) fprintf(stderr, "graficos.bin no válido\n");
    } else fprintf(stderr, "Aviso: sin app/graficos.bin (se dibujan cartas sencillas)\n");

    /* ./preview prueba N: N partidas de cada modo jugando al azar contra la máquina */
    if (argc > 1 && !strcmp(argv[1], "prueba")) {
        int n = argc > 2 ? atoi(argv[2]) : 200, i, modo;
        for (modo = 0; modo < 2; modo++) {
            int ganaEl = 0, vueltas = 0;
            if (argc > 3 && atoi(argv[3]) != modo) continue;
            g_cantesYo = 0;
            for (i = 0; i < n; i++) {
                g_semilla = 1000 + i;
                newGame(0, modo);
                while (simPaso()) ;
                if (g_resIcono == IC_PLUMA) ganaEl++;
                if (E.vueltas) vueltas++;
            }
            printf("%s: %d partidas, los rivales ganan %d, de vueltas %d, cantes del jugador %d, errores %d\n",
                   modo ? "2 contra 2" : "1 contra 1", n, ganaEl, vueltas, g_cantesYo, g_errores);
        }
        return g_errores ? 1 : 0;
    }
    W = argc > 1 ? atoi(argv[1]) : 800; H = argc > 2 ? atoi(argv[2]) : 480;
    esc = argc > 4 ? argv[4] : "inicio";
    semilla = argc > 5 ? atoi(argv[5]) : 7;
    pares = !strncmp(esc, "parejas", 7) || !strcmp(esc, "ranking-parejas");
    g_sf = cairo_image_surface_create(CAIRO_FORMAT_RGB16_565, W, H);
    cr = cairo_create(g_sf);
    g_px = (unsigned short *)cairo_image_surface_get_data(g_sf);
    g_paso = cairo_image_surface_get_stride(g_sf) / 2;
    g_W = W; g_H = H;
    g_esc = W * 100 / 800 < H * 100 / 480 ? W * 100 / 800 : H * 100 / 480;

    /* IDIOMA=en ./preview ... para ver otro idioma; TECLADO=ru para otro teclado */
    leeAjustes();
    if (getenv("IDIOMA")) g_idioma = idiomaDeCodigo(getenv("IDIOMA"));
    if (getenv("TECLADO")) g_tecIni = idiomaDeCodigo(getenv("TECLADO"));
    if (getenv("NOMBRE")) strncpy(g_nombre, getenv("NOMBRE"), sizeof(g_nombre) - 1);
    aplicaIdioma();
    g_semilla = (unsigned long)semilla;
    if (!strncmp(esc, "ranking", 7) || !strcmp(esc, "borrar")) {
        int i;
        for (i = 0; i < 7; i++) { newGame(0, i & 1); while (simPaso()) ; }
    }
    newGame(1, pares);
    if (!strcmp(esc, "inicio") || !strcmp(esc, "reglas") || !strncmp(esc, "ranking", 7) || !strcmp(esc, "borrar") || !strcmp(esc, "modo")
        || !strncmp(esc, "ajustes", 7) || !strncmp(esc, "teclado", 7)) {
        asienta(300);
        if (!strcmp(esc, "ajustes")) g_ov = OV_AJUSTES;
        if (!strcmp(esc, "teclado") || !strcmp(esc, "teclado-idiomas") || !strcmp(esc, "teclado-simbolos")) {
            g_ov = OV_AJUSTES; g_editando = 1;
            g_ned = a16(g_nombre[0] ? g_nombre : "Javier", g_ed, MAX_NOMBRE);
            if (esc[7] == '-') { if (esc[8] == 'i') g_eligeTec = 1; else g_simbolos = 1; }
        }
        if (!strcmp(esc, "reglas")) g_ov = OV_REGLAS;
        if (!strncmp(esc, "ranking", 7)) { g_ov = OV_RANKING; g_rankVer = pares; }
        if (!strcmp(esc, "borrar")) g_ov = OV_BORRAR;
        if (!strcmp(esc, "modo")) { while (E.trick < 3) simPaso(); g_ov = OV_MODO; }
    } else {
        int intento;
        for (intento = 0; intento < 300; intento++) {
            if (buscaEscena(esc)) break;
            g_semilla = (unsigned long)(semilla * 977 + intento * 31 + 1);
            memset(g_rk, 0, sizeof(g_rk));
            newGame(1, pares);
        }
        if (intento == 300) { fprintf(stderr, "No encuentro la escena %s\n", esc); ok = 0; }
        asienta(!strcmp(esc, "victoria") || !strcmp(esc, "derrota") || !strcmp(esc, "parejas-victoria") ? 1300 : 300);
        if (!strcmp(esc, "juego")) { char t[200]; txf(t, TX(TIENES_CANTE), "20", PALO_TX(1), 0); toast(t); }
    }
    pinta(W, H);
    cairo_surface_write_to_png(g_sf, argc > 3 ? argv[3] : "captura.png");
    return ok ? 0 : 1;
}
#else

/* ======================= ventana (Windows CE y PC) ======================= */

#define ID_TIMER 1
static HBITMAP g_bmp = NULL;
static void *g_bits = NULL;
static int g_bmpW = 0, g_bmpH = 0, g_x0, g_y0, g_apretado = 0, g_tic = 0, g_firma = 0;
static DWORD g_ultIdle = 0;

/* ============ api5020.dll: radios LG LAN5020 de Hyundai/Kia ============
   La librería de JKD (JKDAPI5020) deja cambiar la fuente de audio de la radio.
   El sonido de los programas solo sale por los altavoces con la fuente
   multimedia (ASRC_MEDIA), así que al arrancar se pide esa fuente y se quita
   el silencio; al salir se vuelve a la fuente que había.
   No se usa la clase C++/MFC: se carga la DLL y se buscan sus funciones. */
/* clave de API_Register metida en el exe al compilar (herramientas/clave.py) */
#if defined(__has_include)
#if __has_include("clave.h")
#include "clave.h"
#endif
#endif
#ifndef CLAVE_N
#define CLAVE_N 0
#endif
#if CLAVE_N > 0
static unsigned claveMascara(unsigned semilla, unsigned i)
{
    unsigned x = semilla ^ ((i + 1) * 2654435761u);
    x ^= x >> 15; x *= 2246822519u; x ^= x >> 13;
    return x & 0xFF;
}
#endif
enum { ASRC_FMRADIO = 0, ASRC_AMRADIO, ASRC_CD, ASRC_MEDIA, ASRC_IPOD, ASRC_PHONE, ASRC_NAVI,
       ASRC_AUX, ASRC_DAB, ASRC_INFO, ASRC_BELL, ASRC_BLUETOOTH, ASRC_MASTER };
typedef int (*APIFN0)(void);
typedef int (*APIFN1)(int);
typedef int (*APIREG)(const WCHAR *, int);
static HMODULE g_api = NULL;
static int g_apiUsar = 1, g_apiFuente = ASRC_MEDIA, g_apiPausar = 1, g_apiRestaurar = 1;
static int g_apiFuenteAnt = -1, g_apiCambiada = 0;
static char g_apiLog[6000];
static char *g_apiNom = NULL;        /* nombres exportados, separados por \0 */
static int g_apiNNom = 0;

static void apiLog(const char *a, int n)
{
    if (strlen(g_apiLog) > sizeof(g_apiLog) - 200) return;
    cat(g_apiLog, a);
    if (n != -99999) catInt(g_apiLog, n);
}
static void apiGuarda(void) { escribeArchivo("Guinote-api5020.txt", g_apiLog, (int)strlen(g_apiLog)); }

static unsigned rd32(const unsigned char *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned)p[3] << 24); }
/* lee la tabla de exportaciones del archivo de la DLL (formato PE) */
static void apiExportaciones(const WCHAR *r)
{
    HANDLE f = CreateFileW(r, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    DWORD tam, n = 0;
    unsigned char *b;
    unsigned pe, nsec, opt, sec, exp, ex = 0, nn, an, i, k, tot = 0;
    if (f == INVALID_HANDLE_VALUE) return;
    tam = GetFileSize(f, NULL);
    if (tam == 0xFFFFFFFF || tam > 8 * 1024 * 1024 || tam < 512) { CloseHandle(f); return; }
    b = (unsigned char *)malloc(tam);
    if (b && !ReadFile(f, b, tam, &n, NULL)) n = 0;
    CloseHandle(f);
    if (!b || n != tam) { free(b); return; }
#define OFS(rva) ({ unsigned _o = 0xFFFFFFFF, _j; for (_j = 0; _j < nsec; _j++) { const unsigned char *s = b + sec + 40 * _j; \
        unsigned va = rd32(s + 12), sz = rd32(s + 8) > rd32(s + 16) ? rd32(s + 8) : rd32(s + 16); \
        if ((rva) >= va && (rva) < va + sz) { _o = (rva) - va + rd32(s + 20); break; } } _o; })
    pe = rd32(b + 0x3C);
    if (pe + 0x80 > tam || memcmp(b + pe, "PE\0\0", 4)) { free(b); return; }
    nsec = b[pe + 6] | (b[pe + 7] << 8);
    opt = pe + 24;
    sec = opt + (b[pe + 20] | (b[pe + 21] << 8));
    exp = rd32(b + opt + 96);
    if (exp) ex = OFS(exp);
    if (!exp || ex == 0xFFFFFFFF || ex + 40 > tam) { free(b); return; }
    nn = rd32(b + ex + 24);
    an = OFS(rd32(b + ex + 32));
    if (an == 0xFFFFFFFF || nn > 2000) { free(b); return; }
    for (i = 0; i < nn; i++) {
        unsigned o = an + 4 * i < tam ? OFS(rd32(b + an + 4 * i)) : 0xFFFFFFFF;
        if (o < tam) tot += (unsigned)strlen((char *)b + o) + 1;
    }
    g_apiNom = (char *)malloc(tot + 1);
    if (g_apiNom) {
        for (i = 0, k = 0; i < nn; i++) {
            unsigned o = an + 4 * i < tam ? OFS(rd32(b + an + 4 * i)) : 0xFFFFFFFF;
            if (o < tam) { strcpy(g_apiNom + k, (char *)b + o); k += (unsigned)strlen((char *)b + o) + 1; g_apiNNom++; }
        }
    }
#undef OFS
    free(b);
}
/* busca una función por su nombre, tal cual o decorado por C++ (?Nombre@@...) */
static FARPROC apiFn(const char *nombre, int *esCString)
{
    const char *real = nombre, *q;
    int i, l = (int)strlen(nombre);
    FARPROC fp;
    WCHAR w[200];
    if (esCString) *esCString = 0;
    for (i = 0, q = g_apiNom; q && i < g_apiNNom; i++, q += strlen(q) + 1) {
        const char *s = strstr(q, nombre);
        if (s && (s == q || s[-1] == '?' || s[-1] == '_') && (s[l] == 0 || s[l] == '@')) { real = q; break; }
    }
    if (esCString && (strstr(real, "CString") || strstr(real, "ATL@@"))) *esCString = 1;
#ifdef UNDER_CE
    u8a16(real, (int)strlen(real), w, 199);
    fp = GetProcAddressW(g_api, w);
#else
    (void)w;
    fp = GetProcAddress(g_api, real);
#endif
    return fp;
}
static int apiLlama0(const char *nombre)
{
    APIFN0 f = (APIFN0)apiFn(nombre, NULL);
    int r;
    apiLog(nombre, -99999);
    if (!f) { apiLog(": no está en la librería\r\n", -99999); apiGuarda(); return -9999; }
    apiGuarda();                                    /* por si se cuelga aquí */
    r = f();
    apiLog(" -> ", r); apiLog("\r\n", -99999); apiGuarda();
    return r;
}
static int apiLlama1(const char *nombre, int a)
{
    APIFN1 f = (APIFN1)apiFn(nombre, NULL);
    int r;
    apiLog(nombre, -99999); apiLog("(", a); apiLog(")", -99999);
    if (!f) { apiLog(": no está en la librería\r\n", -99999); apiGuarda(); return -9999; }
    apiGuarda();
    r = f(a);
    apiLog(" -> ", r); apiLog("\r\n", -99999); apiGuarda();
    return r;
}
static void apiArranca(void)
{
    static const WCHAR *fijas[] = { L"api5020.dll", L"\\SDMemory\\api5020.dll", L"\\SDMemory\\Apps\\Common\\api5020.dll",
        L"\\SDMemory\\Apps\\JKDLauncher\\api5020.dll", L"\\MD\\api5020.dll", L"\\MMCMemory\\Storage card\\System\\api5020.dll" };
    WCHAR r[MAX_PATH + 130];
    char t[MAX_PATH + 10];
    int i, cs = 0;
    g_apiLog[0] = 0;
    apiLog("Guiñote CE - api5020.dll\r\n", -99999);
    if (!g_apiUsar) { apiLog("api5020=0: no se usa\r\n", -99999); apiGuarda(); return; }
    ruta("api5020_guinote.dll", r); g_api = LoadLibraryW(r);
    if (!g_api) { ruta("api5020.dll", r); g_api = LoadLibraryW(r); }
    for (i = 0; !g_api && i < 6; i++) g_api = LoadLibraryW(fijas[i]);
    if (!g_api) {
        apiLog("No se encuentra api5020.dll (cópiala junto a Guinote.exe como api5020_guinote.dll)\r\n", -99999);
        apiGuarda(); return;
    }
    r[0] = 0; GetModuleFileNameW(g_api, r, MAX_PATH);
    for (i = 0; r[i] && i < MAX_PATH; i++) t[i] = r[i] < 128 ? (char)r[i] : '?';
    t[i] = 0;
    apiLog("Cargada: ", -99999); apiLog(t, -99999); apiLog("\r\n", -99999);
    apiExportaciones(r);
    apiLog("Funciones exportadas: ", g_apiNNom); apiLog("\r\n", -99999);
    {   const char *q = g_apiNom;
        for (i = 0; q && i < g_apiNNom; i++, q += strlen(q) + 1) { apiLog("  ", -99999); apiLog(q, -99999); apiLog("\r\n", -99999); }
    }
    apiGuarda();
    apiLlama0("API_Version");
    apiLlama0("API_Devel");
    {   APIREG f = (APIREG)apiFn("API_Register", &cs);
        apiLog("API_Register", -99999);
        if (!f) apiLog(": no está en la librería\r\n", -99999);
        else if (!CLAVE_N) apiLog(": este exe se compiló sin la clave, no se llama\r\n", -99999);
        else if (cs) apiLog(": pide un CString de MFC, no se llama\r\n", -99999);
        else {
            WCHAR k[80];
            int n, res, indice = 0;
            {
#if CLAVE_N > 0
                unsigned j, mi = 0;
                for (j = 0; j < CLAVE_N && j < 79; j++) k[j] = (WCHAR)(CLAVE_X[j] ^ claveMascara(CLAVE_SEMILLA, j));
                n = (int)j;
                for (j = 0; j < 4; j++) mi |= claveMascara(CLAVE_SEMILLA, 1000 + j) << (8 * j);
                indice = (int)(CLAVE_IDX ^ mi);
#else
                n = 0;
#endif
                apiLog(" [clave del exe]", -99999);
            }
            k[n] = 0;
            apiGuarda();
            res = f(k, indice);
            memset(k, 0, sizeof(k)); indice = 0;
            apiLog(" -> ", res); apiLog("\r\n", -99999);
        }
        apiGuarda();
    }
    g_apiFuenteAnt = apiLlama0("Audio_CurrentSource");
    if (g_apiFuente >= 0 && g_apiFuente != g_apiFuenteAnt) {
        if (apiLlama1("Audio_ChangeSource", g_apiFuente) > 0) g_apiCambiada = 1;
    }
    apiLlama0("Audio_IsMuted");
    apiLlama1("Audio_SetMute", 0);
    if (g_apiPausar && g_apiFuente == ASRC_MEDIA) apiLlama0("Media_Pause");
    apiLlama0("Audio_CurrentSource");
    apiLlama0("Audio_IsMuted");
}
static void apiCierra(void)
{
    if (g_api && g_apiRestaurar && g_apiCambiada && g_apiFuenteAnt >= 0 && g_apiFuenteAnt <= ASRC_MASTER) {
        apiLog("Al salir: ", -99999);
        apiLlama1("Audio_ChangeSource", g_apiFuenteAnt);
    }
}

/* idioma de la radio: LanguageID.cfg del sistema, api5020 o Windows */
#ifdef UNDER_CE
LANGID WINAPI GetUserDefaultUILanguage(void);   /* están en coredll, pero los encabezados de cegcc no siempre los declaran */
LANGID WINAPI GetSystemDefaultUILanguage(void);
#endif
static int idiomaDeLcid(unsigned lang)
{
    switch (lang & 0x3FF) {
    case 0x0A: return U_ES; case 0x09: return U_EN; case 0x0C: return U_FR; case 0x07: return U_DE;
    case 0x05: case 0x1B: return U_CS;                      /* checo, eslovaco */
    case 0x24: case 0x1A: return U_SL;                      /* esloveno, croata */
    case 0x06: case 0x14: return U_DA;                      /* danés, noruego */
    case 0x1F: return U_TR; case 0x10: return U_IT; case 0x15: return U_PL; case 0x1D: return U_SV; case 0x08: return U_EL;
    case 0x19: case 0x22: case 0x23: case 0x02: return U_RU; /* ruso, ucraniano, bielorruso, búlgaro */
    case 0x16: return U_PT; case 0x13: return U_NL;
    case 0x12: return U_EN;                                 /* coreano: inglés */
    }
    return -1;
}
#ifdef UNDER_CE
static unsigned leeLanguageCfg(const WCHAR *r)
{
    HANDLE f = CreateFileW(r, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    unsigned char b[12];
    DWORD n = 0;
    unsigned v[3];
    int i;
    if (f == INVALID_HANDLE_VALUE) return 0;
    ReadFile(f, b, 12, &n, NULL);
    CloseHandle(f);
    if (n != 12) return 0;
    for (i = 0; i < 3; i++) v[i] = b[i * 4] | (b[i * 4 + 1] << 8) | (b[i * 4 + 2] << 16) | ((unsigned)b[i * 4 + 3] << 24);
    if (v[1] != v[0] + 12 || v[2] != 12 || v[0] == 0 || v[0] > 0xFFFF) return 0;
    return v[0];
}
#endif
static int detectaIdioma(void)
{
    unsigned l[4];
    int i, k;
#ifdef UNDER_CE
    static const WCHAR *CFG[] = { L"\\MMCMemory\\System\\Data\\LISA\\LanguageID.cfg",
        L"\\MMCMemory\\Storage card\\System\\Data\\LISA\\LanguageID.cfg",
        L"\\SDMemory\\System\\Data\\LISA\\LanguageID.cfg", L"\\System\\Data\\LISA\\LanguageID.cfg" };
    for (i = 0; i < 4; i++) { unsigned lc = leeLanguageCfg(CFG[i]); if (lc && (k = idiomaDeLcid(lc)) >= 0) return k; }
#endif
    if (g_api) {    /* api5020: 0 inglés, 1 español, 2 italiano, 3 francés, 4 alemán, 5 ruso, 6 portugués, 7 checo,
                       8 danés, 9 neerlandés, 10 polaco, 11 esloveno, 12 sueco, 13 turco, 14 coreano */
        static const int MAPA[15] = { U_EN, U_ES, U_IT, U_FR, U_DE, U_RU, U_PT, U_CS, U_DA, U_NL, U_PL, U_SL, U_SV, U_TR, U_EN };
        APIFN0 f = (APIFN0)apiFn("GetLanguageID", NULL);
        if (f) { int id = f(); if (id >= 0 && id < 15) return MAPA[id]; }
    }
    l[0] = GetUserDefaultUILanguage(); l[1] = GetSystemDefaultUILanguage();
    l[2] = GetUserDefaultLangID();     l[3] = GetSystemDefaultLangID();
    for (i = 0; i < 4; i++) if ((k = idiomaDeLcid(l[i])) >= 0) return k;
    return U_ES;
}
/* el pitido de la radio en cada toque (Beep de api5020) */
typedef void (*APIBEEP)(void);
static APIBEEP g_beep = NULL;
static void pitido(void) { if (g_pitido && g_beep) g_beep(); }

static void leeConfig(void)
{
    static char t[8192];
    int n = leeArchivo("Guinote.ini", t, sizeof(t) - 1);
    char *p;
    if (n <= 0) return;
    t[n] = 0;
    p = t;
    while (*p) {
        char *fin = p;
        while (*fin && *fin != '\n') fin++;
        if (*fin) *fin++ = 0;
        while (*p == ' ' || *p == '\t') p++;
        if (*p != '#' && *p != ';') {
            char *v = strchr(p, '=');
            if (v) {
                v++;
                while (*v == ' ') v++;
                if (!strncmp(p, "volumen", 7)) { g_volumen = atoi(v); if (g_volumen < 0) g_volumen = 0; if (g_volumen > 150) g_volumen = 150; }
                else if (!strncmp(p, "audio_frecuencia", 16)) g_iniFrec = atoi(v);
                else if (!strncmp(p, "audio_canales", 13)) g_iniCan = atoi(v);
                else if (!strncmp(p, "audio_siempre", 13)) g_audioSiempre = atoi(v);
                else if (!strncmp(p, "audio_salida", 12)) g_iniSalida = (*v >= '0' && *v <= '9') ? atoi(v) : -1;
                else if (!strncmp(p, "audio_prueba", 12)) g_audioPrueba = atoi(v);
                else if (!strncmp(p, "api5020_fuente", 14)) g_apiFuente = (*v >= '0' && *v <= '9') ? atoi(v) : -1;
                else if (!strncmp(p, "api5020_pausar", 14)) g_apiPausar = atoi(v);
                else if (!strncmp(p, "api5020_restaurar", 17)) g_apiRestaurar = atoi(v);
                else if (!strncmp(p, "api5020", 7) && (p[7] == ' ' || p[7] == '=')) g_apiUsar = atoi(v);
            }
        }
        p = fin;
    }
}

static void tamano(int w, int h)
{
    if (w <= 0 || h <= 0) return;
    g_W = w; g_H = h;
    g_esc = w * 100 / 800 < h * 100 / 480 ? w * 100 / 800 : h * 100 / 480;
    if (g_esc < 50) g_esc = 50;
}

/* fondo de pantalla en memoria, RGB565 (el formato de la pantalla de la radio) */
static int creaDib(HDC dc, int w, int h)
{
    struct { BITMAPINFOHEADER h; DWORD m[3]; } bi;
    if (g_bmp && g_bmpW == w && g_bmpH == h) return 1;
    if (g_bmp) DeleteObject(g_bmp);
    memset(&bi, 0, sizeof(bi));
    bi.h.biSize = sizeof(BITMAPINFOHEADER);
    bi.h.biWidth = w; bi.h.biHeight = h;        /* de abajo arriba: lo admiten todos */
    bi.h.biPlanes = 1; bi.h.biBitCount = 16; bi.h.biCompression = BI_BITFIELDS;
    bi.m[0] = 0xF800; bi.m[1] = 0x07E0; bi.m[2] = 0x001F;
    g_bmp = CreateDIBSection(dc, (BITMAPINFO *)&bi, DIB_RGB_COLORS, &g_bits, NULL, 0);
    if (!g_bmp) { g_bits = NULL; return 0; }
    g_bmpW = w; g_bmpH = h;
    {
        int paso = ((w * 2 + 3) & ~3) / 2;
        g_px = (unsigned short *)g_bits + (h - 1) * paso;
        g_paso = -paso;
    }
    return 1;
}

static void cargaGraficos(HINSTANCE hi)
{
    HRSRC r = FindResourceW(hi, MAKEINTRESOURCEW(2), (LPCWSTR)RT_RCDATA);
    if (r) {
        HGLOBAL g = LoadResource(hi, r);
        DWORD n = SizeofResource(hi, r);
        const unsigned char *p = g ? (const unsigned char *)LockResource(g) : NULL;
        if (p && img_carga(p, (int)n)) return;
    }
    {   /* si no va dentro del .exe, junto a él */
        unsigned char *b;
        int n = leeArchivoBin("graficos.bin", &b);
        if (n > 0) img_carga(b, n);
        free(b);
    }
}

static LRESULT CALLBACK WndProc(HWND hw, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        SetTimer(hw, ID_TIMER, 40, NULL);
        return 0;
    case WM_SIZE:
        tamano(LOWORD(lp), HIWORD(lp));
        InvalidateRect(hw, NULL, FALSE);
        return 0;
    case WM_TIMER: {
        int f;
        DWORD t = ahora();
        if (ejecutaTareas()) g_sucio = 1;
        if (t - g_ultIdle > 2000) { g_ultIdle = t; checkIdle(); }
        g_tic++;
        f = firmaVisible();
        if (g_sucio || animando() || f != g_firma || (lento() && g_tic % 3 == 0)) {
            g_firma = f;
            InvalidateRect(hw, NULL, FALSE);
        }
        return 0;
    }
    case MM_WOM_DONE:
        audioHecho((WAVEHDR *)lp);
        return 0;
    case WM_APP + 2:
        vozTerminada();
        return 0;
    case WM_LBUTTONDOWN: {
        int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
        SetCapture(hw);
        pitido();
        g_apretado = 1; g_x0 = x; g_y0 = y;
        g_botPulsado = botonEn(x, y);
        InvalidateRect(hw, NULL, FALSE);
        return 0;
    }
    case WM_LBUTTONUP: {
        int x = (short)LOWORD(lp), y = (short)HIWORD(lp), b = g_botPulsado;
        ReleaseCapture();
        if (!g_apretado) return 0;
        g_apretado = 0; g_botPulsado = 0;
        /* en pantallas resistivas el dedo se mueve un poco: vale si se suelta cerca */
        if (b && (botonEn(x, y) == b || (abs(x - g_x0) < S(20) && abs(y - g_y0) < S(20)))) {
            if (b == B_SALIR) { guarda(); DestroyWindow(hw); return 0; }
            accion(b);
        }
        InvalidateRect(hw, NULL, FALSE);
        return 0;
    }
    case WM_KEYDOWN:
        if (wp >= '1' && wp <= '6' && g_ov == OV_NADA) {
            if (E.pendingCante) accion(B_OPC + (int)(wp - '1')); else accion(B_CARTA + (int)(wp - '1'));
        } else if (wp == VK_RETURN && g_ov != OV_NADA) accion(g_ov == OV_MODO ? B_MODO1 + g_modo : g_ov == OV_ABANDONAR || g_ov == OV_BORRAR ? B_NO : g_ov == OV_RANKING ? B_NO : B_OK);
        else if (wp == VK_ESCAPE || wp == VK_BACK) {
            if (g_ov == OV_AJUSTES && g_editando) { g_editando = 0; g_sucio = 1; }
            else if (g_ov == OV_REGLAS || g_ov == OV_RANKING || g_ov == OV_ABANDONAR || g_ov == OV_BORRAR || g_ov == OV_AJUSTES || g_ov == OV_MODO) accion(B_NO);
            else { guarda(); DestroyWindow(hw); return 0; }
        }
        InvalidateRect(hw, NULL, FALSE);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        RECT rc;
        HDC dc = BeginPaint(hw, &ps), mem;
        HGDIOBJ old;
        GetClientRect(hw, &rc);
        if (rc.right != g_W || rc.bottom != g_H) tamano(rc.right, rc.bottom);
        if (creaDib(dc, rc.right, rc.bottom)) {
            mem = CreateCompatibleDC(dc);
            old = SelectObject(mem, g_bmp);
            g_dc = mem;
            pinta(rc.right, rc.bottom);
            BitBlt(dc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
            SelectObject(mem, old);
            DeleteDC(mem);
        }
        g_sucio = 0;
        EndPaint(hw, &ps);
        return 0;
    }
    case WM_DESTROY:
        KillTimer(hw, ID_TIMER);
        paraVoz();
        audioCierra();
        apiCierra();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hw, msg, wp, lp);
}

#ifdef UNDER_CE
int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPWSTR cmd, int show)
#else
int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE hPrev, LPWSTR cmd, int show)
#endif
{
    WNDCLASSW wc;
    MSG msg;
    HWND prev;
    int W = GetSystemMetrics(SM_CXSCREEN), H = GetSystemMetrics(SM_CYSCREEN);
    (void)hPrev; (void)cmd;
    prev = FindWindowW(L"GuinoteCE", NULL);
    if (prev) { SetForegroundWindow(prev); return 0; }
    g_semilla = GetTickCount();
    leeConfig();
    cargaGraficos(hInst);
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(1));   /* icono de app/guinote.rc */
    wc.lpszClassName = L"GuinoteCE";
    RegisterClassW(&wc);
#ifndef UNDER_CE
    {   /* en el PC: ventana del tamaño de una radio de 7" para probar */
        RECT r; r.left = 0; r.top = 0; r.right = 800; r.bottom = 480;
        (void)W; (void)H;
        AdjustWindowRect(&r, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);
        g_hwnd = CreateWindowExW(0, L"GuinoteCE", L"Gui\x00F1ote de Sobremesa",
                                 WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_VISIBLE,
                                 CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
                                 NULL, NULL, hInst, NULL);
    }
#else
    g_hwnd = CreateWindowExW(WS_EX_TOPMOST, L"GuinoteCE", L"Gui\x00F1ote", WS_POPUP | WS_VISIBLE,
                             0, 0, W, H, NULL, NULL, hInst, NULL);
#endif
    if (!g_hwnd) return 1;
    apiArranca();
    if (g_api) g_beep = (APIBEEP)apiFn("Beep", NULL);
    g_uiAuto = detectaIdioma();
    leeAjustes();
    if (!cargaDatos()) { newGame(1, g_modo); g_ov = OV_MODO; }   /* al empezar, se elige modo */
    if (g_audioSiempre && !g_mudo) audioArranca();
    if (g_audioPrueba) later(pruebaSalida, 0, 1500);
    ShowWindow(g_hwnd, show);
    UpdateWindow(g_hwnd);
    while (GetMessageW(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
#endif
