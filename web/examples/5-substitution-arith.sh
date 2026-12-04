# Command substitutions nest; arithmetic runs in the shell itself.
n=4
echo "outer($(echo "inner($(echo deep))"))"
echo "square of $n is $((n * n))"
words=$(printf '%s\n' a b c | wc -l)
echo "lines: $((words + 0)), next: $((n += 1)), n is now $n"
