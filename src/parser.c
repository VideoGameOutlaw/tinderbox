/* Recursive-descent parser for the shell grammar (XCU 2.10). */
#include "tb.h"

#include <stdlib.h>
#include <string.h>

static Node *parse_compound_list(Parser *p);
static Node *parse_and_or(Parser *p);
static Node *parse_command_unit(Parser *p);

void parser_init(Parser *p, Input *in, Arena *a) {
    memset(p, 0, sizeof *p);
    p->lx.in = in;
    p->lx.arena = a;
    p->lx.check_alias = 1;
}

static Token *peek(Parser *p) {
    if (!p->have_tok) {
        p->tok = lex_next(&p->lx);
        p->have_tok = 1;
        p->lx.check_alias = 0;
    }
    return &p->tok;
}

static int is_word(Parser *p, const char *rw) {
    Token *t = peek(p);
    return t->type == T_WORD && !t->quoted && strcmp(t->text, rw) == 0;
}

static const char *keywords[] = {"if", "then", "else", "elif", "fi", "do", "done", "case", "esac",
                                 "while", "until", "for", "{", "}", "!", "in", NULL};

int is_keyword(const char *s) {
    for (int i = 0; keywords[i]; i++) if (strcmp(s, keywords[i]) == 0) return 1;
    return 0;
}

/* Words after which a new command (and so an alias) may start. */
static int starts_command(const Token *t) {
    switch (t->type) {
    case T_NEWLINE: case T_SEMI: case T_AMP: case T_AND_IF: case T_OR_IF: case T_PIPE:
    case T_LPAREN: case T_DSEMI: case T_RPAREN:
        return 1;
    case T_WORD:
        if (t->quoted) return 0;
        return !strcmp(t->text, "if") || !strcmp(t->text, "then") || !strcmp(t->text, "else") ||
               !strcmp(t->text, "elif") || !strcmp(t->text, "do") || !strcmp(t->text, "while") ||
               !strcmp(t->text, "until") || !strcmp(t->text, "{") || !strcmp(t->text, "!");
    default:
        return 0;
    }
}

static Token next(Parser *p) {
    Token t = *peek(p);
    p->have_tok = 0;
    if (starts_command(&t)) p->lx.check_alias = 1;
    else if (t.type == T_WORD && p->lx.alias_next_too) { p->lx.check_alias = 1; p->lx.alias_next_too = 0; }
    return t;
}

static void syntax_error(Parser *p) {
    Token *t = peek(p);
    const char *what = t->type == T_WORD ? t->text : tok_name(t->type);
    if (t->type == T_EOF) sh_errorf(2, "syntax error: unexpected end of file");
    if (t->type == T_NEWLINE) sh_errorf(2, "syntax error: unexpected newline");
    sh_errorf(2, "syntax error: unexpected '%s'", what);
}

static void expect_word(Parser *p, const char *rw) {
    if (!is_word(p, rw)) syntax_error(p);
    next(p);
}

static void linebreak(Parser *p) {
    while (peek(p)->type == T_NEWLINE) next(p);
}

static Node *node(Parser *p, int type) {
    Node *n = arena_alloc(p->lx.arena, sizeof *n);
    n->type = type;
    n->lineno = in_lineno(p->lx.in);
    return n;
}

static char **to_arena_vec(Parser *p, StrVec *sv) {
    char **v = arena_alloc(p->lx.arena, sizeof(char *) * (size_t)(sv->n + 1));
    for (int i = 0; i < sv->n; i++) v[i] = sv->v[i];
    free(sv->v);
    sv->v = NULL;
    return v;
}

static int is_redir_op(int t) {
    return t == T_LESS || t == T_GREAT || t == T_DGREAT || t == T_CLOBBER || t == T_LESSAND ||
           t == T_GREATAND || t == T_LESSGREAT || t == T_DLESS || t == T_DLESSDASH;
}

static void heredoc_delim(Parser *p, Redir *r, const char *w) {
    Str d;
    str_init(&d);
    r->heredoc_quoted = 0;
    for (const char *s = w; *s; s++) {
        if (*s == '\\' && s[1]) { str_putc(&d, *++s); r->heredoc_quoted = 1; }
        else if (*s == '\'' || *s == '"') r->heredoc_quoted = 1;
        else str_putc(&d, *s);
    }
    r->delim = arena_strndup(p->lx.arena, d.s ? d.s : "", d.len);
    str_free(&d);
}

