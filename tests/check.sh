#!/bin/sh
# Runs the test programs, all at once, and compares what they print with what a desktop's Java did
# (tests/expected).
# check.sh <vmrun> <tests folder> [more of vmrun's options, as -s for save states]
run=$1 tests=$2
shift 2
out=$(mktemp -d ./check.XXXXXX)
for expected in "$tests"/expected/*.txt; do
	name=$(basename "$expected" .txt)
	{ "$run" "$tests/tests.jar" "$name" -f 20000 "$@" > "$out/$name.out" 2> "$out/$name.err"; echo $? > "$out/$name.rc"; } &
done
wait
wrong=0
for expected in "$tests"/expected/*.txt; do
	name=$(basename "$expected" .txt)
	if [ "$(cat "$out/$name.rc")" = 0 ] && cmp -s "$out/$name.out" "$expected"; then
		echo "$name: good"
	else
		echo "$name: WRONG"
		diff "$expected" "$out/$name.out" | head -20
		wrong=1
	fi
	head -20 "$out/$name.err"
done
rm -r "$out"
exit $wrong
