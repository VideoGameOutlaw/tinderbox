## backslash-space
printf '<%s>\n' a\ b c
## backslash-newline-continuation
printf '<%s>\n' a\
b
## single-quotes-literal
printf '<%s>\n' 'a$b`c\d"e'
## single-quote-newline
printf '<%s>\n' 'a
b'
## double-quote-dollar
x=1; printf '<%s>\n' "v=$x"
## double-quote-backslash-dollar
x=1; printf '<%s>\n' "\$x"
## double-quote-backslash-backtick
printf '<%s>\n' "\`x"
## double-quote-backslash-dquote
printf '<%s>\n' "a\"b"
## double-quote-backslash-backslash
printf '<%s>\n' "a\\b"
## double-quote-backslash-other
printf '<%s>\n' "a\qb"
## double-quote-backslash-newline
printf '<%s>\n' "a\
b"
## double-quote-single-quote-literal
printf '<%s>\n' "it's"
## single-in-double-no-quoting
x=v; printf '<%s>\n' "'$x'"
## adjacent-quotes-join
printf '<%s>\n' 'a'"b"c
## empty-single-arg
printf '<%s>\n' ''
## empty-double-arg
printf '<%s>\n' ""
## empty-adjacent-joined
printf '<%s>\n' ''""''
## empty-arg-count
set -- '' "" ''; echo $#
## quoted-space-no-split
x="a b"; printf '<%s>\n' "$x"
## unquoted-space-splits
x="a b"; printf '<%s>\n' $x
## quoted-glob-literal
printf '<%s>\n' "a*" 'b?' c\*
## quoted-glob-no-expand
printf '<%s>\n' "*"
## unquoted-glob-expands
printf '<%s>\n' a*
## dollar-at-end-literal
printf '<%s>\n' "a$"
## dollar-before-space-literal
printf '<%s>\n' "a $ b"
## dollar-lone-unquoted
printf '<%s>\n' $
## backslash-in-single
printf '<%s>\n' 'a\nb'
## backslash-quote-char
printf '<%s>\n' \' \" \\
## quoted-operator-chars
printf '<%s>\n' ';' '&' '|' '<' '>' '(' ')'
## escaped-operator-chars
printf '<%s>\n' \; \& \| \< \> \( \)
## quoted-hash
printf '<%s>\n' '#a' "#b" \#c
## mid-word-hash-not-comment
printf '<%s>\n' a#b
## quoted-tilde
printf '<%s>\n' '~' "~" \~
## quoted-equals-not-assignment
x=1; "x=2" 2>/dev/null; echo $x
## quoted-command-name
"printf" '<%s>\n' q
## backslash-newline-in-word-mid
printf '<%s>\n' ab\
cd
## quoted-newline-in-dq-cmdsub
printf '<%s>\n' "$(printf 'a\nb')"
## double-quote-in-cmdsub-in-dq
printf '<%s>\n' "$(printf '%s' "x y")"
## quote-in-backquote
printf '<%s>\n' "`printf '%s' 'a b'`"
## backslash-at-end-of-dq
printf '<%s>\n' "a\\"
## percent-and-star-dq
printf '<%s>\n' "%s * ?"
## quoted-brace-literal
printf '<%s>\n' '{a,b}' "{a,b}"
## dollar-single-quote-not-special
x=1; printf '<%s>\n' "$x" '$x'
## backslash-special-in-unquoted
printf '<%s>\n' a\$b a\`b
## quoted-assignment-value
x='a  b'; printf '<%s>\n' "$x"
## newline-in-dquote-preserved
x="a
b"; printf '<%s>\n' "$x"
## quoted-keyword-not-reserved
"if" 2>/dev/null; echo $?
## escaped-keyword-not-reserved
\if 2>/dev/null; echo $?
## dollar-quote-brace
x=1; printf '<%s>\n' "${x}y" "$x"y
## backslash-in-heredoc-like-dq
printf '<%s>\n' "a\ b"
