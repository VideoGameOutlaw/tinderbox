/* Pattern matching (XCU 2.13) and pathname expansion. Patterns arrive with
 * quoted characters escaped by a backslash. */
#include "tb.h"

#include <ctype.h>
#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static int class_match(const char *name, size_t n, int c) {
#define CLS(s, f) if (n == sizeof(s) - 1 && memcmp(name, s, n) == 0) return f(c) != 0
    CLS("alpha", isalpha); CLS("digit", isdigit); CLS("alnum", isalnum); CLS("upper", isupper);
    CLS("lower", islower); CLS("space", isspace); CLS("blank", isblank); CLS("punct", ispunct);
    CLS("print", isprint); CLS("graph", isgraph); CLS("cntrl", iscntrl); CLS("xdigit", isxdigit);
#undef CLS
    return -1;
}

/* Match one bracket expression starting at p (just after '['). Returns
 * a pointer past the closing ']' and stores the result in *ok, or NULL when
 * the bracket is not well formed (then '[' is an ordinary character). */
static const char *bracket(const char *p, int c, int *ok) {
    int neg = 0, matched = 0;
    if (*p == '!' || *p == '^') { neg = 1; p++; }
    const char *start = p;
    while (*p && (*p != ']' || p == start)) {
        int lo;
        if (p[0] == '[' && p[1] == ':') {
            const char *e = strstr(p + 2, ":]");
            if (!e) return NULL;
            int r = class_match(p + 2, (size_t)(e - p - 2), (unsigned char)c);
            if (r < 0) return NULL;
            if (r) matched = 1;
            p = e + 2;
            continue;
        }
        if ((p[0] == '[' && (p[1] == '.' || p[1] == '='))) {
            char kind = p[1];
            if (!p[2] || p[3] != kind || p[4] != ']') return NULL;
            lo = (unsigned char)p[2];
            p += 5;
        } else if (*p == '\\' && p[1]) {
            lo = (unsigned char)p[1];
            p += 2;
        } else {
            lo = (unsigned char)*p++;
        }
        int hi = lo;
        if (p[0] == '-' && p[1] && p[1] != ']') {
            p++;
            if (*p == '\\' && p[1]) { hi = (unsigned char)p[1]; p += 2; }
            else if (p[0] == '[' && p[1] == '.' && p[2] && p[3] == '.' && p[4] == ']') { hi = (unsigned char)p[2]; p += 5; }
            else hi = (unsigned char)*p++;
        }
        if (c >= lo && c <= hi) matched = 1;
    }
    if (*p != ']') return NULL;
    *ok = matched != neg;
    return p + 1;
}

/* Does the single pattern element at *pp match character c? Advances *pp. */
static int match_one(const char **pp, int c, int pathname) {
    const char *p = *pp;
    if (*p == '?') { *pp = p + 1; return !(pathname && c == '/'); }
    if (*p == '[') {
        int ok;
        const char *e = bracket(p + 1, c, &ok);
        if (e) { *pp = e; return ok && !(pathname && c == '/'); }
        *pp = p + 1;
        return c == '[';
    }
    if (*p == '\\' && p[1]) { *pp = p + 2; return (unsigned char)p[1] == c; }
    *pp = p + 1;
    return (unsigned char)*p == c;
}

int pmatch(const char *p, const char *s, int pathname) {
    const char *star_p = NULL, *star_s = NULL;
    while (*s) {
        if (*p == '*') {
            while (*p == '*') p++;
            star_p = p;
            star_s = s;
            continue;
        }
        if (*p) {
            const char *q = p;
            if (match_one(&q, (unsigned char)*s, pathname)) { p = q; s++; continue; }
        }
        if (star_p && !(pathname && *star_s == '/')) {
            p = star_p;
            s = ++star_s;
            continue;
        }
        return 0;
    }
    while (*p == '*') p++;
    return *p == 0;
}

