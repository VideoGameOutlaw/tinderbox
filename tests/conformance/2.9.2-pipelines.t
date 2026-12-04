## two-stage
echo hello | tr a-z A-Z
## three-stage
echo abc | tr a-c A-C | tr A B
## status-last-true
false | true; echo $?
## status-last-false
true | false; echo $?
## status-middle-ignored
false | cat | true; echo $?
## bang-inverts-true
! true; echo $?
## bang-inverts-false
! false; echo $?
## bang-inverts-pipeline
! true | false; echo $?
## bang-inverts-pipeline-2
! false | true; echo $?
## bang-inverts-nonzero-to-1
! sh -c 'exit 5'; echo $?
## bang-in-and-list
! false && echo ran
## bang-in-or-list
! true || echo ran
## bang-space-required
! echo hi >/dev/null; echo $?
## pipeline-subshell-var-lost
x=1; echo a | { x=2; }; echo $x
## pipeline-last-stage-subshell-var
x=1; echo a | read x; echo ${x}
## pipeline-read-in-group
echo a | { read x; echo "got $x"; }
## pipeline-while-loop
printf '1\n2\n' | while read l; do echo "[$l]"; done
## pipeline-while-var-lost
n=0; printf '1\n2\n' | while read l; do n=$((n+1)); done; echo $n
## pipeline-with-compound
echo b | { cat; echo c; }
## pipeline-subshell-stage
echo x | (cat; echo y)
## pipeline-function-stage
f() { tr a-z A-Z; }; echo abc | f
## pipeline-function-exit-status
f() { return 3; }; f | cat; echo $?
## pipeline-newline-after-pipe
echo a |
cat
## pipeline-newline-after-pipe-blank-lines
echo a |

cat
## pipeline-stderr-not-piped
{ echo o; echo e >&2; } 2>/dev/null | cat
## pipeline-stderr-piped-via-dup
{ echo o; echo e >&2; } 2>&1 | wc -l | tr -d ' '
## pipeline-sigpipe-yes-head
yes | head -n 2
## pipeline-sigpipe-status-ignored
yes | head -n 1 >/dev/null; echo $?
## pipeline-exit-in-stage-no-parent-exit
echo a | { exit 3; }; echo alive $?
## pipeline-or-list-after
false | false || echo second
## pipeline-and-list-after
true | true && echo second
## pipeline-bg
echo bg | cat & wait; echo done
## pipeline-redirect-out-stage-1
echo a | cat >out; cat out
## pipeline-redirect-stage-in
echo ignored | cat <a1
## pipeline-count-lines
printf 'a\nb\nc\n' | wc -l | tr -d ' '
## pipeline-empty-stdin
cat </dev/null | wc -c | tr -d ' '
## pipeline-assign-prefix
echo a | v=1 sh -c 'cat; echo $v'
## pipeline-cmdsubst-inside
echo $(echo a | tr a b)
## pipeline-with-heredoc
cat <<E | tr a-z A-Z
text
E
## pipeline-bang-with-newline-compound
! { false; } | { true; }
echo $?
## pipeline-fd-closed-stage
echo a | { cat; } | cat
## pipeline-order-independent-output
{ echo one; } | { cat; echo two; }
## pipeline-not-found-status-127
true | nonexistent_cmd_zz 2>/dev/null; echo $?
## pipeline-not-found-first-ok
nonexistent_cmd_zz 2>/dev/null | true; echo $?
## pipeline-subshell-exit-status-last
echo x | (exit 4); echo $?
## pipeline-brace-in-pipe-cd-lost
echo a | { cd dir; }; [ -f a1 ] && echo stayed
## pipeline-tr-sort-uniq
printf 'b\na\nb\n' | sort | uniq
## pipeline-sort-nr
printf '1\n3\n2\n' | sort -r | head -n 1
## pipeline-three-hundred-stages
s='echo hi'; i=0; while [ $i -lt 300 ]; do s="$s | cat"; i=$((i+1)); done; eval "$s"; echo "st=$?"
## pipeline-long-last-status
s='true'; i=0; while [ $i -lt 299 ]; do s="$s | true"; i=$((i+1)); done; eval "$s | (exit 3)"; echo "st=$?"
