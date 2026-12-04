# "$@" keeps each argument; "$*" joins them with the first IFS char.
set -- "one arg" two "three  spaced"
count() { echo "$# args"; }
count "$@"
count "$*"
count $*
IFS=,
echo "joined: $*"
