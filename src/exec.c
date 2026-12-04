/* Command execution (XCU 2.9): simple commands, pipelines, lists and the
 * compound commands. */
#include "tb.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

int g_break, g_continue, g_return, g_loopdepth, g_funcdepth, g_dotdepth;
int g_status, g_eflag_off, g_in_subshell;
pid_t g_rootpid, g_lastbg;
int g_interactive;
const char *g_arg0 = "tinderbox";
int g_lineno;
int g_command_ctx;
int g_command_p;
const char *external_path(const char *name, const char *path);
void job_set_cmd(Job *j, char *cmd);
char *node_text(Node *n);

/* Redirection saves are kept on a stack so an error can unwind them. */
static SaveFd **rstack;
static int rsp, rcap;

static void rpush(SaveFd *s) {
    if (rsp == rcap) {
        rcap = rcap ? rcap * 2 : 64;
        rstack = xrealloc(rstack, sizeof(SaveFd *) * (size_t)rcap);
    }
    rstack[rsp++] = s;
}
static void rpop_restore(void) { if (rsp > 0) redir_restore(rstack[--rsp]); }

typedef struct Snap { int rsp, scopes, funcdepth, loopdepth, eflag_off, dotdepth, cmdctx, expand_nest; } Snap;
extern int g_expand_nest;
int var_scope_depth(void);
void pos_stack_unwind(int funcdepth);

static void snap_take(Snap *s) {
    s->rsp = rsp;
    s->scopes = var_scope_depth();
    s->funcdepth = g_funcdepth;
    s->loopdepth = g_loopdepth;
    s->eflag_off = g_eflag_off;
    s->dotdepth = g_dotdepth;
    s->cmdctx = g_command_ctx;
    s->expand_nest = g_expand_nest;
}

static void snap_restore(Snap *s) {
    while (rsp > s->rsp) rpop_restore();
    while (var_scope_depth() > s->scopes) var_pop_scope();
    pos_stack_unwind(s->funcdepth);
    g_funcdepth = s->funcdepth;
    g_loopdepth = s->loopdepth;
    g_eflag_off = s->eflag_off;
    g_dotdepth = s->dotdepth;
    g_command_ctx = s->cmdctx;
    g_expand_nest = s->expand_nest;
    g_break = g_continue = g_return = 0;
}

void shell_unwind_all(void);
void shell_unwind_all(void) {
    Snap s = {0, 0, 0, 0, 0, 0, 0, 0};
    snap_restore(&s);
}

/* Positional parameters saved by function calls. */
static Positional posstack[1024];
static int posdepth[1024];
static int npos;

void pos_stack_unwind(int funcdepth) {
    while (npos > 0 && posdepth[npos - 1] > funcdepth) {
        npos--;
        pos_free(&g_pos);
        g_pos = posstack[npos];
    }
}

static int check_errexit(int status, Node *n) {
    (void)n;
    if (status != 0 && g_opt.e && g_eflag_off == 0) shell_exit(status);
    return status;
}

static void xtrace(char **assigns, int na, char **argv, int argc) {
    if (!g_opt.x) return;
    const char *ps4 = var_get("PS4");
    char *p = expand_prompt(ps4 ? ps4 : "+ ");
    Str b;
    str_init(&b);
    str_puts(&b, p);
    free(p);
    void shell_quote(Str *b, const char *s);
    for (int i = 0; i < na; i++) {
        if (i) str_putc(&b, ' ');
        const char *eq = strchr(assigns[i], '=');
        str_putn(&b, assigns[i], (size_t)(eq - assigns[i] + 1));
        shell_quote(&b, eq + 1);
    }
    for (int i = 0; i < argc; i++) {
        if (i || na) str_putc(&b, ' ');
        shell_quote(&b, argv[i]);
    }
    str_putc(&b, '\n');
    fd_write_all(2, b.s, b.len);
    str_free(&b);
}

