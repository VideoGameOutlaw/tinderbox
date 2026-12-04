/* Redirections (XCU 2.7), with descriptor save and restore for builtins,
 * functions and compound commands. */
#include "tb.h"

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int fd_move_high(int fd) {
    if (fd < 0 || fd >= 10) return fd;
    int n = fcntl(fd, F_DUPFD, 10);
    if (n < 0) return fd;
    close(fd);
    fcntl(n, F_SETFD, FD_CLOEXEC);
    return n;
}

static const char *op_text(int op) {
    static const char *t[] = {"<", ">", ">|", ">>", "<&", ">&", "<>", "<<"};
    return t[op];
}

int redir_heredoc_fd(Redir *r) {
    char *body = r->heredoc_quoted ? xstrdup(r->body ? r->body : "") : expand_heredoc(r->body ? r->body : "");
    size_t len = strlen(body);
    int fd = -1;
    if (len <= 4096) {
        int p[2];
        if (pipe(p) == 0) {
            fd_write_all(p[1], body, len);
            close(p[1]);
            fd = p[0];
        }
    } else {
        const char *tmp = var_get("TMPDIR");
        Str path;
        str_init(&path);
        str_printf(&path, "%s/tinderbox-heredoc-XXXXXX", tmp && *tmp ? tmp : "/tmp");
        fd = mkstemp(path.s);
        if (fd >= 0) {
            unlink(path.s);
            fd_write_all(fd, body, len);
            lseek(fd, 0, SEEK_SET);
        }
        str_free(&path);
    }
    free(body);
    if (fd < 0) sh_warn("cannot create here-document: %s", strerror(errno));
    return fd;
}

static void save_fd(SaveFd **save, int fd) {
    if (!save) return;
    for (SaveFd *s = *save; s; s = s->next) if (s->fd == fd) return;
    SaveFd *s = xmalloc(sizeof *s);
    s->fd = fd;
    s->saved = fcntl(fd, F_DUPFD, 10);
    if (s->saved >= 0) fcntl(s->saved, F_SETFD, FD_CLOEXEC);
    s->next = *save;
    *save = s;
}

static int open_target(Redir *r, const char *name) {
    int fd;
    switch (r->op) {
    case R_IN: return open(name, O_RDONLY);
    case R_RDWR: return open(name, O_RDWR | O_CREAT, 0666);
    case R_APPEND: return open(name, O_WRONLY | O_CREAT | O_APPEND, 0666);
    case R_CLOBBER: return open(name, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    case R_OUT:
        if (!g_opt.C) return open(name, O_WRONLY | O_CREAT | O_TRUNC, 0666);
        fd = open(name, O_WRONLY | O_CREAT | O_EXCL, 0666);
        if (fd >= 0 || errno != EEXIST) return fd;
        {
            struct stat st;
            if (stat(name, &st) == 0 && !S_ISREG(st.st_mode)) return open(name, O_WRONLY);
        }
        errno = EEXIST;
        return -1;
    default: return -1;
    }
}

/* Expand every redirection target except here-documents. A command that
 * forks calls this in the parent, so an expansion error such as ${x?} ends
 * a non-interactive shell (XCU 2.8.1) instead of only the child. */
char **redir_expand(Redir *r) {
    int n = 0;
    for (Redir *q = r; q; q = q->next) n++;
    if (!n) return NULL;
    char **v = xmalloc(sizeof(char *) * (size_t)n);
    for (int i = 0; i < n; i++) v[i] = NULL;
    int i = 0;
    for (Redir *q = r; q; q = q->next, i++)
        if (q->op != R_HEREDOC) v[i] = expand_single(q->word, EX_REDIR);
    return v;
}

void redir_free_expanded(Redir *r, char **v) {
    if (!v) return;
    int i = 0;
    for (Redir *q = r; q; q = q->next, i++) free(v[i]);
    free(v);
}

int redir_apply(Redir *r, SaveFd **save) { return redir_apply_expanded(r, save, NULL); }

int redir_apply_expanded(Redir *r, SaveFd **save, char **pre) {
    for (int idx = 0; r; r = r->next, idx++) {
        int newfd;
        char *target = NULL;
        if (r->op == R_HEREDOC) {
            newfd = redir_heredoc_fd(r);
            if (newfd < 0) return -1;
        } else {
            target = pre ? xstrdup(pre[idx]) : expand_single(r->word, EX_REDIR);
            if (r->op == R_DUPIN || r->op == R_DUPOUT) {
                if (strcmp(target, "-") == 0) {
                    save_fd(save, r->fd);
                    close(r->fd);
                    if (g_trace_fd >= 0) trace_event("redir", "\"fd\":%d,\"op\":\"%s\",\"target\":\"-\"", r->fd, op_text(r->op));
                    free(target);
                    continue;
                }
                char *end;
                long src = strtol(target, &end, 10);
                if (!*target || *end || src < 0 || src > 100000 || fcntl((int)src, F_GETFD) < 0) {
                    sh_warn("%s: bad file descriptor", target);
                    free(target);
                    return -1;
                }
                if (g_trace_fd >= 0) trace_event("redir", "\"fd\":%d,\"op\":\"%s\",\"target\":\"%ld\"", r->fd, op_text(r->op), src);
                if (src != r->fd) {
                    save_fd(save, r->fd);
                    if (dup2((int)src, r->fd) < 0) { sh_warn("%d: %s", r->fd, strerror(errno)); free(target); return -1; }
                }
                free(target);
                continue;
            }
            save_fd(save, r->fd);
            newfd = open_target(r, target);
            if (newfd < 0) {
                int e = errno;
                if (e == EEXIST && g_opt.C) sh_warn("%s: cannot overwrite existing file", target);
                else sh_warn("%s: %s", target, strerror(e));
                free(target);
                return -1;
            }
        }
        if (g_trace_fd >= 0) {
            Str b;
            str_init(&b);
            str_printf(&b, "\"fd\":%d,\"op\":\"%s\",\"target\":", r->fd, op_text(r->op));
            json_str(&b, target ? target : "here-document");
            trace_event("redir", "%s", b.s);
            str_free(&b);
        }
        free(target);
        if (newfd != r->fd) {
            save_fd(save, r->fd);
            if (dup2(newfd, r->fd) < 0) {
                sh_warn("%d: %s", r->fd, strerror(errno));
                close(newfd);
                return -1;
            }
            close(newfd);
        }
    }
    return 0;
}

void redir_restore(SaveFd *save) {
    while (save) {
        SaveFd *n = save->next;
        if (save->saved >= 0) {
            dup2(save->saved, save->fd);
            close(save->saved);
        } else {
            close(save->fd);
        }
        free(save);
        save = n;
    }
}
