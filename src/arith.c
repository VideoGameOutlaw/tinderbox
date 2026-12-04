/* Arithmetic expansion: the C integer operators over intmax_t, with
 * assignment, short-circuit evaluation and wrapping (never undefined)
 * overflow. */
#include "tb.h"

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *s;
    int err;          /* 0 ok, 1 syntax, 2 division by zero, 3 bad variable */
    int noeval;       /* > 0 inside a branch that is not evaluated */
    int depth;
    int nest;         /* recursion depth of the parser, bounded */
    int toodeep;      /* nest went past the bound */
} AP;

static intmax_t parse_assign(AP *p);

static intmax_t wrap_add(intmax_t a, intmax_t b) { return (intmax_t)((uintmax_t)a + (uintmax_t)b); }
static intmax_t wrap_sub(intmax_t a, intmax_t b) { return (intmax_t)((uintmax_t)a - (uintmax_t)b); }
static intmax_t wrap_mul(intmax_t a, intmax_t b) { return (intmax_t)((uintmax_t)a * (uintmax_t)b); }

static void skip(AP *p) { while (*p->s == ' ' || *p->s == '\t' || *p->s == '\n') p->s++; }

/* Parse an integer constant: decimal, octal (leading 0) or hex (0x). */
static int parse_number(const char *s, const char **end, intmax_t *out) {
    uintmax_t v = 0;
    int base = 10;
    const char *p = s;
    if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) { base = 16; p += 2; }
    else if (p[0] == '0') base = 8;
    const char *start = p;
    for (;; p++) {
        int d;
        if (*p >= '0' && *p <= '9') d = *p - '0';
        else if (*p >= 'a' && *p <= 'f') d = *p - 'a' + 10;
        else if (*p >= 'A' && *p <= 'F') d = *p - 'A' + 10;
        else break;
        if (d >= base) return 0;
        v = v * (uintmax_t)base + (uintmax_t)d;
    }
    if (base == 16 && p == start) return 0;
    if (isalnum((unsigned char)*p) || *p == '_') return 0;
    *end = p;
    *out = (intmax_t)v;
    return 1;
}

static intmax_t var_value(AP *p, const char *name) {
    const char *v = var_get(name);
    if (!v) {
        if (g_opt.u && !p->noeval) { sh_warn("%s: parameter not set", name); p->err = 3; }
        return 0;
    }
    while (*v == ' ' || *v == '\t' || *v == '\n') v++;
    if (!*v) return 0;
    const char *end;
    intmax_t n;
    int neg = 0;
    const char *q = v;
    if (*q == '-' || *q == '+') { neg = *q == '-'; q++; }
    if (parse_number(q, &end, &n)) {
        while (*end == ' ' || *end == '\t' || *end == '\n') end++;
        if (!*end) return neg ? wrap_sub(0, n) : n;
    }
    if (p->depth > 32) { p->err = 1; return 0; }
    AP sub = {v, 0, p->noeval, p->depth + 1, p->nest, 0};
    intmax_t r = parse_assign(&sub);
    skip(&sub);
    if (sub.toodeep) p->toodeep = 1;
    if (sub.err || *sub.s) { p->err = sub.err ? sub.err : 1; return 0; }
    return r;
}

static void set_var(AP *p, const char *name, intmax_t v) {
    if (p->noeval) return;
    char buf[32];
    snprintf(buf, sizeof buf, "%jd", v);
    if (var_set(name, buf, 0) < 0) { sh_warn("%s: is read only", name); p->err = 3; }
}

static int read_name(AP *p, char *buf, size_t cap) {
    const char *s = p->s;
    if (!(isalpha((unsigned char)*s) || *s == '_')) return 0;
    size_t n = 0;
    while (isalnum((unsigned char)s[n]) || s[n] == '_') n++;
    if (n >= cap) { p->err = 1; return 0; }
    memcpy(buf, s, n);
    buf[n] = 0;
    p->s += n;
    return 1;
}

static intmax_t parse_unary(AP *p);

