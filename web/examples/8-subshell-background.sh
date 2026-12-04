# A subshell cannot change the parent; a background job is waited for.
x=outer
(x=inner; echo "in subshell: $x")
echo "after subshell: $x"
sleep 0 &
job=$!
wait $job
echo "background job finished with status $?"
false | true
echo "pipeline status $?"
