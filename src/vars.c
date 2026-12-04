/* Shell variables: a hash table, export/readonly flags, function-local
 * scopes and the positional parameters. */
#include "tb.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define NBUCKET 256
static Var *table[NBUCKET];
Positional g_pos;

static unsigned hash(const char *s) {
    unsigned h = 5381;
    while (*s) h = h * 33u + (unsigned char)*s++;
    return h % NBUCKET;
}

Var *var_lookup(const char *name) {
    for (Var *v = table[hash(name)]; v; v = v->next)
        if (strcmp(v->name, name) == 0) return v;
    return NULL;
}

const char *var_get(const char *name) {
    Var *v = var_lookup(name);
    return v && !(v->flags & V_UNSET) ? v->value : NULL;
}

static Var *var_make(const char *name) {
    Var *v = var_lookup(name);
    if (v) return v;
    unsigned h = hash(name);
    v = xmalloc(sizeof *v);
    v->name = xstrdup(name);
    v->value = NULL;
    v->flags = V_UNSET;
    v->next = table[h];
    table[h] = v;
    return v;
}

static void special_hook(const char *name) {
    if (strcmp(name, "PATH") == 0) hash_clear();
    else if (strcmp(name, "OPTIND") == 0) getopts_reset();
}

int var_set(const char *name, const char *value, int flags) {
    Var *v = var_make(name);
    if (v->flags & V_READONLY) return -1;
    free(v->value);
    v->value = xstrdup(value ? value : "");
    v->flags &= ~V_UNSET;
    v->flags |= flags;
    if (g_opt.a) v->flags |= V_EXPORT;
    special_hook(name);
    return 0;
}

int var_set_assign(const char *assign, int flags) {
    const char *eq = strchr(assign, '=');
    char *name = xstrndup(assign, (size_t)(eq - assign));
    int r = var_set(name, eq + 1, flags);
    if (r < 0) sh_warn("%s: is read only", name);
    free(name);
    return r;
}

int var_unset(const char *name) {
    Var *v = var_lookup(name);
    if (!v) return 0;
    if (v->flags & V_READONLY) return -1;
    free(v->value);
    v->value = NULL;
    v->flags = V_UNSET;
    special_hook(name);
    return 0;
}

void var_export(const char *name) {
    Var *v = var_make(name);
    v->flags |= V_EXPORT;
}

/* Does an absolute path have a "." or ".." component? */
static int has_dot_component(const char *p) {
    for (; *p; p++) {
        if (*p != '/' || p[1] != '.') continue;
        if (p[2] == '/' || !p[2] || (p[2] == '.' && (p[3] == '/' || !p[3]))) return 1;
    }
    return 0;
}

void var_init(char **envp) {
    for (char **e = envp; e && *e; e++) {
        const char *eq = strchr(*e, '=');
        if (!eq || !is_name(*e, (size_t)(eq - *e))) continue;
        var_set_assign(*e, V_EXPORT);
    }
    var_set("IFS", " \t\n", 0);
    if (!var_get("PS1")) var_set("PS1", geteuid() == 0 ? "# " : "$ ", 0);
    if (!var_get("PS2")) var_set("PS2", "> ", 0);
    if (!var_get("PS4")) var_set("PS4", "+ ", 0);
    var_set("OPTIND", "1", 0);
    char buf[32];
    snprintf(buf, sizeof buf, "%ld", (long)getppid());
    var_set("PPID", buf, 0);
    const char *pwd = var_get("PWD");
    char cwd[4096];
    if (getcwd(cwd, sizeof cwd)) {
        /* Keep an inherited PWD only if it names the current directory. */
        int ok = 0;
        if (pwd && pwd[0] == '/' && !has_dot_component(pwd)) {
            /* Same file as "." (realpath is XSI, so glibc hides it under
             * plain _POSIX_C_SOURCE). */
            struct stat a, b;
            ok = stat(pwd, &a) == 0 && stat(".", &b) == 0 && a.st_dev == b.st_dev && a.st_ino == b.st_ino;
        }
        if (!ok) var_set("PWD", cwd, V_EXPORT);
    }
}

void shell_quote(Str *b, const char *s);
void shell_quote(Str *b, const char *s) {
    int plain = *s != 0;
    for (const char *p = s; *p; p++)
        if (!(is_name(p, 1) || (*p >= '0' && *p <= '9') || strchr("/.,-+:=@%_", *p))) plain = 0;
    if (plain) { str_puts(b, s); return; }
    str_putc(b, '\'');
    for (; *s; s++) {
        if (*s == '\'') str_puts(b, "'\\''");
        else str_putc(b, *s);
    }
    str_putc(b, '\'');
}

