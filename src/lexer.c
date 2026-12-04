/* Tokeniser for the shell command language (XCU 2.3). Words keep their raw
 * text, quotes included; expansion re-reads that text later. Command
 * substitutions are delimited by running the real parser over them. */
#include "tb.h"

#include <string.h>

void in_release_aliases(Input *in);
extern int g_alias_off;

static const char *tok_names[] = {
    "EOF", "NEWLINE", "WORD", "IO_NUMBER", "&&", "||", ";;", "<<", ">>", "<&", ">&",
    "<>", "<<-", ">|", "|", "&", ";", "<", ">", "(", ")"
};

const char *tok_name(int type) { return tok_names[type]; }

void nest_enter(Lexer *lx) {
    if (++lx->depth > TB_MAX_NEST) sh_errorf(2, "syntax error: nesting too deep");
}

static void eof_error(const char *what) {
    sh_errorf(2, "syntax error: unexpected end of file (expecting %s)", what);
}

static void read_dquote(Lexer *lx, Str *w);
static void read_dollar(Lexer *lx, Str *w);
static void read_backquote(Lexer *lx, Str *w);

static void read_squote(Lexer *lx, Str *w) {
    for (;;) {
        int c = in_getc(lx->in);
        if (c < 0) eof_error("'");
        str_putc(w, c);
        if (c == '\'') return;
    }
}

static void read_dquote(Lexer *lx, Str *w) {
    nest_enter(lx);
    for (;;) {
        int c = in_getc(lx->in);
        if (c < 0) eof_error("\"");
        if (c == '\\') {
            int d = in_getc(lx->in);
            if (d < 0) eof_error("\"");
            str_putc(w, c);
            str_putc(w, d);
            continue;
        }
        str_putc(w, c);
        if (c == '"') { lx->depth--; return; }
        if (c == '$') read_dollar(lx, w);
        else if (c == '`') read_backquote(lx, w);
    }
}

static void read_backquote(Lexer *lx, Str *w) {
    for (;;) {
        int c = in_getc(lx->in);
        if (c < 0) eof_error("`");
        str_putc(w, c);
        if (c == '\\') {
            int d = in_getc(lx->in);
            if (d < 0) eof_error("`");
            str_putc(w, d);
        } else if (c == '`') {
            return;
        }
    }
}

/* Body of ${...}: nested quotes and expansions are skipped as units. */
static void read_brace(Lexer *lx, Str *w) {
    for (;;) {
        int c = in_getc(lx->in);
        if (c < 0) eof_error("}");
        str_putc(w, c);
        switch (c) {
        case '}': return;
        case '\\': {
            int d = in_getc(lx->in);
            if (d < 0) eof_error("}");
            str_putc(w, d);
            break;
        }
        case '\'': read_squote(lx, w); break;
        case '"': read_dquote(lx, w); break;
        case '$': read_dollar(lx, w); break;
        case '`': read_backquote(lx, w); break;
        default: break;
        }
    }
}

/* $((...)): parentheses are counted; quotes inside are kept verbatim. */
static void read_arith(Lexer *lx, Str *w) {
    int depth = 0;
    nest_enter(lx);
    for (;;) {
        int c = in_getc(lx->in);
        if (c < 0) eof_error("))");
        str_putc(w, c);
        if (c == '(') depth++;
        else if (c == ')') {
            if (depth > 0) { depth--; continue; }
            int d = in_getc(lx->in);
            if (d != ')') sh_errorf(2, "syntax error: missing ')' in arithmetic expansion");
            str_putc(w, d);
            lx->depth--;
            return;
        } else if (c == '$') {
            int d = in_getc(lx->in);
            if (d == '(') {
                str_putc(w, d);
                int e = in_getc(lx->in);
                if (e == '(') { str_putc(w, e); read_arith(lx, w); }
                else { in_ungetc(lx->in, e); in_capture_begin(lx->in, w); parse_cmdsubst_body(lx); in_capture_end(lx->in); }
            } else if (d == '{') {
                str_putc(w, d);
                read_brace(lx, w);
            } else {
                in_ungetc(lx->in, d);
            }
        } else if (c == '`') {
            read_backquote(lx, w);
        }
    }
}

/* Called after '$' has been appended. */
static void read_dollar(Lexer *lx, Str *w) {
    nest_enter(lx);
    int c = in_getc(lx->in);
    if (c == '{') {
        str_putc(w, c);
        read_brace(lx, w);
    } else if (c == '(') {
        str_putc(w, c);
        int d = in_getc(lx->in);
        if (d == '(') {
            str_putc(w, d);
            read_arith(lx, w);
        } else {
            in_ungetc(lx->in, d);
            in_capture_begin(lx->in, w);
            parse_cmdsubst_body(lx);
            in_capture_end(lx->in);
        }
    } else {
        in_ungetc(lx->in, c);
    }
    lx->depth--;
}

static int is_meta(int c) {
    return c == '|' || c == '&' || c == ';' || c == '<' || c == '>' || c == '(' || c == ')' ||
           c == ' ' || c == '\t' || c == '\n';
}

static void trace_token(Lexer *lx, Token *t) {
    if (!lx->trace_tokens) return;
    if (lx->trace.len) str_putc(&lx->trace, ',');
    str_puts(&lx->trace, "{\"t\":");
    json_str(&lx->trace, tok_name(t->type));
    if (t->text) {
        str_puts(&lx->trace, ",\"v\":");
        json_str(&lx->trace, t->text);
    }
    str_putc(&lx->trace, '}');
}

/* Read a character, skipping backslash-newline line continuations. */
static int getc_cont(Input *in) {
    for (;;) {
        int c = in_getc(in);
        if (c != '\\') return c;
        int d = in_getc(in);
        if (d == '\n') continue;
        in_ungetc(in, d);
        return c;
    }
}

