/* The read-parse-execute loop, command substitution, functions, the
 * command search with its hash table, and shell exit. */
#include "tb.h"

#include <errno.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

void shell_unwind_all(void);
extern int g_fatal_expansion;
extern int g_dotdepth;
static int exiting;

void shell_exit(int status) {
    if (!exiting) {
        exiting = 1;
        g_status = status;
        trap_exit();
    }
    if (g_trace_fd >= 0 && getpid() == g_rootpid && !g_in_subshell)
        trace_event("exit", "\"status\":%d", status & 255);
    _exit(status & 255);
}

/* Returns the status of the last command run, or 0 if the input held no
 * commands (an empty eval, dot script or command substitution). $? keeps
 * its old value until the first command finishes, so `false; eval 'echo $?'`
 * prints 1. */
int run_input(Input *in, int toplevel) {
    int interactive = toplevel && g_interactive;
    volatile int ran = 0; /* read again after a longjmp */
    for (;;) {
        Arena *volatile a = arena_new(); /* used again after a longjmp */
        Parser p;
        parser_init(&p, in, a);
        if (g_trace_fd >= 0) p.lx.trace_tokens = 1;
        ErrJmp ej;
        int eof = 0;
        if (interactive) {
            ERR_PUSH(ej);
            if (setjmp(ej.jb) != 0) {
                ERR_POP(ej);
                shell_unwind_all();
                str_free(&p.lx.trace);
                free(p.lx.pending_heredocs);
                arena_unref(a);
                void in_discard_line(Input *in);
                in_discard_line(in);
                g_fatal_expansion = 0;
                ran = 1; /* $? now holds the error status */
                continue;
            }
        }
        Node *n = parse_command(&p, &eof);
        free(p.lx.pending_heredocs);
        p.lx.pending_heredocs = NULL;
        if (g_trace_fd >= 0) {
            if (p.lx.trace.len) {
                Str b;
                str_init(&b);
                str_puts(&b, "\"tokens\":[");
                str_putn(&b, p.lx.trace.s, p.lx.trace.len);
                str_putc(&b, ']');
                trace_event("tokens", "%s", b.s);
                str_free(&b);
            }
            if (n) trace_tree(n);
        }
        str_free(&p.lx.trace);
        if (eof) {
            if (interactive) ERR_POP(ej);
            arena_unref(a);
            break;
        }
        if (n && !(g_opt.n && !g_interactive)) { eval_node(n, 0); ran = 1; }
        if (interactive) ERR_POP(ej);
        arena_unref(a);
        if (trap_pending()) run_pending_traps();
        if (!toplevel && (g_return || g_break || g_continue)) break;
        if (toplevel && !g_funcdepth && !g_dotdepth) { g_break = g_continue = 0; g_return = 0; }
    }
    return ran ? g_status : 0;
}

int run_string(const char *s, const char *name) {
    (void)name;
    Input *in = input_from_string(s);
    int st = run_input(in, 0);
    input_free(in);
    return st;
}

char *cmdsubst(const char *src, size_t len) {
    int p[2];
    if (pipe(p) < 0) { sh_warn("pipe: %s", strerror(errno)); return xstrdup(""); }
    pid_t pid = sh_fork(NULL, 0);
    if (pid == 0) {
        close(p[0]);
        if (p[1] != 1) { dup2(p[1], 1); close(p[1]); }
        char *s = xstrndup(src, len);
        int st = run_string(s, NULL);
        shell_exit(st);
    }
    close(p[1]);
    Str out;
    str_init(&out);
    char buf[4096];
    for (;;) {
        ssize_t r = read(p[0], buf, sizeof buf);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) break;
        str_putn(&out, buf, (size_t)r);
    }
    close(p[0]);
    int status;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
    g_cmdsubst_status = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
    g_cmdsubst_ran = 1;
    g_status = g_cmdsubst_status;
    if (g_trace_fd >= 0) trace_event("wait", "\"child\":%ld,\"status\":%d,\"what\":\"command substitution\"", (long)pid, g_cmdsubst_status);
    while (out.len > 0 && out.s[out.len - 1] == '\n') out.s[--out.len] = 0;
    return str_take(&out);
}

/* ---- functions ---- */
typedef struct Func { char *name; Node *def; struct Func *next; } Func;
static Func *funcs;

