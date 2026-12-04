/* Regular builtins: cd, pwd, umask, alias, unalias, type, command, read,
 * getopts and hash. */
#include "tb.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

void shell_quote(Str *b, const char *s);

static void out(Str *b) { if (b->len) fd_write_all(1, b->s, b->len); str_free(b); }

/* ---- cd and pwd ---- */
/* Canonicalise an absolute path: drop "." and empty components and resolve
 * ".." textually (the -L behaviour). */
static char *canonical(const char *path) {
    char **parts = xmalloc(sizeof(char *) * (strlen(path) + 1));
    int n = 0;
    char *copy = xstrdup(path);
    for (char *tok = strtok(copy, "/"); tok; tok = strtok(NULL, "/")) {
        if (!strcmp(tok, ".")) continue;
        if (!strcmp(tok, "..")) { if (n) n--; continue; }
        parts[n++] = tok;
    }
    Str b;
    str_init(&b);
    for (int i = 0; i < n; i++) { str_putc(&b, '/'); str_puts(&b, parts[i]); }
    if (!b.len) str_putc(&b, '/');
    free(parts);
    free(copy);
    return str_take(&b);
}

int bi_cd(int argc, char **argv) {
    int physical = 0, i = 1;
    for (; i < argc && argv[i][0] == '-' && argv[i][1]; i++) {
        if (!strcmp(argv[i], "--")) { i++; break; }
        for (const char *p = argv[i] + 1; *p; p++) {
            if (*p == 'P') physical = 1;
            else if (*p == 'L') physical = 0;
            else { sh_warn("cd: -%c: bad option", *p); return 2; }
        }
    }
    const char *dir = i < argc ? argv[i] : NULL;
    int print = 0;
    if (!dir) {
        dir = var_get("HOME");
        if (!dir || !*dir) { sh_warn("cd: HOME not set"); return 1; }
    } else if (!strcmp(dir, "-")) {
        dir = var_get("OLDPWD");
        if (!dir || !*dir) { sh_warn("cd: OLDPWD not set"); return 1; }
        print = 1;
    }
    char *target = NULL;
    const char *cdpath = var_get("CDPATH");
    int rel = dir[0] != '/' && strcmp(dir, ".") && strcmp(dir, "..") && strncmp(dir, "./", 2) && strncmp(dir, "../", 3);
    if (rel && cdpath) {
        const char *p = cdpath;
        for (;;) {
            const char *colon = strchr(p, ':');
            size_t n = colon ? (size_t)(colon - p) : strlen(p);
            Str b;
            str_init(&b);
            if (n) { str_putn(&b, p, n); if (b.s[b.len - 1] != '/') str_putc(&b, '/'); }
            else str_puts(&b, "./");
            str_puts(&b, dir);
            struct stat st;
            if (stat(b.s, &st) == 0 && S_ISDIR(st.st_mode)) {
                target = str_take(&b);
                if (n) print = 1;
                break;
            }
            str_free(&b);
            if (!colon) break;
            p = colon + 1;
        }
    }
    if (!target) target = xstrdup(dir);
    const char *oldpwd = var_get("PWD");
    char *old = oldpwd ? xstrdup(oldpwd) : NULL;
    char *newpwd = NULL;
    if (!physical) {
        Str b;
        str_init(&b);
        if (target[0] != '/') {
            char cwd[4096];
            const char *base = old && old[0] == '/' ? old : getcwd(cwd, sizeof cwd);
            str_puts(&b, base ? base : "/");
            str_putc(&b, '/');
        }
        str_puts(&b, target);
        newpwd = canonical(b.s);
        str_free(&b);
        if (chdir(newpwd) < 0) {
            free(newpwd);
            newpwd = NULL;
            if (chdir(target) < 0) goto fail;
        }
    } else if (chdir(target) < 0) {
        goto fail;
    }
    if (!newpwd) {
        char cwd[4096];
        newpwd = xstrdup(getcwd(cwd, sizeof cwd) ? cwd : target);
    }
    /* Exported, as dash and bash do, so child processes see where cd went (and came from). */
    if (old) var_set("OLDPWD", old, V_EXPORT);
    var_set("PWD", newpwd, V_EXPORT);
    if (print) {
        Str b;
        str_init(&b);
        str_printf(&b, "%s\n", newpwd);
        out(&b);
    }
    free(newpwd);
    free(old);
    free(target);
    return 0;
fail:
    sh_warn("cd: %s: %s", dir, strerror(errno));
    free(old);
    free(target);
    return 1;
}

