# Snippets the reference shells disagree on

The differential runner excludes a snippet when the reference shells
(`/bin/sh`, `dash`, `bash --posix`) do not all give the same stdout, stderr
presence and exit status. This note records what those disagreements were,
which side POSIX.1-2017 (XCU) supports, and what Tinderbox does.

## Generated snippets

An earlier version of the generator produced 68 excluded snippets out of
1,500 (57 control flow, 10 arithmetic, 1 expansion) on macOS. They fell
into three classes.

**1. Arithmetic on a variable that does not hold an integer (57 control-flow
snippets).** The generator let `for i in a 'd e' *1` assign words to `i`
and then ran `i=$((i+1))`. XCU 2.6.4 says only that if a variable "contains
a value that forms a valid integer constant", `$((x))` and `$(($x))` give
the same value; for any other value the result is unspecified. dash stops
with "Illegal number: a". bash evaluates the value as an expression (`a` is
an unset variable, so 0), and `d e` is a syntax error. Tinderbox behaves like
bash here. Both readings are allowed. The generator now keeps `i`, `j` and
`k` integer and runs `for` loops over a separate variable `w`.

**2. A variable modified twice in one arithmetic expression (10 arithmetic
snippets).** For example `n += (n = 5)`. XCU 2.6.4 defers to the ISO C
semantics of the operators, and C leaves two unsequenced modifications of
one object undefined. dash and Tinderbox evaluate the right-hand side first
and then read `n`; bash reads `n` first. The generator now emits at most one
assignment per expression.

**3. IFS characters in literal word text (1 expansion snippet).** With
`IFS=': '`, `${x:-"$w"}[[:digit:]]*` is split at the `:` of `[[:digit:]]` by
bash 3.2 (macOS `/bin/sh` and `bash --posix`), which splits literal text too.
XCU 2.6.5 splits only "the results of expansions and substitutions", so
dash and Tinderbox, which keep `[[:digit:]]*` whole, are right. This is the
bash 3.2 bug already listed in `tests/conformance/unspecified.txt`; bash 5
does not have it. This snippet is still generated and still excluded on
macOS.

With the tightened generator, the same seed and count exclude 1 snippet
(class 3) instead of 68.

## Hand-written cases

Hand-written cases can only be excluded with a reason in
`tests/conformance/unspecified.txt`. The runner fails on any other
disagreement and prints the line to add, with each shell's result. The
listed reasons were found with bash 3.2 and dash on macOS. Linux CI uses
dash 0.5.12 and bash 5.2, which may disagree on cases these agree on; each
such case has to be looked at and documented before CI passes.

## Not compared at all

`set -o pipefail` is not in POSIX.1-2017 (it was added in POSIX.1-2024).
Tinderbox rejects it as a bad option, as dash 0.5 does; bash accepts it.
