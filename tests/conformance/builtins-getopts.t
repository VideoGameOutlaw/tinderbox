## simple-flag
set -- -a; getopts a o; echo "$o $?"
## two-flags-loop
set -- -a -b; while getopts ab o; do printf '%s ' $o; done; echo
## combined-flags
set -- -ab; while getopts ab o; do printf '%s ' $o; done; echo
## flag-with-arg-separate
set -- -f val; getopts f: o; echo "$o $OPTARG"
## flag-with-arg-attached
set -- -fval; getopts f: o; echo "$o $OPTARG"
## flag-with-arg-after-combined
set -- -af val; while getopts af: o; do printf '%s:%s ' $o "$OPTARG"; done; echo
## optind-initial
echo $OPTIND
## optind-after-flag
set -- -a x; getopts a o; echo $OPTIND
## optind-after-combined-done
set -- -ab x; getopts ab o; getopts ab o; echo $OPTIND
## optind-after-arg-separate
set -- -f v x; getopts f: o; echo $OPTIND
## optind-after-arg-attached
set -- -fv x; getopts f: o; echo $OPTIND
## shift-optind
set -- -a -b rest; while getopts ab o; do :; done; shift $((OPTIND-1)); echo "$1"
## end-at-nonoption
set -- -a x -b; while getopts ab o; do printf '%s ' $o; done; echo
## end-status-nonzero
set -- x; getopts a o; echo $?
## end-at-double-dash
set -- -a -- -b; while getopts ab o; do printf '%s ' $o; done; echo
## end-double-dash-optind
set -- -a -- -b; while getopts ab o; do :; done; echo $OPTIND
## end-var-is-question
set -- x; getopts a o; echo "$o"
## end-single-dash-operand
set -- -; getopts a o; echo $?
## no-args-status
set --; getopts a o; echo $?
## unknown-option-var
set -- -z; getopts a o 2>/dev/null; echo "$o"
## unknown-option-status-zero
set -- -z; getopts a o 2>/dev/null; echo $?
## unknown-option-stderr
set -- -z; getopts a o; echo "$o"
## unknown-option-silent-var
set -- -z; getopts :a o; echo "$o $OPTARG"
## unknown-option-silent-no-stderr
set -- -z; getopts :a o; echo done
## missing-arg-var
set -- -f; getopts f: o 2>/dev/null; echo "$o"
## missing-arg-stderr
set -- -f; getopts f: o; echo "$o"
## missing-arg-silent
set -- -f; getopts :f: o; echo "$o $OPTARG"
## missing-arg-silent-optarg-letter
set -- -f; getopts :f: o; echo "$OPTARG"
## optarg-empty-arg
set -- -f ''; getopts f: o; echo "[$OPTARG] $OPTIND"
## optarg-with-space
set -- -f 'a b'; getopts f: o; printf '<%s>\n' "$OPTARG"
## optarg-dash-value
set -- -f -x; getopts f: o; echo "$o $OPTARG"
## optarg-dashdash-value
set -- -f --; getopts f: o; echo "$o $OPTARG"
## loop-case-typical
set -- -a -b val file
while getopts ab: o; do
  case $o in a) echo A;; b) echo B=$OPTARG;; esac
done
shift $((OPTIND-1)); echo "$@"
## loop-with-unknown
set -- -a -z -b
while getopts ab o 2>/dev/null; do printf '%s ' $o; done; echo
## loop-count
set -- -a -a -a; n=0; while getopts a o; do n=$((n+1)); done; echo $n
## loop-no-options
set -- x y; while getopts a o; do echo no; done; echo $OPTIND
## loop-explicit-args
while getopts ab o -a -b; do printf '%s ' $o; done; echo
## explicit-args-ignore-positional
set -- -x; while getopts ab o -a; do printf '%s ' $o; done; echo
## explicit-args-optind
while getopts ab o -a -b rest; do :; done; echo $OPTIND
## reset-optind
set -- -a; getopts a o; OPTIND=1; getopts a o; echo $o
## reset-optind-reparse
set -- -a -b; while getopts ab o; do :; done; OPTIND=1; while getopts ab o; do printf '%s ' $o; done; echo
## in-function-uses-function-args
f() { while getopts ab o; do printf '%s ' $o; done; echo; }; f -a -b
## in-function-optind-reset
f() { OPTIND=1; while getopts ab o; do printf '%s ' $o; done; echo; }; f -a; f -b
## var-name-custom
set -- -a; getopts a opt; echo $opt
## var-name-readonly-fails-na
set -- -a; getopts a o; echo "$o"
## optstring-colon-only
set -- -a; getopts : o 2>/dev/null; echo "$o"
## optstring-multiple-arg-flags
set -- -a x -b y; while getopts a:b: o; do printf '%s=%s ' $o $OPTARG; done; echo
## optstring-mix
set -- -v -o out -q; while getopts vo:q o; do printf '%s ' $o; done; echo
## optstring-digit-option
set -- -1; getopts 1 o; echo $o
## attached-arg-with-equals
set -- -f=x; getopts f: o; echo "$OPTARG"
## flag-repeated-in-cluster
set -- -aaa; n=0; while getopts a o; do n=$((n+1)); done; echo $n
## option-after-operand-not-parsed
set -- file -a; getopts a o; echo $?
## long-option-treated-as-flags
set -- --a; getopts a o 2>/dev/null; echo "$o"
## optind-unset-after-end
set -- -a; getopts a o; getopts a o; echo $OPTIND
## optarg-after-end-na
set -- -f v; getopts f: o; getopts f: o; echo $?
## getopts-status-assign-in-if
set -- -a; if getopts a o; then echo got $o; fi
## getopts-status-assign-in-if-end
set -- x; if getopts a o; then echo got; else echo end; fi
## getopts-readonly-var
set -- -a; readonly o=1; (getopts a o) 2>/dev/null; [ $? -ne 0 ] && echo failed
## getopts-in-subshell-no-leak
set -- -a -b; (getopts ab o); getopts ab o; echo $o
## getopts-then-shift-twice
set -- -a -b x; getopts ab o; getopts ab o; shift $((OPTIND-1)); echo $1
## getopts-optarg-exported-na
set -- -f v; getopts f: o; sh -c 'echo ${OPTARG-unset}'
## getopts-args-shrink-mid-cluster
set -- -ab; getopts ab o; echo $o; set --; getopts ab o; echo "$? $o"
## getopts-arg-shorter-mid-cluster
set -- -abc; getopts abc o; echo $o; set -- -; getopts abc o; echo "$? $o"