int bi_pwd(int argc, char **argv) {
    int physical = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-P")) physical = 1;
        else if (!strcmp(argv[i], "-L")) physical = 0;
        else { sh_warn("pwd: %s: bad option", argv[i]); return 2; }
    }
    char cwd[4096];
    const char *pwd = var_get("PWD");
    Str b;
    str_init(&b);
    if (!physical && pwd && pwd[0] == '/') {
        struct stat a, c;
        if (stat(pwd, &a) == 0 && stat(".", &c) == 0 && a.st_dev == c.st_dev && a.st_ino == c.st_ino) {
            str_printf(&b, "%s\n", pwd);
            out(&b);
            return 0;
        }
    }
    if (!getcwd(cwd, sizeof cwd)) { sh_warn("pwd: %s", strerror(errno)); return 1; }
    str_printf(&b, "%s\n", cwd);
    out(&b);
    return 0;
}

/* ---- umask ---- */
int bi_umask(int argc, char **argv) {
    int i = 1, symbolic = 0;
    if (i < argc && !strcmp(argv[i], "-S")) { symbolic = 1; i++; }
    mode_t cur = umask(0);
    umask(cur);
    if (i >= argc) {
        Str b;
        str_init(&b);
        if (symbolic) {
            mode_t perm = ~cur & 0777;
            const char *who = "ugo";
            for (int k = 0; k < 3; k++) {
                int sh = 6 - 3 * k;
                str_printf(&b, "%s%c=", k ? "," : "", who[k]);
                if (perm & (4u << sh)) str_putc(&b, 'r');
                if (perm & (2u << sh)) str_putc(&b, 'w');
                if (perm & (1u << sh)) str_putc(&b, 'x');
            }
            str_putc(&b, '\n');
        } else {
            str_printf(&b, "%04o\n", (unsigned)cur);
        }
        out(&b);
        return 0;
    }
    const char *m = argv[i];
    if (*m >= '0' && *m <= '7') {
        char *end;
        long v = strtol(m, &end, 8);
        if (*end || v > 0777) { sh_warn("umask: %s: bad mode", m); return 1; }
        umask((mode_t)v);
        return 0;
    }
    /* Symbolic: operate on the permission bits (the complement of the mask). */
    mode_t perm = ~cur & 0777;
    const char *p = m;
    while (*p) {
        mode_t who = 0;
        for (; *p && strchr("ugoa", *p); p++)
            who |= *p == 'u' ? 0700 : *p == 'g' ? 0070 : *p == 'o' ? 0007 : 0777;
        if (!who) who = 0777;
        if (!*p || !strchr("+-=", *p)) { sh_warn("umask: %s: bad mode", m); return 1; }
        while (*p && strchr("+-=", *p)) {
            char op = *p++;
            mode_t bits = 0;
            for (; *p && strchr("rwx", *p); p++)
                bits |= *p == 'r' ? 0444 : *p == 'w' ? 0222 : 0111;
            bits &= who;
            if (op == '+') perm |= bits;
            else if (op == '-') perm &= ~bits;
            else perm = (perm & ~who) | bits;
        }
        if (*p == ',') p++;
        else if (*p) { sh_warn("umask: %s: bad mode", m); return 1; }
    }
    umask(~perm & 0777);
    return 0;
}

/* ---- aliases ---- */
static Alias *aliases;

Alias *alias_lookup(const char *name) {
    extern int g_alias_off;
    if (g_alias_off) return NULL;
    for (Alias *a = aliases; a; a = a->next) if (!strcmp(a->name, name)) return a;
    return NULL;
}

