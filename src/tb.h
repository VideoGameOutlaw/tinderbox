/* Tinderbox: a POSIX shell. Shared declarations for every module. */
#ifndef TB_H
#define TB_H

#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

struct Alias;

/* ---- util.c: memory, strings, arenas, errors ---- */
void *xmalloc(size_t n);
void *xrealloc(void *p, size_t n);
char *xstrdup(const char *s);
char *xstrndup(const char *s, size_t n);

typedef struct Str { char *s; size_t len, cap; } Str;
void str_init(Str *b);
void str_putc(Str *b, int c);
void str_putn(Str *b, const char *s, size_t n);
void str_puts(Str *b, const char *s);
void str_printf(Str *b, const char *fmt, ...);
char *str_take(Str *b); /* returns the malloc'd string and resets b */
void str_free(Str *b);

typedef struct Arena Arena;
Arena *arena_new(void);
void *arena_alloc(Arena *a, size_t n);
char *arena_strndup(Arena *a, const char *s, size_t n);
void arena_ref(Arena *a);
void arena_unref(Arena *a);

typedef struct StrVec { char **v; int n, cap; } StrVec;
void sv_push(StrVec *sv, char *s);
void sv_free(StrVec *sv);   /* frees the strings too */

/* Diagnostics go to stderr as "tinderbox: ...". */
void sh_warn(const char *fmt, ...);
void sh_errorf(int status, const char *fmt, ...); /* error: longjmp to the nearest handler */
int is_name(const char *s, size_t n);
int fd_write_all(int fd, const char *s, size_t n);
int sig_from_name(const char *name);
const char *sig_name(int sig);
int sig_count(void);

/* ---- input.c: layered input sources (files, strings, aliases) ---- */
typedef struct Input Input;
Input *input_from_fd(int fd, int interactive);
Input *input_from_string(const char *s);
void input_free(Input *in);
int in_getc(Input *in);
void in_ungetc(Input *in, int c);
void in_push_alias(Input *in, struct Alias *al);
int in_lineno(Input *in);
int in_at_eof(Input *in);
void in_capture_begin(Input *in, Str *cap);
void in_capture_end(Input *in);
void in_set_continuation(Input *in, int on); /* next line read shows PS2 */

/* ---- lexer.c ---- */
enum {
    T_EOF, T_NEWLINE, T_WORD, T_IO_NUMBER, T_AND_IF, T_OR_IF, T_DSEMI,
    T_DLESS, T_DGREAT, T_LESSAND, T_GREATAND, T_LESSGREAT, T_DLESSDASH,
    T_CLOBBER, T_PIPE, T_AMP, T_SEMI, T_LESS, T_GREAT, T_LPAREN, T_RPAREN
};
typedef struct Token {
    int type;
    char *text;      /* raw word text (quotes kept), arena-owned */
    int quoted;      /* word contains any quoting character */
    int lineno;
} Token;

typedef struct Redir Redir;
typedef struct Lexer {
    Input *in;
    Arena *arena;
    Redir **pending_heredocs; int npending, cappending;
    int check_alias;      /* next word may be an alias (command position) */
    int alias_next_too;   /* previous alias value ended in a blank */
    int trace_tokens;
    Str trace;            /* tokens of the current command for --trace-json */
    int depth;            /* nesting of commands, quotes and expansions */
} Lexer;
/* Deeper nesting is a syntax error rather than a stack overflow. */
#define TB_MAX_NEST 1000
void nest_enter(Lexer *lx);
Token lex_next(Lexer *lx);
const char *tok_name(int type);
void lex_read_heredocs(Lexer *lx);

/* ---- parser.c: AST ---- */
enum {
    N_CMD, N_PIPE, N_AND, N_OR, N_SEQ, N_ASYNC, N_NOT_USED, N_SUBSHELL, N_BRACE,
    N_IF, N_WHILE, N_UNTIL, N_FOR, N_CASE, N_FUNC
};
enum { R_IN, R_OUT, R_CLOBBER, R_APPEND, R_DUPIN, R_DUPOUT, R_RDWR, R_HEREDOC };
struct Redir {
    int op, fd;           /* fd is the redirected descriptor */
    char *word;           /* target word, raw */
    char *body;           /* here-document body */
    int heredoc_quoted, strip_tabs;
    char *delim;
    Redir *next;
};
typedef struct CaseItem {
    char **pats; int npats;
    struct Node *body;
    int fallthrough_unused;
    struct CaseItem *next;
} CaseItem;
typedef struct Node {
    int type, lineno;
    struct Node *a, *b, *c;   /* children: and/or/seq a,b; if a,b,c; while a,b */
    char **words; int nwords; /* simple command words, or for-loop list */
    char **assigns; int nassigns;
    Redir *redirs;
    struct Node **cmds; int ncmds; /* pipeline members */
    int bang;
    char *name;               /* for-loop variable, function name */
    int has_in;               /* for x in ... */
    CaseItem *items;
    Arena *arena;             /* function body: owning arena */
} Node;

