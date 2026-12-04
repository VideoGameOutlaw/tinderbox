## umask-set-and-get
umask 022; umask
## umask-set-077
umask 077; umask
## umask-set-000
umask 000; umask
## umask-symbolic-S
umask 022; umask -S
## umask-symbolic-S-077
umask 077; umask -S
## umask-symbolic-set
umask 022; umask u=rwx,g=,o=; umask
## umask-symbolic-add
umask 077; umask g+r; umask
## umask-symbolic-remove
umask 000; umask o-rwx; umask
## umask-effect-file
umask 077; : >f; ls -l f | cut -c1-10
## umask-effect-file-022
umask 022; : >f; ls -l f | cut -c1-10
## umask-effect-dir
umask 077; mkdir d; ls -ld d | cut -c1-10
## umask-subshell-isolated
umask 022; (umask 077); umask
## umask-status
umask 022; echo $?
## umask-invalid-fails
(umask 999) 2>/dev/null; [ $? -ne 0 ] && echo failed
## umask-no-leading-zero
umask 22; umask
## umask-S-restores-via-roundtrip
umask 027; m=$(umask -S); umask 000; umask "$m"; umask
## command-v-builtin
command -v echo
## command-v-external-abs
command -v ls | sed 's|.*/||'
## command-v-external-has-slash
case $(command -v ls) in /*) echo abs;; esac
## command-v-function
f() { :; }; command -v f
## command-v-alias
alias zq='echo'; command -v zq
## command-v-keyword
command -v if
## command-v-not-found
command -v nonexistent_cmd_zz; [ $? -ne 0 ] && echo failed
## command-v-not-found-no-stdout
command -v nonexistent_cmd_zz >/dev/null; [ $? -ne 0 ] && echo failed
## command-v-special-builtin
command -v eval
## command-V-builtin-status
command -V echo >/dev/null; echo $?
## command-V-not-found-status
command -V nonexistent_cmd_zz >/dev/null 2>&1; [ $? -ne 0 ] && echo failed
## command-runs-external
command ls a1
## command-runs-builtin
command echo hi
## command-bypasses-function
echo() { printf 'fn\n'; }; command echo real
## command-bypasses-function-external
ls() { echo fn; }; command ls a1
## command-special-builtin-no-exit
(command exit 3; echo after) ; echo $?
## command-special-builtin-error-not-fatal
command shift 5 2>/dev/null; echo survived
## command-p-uses-default-path
PATH=/nonexistent; command -p ls a1
## command-not-found-status
command nonexistent_cmd_zz 2>/dev/null; echo $?
## command-assign-prefix-no-persist
v=1 command true; echo ${v-unset}
## command-dashdash
command -- echo ok
## command-status-propagates
command false; echo $?
## type-builtin-found
type echo >/dev/null; echo $?
## type-not-found
type nonexistent_cmd_zz >/dev/null 2>&1; [ $? -ne 0 ] && echo failed
## type-function-found
f() { :; }; type f >/dev/null; echo $?
## type-external-found
type ls >/dev/null; echo $?
## type-keyword-found
type if >/dev/null; echo $?
## type-alias-found
alias zq=echo; type zq >/dev/null; echo $?
## type-found-no-stderr
type echo >/dev/null; echo done
## true-status
true; echo $?
## false-status
false; echo $?
## true-ignores-args
true a b c; echo $?
## false-ignores-args
false a b c; echo $?
## true-not-negated
! true; echo $?
## true-in-condition
if true; then echo y; fi
## false-in-condition
if false; then :; else echo n; fi
## true-while-break
while true; do break; done; echo ok
## false-and-or
false || echo second
## colon-vs-true
: ; echo $?
## wait-status-child
sh -c 'exit 3' & wait $!; echo $?
## wait-status-child-0
true & wait $!; echo $?
## wait-no-arg-zero
sh -c 'exit 3' & wait; echo $?
## wait-unknown-127
wait 99999 2>/dev/null; echo $?
## wait-in-subshell-own-children
true & (wait; echo sub-wait $?); wait
## wait-two-pids
sh -c 'exit 1' & a=$!; sh -c 'exit 2' & b=$!; wait $a $b; echo $?
## wait-pid-order
sh -c 'exit 4' & a=$!; sh -c 'exit 5' & b=$!; wait $b; echo $?; wait $a; echo $?
## wait-on-pipeline-last
true | sh -c 'exit 6' & wait $!; echo $?
## wait-bg-compound
{ sleep 0; exit 7; } & wait $!; echo $?
## wait-bg-subshell
( exit 8 ) & wait $!; echo $?
## wait-bg-function
f() { return 9; }; f & wait $!; echo $?
## wait-bg-builtin
exit 2 & wait $!; echo $?
## wait-bg-assign-na
x=1 & wait $!; echo $?
## wait-bg-output-complete
{ echo a; echo b; } >out & wait $!; cat out
## wait-bg-kill-term-143
exec 2>/dev/null
sleep 5 & p=$!; kill -s TERM $p; wait $p; echo $?
## wait-bg-kill-kill-137
exec 2>/dev/null
sleep 5 & p=$!; kill -s KILL $p; wait $p; echo $?
## wait-bg-kill-hup-129
exec 2>/dev/null
sleep 5 & p=$!; kill -s HUP $p; wait $p; echo $?
## wait-bg-kill-int-130
exec 2>/dev/null
sleep 5 & p=$!; kill -s INT $p; wait $p; echo $?
## wait-bg-kill-usr1-n
exec 2>/dev/null
sleep 5 & p=$!; kill -s USR1 $p; wait $p; [ $? -gt 128 ] && echo sig
## wait-kill-default-term
exec 2>/dev/null
sleep 5 & p=$!; kill $p; wait $p; echo $?
## wait-kill-status-zero
exec 2>/dev/null
sleep 5 & p=$!; kill $p; echo $?; wait $p
## wait-kill-nonexistent-status
exec 2>/dev/null
sleep 5 & p=$!; kill $p; wait $p; kill $p 2>/dev/null; echo $?
## wait-kill-zero-probe
exec 2>/dev/null
sleep 5 & p=$!; kill -0 $p; echo $?; kill $p; wait $p
## wait-kill-by-name-prefix-na
exec 2>/dev/null
sleep 5 & p=$!; kill -s TERM $p; wait $p; echo $?
## wait-kill-signal-number-9
exec 2>/dev/null
sleep 5 & p=$!; kill -9 $p; wait $p; echo $?
## wait-kill-two
exec 2>/dev/null
sleep 5 & a=$!; sleep 5 & b=$!; kill $a $b; wait $a; echo $?; wait $b; echo $?
## wait-bg-trapped-child
exec 2>/dev/null
sh -c 'trap "exit 12" TERM; kill -s TERM $$'; echo $?
## bg-dollar-bang-different
true & a=$!; true & b=$!; [ "$a" != "$b" ] && echo different; wait
## bg-dollar-bang-sticks
true & a=$!; wait; [ "$a" = "$!" ] && echo same
## bg-job-stdin-devnull
cat & wait; echo done
## bg-subshell-isolated-vars
x=1; (x=2) & wait; echo $x
## bg-redirect-stdout-file
echo hi >out & wait; cat out
## bg-pipeline
echo x | cat >out & wait; cat out
## bg-compound-and-or
{ true && echo andor >out; } & wait; cat out
## bg-then-fg
echo a >o1 & wait; echo b
## bg-status-of-amp
false & echo $?; wait
## bg-wait-on-pid-var-use
sh -c 'exit 3' & pid=$!; wait "$pid"; echo $?
## kill-l-lists-names
kill -l | grep -c INT | tr -d ' '
## kill-l-number
kill -l 2
## kill-l-number-9
kill -l 9
## kill-l-number-15
kill -l 15
## kill-l-exit-status-128-plus
kill -l 130
## kill-no-such-pid-fails
kill 99999 2>/dev/null; echo $?
## kill-signal-name-self-trap
trap 'echo got' USR2; kill -s USR2 $$; echo after
## kill-signal-hup-self-trap
trap 'echo got' HUP; kill -HUP $$; echo after
## kill-zero-self
kill -0 $$; echo $?
## kill-negative-status-bad-pid-na
kill -s TERM 99999 2>/dev/null; echo $?
