## break-simple
for i in 1 2 3; do echo $i; break; done
## break-while
while true; do echo x; break; done
## break-level-2
for i in 1 2; do for j in a b; do echo $i$j; break 2; done; done; echo end
## break-level-1-inner-only
for i in 1 2; do for j in a b; do echo $i$j; break; done; done
## break-level-larger-than-nesting
for i in 1 2; do echo $i; break 5; done; echo end
## break-in-until
until false; do echo x; break; done
## break-status-zero
for i in 1; do break; done; echo $?
## break-in-case
for i in 1 2; do case $i in 1) break;; esac; done; echo $i
## break-in-if
for i in 1 2 3; do if [ $i -eq 2 ]; then break; fi; echo $i; done
## break-in-subshell-in-loop-no-effect
for i in 1 2; do (break) 2>/dev/null; echo $i; done
## break-out-of-nested-while
n=0; while true; do while true; do n=$((n+1)); break 2; done; done; echo $n
## break-in-pipeline-loop
printf '1\n2\n3\n' | while read x; do echo $x; break; done
## continue-simple
for i in 1 2 3; do [ $i -eq 2 ] && continue; echo $i; done
## continue-level-2
for i in 1 2; do for j in a b; do [ $j = a ] && continue 2; echo $i$j; done; done; echo end
## continue-while
n=0; while [ $n -lt 3 ]; do n=$((n+1)); [ $n -eq 2 ] && continue; echo $n; done
## continue-until
n=0; until [ $n -ge 3 ]; do n=$((n+1)); [ $n -eq 2 ] && continue; echo $n; done
## continue-level-bigger-than-nesting
for i in 1 2; do echo $i; continue 9; echo no; done
## continue-status-zero
for i in 1; do continue; done; echo $?
## colon-status
: arg; echo $?
## colon-expands-args
: ${x:=set}; echo $x
## colon-redirect
: >out; [ -f out ] && echo y
## dot-basic
echo 'v=fromfile' >inc; . ./inc; echo $v
## dot-no-slash-uses-path
echo 'echo ran' >inc; PATH=.:$PATH; . inc
## dot-args-positional
echo 'echo "$# $1"' >inc; . ./inc a b
## dot-args-restore
echo 'echo in' >inc; set -- o1; . ./inc a; echo $1
## dot-no-args-sees-caller
echo 'echo "$1"' >inc; set -- cp; . ./inc
## dot-status-last
echo 'false' >inc; . ./inc; echo $?
## dot-status-true
echo 'true' >inc; . ./inc; echo $?
## dot-empty-file-status
: >inc; false; . ./inc; echo $?
## dot-defines-function
echo 'f() { echo fn; }' >inc; . ./inc; f
## dot-return
printf 'echo a\nreturn 3\necho b\n' >inc; . ./inc; echo $?
## dot-return-zero
printf 'echo a\nreturn\necho b\n' >inc; . ./inc; echo $?
## dot-exit
echo 'exit 4' >inc; (. ./inc; echo no); echo $?
## dot-nonexistent-status
(. ./nonexistent_file) 2>/dev/null; [ $? -ne 0 ] && echo failed
## dot-break-na
printf 'echo a\n' >inc; for i in 1 2; do . ./inc; done
## dot-modifies-vars
echo 'x=$((x+1))' >inc; x=0; . ./inc; . ./inc; echo $x
## dot-cd-persists
echo 'cd dir' >inc; . ./inc; [ -f x ] && echo moved
## dot-in-function
echo 'echo "$1"' >inc; f() { . ./inc arg; }; f
## dot-quoted-name
echo 'echo q' >inc; . "./inc"
## eval-basic
eval 'echo hi'
## eval-concat-args
eval echo a b
## eval-var-indirection
x=y; y=5; eval "echo \$$x"
## eval-set-var
eval 'v=1'; echo $v
## eval-multiple-commands
eval 'echo a; echo b'
## eval-no-args-status
false; eval; echo $?
## eval-empty-string-status
false; eval ''; echo $?
## eval-status-of-command
eval 'false'; echo $?
## eval-quoting-level
eval 'printf "<%s>\n" "a b"'
## eval-double-expansion
x='$y'; y=v; eval "echo $x"
## eval-in-function
f() { eval 'echo "$1"'; }; f arg
## eval-defines-function
eval 'f() { echo fn; }'; f
## eval-redirect
eval 'echo hi' >out; cat out
## eval-inside-redirect
eval 'echo hi >out'; cat out
## eval-with-positional
set -- 'a b'; eval 'printf "<%s>\n" "$1"'
## eval-with-star
set -- a b; eval 'echo "$*"'
## eval-assign-prefix-persist-na
eval 'echo $((1+1))'
## eval-break
for i in 1 2; do eval 'break'; echo no; done; echo end
## eval-continue
for i in 1 2; do eval 'continue'; echo no; done; echo end
## eval-return-na
f() { eval 'echo a'; echo b; }; f
## eval-exit-whole-shell
eval 'exit 3'; echo no
## eval-newline-join
eval 'x=1
echo $x'
## eval-nested
eval eval echo deep
## eval-builds-command-with-glob
eval 'echo a*'
## eval-quoted-glob
eval "echo 'a*'"
## eval-here-doc
eval 'cat <<E
heredoc
E'
## exec-replaces-shell
(exec echo hi; echo no)
## exec-redirect-only-persist
exec 3>out; echo a >&3; exec 3>&-; cat out
## exec-not-found-exits
(exec nonexistent_cmd_zz) 2>/dev/null; echo $?
## exec-not-found-noninteractive-script-exits-na
(exec nonexistent_cmd_zz; echo after) 2>/dev/null; echo $?
## exec-with-assignment-env
(x=1 exec sh -c 'echo $x')
## exec-status-passthrough
(exec sh -c 'exit 6'); echo $?
## exec-args-expanded
(exec printf '<%s>\n' a 'b c')
## exit-simple
(exit 3); echo $?
## exit-zero
(exit 0); echo $?
## exit-no-arg-uses-status
(false; exit); echo $?
## exit-in-subshell-no-parent
(exit 9); echo parent
## exit-large-wraps
(exit 256); echo $?
## exit-from-function
f() { exit 4; }; (f; echo no); echo $?
## exit-from-loop
(for i in 1 2; do exit 7; done); echo $?
## exit-from-pipeline-stage
echo a | (exit 3); echo $?
## exit-with-trap-runs-trap
(trap 'echo t' EXIT; exit 1); echo $?
## export-basic
export x=1; sh -c 'echo $x'
## export-name-only
x=2; export x; sh -c 'echo $x'
## export-multiple
export a=1 b=2; sh -c 'echo $a$b'
## export-later-change-reflected
export x=1; x=2; sh -c 'echo $x'
## export-unset-then-set
export x; sh -c 'echo ${x-unset}'; x=9; sh -c 'echo ${x-unset}'
## export-p-format
export zzv=1; export -p | grep -c zzv | tr -d ' '
## export-empty-value
export x=; sh -c 'echo "[${x-unset}]"'
## export-value-with-space
export x='a b'; sh -c 'printf "<%s>\n" "$x"'
## export-value-expansion
y=5; export x=$y; sh -c 'echo $x'
## export-tilde-assignment
HOME=/h; export x=~; sh -c 'echo $x'
## export-status
export x=1; echo $?
## export-readonly-fails
readonly r=1; (export r=2) 2>/dev/null; [ $? -ne 0 ] && echo failed
## export-in-function
f() { export v=fn; }; f; sh -c 'echo $v'
## export-doesnt-affect-subshell-copy
(export v=1); echo ${v-unset}
## export-then-unset
export x=1; unset x; sh -c 'echo ${x-unset}'
## readonly-basic
readonly x=1; echo $x
## readonly-prevents-assign
readonly x=1; (x=2) 2>/dev/null; echo $x
## readonly-prevents-unset
readonly x=1; (unset x) 2>/dev/null; echo $x
## readonly-name-only-keeps-value
x=3; readonly x; echo $x
## readonly-p-format
readonly zzr=1; readonly -p | grep -c zzr | tr -d ' '
## readonly-exported-visible
export x=1; readonly x; sh -c 'echo $x'
## readonly-multiple
readonly a=1 b=2; echo $a$b
## readonly-in-subshell-isolated
(readonly r=1); r=2; echo $r
## readonly-prevents-for-var
readonly i=1; (for i in 2; do :; done) 2>/dev/null; echo $i
## readonly-unset-not-assignable-after
readonly r; (r=1) 2>/dev/null; echo ${r-unset}
## readonly-assign-status-subshell
readonly x=1; (x=2) 2>/dev/null; [ $? -ne 0 ] && echo failed
## readonly-readonly-same
readonly x=1; readonly x; echo $x
## set-positional
set -- a b c; echo $# $1 $3
## set-positional-replaces
set -- a b; set -- x; echo $# $1
## set-minus-minus-empty
set -- a; set --; echo $#
## set-dollar-hash-after-set
set a b c; echo $#
## set-with-leading-dash-arg
set -- -x -y; echo $1 $2
## set-with-minus-minus-then-flags-literal
set -- -f; echo $1; case $- in *f*) echo flag;; *) echo noflag;; esac
## set-plus-minus-flag
set -f; case $- in *f*) echo on;; esac; set +f; case $- in *f*) echo on;; *) echo off;; esac
## set-no-args-lists-vars
x=1; set | grep -c '^x=' | tr -d ' '
## set-o-names
set -o | grep -c noglob | tr -d ' '
## set-o-noglob
set -o noglob; printf '<%s>\n' a*
## set-o-noclobber
set -o noclobber; (echo a >a1) 2>/dev/null; [ $? -ne 0 ] && echo blocked
## set-o-errexit
set -o errexit; false; echo no
## set-plus-o-errexit
set -e; set +o errexit; false; echo yes
## set-o-nounset
set -o nounset; (echo $u) 2>/dev/null; [ $? -ne 0 ] && echo failed
## set-o-allexport
set -o allexport; v=1; sh -c 'echo $v'
## set-o-noexec
set -o noexec; echo hi; echo $?
## set-array-expansion-no-split-quoted
set -- 'a b' c; set -- "$@" d; printf '<%s>\n' "$@"
## set-args-from-glob
set -- a*; echo $#
## set-args-from-cmdsub
set -- $(echo 1 2 3); echo $#
## set-status
set -- a; echo $?
## set-readonly-listing-na
x=1; readonly x; set | grep -c '^x=' | tr -d ' '
## shift-basic
set -- a b c; shift; echo $1 $#
## shift-n
set -- a b c d; shift 2; echo $1 $#
## shift-all
set -- a b; shift 2; echo $#
## shift-zero
set -- a b; shift 0; echo $#
## shift-too-many-status
set -- a; (shift 2) 2>/dev/null; [ $? -ne 0 ] && echo failed
## shift-in-loop
set -- a b c; while [ $# -gt 0 ]; do printf '%s' $1; shift; done; echo
## shift-no-positional
set --; (shift) 2>/dev/null; [ $? -ne 0 ] && echo failed
## shift-var-n
set -- a b c; n=2; shift $n; echo $1
## shift-arith-n
set -- a b c; shift $((1+1)); echo $1
## shift-status-zero
set -- a b; shift; echo $?
## shift-in-function
f() { shift; echo "$@"; }; f a b c
## shift-star-after
set -- a b c; shift; echo "$*"
## shift-count-then-at
set -- 'a b' c; shift; printf '<%s>\n' "$@"
## times-runs
times >/dev/null; echo $?
## times-output-two-lines
times | wc -l | tr -d ' '
## times-no-output-stderr-na
times >/dev/null 2>&1; echo ok
## trap-basic
trap 'echo t' EXIT
## trap-reset
trap 'echo t' EXIT; trap - EXIT
## trap-status
trap 'echo' USR1; echo $?
## unset-var
x=1; unset x; echo ${x-gone}
## unset-v-explicit
x=1; unset -v x; echo ${x-gone}
## unset-multiple
a=1 b=2; unset a b; echo ${a-g}${b-g}
## unset-function
f() { :; }; unset -f f; f 2>/dev/null; echo $?
## unset-nonexistent-ok
unset nope_zz; echo $?
## unset-readonly-error-status
readonly x=1; (unset x) 2>/dev/null; [ $? -ne 0 ] && echo failed
## unset-var-vs-function-same-name
f=1; f() { echo fn; }; unset -v f; f; echo ${f-gone}
## unset-then-assign
x=1; unset x; x=2; echo $x
## unset-exported-child
export x=1; unset x; sh -c 'echo ${x-gone}'
## unset-ifs-default-splitting
IFS=:; unset IFS; v='a b'; printf '<%s>\n' $v
## unset-positional-na
set -- a; unset x; echo $#
## unset-dollar-qmark-na
false; unset nope_zz; echo $?
## unset-in-subshell
x=1; (unset x); echo $x
## eval-sees-previous-status
false; eval 'echo $?'
## eval-empty-status-zero
false; eval ''; echo $?
## dot-sees-previous-status
printf 'echo $?\n' > dotst; false; . ./dotst
## dot-empty-file-status-zero
: > dotempty; false; . ./dotempty; echo $?
## export-bad-option-exits-2
export -z 2>/dev/null; echo not-reached
## readonly-bad-option-exits-2
readonly -z 2>/dev/null; echo not-reached
