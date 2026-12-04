/* Word expansion (XCU 2.6): tilde, parameter, command and arithmetic
 * expansion produce a buffer of characters tagged with how they were
 * quoted; field splitting, pathname expansion and quote removal then read
 * those tags. */
#include "tb.h"

#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { F_Q = 1, F_X = 2, F_BRK = 4, F_QN = 8 };
/* Word of ${x-word} inside double quotes: quoted, but " still nests. */
enum { EX_FORCEQ = 64, EX_INWORD = 128 };

typedef struct EB { Str c, f; int at_empty; } EB;

int g_cmdsubst_status, g_cmdsubst_ran;
int g_alias_off;
int g_fatal_expansion;
int g_expand_nest; /* recursion depth of expand_part and the skip_ helpers */

static void nest_check(void) {
    if (++g_expand_nest > TB_MAX_NEST) {
        g_expand_nest = 0;
        g_fatal_expansion = 1;
        sh_errorf(2, "expansion nested too deeply");
    }
}

static void eb_put(EB *e, char ch, int fl) { str_putc(&e->c, ch); str_putc(&e->f, fl); }
static void eb_puts(EB *e, const char *s, int fl) { while (*s) eb_put(e, *s++, fl); }
static void eb_free(EB *e) { str_free(&e->c); str_free(&e->f); }

static void expand_part(const char *s, size_t n, int flags, EB *out);

static void exp_error(const char *fmt, const char *arg) {
    g_fatal_expansion = 1;
    sh_errorf(g_status && g_status != 0 ? 2 : 2, fmt, arg);
}

/* ---- skipping over nested constructs in raw word text ---- */
static size_t skip_dollar(const char *s, size_t i, size_t n);

static size_t skip_squote(const char *s, size_t i, size_t n) {
    i++;
    while (i < n && s[i] != '\'') i++;
    return i < n ? i + 1 : n;
}

static size_t skip_bquote(const char *s, size_t i, size_t n) {
    i++;
    while (i < n && s[i] != '`') { if (s[i] == '\\') i++; i++; }
    return i < n ? i + 1 : n;
}

static size_t skip_dquote(const char *s, size_t i, size_t n) {
    i++;
    while (i < n && s[i] != '"') {
        if (s[i] == '\\') i += 2;
        else if (s[i] == '$') i = skip_dollar(s, i, n);
        else if (s[i] == '`') i = skip_bquote(s, i, n);
        else i++;
    }
    return i < n ? i + 1 : n;
}

/* i is just after "${"; returns the index of the matching '}'. */
static size_t skip_brace(const char *s, size_t i, size_t n) {
    while (i < n && s[i] != '}') {
        if (s[i] == '\\') i += 2;
        else if (s[i] == '\'') i = skip_squote(s, i, n);
        else if (s[i] == '"') i = skip_dquote(s, i, n);
        else if (s[i] == '$') i = skip_dollar(s, i, n);
        else if (s[i] == '`') i = skip_bquote(s, i, n);
        else i++;
    }
    return i < n ? i : n;
}

/* Length of a command substitution body (after "$(") including ')',
 * found by running the parser over it. */
static size_t cmdsub_len(const char *s) {
    Input *in = input_from_string(s);
    Arena *a = arena_new();
    Lexer lx;
    memset(&lx, 0, sizeof lx);
    lx.in = in;
    lx.arena = a;
    Str cap;
    str_init(&cap);
    g_alias_off++;
    ErrJmp ej;
    ERR_PUSH(ej);
    size_t len = strlen(s);
    if (setjmp(ej.jb) == 0) {
        in_capture_begin(in, &cap);
        parse_cmdsubst_body(&lx);
        in_capture_end(in);
        len = cap.len;
    }
    ERR_POP(ej);
    g_alias_off--;
    str_free(&cap);
    free(lx.pending_heredocs);
    input_free(in);
    arena_unref(a);
    return len;
}

static size_t skip_dollar_inner(const char *s, size_t i, size_t n);

