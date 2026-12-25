/* Tema escuro monocromático para o Flash Studio, via LD_PRELOAD.
 * Nada é gravado no executável: as funções de cor são desviadas na memória. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <link.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include <wchar.h>
#include "enderecos.h"

typedef struct { void *vt, *ref; } Obj;            /* wxColour, wxBrush e wxPen */
typedef enum { FUNDO, TEXTO, LINHA } Uso;
static uintptr_t base;
#define FN(ret, a, ...) ((ret (*)(__VA_ARGS__))(base + (a)))

/* ---------- regra de cor ---------- */
static int muda(Uso uso, int *r, int *g, int *b)
{
    int R = *r, G = *g, B = *b;
    int mx = R > G ? (R > B ? R : B) : (G > B ? G : B);
    int mn = R < G ? (R < B ? R : B) : (G < B ? G : B);
    int c = mx - mn, l = (mx + mn) / 2, v;
    int frio = c > 0 && mx != R && B * 10 >= G * 8;  /* azul e verde-azulado */
    if (c > 40 && !(frio && R <= B)) return 0;       /* status, avisos, laranja */
    if (c > 40) v = uso == FUNDO ? (l > 200 ? 0x3a : 0x55) : uso == TEXTO ? 0xdc : 0xa0;
    else if (uso == TEXTO) v = l < 128 ? 0xe8 - l * 0xa8 / 255 : l;
    else if (l < 128) v = c ? l * 85 / 100 : l;
    else if (uso == LINHA) v = 0x48;
    else if (c > 12) v = 0x3a;
    else v = l >= 248 ? 0x26 : l >= 230 ? 0x1b : l >= 204 ? 0x33 : l >= 150 ? 0x45 : 0x55;
    if (v == R && v == G && v == B) return 0;
    *r = *g = *b = v;
    return 1;
}

static int preserva(void *ret)
{
    uintptr_t a = (uintptr_t)ret - base;
    int lo = 0, hi = sizeof SKIP / sizeof *SKIP - 1;
    while (lo <= hi) {
        int m = (lo + hi) / 2;
        if (a < SKIP[m][0]) hi = m - 1;
        else if (a >= SKIP[m][1]) lo = m + 1;
        else return 1;
    }
    return 0;
}

static int cor(Uso uso, const Obj *in, Obj *out)
{
    if (!in || !in->ref) return 0;
    int r = FN(uint8_t, A_COL_R, const Obj *)(in), g = FN(uint8_t, A_COL_G, const Obj *)(in),
        b = FN(uint8_t, A_COL_B, const Obj *)(in), a = FN(uint8_t, A_COL_A, const Obj *)(in);
    if (!a || !muda(uso, &r, &g, &b)) return 0;
    out->vt = (void *)(base + A_COL_VT + 16);
    out->ref = NULL;
    FN(void, A_COL_INIT, Obj *, int, int, int, int)(out, r, g, b, a);
    return 1;
}
static void solta(Obj *o) { FN(void, A_OBJ_UNREF, Obj *)(o); }

/* ---------- desvios ---------- */
static int (*o_setbg)(void *, const Obj *), (*o_setfg)(void *, const Obj *);
static void (*o_brush)(void *, const Obj *), (*o_pen)(void *, const Obj *),
            (*o_dcbg)(void *, const Obj *), (*o_text)(void *, const Obj *);
static void *(*o_nsvg)(char *, const char *, float);
static void (*o_u32)(int, unsigned), (*o_vec)(int, const float *);