void alias_each(void (*fn)(Alias *)) { for (Alias *a = aliases; a; a = a->next) fn(a); }

static void print_alias(Str *b, Alias *a) {
    str_printf(b, "%s='", a->name);
    for (const char *s = a->value; *s; s++) {
        if (*s == '\'') str_puts(b, "'\\''");
        else str_putc(b, *s);
    }
    str_putc(b, '\'');
    str_putc(b, '\n');
}

int bi_alias(int argc, char **argv) {
    Str b;
    str_init(&b);
    int ret = 0;
    if (argc == 1) for (Alias *a = aliases; a; a = a->next) print_alias(&b, a);
    for (int i = 1; i < argc; i++) {
        const char *eq = strchr(argv[i], '=');
        if (!eq) {
            Alias *a = alias_lookup(argv[i]);
            if (a) print_alias(&b, a);
            else { sh_warn("alias: %s: not found", argv[i]); ret = 1; }
            continue;
        }
        char *name = xstrndup(argv[i], (size_t)(eq - argv[i]));
        Alias *a = alias_lookup(name);
        if (a) {
            if (a->busy) { free(name); continue; }
            free(a->value);
            free(name);
        } else {
            a = xmalloc(sizeof *a);
            a->name = name;
            a->busy = 0;
            /* Keep the list sorted so `alias` prints in order. */
            Alias **pa = &aliases;
            while (*pa && strcmp((*pa)->name, name) < 0) pa = &(*pa)->next;
            a->next = *pa;
            *pa = a;
        }
        a->value = xstrdup(eq + 1);
    }
    out(&b);
    return ret;
}

int bi_unalias(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "-a")) {
        for (Alias *a = aliases; a; a = a->next) if (a->busy) return 0;
        while (aliases) {
            Alias *a = aliases;
            aliases = a->next;
            free(a->name);
            free(a->value);
            free(a);
        }
        return 0;
    }
    int ret = 0;
    for (int i = 1; i < argc; i++) {
        Alias **pa = &aliases;
        while (*pa && strcmp((*pa)->name, argv[i])) pa = &(*pa)->next;
        if (!*pa) { sh_warn("unalias: %s: not found", argv[i]); ret = 1; continue; }
        Alias *a = *pa;
        if (a->busy) continue;
        *pa = a->next;
        free(a->name);
        free(a->value);
        free(a);
    }
    return ret;
}

/* ---- type and command -v/-V ---- */
static int describe(const char *name, int verbose, Str *b) {
    Alias *al = alias_lookup(name);
    if (al) {
        if (verbose) { str_printf(b, "%s is an alias for %s\n", name, al->value); }
        else { str_puts(b, "alias "); print_alias(b, al); }
        return 0;
    }
    if (is_keyword(name)) {
        if (verbose) str_printf(b, "%s is a shell keyword\n", name);
        else str_printf(b, "%s\n", name);
        return 0;
    }
    char *path = NULL;
    int k = find_command(name, &path);
    switch (k) {
    case CK_SPECIAL:
        if (verbose) str_printf(b, "%s is a special shell builtin\n", name);
        else str_printf(b, "%s\n", name);
        return 0;
    case CK_BUILTIN:
        if (verbose) str_printf(b, "%s is a shell builtin\n", name);
        else str_printf(b, "%s\n", name);
        return 0;
    case CK_FUNC:
        if (verbose) str_printf(b, "%s is a shell function\n", name);
        else str_printf(b, "%s\n", name);
        return 0;
    case CK_PATH: {
        const char *p = path ? path : name;
        char cwd[4096];
        Str full;
        str_init(&full);
        if (p[0] != '/' && getcwd(cwd, sizeof cwd)) { str_puts(&full, cwd); str_putc(&full, '/'); }
        str_puts(&full, p);
        if (verbose) str_printf(b, "%s is %s\n", name, full.s);
        else str_printf(b, "%s\n", full.s);
        str_free(&full);
        return 0;
    }
    default:
        if (verbose) sh_warn("%s: not found", name);
        return 1;
    }
}