static size_t skip_dollar(const char *s, size_t i, size_t n) {
    nest_check();
    size_t r = skip_dollar_inner(s, i, n);
    g_expand_nest--;
    return r;
}

static size_t skip_dollar_inner(const char *s, size_t i, size_t n) {
    if (i + 1 >= n) return i + 1;
    if (s[i + 1] == '{') return skip_brace(s, i + 2, n) + 1;
    if (s[i + 1] == '(') {
        if (i + 2 < n && s[i + 2] == '(') {
            int depth = 0;
            size_t j = i + 3;
            for (; j < n; j++) {
                if (s[j] == '(') depth++;
                else if (s[j] == ')') {
                    if (depth == 0) return j + 2 <= n ? j + 2 : n;
                    depth--;
                }
            }
            return n;
        }
        char *tmp = xstrndup(s + i + 2, n - i - 2);
        size_t l = cmdsub_len(tmp);
        free(tmp);
        return i + 2 + l;
    }
    return i + 1;
}

/* ---- parameters ---- */
static char *join_params(void) {
    const char *ifs = var_get("IFS");
    char sep = ifs ? ifs[0] : ' ';
    Str b;
    str_init(&b);
    for (int i = 0; i < g_pos.n; i++) {
        if (i && sep) str_putc(&b, sep);
        str_puts(&b, g_pos.v[i]);
    }
    return str_take(&b);
}

/* Value of a parameter, or NULL if unset. Result is malloc'd. */
static char *param_value(const char *name) {
    char buf[64];
    if (name[1] == 0) {
        switch (name[0]) {
        case '@': case '*': return g_pos.n ? join_params() : NULL;
        case '#': snprintf(buf, sizeof buf, "%d", g_pos.n); return xstrdup(buf);
        case '?': snprintf(buf, sizeof buf, "%d", g_status); return xstrdup(buf);
        case '$': snprintf(buf, sizeof buf, "%ld", (long)g_rootpid); return xstrdup(buf);
        case '!':
            if (!g_lastbg) return NULL;
            snprintf(buf, sizeof buf, "%ld", (long)g_lastbg);
            return xstrdup(buf);
        case '-': return opt_dollar_minus();
        case '0': return xstrdup(g_arg0);
        default: break;
        }
    }
    if (name[0] >= '0' && name[0] <= '9') {
        long k = strtol(name, NULL, 10);
        return k >= 1 && k <= g_pos.n ? xstrdup(g_pos.v[k - 1]) : NULL;
    }
    const char *v = var_get(name);
    if (!v && strcmp(name, "LINENO") == 0) { snprintf(buf, sizeof buf, "%d", g_lineno); return xstrdup(buf); }
    return v ? xstrdup(v) : NULL;
}

static void put_value(EB *out, const char *v, int flags) {
    eb_puts(out, v, (flags & (EX_DQ | EX_NOSPLIT | EX_FORCEQ | EX_HEREDOC)) ? F_Q : F_X);
}

/* $@ and $* outside of ${...}. */
static void put_positional(EB *out, char which, int flags) {
    if (flags & (EX_DQ | EX_FORCEQ)) {
        if (which == '*') {
            char *j = join_params();
            eb_puts(out, j, F_Q);
            free(j);
            return;
        }
        if (!g_pos.n) { out->at_empty = 1; return; }
        for (int i = 0; i < g_pos.n; i++) {
            if (i) eb_put(out, ' ', F_BRK);
            eb_puts(out, g_pos.v[i], F_Q);
            eb_put(out, 0, F_QN);
        }
        return;
    }
    if ((flags & EX_NOSPLIT) && which == '*') {
        char *j = join_params();
        eb_puts(out, j, F_Q);
        free(j);
        return;
    }
    for (int i = 0; i < g_pos.n; i++) {
        if (i) eb_put(out, ' ', F_BRK);
        eb_puts(out, g_pos.v[i], (flags & EX_NOSPLIT) ? F_Q : F_X);
    }
}

