## comment-ignored
echo a # comment
echo b
## comment-whole-line
# nothing
printf '<%s>\n' x
## comment-no-continuation
# comment \
echo visible
## hash-in-word
echo a#b
## semicolon-separates
echo a; echo b
## newline-separates
echo a
echo b
## and-if
true && echo yes
## or-if
false || echo yes
## amp-background
true & wait; echo done
## pipe-token
echo abc | tr a-c A-C
## dsemi-case
case x in x) echo m;; esac
## redirect-no-space
echo hi>out; cat out
## redirect-fd-digit-adjacent
echo hi 2>&1
## digit-not-fd-with-space
echo 2 >out; cat out
## word-digit-then-redirect
echo a2>out; cat out
## less-less-heredoc-token
cat <<E
x
E
## operator-end-word
echo a&&echo b
## operator-no-space-semi
echo a;echo b;echo c
## assignment-before-cmd-env
x=1 sh -c 'echo ${x-unset}'
## assignment-not-after-cmd
echo x=1
## assignment-name-must-be-valid
1x=2 2>/dev/null; echo $?
## assignment-empty-value
x=; printf '<%s>\n' "$x"
## assignment-multiple
a=1 b=2 c=3; echo $a$b$c
## assignment-expansion-in-rhs
a=1; b=$a$a; echo $b
## assignment-no-split
a="x y"; b=$a; printf '<%s>\n' "$b"
## assignment-tilde
HOME=/h; a=~; echo $a
## assignment-tilde-colon
HOME=/h; a=~:~/x:y; echo $a
## reserved-word-not-first
echo if then fi
## reserved-word-after-redirect
>out echo ok; cat out
## brace-group-reserved
{ echo a; }
## bang-negation
! false; echo $?
## bang-negation-true
! true; echo $?
## line-continuation-in-operator
echo a &\
& echo b
## here-token-position
cat <<E; echo after
body
E
## blank-lines
echo a


echo b
## tabs-as-blanks
	echo	a	b
## semicolon-after-list
echo a;
echo b
## empty-script-ok
:
## comment-after-semicolon
echo a; # c
echo b
## comment-in-compound
if true; then # c
  echo y # d
fi
## backquote-token
echo `echo a`
## paren-subshell-token
(echo a)
## paren-newline
(
echo a
)
## eof-no-newline
printf 'x\n'
## case-newline-before-in
case a
in a) echo y;;
esac
## for-newline-before-do
for i in 1 2
do echo $i
done
## list-ends-with-amp-newline
true &
echo b; wait