typedef struct Parser {
    Lexer lx;
    Token tok; int have_tok;
    int error;
} Parser;
void parser_init(Parser *p, Input *in, Arena *a);
/* Parse one complete command (a line). Returns NULL at end of input.
 * *eof is set when the input is exhausted. Syntax errors longjmp. */
Node *parse_command(Parser *p, int *eof);
int parse_cmdsubst_body(Lexer *lx); /* used by the lexer for $( ) */

/* ---- vars.c ---- */
enum { V_EXPORT = 1, V_READONLY = 2, V_UNSET = 4 };
typedef struct Var { char *name, *value; int flags; struct Var *next; } Var;
Var *var_lookup(const char *name);
const char *var_get(const char *name);
int var_set(const char *name, const char *value, int flags); /* 0 ok, -1 readonly */
int var_set_assign(const char *assign, int flags);           /* "name=value" */
int var_unset(const char *name);
void var_export(const char *name);
void var_init(char **envp);
char **var_environ(StrVec *extra);
void var_list(int filter_flags, int as_export_cmd, int as_readonly_cmd);
void var_local(const char *name, const char *assign_value);
void var_push_scope(void);
void var_pop_scope(void);
int var_in_function(void);

typedef struct Positional { char **v; int n; } Positional;
extern Positional g_pos;
void pos_set(char **argv, int n);
void pos_free(Positional *p);

/* ---- arith.c ---- */
intmax_t arith_eval(const char *expr, int *err);

/* ---- glob.c ---- */
/* Patterns use backslash to quote a character. */
int pmatch(const char *pat, const char *str, int pathname);
int has_glob_meta(const char *pat);
int glob_expand(const char *pat, StrVec *out); /* appends sorted matches, returns count */
size_t pmatch_prefix(const char *pat, const char *str, int longest);
size_t pmatch_suffix(const char *pat, const char *str, int longest);

/* ---- expand.c ---- */
enum { EX_DQ = 1, EX_ASSIGN = 2, EX_PATTERN = 4, EX_HEREDOC = 8, EX_NOSPLIT = 16, EX_REDIR = 32 };
void expand_words(char **words, int n, StrVec *out); /* full expansion */
char *expand_single(const char *word, int flags);  /* no split/glob; quote removal */
char *expand_pattern(const char *word);           /* backslash-quoted pattern */
char *expand_heredoc(const char *body);
char *expand_prompt(const char *ps);
extern int g_cmdsubst_status; extern int g_cmdsubst_ran;

/* ---- exec.c ---- */
int eval_node(Node *n, int flags);
enum { EV_EXIT = 1, EV_BG = 2, EV_NOFORK_OK = 4 };
int run_string(const char *s, const char *name);
int run_input(Input *in, int toplevel);
char *cmdsubst(const char *src, size_t len);
int find_command(const char *name, char **path_out); /* returns kind */
enum { CK_NONE, CK_SPECIAL, CK_BUILTIN, CK_FUNC, CK_PATH, CK_ALIAS, CK_KEYWORD };
const char *path_search(const char *name, const char *path);
void hash_clear(void);
void hash_list(void);
int hash_add(const char *name);
void shell_exit(int status) __attribute__((noreturn));
Node *func_lookup(const char *name);
void func_define(const char *name, Node *body);
int func_unset(const char *name);
int is_keyword(const char *s);

/* Control flow out of loops/functions. */
extern int g_break, g_continue, g_return, g_loopdepth, g_funcdepth;
extern int g_status;     /* $? */
extern int g_eflag_off;  /* > 0 while set -e is suppressed */
extern int g_in_subshell;
extern pid_t g_rootpid;
extern pid_t g_lastbg;
extern int g_interactive;
extern const char *g_arg0;
extern int g_lineno;

