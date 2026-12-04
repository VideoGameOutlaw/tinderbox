/* printf and echo. Output is collected in a buffer and written with one
 * write(2), so builtins never use stdio. */
#include "tb.h"

#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Process one backslash escape at *pp (pointing after the backslash).
 * Returns 1 if output should stop (\c). */
static int escape(const char **pp, Str *b, int in_b) {
    const char *p = *pp;
    char c = *p;
    int stop = 0;
    switch (c) {
    case 'a': str_putc(b, '\a'); p++; break;
    case 'b': str_putc(b, '\b'); p++; break;
    case 'f': str_putc(b, '\f'); p++; break;
    case 'n': str_putc(b, '\n'); p++; break;
    case 'r': str_putc(b, '\r'); p++; break;
    case 't': str_putc(b, '\t'); p++; break;
    case 'v': str_putc(b, '\v'); p++; break;
    case '\\': str_putc(b, '\\'); p++; break;
    case 'c': if (in_b) { stop = 1; p++; break; } str_putc(b, '\\'); break;
    case '0': case '1': case '2': case '3': case '4': case '5': case '6': case '7': {
        int v = 0, k = 0, max = 3;
        if (in_b && c == '0') { p++; }
        else if (!in_b) {}
        while (k < max && *p >= '0' && *p <= '7') { v = v * 8 + (*p - '0'); p++; k++; }
        str_putc(b, v & 255);
        break;
    }
    case 0: str_putc(b, '\\'); break;
    default: str_putc(b, '\\'); str_putc(b, c); p++; break;
    }
    *pp = p;
    return stop;
}

static int numarg(const char *s, intmax_t *out, int *bad) {
    if (s[0] == '\'' || s[0] == '"') { *out = (unsigned char)s[1]; return 1; }
    char *end;
    errno = 0;
    intmax_t v = strtoimax(s, &end, 0);
    if (end == s || *end || errno) {
        if (end == s || *end) sh_warn("printf: %s: invalid number", s);
        else sh_warn("printf: %s: %s", s, strerror(errno));
        *bad = 1;
    }
    *out = v;
    return 1;
}

int bi_printf(int argc, char **argv) {
    if (argc < 2) { sh_warn("printf: usage: printf format [arguments]"); return 2; }
    int ai = 2, bad = 0, stop = 0;
    const char *fmt = argv[1];
    if (!strcmp(fmt, "--")) { if (argc < 3) return 0; fmt = argv[2]; ai = 3; }
    Str b;
    str_init(&b);
    int first_ai = ai;
    do {
        int used = 0;
        for (const char *p = fmt; *p && !stop;) {
            if (*p == '\\') { p++; escape(&p, &b, 0); continue; }
            if (*p != '%') { str_putc(&b, *p++); continue; }
            p++;
            if (*p == '%') { str_putc(&b, '%'); p++; continue; }
            char spec[64];
            size_t sl = 0;
            spec[sl++] = '%';
            while (*p && strchr("-+ #0", *p) && sl < 40) spec[sl++] = *p++;
            int width = -1, prec = -1, have_w = 0, have_p = 0;
            if (*p == '*') {
                intmax_t v = 0;
                if (ai < argc) { numarg(argv[ai++], &v, &bad); used = 1; }
                width = (int)v; have_w = 1; p++;
            } else {
                while (*p >= '0' && *p <= '9' && sl < 50) spec[sl++] = *p++;
            }
            if (*p == '.') {
                spec[sl++] = *p++;
                if (*p == '*') {
                    intmax_t v = 0;
                    if (ai < argc) { numarg(argv[ai++], &v, &bad); used = 1; }
                    prec = (int)v; have_p = 1; p++;
                } else {
                    while (*p >= '0' && *p <= '9' && sl < 58) spec[sl++] = *p++;
                }
            }
            char conv = *p;
            if (!conv) { str_putn(&b, spec, sl); break; }
            p++;
            const char *arg = ai < argc ? argv[ai] : NULL;
            if (arg) { ai++; used = 1; }
            /* Rebuild the format with '*' values substituted. */
            Str f;
            str_init(&f);
            str_putn(&f, spec, sl);
            if (have_w) {
                char wb[24];
                snprintf(wb, sizeof wb, "%d", width);
                str_free(&f);
                size_t k = 0;
                while (k < sl && spec[k] != '.') str_putc(&f, spec[k++]);
                str_puts(&f, wb);
                while (k < sl) str_putc(&f, spec[k++]);
            }
            if (have_p) { char pb[24]; snprintf(pb, sizeof pb, "%d", prec); str_puts(&f, pb); }
            switch (conv) {
            case 'd': case 'i': {
                intmax_t v = 0;
                if (arg) numarg(arg, &v, &bad);
                str_puts(&f, "jd");
                str_printf(&b, f.s, v);
                break;
            }
            case 'o': case 'u': case 'x': case 'X': {
                intmax_t v = 0;
                if (arg) numarg(arg, &v, &bad);
                char cs[3] = {'j', conv, 0};
                str_puts(&f, cs);
                str_printf(&b, f.s, (uintmax_t)v);
                break;
            }
            case 'e': case 'E': case 'f': case 'F': case 'g': case 'G': {
                double d = 0;
                if (arg) {
                    char *end;
                    d = strtod(arg, &end);
                    if (end == arg || *end) { sh_warn("printf: %s: invalid number", arg); bad = 1; }
                }
                str_putc(&f, conv);
                str_printf(&b, f.s, d);
                break;
            }
            case 'c':
            {
                char cb[2] = {arg ? arg[0] : 0, 0};
                str_putc(&f, 's');
                str_printf(&b, f.s, cb);
                break;
            }
            case 's':
                str_putc(&f, 's');
                str_printf(&b, f.s, arg ? arg : "");
                break;
            case 'b': {
                Str e;
                str_init(&e);
                const char *q = arg ? arg : "";
                while (*q) {
                    if (*q == '\\') { q++; if (escape(&q, &e, 1)) { stop = 1; break; } }
                    else str_putc(&e, *q++);
                }
                str_putc(&f, 's');
                str_printf(&b, f.s, e.s ? e.s : "");
                str_free(&e);
                break;
            }
            default:
                sh_warn("printf: %%%c: invalid directive", conv);
                str_free(&f);
                fd_write_all(1, b.s ? b.s : "", b.len);
                str_free(&b);
                return 1;
            }
            str_free(&f);
        }
        if (!used) break;
    } while (ai < argc && ai > first_ai && !stop);
    if (b.len) fd_write_all(1, b.s, b.len);
    str_free(&b);
    return bad ? 1 : 0;
}

int bi_echo(int argc, char **argv) {
    int i = 1, nl = 1;
    if (i < argc && !strcmp(argv[i], "-n")) { nl = 0; i++; }
    Str b;
    str_init(&b);
    int stop = 0, first = 1;
    for (; i < argc && !stop; i++) {
        if (!first) str_putc(&b, ' ');
        first = 0;
        for (const char *p = argv[i]; *p;) {
            if (*p == '\\') { p++; if (escape(&p, &b, 1)) { stop = 1; nl = 0; break; } }
            else str_putc(&b, *p++);
        }
    }
    if (nl) str_putc(&b, '\n');
    if (b.len) fd_write_all(1, b.s, b.len);
    str_free(&b);
    return 0;
}