/* Parse one redirection; the current token is an IO_NUMBER or operator. */
static Redir *parse_redir(Parser *p) {
    Redir *r = arena_alloc(p->lx.arena, sizeof *r);
    r->fd = -1;
    Token t = next(p);
    if (t.type == T_IO_NUMBER) {
        long fd = strtol(t.text, NULL, 10);
        r->fd = fd > 1000000 ? 1000000 : (int)fd;
        t = next(p);
    }
    switch (t.type) {
    case T_LESS: r->op = R_IN; break;
    case T_GREAT: r->op = R_OUT; break;
    case T_DGREAT: r->op = R_APPEND; break;
    case T_CLOBBER: r->op = R_CLOBBER; break;
    case T_LESSAND: r->op = R_DUPIN; break;
    case T_GREATAND: r->op = R_DUPOUT; break;
    case T_LESSGREAT: r->op = R_RDWR; break;
    case T_DLESS: case T_DLESSDASH: r->op = R_HEREDOC; r->strip_tabs = t.type == T_DLESSDASH; break;
    default: syntax_error(p);
    }
    if (r->fd < 0) r->fd = (r->op == R_IN || r->op == R_DUPIN || r->op == R_RDWR || r->op == R_HEREDOC) ? 0 : 1;
    if (peek(p)->type != T_WORD) syntax_error(p);
    Token w = next(p);
    r->word = w.text;
    if (r->op == R_HEREDOC) {
        heredoc_delim(p, r, w.text);
        Lexer *lx = &p->lx;
        if (lx->npending == lx->cappending) {
            lx->cappending = lx->cappending ? lx->cappending * 2 : 4;
            lx->pending_heredocs = xrealloc(lx->pending_heredocs, sizeof(Redir *) * (size_t)lx->cappending);
        }
        lx->pending_heredocs[lx->npending++] = r;
    }
    return r;
}

static void parse_redirs(Parser *p, Node *n) {
    Redir **tail = &n->redirs;
    while (*tail) tail = &(*tail)->next;
    for (;;) {
        int t = peek(p)->type;
        if (t == T_IO_NUMBER || is_redir_op(t)) {
            *tail = parse_redir(p);
            tail = &(*tail)->next;
        } else {
            return;
        }
    }
}

static int is_assignment(const Token *t) {
    const char *eq = strchr(t->text, '=');
    return eq && eq != t->text && is_name(t->text, (size_t)(eq - t->text));
}

static Node *parse_simple(Parser *p) {
    Node *n = node(p, N_CMD);
    StrVec words = {0}, assigns = {0};
    Redir **tail = &n->redirs;
    for (;;) {
        Token *t = peek(p);
        if (t->type == T_IO_NUMBER || is_redir_op(t->type)) {
            *tail = parse_redir(p);
            tail = &(*tail)->next;
        } else if (t->type == T_WORD) {
            int as = words.n == 0 && is_assignment(t);
            if (as) sv_push(&assigns, t->text);
            else sv_push(&words, t->text);
            next(p);
            if (as) p->lx.check_alias = 1;
        } else {
            break;
        }
    }
    if (words.n == 0 && assigns.n == 0 && !n->redirs) { free(words.v); free(assigns.v); syntax_error(p); }
    n->nwords = words.n;
    n->words = to_arena_vec(p, &words);
    n->nassigns = assigns.n;
    n->assigns = to_arena_vec(p, &assigns);
    return n;
}

static int at_list_end(Parser *p) {
    Token *t = peek(p);
    if (t->type == T_EOF || t->type == T_RPAREN || t->type == T_DSEMI) return 1;
    if (t->type != T_WORD || t->quoted) return 0;
    static const char *ends[] = {"then", "else", "elif", "fi", "do", "done", "esac", "}", NULL};
    for (int i = 0; ends[i]; i++) if (!strcmp(t->text, ends[i])) return 1;
    return 0;
}

/* compound_list: newline-separated and_or lists up to a closing word. */
static Node *parse_compound_list(Parser *p) {
    Node *head = NULL, **tail = &head;
    linebreak(p);
    while (!at_list_end(p)) {
        Node *n = parse_and_or(p);
        Token *t = peek(p);
        if (t->type == T_AMP) {
            Node *a = node(p, N_ASYNC);
            a->a = n;
            n = a;
        }
        if (*tail == NULL) {
            *tail = n;
        } else {
            Node *s = node(p, N_SEQ);
            s->a = *tail;
            s->b = n;
            *tail = s;
        }
        if (t->type == T_AMP || t->type == T_SEMI || t->type == T_NEWLINE) {
            next(p);
            linebreak(p);
        } else {
            break;
        }
    }
    if (!head) syntax_error(p);
    return head;
}

