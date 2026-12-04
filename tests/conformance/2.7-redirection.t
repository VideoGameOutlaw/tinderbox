## out-truncate
echo a >out; echo b >out; cat out
## out-append
echo a >out; echo b >>out; cat out
## in-read
cat <a1
## in-explicit-fd0
cat 0<a1
## out-explicit-fd1
echo hi 1>out; cat out
## fd2-to-file
{ echo err >&2; } 2>out; cat out
## dup-2-to-1-pipe
{ echo o; echo e >&2; } 2>&1 | tr a-z A-Z
## order-2gt1-then-file
{ echo o; echo e >&2; } 2>&1 >out | tr a-z A-Z; echo ---; cat out
## order-file-then-2gt1
{ echo o; echo e >&2; } >out 2>&1; cat out
## stderr-silenced
{ echo e >&2; } 2>/dev/null; echo done
## stdout-to-stderr
echo x >&2 2>/dev/null; echo done
## stdout-to-stderr-captured
{ echo x >&2; } 2>&1
## close-stdin
cat <&- 2>/dev/null; [ $? -ne 0 ] && echo failed
## dup-input
exec 3<a1; cat <&3; exec 3<&-
## dup-input-read-twice
exec 3<a1; read x <&3; echo "$x"; exec 3<&-
## exec-redirect-persist
exec >out; echo hidden; exec >&-; 
## exec-fd3-write
exec 3>out; echo via3 >&3; exec 3>&-; cat out
## exec-fd3-append
echo one >out; exec 3>>out; echo two >&3; exec 3>&-; cat out
## exec-fd-close-then-error
exec 3>out; exec 3>&-; (echo x >&3) 2>/dev/null; [ $? -ne 0 ] && echo failed
## exec-saved-stdout
exec 3>&1; exec >out; echo to-file; exec >&3 3>&-; echo back; cat out
## readwrite-diamond
echo init >rw; exec 3<>rw; read x <&3; echo "$x"; exec 3>&-
## readwrite-creates
: <>newfile; [ -f newfile ] && echo created
## noclobber-blocks
set -C; echo a >out; (echo b >out) 2>/dev/null; [ $? -ne 0 ] && echo blocked; cat out
## noclobber-pipe-override
set -C; echo a >out; echo b >|out; cat out
## noclobber-append-ok
set -C; echo a >out; echo b >>out; cat out
## noclobber-devnull-ok
set -C; echo a >/dev/null; echo ok
## noclobber-new-file-ok
set -C; echo a >fresh; cat fresh
## noclobber-existing-fixture
set -C; (echo a >a1) 2>/dev/null; [ $? -ne 0 ] && echo blocked; cat a1
## noclobber-off-again
set -C; set +C; echo a >a1; cat a1
## redirect-before-command
>out echo hi; cat out
## redirect-after-command
echo hi >out; cat out
## redirect-in-middle
echo a >out b; cat out
## redirect-multiple-last-wins-content
echo hi >o1 >o2; cat o2; wc -c <o1 | tr -d ' '
## redirect-nonexistent-input-fails
cat <nofile 2>/dev/null; [ $? -ne 0 ] && echo failed
## redirect-failure-skips-command
echo ran <nofile 2>/dev/null; [ $? -ne 0 ] && echo failed
## redirect-failure-status-nonzero
(: <nofile) 2>/dev/null; [ $? -ne 0 ] && echo failed
## redirect-unwritable-dir
echo x >nodir/f 2>/dev/null; [ $? -ne 0 ] && echo failed
## redirect-fd-restored-after-builtin
echo a >out; echo b; cat out
## redirect-compound-brace
{ echo a; echo b; } >out; cat out
## redirect-compound-subshell
(echo a; echo b) >out; cat out
## redirect-compound-if
if true; then echo y; fi >out; cat out
## redirect-compound-while
i=0; while [ $i -lt 2 ]; do echo $i; i=$((i+1)); done >out; cat out
## redirect-compound-for
for i in 1 2; do echo $i; done >out; cat out
## redirect-compound-case
case a in a) echo m;; esac >out; cat out
## redirect-function-def
f() { echo infn; } >out
f; cat out
## redirect-function-call
f() { echo infn; }
f >out; cat out
## redirect-loop-input
printf '1\n2\n' >in; while read x; do echo got$x; done <in
## redirect-pipeline-input-file
cat <a1 | tr a-z A-Z
## redirect-stderr-of-compound
{ echo e >&2; echo o; } 2>&1 >/dev/null | tr a-z A-Z
## redirect-fd-number-multi-digit-ok
exec 9>out; echo nine >&9; exec 9>&-; cat out
## redirect-dup-bad-fd
(echo x >&7) 2>/dev/null; [ $? -ne 0 ] && echo failed
## redirect-word-expansion-var
f=out; echo hi >"$f"; cat "$f"
## redirect-word-space-var-no-split-when-quoted
f='o ut'; echo hi >"$f"; cat "$f"
## redirect-word-tilde
HOME=.; echo hi >~/out; cat out
## redirect-word-cmdsubst
echo hi >$(echo out); cat out
## redirect-word-arith
echo hi >o$((1+1)); cat o2
## redirect-here-and-file-order
cat <<E <a1
heredoc
E
## redirect-here-then-fd
cat 3<<E <&3
h3
E
## redirect-append-creates
echo x >>newf; cat newf
## redirect-append-no-newline-preserve
printf a >out; printf b >>out; echo; cat out; echo
## redirect-stderr-append
{ echo e >&2; } 2>>out; { echo f >&2; } 2>>out; cat out
## redirect-stdin-from-file-for-builtin-read
read x <a1; echo "$x"
## redirect-stdin-partial-read
printf 'l1\nl2\n' >in; { read a; read b; } <in; echo $a$b
## redirect-stdin-external-consumes-rest
printf 'l1\nl2\n' >in; { read a; cat; } <in; echo $a
## redirect-prefix-assign-and-redirect
x=1 sh -c 'echo $x' >out; cat out
## redirect-null-command
>out; [ -f out ] && echo created; wc -c <out | tr -d ' '
## redirect-null-command-colon
: >out; [ -f out ] && echo created
## redirect-input-null-command-no-read
<a1; echo ok
## redirect-stdout-dup-to-file-fd
exec 3>out; echo a >&3; echo b 1>&3; exec 3>&-; cat out
## redirect-fd-in-subshell-isolated
exec 3>out; (exec 3>&-); echo still >&3; exec 3>&-; cat out
## redirect-exec-restore-block
{ exec 3>out; } ; echo x >&3; exec 3>&-; cat out
## redirect-dup-of-closed
exec 3>out; exec 4>&3; exec 3>&-; echo via4 >&4; exec 4>&-; cat out
## redirect-stdin-dup-from-out-fd
exec 3<a1; cat 0<&3; exec 3<&-
## redirect-here-fd0-default
cat <<E
x
E
## redirect-stderr-to-stdout-in-cmdsubst
x=$({ echo o; echo e >&2; } 2>&1); printf '<%s>\n' "$x"
## redirect-glob-single-match
echo hi >a*1 2>/dev/null; ls
