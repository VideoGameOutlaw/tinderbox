/* Processes and job control: forking with process groups, waiting,
 * terminal ownership (tcsetpgrp), the job table and job specs. */
#include "tb.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

enum { P_RUNNING, P_STOPPED, P_DONE };

struct Job {
    int id, bg, n, cap, notified, intable;
    pid_t pgid;
    pid_t *pids;           /* one entry per process; grows with the pipeline */
    int *status, *state;
    char *cmd;
    struct termios tmodes; int have_tmodes;
    Job *next;
};

int g_monitor;
int g_ttyfd = -1;
pid_t g_shell_pgid;
static Job *jobs;
static Job *curjob, *prevjob;
static struct termios shell_tmodes;
static int have_shell_tmodes;

void job_set_cmd(Job *j, char *cmd);
void job_set_cmd(Job *j, char *cmd) { if (j) { free(j->cmd); j->cmd = cmd; } else free(cmd); }

void jobs_init(int monitor) {
    g_monitor = 0;
    if (!monitor) return;
    int fd = -1;
    for (int i = 0; i < 3 && fd < 0; i++) if (isatty(i)) fd = i;
    if (fd < 0) { sh_warn("no job control: not a terminal"); return; }
    g_ttyfd = fcntl(fd, F_DUPFD, 10);
    if (g_ttyfd < 0) return;
    fcntl(g_ttyfd, F_SETFD, FD_CLOEXEC);
    /* Wait until we are in the foreground, then take our own group. */
    for (;;) {
        pid_t fg = tcgetpgrp(g_ttyfd);
        if (fg < 0) { sh_warn("no job control: %s", strerror(errno)); return; }
        if (fg == getpgrp()) break;
        kill(0, SIGTTIN);
    }
    signal(SIGTSTP, SIG_IGN);
    signal(SIGTTIN, SIG_IGN);
    signal(SIGTTOU, SIG_IGN);
    g_shell_pgid = getpid();
    if (getpgrp() != g_shell_pgid) setpgid(0, g_shell_pgid);
    tcsetpgrp(g_ttyfd, g_shell_pgid);
    if (tcgetattr(g_ttyfd, &shell_tmodes) == 0) have_shell_tmodes = 1;
    g_monitor = 1;
}

static int next_id(void) {
    int id = 1;
    for (;;) {
        int used = 0;
        for (Job *j = jobs; j; j = j->next) if (j->id == id) used = 1;
        if (!used) return id;
        id++;
    }
}

Job *job_new(int bg) {
    Job *j = xmalloc(sizeof *j);
    memset(j, 0, sizeof *j);
    j->bg = bg;
    j->id = next_id();
    j->intable = 1;
    j->next = jobs;
    jobs = j;
    return j;
}

static void job_unlink(Job *j) {
    for (Job **pj = &jobs; *pj; pj = &(*pj)->next)
        if (*pj == j) { *pj = j->next; break; }
    if (curjob == j) { curjob = prevjob; prevjob = NULL; }
    if (prevjob == j) prevjob = NULL;
}

static void job_release(Job *j) {
    free(j->cmd);
    free(j->pids);
    free(j->status);
    free(j->state);
    free(j);
}

void job_free(Job *j) {
    job_unlink(j);
    job_release(j);
}

int job_count(void) {
    int n = 0;
    for (Job *j = jobs; j; j = j->next) n++;
    return n;
}

void jobs_child_reset(void) {
    while (jobs) {
        Job *j = jobs;
        jobs = j->next;
        job_release(j);
    }
    curjob = prevjob = NULL;
}

