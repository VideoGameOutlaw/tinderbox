/* Signals and traps (XCU 2.14 trap): handlers only record the signal;
 * actions run between commands, with $? preserved. */
#include "tb.h"

#include <signal.h>
#include <stdlib.h>
#include <string.h>

#define NSIG_TB 65
volatile int g_gotsig[NSIG_TB];
volatile int g_anysig;
int g_in_trap;
static char *traps[NSIG_TB];        /* NULL: default; "": ignore */
static int ignored_at_entry[NSIG_TB];

static void on_signal(int sig) {
    if (sig > 0 && sig < NSIG_TB) g_gotsig[sig] = 1;
    g_anysig = 1;
}

static void install(int sig, void (*fn)(int)) {
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = fn;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0; /* no SA_RESTART: waits and reads see EINTR */
    sigaction(sig, &sa, NULL);
}

/* The handling a signal gets when no trap is set for it. */
static void default_handling(int sig) {
    if (g_interactive && (sig == SIGINT)) { install(sig, on_signal); return; }
    if (g_interactive && (sig == SIGQUIT || sig == SIGTERM)) { install(sig, SIG_IGN); return; }
    if (g_monitor && (sig == SIGTSTP || sig == SIGTTIN || sig == SIGTTOU)) { install(sig, SIG_IGN); return; }
    install(sig, SIG_DFL);
}

void sig_init(void) {
    for (int s = 1; s < NSIG_TB; s++) {
        struct sigaction old;
        if (sigaction(s, NULL, &old) == 0 && old.sa_handler == SIG_IGN) ignored_at_entry[s] = 1;
    }
    if (g_interactive) {
        install(SIGINT, on_signal);
        install(SIGQUIT, SIG_IGN);
        install(SIGTERM, SIG_IGN);
    }
    signal(SIGPIPE, ignored_at_entry[SIGPIPE] ? SIG_IGN : SIG_DFL);
}

const char *trap_get(int sig) { return sig >= 0 && sig < NSIG_TB ? traps[sig] : NULL; }

void trap_set(int sig, const char *action) {
    if (sig < 0 || sig >= NSIG_TB) return;
    if (sig != 0 && ignored_at_entry[sig] && !g_interactive) return;
    free(traps[sig]);
    traps[sig] = action ? xstrdup(action) : NULL;
    if (sig == 0) return;
    if (!action) default_handling(sig);
    else if (!*action) install(sig, SIG_IGN);
    else install(sig, on_signal);
}

int trap_pending(void) { return g_anysig; }

void run_pending_traps(void) {
    if (g_in_trap || !g_anysig) return;
    g_anysig = 0;
    for (int s = 1; s < NSIG_TB; s++) {
        if (!g_gotsig[s]) continue;
        g_gotsig[s] = 0;
        if (traps[s] && *traps[s]) {
            int saved = g_status;
            g_in_trap = 1;
            char *act = xstrdup(traps[s]);
            run_string(act, "trap");
            free(act);
            g_in_trap = 0;
            g_status = saved;
        } else if (s == SIGINT && g_interactive && !traps[s]) {
            fd_write_all(2, "\n", 1);
            sh_errorf(130, NULL);
        }
    }
}

void trap_exit(void) {
    char *act = traps[0];
    if (!act) return;
    traps[0] = NULL;
    if (*act) {
        g_in_trap = 1;
        ErrJmp ej;
        ERR_PUSH(ej);
        if (setjmp(ej.jb) == 0) run_string(act, "EXIT");
        ERR_POP(ej);
        g_in_trap = 0;
    }
    free(act);
}

void traps_child_reset(void) {
    for (int s = 0; s < NSIG_TB; s++) {
        if (traps[s] && *traps[s]) {
            free(traps[s]);
            traps[s] = NULL;
            if (s) install(s, SIG_DFL);
        }
        g_gotsig[s] = 0;
    }
    g_anysig = 0;
}

void trap_list(void) {
    void shell_quote(Str *b, const char *s);
    Str b;
    str_init(&b);
    for (int s = 0; s < NSIG_TB; s++) {
        if (!traps[s]) continue;
        const char *nm = sig_name(s);
        if (!nm) continue;
        str_puts(&b, "trap -- ");
        if (*traps[s]) shell_quote(&b, traps[s]);
        else str_puts(&b, "''");
        str_printf(&b, " %s\n", nm);
    }
    if (b.len) fd_write_all(1, b.s, b.len);
    str_free(&b);
}

int bi_trap(int argc, char **argv) {
    int i = 1;
    if (i < argc && !strcmp(argv[i], "--")) i++;
    if (i >= argc) { trap_list(); return 0; }
    if (!strcmp(argv[i], "-p")) { trap_list(); return 0; }
    const char *action = argv[i];
    int reset = 0;
    /* "trap n ..." where n is an unsigned integer resets those signals. */
    char *end;
    strtol(action, &end, 10);
    if (!*end && *action) reset = 1;
    else i++;
    if (!strcmp(action, "-")) reset = 1;
    int ret = 0;
    for (; i < argc; i++) {
        int sig = sig_from_name(argv[i]);
        if (sig < 0 || sig == SIGKILL || sig == SIGSTOP) {
            sh_warn("trap: %s: bad trap", argv[i]);
            ret = 1;
            continue;
        }
        trap_set(sig, reset ? NULL : action);
    }
    return ret;
}
