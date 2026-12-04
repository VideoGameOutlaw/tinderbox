# A function that classifies each argument with case.
kind() {
  case $1 in
    *.c|*.h) echo "$1: C source" ;;
    [0-9]*) echo "$1: starts with a digit" ;;
    *) echo "$1: something else" ;;
  esac
}
for f in shell.c tb.h 42.txt README; do
  kind "$f"
done