static intmax_t parse_primary(AP *p) {
    skip(p);
    if (p->err) return 0;
    char name[256];
    if (*p->s == '(') {
        p->s++;
        intmax_t v = parse_assign(p);
        while (!p->err && (skip(p), *p->s == ',')) { p->s++; v = parse_assign(p); }
        skip(p);
        if (*p->s != ')') { p->err = 1; return 0; }
        p->s++;
        return v;
    }
    if (isdigit((unsigned char)*p->s)) {
        const char *end;
        intmax_t v;
        if (!parse_number(p->s, &end, &v)) { p->err = 1; return 0; }
        p->s = end;
        return v;
    }
    if (read_name(p, name, sizeof name)) {
        skip(p);
        if ((p->s[0] == '+' && p->s[1] == '+') || (p->s[0] == '-' && p->s[1] == '-')) {
            int inc = p->s[0] == '+';
            p->s += 2;
            intmax_t v = var_value(p, name);
            set_var(p, name, inc ? wrap_add(v, 1) : wrap_sub(v, 1));
            return v;
        }
        return var_value(p, name);
    }
    p->err = 1;
    return 0;
}

static intmax_t parse_unary_inner(AP *p);

/* Every recursive path goes through parse_unary or parse_assign, so these
 * two bound the nesting of operators and parentheses. */
static int nest_in(AP *p) {
    if (++p->nest > TB_MAX_NEST) { p->toodeep = 1; if (!p->err) p->err = 4; return 0; }
    return 1;
}

static intmax_t parse_unary(AP *p) {
    intmax_t v = nest_in(p) ? parse_unary_inner(p) : 0;
    p->nest--;
    return v;
}

static intmax_t parse_unary_inner(AP *p) {
    skip(p);
    char c = *p->s;
    if ((c == '+' || c == '-') && p->s[1] == c) {
        p->s += 2;
        skip(p);
        char name[256];
        if (!read_name(p, name, sizeof name)) { p->err = 1; return 0; }
        intmax_t v = var_value(p, name);
        v = c == '+' ? wrap_add(v, 1) : wrap_sub(v, 1);
        set_var(p, name, v);
        return v;
    }
    if (c == '-') { p->s++; return wrap_sub(0, parse_unary(p)); }
    if (c == '+') { p->s++; return parse_unary(p); }
    if (c == '!') { p->s++; return !parse_unary(p); }
    if (c == '~') { p->s++; return ~parse_unary(p); }
    return parse_primary(p);
}

/* Binary operators by precedence level (higher binds tighter). */
static int binop(const char *s, int *len) {
    static const struct { const char *op; int prec; } ops[] = {
        {"||", 1}, {"&&", 2}, {"|", 3}, {"^", 4}, {"&", 5}, {"==", 6}, {"!=", 6},
        {"<=", 7}, {">=", 7}, {"<<", 8}, {">>", 8}, {"<", 7}, {">", 7},
        {"+", 9}, {"-", 9}, {"*", 10}, {"/", 10}, {"%", 10},
    };
    for (size_t i = 0; i < sizeof ops / sizeof ops[0]; i++) {
        size_t n = strlen(ops[i].op);
        if (strncmp(s, ops[i].op, n) == 0) {
            /* Not an assignment operator such as "+=", "<<=" or "|=". */
            if (s[n] == '=' && strcmp(ops[i].op, "==") && strcmp(ops[i].op, "!=") &&
                strcmp(ops[i].op, "<=") && strcmp(ops[i].op, ">=")) return 0;
            if ((!strcmp(ops[i].op, "|") && s[1] == '|') || (!strcmp(ops[i].op, "&") && s[1] == '&')) continue;
            *len = (int)n;
            return ops[i].prec;
        }
    }
    return 0;
}