static char *eb_pattern(EB *e) {
    Str b;
    str_init(&b);
    for (size_t i = 0; i < e->c.len; i++) {
        char c = e->c.s[i];
        int f = (unsigned char)e->f.s[i];
        if (f & (F_QN | F_BRK)) continue;
        if ((f & F_Q) && strchr("*?[]\\!^-", c)) str_putc(&b, '\\');
        str_putc(&b, c);
    }
    return str_take(&b);
}

static char *eb_string(EB *e) {
    Str b;
    str_init(&b);
    for (size_t i = 0; i < e->c.len; i++) {
        int f = (unsigned char)e->f.s[i];
        if (f & F_QN) continue;
        str_putc(&b, (f & F_BRK) ? ' ' : e->c.s[i]);
    }
    return str_take(&b);
}

/* ${...}; body is the text between the braces. */
static void param_brace(const char *body, size_t n, int flags, EB *out) {
    size_t i = 0;
    int length = 0;
    if (n > 1 && body[0] == '#') {
        /* ${#name} unless this is ${#} or ${#op...} on parameter '#'. */
        char c = body[1];
        int op = c == ':' || c == '-' || c == '=' || c == '?' || c == '+' || c == '%' || c == '#';
        if (!op || n == 2) { length = 1; i = 1; }
    }
    char name[256];
    size_t nl = 0;
    if (i < n && (is_name(body + i, 1))) {
        while (i < n && nl < sizeof name - 1 && is_name(body + i, 1) | (body[i] >= '0' && body[i] <= '9')) name[nl++] = body[i++];
    } else if (i < n && body[i] >= '0' && body[i] <= '9') {
        while (i < n && nl < sizeof name - 1 && body[i] >= '0' && body[i] <= '9') name[nl++] = body[i++];
    } else if (i < n && strchr("@*#?-$!0", body[i])) {
        name[nl++] = body[i++];
    } else {
        exp_error("%s: bad substitution", xstrndup(body, n));
    }
    name[nl] = 0;
    char op[3] = {0, 0, 0};
    if (i < n) {
        if (length) exp_error("%s: bad substitution", xstrndup(body, n));
        if (body[i] == ':' && i + 1 < n && strchr("-=?+", body[i + 1])) { op[0] = ':'; op[1] = body[i + 1]; i += 2; }
        else if (strchr("-=?+", body[i])) op[0] = body[i++];
        else if (body[i] == '#' || body[i] == '%') {
            op[0] = body[i++];
            if (i < n && body[i] == op[0]) { op[1] = op[0]; i++; }
        } else exp_error("%s: bad substitution", xstrndup(body, n));
    }
    const char *word = body + i;
    size_t wl = n - i;
    int is_at = (name[0] == '@' || name[0] == '*') && !name[1];
    char *val = param_value(name);
    int set = val != NULL;
    if (op[0] == ':' ) set = set && val[0];
    if (length) {
        if (!val && g_opt.u && !is_at) { free(val); exp_error("%s: parameter not set", name); }
        char buf[32];
        snprintf(buf, sizeof buf, "%zu", val ? strlen(val) : (size_t)0);
        if (is_at) snprintf(buf, sizeof buf, "%d", g_pos.n);
        put_value(out, buf, flags);
        free(val);
        return;
    }
    char k = op[0] == ':' ? op[1] : op[0];
    if (k == '-' || k == '+') {
        int use_word = k == '-' ? !set : set;
        if (use_word) {
            free(val);
            int wf = flags & (EX_DQ | EX_NOSPLIT | EX_ASSIGN | EX_FORCEQ);
            if (wf & EX_DQ) wf = (wf & ~EX_DQ) | EX_FORCEQ;
            else if (!(wf & (EX_NOSPLIT | EX_FORCEQ))) wf |= EX_INWORD;
            expand_part(word, wl, wf, out);
            return;
        }
        if (!val) return;
        if (is_at) { free(val); put_positional(out, name[0], flags); return; }
    } else if (k == '=') {
        if (!set) {
            if (!is_name(name, strlen(name))) { free(val); exp_error("%s: cannot assign in this way", name); }
            free(val);
            EB w = {0};
            expand_part(word, wl, EX_NOSPLIT | (flags & EX_DQ), &w);
            val = eb_string(&w);
            eb_free(&w);
            if (var_set(name, val, 0) < 0) { free(val); exp_error("%s: is read only", name); }
        }
    } else if (k == '?') {
        if (!set) {
            free(val);
            EB w = {0};
            expand_part(word, wl, EX_NOSPLIT, &w);
            char *msg = eb_string(&w);
            eb_free(&w);
            Str m;
            str_init(&m);
            str_printf(&m, "%s: %s", name, wl ? msg : "parameter null or not set");
            free(msg);
            g_fatal_expansion = 1;
            char *ms = str_take(&m);
            sh_warn("%s", ms);
            free(ms);
            sh_errorf(2, NULL);
        }
    } else if (k == '#' || k == '%') {
        if (!val) {
            if (g_opt.u && !is_at) exp_error("%s: parameter not set", name);
            return;
        }
        EB w = {0};
        expand_part(word, wl, EX_PATTERN, &w);
        char *pat = eb_pattern(&w);
        eb_free(&w);
        int longest = op[1] != 0;
        size_t m;
        if (k == '#') {
            m = pmatch_prefix(pat, val, longest);
            if (m != (size_t)-1) memmove(val, val + m, strlen(val + m) + 1);
        } else {
            m = pmatch_suffix(pat, val, longest);
            if (m != (size_t)-1) val[strlen(val) - m] = 0;
        }
        free(pat);
        put_value(out, val, flags);
        free(val);
        return;
    }
    if (!val) {
        if (g_opt.u && !is_at) exp_error("%s: parameter not set", name);
        return;
    }
    if (is_at && !op[0]) { free(val); put_positional(out, name[0], flags); return; }
    put_value(out, val, flags);
    free(val);
}

