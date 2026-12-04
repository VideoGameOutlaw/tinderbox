/* Interactive line editor: raw termios, emacs-style keys, history and tab
 * completion of command names and paths. */
#include "tb.h"

#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <termios.h>
#include <unistd.h>

#define HIST_MAX 500
static char *hist[HIST_MAX];
static int nhist;

void history_add(const char *line) {
    size_t n = strlen(line);
    while (n && line[n - 1] == '\n') n--;
    if (!n) return;
    if (nhist && strlen(hist[nhist - 1]) == n && !strncmp(hist[nhist - 1], line, n)) return;
    if (nhist == HIST_MAX) { free(hist[0]); memmove(hist, hist + 1, sizeof(char *) * (HIST_MAX - 1)); nhist--; }
    hist[nhist++] = xstrndup(line, n);
}

typedef struct {
    Str buf;
    size_t pos;
    const char *prompt;
    size_t plen;
} LE;

static void refresh(LE *e) {
    Str o;
    str_init(&o);
    str_puts(&o, "\r");
    str_puts(&o, e->prompt);
    if (e->buf.len) str_putn(&o, e->buf.s, e->buf.len);
    str_puts(&o, "\x1b[K\r");
    size_t col = e->plen + e->pos;
    if (col) str_printf(&o, "\x1b[%zuC", col);
    fd_write_all(1, o.s, o.len);
    str_free(&o);
}

static void insert(LE *e, const char *s, size_t n) {
    Str nb;
    str_init(&nb);
    str_putn(&nb, e->buf.s ? e->buf.s : "", e->pos);
    str_putn(&nb, s, n);
    if (e->buf.len > e->pos) str_putn(&nb, e->buf.s + e->pos, e->buf.len - e->pos);
    str_free(&e->buf);
    e->buf = nb;
    e->pos += n;
}

static void delete_range(LE *e, size_t from, size_t to) {
    if (to <= from || to > e->buf.len) return;
    memmove(e->buf.s + from, e->buf.s + to, e->buf.len - to + 1);
    e->buf.len -= to - from;
    if (e->pos > to) e->pos -= to - from;
    else if (e->pos > from) e->pos = from;
}

static void set_line(LE *e, const char *s) {
    e->buf.len = 0;
    if (e->buf.s) e->buf.s[0] = 0;
    str_puts(&e->buf, s);
    e->pos = e->buf.len;
}

/* ---- completion ---- */
static StrVec *collect_into;
static const char *collect_prefix;

static void add_unique(StrVec *v, const char *s) {
    for (int i = 0; i < v->n; i++) if (!strcmp(v->v[i], s)) return;
    sv_push(v, xstrdup(s));
}

static void collect_alias(Alias *a) {
    if (!strncmp(a->name, collect_prefix, strlen(collect_prefix))) add_unique(collect_into, a->name);
}

static int cmp(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

static void complete_command(const char *prefix, StrVec *out) {
    size_t pl = strlen(prefix);
    int n;
    const Builtin *t = builtin_table(&n);
    for (int i = 0; i < n; i++) if (!strncmp(t[i].name, prefix, pl)) add_unique(out, t[i].name);
    static const char *kw[] = {"if", "then", "else", "elif", "fi", "do", "done", "case", "esac", "while", "until", "for", NULL};
    for (int i = 0; kw[i]; i++) if (!strncmp(kw[i], prefix, pl)) add_unique(out, kw[i]);
    collect_into = out;
    collect_prefix = prefix;
    alias_each(collect_alias);
    void func_names(StrVec *out, const char *prefix);
    func_names(out, prefix);
    const char *path = var_get("PATH");
    if (!path) return;
    char *copy = xstrdup(path);
    char *save = copy;
    for (;;) {
        char *colon = strchr(save, ':');
        if (colon) *colon = 0;
        DIR *d = opendir(*save ? save : ".");
        if (d) {
            struct dirent *de;
            while ((de = readdir(d)) != NULL) {
                if (de->d_name[0] == '.' || strncmp(de->d_name, prefix, pl)) continue;
                Str full;
                str_init(&full);
                str_printf(&full, "%s/%s", *save ? save : ".", de->d_name);
                struct stat st;
                if (stat(full.s, &st) == 0 && S_ISREG(st.st_mode) && access(full.s, X_OK) == 0)
                    add_unique(out, de->d_name);
                str_free(&full);
            }
            closedir(d);
        }
        if (!colon) break;
        save = colon + 1;
    }
    free(copy);
}

static void complete_path(const char *word, StrVec *out) {
    const char *slash = strrchr(word, '/');
    char *dir = slash ? xstrndup(word, (size_t)(slash - word + 1)) : xstrdup("");
    const char *base = slash ? slash + 1 : word;
    size_t bl = strlen(base);
    DIR *d = opendir(*dir ? dir : ".");
    if (d) {
        struct dirent *de;
        while ((de = readdir(d)) != NULL) {
            if (de->d_name[0] == '.' && base[0] != '.') continue;
            if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, "..")) continue;
            if (strncmp(de->d_name, base, bl)) continue;
            Str full;
            str_init(&full);
            str_printf(&full, "%s%s", dir, de->d_name);
            struct stat st;
            if (stat(full.s, &st) == 0 && S_ISDIR(st.st_mode)) str_putc(&full, '/');
            sv_push(out, str_take(&full));
        }
        closedir(d);
    }
    free(dir);
}

