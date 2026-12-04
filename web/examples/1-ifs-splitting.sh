# Field splitting only happens to unquoted expansions.
path="usr:local:bin"
IFS=:
set -- $path
echo "unquoted gives $# fields"
set -- "$path"
echo "quoted gives $# field"
IFS=' '
greeting='  two   spaces  '
printf '[%s]' $greeting "$greeting"
echo
