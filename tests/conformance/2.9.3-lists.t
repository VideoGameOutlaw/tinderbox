## semicolon-seq
echo a; echo b
## newline-seq
echo a
echo b
## and-true
true && echo y
## and-false
false && echo y; echo $?
## or-true
true || echo n; echo $?
## or-false
false || echo y
## and-or-left-assoc-1
true || echo a && echo b
## and-or-left-assoc-2
false && echo a || echo b
## and-or-left-assoc-3
false || echo a && echo b
## and-or-left-assoc-4
true && false || echo c
## and-or-left-assoc-5
false && true && echo no; echo $?
## or-chain
false || false || echo third
## and-chain-status
true && true && false; echo $?
## and-or-with-newline
true &&
echo after-newline
## or-with-newline
false ||
echo after-or
## and-or-with-pipe
echo a | cat && echo b
## and-or-with-subshell
(false) || echo recovered
## and-or-with-group
{ false; } || { echo g; }
## semicolon-after-amp
true & echo fg; wait
## background-status-zero
false & echo $?; wait
## background-wait-status
sh -c 'exit 3' & wait $!; echo $?
## background-var-assign-lost
x=1; x=2 & wait; echo $x
## background-subshell-var-lost
x=1; { x=2; } & wait; echo $x
## background-stdin-null
cat & wait; echo done
## background-sequence-output
{ echo bg; } & wait; echo fg
## background-multiple
echo a >o1 & echo b >o2 & wait; cat o1 o2
## background-and-list-as-unit
{ true && echo unit; } & wait
## background-redirect
echo bgout >out & wait; cat out
## wait-no-children
wait; echo $?
## wait-all
sh -c 'exit 1' & sh -c 'exit 2' & wait; echo $?
## wait-specific-second
sh -c 'exit 1' & p1=$!; sh -c 'exit 2' & p2=$!; wait $p2; echo $?; wait $p1; echo $?
## wait-unknown-pid
wait 99999 2>/dev/null; echo $?
## exit-status-list-last
true; false; echo $?
## exit-status-compound-last
{ true; false; }; echo $?
## exit-status-empty-compound-na
( : ); echo $?
## list-in-if-condition
if true; false; then echo y; else echo n; fi
## list-in-while-cond
n=0; while n=$((n+1)); [ $n -lt 3 ]; do :; done; echo $n
## list-trailing-semicolon-in-group
{ echo a; }
## list-nested-groups
{ { echo a; }; { echo b; }; }
## and-or-in-condition
if true && false; then echo y; else echo n; fi
## and-or-in-condition-or
if false || true; then echo y; fi
## and-skips-expansion-side-effects
unset v; false && : ${v:=set}; echo ${v-unset}
## or-skips-expansion-side-effects
unset v; true || : ${v:=set}; echo ${v-unset}
## and-runs-assignment
unset v; true && v=set; echo $v
## newline-in-and-or-after-operator-multiple
true &&

echo ok
## comments-between-and-or
true &&
# comment
echo ok
## semicolon-chains
echo 1;echo 2;echo 3
## background-then-semicolon-newline
echo a > bg.out &
echo b; wait; cat bg.out
## amp-list-wait-dollar-bang-set
true & [ -n "$!" ] && echo set; wait
## and-or-pipeline-negation
! false && echo neg
## and-or-mixed-bang
true && ! false && echo yes
## subshell-list
(echo a; echo b)
## status-of-and-list-failing-left
false && true; echo $?
## status-of-or-list-failing-right
false || false; echo $?
## status-of-or-list-skipped-right
true || false; echo $?
## list-assign-then-and
x=1 && echo $x
## list-cmdsubst-fail-and
false; echo $(true) && echo ok