static void complete(LE *e) {
    size_t start = e->pos;
    const char *s = e->buf.s ? e->buf.s : "";
    while (start > 0 && !strchr(" \t;|&<>(", s[start - 1])) start--;
    size_t k = start;
    while (k > 0 && (s[k - 1] == ' ' || s[k - 1] == '\t')) k--;
    int cmdpos = k == 0 || strchr(";|&(", s[k - 1]);
    char *word = xstrndup(s + start, e->pos - start);
    StrVec m = {0};
    if (cmdpos && !strchr(word, '/')) complete_command(word, &m);
    else complete_path(word, &m);
    if (m.n) qsort(m.v, (size_t)m.n, sizeof(char *), cmp);
    size_t wl = strlen(word);
    if (m.n == 0) {
        fd_write_all(1, "\a", 1);
    } else if (m.n == 1) {
        const char *c = m.v[0];
        insert(e, c + wl, strlen(c) - wl);
        size_t cl = strlen(c);
        if (cl && c[cl - 1] != '/') insert(e, " ", 1);
    } else {
        size_t common = strlen(m.v[0]);
        for (int i = 1; i < m.n; i++) {
            size_t j = 0;
            while (j < common && m.v[i][j] == m.v[0][j]) j++;
            common = j;
        }
        if (common > wl) {
            insert(e, m.v[0] + wl, common - wl);
        } else {
            Str o;
            str_init(&o);
            str_puts(&o, "\r\n");
            for (int i = 0; i < m.n && i < 200; i++) {
                const char *c = m.v[i];
                const char *sl = strrchr(c, '/');
                if (sl && sl[1] == 0) { const char *p = c; const char *last = NULL; for (; p < sl; p++) if (*p == '/') last = p; c = last ? last + 1 : c; }
                else if (sl) c = sl + 1;
                str_puts(&o, c);
                str_puts(&o, "  ");
            }
            str_puts(&o, "\r\n");
            fd_write_all(1, o.s, o.len);
            str_free(&o);
        }
    }
    sv_free(&m);
    free(word);
}

static int read_key(void) {
    unsigned char c;
    for (;;) {
        ssize_t r = read(0, &c, 1);
        if (r == 1) return c;
        if (r < 0 && errno == EINTR) continue;
        return -1;
    }
}

