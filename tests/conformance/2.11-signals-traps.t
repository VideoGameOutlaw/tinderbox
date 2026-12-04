## exit-trap-runs-on-end
trap 'echo bye' EXIT; echo main
## exit-trap-runs-on-exit-cmd
trap 'echo bye' EXIT; exit 0
## exit-trap-status-preserved
trap 'echo bye' EXIT; exit 3
## exit-trap-sees-vars
trap 'echo x=$x' EXIT; x=5
## exit-trap-expands-at-run
x=1; trap 'echo x=$x' EXIT; x=2
## exit-trap-double-quoted-expands-at-set
x=1; trap "echo x=$x" EXIT; x=2
## exit-trap-reset-default
trap 'echo bye' EXIT; trap - EXIT; echo main
## exit-trap-reset-dash-0
trap 'echo bye' 0; echo main
## exit-trap-ignore-empty
trap '' EXIT; echo main
## exit-trap-replace
trap 'echo one' EXIT; trap 'echo two' EXIT
## exit-trap-in-subshell
(trap 'echo sub-exit' EXIT; echo in-sub); echo after
## exit-trap-subshell-not-inherited
trap 'echo main-exit' EXIT; (echo sub); echo after
## exit-trap-in-subshell-explicit-exit
(trap 'echo bye' EXIT; exit 2); echo $?
## exit-trap-in-cmdsubst
x=$(trap 'echo t' EXIT; echo c); echo "$x"
## exit-trap-in-function
f() { trap 'echo fn-trap' EXIT; }; f; echo main
## exit-trap-with-compound
trap 'echo a; echo b' EXIT
## exit-trap-runs-once
trap 'echo once' EXIT; exit 0; echo no
## exit-trap-exit-inside
trap 'echo first; exit 4' EXIT; exit 1
## exit-trap-after-error-in-set-e
set -e; trap 'echo cleanup' EXIT; false; echo no
## exit-trap-multiple-subshells
(trap 'echo A' EXIT); (trap 'echo B' EXIT)
## exit-trap-with-redirect-in-action
trap 'echo bye >out; cat out' EXIT
## exit-trap-nested-function-call
cleanup() { echo clean; }; trap cleanup EXIT
## exit-trap-with-args-not-supported-literal
trap 'echo $1' EXIT; set -- v
## sig-usr1-self
trap 'echo got' USR1; kill -s USR1 $$; echo after
## sig-usr1-self-number
trap 'echo got' USR1; kill -USR1 $$; echo after
## sig-usr2-self
trap 'echo got2' USR2; kill -s USR2 $$; echo after
## sig-term-self
trap 'echo got' TERM; kill -s TERM $$; echo after
## sig-hup-self
trap 'echo got' HUP; kill -s HUP $$; echo after
## sig-int-self
trap 'echo got' INT; kill -s INT $$; echo after
## sig-by-number-15
trap 'echo got' 15; kill -s TERM $$; echo after
## sig-by-number-1
trap 'echo got' 1; kill -s HUP $$; echo after
## sig-sigprefix-na-skip
trap 'echo got' USR1; kill -s USR1 $$; kill -s USR1 $$; echo after
## sig-ignored-continues
trap '' USR1; kill -s USR1 $$; echo survived
## sig-ignored-term
trap '' TERM; kill -s TERM $$; echo survived
## sig-ignored-hup
trap '' HUP; kill -s HUP $$; echo survived
## sig-reset-default-kills-child
trap 'echo got' USR1; trap - USR1; (kill -s USR1 $$) 2>/dev/null; echo parent-ok
## sig-handler-status-preserved
trap 'echo handler' USR1; false; kill -s USR1 $$; echo $?
## sig-handler-sees-status-na
trap 'echo $?' USR1; true; kill -s USR1 $$
## sig-handler-modifies-var
trap 'x=handled' USR1; kill -s USR1 $$; echo $x
## sig-handler-runs-before-next-command
trap 'echo handler' USR1; kill -s USR1 $$; echo next
## sig-handler-multiple-signals
trap 'echo h1' USR1; trap 'echo h2' USR2; kill -s USR1 $$; kill -s USR2 $$; echo end
## sig-handler-same-signal-twice
trap 'echo h' USR1; kill -s USR1 $$; kill -s USR1 $$; echo end
## sig-handler-after-trap-replaced
trap 'echo old' USR1; trap 'echo new' USR1; kill -s USR1 $$
## sig-handler-with-exit
trap 'echo bye; exit 3' USR1; kill -s USR1 $$; echo notreached
## sig-handler-with-exit-and-exit-trap
trap 'echo exit-trap' EXIT; trap 'echo usr1; exit 2' USR1; kill -s USR1 $$
## sig-handler-in-function
f() { kill -s USR1 $$; echo in-f; }; trap 'echo h' USR1; f
## sig-handler-in-loop
trap 'echo h' USR1; for i in 1 2; do kill -s USR1 $$; echo $i; done
## sig-trap-inherited-by-subshell-reset
trap 'echo parent-h' USR1; (kill -s USR1 $$) 2>/dev/null; echo after
## sig-ignored-inherited-by-subshell
trap '' USR1; (kill -s USR1 $$; echo sub-survived)
## sig-ignored-inherited-by-child-sh
trap '' USR1; sh -c 'kill -s USR1 $$; echo child-survived'
## sig-trap-print-empty-initial
trap | wc -c | tr -d ' '
## sig-trap-print-shows-set
trap 'echo x' USR1; trap | grep -c USR1 | tr -d ' '
## sig-trap-print-in-subshell-reflects-parent
trap 'echo x' USR1; (trap | grep -c USR1 | tr -d ' ')
## sig-trap-dash-resets-multiple
trap 'echo h' USR1 USR2; trap - USR1 USR2; trap | wc -c | tr -d ' '
## sig-trap-multiple-signals-same-action
trap 'echo h' USR1 USR2; kill -s USR2 $$; kill -s USR1 $$
## sig-trap-invalid-signal-status
trap 'echo x' NOSUCHSIG 2>/dev/null; [ $? -ne 0 ] && echo failed
## sig-trap-kill-status
(trap '' KILL) 2>/dev/null; echo $? | tr -d '\n' >/dev/null; echo ok
## sig-kill-child-by-bang
exec 2>/dev/null
sleep 5 & p=$!; kill -s TERM $p; wait $p; echo $? | tr -d '\n'; echo
## sig-kill-child-default-status-143
exec 2>/dev/null
sleep 5 & kill -s TERM $!; wait $!; echo $?
## sig-kill-child-kill-137
exec 2>/dev/null
sleep 5 & kill -s KILL $!; wait $!; echo $?
## sig-kill-child-int-130
sh -c 'trap - INT; kill -s INT $$' ; echo $?
## sig-kill-child-hup-129
exec 2>/dev/null
sleep 5 & kill -s HUP $!; wait $!; echo $?
## sig-kill-child-with-number
exec 2>/dev/null
sleep 5 & kill -15 $!; wait $!; echo $?
## sig-kill-child-with-kill-9
exec 2>/dev/null
sleep 5 & kill -9 $!; wait $!; echo $?
## sig-kill-zero-test-alive
exec 2>/dev/null
sleep 5 & p=$!; kill -0 $p && echo alive; kill $p; wait $p 2>/dev/null
## sig-kill-nonexistent-fails
exec 2>/dev/null
sleep 5 & p=$!; kill $p; wait $p 2>/dev/null; kill -0 $p 2>/dev/null; echo $?
## sig-trap-in-child-process-term
sh -c 'trap "echo child-caught" TERM; kill -s TERM $$; echo after'
## sig-trap-child-exit-trap
sh -c 'trap "echo child-exit" EXIT; exit 2'; echo $?
## sig-trap-wait-interrupted-na
trap 'echo h' USR1; sleep 1 & p=$!; kill -s USR1 $$; kill $p; wait $p 2>/dev/null; echo ok
## sig-trap-eval-action
trap 'eval "echo evaled"' USR1; kill -s USR1 $$
## sig-trap-action-with-pipe
trap 'echo piped | tr a-z A-Z' USR1; kill -s USR1 $$
## sig-trap-action-cd-persists
trap 'cd dir' USR1; kill -s USR1 $$; [ -f x ] && echo moved
## sig-trap-action-function
h() { echo func-handler; }; trap h USR1; kill -s USR1 $$
## sig-trap-action-uses-positional
set -- p; trap 'echo $1' USR1; kill -s USR1 $$
## sig-trap-action-set-e-na
trap 'echo ran' USR1; kill -s USR1 $$ && echo ok
## sig-trap-list-reset-all-none
trap 'echo e' EXIT; trap - EXIT; trap 'echo u' USR1; trap - USR1; trap | wc -c | tr -d ' '
## sig-trap-empty-string-prints-nothing
trap '' USR1; kill -s USR1 $$; echo ok
## sig-trap-keeps-after-exec-na
trap 'echo h' USR1; kill -s USR1 $$; kill -s USR1 $$ ; echo end
## sig-sigpipe-in-pipeline-ok
yes | head -n 1 >/dev/null; echo done
## sig-kill-l-contains-term
kill -l | grep -c TERM | tr -d ' '
## sig-kill-l-number-name
kill -l 15
## sig-kill-l-1
kill -l 1
## sig-kill-l-9
kill -l 9
