/* --trace-json: one JSON object per line for tokens, parse trees,
 * expansion steps and process events, written with O_APPEND so forked
 * children interleave whole lines. Also node_text() for job listings. */
#include "tb.h"

#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

int g_trace_fd = -1;
static struct timespec t0;

void trace_init(const char *path) {
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_APPEND, 0644);
    if (fd < 0) { sh_warn("%s: cannot open trace file", path); return; }
    g_trace_fd = fcntl(fd, F_DUPFD, 20);
    close(fd);
    fcntl(g_trace_fd, F_SETFD, FD_CLOEXEC);
    clock_gettime(CLOCK_MONOTONIC, &t0);
}

void json_strn(Str *b, const char *s, size_t n) {
    str_putc(b, '"');
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == '"' || c == '\\') { str_putc(b, '\\'); str_putc(b, (char)c); }
        else if (c == '\n') str_puts(b, "\\n");
        else if (c == '\t') str_puts(b, "\\t");
        else if (c < 0x20 || c == 0x7f) str_printf(b, "\\u%04x", c);
        else str_putc(b, (char)c);
    }
    str_putc(b, '"');
}

void json_str(Str *b, const char *s) { json_strn(b, s ? s : "", s ? strlen(s) : 0); }

void json_argv(Str *b, char **argv, int n) {
    str_putc(b, '[');
    for (int i = 0; i < n; i++) {
        if (i) str_putc(b, ',');
        json_str(b, argv[i]);
    }
    str_putc(b, ']');
}

void trace_event(const char *kind, const char *fmt, ...) {
    if (g_trace_fd < 0) return;
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    long long us = (long long)(now.tv_sec - t0.tv_sec) * 1000000LL + (now.tv_nsec - t0.tv_nsec) / 1000;
    Str b;
    str_init(&b);
    str_printf(&b, "{\"t\":%lld,\"pid\":%ld,\"ev\":\"%s\"", us, (long)getpid(), kind);
    char tmp[256];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(tmp, sizeof tmp, fmt, ap);
    va_end(ap);
    if (n > 0) {
        str_putc(&b, ',');
        if ((size_t)n < sizeof tmp) {
            str_puts(&b, tmp);
        } else {
            char *big = xmalloc((size_t)n + 1);
            va_start(ap, fmt);
            vsnprintf(big, (size_t)n + 1, fmt, ap);
            va_end(ap);
            str_puts(&b, big);
            free(big);
        }
    }
    str_puts(&b, "}\n");
    fd_write_all(g_trace_fd, b.s, b.len);
    str_free(&b);
}

static const char *type_names[] = {"command", "pipeline", "and", "or", "list", "async", "", "subshell",
                                   "group", "if", "while", "until", "for", "case", "function"};
static const char *redir_ops[] = {"<", ">", ">|", ">>", "<&", ">&", "<>", "<<"};

