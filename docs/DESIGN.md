# Tinderbox design

Tinderbox is about 6,700 lines of C11 in `src/`, using only POSIX.1-2017
system interfaces. This note follows a command from input to exit status.

## Input (`input.c`)

An `Input` is a stack of character sources. The base source is a string
(`-c`, `eval`, traps, command substitutions) or a file descriptor read one
line at a time. When the descriptor is standard input it is read one byte at
a time, so a command run by the script (`read`, `head -n 1`) sees the rest of
the script's input, as POSIX requires. Interactive shells get their lines
from the line editor. Alias texts are pushed on top of the base source. An
alias is marked busy while its text is being read, and the mark is released
only when the lexer starts the *next* token, so `alias ls=ls` cannot recurse.
Capture buffers record every character read, which is how the raw text of a
command substitution is collected (below).

## Lexer (`lexer.c`)

The lexer follows XCU 2.3. Words keep their raw text, quotes included, and
the expander reads that text again later. The lexer only has to find where a
word ends. That is easy for quotes and `${...}`, but `$(...)` can contain
anything, including a `case` pattern's unbalanced `)`. So the lexer calls the
real parser on the input stream (`parse_cmdsubst_body`), with a capture
buffer collecting the characters it reads, and stops at the `)` that closes
the substitution. The expander does the same in `cmdsub_len` to skip over a
substitution in raw text. Here-document bodies are read when the lexer
returns the newline token that follows their operators.

## Parser (`parser.c`)

The parser is recursive descent over XCU 2.10. It parses one complete
command (one line, plus continuation lines) at a time, so an alias defined
on one line applies from the next line on. Reserved words are recognised
only where the grammar allows them. A node tree lives in a reference-counted
arena. Function definitions take a reference, so a function body outlives
the command that defined it.

## Expansion (`expand.c`, `arith.c`, `glob.c`)

`expand_part` walks a raw word and appends characters to a buffer, with one
flag byte for each character:

- `F_Q`: quoted. It is not split or globbed, and its quotes are already removed.
- `F_X`: produced by an unquoted expansion. It may be split by IFS.
- `F_BRK`: a hard field break between the parameters of `"$@"`.
- `F_QN`: a zero-width marker meaning "a quoted empty string was here".
  `""` keeps an empty field, and `"$@"` with no parameters emits nothing.

Tilde, parameter, command and arithmetic expansion all write into this
buffer in a single left-to-right pass. The word of `${x-word}` is expanded
recursively into the same buffer, so its quoting behaves as POSIX says.
Inside double quotes, a nested `"..."` still nests. Field splitting then
scans the buffer. It splits only at `F_X` characters that are in IFS. It
applies the XCU 2.6.5 rules: IFS white space collapses, and each non-white
delimiter together with the white space around it ends exactly one field.
For pathname expansion, a field is turned into a pattern in which quoted
characters are backslash-escaped. That pattern goes to the glob matcher:
bracket expressions with `!`/`^`, ranges, `[:class:]`, and leading-dot and
slash rules. Pattern matching uses an iterative `*` backtracking matcher.

Arithmetic is a precedence-climbing parser over `intmax_t` with the full C
operator set, including assignment operators, `?:`, `,` and `++`/`--`.
Overflow wraps through unsigned arithmetic, so it is never undefined
behaviour. `&&`, `||` and `?:` evaluate their unused operand in "no
evaluation" mode, so `$((0 && (x=1)))` does not assign.

## Execution (`exec.c`, `shell.c`, `redir.c`)

`eval_node` handles each node type. A simple command expands its words
first, then performs its redirections, then its assignments. The command is
looked up in this order: special builtin, function, regular builtin, PATH
(with a hash table). Special builtins keep prefix assignments, and their
errors end a non-interactive shell. Regular builtins and functions get a
temporary variable scope. Redirections save the original descriptors above
fd 10 and restore them afterwards. Saved sets sit on a stack, so an error
can unwind them.

Errors use `setjmp`/`longjmp`. A non-interactive shell has no handler at
the top, so a syntax or expansion error ends it, as POSIX requires.
Interactive shells and `command` install a handler. A snapshot records the
redirection stack, variable scopes, positional parameter stack and loop and
function depths, and the handler restores it.

`set -e` is a counter of the contexts where errexit is suppressed: if and
while conditions, the left side of `&&` and `||`, and `!` pipelines. It is
checked after simple commands, pipelines and subshells. The last command of
a forked child is exec'd in place (`EV_EXIT`) when no EXIT trap is set.

## Processes, job control, traps (`jobs.c`, `trap.c`)

`sh_fork` handles process groups. In an interactive shell with job control,
each pipeline gets its own group, and the parent and the child both call
`setpgid` to avoid the race. A foreground job gets the terminal with
`tcsetpgrp`. The shell waits with `WUNTRACED`, saves the job's terminal
modes when it stops, and takes the terminal back afterwards. `fg` and `bg`
send `SIGCONT` to the group. Signal handlers only set a flag. Trap actions
run between commands with `$?` preserved, and a trapped signal interrupts
`wait`, which then returns 128+n. Signal names come from a table, never from
`sys_siglist`.

## Line editor (`lineedit.c`)

The editor puts the terminal in raw mode with termios. It supports
emacs-style keys (^A ^E ^B ^F ^K ^U ^W ^T ^L, Alt-b/f), arrow keys and
in-memory history. Tab completion offers builtins, keywords, aliases,
functions and PATH commands in command position, and paths elsewhere.

## Tracing (`trace.c`)

`--trace-json FILE` appends one JSON object per line. The events are tokens,
the parse tree of each command, the expansion stages of each word, `fork`,
`exec`, `pipe`, `redir`, `wait`, `builtin`, `function` and `exit`. Each line
is a single `write` to an `O_APPEND` descriptor, so the shell and its
children never interleave within a line. The web page renders these
recordings.

## Testing

- `tests/difftest.py` runs each hand-written case (`tests/conformance/*.t`,
  one file per XCU section) and each generated case (`tests/gen.py`) under
  Tinderbox and under every reference shell found on the machine. It
  compares stdout, whether there was stderr, and the exit status. When the
  references disagree, the case is excluded. For hand-written cases the
  reason must be listed in `tests/conformance/unspecified.txt`.
- `tests/pty_jobs.py` drives `tinderbox -i` on a pseudo-terminal: jobs, fg,
  bg, kill %n, wait, Ctrl-Z, Ctrl-C, terminal ownership, line editing,
  history and completion. It synchronises on output markers that only
  evaluation can produce, never on sleeps.
- `tools/planted.sh` plants six known bugs, one at a time, and checks that
  the differential suite catches each one.
- `tests/robust.py` runs inputs that once crashed the shell: 20,000-deep
  nesting of every kind, 100,000-command lists and 600-stage pipelines.
- `tools/fuzz.py` feeds random bytes and token soup to the parser (`-n`) and
  deeply nested words to the expander (with an empty PATH), and reports any
  signal, hang or sanitizer report.

Recursion is bounded so that hostile input cannot overflow the stack. The
lexer and parser share one nesting counter (`Lexer.depth`, also carried
into the parser of each `$( )`); arithmetic, `test` parentheses and the
expander each have their own. All stop at `TB_MAX_NEST` (1,000) with an
error. Long `;`, `&&` and `||` lists are evaluated by walking the left
spine of the tree in a loop, so their length does not add stack depth.