static int h_setbg(void *w, const Obj *c)
{
    Obj n;
    if (preserva(__builtin_return_address(0)) || !cor(FUNDO, c, &n)) return o_setbg(w, c);
    int r = o_setbg(w, &n); solta(&n); return r & 0xff;
}
static int h_setfg(void *w, const Obj *c)
{
    Obj n;
    if (!cor(TEXTO, c, &n)) return o_setfg(w, c);
    int r = o_setfg(w, &n); solta(&n); return r & 0xff;
}
static void h_text(void *dc, const Obj *c)
{
    Obj n;
    if (!cor(TEXTO, c, &n)) { o_text(dc, c); return; }
    o_text(dc, &n); solta(&n);
}
static void ferramenta(void (*orig)(void *, const Obj *), void *dc, const Obj *t, Uso uso, int pen, void *ret)
{
    Obj c = {0}, n, copia;
    if (!t || !t->ref || preserva(ret) ||
        FN(int, pen ? A_PEN_STYLE : A_BR_STYLE, const Obj *)(t) != 100) { orig(dc, t); return; }
    FN(void *, pen ? A_PEN_GET : A_BR_GET, Obj *, const Obj *)(&c, t);
    int ok = cor(uso, &c, &n);
    solta(&c);
    if (!ok) { orig(dc, t); return; }
    copia.vt = (void *)(base + (pen ? A_PEN_VT : A_BR_VT) + 16);
    copia.ref = NULL;
    FN(void, A_OBJ_REF, Obj *, const Obj *)(&copia, t);
    FN(void, pen ? A_PEN_SET : A_BR_SET, Obj *, const Obj *)(&copia, &n);
    orig(dc, &copia);
    solta(&copia); solta(&n);
}
static void h_brush(void *d, const Obj *b) { ferramenta(o_brush, d, b, FUNDO, 0, __builtin_return_address(0)); }
static void h_dcbg(void *d, const Obj *b) { ferramenta(o_dcbg, d, b, FUNDO, 0, __builtin_return_address(0)); }
static void h_pen(void *d, const Obj *p) { ferramenta(o_pen, d, p, LINHA, 1, __builtin_return_address(0)); }

/* Ícones. Só preto: vira claro. Fundo claro com desenho escuro: inverte os dois.
 * Cor de destaque: cinza médio, para o desenho branco por cima aparecer. */
static void *h_nsvg(char *txt, const char *un, float dpi)
{
    int inverte = 0;
    for (int passo = 0, claro = 0; passo < 2; passo++) {
        for (char *p = txt; (p = strchr(p, '#')); p++) {
            unsigned v;
            if (strspn(p + 1, "0123456789abcdefABCDEF") != 6 || sscanf(p + 1, "%6x", &v) != 1) continue;
            int r = v >> 16, g = v >> 8 & 255, b = v & 255;
            int mx = r > g ? (r > b ? r : b) : (g > b ? g : b), mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
            int neutro = mx - mn <= 40, l = (mx + mn) / 2;
            if (!passo) {
                if (!neutro) continue;
                if (!claro) claro = l > 200 ? 1 : -1;       /* a primeira cor é o fundo */
                else if (claro == 1 && l < 128) inverte = 1;
                else if (claro == -1 && l > 170) inverte = -1; /* já é ícone escuro */
                continue;
            }
            if (neutro && inverte == -1) continue;
            if (neutro && inverte == 1 && l > 200) r = g = b = l > 245 ? 0x3a : 0x4a;
            else if (!muda(TEXTO, &r, &g, &b)) continue;
            else if (!neutro) r = g = b = 0x80;
            char h[8]; snprintf(h, sizeof h, "%02X%02X%02X", r & 255, g & 255, b & 255);
            memcpy(p + 1, h, 6);
        }
    }
    return o_nsvg(txt, un, dpi);
}

static Uso uso_im(int i) { return i <= 1 ? TEXTO : (i == 5 || i == 18) ? LINHA : FUNDO; }
static void h_u32(int i, unsigned c)
{
    int r = c & 255, g = c >> 8 & 255, b = c >> 16 & 255;
    if (muda(uso_im(i), &r, &g, &b)) c = (c & 0xff000000u) | b << 16 | g << 8 | r;
    o_u32(i, c);
}
static int muda_f(Uso u, const float *in, float *out)
{
    int r = in[0] * 255 + .5f, g = in[1] * 255 + .5f, b = in[2] * 255 + .5f;
    int ok = muda(u, &r, &g, &b);
    out[0] = r / 255.f; out[1] = g / 255.f; out[2] = b / 255.f; out[3] = in[3];
    return ok;
}
static void h_vec(int i, const float *c)
{
    float n[4];
    o_vec(i, muda_f(uso_im(i), c, n) ? n : c);
}