static void exec_external(char **argv, StrVec *assigns) __attribute__((noreturn));
static void exec_external(char **argv, StrVec *assigns) {
    const char *pathvar = NULL;
    for (int i = 0; assigns && i < assigns->n; i++)
        if (!strncmp(assigns->v[i], "PATH=", 5)) pathvar = assigns->v[i] + 5;
    if (g_command_p) pathvar = "/usr/bin:/bin";
    const char *file = strchr(argv[0], '/') ? argv[0] : external_path(argv[0], pathvar);
    if (!file) {
        sh_warn("%s: not found", argv[0]);
        _exit(127);
    }
    char **env = var_environ(assigns);
    if (g_trace_fd >= 0) {
        Str b;
        str_init(&b);
        str_puts(&b, "\"path\":");
        json_str(&b, file);
        str_puts(&b, ",\"argv\":");
        int n = 0;
        while (argv[n]) n++;
        json_argv(&b, argv, n);
        trace_event("exec", "%s", b.s);
        str_free(&b);
    }
    execve(file, argv, env);
    int e = errno;
    if (e == ENOEXEC) {
        /* Run it as a script in this (already forked) shell. */
        int fd = open(file, O_RDONLY);
        if (fd >= 0) {
            fd = fd_move_high(fd);
            int n = 0;
            while (argv[n]) n++;
            g_arg0 = xstrdup(file);
            pos_set(argv + 1, n - 1);
            for (int i = 0; assigns && i < assigns->n; i++) var_set_assign(assigns->v[i], V_EXPORT);
            Input *in = input_from_fd(fd, 0);
            int st = run_input(in, 1);
            shell_exit(st);
        }
    }
    sh_warn("%s: %s", argv[0], strerror(e));
    _exit(e == ENOENT ? 127 : 126);
}

static int call_function(Node *fn, int argc, char **argv, StrVec *assigns) {
    if (npos >= 1024 || g_funcdepth > 900) { sh_warn("%s: function nesting too deep", argv[0]); return 2; }
    posstack[npos] = g_pos;
    posdepth[npos] = g_funcdepth + 1;
    npos++;
    g_pos.v = NULL;
    g_pos.n = 0;
    pos_set(argv + 1, argc - 1);
    var_push_scope();
    for (int i = 0; i < assigns->n; i++) {
        const char *eq = strchr(assigns->v[i], '=');
        char *name = xstrndup(assigns->v[i], (size_t)(eq - assigns->v[i]));
        var_local(name, eq + 1);
        var_export(name);
        free(name);
    }
    int saved_loop = g_loopdepth;
    g_loopdepth = 0;
    g_funcdepth++;
    arena_ref(fn->arena);
    if (g_trace_fd >= 0) {
        Str b;
        str_init(&b);
        str_puts(&b, "\"name\":");
        json_str(&b, argv[0]);
        trace_event("function", "%s", b.s);
        str_free(&b);
    }
    int st = eval_node(fn->a, 0);
    if (g_return) { g_return = 0; st = g_status; }
    g_break = g_continue = 0;
    arena_unref(fn->arena);
    g_funcdepth--;
    g_loopdepth = saved_loop;
    var_pop_scope();
    pos_stack_unwind(g_funcdepth);
    return st;
}

static int run_builtin(const Builtin *b, int argc, char **argv) {
    if (g_trace_fd >= 0) {
        Str s;
        str_init(&s);
        str_puts(&s, "\"argv\":");
        json_argv(&s, argv, argc);
        trace_event("builtin", "%s", s.s);
        str_free(&s);
    }
    return b->fn(argc, argv);
}

static int assign_all(StrVec *assigns, int flags) {
    for (int i = 0; i < assigns->n; i++)
        if (var_set_assign(assigns->v[i], flags) < 0) sh_errorf(1, NULL);
    return 0;
}