/* ---- redir.c ---- */
typedef struct SaveFd { int fd, saved; struct SaveFd *next; } SaveFd;
int redir_apply(Redir *r, SaveFd **save); /* 0 ok, -1 error (message printed) */
char **redir_expand(Redir *r);             /* targets expanded ahead of a fork */
void redir_free_expanded(Redir *r, char **v);
int redir_apply_expanded(Redir *r, SaveFd **save, char **pre);
void redir_restore(SaveFd *save);
int redir_heredoc_fd(Redir *r);
int fd_move_high(int fd);

/* ---- jobs.c: processes, job control, signals, traps ---- */
typedef struct Job Job;
pid_t sh_fork(Job *job, int bg); /* fork with job/process-group handling */
Job *job_new(int bg);
int job_wait_fg(Job *job);
int job_wait_all(void);
int job_wait_spec(const char *spec);
void jobs_reap(int notify);
void jobs_init(int monitor);
void jobs_list(int argc, char **argv);
int jobs_fg(const char *spec, int bg);
int jobs_kill(char **argv, int argc);
Job *job_by_spec(const char *spec);
void job_free(Job *j);
int job_count(void);
void jobs_child_reset(void);
extern int g_monitor;
extern int g_ttyfd;
extern pid_t g_shell_pgid;

void sig_init(void);
void trap_set(int sig, const char *action); /* NULL resets to default, "" ignores */
void trap_list(void);
void run_pending_traps(void);
int trap_pending(void);
void trap_exit(void);
void traps_child_reset(void);
extern volatile int g_gotsig[65];
extern volatile int g_anysig;
extern int g_in_trap;
const char *trap_get(int sig);

/* ---- builtins ---- */
typedef int (*BuiltinFn)(int argc, char **argv);
typedef struct Builtin { const char *name; BuiltinFn fn; int special; } Builtin;
const Builtin *builtin_find(const char *name);
const Builtin *builtin_table(int *n);
int bi_test(int argc, char **argv);
int bi_printf(int argc, char **argv);
int bi_echo(int argc, char **argv);
int bi_read(int argc, char **argv);
int bi_getopts(int argc, char **argv);
int bi_cd(int argc, char **argv);
int bi_pwd(int argc, char **argv);
int bi_umask(int argc, char **argv);
int bi_alias(int argc, char **argv);
int bi_unalias(int argc, char **argv);
int bi_type(int argc, char **argv);
int bi_command(int argc, char **argv);
int bi_times(int argc, char **argv);
int bi_kill(int argc, char **argv);
int bi_hash(int argc, char **argv);
int bi_trap(int argc, char **argv);
void getopts_reset(void);

typedef struct Alias { char *name, *value; int busy; struct Alias *next; } Alias;
Alias *alias_lookup(const char *name);
void alias_each(void (*fn)(Alias *));

/* ---- options ---- */
typedef struct Opts {
    int e, u, x, f, C, n, v, a, m, b, h, i, s, c;
} Opts;
extern Opts g_opt;
int set_option_letter(int c, int on);
int set_option_name(const char *name, int on);
void print_options(int reusable);
char *opt_dollar_minus(void);

/* ---- lineedit.c ---- */
char *line_edit(const char *prompt); /* NULL at EOF; result malloc'd, ends with \n */
void history_add(const char *line);

/* ---- trace.c: --trace-json ---- */
extern int g_trace_fd;
void trace_init(const char *path);
void trace_event(const char *kind, const char *fmt, ...); /* fmt builds the JSON body */
void json_str(Str *b, const char *s);
void json_strn(Str *b, const char *s, size_t n);
void json_argv(Str *b, char **argv, int n);
void trace_tree(Node *n);
void trace_expand(const char *word, const char *stage, char **fields, int n);

/* ---- error recovery ---- */
#include <setjmp.h>
typedef struct ErrJmp { jmp_buf jb; struct ErrJmp *prev; } ErrJmp;
extern ErrJmp *g_errjmp;
/* Usage: ERR_PUSH(e); if (setjmp(e.jb) == 0) { ... } ERR_POP(e); */
#define ERR_PUSH(e) ((e).prev = g_errjmp, g_errjmp = &(e))
#define ERR_POP(e) (g_errjmp = (e).prev)

#endif
