/* test and [ (XCU test): the argument-count rules for up to four
 * arguments, then a precedence parser with -a, -o, ! and parentheses. */
#include "tb.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

typedef struct { char **v; int n, i, err, depth; } TP;

static int is_unary(const char *s) {
    return s[0] == '-' && s[1] && !s[2] && strchr("bcdefghkLnprSstuwxz", s[1]);
}

static int is_binary(const char *s) {
    static const char *ops[] = {"=", "!=", "<", ">", "-eq", "-ne", "-gt", "-ge", "-lt", "-le", "-nt", "-ot", "-ef", NULL};
    for (int i = 0; ops[i]; i++) if (!strcmp(s, ops[i])) return 1;
    return 0;
}

static int to_int(TP *p, const char *s, long long *out) {
    const char *q = s;
    while (*q == ' ' || *q == '\t') q++;
    char *end;
    errno = 0;
    long long v = strtoll(q, &end, 10);
    while (*end == ' ' || *end == '\t') end++;
    if (end == q || *end || errno) {
        sh_warn("test: %s: integer expression expected", s);
        p->err = 1;
        return 0;
    }
    *out = v;
    return 1;
}

static int unary(TP *p, const char *op, const char *a) {
    struct stat st;
    switch (op[1]) {
    case 'n': return *a != 0;
    case 'z': return *a == 0;
    case 't': {
        long long fd;
        if (!to_int(p, a, &fd)) return 0;
        return isatty((int)fd);
    }
    case 'h': case 'L': return lstat(a, &st) == 0 && S_ISLNK(st.st_mode);
    case 'r': return access(a, R_OK) == 0;
    case 'w': return access(a, W_OK) == 0;
    case 'x': return access(a, X_OK) == 0;
    default: break;
    }
    if (stat(a, &st) != 0) return 0;
    switch (op[1]) {
    case 'b': return S_ISBLK(st.st_mode);
    case 'c': return S_ISCHR(st.st_mode);
    case 'd': return S_ISDIR(st.st_mode);
    case 'e': return 1;
    case 'f': return S_ISREG(st.st_mode);
    case 'g': return (st.st_mode & S_ISGID) != 0;
    case 'p': return S_ISFIFO(st.st_mode);
    case 'S': return S_ISSOCK(st.st_mode);
    case 's': return st.st_size > 0;
    case 'u': return (st.st_mode & S_ISUID) != 0;
    case 'k': return (st.st_mode & 01000) != 0;
    default: return 0;
    }
}

static int binary(TP *p, const char *a, const char *op, const char *b) {
    if (!strcmp(op, "=")) return strcmp(a, b) == 0;
    if (!strcmp(op, "!=")) return strcmp(a, b) != 0;
    if (!strcmp(op, "<")) return strcmp(a, b) < 0;
    if (!strcmp(op, ">")) return strcmp(a, b) > 0;
    if (op[1] == 'n' && op[2] == 't') {
        struct stat x, y;
        if (stat(a, &x) != 0) return 0;
        if (stat(b, &y) != 0) return 1;
        return x.st_mtime > y.st_mtime;
    }
    if (op[1] == 'o' && op[2] == 't') {
        struct stat x, y;
        if (stat(b, &y) != 0) return 0;
        if (stat(a, &x) != 0) return 1;
        return x.st_mtime < y.st_mtime;
    }
    if (op[1] == 'e' && op[2] == 'f') {
        struct stat x, y;
        return stat(a, &x) == 0 && stat(b, &y) == 0 && x.st_dev == y.st_dev && x.st_ino == y.st_ino;
    }
    long long x, y;
    if (!to_int(p, a, &x) || !to_int(p, b, &y)) return 0;
    if (!strcmp(op, "-eq")) return x == y;
    if (!strcmp(op, "-ne")) return x != y;
    if (!strcmp(op, "-gt")) return x > y;
    if (!strcmp(op, "-ge")) return x >= y;
    if (!strcmp(op, "-lt")) return x < y;
    return x <= y;
}