static int exec_simple(Node *n, int flags) {
    StrVec argv = {0}, assigns = {0};
    g_lineno = n->lineno;
    g_cmdsubst_ran = 0;
    g_command_p = 0;
    expand_words(n->words, n->nwords, &argv);
    int no_func = 0, via_command = 0;
    while (argv.n > 0 && strcmp(argv.v[0], "command") == 0) {
        int i = 1, opt_v = 0;
        while (i < argv.n && argv.v[i][0] == '-' && argv.v[i][1]) {
            if (!strcmp(argv.v[i], "--")) { i++; break; }
            if (strchr(argv.v[i], 'v') || strchr(argv.v[i], 'V')) opt_v = 1;
            if (strchr(argv.v[i], 'p')) g_command_p = 1;
            i++;
        }
        if (opt_v || i >= argv.n) break;
        for (int k = 0; k < i; k++) free(argv.v[k]);
        memmove(argv.v, argv.v + i, sizeof(char *) * (size_t)(argv.n - i + 1));
        argv.n -= i;
        no_func = 1;
        via_command = 1;
    }
    for (int i = 0; argv.n > 0 && i < n->nassigns; i++) {
        const char *eq = strchr(n->assigns[i], '=');
        char *val = expand_single(eq + 1, EX_ASSIGN);
        Str s;
        str_init(&s);
        str_putn(&s, n->assigns[i], (size_t)(eq - n->assigns[i] + 1));
        str_puts(&s, val);
        free(val);
        sv_push(&assigns, str_take(&s));
    }
    int status = 0;
    if (argv.n == 0) {
        /* Assignments alone: expanded and performed left to right. */
        for (int i = 0; i < n->nassigns; i++) {
            const char *eq = strchr(n->assigns[i], '=');
            char *val = expand_single(eq + 1, EX_ASSIGN);
            char *nm = xstrndup(n->assigns[i], (size_t)(eq - n->assigns[i]));
            Str s;
            str_init(&s);
            str_printf(&s, "%s=%s", nm, val);
            sv_push(&assigns, str_take(&s));
            if (var_set(nm, val, 0) < 0) { free(nm); free(val); sh_errorf(1, "%s: is read only", n->assigns[i]); }
            free(nm);
            free(val);
        }
        xtrace(assigns.v, assigns.n, NULL, 0);
        SaveFd *save = NULL;
        int r = redir_apply(n->redirs, &save);
        redir_restore(save);
        if (r < 0) {
            status = 1;
        } else {
            assign_all(&assigns, 0);
            status = g_cmdsubst_ran ? g_cmdsubst_status : 0;
        }
        sv_free(&argv);
        sv_free(&assigns);
        return status;
    }
    xtrace(assigns.v, assigns.n, argv.v, argv.n);
    const Builtin *b = builtin_find(argv.v[0]);
    Node *fn = (no_func || (b && b->special)) ? NULL : func_lookup(argv.v[0]);
    if (b && b->special && !fn) {
        int is_exec = strcmp(argv.v[0], "exec") == 0;
        SaveFd *save = NULL;
        if (redir_apply(n->redirs, &save) < 0) {
            redir_restore(save);
            sv_free(&argv);
            sv_free(&assigns);
            if (!via_command) sh_errorf(2, NULL);
            return 2;
        }
        rpush(save);
        if (via_command) {
            /* command(1) keeps the shell alive on special-builtin errors and
             * makes the assignments temporary. */
            var_push_scope();
            for (int i = 0; i < assigns.n; i++) {
                const char *eq = strchr(assigns.v[i], '=');
                char *nm = xstrndup(assigns.v[i], (size_t)(eq - assigns.v[i]));
                var_local(nm, eq + 1);
                free(nm);
            }
            Snap sn;
            snap_take(&sn);
            ErrJmp ej;
            ERR_PUSH(ej);
            g_command_ctx++;
            if (setjmp(ej.jb) == 0) status = run_builtin(b, argv.n, argv.v);
            else { snap_restore(&sn); status = g_status ? g_status : 2; }
            g_command_ctx--;
            ERR_POP(ej);
            var_pop_scope();
        } else {
            assign_all(&assigns, is_exec ? V_EXPORT : 0);
            status = run_builtin(b, argv.n, argv.v);
        }
        if (is_exec && argv.n == 1) {
            /* exec without a command: redirections stay in effect. */
            rsp--;
            for (SaveFd *s = save; s;) {
                SaveFd *nx = s->next;
                if (s->saved >= 0) close(s->saved);
                free(s);
                s = nx;
            }
        } else {
            rpop_restore();
        }
        sv_free(&argv);
        sv_free(&assigns);
        return status;
    }
    if (fn || b) {
        SaveFd *save = NULL;
        if (redir_apply(n->redirs, &save) < 0) {
            redir_restore(save);
            sv_free(&argv);
            sv_free(&assigns);
            return 1;
        }
        rpush(save);
        if (fn) {
            status = call_function(fn, argv.n, argv.v, &assigns);
        } else {
            var_push_scope();
            for (int i = 0; i < assigns.n; i++) {
                const char *eq = strchr(assigns.v[i], '=');
                char *nm = xstrndup(assigns.v[i], (size_t)(eq - assigns.v[i]));
                var_local(nm, eq + 1);
                var_export(nm);
                free(nm);
            }
            status = run_builtin(b, argv.n, argv.v);
            var_pop_scope();
        }
        rpop_restore();
        sv_free(&argv);
        sv_free(&assigns);
        return status;
    }
    /* External command. */
    const char *pathvar = NULL;
    for (int i = 0; i < assigns.n; i++)
        if (!strncmp(assigns.v[i], "PATH=", 5)) pathvar = assigns.v[i] + 5;
    if (g_command_p) pathvar = "/usr/bin:/bin";
    if (!strchr(argv.v[0], '/') && !external_path(argv.v[0], pathvar)) {
        SaveFd *save = NULL;
        int r = redir_apply(n->redirs, &save);
        if (r == 0) sh_warn("%s: not found", argv.v[0]);
        redir_restore(save);
        g_command_p = 0;
        sv_free(&argv);
        sv_free(&assigns);
        return 127;
    }
    if ((flags & EV_EXIT) && !trap_get(0)) {
        if (redir_apply(n->redirs, NULL) < 0) _exit(1);
        exec_external(argv.v, &assigns);
    }
    char **targets = redir_expand(n->redirs);
    Job *job = job_new(0);
    job_set_cmd(job, node_text(n));
    pid_t pid = sh_fork(job, 0);
    if (pid == 0) {
        if (redir_apply_expanded(n->redirs, NULL, targets) < 0) _exit(1);
        exec_external(argv.v, &assigns);
    }
    redir_free_expanded(n->redirs, targets);
    status = job_wait_fg(job);
    sv_free(&argv);
    sv_free(&assigns);
    return status;
}

