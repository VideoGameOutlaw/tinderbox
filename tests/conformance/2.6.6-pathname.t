## star-all-sorted
printf '<%s>\n' *
## star-prefix
printf '<%s>\n' a*
## star-suffix
printf '<%s>\n' *.txt
## star-middle
printf '<%s>\n' b*0
## question
printf '<%s>\n' a?
## question-two
printf '<%s>\n' b??
## bracket-range
printf '<%s>\n' [a-b]1
## bracket-set
printf '<%s>\n' [ab]2
## bracket-negate-bang
printf '<%s>\n' [!a]1
## bracket-class-alpha
printf '<%s>\n' [[:alpha:]]1
## bracket-class-digit-none
printf '<%s>\n' [[:digit:]]
## bracket-negated-class
printf '<%s>\n' [![:digit:]]1
## dotfiles-not-matched-by-star
printf '<%s>\n' .*
## dotfile-star-no-dot-match
printf '<%s>\n' * | tr '\n' ' '; echo
## explicit-dot-matches
printf '<%s>\n' .h*
## dir-slash
printf '<%s>\n' */
## dir-contents
printf '<%s>\n' dir/*
## dir-ext
printf '<%s>\n' dir/*.txt
## dir-question
printf '<%s>\n' dir/?
## slash-not-matched-by-star
printf '<%s>\n' d*x
## star-slash-star
printf '<%s>\n' */*
## no-match-literal
printf '<%s>\n' zz*
## no-match-literal-question
printf '<%s>\n' zz?
## no-match-bracket-literal
printf '<%s>\n' [z]q
## quoted-star-literal
printf '<%s>\n' "a*"
## quoted-part-star
printf '<%s>\n' "a"*
## quoted-part-star-suffix
printf '<%s>\n' a"*"
## backslash-star-literal
printf '<%s>\n' a\*
## backslash-question
printf '<%s>\n' a\?
## space-in-name
printf '<%s>\n' sp*
## space-in-name-pattern
printf '<%s>\n' *' ace'
## space-in-name-question
printf '<%s>\n' sp?ce
## no-split-glob-results
for f in sp*; do printf '<%s>\n' "$f"; done
## set-f-disables
set -f; printf '<%s>\n' *
## set-f-restore
set -f; set +f; printf '<%s>\n' a*
## glob-from-variable
p='a*'; printf '<%s>\n' $p
## glob-from-variable-quoted
p='a*'; printf '<%s>\n' "$p"
## glob-in-for
for f in a*; do printf '<%s>' "$f"; done; echo
## glob-in-case-not-pathname
case a1 in a*) echo m;; esac
## glob-count
set -- *; echo $#
## glob-count-dotfiles
set -- .* *; echo $# | tr -d ' ' >/dev/null; [ $# -ge 10 ] && echo many
## glob-rbracket-first
printf '<%s>\n' []a]1 
## glob-negate-caret-not-posix-skip
printf '<%s>\n' [a-a]1
## glob-star-matches-empty
printf '<%s>\n' a1*
## glob-multiple-patterns-sorted
printf '<%s>\n' b* a*
## glob-pattern-with-slash-bracket
printf '<%s>\n' dir/[xy]*
## glob-nonexistent-dir
printf '<%s>\n' nodir/*
## glob-dot-component
printf '<%s>\n' ./a*
## glob-dotdot-component
printf '<%s>\n' dir/../a*
## glob-trailing-slash-file-no-match
printf '<%s>\n' a1/
## glob-slash-dir-literal
printf '<%s>\n' dir/
## glob-in-assignment-not-expanded
x=*; printf '<%s>\n' "$x"
## glob-in-redirect-ambiguous-single
echo hi > c.tx? 2>/dev/null; ls c.tx*
## glob-expanded-after-split
x='a1 b1'; printf '<%s>\n' $x
## glob-expanded-after-tilde
HOME=dir; printf '<%s>\n' ~/*
## glob-star-star-is-star
printf '<%s>\n' a**
## glob-question-not-dot-leading
printf '<%s>\n' ?hidden
## glob-explicit-dot-question
printf '<%s>\n' .?idden
## glob-bracket-range-digits
printf '<%s>\n' b[0-9]
## glob-bracket-range-digits-star
printf '<%s>\n' b[0-9]*
## glob-collation-b1-before-b10
set -- b*; echo "$1 $2"
## glob-in-quoted-heredoc-none
cat <<'E'
*
E
## glob-unquoted-heredoc-none
cat <<E
*
E
## glob-in-test-arg-expands
set -- a*; [ $# -eq 2 ] && echo two
## glob-case-insensitive-no
printf '<%s>\n' A*
## glob-escape-in-bracket
printf '<%s>\n' [\*]
## glob-char-after-star-needs-match
printf '<%s>\n' *1
## glob-prefix-slash-glob-only-dirs
printf '<%s>\n' */x