pid_t sh_fork(Job *job, int bg) {
    /* An interactive shell ignores SIGTERM and SIGQUIT; a child inherits that until it resets its
       signals below. If `kill %n` arrived in that window the signal would be lost, so the parent
       waits on a pipe until the child has reset them (the child closes its end when it is ready). */
    int sync[2] = {-1, -1};
    if (g_interactive && pipe(sync) < 0) sync[0] = sync[1] = -1;
    pid_t pid = fork();
    if (pid < 0) {
        if (sync[0] >= 0) { close(sync[0]); close(sync[1]); }
        sh_errorf(2, "fork: %s", strerror(errno));
    }
    if (pid == 0) {
        int was_monitor = g_monitor;
        g_in_subshell = 1;
        g_errjmp = NULL;
        if (was_monitor && job) {
            pid_t pg = job->pgid ? job->pgid : getpid();
            setpgid(0, pg);
            if (!bg) tcsetpgrp(g_ttyfd, pg);
            signal(SIGTSTP, SIG_DFL);
            signal(SIGTTIN, SIG_DFL);
            signal(SIGTTOU, SIG_DFL);
        }
        if (g_interactive) {
            signal(SIGINT, SIG_DFL);
            signal(SIGQUIT, SIG_DFL);
            signal(SIGTERM, SIG_DFL);
        }
        g_monitor = 0;
        g_interactive = 0;
        jobs_child_reset();
        traps_child_reset();
        if (sync[0] >= 0) { close(sync[0]); close(sync[1]); }  /* signals are reset: release the parent */
        if (g_trace_fd >= 0) trace_event("fork", "\"parent\":%ld", (long)getppid());
        return 0;
    }
    if (sync[0] >= 0) {
        char c;
        close(sync[1]);
        while (read(sync[0], &c, 1) < 0 && errno == EINTR) {}
        close(sync[0]);
    }
    if (job) {
        if (g_monitor) {
            if (!job->pgid) job->pgid = pid;
            setpgid(pid, job->pgid);
        }
        if (job->n == job->cap) {
            job->cap = job->cap ? job->cap * 2 : 4;
            job->pids = xrealloc(job->pids, sizeof(pid_t) * (size_t)job->cap);
            job->status = xrealloc(job->status, sizeof(int) * (size_t)job->cap);
            job->state = xrealloc(job->state, sizeof(int) * (size_t)job->cap);
        }
        job->pids[job->n] = pid;
        job->status[job->n] = 0;
        job->state[job->n] = P_RUNNING;
        job->n++;
        if (bg) {
            prevjob = curjob;
            curjob = job;
            if (g_interactive && g_monitor) {
                char buf[64];
                int l = snprintf(buf, sizeof buf, "[%d] %ld\n", job->id, (long)pid);
                fd_write_all(2, buf, (size_t)l);
            }
        }
    }
    return pid;
}

static void record(pid_t pid, int st) {
    for (Job *j = jobs; j; j = j->next)
        for (int i = 0; i < j->n; i++)
            if (j->pids[i] == pid) {
                if (WIFSTOPPED(st)) { j->state[i] = P_STOPPED; j->notified = 0; }
#ifdef WIFCONTINUED
                else if (WIFCONTINUED(st)) j->state[i] = P_RUNNING;
#endif
                else { j->state[i] = P_DONE; j->status[i] = st; }
                return;
            }
}

static int job_done(Job *j) {
    for (int i = 0; i < j->n; i++) if (j->state[i] != P_DONE) return 0;
    return 1;
}

static int job_stopped(Job *j) {
    int any = 0;
    for (int i = 0; i < j->n; i++) {
        if (j->state[i] == P_RUNNING) return 0;
        if (j->state[i] == P_STOPPED) any = 1;
    }
    return any;
}

static int status_code(int st) {
    if (WIFEXITED(st)) return WEXITSTATUS(st);
    if (WIFSIGNALED(st)) return 128 + WTERMSIG(st);
    if (WIFSTOPPED(st)) return 128 + WSTOPSIG(st);
    return 0;
}

static int job_status(Job *j) {
    if (j->n == 0) return 0;
    return status_code(j->status[j->n - 1]);
}

static const char *state_text(Job *j, char *buf, size_t n) {
    if (job_stopped(j)) return "Stopped";
    if (!job_done(j)) return "Running";
    int st = j->n ? j->status[j->n - 1] : 0;
    if (WIFSIGNALED(st)) {
        const char *s = sig_name(WTERMSIG(st));
        snprintf(buf, n, "%s", s ? s : "Signal");
        return buf;
    }
    if (WEXITSTATUS(st)) { snprintf(buf, n, "Done(%d)", WEXITSTATUS(st)); return buf; }
    return "Done";
}

static void print_job(Job *j, int fd) {
    char buf[64];
    Str b;
    str_init(&b);
    str_printf(&b, "[%d]%c  %-24s%s\n", j->id, j == curjob ? '+' : j == prevjob ? '-' : ' ',
               state_text(j, buf, sizeof buf), j->cmd ? j->cmd : "");
    fd_write_all(fd, b.s, b.len);
    str_free(&b);
}