static Node *parse_if(Parser *p) {
    Node *n = node(p, N_IF);
    nest_enter(&p->lx); /* an elif chain recurses */
    next(p);
    n->a = parse_compound_list(p);
    expect_word(p, "then");
    n->b = parse_compound_list(p);
    if (is_word(p, "elif")) {
        n->c = parse_if(p);
        p->lx.depth--;
        return n;
    }
    if (is_word(p, "else")) {
        next(p);
        n->c = parse_compound_list(p);
    }
    expect_word(p, "fi");
    p->lx.depth--;
    return n;
}

static Node *parse_do_group(Parser *p) {
    expect_word(p, "do");
    Node *b = parse_compound_list(p);
    expect_word(p, "done");
    return b;
}

static Node *parse_for(Parser *p) {
    Node *n = node(p, N_FOR);
    next(p);
    Token t = next(p);
    if (t.type != T_WORD || !is_name(t.text, strlen(t.text))) sh_errorf(2, "syntax error: bad for loop variable");
    n->name = t.text;
    linebreak(p);
    if (is_word(p, "in")) {
        next(p);
        n->has_in = 1;
        StrVec words = {0};
        while (peek(p)->type == T_WORD) sv_push(&words, next(p).text);
        n->nwords = words.n;
        n->words = to_arena_vec(p, &words);
        if (peek(p)->type == T_SEMI || peek(p)->type == T_NEWLINE) next(p);
        else syntax_error(p);
        linebreak(p);
    } else if (peek(p)->type == T_SEMI) {
        next(p);
        linebreak(p);
    }
    n->b = parse_do_group(p);
    return n;
}

static Node *parse_case(Parser *p) {
    Node *n = node(p, N_CASE);
    next(p);
    if (peek(p)->type != T_WORD) syntax_error(p);
    n->name = next(p).text;
    linebreak(p);
    expect_word(p, "in");
    linebreak(p);
    CaseItem **tail = &n->items;
    while (!is_word(p, "esac")) {
        CaseItem *it = arena_alloc(p->lx.arena, sizeof *it);
        StrVec pats = {0};
        if (peek(p)->type == T_LPAREN) next(p);
        for (;;) {
            if (peek(p)->type != T_WORD) { free(pats.v); syntax_error(p); }
            sv_push(&pats, next(p).text);
            if (peek(p)->type == T_PIPE) { next(p); continue; }
            break;
        }
        if (peek(p)->type != T_RPAREN) { free(pats.v); syntax_error(p); }
        next(p);
        it->npats = pats.n;
        it->pats = to_arena_vec(p, &pats);
        linebreak(p);
        if (!is_word(p, "esac") && peek(p)->type != T_DSEMI) it->body = parse_compound_list(p);
        *tail = it;
        tail = &it->next;
        if (peek(p)->type == T_DSEMI) {
            next(p);
            p->lx.check_alias = 0;
            linebreak(p);
        } else {
            break;
        }
    }
    expect_word(p, "esac");
    return n;
}

static Node *parse_compound(Parser *p) {
    Token *t = peek(p);
    Node *n = NULL;
    if (t->type == T_LPAREN) {
        n = node(p, N_SUBSHELL);
        next(p);
        n->a = parse_compound_list(p);
        if (peek(p)->type != T_RPAREN) syntax_error(p);
        next(p);
    } else if (is_word(p, "{")) {
        n = node(p, N_BRACE);
        next(p);
        n->a = parse_compound_list(p);
        expect_word(p, "}");
    } else if (is_word(p, "if")) {
        n = parse_if(p);
    } else if (is_word(p, "while") || is_word(p, "until")) {
        n = node(p, is_word(p, "while") ? N_WHILE : N_UNTIL);
        next(p);
        n->a = parse_compound_list(p);
        n->b = parse_do_group(p);
    } else if (is_word(p, "for")) {
        n = parse_for(p);
    } else if (is_word(p, "case")) {
        n = parse_case(p);
    } else {
        return NULL;
    }
    parse_redirs(p, n);
    return n;
}

