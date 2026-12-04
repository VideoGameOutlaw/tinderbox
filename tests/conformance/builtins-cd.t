## cd-relative
cd dir; [ -f x ] && echo in
## cd-dotdot
cd dir; cd ..; [ -f a1 ] && echo back
## cd-dot
cd .; [ -f a1 ] && echo same
## cd-pwd-after
cd dir; pwd | sed 's|.*/||'
## cd-pwd-dash-P
cd dir; pwd -P | sed 's|.*/||'
## cd-pwd-dash-L
cd dir; pwd -L | sed 's|.*/||'
## cd-home-no-arg
cd dir; HOME=$OLDPWD; cd; [ -f a1 ] && echo home
## cd-home-no-arg-resets
mkdir h; HOME=$PWD/h; cd; pwd | sed 's|.*/||'
## cd-nonexistent-status
cd nodir 2>/dev/null; [ $? -ne 0 ] && echo failed
## cd-file-fails
cd a1 2>/dev/null; [ $? -ne 0 ] && echo failed
## cd-nonexistent-stays
cd nodir 2>/dev/null; [ -f a1 ] && echo stayed
## cd-dash-oldpwd
cd dir; cd - >/dev/null; [ -f a1 ] && echo back
## cd-dash-prints-dir
cd dir; cd - | sed 's|.*/||' | tr -d '\n' | wc -c | tr -d ' '
## cd-oldpwd-set
cd dir; echo "$OLDPWD" | sed 's|.*/||' | wc -c | tr -d ' '
## cd-oldpwd-after-two
mkdir t1 t2; cd t1; cd ../t2; cd - >/dev/null; pwd | sed 's|.*/||'
## cd-pwd-var-updated
cd dir; echo "$PWD" | sed 's|.*/||'
## cd-pwd-var-matches-pwd
cd dir; [ "$PWD" = "$(pwd)" ] && echo same
## cd-cdpath-found
mkdir -p base/target; CDPATH=base cd target >/dev/null; pwd | sed 's|.*/||'
## cd-cdpath-prints-dir
mkdir -p base/target; CDPATH=base; cd target | sed 's|.*/||'
## cd-cdpath-dot-slash-skips
mkdir -p base/target; CDPATH=base; cd ./nothing 2>/dev/null; [ $? -ne 0 ] && echo failed
## cd-cdpath-empty-component-is-cwd
mkdir sub; CDPATH=:; cd sub; pwd | sed 's|.*/||'
## cd-cdpath-no-print-for-dot
CDPATH=.; cd dir | wc -c | tr -d ' '
## cd-cdpath-second-entry
mkdir -p base/tt; CDPATH=nodir:base; cd tt >/dev/null; pwd | sed 's|.*/||'
## cd-symlink-logical-pwd
ln -s dir lnk; cd lnk; pwd | sed 's|.*/||'
## cd-symlink-physical-pwd
ln -s dir lnk; cd lnk; pwd -P | sed 's|.*/||'
## cd-dash-P-symlink
ln -s dir lnk; cd -P lnk; pwd | sed 's|.*/||'
## cd-dash-L-symlink
ln -s dir lnk; cd -L lnk; pwd | sed 's|.*/||'
## cd-symlink-dotdot-logical
ln -s dir lnk; cd lnk; cd ..; [ -f a1 ] && echo logical
## cd-symlink-dotdot-physical
mkdir -p p/q; ln -s q p/lnk; cd -P p/lnk; cd ..; pwd | sed 's|.*/||'
## cd-double-slash-ok
cd dir//; [ -f x ] && echo in
## cd-trailing-slash
cd dir/; [ -f x ] && echo in
## cd-multiple-dotdot
mkdir -p a/b/c; cd a/b/c; cd ../..; pwd | sed 's|.*/||'
## cd-dotdot-embedded
cd dir/../dir; [ -f x ] && echo in
## cd-quoted-space-dir
mkdir 'a b'; cd 'a b'; pwd | sed 's|.*/||'
## cd-dir-with-dash-na
mkdir ./-d; cd ./-d; pwd | sed 's|.*/||'
## cd-dashdash
mkdir ./-d; cd -- ./-d; pwd | sed 's|.*/||'
## cd-in-subshell
(cd dir); [ -f a1 ] && echo stayed
## cd-in-cmdsubst
x=$(cd dir; pwd | sed 's|.*/||'); echo $x; [ -f a1 ] && echo stayed
## cd-in-function-persists
f() { cd dir; }; f; [ -f x ] && echo moved
## cd-and-pipe-subshell
cd dir | cat; [ -f a1 ] && echo stayed
## cd-status-success
cd dir; echo $?
## cd-oldpwd-env-for-child
cd dir; sh -c 'echo ${OLDPWD:+set}'
## cd-pwd-env-for-child
sh -c 'echo ${PWD:+set}'
## cd-relative-after-cd
cd dir; cd ..; cd dir; [ -f y.txt ] && echo y
## cd-absolute
cd "$PWD"; [ -f a1 ] && echo same
## cd-absolute-dotdot
d=$PWD; cd dir; cd "$d"; [ -f a1 ] && echo same
## cd-stdout-silent-normal
cd dir | wc -c | tr -d ' '
## cd-too-many-args-na
(cd dir dir) 2>/dev/null; echo $? | tr -d '\n' >/dev/null; echo ok
## cd-unreadable-na
mkdir nr; chmod 000 nr; cd nr 2>/dev/null; r=$?; chmod 755 nr; [ $r -ne 0 ] && echo failed
## pwd-prints-absolute
case $(pwd) in /*) echo abs;; esac
## pwd-after-cd-dotdot
cd dir; cd ..; pwd | sed 's|.*/||' | grep -c case | tr -d ' '
## pwd-dash-P-no-symlinks
ln -s dir lnk; cd lnk; case $(pwd -P) in *lnk*) echo link;; *) echo real;; esac
## pwd-dash-L-keeps-symlinks
ln -s dir lnk; cd lnk; case $(pwd -L) in *lnk) echo link;; *) echo real;; esac
## pwd-default-is-logical
ln -s dir lnk; cd lnk; case $(pwd) in *lnk) echo link;; *) echo real;; esac
## pwd-status
pwd >/dev/null; echo $?
## pwd-var-equals-pwd
[ "$PWD" = "$(pwd)" ] && echo same
## cd-sets-oldpwd-to-previous-pwd
d=$PWD; cd dir; [ "$OLDPWD" = "$d" ] && echo ok
## cd-dash-swaps
d=$PWD; cd dir; cd - >/dev/null; [ "$PWD" = "$d" ] && echo swapped
## cd-dash-twice
d=$PWD; cd dir; cd - >/dev/null; cd - >/dev/null; [ -f x ] && echo in