int bi_type(int argc, char **argv) {
    Str b;
    str_init(&b);
    int ret = 0;
    for (int i = 1; i < argc; i++) ret |= describe(argv[i], 1, &b);
    out(&b);
    return ret;
}

int bi_command(int argc, char **argv) {
    int i = 1, mode = 0;
    for (; i < argc && argv[i][0] == '-' && argv[i][1]; i++) {
        if (!strcmp(argv[i], "--")) { i++; break; }
        for (const char *p = argv[i] + 1; *p; p++) {
            if (*p == 'v') mode = 'v';
            else if (*p == 'V') mode = 'V';
            else if (*p != 'p') { sh_warn("command: -%c: bad option", *p); return 2; }
        }
    }
    if (!mode || i >= argc) return 0;
    Str b;
    str_init(&b);
    int ret = 0;
    for (; i < argc; i++) ret |= describe(argv[i], mode == 'V', &b);
    out(&b);
    return ret ? 127 : 0;
}

int bi_hash(int argc, char **argv) {
    if (argc == 1) { hash_list(); return 0; }
    int ret = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-r")) { hash_clear(); continue; }
        if (builtin_find(argv[i]) || func_lookup(argv[i])) continue;
        if (!hash_add(argv[i])) { sh_warn("hash: %s: not found", argv[i]); ret = 1; }
    }
    return ret;
}

/* ---- read ---- */
int bi_read(int argc, char **argv) {
    int raw = 0, i = 1;
    for (; i < argc && argv[i][0] == '-' && argv[i][1]; i++) {
        if (!strcmp(argv[i], "--")) { i++; break; }
        if (!strcmp(argv[i], "-r")) raw = 1;
        else { sh_warn("read: %s: bad option", argv[i]); return 2; }
    }
    char *defname[] = {"REPLY", NULL};
    char **names = i < argc ? argv + i : defname;
    int nn = i < argc ? argc - i : 1;
    for (int k = 0; k < nn; k++)
        if (!is_name(names[k], strlen(names[k]))) { sh_warn("read: %s: bad variable name", names[k]); return 2; }
    /* Read one logical line; lit[] marks backslash-escaped characters. */
    Str line, lit;
    str_init(&line);
    str_init(&lit);
    int eof = 0;
    for (;;) {
        char c;
        ssize_t r = read(0, &c, 1);
        if (r < 0 && errno == EINTR) {
            if (trap_pending()) { str_free(&line); str_free(&lit); return 129; }
            continue;
        }
        if (r <= 0) { eof = 1; break; }
        if (c == '\n') break;
        if (c == '\\' && !raw) {
            r = read(0, &c, 1);
            if (r <= 0) { eof = 1; break; }
            if (c == '\n') continue;
            str_putc(&line, c);
            str_putc(&lit, 1);
            continue;
        }
        str_putc(&line, c);
        str_putc(&lit, 0);
    }
    const char *ifs = var_get("IFS");
    if (!ifs) ifs = " \t\n";
    size_t n = line.len, p = 0;
    const char *s = line.s ? line.s : "";
    const char *L = lit.s ? lit.s : "";
#define IS_IFS(k) (!L[k] && s[k] && strchr(ifs, s[k]))
#define IS_WS(k) (IS_IFS(k) && (s[k] == ' ' || s[k] == '\t' || s[k] == '\n'))
    int ret = eof ? 1 : 0;
    for (int k = 0; k < nn; k++) {
        while (p < n && IS_WS(p)) p++;
        Str v;
        str_init(&v);
        if (k == nn - 1) {
            size_t end = n;
            while (end > p && IS_WS(end - 1)) end--;
            /* One trailing non-whitespace delimiter is dropped when the rest
             * holds no other delimiter. */
            if (end > p && IS_IFS(end - 1)) {
                int other = 0;
                for (size_t q = p; q + 1 < end; q++) if (IS_IFS(q)) other = 1;
                if (!other) { end--; while (end > p && IS_WS(end - 1)) end--; }
            }
            str_putn(&v, s + p, end - p);
            p = n;
        } else {
            while (p < n && !IS_IFS(p)) str_putc(&v, s[p++]);
            if (p < n) {
                int ws = IS_WS(p);
                p++;
                while (p < n && IS_WS(p)) p++;
                if (ws && p < n && IS_IFS(p) && !IS_WS(p)) {
                    p++;
                    while (p < n && IS_WS(p)) p++;
                }
            }
        }
        if (var_set(names[k], v.s ? v.s : "", 0) < 0) { sh_warn("read: %s: is read only", names[k]); ret = 2; }
        str_free(&v);
    }
#undef IS_IFS
#undef IS_WS
    str_free(&line);
    str_free(&lit);
    return ret;
}

