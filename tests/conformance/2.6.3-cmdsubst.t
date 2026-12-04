## simple
echo $(echo hi)
## backquote
echo `echo hi`
## trailing-newlines-stripped
printf '<%s>\n' "$(printf 'a\n\n\n')"
## trailing-newlines-stripped-bq
printf '<%s>\n' "`printf 'a\n\n\n'`"
## leading-newlines-kept
printf '<%s>\n' "$(printf '\n\na')"
## inner-newlines-kept-quoted
printf '<%s>\n' "$(printf 'a\nb')"
## inner-newlines-split-unquoted
printf '<%s>\n' $(printf 'a\nb')
## empty-output
printf '<%s>\n' "$(true)"
## empty-output-unquoted-vanishes
printf '<%s>\n' $(true) x
## spaces-preserved-quoted
printf '<%s>\n' "$(printf '  a  b  ')"
## split-unquoted
printf '<%s>\n' $(printf ' a  b ')
## nested
echo $(echo $(echo deep))
## nested-quoted
echo "$(echo "$(echo "q w")")"
## nested-backquote
echo `echo \`echo deep\``
## backquote-backslash-dollar
x=1; echo `echo \$x`
## backquote-backslash-backslash
echo `echo \\\\`
## cmdsubst-subshell-env-isolated
x=1; y=$(x=2; echo $x); echo $x $y
## cmdsubst-cd-isolated
d=$(cd dir && pwd >/dev/null; echo inner); echo $d; [ -f a1 ] && echo stayed
## cmdsubst-status-from-assignment
x=$(exit 5); echo $?
## cmdsubst-status-in-command-arg
echo $(exit 5); echo $?
## cmdsubst-status-of-last
x=$(false; true); echo $?
## cmdsubst-case-paren
echo $(case a in a) echo m;; esac)
## cmdsubst-case-paren-nonbalanced
echo $(case a in (a) echo m;; esac)
## cmdsubst-with-quotes-paren
echo $(echo ')')
## cmdsubst-with-single-quote-paren
echo $(echo '(')
## cmdsubst-comment
echo $(echo a # comment
echo b)
## cmdsubst-multiline
x=$(echo a
echo b); printf '<%s>\n' "$x"
## cmdsubst-in-assignment-no-split
x=$(printf 'a  b'); printf '<%s>\n' "$x"
## cmdsubst-in-heredoc
cat <<E
$(echo in heredoc)
E
## cmdsubst-in-arith
echo $(( $(echo 3) + 1 ))
## cmdsubst-pipeline
echo $(echo abc | tr a-c A-C)
## cmdsubst-redirect-inside
echo $(echo err >&2) 2>/dev/null
## cmdsubst-stderr-passes
x=$(echo e >&2 2>/dev/null); echo "[$x]"
## cmdsubst-defined-function
f() { echo from f; }; echo $(f)
## cmdsubst-function-exit-not-leaking
f() { exit 3; }; x=$(f); echo $?
## cmdsubst-exit-in-sub-doesnt-exit-parent
x=$(exit 2); echo alive
## cmdsubst-var-assignment-lost
x=$(y=5; echo $y); echo ${y-unset}
## cmdsubst-glob-result-expands
x=$(echo 'a*'); echo $x
## cmdsubst-glob-result-quoted
x=$(echo 'a*'); echo "$x"
## cmdsubst-ifs-custom
IFS=:; printf '<%s>\n' $(echo 'a:b c')
## cmdsubst-null-bytes-na
printf '<%s>\n' "$(printf 'ab')"
## cmdsubst-adjacent-text
printf '<%s>\n' pre$(echo mid)post
## cmdsubst-in-dq-adjacent
printf '<%s>\n' "pre$(echo mid)post"
## cmdsubst-empty-in-dq-adjacent
printf '<%s>\n' "a$(true)b"
## cmdsubst-multiple
printf '<%s>\n' "$(echo 1)$(echo 2)"
## cmdsubst-bq-in-dq
printf '<%s>\n' "`echo a b`"
## cmdsubst-dollar-paren-in-dq-with-quotes
printf '<%s>\n' "$(echo "a b" 'c d')"
## cmdsubst-backslash-newline-bq
echo `echo a\
b`
## cmdsubst-exec-cmd-position
$(echo echo) cmdpos
## cmdsubst-as-redirect-target
f=$(echo out); echo hi >$f; cat out
## cmdsubst-as-for-list
for i in $(echo 1 2 3); do printf '%s,' $i; done; echo
## cmdsubst-as-case-word
case $(echo ab) in ab) echo y;; esac
## cmdsubst-arith-inside
echo $(echo $((2*3)))
## cmdsubst-dollar-dollar-not-literal
echo $(echo '$$')
## cmdsubst-subshell-in-cmdsubst
echo $( (echo a; echo b) | tr a-z A-Z )
## cmdsubst-while-loop
echo $(i=0; while [ $i -lt 3 ]; do printf '%s' $i; i=$((i+1)); done)
## nested-twenty-deep
echo $(echo 20 $(echo 19 $(echo 18 $(echo 17 $(echo 16 $(echo 15 $(echo 14 $(echo 13 $(echo 12 $(echo 11 $(echo 10 $(echo 9 $(echo 8 $(echo 7 $(echo 6 $(echo 5 $(echo 4 $(echo 3 $(echo 2 $(echo 1 x))))))))))))))))))))
## nested-twenty-deep-quoted
printf '<%s>\n' "$(echo "a$(echo "b$(echo "c$(echo "d$(echo "e$(echo "f$(echo "g$(echo "h$(echo "i$(echo "j$(echo "k$(echo "l$(echo "m$(echo "n$(echo "o$(echo "p$(echo "q$(echo "r$(echo "s")")")")")")")")")")")")")")")")")")")"
