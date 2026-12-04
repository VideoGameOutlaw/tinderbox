#!/bin/sh
# Planted-bug check: apply one deliberate bug at a time to a copy of the
# sources, rebuild, and confirm the differential suite catches it. Exits
# non-zero if any planted bug goes unnoticed.
# usage: sh tools/planted.sh [scratch-dir]
set -u
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
work=${1:-${TMPDIR:-/tmp}/tinderbox-planted}
CC=${CC:-cc}
missed=0

plant() { # name file perl-substitution sections
    name=$1 file=$2 subst=$3 sections=$4
    rm -rf "$work"
    mkdir -p "$work"
    cp -R "$root/src" "$work/src"
    if ! perl -0pi -e "\$n = ($subst); END { exit(\$n ? 0 : 1) }" "$work/src/$file"; then
        echo "planted bug '$name': pattern not found in $file"
        missed=$((missed + 1))
        return
    fi
    (cd "$work" && for c in src/*.c; do
        $CC -std=c11 -D_POSIX_C_SOURCE=200809L -O1 -ffp-contract=off -c "$c" -o "${c%.c}.o" || exit 1
     done && $CC -o tb src/*.o) > "$work/build.log" 2>&1 || {
        echo "planted bug '$name': build failed"; missed=$((missed + 1)); return; }
    # Only FAIL lines count: an exit status of 1 can also mean the reference
    # shells disagreed somewhere, which says nothing about the planted bug.
    TB_SCRATCH="$work" python3 "$root/tests/difftest.py" --shell "$work/tb" --only "$sections" --random 150 > "$work/test.log" 2>&1
    nfail=$(grep -c '^FAIL' "$work/test.log")
    if [ "$nfail" -eq 0 ]; then
        echo "MISSED  $name"
        missed=$((missed + 1))
    else
        echo "caught  $name ($nfail failing snippets)"
    fi
}

plant "IFS: unquoted empty fields from non-whitespace IFS are dropped" expand.c \
    's/exists = 1;\n(\s*)field_finish\(&cur, &exists, words, 1, trace_fields\);\n(\s*)last = NONWS;/field_finish(&cur, \&exists, words, 1, trace_fields);\n$1last = NONWS;/' \
    2.6.5-field-splitting
plant '"$@" with zero arguments yields one empty field' expand.c \
    's/if \(!g_pos.n\) \{ out->at_empty = 1; return; \}/if (!g_pos.n) { return; }/' \
    2.5-parameters
plant "here-document with a quoted delimiter is expanded" redir.c \
    's/r->heredoc_quoted \? xstrdup/0 ? xstrdup/' \
    2.7.4-heredoc
plant "set -e fires on the left side of && and ||" exec.c \
    's/g_eflag_off\+\+;\n(\s*)int st = eval_node\(sp.v\[sp.n - 1\]->a, 0\);\n\s*g_eflag_off--;/int st = eval_node(sp.v[sp.n - 1]->a, 0);/' \
    set-options
plant "glob bracket negation [!...] is ignored" glob.c \
    's/if \(\*p == .!. \|\| \*p == .\^.\) \{ neg = 1; p\+\+; \}/if (*p == 0x7f) { neg = 1; p++; }/' \
    2.6.6-pathname
plant "arithmetic: + binds tighter than *" arith.c \
    's/\{"\+", 9\}, \{"-", 9\}/{"+", 11}, {"-", 11}/' \
    2.6.4-arith
rm -rf "$work"
echo "planted bugs missed: $missed"
[ "$missed" -eq 0 ]