/* Wait for a foreground job; returns the status of its last process. */
int job_wait_fg(Job *j) {
    while (!job_done(j) && !(g_monitor && job_stopped(j))) {
        int st;
        pid_t pid = waitpid(-1, &st, g_monitor ? WUNTRACED : 0);
        if (pid < 0) {
            if (errno == EINTR) continue;
            break;
        }
        record(pid, st);
        if (g_trace_fd >= 0) trace_event("wait", "\"child\":%ld,\"status\":%d", (long)pid, status_code(st));
    }
    int code = job_status(j);
    if (g_monitor) {
        tcsetpgrp(g_ttyfd, g_shell_pgid);
        if (job_stopped(j)) {
            if (tcgetattr(g_ttyfd, &j->tmodes) == 0) j->have_tmodes = 1;
            if (have_shell_tmodes) tcsetattr(g_ttyfd, TCSADRAIN, &shell_tmodes);
            j->bg = 1;
            prevjob = curjob;
            curjob = j;
            fd_write_all(2, "\n", 1);
            print_job(j, 2);
            for (int i = 0; i < j->n; i++)
                if (j->state[i] == P_STOPPED) { code = 128 + SIGTSTP; break; }
            return code;
        }
        if (have_shell_tmodes) tcsetattr(g_ttyfd, TCSADRAIN, &shell_tmodes);
        int last = j->n ? j->status[j->n - 1] : 0;
        if (g_interactive && WIFSIGNALED(last) && WTERMSIG(last) == SIGINT) fd_write_all(2, "\n", 1);
    }
    job_free(j);
    return code;
}

void jobs_reap(int notify) {
    for (;;) {
        int st;
        pid_t pid = waitpid(-1, &st, WNOHANG | (g_monitor ? WUNTRACED : 0));
        if (pid <= 0) break;
        record(pid, st);
    }
    if (!notify || !g_interactive) return;
    for (Job *j = jobs; j;) {
        Job *n = j->next;
        if (j->bg && job_done(j)) {
            print_job(j, 2);
            job_free(j);
        } else if (job_stopped(j) && !j->notified) {
            j->notified = 1;
        }
        j = n;
    }
}

Job *job_by_spec(const char *spec) {
    if (!spec || !strcmp(spec, "%%") || !strcmp(spec, "%+") || !strcmp(spec, "%")) return curjob;
    if (!strcmp(spec, "%-")) return prevjob;
    if (spec[0] == '%') {
        const char *s = spec + 1;
        if (*s >= '0' && *s <= '9') {
            int id = atoi(s);
            for (Job *j = jobs; j; j = j->next) if (j->id == id) return j;
            return NULL;
        }
        Job *found = NULL;
        for (Job *j = jobs; j; j = j->next) {
            const char *c = j->cmd ? j->cmd : "";
            if (s[0] == '?' ? strstr(c, s + 1) != NULL : strncmp(c, s, strlen(s)) == 0) {
                if (found) return NULL;
                found = j;
            }
        }
        return found;
    }
    pid_t pid = (pid_t)atol(spec);
    for (Job *j = jobs; j; j = j->next)
        for (int i = 0; i < j->n; i++) if (j->pids[i] == pid) return j;
    return NULL;
}

void jobs_list(int argc, char **argv) {
    jobs_reap(0);
    int pflag = argc > 1 && !strcmp(argv[1], "-p");
    int first = pflag ? 2 : 1;
    if (argc > first && !strcmp(argv[first], "-l")) first++;
    /* List oldest first. */
    Job *list[512];
    int n = 0;
    for (Job *j = jobs; j && n < 512; j = j->next) if (j->bg) list[n++] = j;
    for (int i = n - 1; i >= 0; i--) {
        Job *j = list[i];
        int wanted = argc <= first;
        for (int k = first; k < argc; k++) if (job_by_spec(argv[k]) == j) wanted = 1;
        if (!wanted) continue;
        if (pflag) {
            char buf[32];
            int l = snprintf(buf, sizeof buf, "%ld\n", (long)(j->pgid ? j->pgid : j->pids[0]));
            fd_write_all(1, buf, (size_t)l);
        } else {
            print_job(j, 1);
        }
        if (job_done(j)) job_free(j);
    }
}

int jobs_fg(const char *spec, int bg) {
    if (!g_monitor) { sh_warn("%s: no job control", bg ? "bg" : "fg"); return 1; }
    Job *j = job_by_spec(spec);
    if (!j) { sh_warn("%s: no such job", spec ? spec : "current"); return 1; }
    Str b;
    str_init(&b);
    if (bg) str_printf(&b, "[%d] %s &\n", j->id, j->cmd ? j->cmd : "");
    else str_printf(&b, "%s\n", j->cmd ? j->cmd : "");
    fd_write_all(1, b.s, b.len);
    str_free(&b);
    for (int i = 0; i < j->n; i++) if (j->state[i] == P_STOPPED) j->state[i] = P_RUNNING;
    if (bg) {
        j->bg = 1;
        kill(-j->pgid, SIGCONT);
        return 0;
    }
    j->bg = 0;
    if (j->have_tmodes) {
        struct termios now;
        if (tcgetattr(g_ttyfd, &now) != 0 || memcmp(&now, &j->tmodes, sizeof now) != 0)
            tcsetattr(g_ttyfd, TCSADRAIN, &j->tmodes);
    }
    tcsetpgrp(g_ttyfd, j->pgid);
    kill(-j->pgid, SIGCONT);
    return job_wait_fg(j);
}