static intmax_t apply(AP *p, const char *op, intmax_t a, intmax_t b) {
    switch (op[0]) {
    case '+': return wrap_add(a, b);
    case '-': return wrap_sub(a, b);
    case '*': return wrap_mul(a, b);
    case '/': case '%':
        if (b == 0) { if (!p->noeval) p->err = 2; return 0; }
        if (b == -1) return op[0] == '/' ? wrap_sub(0, a) : 0;
        return op[0] == '/' ? a / b : a % b;
    case '<':
        if (op[1] == '<') return (intmax_t)((uintmax_t)a << (b & 63));
        return op[1] == '=' ? a <= b : a < b;
    case '>':
        if (op[1] == '>') return a >> (b & 63);
        return op[1] == '=' ? a >= b : a > b;
    case '=': return a == b;
    case '!': return a != b;
    case '&': return a & b;
    case '|': return a | b;
    case '^': return a ^ b;
    default: p->err = 1; return 0;
    }
}

static intmax_t parse_binary(AP *p, int minprec) {
    intmax_t lhs = parse_unary(p);
    for (;;) {
        skip(p);
        if (p->err) return 0;
        int len;
        int prec = binop(p->s, &len);
        if (!prec || prec < minprec) return lhs;
        char op[3] = {0, 0, 0};
        memcpy(op, p->s, (size_t)len);
        p->s += len;
        if (prec == 1 || prec == 2) {
            int skip_rhs = prec == 1 ? lhs != 0 : lhs == 0;
            if (skip_rhs) p->noeval++;
            intmax_t rhs = parse_binary(p, prec + 1);
            if (skip_rhs) p->noeval--;
            lhs = prec == 1 ? (lhs || rhs) : (lhs && rhs);
            continue;
        }
        intmax_t rhs = parse_binary(p, prec + 1);
        lhs = apply(p, op, lhs, rhs);
    }
}

static intmax_t parse_ternary(AP *p) {
    intmax_t c = parse_binary(p, 1);
    skip(p);
    if (*p->s != '?') return c;
    p->s++;
    if (!c) p->noeval++;
    intmax_t a = parse_assign(p);
    if (!c) p->noeval--;
    skip(p);
    if (*p->s != ':') { p->err = 1; return 0; }
    p->s++;
    if (c) p->noeval++;
    intmax_t b = nest_in(p) ? parse_ternary(p) : 0;
    p->nest--;
    if (c) p->noeval--;
    return c ? a : b;
}

static intmax_t parse_assign_inner(AP *p);

static intmax_t parse_assign(AP *p) {
    intmax_t v = nest_in(p) ? parse_assign_inner(p) : 0;
    p->nest--;
    return v;
}

static intmax_t parse_assign_inner(AP *p) {
    skip(p);
    const char *save = p->s;
    char name[256];
    if (read_name(p, name, sizeof name)) {
        skip(p);
        static const char *aops[] = {"<<=", ">>=", "+=", "-=", "*=", "/=", "%=", "&=", "^=", "|=", "=", NULL};
        for (int i = 0; aops[i]; i++) {
            size_t n = strlen(aops[i]);
            if (strncmp(p->s, aops[i], n) == 0 && !(n == 1 && p->s[1] == '=')) {
                p->s += n;
                intmax_t rhs = parse_assign(p);
                if (p->err) return 0;
                intmax_t v = rhs;
                if (n > 1) {
                    char op[3] = {0, 0, 0};
                    memcpy(op, aops[i], n - 1);
                    v = apply(p, op, var_value(p, name), rhs);
                }
                if (p->err) return 0;
                set_var(p, name, v);
                return v;
            }
        }
        p->s = save;
    }
    return parse_ternary(p);
}

intmax_t arith_eval(const char *expr, int *err) {
    AP p = {expr, 0, 0, 0, 0, 0};
    skip(&p);
    intmax_t v = 0;
    if (*p.s) {
        v = parse_assign(&p);
        while (!p.err && (skip(&p), *p.s == ',')) { p.s++; v = parse_assign(&p); }
        skip(&p);
        if (!p.err && *p.s) p.err = 1;
    }
    if (p.toodeep) p.err = 4; /* later checks may have overwritten it */
    *err = p.err;
    if (p.err == 1) sh_warn("arithmetic syntax error: '%s'", expr);
    else if (p.err == 2) sh_warn("division by zero");
    else if (p.err == 4) sh_warn("arithmetic expression nested too deeply");
    return v;
}