static int eval_pipe(Node *n, int flags) {
    if (n->ncmds == 1) {
        if (n->bang) g_eflag_off++;
        int st = eval_node(n->cmds[0], flags & ~EV_EXIT);
        if (n->bang) { g_eflag_off--; st = !st; }
        return st;
    }
    Job *job = job_new(0);
    job_set_cmd(job, node_text(n));
    int prev = -1;
    for (int i = 0; i < n->ncmds; i++) {
        int p[2] = {-1, -1};
        if (i < n->ncmds - 1 && pipe(p) < 0) {
            /* Out of descriptors: reap the stages already started. */
            sh_warn("pipe: %s", strerror(errno));
            if (prev >= 0) close(prev);
            job_wait_fg(job);
            return 1;
        }
        if (g_trace_fd >= 0 && p[0] >= 0) trace_event("pipe", "\"read\":%d,\"write\":%d", p[0], p[1]);
        pid_t pid = sh_fork(job, 0);
        if (pid == 0) {
            if (prev >= 0) { dup2(prev, 0); close(prev); }
            if (p[1] >= 0) { close(p[0]); dup2(p[1], 1); close(p[1]); }
            int st = eval_node(n->cmds[i], EV_EXIT);
            shell_exit(st);
        }
        if (prev >= 0) close(prev);
        if (p[1] >= 0) close(p[1]);
        prev = p[0];
    }
    if (n->bang) g_eflag_off++;
    int st = job_wait_fg(job);
    if (n->bang) { g_eflag_off--; st = !st; }
    return st;
}

