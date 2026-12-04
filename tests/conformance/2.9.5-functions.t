## define-call
f() { echo hi; }; f
## define-status-zero
f() { :; }; echo $?
## args
f() { echo "$1-$2"; }; f a b
## args-count
f() { echo $#; }; f a b c
## args-at-quoted
f() { printf '<%s>\n' "$@"; }; f 'a b' c
## args-star
f() { printf '<%s>\n' "$*"; }; f a b
## args-restored-after-return
set -- o1 o2; f() { set -- n1; echo $1; }; f a; echo $1 $2
## args-shift-in-function
f() { shift; echo $1 $#; }; f a b c
## args-zero-unchanged
f() { echo $0; }; f
## args-empty-call
f() { echo $#; }; f
## args-empty-string-arg
f() { echo $#; }; f ''
## return-value
f() { return 3; }; f; echo $?
## return-no-arg-uses-last-status
f() { false; return; }; f; echo $?
## return-no-arg-true
f() { true; return; }; f; echo $?
## return-stops
f() { echo a; return 0; echo b; }; f
## return-in-nested-if
f() { if true; then return 5; fi; echo no; }; f; echo $?
## return-in-loop
f() { for i in 1 2 3; do [ $i -eq 2 ] && return $i; done; }; f; echo $?
## return-from-while-in-function
f() { while true; do return 9; done; }; f; echo $?
## status-is-last-command
f() { true; false; }; f; echo $?
## status-last-true
f() { false; true; }; f; echo $?
## globals-visible
x=1; f() { echo $x; }; f
## globals-modified
x=1; f() { x=2; }; f; echo $x
## globals-created
f() { y=new; }; f; echo $y
## function-calls-function
a() { b; }; b() { echo inb; }; a
## recursion
f() { if [ $1 -gt 0 ]; then echo $1; f $(($1-1)); fi; }; f 3
## recursion-factorial
f() { if [ $1 -le 1 ]; then echo 1; else echo $(( $1 * $(f $(($1-1))) )); fi; }; f 5
## redefine
f() { echo 1; }; f() { echo 2; }; f
## define-inside-function
f() { g() { echo g; }; }; f; g
## unset-function
f() { echo f; }; unset -f f; f 2>/dev/null; echo $?
## unset-function-keeps-var
f=var; f() { echo f; }; unset -f f; echo $f
## function-body-compound-if
f() if true; then echo y; fi
f
## function-body-subshell
f() ( echo sub; )
f
## function-body-subshell-isolated
x=1; f() ( x=2 ); f; echo $x
## function-body-redirect
f() { echo out; } >out; f; cat out
## function-body-redirect-at-call
f() { echo out; }; f >out; cat out
## function-in-pipeline
f() { cat; }; echo a | f
## function-in-pipeline-var-lost
f() { x=2; }; x=1; f | cat; echo $x
## function-in-cmdsubst
f() { echo r; }; echo "$(f)"
## function-output-capture-status
f() { echo r; return 4; }; x=$(f); echo $? $x
## function-stdin-passthrough
f() { cat; }; f <a1
## function-name-with-underscore-digits
f_1() { echo ok; }; f_1
## function-name-shadow-external
ls() { echo myls; }; ls
## function-with-prefix-assign
f() { echo ${v-unset}; }; v=1 f
## function-prefix-assign-restored-or-not-skip
f() { sh -c 'echo $v'; }; v=1 f
## function-exit-exits-shell-in-subshell
f() { exit 3; }; (f); echo $?
## function-exit-whole-script
f() { exit 3; }; f; echo notreached
## function-set-positional-persists-in-call
f() { set -- x y z; echo $#; }; f a
## function-caller-positional-intact
f() { echo "$@"; }; g() { f "$@" extra; }; g a b
## function-call-via-command
f() { echo fn; }; command -v f >/dev/null && echo found
## function-via-eval
f() { echo fn; }; eval f
## function-exported-var-visible-to-child
f() { sh -c 'echo $e'; }; export e=1; f
## function-local-via-subshell-idiom
x=1; f() ( x=2; echo $x ); f; echo $x
## function-return-outside-in-subshell-na
f() { (return 2); echo $?; }; f
## function-return-in-eval
f() { eval 'return 6'; echo no; }; f; echo $?
## function-return-in-dot
echo 'return 4' >inc; f() { . ./inc; echo no; }; f; echo $?
## function-hash-in-name-not
f() { echo "$#"; }; f 1 2 3 4 5 6 7 8 9 10 11
## function-tenth-arg
f() { echo ${10}; }; f 1 2 3 4 5 6 7 8 9 ten
## function-empty-body-na
f() { :; }; f; echo $?
## function-def-with-newlines
f()
{
  echo multi
}
f
## function-def-then-call-same-line
f() { echo x; }; f; f
## function-call-before-definition-fails
f 2>/dev/null; echo $?
## function-keyword-arg-quoting
f() { printf '<%s>\n' "$1"; }; f "a  b"
## function-unset-var-in-function
x=1; f() { unset x; }; f; echo ${x-gone}
## function-readonly-error
f() { readonly r=1; }; f; (r=2) 2>/dev/null; [ $? -ne 0 ] && echo ro
## function-arg-expansion-at-call
x=1; f() { echo $1; }; f $x; x=2
## function-in-and-or
f() { return 1; }; f || echo failed
## function-shift-too-far-na
f() { shift; shift; echo $#; }; f a b
## function-getopts-inside
f() { while getopts ab o; do printf '%s' $o; done; echo; }; f -a -b
## function-return-status-masked-by-bang
f() { return 1; }; ! f; echo $?
## function-definition-status-redirect-na
f() { echo hi; }; f > out; cat out
## function-times-call-count
c=0; f() { c=$((c+1)); }; f; f; f; echo $c
## function-deep-recursion-redirections-restored
f() { if [ "$1" -gt 0 ]; then { f $(($1 - 1)) >/dev/null; } 2>/dev/null; echo "L$1"; fi; }; f 600 | wc -l | tr -d ' '
