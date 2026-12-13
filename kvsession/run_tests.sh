#!/bin/sh
# run_tests.sh: builds kvsession and diffs every input at several chunk sizes.
# Provided. Run it from this folder:  sh run_tests.sh
# It prints PASS or FAIL per run. For a FAIL, rerun that case by hand to see the diff, e.g.
#   ./kvsession 7 < input-3.txt > output.txt 2> log.txt
#   diff output.txt expected-3.txt
#   diff log.txt expected-log-3.txt

FLAGS="-std=c++20 -Wall -Wextra -g -fsanitize=address,undefined"
g++ $FLAGS line_buffer.cpp store.cpp session.cpp main.cpp -o kvsession || exit 1

for n in 1 2 3; do
    for chunk in 1 2 7 64 4096; do
        ./kvsession "$chunk" < "input-$n.txt" > output.txt 2> log.txt
        status=$?
        if [ $status -eq 0 ] && cmp -s output.txt "expected-$n.txt" && cmp -s log.txt "expected-log-$n.txt"; then
            echo "PASS input-$n chunk $chunk"
        else
            echo "FAIL input-$n chunk $chunk (exit status $status)"
        fi
    done
done
rm -f output.txt log.txt
