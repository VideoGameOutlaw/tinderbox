## subshell-var-isolated
x=1; (x=2); echo $x
## subshell-cd-isolated
(cd dir); [ -f a1 ] && echo stayed
## subshell-exit-status
(exit 4); echo $?
## subshell-exit-doesnt-exit-parent
(exit 1); echo alive
## subshell-inherits-vars
x=1; (echo $x)
## subshell-inherits-functions
f() { echo fn; }; (f)
## subshell-inherits-fds
exec 3>out; (echo sub >&3); exec 3>&-; cat out
## subshell-nested
( ( echo deep ) )
## subshell-unset-isolated
x=1; (unset x); echo $x
## subshell-traps-reset
trap 'echo trap' USR1; (trap) | wc -c | tr -d ' ' >/dev/null; echo ok
## group-shares-vars
x=1; { x=2; }; echo $x
## group-cd-persists
{ cd dir; }; [ -f x ] && echo moved
## group-redirect-all
{ echo a; echo b; } >out; cat out
## group-requires-semicolon-or-newline
{ echo a
}
## group-nested
{ { echo n; }; }
## if-true
if true; then echo y; fi
## if-false-no-else-status
if false; then echo y; fi; echo $?
## if-else
if false; then echo y; else echo n; fi
## if-elif
if false; then echo 1; elif true; then echo 2; else echo 3; fi
## if-elif-else
if false; then echo 1; elif false; then echo 2; else echo 3; fi
## if-multi-elif
if false; then echo 1; elif false; then echo 2; elif true; then echo 3; fi
## if-condition-list
if echo c; true; then echo y; fi
## if-condition-status-is-last
if true; false; then echo y; else echo n; fi
## if-status-of-then-body
if true; then false; fi; echo $?
## if-status-of-else-body
if false; then :; else sh -c 'exit 7'; fi; echo $?
## if-empty-condition-status-zero-after-false
if ! false; then echo y; fi
## if-nested
if true; then if false; then echo a; else echo b; fi; fi
## if-in-pipeline
if true; then echo p; fi | cat
## if-newlines
if true
then
  echo y
else
  echo n
