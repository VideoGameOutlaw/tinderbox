# Both streams of the group go down the pipe, sorted into a file.
{ echo zebra; echo apple >&2; echo mango; } 2>&1 | sort > fruit.txt
wc -l < fruit.txt
cat fruit.txt
ls no-such-file 2>/dev/null || echo "ls failed, status $?"
