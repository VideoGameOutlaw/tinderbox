/* Memory helpers, growable strings, arenas, diagnostics and signal names. */
#include "tb.h"

#include <errno.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

void *xmalloc(size_t n) {
    void *p = malloc(n ? n : 1);
    if (!p) { fd_write_all(2, "tinderbox: out of memory\n", 25); _exit(127); }
    return p;
}

void *xrealloc(void *p, size_t n) {
    void *q = realloc(p, n ? n : 1);
    if (!q) { fd_write_all(2, "tinderbox: out of memory\n", 25); _exit(127); }
    return q;
}

char *xstrndup(const char *s, size_t n) {
    char *p = xmalloc(n + 1);
    memcpy(p, s, n);
    p[n] = 0;
    return p;
}

char *xstrdup(const char *s) { return xstrndup(s, strlen(s)); }

void str_init(Str *b) { b->s = NULL; b->len = b->cap = 0; }

static void str_grow(Str *b, size_t extra) {
    if (b->len + extra + 1 <= b->cap) return;
    size_t cap = b->cap ? b->cap : 32;
    while (cap < b->len + extra + 1) cap *= 2;
    b->s = xrealloc(b->s, cap);
    b->cap = cap;
}

void str_putc(Str *b, int c) {
    str_grow(b, 1);
    b->s[b->len++] = (char)c;
    b->s[b->len] = 0;
}

void str_putn(Str *b, const char *s, size_t n) {
    str_grow(b, n);
    if (n) memcpy(b->s + b->len, s, n);
    b->len += n;
    b->s[b->len] = 0;
}

void str_puts(Str *b, const char *s) { str_putn(b, s, strlen(s)); }

void str_printf(Str *b, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    char tmp[256];
    int n = vsnprintf(tmp, sizeof tmp, fmt, ap);
    va_end(ap);
    if (n < 0) return;
    if ((size_t)n < sizeof tmp) { str_putn(b, tmp, (size_t)n); return; }
    str_grow(b, (size_t)n);
    va_start(ap, fmt);
    vsnprintf(b->s + b->len, (size_t)n + 1, fmt, ap);
    va_end(ap);
    b->len += (size_t)n;
}

char *str_take(Str *b) {
    char *s = b->s ? b->s : xstrdup("");
    str_init(b);
    return s;
}

void str_free(Str *b) { free(b->s); str_init(b); }

/* Arenas: parse trees live in one arena per parsed unit; function
 * definitions keep their arena alive through a reference count. */
typedef struct Chunk { struct Chunk *next; size_t used, size; max_align_t data[]; } Chunk;
struct Arena { Chunk *head; int refs; };

Arena *arena_new(void) {
    Arena *a = xmalloc(sizeof *a);
    a->head = NULL;
    a->refs = 1;
    return a;
}

void *arena_alloc(Arena *a, size_t n) {
    n = (n + sizeof(max_align_t) - 1) / sizeof(max_align_t) * sizeof(max_align_t);
    if (!a->head || a->head->used + n > a->head->size) {
        size_t size = n > 4096 ? n : 4096;
        Chunk *c = xmalloc(sizeof(Chunk) + size);
        c->next = a->head;
        c->used = 0;
        c->size = size;
        a->head = c;
    }
    void *p = (char *)a->head->data + a->head->used;
    a->head->used += n;
    memset(p, 0, n);
    return p;
}

char *arena_strndup(Arena *a, const char *s, size_t n) {
    char *p = arena_alloc(a, n + 1);
    memcpy(p, s, n);
    p[n] = 0;
    return p;
}

void arena_ref(Arena *a) { if (a) a->refs++; }

void arena_unref(Arena *a) {
    if (!a || --a->refs > 0) return;
    Chunk *c = a->head;
    while (c) { Chunk *n = c->next; free(c); c = n; }
    free(a);
}

void sv_push(StrVec *sv, char *s) {
    if (sv->n + 2 > sv->cap) {
        sv->cap = sv->cap ? sv->cap * 2 : 8;
        sv->v = xrealloc(sv->v, (size_t)sv->cap * sizeof(char *));
    }
    sv->v[sv->n++] = s;
    sv->v[sv->n] = NULL;
}