int has_glob_meta(const char *p) {
    for (; *p; p++) {
        if (*p == '\\' && p[1]) { p++; continue; }
        if (*p == '*' || *p == '?') return 1;
        if (*p == '[') {
            int ok;
            if (bracket(p + 1, 'a', &ok)) return 1;
        }
    }
    return 0;
}

size_t pmatch_prefix(const char *pat, const char *str, int longest) {
    size_t n = strlen(str);
    char *buf = xstrdup(str);
    size_t found = (size_t)-1;
    for (size_t k = 0; k <= n; k++) {
        size_t i = longest ? n - k : k;
        char save = buf[i];
        buf[i] = 0;
        int m = pmatch(pat, buf, 0);
        buf[i] = save;
        if (m) { found = i; break; }
    }
    free(buf);
    return found;
}

size_t pmatch_suffix(const char *pat, const char *str, int longest) {
    size_t n = strlen(str);
    for (size_t k = 0; k <= n; k++) {
        size_t i = longest ? k : n - k;
        if (pmatch(pat, str + i, 0)) return n - i;
    }
    return (size_t)-1;
}

static void unescape_into(Str *b, const char *p, size_t n) {
    for (size_t i = 0; i < n; i++) {
        if (p[i] == '\\' && i + 1 < n) i++;
        str_putc(b, p[i]);
    }
}

static int cmp_str(const void *a, const void *b) {
    return strcmp(*(char *const *)a, *(char *const *)b);
}

static void glob_rec(Str *prefix, const char *rest, StrVec *out) {
    if (!*rest) {
        struct stat st;
        const char *path = prefix->len ? prefix->s : ".";
        int r = prefix->len && prefix->s[prefix->len - 1] == '/' ? stat(path, &st) : lstat(path, &st);
        if (r == 0) sv_push(out, xstrdup(prefix->s));
        return;
    }
    const char *slash = rest;
    while (*slash && *slash != '/') { if (*slash == '\\' && slash[1]) slash++; slash++; }
    size_t clen = (size_t)(slash - rest);
    char *comp = xstrndup(rest, clen);
    const char *after = *slash ? slash + 1 : slash;
    size_t keep = prefix->len;
    if (!has_glob_meta(comp)) {
        unescape_into(prefix, comp, clen);
        if (*slash) str_putc(prefix, '/');
        while (*after == '/') { str_putc(prefix, '/'); after++; }
        glob_rec(prefix, after, out);
        prefix->len = keep;
        if (prefix->s) prefix->s[keep] = 0;
        free(comp);
        return;
    }
    DIR *d = opendir(prefix->len ? prefix->s : ".");
    if (!d) { free(comp); return; }
    StrVec names = {0};
    struct dirent *e;
    int dot_ok = comp[0] == '.' || (comp[0] == '\\' && comp[1] == '.');
    while ((e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.' && !dot_ok) continue;
        if (pmatch(comp, e->d_name, 1)) sv_push(&names, xstrdup(e->d_name));
    }
    closedir(d);
    if (names.n) qsort(names.v, (size_t)names.n, sizeof(char *), cmp_str);
    for (int i = 0; i < names.n; i++) {
        str_puts(prefix, names.v[i]);
        if (*slash) {
            str_putc(prefix, '/');
            const char *a = after;
            while (*a == '/') { str_putc(prefix, '/'); a++; }
            glob_rec(prefix, a, out);
        } else {
            sv_push(out, xstrdup(prefix->s));
        }
        prefix->len = keep;
        if (prefix->s) prefix->s[keep] = 0;
    }
    sv_free(&names);
    free(comp);
}

int glob_expand(const char *pat, StrVec *out) {
    int before = out->n;
    Str prefix;
    str_init(&prefix);
    const char *p = pat;
    if (*p == '/') { while (*p == '/') { str_putc(&prefix, '/'); p++; } }
    glob_rec(&prefix, p, out);
    str_free(&prefix);
    int n = out->n - before;
    if (n > 1) qsort(out->v + before, (size_t)n, sizeof(char *), cmp_str);
    return n;
}
