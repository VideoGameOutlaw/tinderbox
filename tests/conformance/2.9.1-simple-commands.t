## assign-only-status-zero
x=1; echo $?
## assign-prefix-env
x=1 sh -c 'echo $x'
## assign-prefix-not-persist
x=1 true; echo ${x-unset}
## assign-prefix-multiple
a=1 b=2 sh -c 'echo $a $b'
## assign-prefix-expansion-uses-old
x=old; x=new sh -c 'echo $x'; echo $x
## assign-multiple-only-order
a=1 b=$a; echo $a $b
## assign-multiple-only-uses-new
a=1; a=2 b=$a; echo $b
## redirect-only-creates
>out; [ -f out ] && echo y
## expansion-empty-command-skipped
$(true) echo hi 2>/dev/null; echo done
## command-not-found-127
nonexistent_cmd_zz 2>/dev/null; echo $?
## command-not-executable-126
: >plain; ./plain 2>/dev/null; echo $?
## command-dir-126
./dir 2>/dev/null; echo $?
## command-with-slash-not-found
./nonexist 2>/dev/null; echo $?
## command-not-found-stderr
nonexistent_cmd_zz; echo after
## command-not-found-in-pipeline
nonexistent_cmd_zz 2>/dev/null | cat; echo $?
## command-name-from-var
c=echo; $c hi
## command-name-from-var-with-args
c='printf <%s>\n'; $c a
## command-name-quoted-var-single
c='echo hi'; "$c" 2>/dev/null; echo $?
## function-before-builtin
echo() { printf 'fn:%s\n' "$*"; }; echo hi
## function-before-external
cat() { printf 'fncat\n'; }; cat a1
## regular-builtin-overridden-by-function
printf() { command printf 'overridden\n'; }; printf x
## path-search-finds-external
ls a1
## path-search-uses-path
PATH=/nonexistent; ls 2>/dev/null; echo $?
## path-assign-prefix-affects-lookup
PATH=/usr/bin:/bin; x=$(PATH=/nonexistent ls 2>/dev/null; echo $?); echo $x
## path-with-slash-bypasses
PATH=/nonexistent; /bin/echo direct
## path-relative-executable
printf '#!/bin/sh\necho ran\n' >s.sh; chmod +x s.sh; ./s.sh
## exit-status-simple
true; echo $?; false; echo $?
## exit-status-last-command
false; true; echo $?
## exit-status-from-sh-c
sh -c 'exit 9'; echo $?
## exit-status-255
sh -c 'exit 255'; echo $?
## exit-status-mod-256
sh -c 'exit 256'; echo $?
## signal-status-gt-128
exec 2>/dev/null
sh -c 'kill -s KILL $$'; [ $? -gt 128 ] && echo sig
## env-prefix-exports-to-function
f() { sh -c 'echo ${v-unset}'; }; v=1 f
## env-prefix-with-special-builtin-persists
v=1 :; echo ${v-unset}
## env-prefix-with-eval-persists
v=1 eval ':'; echo ${v-unset}
## env-prefix-with-regular-builtin-not-persist
v=1 command true; echo ${v-unset}
## here-null-command
: <<E
ignored
E
echo $?
## colon-with-args-expands
: $(echo side >out); cat out
## colon-status
false; :; echo $?
## multiple-spaces-args
printf '<%s>\n' a    b
## args-from-glob-and-var
x='*'; set -- $x; echo $# | tr -d ' ' > /dev/null; [ $# -gt 3 ] && echo glob
## command-substitution-sets-status
echo $(false); echo $?
## builtin-status-propagates
test 1 -eq 2; echo $?
## command-builtin-vs-function
f() { echo fn; }; command f 2>/dev/null; echo $?
## exec-replaces
(exec echo replaced; echo notreached)
## exec-redirect-only
(exec >out; echo x); cat out
## exec-not-found-status
(exec nonexistent_cmd_zz) 2>/dev/null; echo $?
## quoted-assignment-like-is-command
"a=b" 2>/dev/null; echo $?
## equals-in-arg-ok
printf '<%s>\n' a=b =c
## assignment-after-redirect
>out x=1; echo ${x-unset}
## assign-in-command-substitution-subshell
x=0; y=$(x=1; echo $x); echo $x $y
## assign-then-use-same-line-not-visible
x=1; x=2 echo $x
## assign-with-glob-no-expand
x=a*; printf '<%s>\n' "$x"
## assign-semicolon-then-use
x=1; echo $x
## assign-env-name-must-be-name
a-b=1 2>/dev/null; echo $?
## assign-backslash-escapes
x=a\ b; printf '<%s>\n' "$x"
## assign-single-quote
x='$HOME'; echo "$x"
## assign-empty-then-set-test
x=; [ "${x+set}" = set ] && echo set
## long-pipeline-simple-cmds
echo 1 | cat | cat | cat
## assign-only-expands-once
n=1; x=$((n+=1)); y=$(echo z); printf "%s %s %s\n" "$n" "$x" "$y"
