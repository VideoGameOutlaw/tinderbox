## str-nonempty
[ abc ]; echo $?
## str-empty-arg
[ "" ]; echo $?
## str-unset-var-quoted
unset u; [ "$u" ]
if [ $? -eq 0 ]; then echo true; else echo false; fi
## str-z-empty
[ -z "" ]; echo $?
## str-z-nonempty
[ -z a ]; echo $?
## str-n-nonempty
[ -n a ]; echo $?
## str-n-empty
[ -n "" ]; echo $?
## str-n-unquoted-empty-var-is-single-arg
u=; [ -n $u ]
if [ $? -eq 0 ]; then echo true; else echo false; fi
## str-eq
[ a = a ]; echo $?
## str-ne-op
[ a != b ]; echo $?
## str-eq-false
[ a = b ]; echo $?
## str-ne-false
[ a != a ]; echo $?
## str-eq-empty
[ "" = "" ]; echo $?
## str-eq-spaces
[ "a b" = "a b" ]; echo $?
## str-eq-glob-literal
[ "a*" = "a*" ]; echo $?
## str-eq-star-not-pattern
[ abc = "a*" ]; echo $?
## str-lt
[ a \< b ]; echo $?
## str-gt
[ b \> a ]; echo $?
## str-lt-false
[ b \< a ]; echo $?
## int-eq
[ 3 -eq 3 ]; echo $?
## int-eq-false
[ 3 -eq 4 ]; echo $?
## int-ne
[ 3 -ne 4 ]; echo $?
## int-lt
[ 3 -lt 4 ]; echo $?
## int-lt-false
[ 4 -lt 4 ]; echo $?
## int-le
[ 4 -le 4 ]; echo $?
## int-gt
[ 5 -gt 4 ]; echo $?
## int-ge
[ 4 -ge 5 ]; echo $?
## int-negative
[ -3 -lt 0 ]; echo $?
## int-leading-zero-decimal
[ 010 -eq 10 ]; echo $?
## int-plus-sign
[ +5 -eq 5 ]; echo $?
## int-big
[ 100000 -gt 99999 ]; echo $?
## int-spaces-in-var
x=" 5"; [ "$x" -eq 5 ]
if [ $? -eq 0 ]; then echo true; else echo false; fi
## int-non-number-error
[ a -eq 1 ] 2>/dev/null; [ $? -gt 1 ] && echo err
if [ $? -eq 0 ]; then echo true; else echo false; fi
## file-e-exists
[ -e a1 ]; echo $?
## file-e-missing
[ -e nonexist ]; echo $?
## file-f-regular
[ -f a1 ]; echo $?
## file-f-dir-false
[ -f dir ]; echo $?
## file-d-dir
[ -d dir ]; echo $?
## file-d-file-false
[ -d a1 ]; echo $?
## file-d-dot
[ -d . ]; echo $?
## file-d-dotdot
[ -d .. ]; echo $?
## file-r-readable
[ -r a1 ]; echo $?
## file-w-writable
[ -w a1 ]; echo $?
## file-x-not-exec
[ -x a1 ]; echo $?
## file-x-exec
chmod +x a1; [ -x a1 ]
if [ $? -eq 0 ]; then echo true; else echo false; fi
## file-x-dir
[ -x dir ]; echo $?
## file-s-nonempty
[ -s a1 ]; echo $?
## file-s-empty
: >e; [ -s e ]
if [ $? -eq 0 ]; then echo true; else echo false; fi
## file-s-missing
[ -s nonexist ]; echo $?
## file-L-symlink
ln -s a1 l; [ -L l ]
if [ $? -eq 0 ]; then echo true; else echo false; fi
## file-L-regular
[ -L a1 ]; echo $?
## file-h-symlink
ln -s a1 l; [ -h l ]
if [ $? -eq 0 ]; then echo true; else echo false; fi
## file-L-dangling
ln -s nowhere l; [ -L l ]
if [ $? -eq 0 ]; then echo true; else echo false; fi
## file-e-dangling-false
ln -s nowhere l; [ -e l ]
if [ $? -eq 0 ]; then echo true; else echo false; fi
## file-f-symlink-follows
ln -s a1 l; [ -f l ]
if [ $? -eq 0 ]; then echo true; else echo false; fi
## file-p-fifo
mkfifo ff; [ -p ff ]
if [ $? -eq 0 ]; then echo true; else echo false; fi
## file-p-regular
[ -p a1 ]; echo $?
## file-b-regular-false
[ -b a1 ]; echo $?
## file-c-devnull
[ -c /dev/null ]; echo $?
## file-c-regular-false
[ -c a1 ]; echo $?
## file-S-regular-false
[ -S a1 ]; echo $?
## file-nt-newer
: >old; sleep 1; : >new; [ new -nt old ]
if [ $? -eq 0 ]; then echo true; else echo false; fi
## file-ef-same
ln a1 hard; [ a1 -ef hard ]
if [ $? -eq 0 ]; then echo true; else echo false; fi
## file-ef-different
[ a1 -ef a2 ]; echo $?
## file-t-notty
[ -t 0 ]; echo $?
## file-t-notty-1
[ -t 1 ] </dev/null | cat; echo $?
## file-g-no-setgid
[ -g a1 ]; echo $?
## file-u-no-setuid
[ -u a1 ]; echo $?
## file-k-no-sticky
[ -k a1 ]; echo $?
## file-empty-name
[ -f "" ]; echo $?
## file-with-space
[ -f "sp ace" ]; echo $?
## file-hidden
[ -f .hidden ]; echo $?
## file-path
[ -f dir/x ]; echo $?
## logic-not-true
[ ! -e nonexist ]; echo $?
## logic-not-false
[ ! -e a1 ]; echo $?
## logic-not-str
[ ! a ]; echo $?
## logic-not-empty-str
[ ! "" ]; echo $?
## logic-a-both
[ -e a1 -a -e a2 ]; echo $?
## logic-a-one
[ -e a1 -a -e nonexist ]; echo $?
## logic-o-one
[ -e nonexist -o -e a1 ]; echo $?
## logic-o-none
[ -e nonexist -o -e nonexist2 ]; echo $?
## logic-a-over-o
[ 1 = 1 -o 1 = 2 -a 1 = 2 ]; echo $?
## logic-parens
[ \( 1 = 1 -o 1 = 2 \) -a 1 = 2 ]; echo $?
## logic-parens-simple
[ \( a = a \) ]; echo $?
## logic-not-paren
[ ! \( a = b \) ]; echo $?
## logic-and-chain
[ a = a ] && [ b = b ]; echo $?
## logic-or-chain
[ a = b ] || [ b = b ]; echo $?
## form-test-word
test a = a
if [ $? -eq 0 ]; then echo true; else echo false; fi
## form-test-no-args
test
if [ $? -eq 0 ]; then echo true; else echo false; fi
## form-bracket-no-args
[ ]; echo $?
## form-one-arg-nonempty-op-like
[ -n ]; echo $?
## form-one-arg-bang
[ ! ]; echo $?
## form-one-arg-dash-f
[ -f ]; echo $?
## form-one-arg-paren
[ "(" ]; echo $?
## form-two-args-bang-str
[ ! x ]; echo $?
## form-two-args-bang-empty
[ ! "" ]; echo $?
## form-two-args-z
[ -z x ]; echo $?
## form-three-args-eq-op-as-str
[ -n = -n ]; echo $?
## form-three-args-ne
[ a != "" ]; echo $?
## form-three-args-bang-unary
[ ! -n a ]; echo $?
## form-three-args-bang-neg
[ ! -z a ]; echo $?
## form-three-args-paren-str
[ \( a \) ]; echo $?
## form-four-args-bang-binary
[ ! a = b ]; echo $?
## form-four-args-bang-binary-false
[ ! a = a ]; echo $?
## form-dash-as-operand
[ - = - ]; echo $?
## form-minus-e-str-compare
[ -e = -e ]; echo $?
## form-bracket-missing-close-error
eval "[ a" 2>/dev/null; [ $? -gt 1 ] && echo err
if [ $? -eq 0 ]; then echo true; else echo false; fi
## form-too-many-args-error
[ a b c d e ] 2>/dev/null; [ $? -gt 1 ] && echo err
if [ $? -eq 0 ]; then echo true; else echo false; fi
## form-expansion-unquoted-empty
u=; [ $u = "" ] 2>/dev/null; echo done
if [ $? -eq 0 ]; then echo true; else echo false; fi
## form-quoted-var-with-spaces
x="a b"; [ "$x" = "a b" ]
if [ $? -eq 0 ]; then echo true; else echo false; fi
## form-var-looks-like-op
x="-f"; [ "$x" = "-f" ]
if [ $? -eq 0 ]; then echo true; else echo false; fi
## form-var-bang
x="!"; [ "$x" = "!" ]
if [ $? -eq 0 ]; then echo true; else echo false; fi
## form-var-paren-str
x="("; [ "$x" = "(" ]
if [ $? -eq 0 ]; then echo true; else echo false; fi
## form-cmdsubst-arg
[ "$(echo ab)" = ab ]; echo $?
## form-arith-arg
[ $((2+2)) -eq 4 ]; echo $?
## form-length-arg
x=abc; [ ${#x} -eq 3 ]
if [ $? -eq 0 ]; then echo true; else echo false; fi
## form-glob-arg-expands
[ a1 = a1 ] && set -- a*; [ $# -eq 2 ]
if [ $? -eq 0 ]; then echo true; else echo false; fi
## form-test-in-if
if [ 1 -eq 1 ]; then echo y; fi
if [ $? -eq 0 ]; then echo true; else echo false; fi
## form-test-in-while
n=0; while [ $n -lt 2 ]; do n=$((n+1)); done; [ $n -eq 2 ]
if [ $? -eq 0 ]; then echo true; else echo false; fi
## form-test-in-until
n=0; until [ $n -ge 2 ]; do n=$((n+1)); done; [ $n -eq 2 ]
if [ $? -eq 0 ]; then echo true; else echo false; fi
## form-test-and-or-short
[ 1 -eq 1 ] || [ 1 -eq 2 ]; echo $?
## form-test-negated-pipeline
! [ 1 -eq 2 ]
if [ $? -eq 0 ]; then echo true; else echo false; fi
## form-zero-arg-bracket-status
[ -z "" ] && [ -n a ]; echo $?
## form-dash-n-quoted-var
x=; [ -n "$x" ]
if [ $? -eq 0 ]; then echo true; else echo false; fi
## form-dash-z-quoted-unset
unset x; [ -z "$x" ]
if [ $? -eq 0 ]; then echo true; else echo false; fi
## form-long-and-chain
[ a = a -a b = b -a c = c ]; echo $?
## form-long-or-chain
[ a = b -o b = c -o c = c ]; echo $?
## form-int-and-str
[ 5 -gt 3 -a x = x ]; echo $?
## form-test-ef-self
[ . -ef . ]; echo $?
## form-test-nt-both-missing
[ nonexist -nt nonexist2 ]; echo $?