static void put_cmdsubst(EB *out, const char *src, size_t len, int flags) {
    char *r = cmdsubst(src, len);
    put_value(out, r, flags);
    free(r);
}

static void tilde(const char *s, size_t n, EB *out) {
    char *user = xstrndup(s, n);
    const char *home = NULL;
    if (!n) home = var_get("HOME");
    else {
        struct passwd *pw = getpwnam(user);
        if (pw) home = pw->pw_dir;
    }
    if (home) eb_puts(out, home, F_Q);
    else { eb_put(out, '~', 0); eb_puts(out, user, 0); }
    free(user);
}

static void expand_part_inner(const char *s, size_t n, int flags, EB *out);

static void expand_part(const char *s, size_t n, int flags, EB *out) {
    nest_check();
    expand_part_inner(s, n, flags, out);
    g_expand_nest--;
}

static void expand_part_inner(const char *s, size_t n, int flags, EB *out) {
    int dq = flags & (EX_DQ | EX_HEREDOC | EX_FORCEQ);
    for (size_t i = 0; i < n;) {
        char c = s[i];
        if (c == '~' && !dq && !(flags & EX_PATTERN) &&
            (i == 0 || ((flags & EX_ASSIGN) && s[i - 1] == ':'))) {
            size_t j = i + 1;
            int plain = 1;
            while (j < n && s[j] != '/' && !((flags & EX_ASSIGN) && s[j] == ':')) {
                if (strchr("'\"\\$`", s[j])) plain = 0;
                j++;
            }
            if (plain) { tilde(s + i + 1, j - i - 1, out); i = j; continue; }
        }
        if (c == '\'' && !dq) {
            size_t j = skip_squote(s, i, n);
            size_t start = out->c.len;
            for (size_t k = i + 1; k + 1 < j; k++) eb_put(out, s[k], F_Q);
            if (out->c.len == start) eb_put(out, 0, F_QN);
            i = j;
        } else if (c == '"' && !(flags & (EX_DQ | EX_HEREDOC))) {
            size_t j = skip_dquote(s, i, n);
            size_t start = out->c.len;
            int save = out->at_empty;
            out->at_empty = 0;
            expand_part(s + i + 1, j - i - 2, (flags & ~EX_FORCEQ) | EX_DQ, out);
            if (out->c.len == start && !out->at_empty) eb_put(out, 0, F_QN);
            out->at_empty = save;
            i = j;
        } else if (c == '\\') {
            if (i + 1 >= n) { eb_put(out, '\\', dq ? F_Q : 0); i++; continue; }
            char d = s[i + 1];
            if (!dq || d == '$' || d == '`' || d == '\\' || d == '\n' || (d == '"' && !(flags & EX_HEREDOC))) {
                if (d != '\n') eb_put(out, d, F_Q);
            } else {
                eb_put(out, '\\', F_Q);
                eb_put(out, d, F_Q);
            }
            i += 2;
        } else if (c == '`') {
            size_t j = skip_bquote(s, i, n);
            Str src;
            str_init(&src);
            for (size_t k = i + 1; k + 1 < j; k++) {
                if (s[k] == '\\' && k + 2 < j && (s[k + 1] == '$' || s[k + 1] == '`' || s[k + 1] == '\\' || (dq && s[k + 1] == '"')))
                    k++;
                str_putc(&src, s[k]);
            }
            put_cmdsubst(out, src.s ? src.s : "", src.len, flags);
            str_free(&src);
            i = j;
        } else if (c == '$' && i + 1 < n) {
            char d = s[i + 1];
            if (d == '{') {
                size_t j = skip_brace(s, i + 2, n);
                param_brace(s + i + 2, j - i - 2, flags, out);
                i = j + 1;
            } else if (d == '(' && i + 2 < n && s[i + 2] == '(') {
                size_t j = skip_dollar(s, i, n);
                EB e = {0};
                expand_part(s + i + 3, j - i - 5, EX_DQ | EX_NOSPLIT, &e);
                char *expr = eb_string(&e);
                eb_free(&e);
                int err;
                intmax_t v = arith_eval(expr, &err);
                free(expr);
                if (err) { g_fatal_expansion = 1; sh_errorf(2, NULL); }
                char buf[32];
                snprintf(buf, sizeof buf, "%jd", v);
                put_value(out, buf, flags);
                i = j;
            } else if (d == '(') {
                size_t j = skip_dollar(s, i, n);
                put_cmdsubst(out, s + i + 2, j - i - 3, flags);
                i = j;
            } else if (d == '@' || d == '*') {
                put_positional(out, d, flags);
                i += 2;
            } else if (is_name(&d, 1)) {
                size_t j = i + 1;
                while (j < n && (is_name(s + j, 1) || (s[j] >= '0' && s[j] <= '9'))) j++;
                param_brace(s + i + 1, j - i - 1, flags, out);
                i = j;
            } else if ((d >= '0' && d <= '9') || strchr("#?-$!", d)) {
                param_brace(s + i + 1, 1, flags, out);
                i += 2;
            } else {
                eb_put(out, '$', dq ? F_Q : 0);
                i++;
            }
        } else {
            eb_put(out, c, dq ? F_Q : (flags & EX_INWORD) ? F_X : 0);
            i++;
        }
    }
}

