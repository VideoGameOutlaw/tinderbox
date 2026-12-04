## e-simple
set -e; false; echo no
## e-simple-status
set -e; false; echo no; echo ok >/dev/null
## e-true-continues
set -e; true; echo yes
## e-and-list-left-fails
set -e; false && echo a; echo reached
## e-and-list-right-fails
set -e; true && false; echo notreached
## e-or-list-left-fails-right-ok
set -e; false || true; echo reached
## e-or-list-both-fail
set -e; false || false; echo notreached
## e-and-or-chain-middle
set -e; true && false || true; echo reached
## e-and-or-last-fails
set -e; false || true && false; echo notreached
## e-if-condition-ignored
set -e; if false; then :; fi; echo reached
## e-if-condition-multi
set -e; if true; false; then :; fi; echo reached
## e-if-body-fails
set -e; if true; then false; echo no; fi; echo no2
## e-elif-condition-ignored
set -e; if false; then :; elif false; then :; fi; echo reached
## e-while-condition-ignored
set -e; while false; do :; done; echo reached
## e-until-condition-ignored
set -e; n=0; until [ $n -ge 1 ]; do n=1; done; echo reached
## e-while-body-fails
set -e; while true; do false; echo no; done; echo no2
## e-for-body-fails
set -e; for i in 1 2; do false; echo no; done; echo no2
## e-negated-pipeline-ignored
set -e; ! false; echo reached
## e-negated-true
set -e; ! true; echo reached
## e-negated-pipeline-two
set -e; ! true | false; echo reached
## e-pipeline-last-fails
set -e; true | false; echo no
## e-pipeline-first-fails-ignored
set -e; false | true; echo reached
## e-subshell-fails-exits
set -e; (false; echo inside); echo no
## e-subshell-fails-status
set -e; (exit 3); echo no
## e-subshell-in-condition
set -e; if (false; echo inside); then echo then; fi; echo reached
## e-subshell-in-and-list
set -e; (false; echo inside) && echo then; echo reached
## e-subshell-in-or-list
set -e; (false; echo inside) || echo recovered; echo reached
## e-function-body-fails
set -e; f() { false; echo inf; }; f; echo no
## e-function-in-condition
set -e; f() { false; echo inf; }; if f; then echo then; fi; echo reached
## e-function-in-and-list
set -e; f() { false; echo inf; }; f && echo then; echo reached
## e-function-in-or-list
set -e; f() { false; echo inf; }; f || echo recovered; echo reached
## e-function-returns-nonzero
set -e; f() { return 3; }; f; echo no
## e-function-return-in-condition
set -e; f() { return 3; }; if f; then :; else echo else; fi; echo reached
## e-group-fails
set -e; { false; echo in; }; echo no
## e-group-in-and-list
set -e; { false; echo in; } && echo then; echo reached
## e-group-in-or-list
set -e; { false; echo in; } || echo rec; echo reached
## e-case-body-fails
set -e; case a in a) false; echo no;; esac; echo no2
## e-case-no-match-ok
set -e; case z in a) :;; esac; echo reached
## e-cmdsubst-assignment-fails
set -e; x=$(false); echo no
## e-cmdsubst-in-arg-ignored
set -e; echo $(false) arg; echo reached
## e-cmdsubst-assign-with-true
set -e; x=$(false; true); echo reached
## e-cmdsubst-inner-set-e-na
set -e; x=$(false; echo inside); echo "[$x]"
## e-assignment-only-ok
set -e; x=1; echo reached
## e-redirect-failure-exits
( set -e; cat <nofile; echo no ) 2>/dev/null; [ $? -ne 0 ] && echo failed
## e-external-nonzero
set -e; sh -c 'exit 2'; echo no
## e-command-not-found
set -e; nonexistent_cmd_zz 2>/dev/null; echo no
## e-bang-before-failing-command-in-list
set -e; ! false && echo a; echo reached
## e-exit-trap-runs
set -e; trap 'echo trap' EXIT; false; echo no
## e-exit-status-is-failing-status
set -e; sh -c 'exit 5'; echo no
## e-off-again
set -e; set +e; false; echo reached
## e-set-minus-e-late
false; set -e; echo before; false; echo no
## e-dollar-minus-has-e
set -e; case $- in *e*) echo has;; esac
## e-not-set-by-default
case $- in *e*) echo has;; *) echo not;; esac
## e-eval-fails
set -e; eval false; echo no
## e-eval-in-condition
set -e; if eval 'false; echo inside'; then echo then; fi; echo reached
## e-dot-fails
set -e; echo 'false' >inc; . ./inc; echo no
## e-test-fails-bare
set -e; [ 1 -eq 2 ]; echo no
## e-test-fails-in-and
set -e; [ 1 -eq 2 ] && echo a; echo reached
## e-test-fails-in-or
set -e; [ 1 -eq 2 ] || echo a; echo reached
## e-break-in-loop-ok
set -e; for i in 1 2; do break; done; echo reached
## e-continue-ok
set -e; for i in 1 2; do continue; echo no; done; echo reached
## e-while-read-eof-ok
set -e; while read x </dev/null; do :; done; echo reached
## e-subshell-exit-zero-continues
set -e; (exit 0); echo reached
## e-pipeline-in-cmdsub
set -e; x=$(echo a | cat); echo "$x"
## e-wait-status
set -e; sh -c 'exit 2' & wait $!; echo no
## e-wait-all-ok
set -e; sh -c 'exit 2' & wait; echo reached
## e-trap-handler-failure-na
set -e; trap 'false; echo in-handler' USR1; kill -s USR1 $$; echo reached
## e-not-in-negation-compound
set -e; ! { false; echo in; }; echo reached
## e-last-in-and-or-list-inner-fail
set -e; false && true; echo reached
## e-nested-and-or-in-func
set -e; f() { false && true; echo ok; }; f; echo reached
## e-arith-zero-na
set -e; echo $((0)); echo reached
## u-unset-var-fails
set -u; (echo $u) 2>/dev/null; [ $? -ne 0 ] && echo failed
## u-unset-var-stderr
set -u; (echo $u); echo after
## u-unset-exits-shell
( set -u; echo $u; echo notreached ) 2>/dev/null; [ $? -ne 0 ] && echo failed
## u-set-var-ok
set -u; x=1; echo $x
## u-empty-var-ok
set -u; x=; echo "[$x]"
## u-default-expansion-ok
set -u; echo ${u-d}
## u-default-colon-ok
set -u; echo ${u:-d}
## u-alt-expansion-ok
set -u; echo "[${u+x}]"
## u-assign-expansion-ok
set -u; echo ${u:=d}
## u-error-expansion-still-errors
set -u; (echo ${u?msg}) 2>/dev/null; [ $? -ne 0 ] && echo failed
## u-length-unset-fails
set -u; (echo ${#u}) 2>/dev/null; [ $? -ne 0 ] && echo failed
## u-positional-unset-fails
set -u; set --; (echo $1) 2>/dev/null; [ $? -ne 0 ] && echo failed
## u-positional-default-ok
set -u; set --; echo ${1-none}
## u-at-with-no-args-ok
set -u; set --; echo "$@"; echo ok
## u-star-with-no-args-ok
set -u; set --; echo "$*"; echo ok
## u-hash-ok
set -u; set --; echo $#
## u-qmark-ok
set -u; echo $?
## u-bang-no-bg-na
set -u; (echo $!) 2>/dev/null; echo done
## u-unset-then-use
set -u; x=1; unset x; (echo $x) 2>/dev/null; [ $? -ne 0 ] && echo failed
## u-off
set -u; set +u; echo "[$u]"
## u-unset-in-dquote
set -u; (echo "a${u}b") 2>/dev/null; [ $? -ne 0 ] && echo failed
## u-assign-rhs
set -u; (x=$u) 2>/dev/null; [ $? -ne 0 ] && echo failed
## u-in-case-word
set -u; (case $u in *) :;; esac) 2>/dev/null; [ $? -ne 0 ] && echo failed
## u-dollar-minus
set -u; case $- in *u*) echo has;; esac
## f-disables-glob
set -f; printf '<%s>\n' a*
## f-disables-glob-q
set -f; printf '<%s>\n' ?1
## f-disables-glob-bracket
set -f; printf '<%s>\n' [ab]1
## f-quoted-same
set -f; printf '<%s>\n' "a*"
## f-off-restores
set -f; set +f; printf '<%s>\n' a1*
## f-case-pattern-still-matches
set -f; case abc in a*) echo y;; esac
## f-param-pattern-still-works
set -f; x=abc; echo ${x#a*}
## f-for-list-literal
set -f; for i in a*; do echo $i; done
## f-dollar-minus
set -f; case $- in *f*) echo has;; esac
## f-in-subshell-isolated
(set -f); printf '<%s>\n' a1*
## f-assign-var-glob-literal
set -f; x=*; printf '<%s>\n' $x
## C-blocks-overwrite
set -C; echo a >out; (echo b >out) 2>/dev/null; [ $? -ne 0 ] && echo blocked
## C-allows-new
set -C; echo a >new; cat new
## C-pipe-override
set -C; echo a >out; echo b >|out; cat out
## C-append-ok
set -C; echo a >out; echo b >>out; cat out
## C-off
set -C; set +C; echo a >out; echo b >out; cat out
## C-dollar-minus
set -C; case $- in *C*) echo has;; esac
## C-devnull-ok
set -C; echo x >/dev/null; echo $?
## C-stderr-redirect-existing
set -C; echo a >out; (echo e >&2) 2>out 2>/dev/null; echo done
## C-readwrite-not-clobber
set -C; echo a >out; : <>out; echo ok
## C-heredoc-na
set -C; cat >new <<E
x
E
cat new
## C-multiple-new-files
set -C; echo a >n1; echo b >n2; cat n1 n2
## C-redirect-fail-status-subshell
set -C; echo a >out; ( : >out ) 2>/dev/null; [ $? -ne 0 ] && echo blocked
## C-exec-redirect-fails-na
set -C; echo a >out; (exec >out) 2>/dev/null; [ $? -ne 0 ] && echo blocked
## n-skips-execution
set -n; echo hidden
## n-status-zero
(set -n; echo hidden); echo $?
## n-syntax-error-still-detected
(set -n; echo 'if' >s.sh) ; sh -n s.sh 2>/dev/null; [ $? -ne 0 ] && echo bad
## n-script-with-n-flag
printf 'echo hi\n' >s.sh; sh -n s.sh; echo $?
## n-script-with-n-flag-syntax
printf 'if then\n' >s.sh; sh -n s.sh 2>/dev/null; [ $? -ne 0 ] && echo syntax
## n-script-no-effects
printf 'echo hi >made\n' >s.sh; sh -n s.sh; [ -f made ] && echo made || echo notmade
## n-script-subsequent-lines
printf 'echo a\necho b\n' >s.sh; sh -n s.sh | wc -c | tr -d ' '
## x-trace-stderr-present
set -x; echo hi 2>&1 >/dev/null | wc -c | tr -d ' ' >/dev/null; echo ok
## x-trace-stdout-unaffected
set -x; echo out 2>/dev/null
## x-trace-stderr-nonempty
set -x
echo traced
## x-trace-off-stderr-empty
set -x; set +x; echo quiet
## x-trace-stderr-count-nonzero
{ set -x; echo a; } 2>err; [ -s err ] && echo traced
## x-trace-no-trace-without-x
{ echo a; } 2>err; [ -s err ] && echo traced || echo quiet
## x-trace-ps4-default-prefix
{ set -x; echo a; } 2>err; head -n 1 err | cut -c1-1
## x-trace-ps4-custom
{ PS4='T: '; set -x; echo a; } 2>err; grep -c '^T: ' err | tr -d ' ' >/dev/null; sed -n 2p err
## x-trace-shows-expanded
{ x=v; set -x; echo $x; } 2>err; grep -c 'echo v' err | tr -d ' '
## x-trace-in-subshell-isolated
(set -x; :) 2>/dev/null; echo done
## x-dollar-minus
set -x; case $- in *x*) echo has;; esac
## x-trace-function-call-traced
{ f() { :; }; set -x; f; } 2>err; [ -s err ] && echo traced
## a-allexport-exports
set -a; v=1; sh -c 'echo $v'
## a-off-no-export
set -a; set +a; v=1; sh -c 'echo ${v-unset}'
## a-affects-later-only
v=1; set -a; sh -c 'echo ${v-unset}'
## a-existing-var-assign-exports
v=1; set -a; v=2; sh -c 'echo ${v-unset}'
## a-function-assign-exports
set -a; f() { w=fn; }; f; sh -c 'echo $w'
## a-for-var-exported
set -a; for i in 1; do :; done; sh -c 'echo $i'
## a-read-var-exported
set -a; read r <<E
rv
E
sh -c 'echo $r'
## a-dollar-minus
set -a; case $- in *a*) echo has;; esac
## a-in-subshell-isolated
(set -a); v=1; sh -c 'echo ${v-unset}'
## a-with-dot-file
echo 'dv=1' >inc; set -a; . ./inc; sh -c 'echo $dv'
## a-with-eval
set -a; eval 'ev=1'; sh -c 'echo $ev'
## a-arith-assign-exports
set -a; : $((av=3)); sh -c 'echo $av'
## a-default-assign-exports
set -a; unset u; : ${u:=1}; sh -c 'echo $u'
## o-listing-has-noglob
set -o | grep -c noglob | tr -d ' '
## o-noglob-eq-f
set -o noglob; printf '<%s>\n' a*
## o-plus-o-noglob
set -f; set +o noglob; printf '<%s>\n' a1*
## o-errexit-eq-e
set -o errexit; false; echo no
## o-nounset-eq-u
set -o nounset; (echo $u) 2>/dev/null; [ $? -ne 0 ] && echo failed
## o-noclobber-eq-C
set -o noclobber; echo a >out; (echo b >out) 2>/dev/null; [ $? -ne 0 ] && echo blocked
## o-allexport-eq-a
set -o allexport; v=1; sh -c 'echo $v'
## o-xtrace-eq-x
set -o xtrace; case $- in *x*) echo has;; esac
## o-noexec-eq-n
set -o noexec; echo hidden
## o-unknown-fails
(set -o nosuchoption_zz) 2>/dev/null; [ $? -ne 0 ] && echo failed
## o-unknown-flag-fails
(set -Z) 2>/dev/null; [ $? -ne 0 ] && echo failed
## set-combined-flags
set -fu; case $- in *f*u*|*u*f*) echo both;; esac
## set-combined-then-unset
set -fu; set +fu; case $- in *f*|*u*) echo some;; *) echo none;; esac
## set-flags-and-args
set -f -- a b; echo $# $1; case $- in *f*) echo f;; esac
## set-dash-dash-keeps-flags
set -f; set -- x; case $- in *f*) echo f;; esac
## set-dash-clears-xv
set -x; set - 2>/dev/null; case $- in *x*) echo x;; *) echo nox;; esac
## set-flags-subshell-inherit
set -f; (printf '<%s>\n' a*)
## set-flags-function-global
f() { set -f; }; f; printf '<%s>\n' a*
## set-flags-eval
eval 'set -f'; printf '<%s>\n' a*
## set-dollar-minus-no-args-no-extra
case $- in *[efuCnxva]*) echo flags;; *) echo none;; esac
## set-e-subshell-inherits
set -e; (false; echo no); echo no2
## set-e-then-u
set -eu; echo ok
## set-v-verbose-stderr
{ set -v; echo a; } 2>err; [ -s err ] && echo verbose
## set-v-off
{ set -v; set +v; echo a; } 2>err; grep -c 'echo a' err | tr -d ' '
## set-dollar-minus-v
set -v 2>/dev/null; case $- in *v*) echo has;; esac
