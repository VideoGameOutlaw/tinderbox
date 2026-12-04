/* Input sources: a file descriptor read line by line (through the line
 * editor when interactive), a string, and alias texts layered on top. */
#include "tb.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct Frame {
    char *s; size_t pos, len;
    Alias *al;
    struct Frame *next;
} Frame;

struct Input {
    int fd, interactive, eof, is_string;
    char *line; size_t pos, len;     /* current line of the base source */
    char rbuf[4096]; size_t rpos, rlen; /* read-ahead for regular files */
    Frame *frames;
    Alias *unbusy[16]; int nunbusy;
    int unget[16]; int nunget;
    int lineno;
    Str **caps; int ncaps, capcap; /* nested $( ) captures; grows */
    int cont;
};

static Input *input_new(void) {
    Input *in = xmalloc(sizeof *in);
    memset(in, 0, sizeof *in);
    in->fd = -1;
    in->lineno = 1;
    return in;
}

Input *input_from_fd(int fd, int interactive) {
    Input *in = input_new();
    in->fd = fd;
    in->interactive = interactive;
    return in;
}

Input *input_from_string(const char *s) {
    Input *in = input_new();
    in->is_string = 1;
    in->line = xstrdup(s);
    in->len = strlen(s);
    return in;
}

void input_free(Input *in) {
    while (in->frames) {
        Frame *f = in->frames;
        in->frames = f->next;
        if (f->al) f->al->busy = 0;
        free(f->s);
        free(f);
    }
    for (int i = 0; i < in->nunbusy; i++) in->unbusy[i]->busy = 0;
    free(in->caps);
    free(in->line);
    free(in);
}

int in_lineno(Input *in) { return in->lineno; }
int in_at_eof(Input *in) { return in->eof && in->pos >= in->len && !in->frames && !in->nunget; }
void in_set_continuation(Input *in, int on) { in->cont = on; }

/* Release the "busy" mark of aliases whose text was fully read before the
 * current token started; called by the lexer at each token start. */
void in_release_aliases(Input *in);
void in_release_aliases(Input *in) {
    for (int i = 0; i < in->nunbusy; i++) in->unbusy[i]->busy = 0;
    in->nunbusy = 0;
}

static int read_byte(Input *in, char *c) {
    if (in->fd != 0) {
        if (in->rpos >= in->rlen) {
            ssize_t n;
            do n = read(in->fd, in->rbuf, sizeof in->rbuf);
            while (n < 0 && errno == EINTR);
            if (n <= 0) return 0;
            in->rlen = (size_t)n;
            in->rpos = 0;
        }
        *c = in->rbuf[in->rpos++];
        return 1;
    }
    /* Standard input is read one byte at a time so that commands run by the
     * script see the rest of it, as POSIX requires. */
    for (;;) {
        ssize_t n = read(0, c, 1);
        if (n < 0 && errno == EINTR) { if (trap_pending()) run_pending_traps(); continue; }
        return n == 1;
    }
}

/* Fetch the next line of the base source into in->line. */
static int next_line(Input *in) {
    if (in->is_string || in->eof) { in->eof = 1; return 0; }
    free(in->line);
    in->line = NULL;
    in->pos = in->len = 0;
    if (in->interactive) {
        jobs_reap(1);
        const char *ps = in->cont ? var_get("PS2") : var_get("PS1");
        char *prompt = in->cont ? xstrdup(ps ? ps : "> ") : expand_prompt(ps ? ps : "$ ");
        char *l = NULL;
        if (isatty(in->fd) && in->fd == 0) {
            l = line_edit(prompt);
        } else {
            fd_write_all(2, prompt, strlen(prompt));
        }
        free(prompt);
        if (l) {
            in->line = l;
            in->len = strlen(l);
            in->cont = 1;
            return 1;
        }
        if (isatty(in->fd) && in->fd == 0) { in->eof = 1; return 0; }
    }
    Str b;
    str_init(&b);
    char c;
    while (read_byte(in, &c)) {
        str_putc(&b, c);
        if (c == '\n') break;
    }
    if (b.len == 0) { str_free(&b); in->eof = 1; return 0; }
    in->len = b.len;
    in->line = str_take(&b);
    if (g_opt.v) fd_write_all(2, in->line, in->len);
    in->cont = 1;
    return 1;
}

int in_getc(Input *in) {
    int c;
    if (in->nunget > 0) {
        c = in->unget[--in->nunget];
    } else {
        for (;;) {
            Frame *f = in->frames;
            if (f) {
                if (f->pos < f->len) { c = (unsigned char)f->s[f->pos++]; break; }
                in->frames = f->next;
                if (f->al) {
                    if (in->nunbusy < 16) in->unbusy[in->nunbusy++] = f->al;
                    else f->al->busy = 0;
                }
                free(f->s);
                free(f);
                continue;
            }
            if (in->pos < in->len) {
                c = (unsigned char)in->line[in->pos++];
                if (c == '\n') in->lineno++;
                break;
            }
            if (!next_line(in)) return -1;
        }
    }
    for (int i = 0; i < in->ncaps; i++) str_putc(in->caps[i], c);
    return c;
}

void in_ungetc(Input *in, int c) {
    if (c < 0) return;
    if (in->nunget < 16) in->unget[in->nunget++] = c;
    for (int i = 0; i < in->ncaps; i++)
        if (in->caps[i]->len > 0) in->caps[i]->s[--in->caps[i]->len] = 0;
}

void in_push_alias(Input *in, Alias *al) {
    /* Characters already pushed back belong after the alias text. */
    if (in->nunget > 0) {
        Frame *f = xmalloc(sizeof *f);
        f->s = xmalloc((size_t)in->nunget);
        f->len = 0;
        while (in->nunget > 0) f->s[f->len++] = (char)in->unget[--in->nunget];
        f->pos = 0;
        f->al = NULL;
        f->next = in->frames;
        in->frames = f;
    }
    Frame *f = xmalloc(sizeof *f);
    f->s = xstrdup(al->value);
    f->len = strlen(f->s);
    f->pos = 0;
    f->al = al;
    al->busy = 1;
    f->next = in->frames;
    in->frames = f;
}

void in_discard_line(Input *in);
void in_discard_line(Input *in) {
    in->nunget = 0;
    while (in->frames) {
        Frame *f = in->frames;
        in->frames = f->next;
        if (f->al) f->al->busy = 0;
        free(f->s);
        free(f);
    }
    in->pos = in->len;
    in->ncaps = 0;
}

void in_capture_begin(Input *in, Str *cap) {
    if (in->ncaps == in->capcap) {
        in->capcap = in->capcap ? in->capcap * 2 : 8;
        in->caps = xrealloc(in->caps, sizeof(Str *) * (size_t)in->capcap);
    }
    in->caps[in->ncaps++] = cap;
}

void in_capture_end(Input *in) {
    if (in->ncaps > 0) in->ncaps--;
}