static int cmp_var(const void *a, const void *b) {
    return strcmp((*(Var *const *)a)->name, (*(Var *const *)b)->name);
}

void var_list(int filter_flags, int as_export_cmd, int as_readonly_cmd) {
    Var **all = NULL;
    int n = 0, cap = 0;
    for (int i = 0; i < NBUCKET; i++)
        for (Var *v = table[i]; v; v = v->next) {
            if (filter_flags && !(v->flags & filter_flags)) continue;
            if (!filter_flags && (v->flags & V_UNSET)) continue;
            if (n == cap) { cap = cap ? cap * 2 : 64; all = xrealloc(all, sizeof(Var *) * (size_t)cap); }
            all[n++] = v;
        }
    if (n) qsort(all, (size_t)n, sizeof(Var *), cmp_var);
    Str b;
    str_init(&b);
    for (int i = 0; i < n; i++) {
        if (as_export_cmd) str_puts(&b, "export ");
        if (as_readonly_cmd) str_puts(&b, "readonly ");
        str_puts(&b, all[i]->name);
        if (!(all[i]->flags & V_UNSET)) {
            str_putc(&b, '=');
            shell_quote(&b, all[i]->value);
        }
        str_putc(&b, '\n');
    }
    if (b.len) fd_write_all(1, b.s, b.len);
    str_free(&b);
    free(all);
}

char **var_environ(StrVec *extra) {
    StrVec env = {0};
    for (int i = 0; i < NBUCKET; i++)
        for (Var *v = table[i]; v; v = v->next) {
            if ((v->flags & (V_EXPORT | V_UNSET)) != V_EXPORT) continue;
            int overridden = 0;
            size_t nl = strlen(v->name);
            for (int j = 0; extra && j < extra->n; j++)
                if (strncmp(extra->v[j], v->name, nl) == 0 && extra->v[j][nl] == '=') overridden = 1;
            if (overridden) continue;
            Str s;
            str_init(&s);
            str_puts(&s, v->name);
            str_putc(&s, '=');
            str_puts(&s, v->value);
            sv_push(&env, str_take(&s));
        }
    for (int j = 0; extra && j < extra->n; j++) sv_push(&env, xstrdup(extra->v[j]));
    if (!env.v) sv_push(&env, NULL), env.n = 0;
    return env.v;
}

/* Function-local variables (the `local` extension): each scope records the
 * previous state of every name it shadows, restored when the scope ends. */
typedef struct Saved { char *name, *value; int flags; struct Saved *next; } Saved;
typedef struct Scope { Saved *saved; struct Scope *up; } Scope;
static Scope *scopes;

void var_push_scope(void) {
    Scope *s = xmalloc(sizeof *s);
    s->saved = NULL;
    s->up = scopes;
    scopes = s;
}

void var_pop_scope(void) {
    Scope *s = scopes;
    if (!s) return;
    scopes = s->up;
    for (Saved *v = s->saved; v;) {
        Saved *n = v->next;
        Var *cur = var_make(v->name);
        free(cur->value);
        cur->value = v->value;
        cur->flags = v->flags;
        special_hook(v->name);
        free(v->name);
        free(v);
        v = n;
    }
    free(s);
}

int var_in_function(void) { return scopes != NULL; }

int var_scope_depth(void);
int var_scope_depth(void) {
    int n = 0;
    for (Scope *s = scopes; s; s = s->up) n++;
    return n;
}

void var_local(const char *name, const char *assign_value) {
    if (!scopes) return;
    int seen = 0;
    for (Saved *v = scopes->saved; v; v = v->next) if (strcmp(v->name, name) == 0) seen = 1;
    if (!seen) {
        Var *cur = var_make(name);
        Saved *s = xmalloc(sizeof *s);
        s->name = xstrdup(name);
        s->value = cur->value ? xstrdup(cur->value) : NULL;
        s->flags = cur->flags;
        s->next = scopes->saved;
        scopes->saved = s;
    }
    if (assign_value && var_set(name, assign_value, 0) < 0) sh_warn("%s: is read only", name);
}

void pos_set(char **argv, int n) {
    pos_free(&g_pos);
    g_pos.v = xmalloc(sizeof(char *) * (size_t)(n + 1));
    for (int i = 0; i < n; i++) g_pos.v[i] = xstrdup(argv[i]);
    g_pos.v[n] = NULL;
    g_pos.n = n;
}

void pos_free(Positional *p) {
    for (int i = 0; i < p->n; i++) free(p->v[i]);
    free(p->v);
    p->v = NULL;
    p->n = 0;
}
