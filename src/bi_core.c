/* The builtin table, shell options and the special builtins. */
#include "tb.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/times.h>
#include <unistd.h>

extern int g_dotdepth, g_command_ctx;
Opts g_opt;

/* Errors in special builtins end a non-interactive shell (XCU 2.8.1). */
static int special_error(int status, const char *msg, const char *arg) {
    sh_warn(msg, arg);
    if (!g_interactive && !g_command_ctx) shell_exit(status);
    return status;
}

static const struct { char letter; const char *name; int *flag; } optnames[] = {
    {'a', "allexport", &g_opt.a}, {'b', "notify", &g_opt.b}, {'C', "noclobber", &g_opt.C},
    {'e', "errexit", &g_opt.e}, {'f', "noglob", &g_opt.f}, {'h', "hashall", &g_opt.h},
    {'m', "monitor", &g_opt.m}, {'n', "noexec", &g_opt.n}, {'u', "nounset", &g_opt.u},
    {'v', "verbose", &g_opt.v}, {'x', "xtrace", &g_opt.x},
};
#define NOPT (int)(sizeof optnames / sizeof optnames[0])

int set_option_letter(int c, int on) {
    for (int i = 0; i < NOPT; i++)
        if (optnames[i].letter == c) {
            *optnames[i].flag = on;
            if (c == 'm' && g_interactive) jobs_init(on);
            return 0;
        }
    return -1;
}

int set_option_name(const char *name, int on) {
    for (int i = 0; i < NOPT; i++)
        if (!strcmp(optnames[i].name, name)) return set_option_letter(optnames[i].letter, on);
    return -1;
}

void print_options(int reusable) {
    Str b;
    str_init(&b);
    for (int i = 0; i < NOPT; i++) {
        if (reusable) str_printf(&b, "set %co %s\n", *optnames[i].flag ? '-' : '+', optnames[i].name);
        else str_printf(&b, "%-15s %s\n", optnames[i].name, *optnames[i].flag ? "on" : "off");
    }
    fd_write_all(1, b.s, b.len);
    str_free(&b);
}

char *opt_dollar_minus(void) {
    Str b;
    str_init(&b);
    for (int i = 0; i < NOPT; i++) if (*optnames[i].flag) str_putc(&b, optnames[i].letter);
    if (g_opt.i) str_putc(&b, 'i');
    if (g_opt.s) str_putc(&b, 's');
    if (g_opt.c) str_putc(&b, 'c');
    return str_take(&b);
}

static int bi_colon(int argc, char **argv) { (void)argc; (void)argv; return 0; }
static int bi_false(int argc, char **argv) { (void)argc; (void)argv; return 1; }

static int loop_count(int argc, char **argv, const char *name) {
    long n = 1;
    if (argc > 1) {
        char *end;
        n = strtol(argv[1], &end, 10);
        if (*end || n < 1) return -special_error(1, "%s: bad loop count", name);
    }
    if (g_loopdepth == 0) return 0;
    return n > g_loopdepth ? g_loopdepth : (int)n;
}

static int bi_break(int argc, char **argv) {
    int n = loop_count(argc, argv, "break");
    if (n < 0) return -n;
    g_break = n;
    return 0;
}

static int bi_continue(int argc, char **argv) {
    int n = loop_count(argc, argv, "continue");
    if (n < 0) return -n;
    g_continue = n;
    return 0;
}

static int parse_status(const char *s, int *out) {
    char *end;
    long v = strtol(s, &end, 10);
    if (!*s || *end || v < 0) return -1;
    *out = (int)(v & 255);
    return 0;
}

static int bi_return(int argc, char **argv) {
    int st = g_status;
    if (argc > 1 && parse_status(argv[1], &st) < 0) return special_error(2, "return: %s: illegal number", argv[1]);
    if (!g_funcdepth && !g_dotdepth) return special_error(1, "return: %s", "not in a function");
    g_status = st;
    g_return = 1;
    return st;
}

static int bi_exit(int argc, char **argv) {
    int st = g_status;
    if (argc > 1 && parse_status(argv[1], &st) < 0) return special_error(2, "exit: %s: illegal number", argv[1]);
    shell_exit(st);
}

static int export_like(int argc, char **argv, int flag) {
    int i = 1, ret = 0;
    if (i < argc && !strcmp(argv[i], "--")) i++;
    if (i < argc && !strcmp(argv[i], "-p")) i++;
    if (i < argc && argv[i][0] == '-' && argv[i][1])
        return special_error(2, "%s: bad option", argv[i]);
    if (i >= argc) {
        var_list(flag, flag == V_EXPORT, flag == V_READONLY);
        return 0;
    }
    for (; i < argc; i++) {
        const char *eq = strchr(argv[i], '=');
        size_t nl = eq ? (size_t)(eq - argv[i]) : strlen(argv[i]);
        if (!is_name(argv[i], nl)) { ret = special_error(1, "%s: bad variable name", argv[i]); continue; }
        char *name = xstrndup(argv[i], nl);
        if (eq) {
            if (var_set(name, eq + 1, flag) < 0) ret = special_error(1, "%s: is read only", name);
        } else {
            Var *v = var_lookup(name);
            if (!v) { var_export(name); v = var_lookup(name); v->flags &= ~V_EXPORT; }
            v->flags |= flag;
        }
        free(name);
    }
    return ret;
}