fi
## if-cond-redirect
if cat <a1 >/dev/null; then echo ok; fi
## if-test-bracket
if [ 1 -eq 1 ]; then echo eq; fi
## while-count
n=0; while [ $n -lt 3 ]; do echo $n; n=$((n+1)); done
## while-false-status
while false; do :; done; echo $?
## while-status-last-body
n=0; while [ $n -lt 2 ]; do n=$((n+1)); sh -c 'exit 5'; done; echo $?
## while-break
while true; do echo once; break; done
## while-continue
n=0; while [ $n -lt 4 ]; do n=$((n+1)); [ $n -eq 2 ] && continue; echo $n; done
## while-multi-cond
n=0; while n=$((n+1)); [ $n -lt 3 ]; do echo $n; done
## while-read-lines
printf 'a\nb\n' | while read l; do echo "<$l>"; done
## while-body-var-persists
n=0; while [ $n -lt 3 ]; do n=$((n+1)); done; echo $n
## until-basic
n=0; until [ $n -ge 3 ]; do echo $n; n=$((n+1)); done
## until-true-no-run
until true; do echo no; done; echo $?
## until-break
until false; do echo once; break; done
## for-basic
for i in a b c; do echo $i; done
## for-no-in-uses-positional
set -- x y; for i; do echo $i; done
## for-empty-list
for i in; do echo no; done; echo $?
## for-empty-expansion-list
unset u; for i in $u; do echo no; done; echo done
## for-quoted-list
for i in "a b" c; do printf '<%s>\n' "$i"; done
## for-var-persists
for i in 1 2 3; do :; done; echo $i
## for-var-persists-empty-list
i=old; for i in; do :; done; echo $i
## for-glob-list
for f in a*; do echo $f; done
## for-glob-nomatch-literal
for f in zz*; do echo $f; done
## for-cmdsubst-list
for i in $(echo 1 2 3); do printf '%s' $i; done; echo
## for-split-var
x='p q r'; for i in $x; do printf '<%s>' $i; done; echo
## for-at-positional
set -- "a b" c; for i in "$@"; do printf '<%s>\n' "$i"; done
## for-star-positional
set -- "a b" c; for i in "$*"; do printf '<%s>\n' "$i"; done
## for-break
for i in 1 2 3; do echo $i; [ $i -eq 2 ] && break; done
## for-continue
for i in 1 2 3; do [ $i -eq 2 ] && continue; echo $i; done
## for-status-last-body
for i in 1 2; do sh -c 'exit 3'; done; echo $?
## for-nested
for i in 1 2; do for j in a b; do printf '%s%s ' $i $j; done; done; echo
## for-modify-list-var-no-effect
l='1 2 3'; for i in $l; do l=''; printf '%s' $i; done; echo
## for-redirect-whole
for i in 1 2; do echo $i; done >out; cat out
## for-in-pipeline
for i in 1 2; do echo $i; done | tr 1 X
## case-basic
case a in a) echo m;; esac
## case-no-match-status
case z in a) echo m;; esac; echo $?
## case-star-default
case z in a) echo a;; *) echo default;; esac
## case-multi-pattern
case b in a|b|c) echo abc;; esac
## case-first-match-only
case a in a) echo 1;; a) echo 2;; esac
## case-glob-star
case hello in h*) echo yes;; esac
## case-glob-question
case ab in ?) echo one;; ??) echo two;; esac
## case-bracket-range
case m in [a-z]) echo lower;; esac
## case-bracket-negate
case 5 in [!0-9]) echo nondigit;; *) echo digit;; esac
## case-bracket-class
case 5 in [[:digit:]]) echo digit;; esac
## case-bracket-class-alpha-neg
case 5 in [![:alpha:]]) echo nonalpha;; esac
## case-bracket-set
case x in [xyz]) echo set;; esac
## case-bracket-rbracket-first
case ']' in []]) echo rb;; esac
## case-quoted-pattern-literal
case 'a*' in "a*") echo lit;; esac
## case-quoted-pattern-star-not-glob
case abc in "a*") echo glob;; *) echo nomatch;; esac
## case-backslash-pattern
case 'a*' in a\*) echo esc;; esac
## case-pattern-from-var-glob
p='a*'; case abc in $p) echo glob;; esac
## case-pattern-from-var-quoted-literal
p='a*'; case abc in "$p") echo glob;; *) echo lit;; esac
## case-word-no-split
x='a b'; case $x in 'a b') echo whole;; esac
## case-word-no-glob
case * in '*') echo star;; esac
## case-word-expansions
x=ab; case ${x}c in abc) echo y;; esac
## case-empty-word
case '' in '') echo empty;; esac
## case-empty-vs-star
case '' in *) echo star;; esac
## case-slash-matches-star
case a/b in a*) echo y;; esac
## case-dot-leading-matches-star
case .h in *) echo y;; esac
## case-dot-leading-star-pattern
case .h in *h) echo y;; esac
## case-multiline
case a in
  a)
    echo 1
    echo 2
    ;;
esac
## case-last-no-dsemi
case a in a) echo ok esac
## case-leading-paren
case a in (a) echo p;; esac
## case-empty-body
case a in a) ;; esac; echo $?
## case-status-of-body
case a in a) sh -c 'exit 6';; esac; echo $?
## case-status-no-match-is-zero
false; case z in a) :;; esac; echo $?
## case-nested
case a in a) case b in b) echo nest;; esac;; esac
## case-in-pipeline
case a in a) echo x;; esac | cat
## case-in-cmdsubst
echo $(case q in q) echo qq;; esac)
## case-var-assign-in-body
case a in a) v=set;; esac; echo $v
## case-pattern-alternation-with-glob
case file.txt in *.c|*.txt) echo src;; esac
## case-case-sensitive
case A in a) echo lower;; A) echo upper;; esac
## case-pattern-brace-literal
case '{a}' in '{a}') echo b;; esac
## case-ifs-irrelevant
IFS=:; x=a:b; case $x in a:b) echo y;; esac
## case-in-function-return
f() { case $1 in a) return 3;; esac; return 0; }; f a; echo $?
## case-pattern-star-slash
case a/b/c in */c) echo y;; esac
## case-range-hyphen-last
case - in [a-]) echo y;; esac
## case-pattern-empty-class-no
case a in [b-c]) echo bc;; *) echo none;; esac
## and-or-in-case-body
case a in a) false || echo recovered;; esac
## break-in-case-in-loop
for i in 1 2; do case $i in 1) break;; esac; echo no; done; echo end
## continue-in-case-in-loop
for i in 1 2; do case $i in 1) continue;; esac; echo $i; done
## brace-group-in-if
if true; then { echo a; echo b; }; fi
## subshell-in-while-cond
n=0; while (n=5; [ $n -eq 0 ]); do :; done; echo $n
## compound-then-redirect-order
{ echo a; } >out 2>&1; cat out
## compound-in-and-or
{ echo a; } && ( echo b )
## compound-stdin-share
printf '1\n2\n' | { read a; read b; echo $a$b; }
