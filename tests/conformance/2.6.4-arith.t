## add
echo $((1+2))
## sub
echo $((5-8))
## mul
echo $((6*7))
## div
echo $((7/2))
## div-neg
echo $((-7/2))
## mod
echo $((7%3))
## mod-neg
echo $((-7%3))
## unary-minus
echo $((-(3)))
## unary-plus
echo $((+4))
## double-neg
echo $((- -3))
## bitnot
echo $((~0))
## bitnot5
echo $((~5))
## lognot0
echo $((!0))
## lognot5
echo $((!5))
## lognot-lognot
echo $((!!7))
## shl
echo $((1<<4))
## shr
echo $((256>>3))
## shr-neg
echo $((-8>>1))
## band
echo $((12&10))
## bor
echo $((12|3))
## bxor
echo $((12^10))
## lt-true
echo $((1<2))
## lt-false
echo $((2<1))
## le
echo $((2<=2))
## gt
echo $((3>2))
## ge
echo $((2>=3))
## eq
echo $((4==4))
## ne
echo $((4!=4))
## land-true
echo $((1&&2))
## land-false
echo $((1&&0))
## lor-true
echo $((0||5))
## lor-false
echo $((0||0))
## ternary-true
echo $((1?10:20))
## ternary-false
echo $((0?10:20))
## ternary-nested
echo $((0?1:0?2:3))
## ternary-nested2
echo $((1?0?5:6:7))
## prec-mul-add
echo $((2+3*4))
## prec-parens
echo $(((2+3)*4))
## prec-shift-add
echo $((1<<2+1))
## prec-cmp-bitand
echo $((1&3==3))
## prec-and-or
echo $((1||0&&0))
## prec-bor-bxor-band
echo $((1|2^3&4))
## prec-unary-binary
echo $((-2*3))
## prec-sub-left-assoc
echo $((10-3-2))
## prec-div-left-assoc
echo $((100/10/5))
## prec-lt-eq
echo $((1<2==1))
## hex
echo $((0x1F))
## hex-upper
echo $((0XFF))
## octal
echo $((010))
## octal-add
echo $((010+1))
## hex-add
echo $((0x10+1))
## zero
echo $((0))
## big-mul
echo $((1000000*1000000))
## spaces
echo $(( 1 + 2 ))
## nested-parens
echo $((((1+2)*(3+4))))
## neg-mod-pos
echo $((7%-3))
## shl-big
echo $((1<<31))
## cmp-chain
echo $(((3>2)+(2>1)))
## zero-neg
echo $((-0))
## minus-minus-literal
echo $((5- -3))
## comma-less
echo $(((1)))
## and-nonzero
echo $((8&&4))
## bxor-self
echo $((5^5))
## mul-neg
echo $((-3*-3))
## div-by-one
echo $((9/1))
## not-in-expr
echo $((!(1==2)))
## var-bare-name
x=5; echo $((x))
## var-dollar
x=5; echo $(($x+1))
## var-unset-zero
unset x; echo $((x+1))
## var-empty-zero
x=; echo $((x+1))
## var-hex-value
x=0x10; echo $((x))
## var-octal-value
x=010; echo $((x))
## assign-simple
echo $((x=5)); echo $x
## assign-add
x=3; echo $((x+=4)); echo $x
## assign-sub
x=3; echo $((x-=4)); echo $x
## assign-mul
x=3; echo $((x*=4)); echo $x
## assign-div
x=17; echo $((x/=4)); echo $x
## assign-mod
x=17; echo $((x%=4)); echo $x
## assign-shl
x=1; echo $((x<<=3)); echo $x
## assign-shr
x=64; echo $((x>>=3)); echo $x
## assign-and
x=12; echo $((x&=10)); echo $x
## assign-or
x=12; echo $((x|=3)); echo $x
## assign-xor
x=12; echo $((x^=10)); echo $x
## assign-chain
echo $((a=b=3)); echo $a $b
## assign-in-expr
x=1; echo $((y=x+2)); echo $((y*2))
## short-circuit-and-skips
x=0; echo $((0 && (x=5))); echo $x
## short-circuit-or-skips
x=0; echo $((1 || (x=5))); echo $x
## short-circuit-and-evaluates
x=0; echo $((1 && (x=5))); echo $x
## short-circuit-or-evaluates
x=0; echo $((0 || (x=5))); echo $x
## ternary-skips-false-branch
x=0; echo $((1 ? 7 : (x=5))); echo $x
## ternary-skips-true-branch
x=0; echo $((0 ? (x=5) : 7)); echo $x
## assign-ternary
x=1; echo $((x ? y=2 : 3)); echo $y
## cmd-sub-in-arith
echo $(( $(echo 4) * 2 ))
## arith-in-dq
echo "$((1+1))"
## arith-nested
echo $(( $((1+2)) * 2 ))
## arith-inner-paren-vs-subshell
echo $( (echo sub) )
## arith-as-arg-count
set -- $((1+1)) $((2+2)); echo $#
## arith-result-in-assignment
x=$((3*3)); echo $x
## arith-quoted-and-split
printf '<%s>\n' $((12+30))
## arith-div-by-zero-subshell
( echo $((1/0)) ) 2>/dev/null; [ $? -ne 0 ] && echo failed
## arith-mod-by-zero-subshell
( echo $((1%0)) ) 2>/dev/null; [ $? -ne 0 ] && echo failed
## arith-syntax-error-subshell
( echo $((1+)) ) 2>/dev/null; [ $? -ne 0 ] && echo failed
## arith-invalid-octal-subshell
( echo $((08)) ) 2>/dev/null; [ $? -ne 0 ] && echo failed
## arith-negative-var
x=-3; echo $((x*x)) $((-x))
## arith-increment-style-add
i=0; i=$((i+1)); i=$((i+1)); echo $i
## arith-loop-counter
i=0; while [ $i -lt 3 ]; do i=$((i+1)); done; echo $i
## arith-compare-in-if
if [ $((2*3)) -eq 6 ]; then echo y; fi
## arith-positional
set -- 4 5; echo $(($1*$2))
## arith-positional-bare-via-dollar
set -- 4 5; echo $(($1+$2))
## arith-hash-length
x=abc; echo $((${#x}+1))
## arith-whitespace-newline
echo $((1 +
2))
## arith-unary-in-binary
echo $((3 - -2)) $((3+-2)) $((3- +2))
## arith-bitnot-neg
echo $((~-1))
## arith-bool-values
echo $((5>3)) $((5<3))
## arith-eq-assign-ambiguity
x=3; echo $((x==3))
## arith-ne-assign
x=3; echo $((x!=3))
## arith-ge-le
echo $((3>=3)) $((3<=2))
## arith-lt-shift-different
echo $((1<2)) $((1<<2))
## arith-minus-parenthesized-var
x=4; echo $((-(x)))
## arith-long
echo $((9223372036854775807))
## arith-long-neg
echo $((-9223372036854775807-1))
## arith-in-for
for i in $((1+0)) $((1+1)); do printf '%s,' $i; done; echo
## arith-in-case
case $((2+2)) in 4) echo four;; esac
## arith-in-redirect
echo hi > f$((1+1)); cat f2
## arith-in-here-doc
cat <<E
v=$((6*7))
E
## arith-in-param-default
unset u; echo ${u:-$((1+1))}
## arith-assign-persists-no-subshell
echo $((z=9)) >/dev/null; echo $z
## arith-assign-lost-in-pipeline-subshell
echo x | { echo $((q=9)) >/dev/null; }; echo ${q-unset}
## arith-space-before-closing
echo $(( 7 ))
## arith-var-with-spaces
x=' 5 '; echo $((x+1))
## arith-ternary-in-assign-rhs
a=1; b=$((a>0?10:20)); echo $b
## arith-mod-sign
echo $((-7%3)) $((7%-3)) $((-7%-3))
## arith-div-sign
echo $((-7/2)) $((7/-2)) $((-7/-2))
## arith-shift-then-and
echo $(((1<<4)&17))
## arith-xor-bitnot
echo $((~0^5))
## arith-unset-in-cond
unset u; echo $((u?1:2))
## prec-mul-before-add-left
echo $((2*3+4))
## prec-sub-mul
echo $((10-2*3))
## prec-shift-below-add
echo $((1<<2+1))