static int eval_loop(Node *n, int until) {
    int st = 0;
    g_loopdepth++;
    for (;;) {
        g_eflag_off++;
        int c = eval_node(n->a, 0);
        g_eflag_off--;
        if (g_return) break;
        if (g_break) { g_break--; break; }
        if (g_continue) { if (--g_continue) break; continue; }
        if (until ? c == 0 : c != 0) break;
        st = eval_node(n->b, 0);
        if (g_return) break;
        if (g_break) { g_break--; break; }
        if (g_continue) { if (--g_continue) break; }
        if (trap_pending()) run_pending_traps();
    }
    g_loopdepth--;
    return st;
}

static int eval_for(Node *n) {
    StrVec items = {0};
    if (n->has_in) expand_words(n->words, n->nwords, &items);
    else for (int i = 0; i < g_pos.n; i++) sv_push(&items, xstrdup(g_pos.v[i]));
    int st = 0;
    g_loopdepth++;
    for (int i = 0; i < items.n; i++) {
        if (var_set(n->name, items.v[i], 0) < 0) { sv_free(&items); g_loopdepth--; sh_errorf(1, "%s: is read only", n->name); }
        st = eval_node(n->b, 0);
        if (g_return) break;
        if (g_break) { g_break--; break; }
        if (g_continue) { if (--g_continue) break; }
    }
    g_loopdepth--;
    sv_free(&items);
    return st;
}

static int eval_case(Node *n) {
    char *w = expand_single(n->name, 0);
    int st = 0;
    for (CaseItem *it = n->items; it; it = it->next) {
        for (int i = 0; i < it->npats; i++) {
            char *pat = expand_pattern(it->pats[i]);
            int m = pmatch(pat, w, 0);
            free(pat);
            if (m) {
                free(w);
                return it->body ? eval_node(it->body, 0) : 0;
            }
        }
    }
    free(w);
    return st;
}

static int eval_async(Node *n) {
    Job *job = job_new(1);
    job_set_cmd(job, node_text(n->a));
    pid_t pid = sh_fork(job, 1);
    if (pid == 0) {
        if (!g_monitor) {
            signal(SIGINT, SIG_IGN);
            signal(SIGQUIT, SIG_IGN);
            /* POSIX: without job control, stdin defaults to /dev/null. */
            int fd = open("/dev/null", O_RDONLY);
            if (fd >= 0 && fd != 0) { dup2(fd, 0); close(fd); }
        }
        int st = eval_node(n->a, EV_EXIT);
        shell_exit(st);
    }
    g_lastbg = pid;
    return 0;
}

/* Lists are left-deep trees ((a ; b) ; c). Walking the left spine into an
 * array keeps the recursion depth constant however long the list is. */
typedef struct Spine { Node *small[32]; Node **v; int n, cap; } Spine;

static void spine_collect(Spine *sp, Node *n, int t1, int t2) {
    sp->v = sp->small;
    sp->n = 0;
    sp->cap = 32;
    while ((n->type == t1 || n->type == t2) && !n->redirs) {
        if (sp->n == sp->cap) {
            Node **bigger = xmalloc(sizeof(Node *) * (size_t)sp->cap * 2);
            memcpy(bigger, sp->v, sizeof(Node *) * (size_t)sp->n);
            if (sp->v != sp->small) free(sp->v);
            sp->v = bigger;
            sp->cap *= 2;
        }
        sp->v[sp->n++] = n;
        n = n->a;
    }
}

static void spine_free(Spine *sp) { if (sp->v != sp->small) free(sp->v); }