char *line_edit(const char *prompt) {
    struct termios orig, raw;
    if (tcgetattr(0, &orig) < 0) return NULL;
    raw = orig;
    raw.c_lflag &= ~(tcflag_t)(ICANON | ECHO | ISIG | IEXTEN);
    raw.c_iflag &= ~(tcflag_t)(IXON | ICRNL | INLCR);
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;
    tcsetattr(0, TCSADRAIN, &raw);
    LE e;
    str_init(&e.buf);
    e.pos = 0;
    e.prompt = prompt;
    const char *nl = strrchr(prompt, '\n');
    e.plen = strlen(nl ? nl + 1 : prompt);
    fd_write_all(1, prompt, strlen(prompt));
    int hidx = nhist;
    char *saved = NULL;
    char *result = NULL;
    for (;;) {
        int c = read_key();
        if (c < 0) break;
        if (c == '\r' || c == '\n') {
            fd_write_all(1, "\r\n", 2);
            str_putc(&e.buf, '\n');
            result = str_take(&e.buf);
            break;
        }
        switch (c) {
        case 4:
            if (e.buf.len == 0) { fd_write_all(1, "\r\n", 2); goto done; }
            delete_range(&e, e.pos, e.pos + 1);
            break;
        case 3:
            fd_write_all(1, "^C\r\n", 4);
            set_line(&e, "");
            fd_write_all(1, prompt, strlen(prompt));
            hidx = nhist;
            continue;
        case 127: case 8: if (e.pos) delete_range(&e, e.pos - 1, e.pos); break;
        case 1: e.pos = 0; break;
        case 5: e.pos = e.buf.len; break;
        case 2: if (e.pos) e.pos--; break;
        case 6: if (e.pos < e.buf.len) e.pos++; break;
        case 11: delete_range(&e, e.pos, e.buf.len); break;
        case 21: delete_range(&e, 0, e.pos); break;
        case 23: {
            size_t p = e.pos;
            while (p && e.buf.s[p - 1] == ' ') p--;
            while (p && e.buf.s[p - 1] != ' ') p--;
            delete_range(&e, p, e.pos);
            break;
        }
        case 12: fd_write_all(1, "\x1b[H\x1b[2J", 7); break;
        case 20:
            if (e.pos > 0 && e.buf.len > 1) {
                size_t p = e.pos == e.buf.len ? e.pos - 1 : e.pos;
                char t = e.buf.s[p - 1];
                e.buf.s[p - 1] = e.buf.s[p];
                e.buf.s[p] = t;
                e.pos = p + 1;
            }
            break;
        case 9: complete(&e); break;
        case 16: case 14: {
            int up = c == 16;
        history:
            if (up && hidx > 0) {
                if (hidx == nhist) { free(saved); saved = xstrdup(e.buf.s ? e.buf.s : ""); }
                set_line(&e, hist[--hidx]);
            } else if (!up && hidx < nhist) {
                hidx++;
                set_line(&e, hidx == nhist ? (saved ? saved : "") : hist[hidx]);
            }
            break;
        case 27: {
            int d = read_key();
            if (d == '[' || d == 'O') {
                int f = read_key();
                if (f == 'A') { up = 1; goto history; }
                if (f == 'B') { up = 0; goto history; }
                if (f == 'C') { if (e.pos < e.buf.len) e.pos++; }
                else if (f == 'D') { if (e.pos) e.pos--; }
                else if (f == 'H') e.pos = 0;
                else if (f == 'F') e.pos = e.buf.len;
                else if (f >= '0' && f <= '9') {
                    int g = read_key();
                    if (f == '3' && g == '~') delete_range(&e, e.pos, e.pos + 1);
                    else if ((f == '1' || f == '7') && g == '~') e.pos = 0;
                    else if ((f == '4' || f == '8') && g == '~') e.pos = e.buf.len;
                }
            } else if (d == 'b') {
                while (e.pos && e.buf.s[e.pos - 1] == ' ') e.pos--;
                while (e.pos && e.buf.s[e.pos - 1] != ' ') e.pos--;
            } else if (d == 'f') {
                while (e.pos < e.buf.len && e.buf.s[e.pos] == ' ') e.pos++;
                while (e.pos < e.buf.len && e.buf.s[e.pos] != ' ') e.pos++;
            } else if (d == 127) {
                size_t p = e.pos;
                while (p && e.buf.s[p - 1] == ' ') p--;
                while (p && e.buf.s[p - 1] != ' ') p--;
                delete_range(&e, p, e.pos);
            }
            break;
        }
        }
        default:
            if (c >= 32 && c != 127) { char ch = (char)c; insert(&e, &ch, 1); }
            break;
        }
        refresh(&e);
    }
done:
    tcsetattr(0, TCSADRAIN, &orig);
    free(saved);
    str_free(&e.buf);
    if (result) history_add(result);
    return result;
}
