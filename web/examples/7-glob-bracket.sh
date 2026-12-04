# Pathname expansion with a bracket expression, in a scratch folder.
touch log1.txt log2.txt logA.txt notes.md
echo log[0-9].txt
echo log[!0-9].txt
echo *.md
echo "log[0-9].txt"
echo nothing[xyz]*