static int eval_seq(Node *n, int flags) {
    Spine sp;
    spine_collect(&sp, n, N_SEQ, N_SEQ);
    /* sp.v[0] is n itself; the leftmost command is the a of the last. */
    int st = eval_node(sp.v[sp.n - 1]->a, 0);
    for (int i = sp.n - 1; i >= 0; i--) {
        if (g_break || g_continue || g_return) { st = g_status; break; }
        st = eval_node(sp.v[i]->b, i == 0 ? flags : 0);
    }
    spine_free(&sp);
    return st;
}

/* Every operand but the last is a left side of && or ||, where set -e is
 * suppressed (XCU 2.8.1). */
static int eval_and_or(Node *n, int flags) {
    Spine sp;
    spine_collect(&sp, n, N_AND, N_OR);
    g_eflag_off++;
    int st = eval_node(sp.v[sp.n - 1]->a, 0);
    g_eflag_off--;
    for (int i = sp.n - 1; i >= 0; i--) {
        if (g_break || g_continue || g_return) break;
        if ((sp.v[i]->type == N_AND) != (st == 0)) continue;
        if (i == 0) {
            st = eval_node(sp.v[i]->b, flags);
        } else {
            g_eflag_off++;
            st = eval_node(sp.v[i]->b, 0);
            g_eflag_off--;
        }
    }
    spine_free(&sp);
    return st;
}

int eval_node(Node *n, int flags) {
    if (!n) return 0;
    if (g_opt.n && !g_interactive) return 0;
    if (trap_pending()) run_pending_traps();
    int st = 0;
    SaveFd *save = NULL;
    int redirected = 0;
    if (n->redirs && n->type != N_CMD && n->type != N_SUBSHELL) {
        if (redir_apply(n->redirs, &save) < 0) {
            redir_restore(save);
            g_status = 1;
            return check_errexit(1, n);
        }
        rpush(save);
        redirected = 1;
    }
    switch (n->type) {
    case N_CMD:
        st = exec_simple(n, flags);
        g_status = st;
        check_errexit(st, n);
        break;
    case N_PIPE:
        st = eval_pipe(n, flags);
        g_status = st;
        if (!n->bang) check_errexit(st, n);
        break;
    case N_AND:
    case N_OR:
        st = eval_and_or(n, flags);
        break;
    case N_SEQ:
        st = eval_seq(n, flags);
        break;
    case N_ASYNC:
        st = eval_async(n);
        break;
    case N_SUBSHELL:
        if (flags & EV_EXIT) {
            if (redir_apply(n->redirs, NULL) < 0) shell_exit(1);
            st = eval_node(n->a, EV_EXIT);
            shell_exit(st);
        } else {
            char **targets = redir_expand(n->redirs);
            Job *job = job_new(0);
            pid_t pid = sh_fork(job, 0);
            if (pid == 0) {
                if (redir_apply_expanded(n->redirs, NULL, targets) < 0) shell_exit(1);
                st = eval_node(n->a, EV_EXIT);
                shell_exit(st);
            }
            redir_free_expanded(n->redirs, targets);
            st = job_wait_fg(job);
        }
        g_status = st;
        check_errexit(st, n);
        break;
    case N_BRACE:
        st = eval_node(n->a, flags);
        break;
    case N_IF:
        g_eflag_off++;
        st = eval_node(n->a, 0);
        g_eflag_off--;
        if (g_break || g_continue || g_return) break;
        if (st == 0) st = eval_node(n->b, flags);
        else if (n->c) st = eval_node(n->c, flags);
        else st = 0;
        break;
    case N_WHILE:
    case N_UNTIL:
        st = eval_loop(n, n->type == N_UNTIL);
        break;
    case N_FOR:
        st = eval_for(n);
        break;
    case N_CASE:
        st = eval_case(n);
        break;
    case N_FUNC:
        func_define(n->name, n);
        st = 0;
        break;
    default:
        break;
    }
    if (redirected) rpop_restore();
    if (!g_return) g_status = st;
    else st = g_status;
    return st;
}
