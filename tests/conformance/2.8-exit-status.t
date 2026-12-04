## success-zero
true; echo $?
## failure-one
false; echo $?
## command-not-found-127
nonexistent_cmd_zz 2>/dev/null; echo $?
## not-executable-126
: >f; ./f 2>/dev/null; echo $?
## not-found-slash-127
./nonexistent 2>/dev/null; echo $?
## exit-explicit
sh -c 'exit 42'; echo $?
## exit-no-arg-last-status
sh -c 'false; exit'; echo $?
## exit-no-arg-last-status-true
sh -c 'true; exit'; echo $?
## exit-script-status
exit 3
## exit-script-status-zero
exit 0
## exit-no-arg-script
false
exit
## exit-no-arg-script-after-true
false; true
exit
## exit-status-propagates-from-last-cmd
false
## exit-status-last-true
false; true
## exit-from-subshell-in-script
(exit 5); echo $?
## exit-in-function-script
f() { exit 6; }; f
## exit-with-expression-arg
exit $((2+1))
## exit-after-pipeline
true | false
## exit-after-negation
! true
## exit-after-negation-false
! false
## dollar-qmark-after-assignment
x=1; echo $?
## dollar-qmark-after-assignment-cmdsub
x=$(exit 4); echo $?
## dollar-qmark-after-redirect-only
>out; echo $?
## dollar-qmark-after-failed-redirect
<nofile 2>/dev/null; [ $? -ne 0 ] && echo failed
## dollar-qmark-in-if-cond
if false; then :; fi; echo $?
## dollar-qmark-in-while-end
while false; do :; done; echo $?
## dollar-qmark-for-empty
for i in; do :; done; echo $?
## dollar-qmark-preserved-by-echo
false; echo $? $?
## dollar-qmark-after-echo
false; echo $?; echo $?
## dollar-qmark-within-and
false && true; echo $?
## dollar-qmark-in-or
false || echo $?
## dollar-qmark-subshell-last
(false; true); echo $?
## dollar-qmark-group
{ false; }; echo $?
## dollar-qmark-after-function
f() { return 9; }; f; echo $?
## dollar-qmark-after-case-nomatch
case x in y) :;; esac; echo $?
## dollar-qmark-after-wait
sh -c 'exit 8' & wait $!; echo $?
## dollar-qmark-after-wait-all
sh -c 'exit 8' & wait; echo $?
## dollar-qmark-after-kill-child
exec 2>/dev/null
sleep 5 & p=$!; kill $p; wait $p; [ $? -gt 128 ] && echo killed
## dollar-qmark-signal-term
exec 2>/dev/null
sh -c 'kill -s TERM $$'; [ $? -eq 143 ] && echo ok || echo other
## dollar-qmark-signal-int-child
sh -c 'kill -s INT $$'; [ $? -gt 128 ] && echo sig
## dollar-qmark-cmdsubst-last
echo $(exit 3) >/dev/null; echo $?
## dollar-qmark-test-false
[ 1 -eq 2 ]; echo $?
## dollar-qmark-test-error
[ 1 -eq x ] 2>/dev/null; [ $? -gt 1 ] && echo gt1
## dollar-qmark-test-true
[ 1 -eq 1 ]; echo $?
## dollar-qmark-grep-nomatch
printf 'a\n' | grep b >/dev/null; echo $?
## dollar-qmark-grep-match
printf 'a\n' | grep a >/dev/null; echo $?
## dollar-qmark-colon
false; : ; echo $?
## dollar-qmark-eval
eval 'sh -c "exit 3"'; echo $?
## dollar-qmark-eval-empty
false; eval ''; echo $?
## dollar-qmark-eval-syntax-err-na
(eval 'if'; ) 2>/dev/null; [ $? -ne 0 ] && echo failed
## dollar-qmark-dot
echo 'sh -c "exit 4"' >inc; . ./inc; echo $?
## exit-status-255
sh -c 'exit 255'; echo $?
## exit-status-wrap
sh -c 'exit 257'; echo $?
## exit-status-first-failure-in-set-e
set -e; false; echo not
## exit-bad-number-na
(exit 3) ; (exit 4); echo $?
## exit-in-trap-keeps-status
trap 'echo bye' EXIT; exit 5
## exit-in-trap-overrides
trap 'exit 7' EXIT; exit 5
## exit-status-visible-in-exit-trap
trap 'echo st=$?' EXIT; false
## exit-status-visible-in-exit-trap-exit
trap 'echo st=$?' EXIT; exit 4
## exit-status-eof-after-true
trap 'echo st=$?' EXIT; true