/* Sliders do Preview: só o verde exato da marca, para não mexer em cor de filamento. */
static unsigned marca(unsigned c) { return (c & 0xffffff) == 0x889600 ? (c & 0xff000000u) | 0x8a8a8a : c; }
static void (*o_rect)(void *, const void *, const void *, unsigned, float, int);
static void (*o_circ)(void *, const void *, float, unsigned, int);
static void h_rect(void *d, const void *a, const void *b, unsigned c, float x, int f) { o_rect(d, a, b, marca(c), x, f); }
static void h_circ(void *d, const void *p, float x, unsigned c, int n) { o_circ(d, p, x, marca(c), n); }

/* Fundo da barra 3D: é um PNG azulado, vira cinza ao carregar. */
static int (*o_img)(void *, wchar_t *const *, int, int);
static int h_img(void *img, wchar_t *const *nome, int tipo, int i)
{
    int ok = o_img(img, nome, tipo, i) & 0xff;
    if (ok && wcsstr(*nome, L"toolbar_background_dark")) {
        uint8_t *p = FN(uint8_t *, A_IMG_DATA, void *)(img);
        long n = (long)FN(int, A_IMG_W, void *)(img) * FN(int, A_IMG_H, void *)(img);
        for (; p && n-- > 0; p += 3) p[0] = p[1] = p[2] = (p[0] + p[1] + p[2]) / 4;
    }
    return ok;
}

/* ---------- páginas web ---------- */
/* Páginas do programa já têm modo escuro: só perdem a cor. */
static const char CSS_LOCAL[] = "html{filter:grayscale(1) brightness(.85)}";
/* Páginas online são claras: inverte tudo e desinverte as fotos. */
static const char CSS_ONLINE[] =
    "html{background:#fff!important;filter:invert(.9) hue-rotate(180deg)!important}"
    "img,video,canvas,iframe,[style*='background-image']{filter:invert(1) hue-rotate(180deg)!important}"
    "svg,button,i,input,:is(a,span,div,li):not(:has(img:not([src*='.svg'],[src^='data:']),video,canvas,iframe,[style*='background-image'])){filter:grayscale(1)}"
    "button img,img[src*='.svg'],img[src^='data:']{filter:grayscale(1)!important}";
void webkit_web_view_load_uri(void *view, const char *uri)
{
    static void (*orig)(void *, const char *);
    static void *(*ucm)(void *);
    static void *(*novo)(const char *, int, int, const char *const *, const char *const *);
    static void (*add)(void *, void *), (*rm)(void *), (*unref)(void *);
    if (!orig) {
        orig = dlsym(RTLD_NEXT, "webkit_web_view_load_uri");
        ucm = dlsym(RTLD_NEXT, "webkit_web_view_get_user_content_manager");
        novo = dlsym(RTLD_NEXT, "webkit_user_style_sheet_new");
        add = dlsym(RTLD_NEXT, "webkit_user_content_manager_add_style_sheet");
        rm = dlsym(RTLD_NEXT, "webkit_user_content_manager_remove_all_style_sheets");
        unref = dlsym(RTLD_NEXT, "webkit_user_style_sheet_unref");
    }
    if (base && ucm && novo && add && rm && unref) {
        static const char *const local[] = {"file:///*", NULL}, *const online[] = {"http://*/*", "https://*/*", NULL};
        void *m = ucm(view), *a = novo(CSS_LOCAL, 1, 0, local, NULL), *b = novo(CSS_ONLINE, 1, 0, online, NULL);
        rm(m); add(m, a); add(m, b); unref(a); unref(b);
    }
    if (getenv("TEMA_DEBUG")) fprintf(stderr, "tema: web %s\n", uri);
    orig(view, uri);
}