/* ---- field splitting and pathname expansion ---- */
typedef struct Field { EB e; } Field;

static void field_finish(EB *cur, int *exists, StrVec *words, int glob_ok, StrVec *trace_fields) {
    if (!*exists) { eb_free(cur); memset(cur, 0, sizeof *cur); return; }
    char *plain = eb_string(cur);
    if (trace_fields) sv_push(trace_fields, xstrdup(plain));
    int meta = 0;
    if (glob_ok && !g_opt.f) {
        for (size_t i = 0; i < cur->c.len; i++) {
            int f = (unsigned char)cur->f.s[i];
            char c = cur->c.s[i];
            if (!(f & (F_Q | F_QN)) && (c == '*' || c == '?' || c == '[')) meta = 1;
        }
    }
    int matched = 0;
    if (meta) {
        char *pat = eb_pattern(cur);
        if (has_glob_meta(pat)) matched = glob_expand(pat, words);
        free(pat);
    }
    if (!matched) sv_push(words, plain);
    else free(plain);
    eb_free(cur);
    memset(cur, 0, sizeof *cur);
    *exists = 0;
}

static void split_word(EB *e, StrVec *words, StrVec *trace_fields) {
    const char *ifs = var_get("IFS");
    if (!ifs) ifs = " \t\n";
    EB cur = {0};
    int exists = 0;
    enum { NONE, WS, NONWS } last = NONE;
    for (size_t i = 0; i < e->c.len; i++) {
        char c = e->c.s[i];
        int f = (unsigned char)e->f.s[i];
        if (f & F_BRK) {
            field_finish(&cur, &exists, words, 1, trace_fields);
            last = NONE;
            continue;
        }
        if (f & F_QN) { exists = 1; eb_put(&cur, 0, F_QN); last = NONE; continue; }
        if ((f & F_X) && c && strchr(ifs, c)) {
            int ws = c == ' ' || c == '\t' || c == '\n';
            if (ws) {
                if (exists) { field_finish(&cur, &exists, words, 1, trace_fields); last = WS; }
            } else {
                if (last == WS) last = NONWS;
                else {
                    exists = 1;
                    field_finish(&cur, &exists, words, 1, trace_fields);
                    last = NONWS;
                }
            }
            continue;
        }
        eb_put(&cur, c, f);
        exists = 1;
        last = NONE;
    }
    field_finish(&cur, &exists, words, 1, trace_fields);
    eb_free(&cur);
}