static int bi_export(int argc, char **argv) { return export_like(argc, argv, V_EXPORT); }
static int bi_readonly(int argc, char **argv) { return export_like(argc, argv, V_READONLY); }

static int bi_unset(int argc, char **argv) {
    int i = 1, funcs = 0, ret = 0;
    for (; i < argc && argv[i][0] == '-' && argv[i][1]; i++) {
        if (!strcmp(argv[i], "--")) { i++; break; }
        if (!strcmp(argv[i], "-f")) funcs = 1;
        else if (!strcmp(argv[i], "-v")) funcs = 0;
        else return special_error(2, "unset: %s: bad option", argv[i]);
    }
    for (; i < argc; i++) {
        if (funcs) { func_unset(argv[i]); continue; }
        if (var_unset(argv[i]) < 0) ret = special_error(1, "unset: %s: is read only", argv[i]);
    }
    return ret;
}

static int bi_set(int argc, char **argv) {
    if (argc == 1) { var_list(0, 0, 0); return 0; }
    int i = 1;
    for (; i < argc; i++) {
        const char *a = argv[i];
        if (a[0] != '-' && a[0] != '+') break;
        if (!strcmp(a, "--")) { i++; goto setpos; }
        if (!strcmp(a, "-")) { g_opt.x = g_opt.v = 0; i++; goto setpos; }
        int on = a[0] == '-';
        if (a[1] == 'o' && !a[2]) {
            if (i + 1 >= argc) { print_options(!on); continue; }
            if (set_option_name(argv[++i], on) < 0) return special_error(2, "set: %s: bad option", argv[i]);
            continue;
        }
        for (const char *p = a + 1; *p; p++)
            if (set_option_letter(*p, on) < 0) {
                char b[2] = {*p, 0};
                return special_error(2, "set: -%s: bad option", b);
            }
    }
    if (i >= argc) return 0;
setpos:
    pos_set(argv + i, argc - i);
    return 0;
}

static int bi_shift(int argc, char **argv) {
    int n = 1;
    if (argc > 1) {
        char *end;
        long v = strtol(argv[1], &end, 10);
        if (*end || v < 0) return special_error(2, "shift: %s: bad number", argv[1]);
        n = (int)v;
    }
    if (n > g_pos.n) return special_error(2, "shift: %s: can't shift that many", argc > 1 ? argv[1] : "1");
    for (int i = 0; i < n; i++) free(g_pos.v[i]);
    memmove(g_pos.v, g_pos.v + n, sizeof(char *) * (size_t)(g_pos.n - n + 1));
    g_pos.n -= n;
    return 0;
}

static int bi_eval(int argc, char **argv) {
    Str b;
    str_init(&b);
    for (int i = 1; i < argc; i++) {
        if (i > 1) str_putc(&b, ' ');
        str_puts(&b, argv[i]);
    }
    int st = b.s ? run_string(b.s, "eval") : 0;
    str_free(&b);
    return st;
}

static int bi_exec(int argc, char **argv) {
    int i = 1;
    if (i < argc && !strcmp(argv[i], "--")) i++;
    if (i >= argc) return 0;
    const char *file = argv[i];
    if (!strchr(file, '/')) {
        const char *p = path_search(file, var_get("PATH"));
        if (!p) return special_error(127, "exec: %s: not found", file);
        file = xstrdup(p);
    }
    char **env = var_environ(NULL);
    if (g_trace_fd >= 0) {
        Str b;
        str_init(&b);
        str_puts(&b, "\"path\":");
        json_str(&b, file);
        str_puts(&b, ",\"argv\":");
        json_argv(&b, argv + i, argc - i);
        trace_event("exec", "%s", b.s);
        str_free(&b);
    }
    execve(file, argv + i, env);
    int e = errno;
    sh_warn("exec: %s: %s", argv[i], strerror(e));
    if (!g_interactive) shell_exit(e == ENOENT ? 127 : 126);
    return e == ENOENT ? 127 : 126;
}

