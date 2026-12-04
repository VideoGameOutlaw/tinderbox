## positional-basic
set -- a b c; echo $1 $2 $3
## positional-count
set -- a b c; echo $#
## positional-zero-count
set --; echo $#
## positional-braces-multi-digit
set -- 1 2 3 4 5 6 7 8 9 ten; echo ${10}
## positional-dollar-ten-is-one-then-zero
set -- A 2 3 4 5 6 7 8 9 ten; echo $10
## positional-unset-empty
set -- a; printf '<%s>\n' "$2"
## at-quoted-multiple
set -- "a b" c; printf '<%s>\n' "$@"
## at-quoted-zero-args
set --; printf '<%s>\n' "$@"; echo done
## at-quoted-zero-args-prefix
set --; printf '<%s>\n' "x$@"
## at-quoted-zero-args-suffix
set --; printf '<%s>\n' "$@y"
## at-quoted-one-arg-prefix-suffix
set -- m; printf '<%s>\n' "p$@s"
## at-quoted-many-prefix-suffix
set -- m n o; printf '<%s>\n' "p$@s"
## at-quoted-empty-arg
set -- ""; printf '<%s>\n' "$@"
## at-quoted-empties-count
set -- "" "" ""; printf '<%s>\n' "$@"
## at-unquoted-empty-dropped
set -- "" a ""; printf '<%s>\n' $@
## at-unquoted-splits
set -- "a b" c; printf '<%s>\n' $@
## star-quoted-default-ifs
set -- a b c; printf '<%s>\n' "$*"
## star-quoted-custom-ifs
set -- a b c; IFS=:; printf '<%s>\n' "$*"
## star-quoted-multi-char-ifs
set -- a b c; IFS=:+; printf '<%s>\n' "$*"
## star-quoted-empty-ifs
set -- a b c; IFS=; printf '<%s>\n' "$*"
## star-quoted-unset-ifs
set -- a b c; unset IFS; printf '<%s>\n' "$*"
## star-quoted-zero-args
set --; printf '<%s>\n' "$*"
## star-quoted-with-empty-args
set -- "" "" ""; IFS=-; printf '<%s>\n' "$*"
## star-unquoted-splits
set -- "a b" c; printf '<%s>\n' $*
## star-unquoted-empty-ifs
set -- "a b" c; IFS=; printf '<%s>\n' $*
## star-in-assignment
set -- a b c; IFS=-; x=$*; printf '<%s>\n' "$x"
## at-in-assignment
set -- a b c; x="$@"; printf '<%s>\n' "$x"
## at-prefix-in-quoted-word
set -- a b; printf '<%s>\n' "[$@]"
## hash-in-braces-length
x=hello; echo ${#x}
## hash-length-unset
unset x; echo ${#x}
## hash-length-empty
x=; echo ${#x}
## hash-length-positional-count
set -- a b c; echo ${#}
## qmark-status-zero
true; echo $?
## qmark-status-false
false; echo $?
## qmark-status-subshell-exit
(exit 7); echo $?
## qmark-after-assign-only
x=$(exit 3); echo $?
## qmark-after-assign-only-plain
false; x=1; echo $?
## dollar-minus-contains-flag
set -f; case $- in *f*) echo has;; *) echo no;; esac
## dollar-minus-flag-removed
set -f; set +f; case $- in *f*) echo has;; *) echo no;; esac
## dollar-zero-script
echo $0
## dollar-bang-after-bg
true & p=$!; wait $p; echo $?
## dollar-bang-empty-initially
printf '<%s>\n' "$!"
## dollar-dollar-same-in-subshell
a=$$; b=$(echo $$); [ "$a" = "$b" ] && echo same
## dollar-dollar-numeric
case $$ in *[!0-9]*|'') echo bad;; *) echo num;; esac
## ifs-default-value
printf '%s' "$IFS" | od -An -c | tr -s ' '
## ifs-set-empty-vs-unset
unset IFS; printf '<%s>\n' "${IFS-unset}"; IFS=; printf '<%s>\n' "${IFS-unset}"
## name-underscore
_a=1; echo $_a
## name-digits-ok
a1=2; echo $a1
## name-case-sensitive
a=1; A=2; echo $a $A
## unset-variable-empty
unset zz; printf '<%s>\n' "$zz"
## set-minus-minus-replaces
set -- a b; set -- c; echo $# $1
## set-minus-minus-clears
set -- a b; set --; echo $#
## shift-positional
set -- a b c; shift; echo $1 $#
## var-env-export-visible
export x=1; sh -c 'echo $x'
## var-not-exported-invisible
x=1; sh -c 'echo ${x-unset}'
## var-assignment-prefix-env-only
x=1 true; echo ${x-unset}
## var-prefix-assignment-exported-to-cmd
x=1 sh -c 'echo $x'; echo ${x-unset}
## var-prefix-multi
a=1 b=2 sh -c 'echo $a$b'
## readonly-assign-fails-in-subshell
readonly x=1; (x=2) 2>/dev/null; [ $? -ne 0 ] && echo failed
## readonly-keeps-value
readonly x=1; (x=2) 2>/dev/null; echo $x
## unset-readonly-fails
readonly x=1; (unset x) 2>/dev/null; [ $? -ne 0 ] && echo failed
## export-without-value
x=5; export x; sh -c 'echo $x'
## export-then-modify
export x=1; x=2; sh -c 'echo $x'
## export-unset-removes
export x=1; unset x; sh -c 'echo ${x-gone}'
## var-in-arith-name
x=3; echo $((x+1))
## var-name-adjacent-text
x=a; echo "${x}b" "$x"b
## special-param-hash-after-set
set -- a b c d; set -- "$@" e; echo $#
## at-with-ifs-irrelevant-quoted
set -- a b; IFS=:; printf '<%s>\n' "$@"
## star-split-by-ifs-char
set -- "a:b" c; IFS=:; printf '<%s>\n' $*
## at-quoted-zero-args-no-field
set --; set -- "$@"; echo $#
## at-quoted-zero-args-loop
set --; for a in "$@"; do echo iteration; done; echo done
