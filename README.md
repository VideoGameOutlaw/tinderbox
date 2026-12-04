# Tinderbox

Tinderbox is a POSIX shell written from scratch in plain C11. It uses only POSIX.1-2017 system interfaces and no libraries: its lexer, parser, word expansion, glob matcher, job control and line editor are all its own code.

**[Open the live demo](https://videogameoutlaw.github.io/tinderbox/)**. A shell needs real processes, so the page shows recorded runs instead of a live one. For each example script you can see the token stream, the parse tree, every expansion step per word, and the fork/exec/pipe/redirection timeline. Tinderbox recorded all of it with its own `--trace-json` mode.

![The Tinderbox pipeline from lexer to job control](docs/hero.svg)

> Built by Claude Opus 5.5, published as an experiment.

## Features

- **Grammar (XCU 2.3, 2.10):**
  - single, double and backslash quoting, and line continuation
  - here-documents, with and without tab stripping, with quoted and unquoted delimiters
  - alias substitution: trailing-blank chaining, no recursion
  - reserved words, if/while/until/for/case, subshells, brace groups, function definitions
  - and/or lists, pipelines with `!`, async lists
  - `$( )` that contains `case` patterns, because the real parser finds where it ends
- **Expansions in POSIX order:**
  - tilde expansion
  - every `${...}` form: `:-` `-` `:=` `=` `:?` `?` `:+` `+` `#` `##` `%` `%%` `${#x}`
  - `$( )` and backquotes, nested
  - `$(( ))` with the full C operator set, assignment operators, `?:`, comma, `++`/`--`, and wrapping overflow
  - IFS field splitting by the white-space and non-white-space rules
  - pathname expansion with bracket expressions, `!`/`^` negation, ranges and `[:class:]`
  - quote removal
  - `"$@"` versus `"$*"`, `$#` `$?` `$$` `$!` `$0` `$-`
- **Redirections:** `<` `>` `>|` `>>` `<&` `>&` `<>` `<<` `<<-`, explicit fd numbers, closing with `-`. Builtins, functions and compound commands save and restore descriptors.
- **Execution:**
  - PATH search with a hash table, and exit status rules (126, 127, 128+n)
  - `set -e -u -x -f -C -n -v -a -m`; `set -e` is suppressed exactly where POSIX says
  - traps, including EXIT; trapped signals interrupt `wait`
- **Job control (interactive):** process groups, terminal ownership with `tcsetpgrp`, Ctrl-Z, `jobs`, `fg`, `bg`, `wait`, `kill %n`. Stopped jobs keep their terminal modes.
- **Builtins:** `cd` (-L/-P, CDPATH, OLDPWD, `cd -`), `pwd`, `export`, `readonly`, `unset`, `local` (an extension), `shift`, `set`, `eval`, `exec`, `.`, `command` (-p/-v/-V), `type`, `hash`, `read` (-r, IFS rules), `printf`, `echo`, `test`/`[` with every POSIX primary, `getopts`, `exit`, `return`, `break`/`continue` with levels, `alias`/`unalias`, `umask` (octal and symbolic), `times`, `trap`, `kill`, `jobs`, `fg`, `bg`, `wait`, `true`/`false`, `:`.
- **Line editor:** written over raw termios. It has emacs keys (^A ^E ^B ^F ^K ^U ^W ^T ^L, Alt-b/f, arrows, Home/End/Delete), history on Up/Down and ^P/^N, tab completion of commands and paths, and PS1/PS2 prompts.
- **`--trace-json FILE`:** writes one JSON line per token batch, parse tree, expansion stage and process event.

## Quick start

```
make                         # or: sh build.sh [cc]   (works from any directory)
build/tinderbox              # interactive, with job control on a terminal
build/tinderbox script.sh arg1 arg2
build/tinderbox -c 'for f in *.c; do printf "%s\n" "${f%.c}"; done'
build/tinderbox --trace-json trace.jsonl -c 'echo "$((6 * 7))" | tr 4 X'
```

## Measured conformance

`python3 tests/difftest.py --shell build/tinderbox` runs each snippet under Tinderbox and under every reference shell installed on the machine. It compares stdout, whether anything was written to stderr, and the exit status. The suite has two parts:

- **Hand-written cases:** 2,164 cases in 27 files, one file per XCU section or builtin.
- **Generated cases:** 1,500 snippets from a seeded generator, covering expansion and quoting, IFS, arithmetic and control flow. The generator avoids behaviour that POSIX leaves unspecified or undefined (see [docs/EXCLUSIONS.md](docs/EXCLUSIONS.md)).

The expected result is whatever the reference shells agree on. When they disagree, the snippet is excluded. A hand-written snippet can only be excluded with a reason recorded in [`tests/conformance/unspecified.txt`](tests/conformance/unspecified.txt).

Measured on macOS 15 (Darwin 24.6) against `/bin/sh` (bash 3.2 in POSIX mode), `/bin/dash` and `/bin/bash --posix`:

| Suite | Compared | Tinderbox passes | Fails | Excluded (references disagree) |
|---|---:|---:|---:|---:|
| Hand-written, 27 XCU/builtin files | 2,157 | 2,157 | 0 | 7 (all documented) |
| Generated, expansion and quoting | 499 | 499 | 0 | 1 |
| Generated, arithmetic | 500 | 500 | 0 | 0 |
| Generated, control flow | 500 | 500 | 0 | 0 |
| **Total** | **3,656** | **3,656** | **0** | **8** |

An earlier generator let 68 of its 1,500 snippets fall into unspecified behaviour: arithmetic on variables holding words, and one variable assigned twice in one expression. [docs/EXCLUSIONS.md](docs/EXCLUSIONS.md) sorts them into classes, cites the XCU sections and says what Tinderbox does. The remaining generated exclusion is the bash 3.2 IFS bug listed below. A full run takes about 10 minutes with 3 parallel jobs on this machine.

The CI runs the same suite on Ubuntu against dash and bash 5 in POSIX mode, and on macOS against `/bin/sh`. The CI has not run yet. The documented disagreements were found with bash 3.2; dash 0.5.12 and bash 5.2 may disagree on other cases, and the runner then fails and prints the line to add to `unspecified.txt`. On this machine, with a clang AddressSanitizer and UndefinedBehaviorSanitizer build, the hand-written cases plus 600 generated snippets pass (2,756 compared, 0 failures, no sanitizer reports), and so do the pty tests, the robustness tests and 1,500 fuzz inputs.

Where the reference shells disagree with each other (documented in `unspecified.txt`):

- With HOME unset, dash leaves `~` as it is. bash expands it from the password database.
- bash 3.2 rejects `$(case x in x) ...;; esac)`, which needs a pattern without a leading `(`. dash and Tinderbox accept it, as POSIX requires.
- bash 3.2 also splits on the IFS characters in the literal parts of a word, not only in expansion results.
- In a here-document, dash joins `"$*"` with the first IFS character and bash 3.2 joins it with a space.
- Arguments to `.` are not defined by POSIX. bash sets the positional parameters from them and dash ignores them.

Other checks:

- `python3 tests/pty_jobs.py build/tinderbox` runs 8 tests of job control and the line editor on a pseudo-terminal: jobs, `kill %1` then `wait %1` giving 143, Ctrl-Z then `jobs` then `fg`, Ctrl-Z then `bg` then `wait`, Ctrl-C giving 130, the foreground job owning the terminal, editing, history and completion, and traps. All 8 pass.
- `sh tools/planted.sh` plants six bugs and checks that the suite catches each one. All six are caught. The `"$@"` bug was missed at first, because `printf '<%s>' "$@"` prints `<>` either way. Two cases were added that do tell the difference. The six bugs are:
  - empty fields from non-white-space IFS are dropped
  - `"$@"` with no arguments yields an empty field
  - a quoted here-doc delimiter still expands the body
  - `set -e` fires on the left side of `&&`/`||`
  - `[!...]` negation is ignored
  - `+` binds tighter than `*`
- `python3 tests/robust.py build/tinderbox` runs 24 inputs: 20,000-deep nesting of every kind, 100,000-command `;`, `&&` and `||` lists, 600-stage pipelines and a 200,000-byte word, which once crashed the shell or hit a fixed-size table, and one POSIX exit rule that the references disagree on. All pass.
- `python3 tools/fuzz.py --shell build/tinderbox` feeds random bytes and token soup to the parser (with `-n`) and nested words to the expander (with an empty PATH). It fails on any signal, hang or sanitizer report. 3,000 inputs with seed 1 and 1,500 with seed 7 ran clean under ASan and UBSan.
- Web page: `cd web && npm ci && npm run build && npx playwright test` runs 7 Playwright tests at 375 and 1024 px, including runs with Verdana forced.

## How it works

[docs/DESIGN.md](docs/DESIGN.md) has the details. In short:

- **Words keep their raw text.** The lexer finds where each word ends, quotes included. For `$( )` it runs the real parser over the input and captures the characters consumed, so a `)` inside a `case` pattern cannot fool it.
- **Expansion tags every character.** Expansion writes into one buffer with a flag per character: quoted, produced by an unquoted expansion, a hard field break from `"$@"`, or a zero-width "quoted empty" marker. Field splitting splits only at flagged IFS characters. Pathname expansion turns quoted characters into backslash escapes before matching. Quote removal is then just dropping the markers.
- **Errors use `setjmp`/`longjmp`.** A non-interactive shell has no top-level handler, so syntax and expansion errors end it, as POSIX requires. Interactive shells and `command` take a snapshot of redirections, variable scopes and positional parameters, and restore it after an error.
- **Job control** puts each pipeline in its own process group. The parent and the child both call `setpgid`, which avoids the race. The terminal is handed over with `tcsetpgrp`, and the shell waits with `WUNTRACED`.

## Limitations

- POSIX only: no arrays, `[[ ]]`, `select`, brace expansion, process substitution, `function` keyword, `$RANDOM` or `${x/a/b}`. `local` is the one extension. It is dash-style: `local x` keeps the current value.
- POSIX.1-2017 only: `set -o pipefail` was added to POSIX in 2024 and is rejected as a bad option, as dash 0.5 does. A pipeline's status is its last command's.
- Nesting is bounded: more than 1,000 levels of commands, quotes, `$( )`, `${ }` or `$(( ))` is a syntax error instead of a stack overflow. dash has no such bound and crashes on input like that.
- Bytes, not characters: `${#x}` counts bytes and bracket expressions match single bytes. Multibyte locales are not supported.
- The line editor redraws a single line. Long lines that wrap the terminal width redraw badly. History is in memory only, and `!!` history expansion is not implemented.
- `echo` follows the XSI form, like dash: it interprets backslash escapes and supports `-n`. That form is implementation-defined, so the tests use `printf`.
- Job control has been tested only on macOS pseudo-terminals so far. The CI workflow runs the same pty tests on Linux, but it has not been run yet.
- Error messages are not the same text as other shells'. The suite compares only whether stderr was written.
- `times` reports from `times(2)` with clock-tick resolution.

## License

MIT, see [LICENSE](LICENSE).
