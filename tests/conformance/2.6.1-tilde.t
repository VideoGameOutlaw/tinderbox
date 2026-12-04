## tilde-alone
HOME=/h; echo ~
## tilde-slash
HOME=/h; echo ~/x
## tilde-quoted-no
HOME=/h; echo "~" '~' \~
## tilde-quoted-prefix-no
HOME=/h; echo ~"/x"
## tilde-mid-word-no
HOME=/h; echo a~
## tilde-after-equal-in-arg-no
HOME=/h; echo x=~
## tilde-in-assignment
HOME=/h; v=~; echo $v
## tilde-in-assignment-after-colon
HOME=/h; v=a:~; echo $v
## tilde-in-assignment-slash
HOME=/h; v=~/b; echo $v
## tilde-home-unset-value
unset HOME; x=~; case $x in '~') echo literal;; *) echo other;; esac
## tilde-in-dq-no
HOME=/h; echo "~/x"
## tilde-in-param-default
HOME=/h; unset u; echo ${u:-~}
## tilde-in-param-default-quoted
HOME=/h; unset u; echo "${u:-~}"
## tilde-home-with-spaces-no-split
HOME="/a b"; printf '<%s>\n' ~
## tilde-home-glob-chars-not-expanded
HOME='/a*'; printf '<%s>\n' ~
## tilde-after-redirect
HOME=.; echo hi > ~/out; cat ./out
## tilde-user-root-form
x=~root; case $x in /*) echo abs;; *) echo literal;; esac
## tilde-unknown-user-literal
echo ~nosuchuser_zz9
## tilde-after-colon-not-in-arg
HOME=/h; echo a:~
## tilde-in-for-list
HOME=/h; for i in ~ ~/x; do echo $i; done
## tilde-in-export-assignment
HOME=/h; export V=~; echo $V
## tilde-empty-home
HOME=; printf '<%s>\n' ~
