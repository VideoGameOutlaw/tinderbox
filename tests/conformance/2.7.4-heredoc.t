## basic
cat <<E
hello
E
## multiple-lines
cat <<E
a
b
E
## expands-var
x=v; cat <<E
x=$x
E
## expands-cmdsubst
cat <<E
$(echo c)
E
## expands-backquote
cat <<E
`echo c`
E
## expands-arith
cat <<E
$((2+3))
E
## quoted-delim-no-expand
x=v; cat <<'E'
x=$x $(echo c) `echo b`
E
## dquoted-delim-no-expand
x=v; cat <<"E"
x=$x
E
## backslash-delim-no-expand
x=v; cat <<\E
x=$x
E
## partial-quoted-delim-no-expand
x=v; cat <<E"F"
x=$x
EF
## backslash-dollar-in-unquoted
cat <<E
\$x
E
## backslash-backslash-in-unquoted
cat <<E
a\\b
E
## backslash-other-literal
cat <<E
a\qb
E
## backslash-newline-in-unquoted
cat <<E
a\
b
E
## backslash-newline-in-quoted-literal
cat <<'E'
a\
b
E
## dquote-literal-in-body
cat <<E
"quoted" 'single'
E
## backslash-backtick
cat <<E
\`not run\`
E
## dash-strips-tabs
cat <<-E
	a
		b
	E
## dash-strips-only-tabs-not-spaces
cat <<-E
  a
E
## dash-delimiter-with-tabs
cat <<-E
x
		E
## dash-with-expansion
x=1; cat <<-E
	v=$x
	E
## no-dash-keeps-tabs
cat <<E
	a
E
## delim-must-be-exact
cat <<E
E 
x
E
## delim-line-with-trailing-text-not-end
cat <<E
EOF
E
## empty-body
cat <<E
E
## blank-lines-preserved
cat <<E

a

E
## two-heredocs
cat <<A; cat <<B
first
A
second
B
## two-heredocs-one-cmd
cat <<A - <<B
a-body
A
b-body
B
## heredoc-then-more-commands
cat <<E
body
E
echo after
## heredoc-in-pipeline
cat <<E | tr a-z A-Z
lower
E
## heredoc-with-pipe-after
cat <<E | cat
x
E
## heredoc-in-if
if true; then cat <<E
inside
E
fi
## heredoc-in-function
f() { cat <<E
fn $1
E
}
f arg
## heredoc-in-function-expands-at-call
x=1; f() { cat <<E
x=$x
E
}
x=2; f
## heredoc-in-subshell
(cat <<E
sub
E
)
## heredoc-in-cmdsubst
x=$(cat <<E
cs
E
); echo "$x"
## heredoc-in-loop
for i in 1 2; do cat <<E
i=$i
E
done
## heredoc-in-while-cond-reread
n=0; while [ $n -lt 2 ]; do n=$((n+1)); cat <<E
n=$n
E
done
## heredoc-on-fd3
cat 3<<E <&3
fd3
E
## heredoc-feeds-read
read a b <<E
one two
E
echo "$b"
## heredoc-feeds-while-read
while read l; do echo "[$l]"; done <<E
x
y
E
## heredoc-feeds-sh
sh <<E
echo from sh
E
## heredoc-var-with-spaces-no-split
x='a   b'; cat <<E
$x
E
## heredoc-var-unset
unset u; cat <<E
[$u]
E
## heredoc-braces
x=v; cat <<E
${x}y ${u:-def}
E
## heredoc-no-glob
cat <<E
*
E
## heredoc-no-tilde
HOME=/h; cat <<E
~
E
## heredoc-dollar-alone
cat <<E
$ and $
E
## heredoc-dollar-before-quote
cat <<E
$'x'
E
## heredoc-ends-at-eof-unterminated
cat <<E 2>/dev/null
body
## heredoc-quoted-delim-with-space
cat <<'A B'
text
A B
## heredoc-delim-numeric
cat <<1
n
1
## heredoc-delim-with-underscore
cat <<END_OF_TEXT
t
END_OF_TEXT
## heredoc-to-file
cat >out <<E
filed
E
cat out
## heredoc-redirect-order
cat <<E >out
filed
E
cat out
## heredoc-with-redirect-stderr
cat <<E 2>/dev/null
x
E
## heredoc-exec-form
exec 3<<E
via exec
E
cat <&3
## heredoc-nested-quote-in-body-cmdsubst
cat <<E
$(echo "a b")
E
## heredoc-cmdsubst-multiline
cat <<E
$(echo a
echo b)
E
## heredoc-cmdsubst-with-heredoc-inside
cat <<E
$(cat <<F
inner
F
)
E
## heredoc-literal-dollar-paren-quoted
cat <<'E'
$(echo no)
E
## heredoc-backslash-dollar-quoted-keeps
cat <<'E'
\$x \\ \`
E
## heredoc-tab-leading-in-dash-cmdsubst
cat <<-E
	$(echo t)
	E
## heredoc-at-end-of-compound-list
{ cat <<E
x
E
}
## heredoc-and-list
true && cat <<E
yes
E
## heredoc-bang
! cat <<E >/dev/null
x
E
echo $?
## heredoc-case-body
case x in x) cat <<E
c
E
;; esac
## heredoc-star-param
set -- a b; cat <<E
$*
$@
$#
E
## heredoc-ifs-star-join
set -- a b; IFS=:; cat <<E
$*
E