static int bi_dot(int argc, char **argv) {
    if (argc < 2) return special_error(2, "%s", ".: filename argument required");
    const char *file = argv[1];
    char *found = NULL;
    if (!strchr(file, '/')) {
        const char *path = var_get("PATH");
        const char *p = path ? path : "";
        Str b;
        str_init(&b);
        for (;;) {
            const char *colon = strchr(p, ':');
            size_t n = colon ? (size_t)(colon - p) : strlen(p);
            b.len = 0;
            if (n) str_putn(&b, p, n); else str_putc(&b, '.');
            str_putc(&b, '/');
            str_puts(&b, file);
            if (access(b.s, R_OK) == 0) { found = xstrdup(b.s); break; }
            if (!colon) break;
            p = colon + 1;
        }
        str_free(&b);
        if (!found) return special_error(1, ".: %s: not found", file);
        file = found;
    }
    int fd = open(file, O_RDONLY);
    if (fd < 0) { free(found); return special_error(1, ".: cannot open %s", argv[1]); }
    fd = fd_move_high(fd);
    fcntl(fd, F_SETFD, FD_CLOEXEC);
    Input *in = input_from_fd(fd, 0);
    g_dotdepth++;
    int saved_line = g_lineno;
    int st = run_input(in, 0);
    g_dotdepth--;
    g_lineno = saved_line;
    if (g_return) { g_return = 0; st = g_status; }
    input_free(in);
    close(fd);
    free(found);
    return st;
}

int bi_times(int argc, char **argv) {
    (void)argc; (void)argv;
    struct tms t;
    times(&t);
    long hz = sysconf(_SC_CLK_TCK);
    clock_t v[4] = {t.tms_utime, t.tms_stime, t.tms_cutime, t.tms_cstime};
    Str b;
    str_init(&b);
    for (int i = 0; i < 4; i++) {
        long ms = (long)((double)v[i] * 1000.0 / (double)hz);
        str_printf(&b, "%ldm%ld.%03lds%c", ms / 60000, (ms / 1000) % 60, ms % 1000, i % 2 ? '\n' : ' ');
    }
    fd_write_all(1, b.s, b.len);
    str_free(&b);
    return 0;
}

static int bi_local(int argc, char **argv) {
    if (!var_in_function()) { sh_warn("local: not in a function"); return 1; }
    for (int i = 1; i < argc; i++) {
        const char *eq = strchr(argv[i], '=');
        size_t nl = eq ? (size_t)(eq - argv[i]) : strlen(argv[i]);
        if (!is_name(argv[i], nl)) { sh_warn("local: %s: bad variable name", argv[i]); return 1; }
        char *name = xstrndup(argv[i], nl);
        var_local(name, eq ? eq + 1 : NULL);
        free(name);
    }
    return 0;
}

static int bi_pwd_wrap(int argc, char **argv) { return bi_pwd(argc, argv); }

static int bi_wait(int argc, char **argv) {
    if (argc < 2) return job_wait_all();
    int st = 0;
    for (int i = 1; i < argc; i++) st = job_wait_spec(argv[i]);
    return st;
}

static int bi_jobs(int argc, char **argv) { jobs_list(argc, argv); return 0; }
static int bi_fg(int argc, char **argv) { return jobs_fg(argc > 1 ? argv[1] : NULL, 0); }
static int bi_bg(int argc, char **argv) {
    int st = 0;
    if (argc < 2) return jobs_fg(NULL, 1);
    for (int i = 1; i < argc; i++) st |= jobs_fg(argv[i], 1);
    return st;
}
int bi_kill(int argc, char **argv) { return jobs_kill(argv, argc); }

static const Builtin table[] = {
    {".", bi_dot, 1}, {":", bi_colon, 1}, {"[", bi_test, 0}, {"alias", bi_alias, 0},
    {"bg", bi_bg, 0}, {"break", bi_break, 1}, {"cd", bi_cd, 0}, {"command", bi_command, 0},
    {"continue", bi_continue, 1}, {"echo", bi_echo, 0}, {"eval", bi_eval, 1}, {"exec", bi_exec, 1},
    {"exit", bi_exit, 1}, {"export", bi_export, 1}, {"false", bi_false, 0}, {"fg", bi_fg, 0},
    {"getopts", bi_getopts, 0}, {"hash", bi_hash, 0}, {"jobs", bi_jobs, 0}, {"kill", bi_kill, 0},
    {"local", bi_local, 0}, {"printf", bi_printf, 0}, {"pwd", bi_pwd_wrap, 0}, {"read", bi_read, 0},
    {"readonly", bi_readonly, 1}, {"return", bi_return, 1}, {"set", bi_set, 1}, {"shift", bi_shift, 1},
    {"test", bi_test, 0}, {"times", bi_times, 1}, {"trap", bi_trap, 1}, {"true", bi_colon, 0},
    {"type", bi_type, 0}, {"umask", bi_umask, 0}, {"unalias", bi_unalias, 0}, {"unset", bi_unset, 1},
    {"wait", bi_wait, 0},
};

const Builtin *builtin_find(const char *name) {
    for (size_t i = 0; i < sizeof table / sizeof table[0]; i++)
        if (!strcmp(table[i].name, name)) return &table[i];
    return NULL;
}

const Builtin *builtin_table(int *n) {
    *n = (int)(sizeof table / sizeof table[0]);
    return table;
}
