## s-basic
printf '%s\n' hi
## s-multiple-args-reuse-format
printf '%s\n' a b c
## s-no-args-empty
printf '[%s]\n'
## s-missing-arg-empty
printf '[%s][%s]\n' a
## d-missing-arg-zero
printf '[%d]\n'
## s-no-newline
printf '%s' a; printf '%s' b; echo
## format-only-text
printf 'hello\n'
## format-no-newline
printf 'x'; echo
## d-basic
printf '%d\n' 42
## d-negative
printf '%d\n' -7
## d-plus-sign
printf '%d\n' +5
## d-hex-arg
printf '%d\n' 0x1f
## d-octal-arg
printf '%d\n' 017
## d-char-arg
printf '%d\n' "'A"
## d-char-arg-single-quote
printf '%d\n' "'a"
## i-basic
printf '%i\n' 8
## u-basic
printf '%u\n' 5
## o-basic
printf '%o\n' 8
## x-lower
printf '%x\n' 255
## x-upper
printf '%X\n' 255
## o-zero
printf '%o\n' 0
## x-zero
printf '%x\n' 0
## c-basic
printf '%c\n' hello
## c-single
printf '%c\n' x
## percent-literal
printf '%%\n'
## percent-with-arg
printf '100%%\n'
## width-d
printf '[%5d]\n' 42
## width-d-left
printf '[%-5d]\n' 42
## width-d-zero
printf '[%05d]\n' 42
## width-s
printf '[%5s]\n' ab
## width-s-left
printf '[%-5s]\n' ab
## width-s-shorter-no-truncate
printf '[%2s]\n' abcd
## precision-s
printf '[%.2s]\n' abcd
## precision-s-width
printf '[%6.2s]\n' abcd
## precision-s-zero
printf '[%.0s]\n' abcd
## precision-d
printf '[%.3d]\n' 5
## plus-flag-d
printf '[%+d]\n' 5
## space-flag-d
printf '[% d]\n' 5
## hash-flag-x
printf '[%#x]\n' 255
## hash-flag-o
printf '[%#o]\n' 8
## star-width
printf '[%*d]\n' 5 42
## star-width-s
printf '[%*s]\n' 4 ab
## star-precision
printf '[%.*s]\n' 2 abcd
## star-negative-width
printf '[%*d]\n' -4 7
## esc-newline
printf 'a\nb\n'
## esc-tab
printf 'a\tb\n'
## esc-backslash
printf 'a\\b\n'
## esc-octal-one
printf '\101\n'
## esc-octal-two
printf '\60\n'
## esc-octal-three
printf 'a\101b\n'
## esc-octal-zero-prefix-format
printf '\0101\n'
## esc-bell
printf '\a' | od -An -c | tr -s ' '
## esc-backspace
printf '\b' | od -An -c | tr -s ' '
## esc-formfeed
printf '\f' | od -An -c | tr -s ' '
## esc-cr
printf '\r' | od -An -c | tr -s ' '
## esc-vt
printf '\v' | od -An -c | tr -s ' '
## esc-in-s-arg-not-processed
printf '%s\n' 'a\tb'
## esc-b-arg-processed
printf '%b\n' 'a\tb'
## esc-b-newline
printf '%b' 'a\nb\n'
## esc-b-backslash-c-stops
printf '%b' 'ab\cde\n'; echo
## esc-b-octal-0-prefix
printf '%b\n' '\0101'
## esc-b-backslash
printf '%b\n' 'a\\b'
## esc-quoted-format-dq
printf "a\tb\n"
## esc-in-format-var
f='%s\n'; printf "$f" x
## format-reused-d
printf '%d,' 1 2 3; echo
## format-reused-two-specs
printf '%s=%s\n' a 1 b 2
## format-reused-partial-second-round
printf '%s=%s\n' a 1 b
## format-s-with-empty-arg
printf '[%s]\n' ''
## format-s-with-space-arg
printf '[%s]\n' 'a b'
## arg-glob-literal
printf '%s\n' '*'
## status-ok
printf '%s\n' x >/dev/null; echo $?
## status-bad-number
printf '%d\n' abc >/dev/null 2>&1; [ $? -ne 0 ] && echo failed
## bad-number-stderr
printf '%d\n' abc >/dev/null; echo done
## bad-number-partial-na
printf '%d\n' 5x >/dev/null 2>&1; [ $? -ne 0 ] && echo failed
## bad-number-prints-zero-or-partial-skip
printf '%d\n' 12 >/dev/null; echo ok
## d-large
printf '%d\n' 2147483648
## d-large-neg
printf '%d\n' -2147483649
## d-64bit
printf '%d\n' 9223372036854775807
## u-neg-wraps
printf '%u\n' -1
## x-neg-wraps
printf '%x\n' -1
## o-neg-wraps
printf '%o\n' -1
## f-basic
printf '%f\n' 1.5
## f-precision
printf '%.2f\n' 3.14159
## f-width
printf '[%8.3f]\n' 3.14159
## f-integer-arg
printf '%.1f\n' 2
## e-basic
printf '%e\n' 1
## g-basic
printf '%g\n' 0.5
## g-big
printf '%g\n' 1000000
## s-arg-with-percent
printf '%s\n' '100%'
## s-arg-with-backslash
printf '%s\n' 'a\b'
## literal-percent-in-arg-not-format
printf '%s\n' '%d'
## format-dash-arg-na
printf -- '%s\n' x
## format-starts-with-dash-after-dashdash
printf -- '-%s\n' x
## format-empty
printf ''; echo $?
## format-empty-with-args
printf '' a b; echo $?
## format-no-conversion-with-args
printf 'x\n' a b
## format-two-percent-s-three-args
printf '%s-%s\n' 1 2 3
## format-two-percent-s-three-args-trailing
printf '%s%s|' 1 2 3; echo
## d-spaces-in-arg-na
printf '%d\n' ' 5' 2>/dev/null; echo done
## width-c
printf '[%3c]\n' x
## width-minus-c
printf '[%-3c]\n' x
## nested-cmdsubst-output
printf '%s\n' "$(printf '%s-%s' a b)"
## cmdsubst-trailing-newline-in-printf
x=$(printf 'a\n\n'); printf '[%s]\n' "$x"
## printf-in-pipeline
printf '3\n1\n2\n' | sort | tr '\n' ' '; echo
## printf-to-stderr
printf 'e\n' >&2 2>/dev/null; echo ok
## printf-redirect
printf 'x\n' >out; cat out
## printf-var-assign-via-cmdsubst
v=$(printf '%05d' 42); echo $v
## printf-percent-s-multiline
printf '%s\n' 'a
b'
## printf-b-multiple
printf '%b|' 'a\n' 'b\t' ; echo
## printf-hash-flag-d-ignored-na
printf '%d\n' 0
## printf-octal-width-zero
printf '%03o\n' 8
## printf-x-width
printf '[%4x]\n' 255
## printf-x-left
printf '[%-4x]|\n' 255