static int assign_like(const char *w) {
    const char *eq = strchr(w, '=');
    return eq && eq != w && is_name(w, (size_t)(eq - w));
}

void expand_words(char **words, int n, StrVec *out) {
    /* export/readonly name=value arguments expand like assignments. */
    int decl = n > 0 && (!strcmp(words[0], "export") || !strcmp(words[0], "readonly"));
    for (int i = 0; i < n; i++) {
        EB e = {0};
        int before = out->n;
        if (decl && i > 0 && assign_like(words[i])) {
            const char *eq = strchr(words[i], '=');
            Str s;
            str_init(&s);
            str_putn(&s, words[i], (size_t)(eq - words[i] + 1));
            char *v = expand_single(eq + 1, EX_ASSIGN);
            str_puts(&s, v);
            free(v);
            sv_push(out, str_take(&s));
            continue;
        }
        expand_part(words[i], strlen(words[i]), 0, &e);
        StrVec tf = {0};
        if (g_trace_fd >= 0) {
            char *s = eb_string(&e);
            trace_expand(words[i], "expanded", &s, 1);
            free(s);
        }
        split_word(&e, out, g_trace_fd >= 0 ? &tf : NULL);
        if (g_trace_fd >= 0) {
            trace_expand(words[i], "split", tf.v, tf.n);
            trace_expand(words[i], "final", out->v + before, out->n - before);
            sv_free(&tf);
        }
        eb_free(&e);
    }
}

char *expand_single(const char *word, int flags) {
    EB e = {0};
    expand_part(word, strlen(word), flags | EX_NOSPLIT, &e);
    char *r = eb_string(&e);
    if (g_trace_fd >= 0 && !(flags & EX_HEREDOC)) trace_expand(word, "final", &r, 1);
    eb_free(&e);
    return r;
}

char *expand_pattern(const char *word) {
    EB e = {0};
    expand_part(word, strlen(word), EX_PATTERN, &e);
    char *r = eb_pattern(&e);
    eb_free(&e);
    return r;
}

char *expand_heredoc(const char *body) {
    EB e = {0};
    expand_part(body, strlen(body), EX_HEREDOC | EX_NOSPLIT, &e);
    char *r = eb_string(&e);
    eb_free(&e);
    return r;
}

char *expand_prompt(const char *ps) {
    ErrJmp ej;
    char *volatile r = NULL;
    int nest = g_expand_nest;
    ERR_PUSH(ej);
    if (setjmp(ej.jb) == 0) r = expand_single(ps, 0);
    ERR_POP(ej);
    g_expand_nest = nest;
    g_fatal_expansion = 0;
    return r ? r : xstrdup(ps);
}