/* ---------- instalação ---------- */
static uint8_t *tramp;
static void salto(uint8_t *de, const void *para)
{
    de[0] = 0xff; de[1] = 0x25; memset(de + 2, 0, 4);
    memcpy(de + 6, &para, 8);
}
/* n: bytes do prólogo (instruções inteiras, sem endereço relativo) */
static void *desvia(uintptr_t a, void *novo, int n)
{
    uint8_t *f = (uint8_t *)(base + a), *t = tramp;
    static const uint8_t endbr[4] = {0xf3, 0x0f, 0x1e, 0xfa};
    if (memcmp(f, endbr, 4)) { fprintf(stderr, "tema: prólogo inesperado em %lx\n", a); return NULL; }
    memcpy(t, f, n); salto(t + n, f + n);
    uint8_t *h = t + 32; salto(h, novo);
    tramp += 64;
    uintptr_t pg = (uintptr_t)f & ~4095UL;
    if (mprotect((void *)pg, 8192, PROT_READ | PROT_WRITE | PROT_EXEC)) return NULL;
    int32_t rel = (int32_t)(h - (f + 5));
    f[0] = 0xe9; memcpy(f + 1, &rel, 4); memset(f + 5, 0x90, n - 5);
    mprotect((void *)pg, 8192, PROT_READ | PROT_EXEC);
    return t;
}
static int acha(struct dl_phdr_info *i, size_t s, void *d)
{
    (void)s; (void)d;
    for (int k = 0; k < i->dlpi_phnum; k++) {
        if (i->dlpi_phdr[k].p_type != PT_NOTE) continue;
        const char *p = (char *)i->dlpi_addr + i->dlpi_phdr[k].p_vaddr, *e = p + i->dlpi_phdr[k].p_memsz;
        while (p + sizeof(ElfW(Nhdr)) <= e) {
            const ElfW(Nhdr) *n = (void *)p;
            const uint8_t *desc = (void *)(p + sizeof *n + ((n->n_namesz + 3) & ~3u));
            if (n->n_type == NT_GNU_BUILD_ID) {
                char h[80] = ""; for (unsigned q = 0; q < n->n_descsz && q < 32; q++) sprintf(h + q * 2, "%02x", desc[q]);
                if (!strcmp(h, BUILD_ID)) base = i->dlpi_addr;
            }
            p = (char *)desc + ((n->n_descsz + 3) & ~3u);
        }
    }
    return 1; /* só o executável principal */
}
static void instala(void)
{
    dl_iterate_phdr(acha, NULL);
    if (!base) return;
    for (uintptr_t d = 0x10000000; d < 0x70000000 && !tramp; d += 0x1000000) {
        void *p = mmap((void *)((base & ~4095UL) - d), 4096, PROT_READ | PROT_WRITE | PROT_EXEC,
                       MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
        if (p != MAP_FAILED) tramp = p;
    }
    if (!tramp) { fprintf(stderr, "tema: sem memória próxima\n"); base = 0; return; }
#define D(o, a, h, n) do { *(void **)&o = (void *)0; void *t_ = desvia(a, h, n); *(void **)&o = t_; } while (0)
    D(o_setbg, A_WIN_SETBG, h_setbg, 5);
    D(o_setfg, A_WIN_SETFG, h_setfg, 5);
    D(o_brush, A_DC_BRUSH, h_brush, 5);
    D(o_pen, A_DC_PEN, h_pen, 5);
    D(o_dcbg, A_DC_BG, h_dcbg, 11);
    D(o_text, A_DC_TEXT, h_text, 6);
    D(o_nsvg, A_NSVG, h_nsvg, 6);
    D(o_u32, A_IM_U32, h_u32, 6);
    D(o_vec, A_IM_VEC, h_vec, 6);
    D(o_rect, A_IM_RECT, h_rect, 10);
    D(o_circ, A_IM_CIRC, h_circ, 10);
    D(o_img, A_IMG_LOAD, h_img, 6);
    for (size_t i = 0; i < sizeof IM_COLS / sizeof *IM_COLS; i++) {
        float *c = (float *)(base + IM_COLS[i]); muda_f(FUNDO, c, c);
    }
    float *bg = (float *)(base + A_BG3D);
    bg[0] = bg[1] = bg[2] = 0x20 / 255.f;
}

static int (*main_real)(int, char **, char **);
static int main_tema(int c, char **v, char **e) { instala(); if (base) unsetenv("LD_PRELOAD"); return main_real(c, v, e); }
int __libc_start_main(int (*m)(int, char **, char **), int c, char **v, void (*i)(void), void (*f)(void), void (*r)(void), void *s)
{
    int (*orig)(int (*)(int, char **, char **), int, char **, void (*)(void), void (*)(void), void (*)(void), void *) = dlsym(RTLD_NEXT, "__libc_start_main");
    main_real = m;
    return orig(main_tema, c, v, i, f, r, s);
}
