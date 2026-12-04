## basic
echo hello | read x; echo "[${x-unset}]" >/dev/null; printf 'hello\n' >in; read x <in; echo "$x"
## basic-heredoc
read x <<E
hello
E
echo "$x"
## two-vars
read a b <<E
one two
E
echo "$a|$b"
## last-var-gets-rest
read a b <<E
one two three four
E
echo "$a|$b"
## more-vars-than-fields
read a b c <<E
one two
E
echo "$a|$b|$c|"
## more-vars-than-fields-empty-set
read a b <<E
one
E
echo "${b-unset}"
## single-var-takes-line-whole
read a <<E
  lead and   inner  
E
echo "[$a]"
## leading-trailing-ws-stripped
read a <<E
   x   
E
echo "[$a]"
## multi-ws-between-fields
read a b <<E
x      y
E
echo "$a|$b"
## last-var-trailing-ws-stripped
read a b <<E
x y   
E
echo "[$b]"
## ifs-colon
IFS=: read a b c <<E
1:2:3
E
echo "$a|$b|$c"
## ifs-colon-empty-field
IFS=: read a b c <<E
1::3
E
echo "$a|$b|$c"
## ifs-colon-leading
IFS=: read a b <<E
:2
E
echo "[$a]|[$b]"
## ifs-colon-trailing-last
IFS=: read a b <<E
1:2:
E
echo "[$a]|[$b]"
## ifs-colon-rest
IFS=: read a b <<E
1:2:3:4
E
echo "$a|$b"
## ifs-colon-keeps-spaces
IFS=: read a b <<E
 1 : 2 
E
echo "[$a]|[$b]"
## ifs-space-colon
IFS=' :' read a b c <<E
1 : 2 3
E
echo "$a|$b|$c"
## ifs-empty-no-split
IFS= read a b <<E
  x y  
E
echo "[$a]|[${b-unset}]"
## ifs-empty-keeps-leading-ws
IFS= read a <<E
   lead
E
echo "[$a]"
## ifs-tab
IFS='	' read a b <<E
x y	z
E
echo "$a|$b"
## ifs-applies-only-to-read
IFS=: read a <<E
x
E
printf '<%s>\n' $(echo 'p q')
## ifs-unset-default
unset IFS; read a b <<E
x   y
E
echo "$a|$b"
## no-r-backslash-newline-joins
read x <<E
a\
b
E
echo "$x"
## no-r-backslash-char
read x <<E
a\qb
E
echo "$x"
## no-r-backslash-backslash
read x <<'E'
a\\b
E
printf '%s\n' "$x"
## no-r-backslash-space-keeps-field
read a b <<'E'
x\ y z
E
echo "$a|$b"
## no-r-backslash-ifs-char
IFS=: read a b <<'E'
x\:y:z
E
echo "$a|$b"
## r-keeps-backslash
read -r x <<'E'
a\qb
E
echo "$x"
## r-keeps-backslash-newline
read -r x <<'E'
a\
E
echo "$x"
## r-backslash-backslash
read -r x <<'E'
a\\b
E
printf '%s\n' "$x"
## r-with-vars
read -r a b <<'E'
x\y z
E
echo "$a|$b"
## empty-line
read x <<E

E
echo "[$x]"
## empty-line-status
read x <<E

E
echo $?
## eof-status-1
read x </dev/null; echo $?
## eof-var-set-empty
x=old; read x </dev/null; echo "[$x]"
## eof-no-newline-status
printf 'abc' >in; read x <in; echo "$? $x"
## eof-no-newline-multi
printf 'abc' >in; read x <in; echo "[$x]"
## status-zero
read x <<E
a
E
echo $?
## reads-only-one-line
printf 'l1\nl2\n' >in; { read a; read b; } <in; echo "$a $b"
## while-read-loop
printf 'a\nb\nc\n' >in; while read x; do printf '<%s>' "$x"; done <in; echo
## while-read-last-line-without-newline
printf 'a\nb' >in; while read x; do printf '<%s>' "$x"; done <in; echo
## while-read-last-line-nl-handling
printf 'a\nb' >in; while read x || [ -n "$x" ]; do printf '<%s>' "$x"; x=; done <in; echo
## while-read-two-fields
printf 'a 1\nb 2\n' >in; while read k v; do echo "$k=$v"; done <in
## while-read-empty-lines
printf 'a\n\nb\n' >in; while read x; do printf '<%s>' "$x"; done <in; echo
## while-read-preserves-var-after-loop
printf 'a\nb\n' >in; while read x; do :; done <in; echo "[$x]"
## while-read-in-pipeline
printf 'a b\nc d\n' | while read p q; do echo "$q$p"; done
## read-from-fd
printf 'viafd\n' >in; exec 3<in; read x <&3; echo "$x"; exec 3<&-
## read-from-fd-sequence
printf 'one\ntwo\n' >in; exec 3<in; read a <&3; read b <&3; echo "$a$b"; exec 3<&-
## read-no-cmdsubst-splitting
read x <<E
$(echo a b)
E
echo "$x"
## read-var-name-underscore
read _v1 <<E
ok
E
echo $_v1
## read-tab-separated
printf 'a\tb\tc\n' >in; read x y z <in; echo "$x|$y|$z"
## read-leading-tab-stripped
printf '\t\tx\n' >in; read x <in; echo "[$x]"
## read-cr-kept
printf 'a\r\n' >in; read x <in; printf '%s' "$x" | od -An -c | tr -s ' '
## read-long-line
printf '%s\n' 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa' >in; read x <in; echo ${#x}
## read-glob-chars-literal
read x <<'E'
a*b
E
echo "$x"
## read-dollar-literal
read x <<'E'
$HOME
E
echo "$x"
## read-quotes-literal
read x <<'E'
"q" 'r'
E
echo "$x"
## read-field-count-fixed
read a b <<E
1 2 3 4 5
E
echo "$b"
## read-reset-between
read a b <<E
1 2
E
read a b <<E
3
E
echo "[$a][$b]"
## read-status-in-if
if read x <<E
v
E
then echo got; fi
## read-eof-in-if
if read x </dev/null; then echo got; else echo eof; fi
## read-backslash-newline-r-split
read -r a b <<'E'
x\
E
echo "[$a][$b]"
## read-split-then-glob-safe
read a b <<'E'
* ?
E
echo "$a|$b"
## read-ifs-comma-keeps-nonws-trailing
IFS=, read a b c <<E
1,2,
E
echo "[$a][$b][$c]"
## read-ifs-comma-two
IFS=, read a b <<E
1,2,
E
echo "[$a][$b]"
## read-input-from-command-redirect-file
printf 'x y\n' >in; read a b <in; echo "$b$a"
## read-prompt-not-posix-skip
printf 'p\n' >in; read x <in; echo $x
## read-subshell-loses
read x <<E
1
E
(read x <<E2
2
E2
); echo $x
## read-in-function
f() { read v; echo "got $v"; }; f <<E
arg
E
