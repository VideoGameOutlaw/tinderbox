## plain-braces
x=ab; echo ${x}c
## default-unset
unset x; echo ${x-d}
## default-empty-no-colon
x=; printf '<%s>\n' "${x-d}"
## default-empty-colon
x=; echo ${x:-d}
## default-set
x=v; echo ${x:-d} ${x-d}
## default-quoted-words
unset x; printf '<%s>\n' "${x:-a b}"
## default-unquoted-splits
unset x; printf '<%s>\n' ${x:-a b}
## default-empty-word
unset x; printf '<%s>\n' "${x-}"
## default-nested
unset x y; echo ${x:-${y:-deep}}
## default-with-cmdsubst
unset x; echo ${x:-$(echo cs)}
## default-with-param-in-word
y=Y; unset x; echo ${x:-[$y]}
## default-does-not-assign
unset x; : ${x:-d}; printf '<%s>\n' "${x-unset}"
## assign-unset
unset x; echo ${x:=d}; echo $x
## assign-empty-colon
x=; echo ${x:=d}; echo $x
## assign-empty-no-colon-keeps
x=; echo ${x=d}; printf '<%s>\n' "$x"
## assign-unset-no-colon
unset x; : ${x=d}; echo $x
## assign-colon-noop-style
unset x; : ${x:=}; printf '<%s>\n' "${x-unset}"
## assign-set-no-change
x=old; : ${x:=new}; echo $x
## assign-value-quoted-multiword
unset x; : ${x:="a  b"}; printf '<%s>\n' "$x"
## assign-then-use-in-same-cmd
unset x; echo ${x:=1}${x}
## error-unset-subshell
unset x; (: ${x?msg}) 2>/dev/null; [ $? -ne 0 ] && echo failed
## error-colon-empty-subshell
x=; (: ${x:?msg}) 2>/dev/null; [ $? -ne 0 ] && echo failed
## error-empty-no-colon-ok
x=; (: ${x?msg}; echo ok) 2>/dev/null
## error-set-ok
x=1; echo ${x:?msg}
## error-stderr-present
unset x; (: ${x?}) ; echo after
## error-noninteractive-exits
unset x
( : ${x?boom}
echo notreached ) 2>/dev/null
[ $? -ne 0 ] && echo failed
## error-in-subshell-keeps-parent
unset x; (echo ${x?m}) 2>/dev/null; echo parent
## alt-unset
unset x; printf '<%s>\n' "${x+alt}"
## alt-empty-no-colon
x=; printf '<%s>\n' "${x+alt}"
## alt-empty-colon
x=; printf '<%s>\n' "${x:+alt}"
## alt-set
x=1; printf '<%s>\n' "${x:+alt}" "${x+alt}"
## alt-word-expansion
x=1; y=Y; echo ${x:+[$y]}
## alt-in-dq-multiword
x=1; printf '<%s>\n' "${x:+a b}"
## alt-unquoted-multiword
x=1; printf '<%s>\n' ${x:+a b}
## alt-with-at
set -- a b; printf '<%s>\n' "${1:+$@}"
## length-basic
x=abcdef; echo ${#x}
## length-spaces
x="a b c"; echo ${#x}
## length-star-hash
set -- aa bb; echo ${#1}
## suffix-small
x=a.b.c; echo ${x%.*}
## suffix-large
x=a.b.c; echo ${x%%.*}
## prefix-small
x=a.b.c; echo ${x#*.}
## prefix-large
x=a.b.c; echo ${x##*.}
## suffix-no-match
x=abc; echo ${x%z}
## prefix-no-match
x=abc; echo ${x#z}
## prefix-empty-pattern
x=abc; echo ${x#}
## suffix-star-all
x=abc; echo ${x%%*}
## prefix-star-all-large
x=abc; printf '<%s>\n' "${x##*}"
## prefix-star-small-empty
x=abc; echo ${x#*}
## suffix-question
x=abc; echo ${x%?}
## suffix-question-large
x=abc; echo ${x%%?}
## prefix-question-pair
x=abcd; echo ${x#??}
## prefix-bracket
x=abc123; echo ${x#[a-z]}
## prefix-bracket-large
x=abc123; echo ${x##[a-z]*[a-z]}
## prefix-bracket-negation
x=123abc; echo ${x#[!a-z]}
## prefix-bracket-class
x=abc123; echo ${x##[[:alpha:]]*}
## prefix-class-digits
x=123abc; echo ${x#[[:digit:]]}
## suffix-path-basename
x=/usr/local/bin/tool; echo ${x##*/}
## suffix-path-dirname
x=/usr/local/bin/tool; echo ${x%/*}
## quoted-pattern-literal-star
x='a*b'; echo ${x#"a*"}
## quoted-pattern-star-is-not-glob
x=abc; echo ${x#"a*"}
## quoted-pattern-literal-question
x='a?b'; echo ${x%"?b"}
## quoted-pattern-single-quote
x='a*b'; echo ${x#'a*'}
## backslash-pattern-literal
x='a*b'; echo ${x#a\*}
## pattern-from-variable-glob
p='a*'; x=abc; echo ${x#$p}
## pattern-from-variable-quoted-literal
p='a*'; x=abc; echo ${x#"$p"}
## pattern-from-variable-quoted-match
p='a*'; x='a*bc'; echo ${x#"$p"}
## pattern-with-slash
x=a/b/c; echo ${x#*/} ${x##*/} ${x%/*} ${x%%/*}
## pattern-on-empty
x=; printf '<%s>\n' "${x#a}" "${x%a}"
## pattern-on-unset
unset x; printf '<%s>\n' "${x#a}" "${x%%a}"
## pattern-in-dq
x=abc; printf '<%s>\n' "${x#a}"
## pattern-positional
set -- foo.txt; echo ${1%.txt}
## pattern-percent-in-word
x='50%'; echo ${x%\%}
## pattern-hash-in-word
x='#a'; echo ${x#\#}
## pattern-matches-newline
x='a
b'; printf '<%s>\n' "${x%b}"
## pattern-dot-literal
x=a.b; echo ${x%.b} ${x#a.}
## pattern-bracket-dot
x=a.b; echo ${x%[.]b}
## pattern-large-vs-small-mid
x=aXbXc; echo ${x#*X} ${x##*X} ${x%X*} ${x%%X*}
## pattern-only-question-too-long
x=ab; printf '<%s>\n' "${x#???}"
## pattern-with-var-in-braces-nesting
y=.c; x=a.c; echo ${x%$y}
## nested-brace-in-default
unset x; echo ${x:-${y:-{}}
## brace-close-in-quote-in-default
unset x; echo "${x:-"a}b"}"
## colon-default-positional
set --; echo ${1:-none}
## colon-default-positional-set
set -- v; echo ${1:-none}
## default-star-unset
set --; echo ${*:-none}
## default-at-quoted
set --; printf '<%s>\n' "${@:-none}"
## default-at-set-quoted
set -- a b; printf '<%s>\n' "${@:-none}"
## empty-arg-counts-as-null
set -- ""; echo ${1:-null} ${1-unset}
## expansion-in-word-of-assign
unset x; : ${x:=$((1+2))}; echo $x
## replace-not-posix-literal-hash
x=a; echo "${x}#"
## default-braces-after-dollar
x=1; echo "$x{a}"
## status-of-param-expansion
unset x; : ${x:-$(exit 4)}; echo $?
## assignment-expansion-no-glob
x='*'; y=$x; printf '<%s>\n' "$y"
## expand-in-redirect-target
f=out; echo hi >$f; cat $f
## expand-order-left-to-right-assign
unset i; echo ${i:=1} ${i:=2}
## expand-unset-in-quoted-concat
unset u; printf '<%s>\n' "a${u}b"
## expand-unset-alone-unquoted-vanishes
unset u; printf '<%s>\n' $u x
## expand-empty-alone-unquoted-vanishes
u=; printf '<%s>\n' $u x
## expand-empty-quoted-stays
u=; printf '<%s>\n' "$u" x
## expand-dollar-brace-number
set -- p q; echo ${1}${2}
