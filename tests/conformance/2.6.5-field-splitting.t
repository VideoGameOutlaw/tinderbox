## default-split-space
x="a b  c"; printf '<%s>\n' $x
## default-split-tab-newline
x="a	b
c"; printf '<%s>\n' $x
## default-leading-trailing-ignored
x="  a b  "; printf '<%s>\n' $x
## default-all-blank-vanishes
x="   "; printf '<%s>\n' $x z
## quoted-no-split
x="a b"; printf '<%s>\n' "$x"
## ifs-colon-basic
IFS=:; x=a:b:c; printf '<%s>\n' $x
## ifs-colon-empty-middle
IFS=:; x=a::b; printf '<%s>\n' $x
## ifs-colon-leading
IFS=:; x=:a; printf '<%s>\n' $x
## ifs-colon-trailing-no-extra
IFS=:; x=a:; printf '<%s>\n' $x
## ifs-colon-trailing-double
IFS=:; x=a::; printf '<%s>\n' $x
## ifs-colon-only
IFS=:; x=:; printf '<%s>\n' $x
## ifs-colon-two-only
IFS=:; x=::; printf '<%s>\n' $x
## ifs-colon-leading-double
IFS=:; x=::a; printf '<%s>\n' $x
## ifs-space-and-colon
IFS=' :'; x='a : b'; printf '<%s>\n' $x
## ifs-space-and-colon-adjacent
IFS=' :'; x='a:  b'; printf '<%s>\n' $x
## ifs-space-and-colon-double-colon
IFS=' :'; x='a::b'; printf '<%s>\n' $x
## ifs-space-colon-space-colon-space
IFS=' :'; x=' a : : b '; printf '<%s>\n' $x
## ifs-whitespace-only-collapses
IFS=' '; x='a   b'; printf '<%s>\n' $x
## ifs-tab-only-space-not-split
IFS='	'; x='a b	c'; printf '<%s>\n' $x
## ifs-newline-only
IFS='
'; x='a b
c d'; printf '<%s>\n' $x
## ifs-empty-no-split
IFS=; x='a b:c'; printf '<%s>\n' $x
## ifs-unset-default-behaviour
unset IFS; x='a b	c'; printf '<%s>\n' $x
## ifs-literal-text-not-split
IFS=:; printf '<%s>\n' a:b
## ifs-applies-to-expansion-result-only
IFS=:; x=b; printf '<%s>\n' a:${x}:c
## ifs-split-cmdsubst
IFS=:; printf '<%s>\n' $(echo a:b:c)
## ifs-split-cmdsubst-empty-field
IFS=:; printf '<%s>\n' $(echo a::c)
## ifs-split-arith-result
IFS=2; printf '<%s>\n' $((1+121))
## ifs-split-param-with-text-around
IFS=:; x=b:c; printf '<%s>\n' a$x
## ifs-split-param-prefix-suffix
IFS=:; x=:; printf '<%s>\n' a${x}b
## ifs-split-in-middle-with-text
IFS=:; x=m:n; printf '<%s>\n' p${x}q
## ifs-no-split-in-assignment
IFS=:; x=a:b; y=$x; printf '<%s>\n' "$y"
## ifs-no-split-in-case-word
IFS=:; x='a:b'; case $x in 'a:b') echo whole;; esac
## ifs-no-split-in-redirect-target
x='o ut'; echo hi > $x 2>/dev/null; ls
## ifs-in-for-list
IFS=:; x=a:b; for i in $x; do printf '<%s>' $i; done; echo
## ifs-changed-after-expansion-irrelevant
x='a b'; set -- $x; IFS=:; echo $#
## ifs-star-join-first-char
set -- a b c; IFS=:x; printf '<%s>\n' "$*"
## ifs-star-unquoted-resplit
set -- 'a b' c; IFS=:; printf '<%s>\n' $*
## ifs-regular-char-in-value-adjacent
IFS=x; v=axbxxc; printf '<%s>\n' $v
## ifs-non-ws-with-space-around
IFS=:; v='a : b'; printf '<%s>\n' $v
## ifs-ws-and-nonws-leading
IFS=' :'; v=' : a'; printf '<%s>\n' $v
## ifs-newline-in-value-default
v='a
b'; printf '<%s>\n' $v
## ifs-quoted-empty-preserved
printf '<%s>\n' "" a "" b
## ifs-quoted-empty-between-unquoted
x=a; y=b; printf '<%s>\n' $x"" $y
## ifs-empty-expansion-with-quoted-empty
x=; printf '<%s>\n' $x"" 
## ifs-empty-expansions-vanish-multi
x=; y=; printf '<%s>\n' $x $y n
## ifs-count-fields
x='a b c'; set -- $x; echo $#
## ifs-count-fields-colon-empties
IFS=:; x=':::'; set -- $x; echo $#
## ifs-field-from-literal-and-var
x='1 2'; printf '<%s>\n' a$x
## ifs-field-from-var-and-literal
x='1 2'; printf '<%s>\n' ${x}b
## ifs-field-both-sides
x='1 2'; printf '<%s>\n' a${x}b
## ifs-trailing-space-then-text
x='1 '; printf '<%s>\n' ${x}b
## ifs-leading-space-then-text
x=' 1'; printf '<%s>\n' a${x}
## ifs-split-then-glob
x='a* b*'; printf '<%s>\n' $x
## ifs-split-no-glob-when-f
set -f; x='a* b*'; printf '<%s>\n' $x
## ifs-in-read-not-applicable-here
IFS=,; x='a,b'; set -- $x; echo $2
## ifs-at-quoted-ignores
IFS=:; set -- 'a:b' c; printf '<%s>\n' "$@"
## ifs-restore
old=$IFS; IFS=:; IFS=$old; x='a b'; printf '<%s>\n' $x
## ifs-set-prefix-assign-only-for-cmd
x='a:b'; IFS=: eval 'printf "<%s>\n" $x'
## ifs-del-set-ifs-to-space-explicit
IFS=' '; x='a	b c'; printf '<%s>\n' $x
## ifs-multichar-nonws
IFS=ab; x=1a2b3; printf '<%s>\n' $x
## ifs-double-quote-inside-word
x='a b'; printf '<%s>\n' "p"$x"q"
## ifs-single-field-keeps-text
x=abc; printf '<%s>\n' pre${x}post
## ifs-eval-resplit
x='a b'; eval "set -- $x"; echo $#
