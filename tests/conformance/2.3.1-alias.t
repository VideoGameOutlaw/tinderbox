## alias-basic
alias e='echo hi'
e
## alias-not-same-line-define
alias e='echo hi'; e 2>/dev/null; echo $?
## alias-args-appended
alias p='printf "<%s>\\n"'
p a b
## alias-trailing-blank-next-word
alias nx='echo '
alias y='Y'
nx y
## alias-no-trailing-blank-no-next
alias nx='echo'
alias y='Y'
nx y
## alias-recursion-stops
alias echo='echo X'
echo a
## alias-unalias
alias e='echo hi'
unalias e
e 2>/dev/null; echo $?
## alias-not-in-arg-position
alias y='Y'
echo y
## alias-in-function-body-defined-before
alias e='echo hi'
f() { e; }
f
## alias-define-after-function-body
f() { e; }
alias e='echo hi'
f 2>/dev/null; echo $?
## alias-redefine
alias e='echo 1'
alias e='echo 2'
e
## alias-unalias-a
alias a1='echo a'
alias b1='echo b'
unalias -a
a1 2>/dev/null; echo $?
## alias-with-semicolon
alias two='echo a; echo b'
two
## alias-in-eval
alias e='echo hi'
eval e
## alias-print-status
alias zz='echo q'
alias zz >/dev/null; echo $?
## alias-nonexistent-status
alias nonexist_q 2>/dev/null; echo $?
## unalias-nonexistent-status
unalias nonexist_q 2>/dev/null; echo $?
## alias-reserved-word
alias i='if'
i true; then echo y; fi
## alias-quoted-not-expanded
alias e='echo hi'
\e 2>/dev/null; echo $?
## alias-quoted-name-not-expanded
alias e='echo hi'
'e' 2>/dev/null; echo $?
## alias-after-assignment
alias e='echo hi'
x=1 e
## alias-in-subshell
alias e='echo hi'
(e)
## alias-with-redirect
alias e='echo hi >out'
e
cat out
## alias-after-semicolon
alias e='echo hi'
true; e
## alias-after-pipe
alias e='cat'
echo z | e
## alias-after-and
alias e='echo hi'
true && e
## alias-whole-compound-line
alias e='echo hi'
if true; then e; fi