void sv_free(StrVec *sv) {
    for (int i = 0; i < sv->n; i++) free(sv->v[i]);
    free(sv->v);
    sv->v = NULL;
    sv->n = sv->cap = 0;
}

int fd_write_all(int fd, const char *s, size_t n) {
    while (n > 0) {
        ssize_t w = write(fd, s, n);
        if (w < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        s += w;
        n -= (size_t)w;
    }
    return 0;
}

static void vwarn(const char *fmt, va_list ap) {
    Str b;
    str_init(&b);
    str_puts(&b, "tinderbox: ");
    if (!g_interactive && g_lineno > 0) str_printf(&b, "line %d: ", g_lineno);
    char tmp[1024];
    vsnprintf(tmp, sizeof tmp, fmt, ap);
    str_puts(&b, tmp);
    str_putc(&b, '\n');
    fd_write_all(2, b.s, b.len);
    str_free(&b);
}

void sh_warn(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vwarn(fmt, ap);
    va_end(ap);
}

ErrJmp *g_errjmp;

void sh_errorf(int status, const char *fmt, ...) {
    if (fmt) {
        va_list ap;
        va_start(ap, fmt);
        vwarn(fmt, ap);
        va_end(ap);
    }
    g_status = status;
    if (g_errjmp) longjmp(g_errjmp->jb, 1);
    shell_exit(status);
}

int is_name(const char *s, size_t n) {
    if (n == 0) return 0;
    if (!(s[0] == '_' || (s[0] >= 'a' && s[0] <= 'z') || (s[0] >= 'A' && s[0] <= 'Z'))) return 0;
    for (size_t i = 1; i < n; i++) {
        char c = s[i];
        if (!(c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')))
            return 0;
    }
    return 1;
}

/* Signal names come from this table rather than sys_siglist, which is not
 * portable. Only signals the platform defines are listed. */
static const struct { const char *name; int num; } sigtab[] = {
    {"HUP", SIGHUP}, {"INT", SIGINT}, {"QUIT", SIGQUIT}, {"ILL", SIGILL},
    {"TRAP", SIGTRAP}, {"ABRT", SIGABRT}, {"FPE", SIGFPE}, {"KILL", SIGKILL},
    {"BUS", SIGBUS}, {"SEGV", SIGSEGV}, {"SYS", SIGSYS}, {"PIPE", SIGPIPE},
    {"ALRM", SIGALRM}, {"TERM", SIGTERM}, {"URG", SIGURG}, {"STOP", SIGSTOP},
    {"TSTP", SIGTSTP}, {"CONT", SIGCONT}, {"CHLD", SIGCHLD}, {"TTIN", SIGTTIN},
    {"TTOU", SIGTTOU}, {"XCPU", SIGXCPU}, {"XFSZ", SIGXFSZ}, {"VTALRM", SIGVTALRM},
    {"PROF", SIGPROF}, {"USR1", SIGUSR1}, {"USR2", SIGUSR2},
#ifdef SIGWINCH
    {"WINCH", SIGWINCH},
#endif
};

int sig_count(void) { return (int)(sizeof sigtab / sizeof sigtab[0]); }

int sig_from_name(const char *name) {
    if (name[0] >= '0' && name[0] <= '9') {
        char *end;
        long v = strtol(name, &end, 10);
        if (*end || v < 0 || v > 64) return -1;
        return (int)v;
    }
    if (strncmp(name, "SIG", 3) == 0) name += 3;
    if (strcmp(name, "EXIT") == 0) return 0;
    for (size_t i = 0; i < sizeof sigtab / sizeof sigtab[0]; i++)
        if (strcmp(sigtab[i].name, name) == 0) return sigtab[i].num;
    return -1;
}

const char *sig_name(int sig) {
    if (sig == 0) return "EXIT";
    for (size_t i = 0; i < sizeof sigtab / sizeof sigtab[0]; i++)
        if (sigtab[i].num == sig) return sigtab[i].name;
    return NULL;
}