static void tree_json(Str *b, Node *n, int depth) {
    if (!n) { str_puts(b, "null"); return; }
    if (depth > 200) { str_puts(b, "{\"type\":\"...\"}"); return; }
    str_puts(b, "{\"type\":");
    json_str(b, type_names[n->type]);
    if (n->nassigns) { str_puts(b, ",\"assigns\":"); json_argv(b, n->assigns, n->nassigns); }
    if (n->type == N_CMD || n->type == N_FOR) { str_puts(b, ",\"words\":"); json_argv(b, n->words, n->nwords); }
    if (n->name) { str_puts(b, ",\"name\":"); json_str(b, n->name); }
    if (n->bang) str_puts(b, ",\"bang\":true");
    if (n->redirs) {
        str_puts(b, ",\"redirs\":[");
        for (Redir *r = n->redirs; r; r = r->next) {
            if (r != n->redirs) str_putc(b, ',');
            str_printf(b, "{\"fd\":%d,\"op\":\"%s%s\",\"word\":", r->fd, redir_ops[r->op],
                       r->op == R_HEREDOC && r->strip_tabs ? "-" : "");
            json_str(b, r->word);
            if (r->op == R_HEREDOC) { str_puts(b, ",\"body\":"); json_str(b, r->body); }
            str_putc(b, '}');
        }
        str_putc(b, ']');
    }
    if (n->ncmds) {
        str_puts(b, ",\"commands\":[");
        for (int i = 0; i < n->ncmds; i++) { if (i) str_putc(b, ','); tree_json(b, n->cmds[i], depth + 1); }
        str_putc(b, ']');
    }
    if (n->items) {
        str_puts(b, ",\"items\":[");
        for (CaseItem *it = n->items; it; it = it->next) {
            if (it != n->items) str_putc(b, ',');
            str_puts(b, "{\"patterns\":");
            json_argv(b, it->pats, it->npats);
            str_puts(b, ",\"body\":");
            tree_json(b, it->body, depth + 1);
            str_putc(b, '}');
        }
        str_putc(b, ']');
    }
    static const char *names[][3] = {
        [N_AND] = {"left", "right", 0}, [N_OR] = {"left", "right", 0}, [N_SEQ] = {"first", "then", 0},
        [N_ASYNC] = {"body", 0, 0}, [N_SUBSHELL] = {"body", 0, 0}, [N_BRACE] = {"body", 0, 0},
        [N_IF] = {"condition", "then", "else"}, [N_WHILE] = {"condition", "body", 0},
        [N_UNTIL] = {"condition", "body", 0}, [N_FOR] = {0, "body", 0}, [N_FUNC] = {"body", 0, 0},
    };
    Node *kids[3] = {n->a, n->b, n->c};
    for (int k = 0; k < 3; k++) {
        if (!kids[k] || !names[n->type][k]) continue;
        str_printf(b, ",\"%s\":", names[n->type][k]);
        tree_json(b, kids[k], depth + 1);
    }
    str_putc(b, '}');
}

void trace_tree(Node *n) {
    Str b;
    str_init(&b);
    str_puts(&b, "\"tree\":");
    tree_json(&b, n, 0);
    trace_event("tree", "%s", b.s);
    str_free(&b);
}

void trace_expand(const char *word, const char *stage, char **fields, int n) {
    Str b;
    str_init(&b);
    str_puts(&b, "\"word\":");
    json_str(&b, word);
    str_puts(&b, ",\"stage\":");
    json_str(&b, stage);
    str_puts(&b, ",\"fields\":");
    json_argv(&b, fields, n);
    trace_event("expand", "%s", b.s);
    str_free(&b);
}

/* Approximate source text of a command, for `jobs`. */
/* Job listings need only a short text: long or deeply nested commands are
 * cut off with "...", which also bounds the recursion. */
static void text(Str *b, Node *n, int depth) {
    if (!n) return;
    if (depth > 30 || b->len > 400) { str_puts(b, "..."); return; }
    switch (n->type) {
    case N_CMD:
        for (int i = 0; i < n->nassigns; i++) { if (b->len) str_putc(b, ' '); str_puts(b, n->assigns[i]); }
        for (int i = 0; i < n->nwords; i++) {
            if (i || n->nassigns) str_putc(b, ' ');
            str_puts(b, n->words[i]);
        }
        break;
    case N_PIPE:
        if (n->bang) str_puts(b, "! ");
        for (int i = 0; i < n->ncmds; i++) { if (i) str_puts(b, " | "); text(b, n->cmds[i], depth + 1); }
        break;
    case N_AND: case N_OR: case N_SEQ:
        text(b, n->a, depth + 1);
        str_puts(b, n->type == N_AND ? " && " : n->type == N_OR ? " || " : "; ");
        text(b, n->b, depth + 1);
        break;
    case N_ASYNC: text(b, n->a, depth + 1); break;
    case N_SUBSHELL: str_putc(b, '('); text(b, n->a, depth + 1); str_putc(b, ')'); break;
    case N_BRACE: str_puts(b, "{ "); text(b, n->a, depth + 1); str_puts(b, "; }"); break;
    default: str_puts(b, type_names[n->type]); str_puts(b, " ..."); break;
    }
}

char *node_text(Node *n);
char *node_text(Node *n) {
    Str b;
    str_init(&b);
    text(&b, n, 0);
    return str_take(&b);
}