Node *func_lookup(const char *name) {
    for (Func *f = funcs; f; f = f->next) if (strcmp(f->name, name) == 0) return f->def;
    return NULL;
}

void func_define(const char *name, Node *def) {
    arena_ref(def->arena);
    for (Func *f = funcs; f; f = f->next)
        if (strcmp(f->name, name) == 0) {
            arena_unref(f->def->arena);
            f->def = def;
            return;
        }
    Func *f = xmalloc(sizeof *f);
    f->name = xstrdup(name);
    f->def = def;
    f->next = funcs;
    funcs = f;
}

void func_names(StrVec *out, const char *prefix);
void func_names(StrVec *out, const char *prefix) {
    for (Func *f = funcs; f; f = f->next)
        if (!strncmp(f->name, prefix, strlen(prefix))) sv_push(out, xstrdup(f->name));
}

int func_unset(const char *name) {
    for (Func **pf = &funcs; *pf; pf = &(*pf)->next)
        if (strcmp((*pf)->name, name) == 0) {
            Func *f = *pf;
            *pf = f->next;
            arena_unref(f->def->arena);
            free(f->name);
            free(f);
            return 1;
        }
    return 0;
}

/* ---- command search ---- */
typedef struct Hash { char *name, *path; int hits; struct Hash *next; } Hash;
static Hash *hashed;

void hash_clear(void) {
    while (hashed) {
        Hash *h = hashed;
        hashed = h->next;
        free(h->name);
        free(h->path);
        free(h);
    }
}

void hash_list(void) {
    Str b;
    str_init(&b);
    for (Hash *h = hashed; h; h = h->next) str_printf(&b, "%s\n", h->path);
    if (b.len) fd_write_all(1, b.s, b.len);
    str_free(&b);
}

static int is_exec_file(const char *p) {
    struct stat st;
    return stat(p, &st) == 0 && S_ISREG(st.st_mode) && access(p, X_OK) == 0;
}

/* Returns a static buffer holding the first executable match on path. */
const char *path_search(const char *name, const char *path) {
    static Str buf;
    if (!path) path = "/usr/bin:/bin";
    const char *p = path;
    for (;;) {
        const char *colon = strchr(p, ':');
        size_t n = colon ? (size_t)(colon - p) : strlen(p);
        buf.len = 0;
        if (n == 0) str_putc(&buf, '.');
        else str_putn(&buf, p, n);
        str_putc(&buf, '/');
        str_puts(&buf, name);
        if (is_exec_file(buf.s)) return buf.s;
        if (!colon) return NULL;
        p = colon + 1;
    }
}

int hash_add(const char *name) {
    for (Hash *h = hashed; h; h = h->next)
        if (strcmp(h->name, name) == 0) {
            if (is_exec_file(h->path)) return 1;
            break;
        }
    const char *p = path_search(name, var_get("PATH"));
    if (!p) return 0;
    for (Hash *h = hashed; h; h = h->next)
        if (strcmp(h->name, name) == 0) {
            free(h->path);
            h->path = xstrdup(p);
            return 1;
        }
    Hash *h = xmalloc(sizeof *h);
    h->name = xstrdup(name);
    h->path = xstrdup(p);
    h->hits = 0;
    h->next = hashed;
    hashed = h;
    return 1;
}

/* PATH search only (no builtins or functions), honouring an optional
 * PATH value from a prefix assignment. */
const char *external_path(const char *name, const char *path);
const char *external_path(const char *name, const char *path) {
    if (path) return path_search(name, path);
    if (!hash_add(name)) return NULL;
    for (Hash *h = hashed; h; h = h->next) if (strcmp(h->name, name) == 0) return h->path;
    return NULL;
}

int find_command(const char *name, char **path_out) {
    if (path_out) *path_out = NULL;
    if (strchr(name, '/')) {
        if (path_out) *path_out = (char *)name;
        return is_exec_file(name) ? CK_PATH : CK_NONE;
    }
    const Builtin *b = builtin_find(name);
    if (b && b->special) return CK_SPECIAL;
    if (func_lookup(name)) return CK_FUNC;
    if (b) return CK_BUILTIN;
    if (!hash_add(name)) return CK_NONE;
    for (Hash *h = hashed; h; h = h->next)
        if (strcmp(h->name, name) == 0) {
            h->hits++;
            if (path_out) *path_out = h->path;
            return CK_PATH;
        }
    return CK_NONE;
}