/* ---- getopts ---- */
static int optchar;          /* position inside the current argument */
static int optind_self_set;

void getopts_reset(void) { if (!optind_self_set) optchar = 0; }

static void set_optind(int v) {
    char buf[16];
    snprintf(buf, sizeof buf, "%d", v);
    optind_self_set = 1;
    var_set("OPTIND", buf, 0);
    optind_self_set = 0;
}

int bi_getopts(int argc, char **argv) {
    if (argc < 3) { sh_warn("getopts: usage: getopts optstring name [arg ...]"); return 2; }
    const char *opts = argv[1], *name = argv[2];
    char **args = argc > 3 ? argv + 3 : g_pos.v;
    int nargs = argc > 3 ? argc - 3 : g_pos.n;
    const char *oi = var_get("OPTIND");
    int optind = oi ? atoi(oi) : 1;
    if (optind < 1) optind = 1;
    Var *nv = var_lookup(name);
    if (nv && (nv->flags & V_READONLY)) { sh_warn("getopts: %s: is read only", name); return 2; }
    int silent = opts[0] == ':';
    char cbuf[2] = {0, 0};
    /* The arguments may have changed since the last call (set --, or other
     * operands): drop a position that no longer points into an option. */
    if (optchar && (optind > nargs || optchar >= (int)strlen(args[optind - 1]))) optchar = 0;
    if (optchar == 0) {
        if (optind > nargs) goto end;
        const char *a = args[optind - 1];
        if (a[0] != '-' || !a[1]) goto end;
        if (!strcmp(a, "--")) { optind++; goto end; }
        optchar = 1;
    }
    {
        const char *a = args[optind - 1];
        char c = a[optchar];
        cbuf[0] = c;
        const char *spec = c != ':' ? strchr(opts + silent, c) : NULL;
        optchar++;
        int at_end = a[optchar] == 0;
        if (!spec) {
            if (at_end) { optind++; optchar = 0; }
            set_optind(optind);
            var_set(name, "?", 0);
            if (silent) var_set("OPTARG", cbuf, 0);
            else { var_unset("OPTARG"); sh_warn("getopts: illegal option -- %c", c); }
            return 0;
        }
        if (spec[1] == ':') {
            if (!at_end) {
                var_set("OPTARG", a + optchar, 0);
                optind++;
            } else if (optind < nargs) {
                var_set("OPTARG", args[optind], 0);
                optind += 2;
            } else {
                optind++;
                optchar = 0;
                set_optind(optind);
                if (silent) { var_set(name, ":", 0); var_set("OPTARG", cbuf, 0); }
                else { var_set(name, "?", 0); var_unset("OPTARG"); sh_warn("getopts: option requires an argument -- %c", c); }
                return 0;
            }
            optchar = 0;
        } else {
            var_unset("OPTARG");
            if (at_end) { optind++; optchar = 0; }
        }
        set_optind(optind);
        var_set(name, cbuf, 0);
        return 0;
    }
end:
    optchar = 0;
    set_optind(optind);
    var_set(name, "?", 0);
    var_unset("OPTARG");
    return 1;
}