/* wait for one process or job; returns its status, or 128+n on a trap. */
static int wait_job(Job *j) {
    while (!job_done(j)) {
        int st;
        pid_t pid = waitpid(-1, &st, 0);
        if (pid < 0) {
            if (errno == EINTR) {
                if (trap_pending()) {
                    for (int s = 1; s < 65; s++) if (g_gotsig[s]) return 128 + s;
                }
                continue;
            }
            break;
        }
        record(pid, st);
    }
    int code = job_status(j);
    job_free(j);
    return code;
}

int job_wait_spec(const char *spec) {
    Job *j = job_by_spec(spec);
    if (!j) {
        if (spec[0] != '%') {
            /* Unknown process: try waiting for it directly. */
            int st;
            pid_t pid = (pid_t)atol(spec);
            if (pid > 0 && waitpid(pid, &st, 0) == pid) return status_code(st);
        }
        return 127;
    }
    return wait_job(j);
}

int job_wait_all(void) {
    for (;;) {
        Job *pending = NULL;
        for (Job *j = jobs; j; j = j->next) if (!job_done(j)) pending = j;
        if (!pending) break;
        int st;
        pid_t pid = waitpid(-1, &st, 0);
        if (pid < 0) {
            if (errno == EINTR) {
                if (trap_pending())
                    for (int s = 1; s < 65; s++) if (g_gotsig[s]) return 128 + s;
                continue;
            }
            break;
        }
        record(pid, st);
    }
    while (jobs) job_free(jobs);
    return 0;
}

int jobs_kill(char **argv, int argc) {
    int sig = SIGTERM, i = 1;
    if (argc < 2) { sh_warn("kill: usage: kill [-s sigspec | -signum] pid | %%job ..."); return 2; }
    if (!strcmp(argv[1], "-l")) {
        Str b;
        str_init(&b);
        if (argc > 2) {
            for (int k = 2; k < argc; k++) {
                int n = atoi(argv[k]);
                if (n > 128) n -= 128;
                const char *s = sig_name(n);
                if (!s) { sh_warn("kill: %s: invalid signal", argv[k]); str_free(&b); return 1; }
                str_printf(&b, "%s\n", s);
            }
        } else {
            for (int s = 1; s < 65; s++) { const char *nm = sig_name(s); if (nm) str_printf(&b, "%s\n", nm); }
        }
        fd_write_all(1, b.s, b.len);
        str_free(&b);
        return 0;
    }
    if (!strcmp(argv[1], "-s")) {
        if (argc < 3) return 2;
        sig = sig_from_name(argv[2]);
        i = 3;
    } else if (argv[1][0] == '-' && argv[1][1] && strcmp(argv[1], "--")) {
        sig = sig_from_name(argv[1] + 1);
        i = 2;
    } else if (!strcmp(argv[1], "--")) {
        i = 2;
    }
    if (sig < 0) { sh_warn("kill: %s: invalid signal", argv[i - 1]); return 1; }
    int ret = 0;
    for (; i < argc; i++) {
        pid_t target;
        if (argv[i][0] == '%') {
            Job *j = job_by_spec(argv[i]);
            if (!j) { sh_warn("kill: %s: no such job", argv[i]); ret = 1; continue; }
            target = j->pgid ? -j->pgid : j->pids[0];
            if (sig == SIGTERM || sig == SIGHUP || sig == SIGINT) {
                if (j->pgid && job_stopped(j)) kill(-j->pgid, SIGCONT);
            }
        } else {
            char *end;
            long v = strtol(argv[i], &end, 10);
            if (*end || !*argv[i]) { sh_warn("kill: %s: arguments must be process or job IDs", argv[i]); ret = 1; continue; }
            target = (pid_t)v;
        }
        if (kill(target, sig) < 0) { sh_warn("kill: %s: %s", argv[i], strerror(errno)); ret = 1; }
    }
    return ret;
}