static Token make(Lexer *lx, int type, const char *text, size_t n) {
    Token t;
    t.type = type;
    t.text = text ? arena_strndup(lx->arena, text, n) : NULL;
    t.quoted = 0;
    t.lineno = in_lineno(lx->in);
    return t;
}

Token lex_next(Lexer *lx) {
    Input *in = lx->in;
    Token t;
again:
    in_release_aliases(in);
    for (;;) {
        int c = in_getc(in);
        if (c == ' ' || c == '\t') continue;
        if (c == '\\') {
            int d = in_getc(in);
            if (d == '\n') continue;
            in_ungetc(in, d);
            in_ungetc(in, c);
            break;
        }
        if (c == '#') {
            while ((c = in_getc(in)) >= 0 && c != '\n') {}
            in_ungetc(in, c);
            continue;
        }
        in_ungetc(in, c);
        break;
    }
    int c = in_getc(in);
    g_lineno = in_lineno(in);
    if (c < 0) { t = make(lx, T_EOF, NULL, 0); trace_token(lx, &t); return t; }
    if (c == '\n') {
        t = make(lx, T_NEWLINE, NULL, 0);
        t.lineno--;
        if (lx->npending) lex_read_heredocs(lx);
        trace_token(lx, &t);
        return t;
    }
    if (c == '|' || c == '&' || c == ';' || c == '<' || c == '>' || c == '(' || c == ')') {
        int d = getc_cont(in), type = -1;
        switch (c) {
        case '|': type = d == '|' ? T_OR_IF : T_PIPE; break;
        case '&': type = d == '&' ? T_AND_IF : T_AMP; break;
        case ';': type = d == ';' ? T_DSEMI : T_SEMI; break;
        case '(': type = T_LPAREN; break;
        case ')': type = T_RPAREN; break;
        case '>':
            type = d == '>' ? T_DGREAT : d == '&' ? T_GREATAND : d == '|' ? T_CLOBBER : T_GREAT;
            break;
        case '<':
            if (d == '<') {
                int e = getc_cont(in);
                if (e == '-') type = T_DLESSDASH;
                else { in_ungetc(in, e); type = T_DLESS; }
            } else {
                type = d == '&' ? T_LESSAND : d == '>' ? T_LESSGREAT : T_LESS;
            }
            break;
        default: break;
        }
        int two = (type == T_OR_IF || type == T_AND_IF || type == T_DSEMI || type == T_DGREAT ||
                   type == T_GREATAND || type == T_CLOBBER || type == T_DLESS || type == T_DLESSDASH ||
                   type == T_LESSAND || type == T_LESSGREAT);
        if (!two) in_ungetc(in, d);
        t = make(lx, type, NULL, 0);
        trace_token(lx, &t);
        return t;
    }
    /* A word. */
    Str w;
    str_init(&w);
    int quoted = 0;
    for (;;) {
        if (c < 0) break;
        if (is_meta(c)) { in_ungetc(in, c); break; }
        if (c == '\\') {
            int d = in_getc(in);
            if (d == '\n') { c = in_getc(in); continue; }
            str_putc(&w, c);
            if (d < 0) break;
            str_putc(&w, d);
            quoted = 1;
        } else if (c == '\'') {
            str_putc(&w, c);
            read_squote(lx, &w);
            quoted = 1;
        } else if (c == '"') {
            str_putc(&w, c);
            read_dquote(lx, &w);
            quoted = 1;
        } else if (c == '$') {
            str_putc(&w, c);
            read_dollar(lx, &w);
        } else if (c == '`') {
            str_putc(&w, c);
            read_backquote(lx, &w);
        } else {
            str_putc(&w, c);
        }
        c = in_getc(in);
    }
    int isnum = !quoted && w.len > 0;
    for (size_t i = 0; i < w.len && isnum; i++) if (w.s[i] < '0' || w.s[i] > '9') isnum = 0;
    if (isnum) {
        int d = in_getc(in);
        in_ungetc(in, d);
        if (d == '<' || d == '>') {
            t = make(lx, T_IO_NUMBER, w.s, w.len);
            str_free(&w);
            trace_token(lx, &t);
            return t;
        }
    }
    if (lx->check_alias && !g_alias_off && !quoted && w.len) {
        Alias *al = alias_lookup(w.s);
        if (al && !al->busy) {
            size_t vl = strlen(al->value);
            lx->alias_next_too = vl > 0 && (al->value[vl - 1] == ' ' || al->value[vl - 1] == '\t');
            in_push_alias(in, al);
            str_free(&w);
            goto again;
        }
    }
    t = make(lx, T_WORD, w.s, w.len);
    t.quoted = quoted;
    str_free(&w);
    trace_token(lx, &t);
    return t;
}

/* Read the bodies of all here-documents whose operators appeared on the
 * line just ended. */
void lex_read_heredocs(Lexer *lx) {
    for (int i = 0; i < lx->npending; i++) {
        Redir *r = lx->pending_heredocs[i];
        Str body, line;
        str_init(&body);
        for (;;) {
            str_init(&line);
            int c, got = 0;
            while ((c = in_getc(lx->in)) >= 0) {
                got = 1;
                if (c == '\n') break;
                str_putc(&line, c);
            }
            const char *l = line.s ? line.s : "";
            if (r->strip_tabs) while (*l == '\t') l++;
            if (strcmp(l, r->delim) == 0 || (!got && c < 0)) {
                str_free(&line);
                break;
            }
            str_puts(&body, l);
            str_putc(&body, '\n');
            str_free(&line);
            if (c < 0) break;
        }
        r->body = arena_strndup(lx->arena, body.s ? body.s : "", body.len);
        str_free(&body);
    }
    lx->npending = 0;
}