static Node *parse_command_unit(Parser *p) {
    nest_enter(&p->lx);
    Node *n = parse_compound(p);
    if (!n) {
        Token *t = peek(p);
        if (t->type == T_WORD && !t->quoted && is_keyword(t->text) && strcmp(t->text, "in") != 0)
            syntax_error(p);
        if (t->type == T_WORD && !is_assignment(t)) {
            Token name = *t;
            next(p);
            if (peek(p)->type == T_LPAREN) {
                next(p);
                if (peek(p)->type != T_RPAREN) syntax_error(p);
                next(p);
                if (!is_name(name.text, strlen(name.text)) || name.quoted)
                    sh_errorf(2, "syntax error: bad function name '%s'", name.text);
                linebreak(p);
                p->lx.check_alias = 0;
                Node *f = node(p, N_FUNC);
                f->name = name.text;
                f->arena = p->lx.arena;
                f->a = parse_compound(p);
                if (!f->a) syntax_error(p);
                p->lx.depth--;
                return f;
            }
            /* Not a function: put the word back by re-creating the command. */
            Node *c = node(p, N_CMD);
            StrVec words = {0};
            sv_push(&words, name.text);
            Redir **tail = &c->redirs;
            for (;;) {
                Token *u = peek(p);
                if (u->type == T_IO_NUMBER || is_redir_op(u->type)) {
                    *tail = parse_redir(p);
                    tail = &(*tail)->next;
                } else if (u->type == T_WORD) {
                    sv_push(&words, u->text);
                    next(p);
                } else {
                    break;
                }
            }
            c->nwords = words.n;
            c->words = to_arena_vec(p, &words);
            c->assigns = arena_alloc(p->lx.arena, sizeof(char *));
            p->lx.depth--;
            return c;
        }
        n = parse_simple(p);
    }
    p->lx.depth--;
    return n;
}

static Node *parse_pipeline(Parser *p) {
    int bang = 0;
    while (is_word(p, "!")) { next(p); bang = !bang; }
    Node *first = parse_command_unit(p);
    if (peek(p)->type != T_PIPE && !bang) return first;
    Node *n = node(p, N_PIPE);
    n->bang = bang;
    /* Members are collected in the arena; the array doubles as needed. */
    int nc = 0, cap = 8;
    Node **cmds = arena_alloc(p->lx.arena, sizeof(Node *) * (size_t)cap);
    cmds[nc++] = first;
    while (peek(p)->type == T_PIPE) {
        next(p);
        linebreak(p);
        if (nc == cap) {
            Node **bigger = arena_alloc(p->lx.arena, sizeof(Node *) * (size_t)cap * 2);
            memcpy(bigger, cmds, sizeof(Node *) * (size_t)nc);
            cmds = bigger;
            cap *= 2;
        }
        cmds[nc++] = parse_command_unit(p);
    }
    n->cmds = cmds;
    n->ncmds = nc;
    return n;
}

static Node *parse_and_or(Parser *p) {
    Node *n = parse_pipeline(p);
    for (;;) {
        int t = peek(p)->type;
        if (t != T_AND_IF && t != T_OR_IF) return n;
        next(p);
        linebreak(p);
        Node *m = node(p, t == T_AND_IF ? N_AND : N_OR);
        m->a = n;
        m->b = parse_pipeline(p);
        n = m;
    }
}

Node *parse_command(Parser *p, int *eof) {
    *eof = 0;
    p->lx.check_alias = 1;
    in_set_continuation(p->lx.in, 0);
    while (peek(p)->type == T_NEWLINE) { next(p); in_set_continuation(p->lx.in, 0); }
    if (peek(p)->type == T_EOF) { *eof = 1; return NULL; }
    Node *head = NULL;
    for (;;) {
        Node *n = parse_and_or(p);
        Token *t = peek(p);
        if (t->type == T_AMP) {
            Node *a = node(p, N_ASYNC);
            a->a = n;
            n = a;
        }
        if (!head) head = n;
        else { Node *s = node(p, N_SEQ); s->a = head; s->b = n; head = s; }
        if (t->type == T_AMP || t->type == T_SEMI) {
            next(p);
            t = peek(p);
            if (t->type == T_NEWLINE) { next(p); break; }
            if (t->type == T_EOF) break;
            continue;
        }
        if (t->type == T_NEWLINE) { next(p); break; }
        if (t->type == T_EOF) break;
        syntax_error(p);
    }
    return head;
}

/* Parse the inside of $( ... ) from the lexer's input, stopping after ')'. */
int parse_cmdsubst_body(Lexer *lx) {
    Parser sub;
    parser_init(&sub, lx->in, lx->arena);
    sub.lx.depth = lx->depth;
    linebreak(&sub);
    if (peek(&sub)->type != T_RPAREN) {
        parse_compound_list(&sub);
        if (peek(&sub)->type != T_RPAREN) {
            free(sub.lx.pending_heredocs);
            syntax_error(&sub);
        }
    }
    free(sub.lx.pending_heredocs);
    sub.have_tok = 0;
    return 0;
}