static int expr_or(TP *p);

static int primary(TP *p) {
    if (p->i >= p->n) { p->err = 1; sh_warn("test: argument expected"); return 0; }
    const char *a = p->v[p->i];
    if (!strcmp(a, "!")) {
        /* A run of ! is counted rather than recursed into. */
        int neg = 0;
        while (p->i < p->n && !strcmp(p->v[p->i], "!")) { neg = !neg; p->i++; }
        int r = primary(p);
        return neg ? !r : r;
    }
    if (!strcmp(a, "(")) {
        /* Parentheses recurse: bound the depth instead of overflowing the stack. */
        if (++p->depth > TB_MAX_NEST) { p->err = 1; sh_warn("test: expression nested too deeply"); return 0; }
        p->i++;
        int r = expr_or(p);
        if (!p->err && (p->i >= p->n || strcmp(p->v[p->i], ")"))) { p->err = 1; sh_warn("test: missing )"); }
        else p->i++;
        p->depth--;
        return p->err ? 0 : r;
    }
    if (p->i + 2 < p->n + 0 && is_binary(p->v[p->i + 1])) {
        int r = binary(p, a, p->v[p->i + 1], p->v[p->i + 2]);
        p->i += 3;
        return r;
    }
    if (is_unary(a) && p->i + 1 < p->n) {
        int r = unary(p, a, p->v[p->i + 1]);
        p->i += 2;
        return r;
    }
    p->i++;
    return *a != 0;
}

static int expr_and(TP *p) {
    int r = primary(p);
    while (p->i < p->n && !strcmp(p->v[p->i], "-a")) {
        p->i++;
        int s = primary(p);
        r = r && s;
    }
    return r;
}

static int expr_or(TP *p) {
    int r = expr_and(p);
    while (p->i < p->n && !strcmp(p->v[p->i], "-o")) {
        p->i++;
        int s = expr_and(p);
        r = r || s;
    }
    return r;
}

/* The POSIX rules by argument count; returns -1 to fall back to the parser. */
static int by_count(TP *p, char **v, int n) {
    switch (n) {
    case 0: return 0;
    case 1: return *v[0] != 0;
    case 2:
        if (!strcmp(v[0], "!")) return *v[1] == 0;
        if (is_unary(v[0])) return unary(p, v[0], v[1]);
        return -1;
    case 3:
        if (is_binary(v[1])) return binary(p, v[0], v[1], v[2]);
        if (!strcmp(v[1], "-a")) return *v[0] && *v[2];
        if (!strcmp(v[1], "-o")) return *v[0] || *v[2];
        if (!strcmp(v[0], "!")) { int r = by_count(p, v + 1, 2); return r < 0 ? -1 : !r; }
        if (!strcmp(v[0], "(") && !strcmp(v[2], ")")) return *v[1] != 0;
        return -1;
    case 4:
        if (!strcmp(v[0], "!")) { int r = by_count(p, v + 1, 3); return r < 0 ? -1 : !r; }
        if (!strcmp(v[0], "(") && !strcmp(v[3], ")")) return by_count(p, v + 1, 2);
        return -1;
    default:
        return -1;
    }
}

int bi_test(int argc, char **argv) {
    int n = argc - 1;
    if (!strcmp(argv[0], "[")) {
        if (n < 1 || strcmp(argv[argc - 1], "]")) { sh_warn("[: missing ]"); return 2; }
        n--;
    }
    TP p = {argv + 1, n, 0, 0, 0};
    int r = by_count(&p, argv + 1, n);
    if (r < 0 && !p.err) {
        r = expr_or(&p);
        if (!p.err && p.i < p.n) { sh_warn("test: %s: unexpected operator", p.v[p.i]); p.err = 1; }
    }
    if (p.err) return 2;
    return r ? 0 : 1;
}
