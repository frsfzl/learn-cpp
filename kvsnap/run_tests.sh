#!/bin/sh
# run_tests.sh: builds kvsnap and runs every scenario in tests/.
# Provided. Run it from this folder:  sh run_tests.sh
#
# Each scenario folder tests/NAME/ has:
#   in/                    the files kvsnap starts with (config, snapshot, journal)
#   expected-stdout.txt    what kvsnap must print to standard output
#   expected-stderr.txt    what kvsnap must print to standard error
#   expected-status.txt    its exit status
#   expected-snapshot.txt  the snapshot afterwards. If this file is missing, the snapshot
#                          must be exactly what it was before (or still not exist).
# kvsnap rewrites files, so every run happens in a fresh copy of in/, called work/.
# No file ending in .tmp may be left behind.
#
# For a FAIL, look at it by hand:
#   rm -rf work && cp -r tests/01-basic/in work && cd work && ../kvsnap kvsnap.conf; echo "status $?"; cd ..

FLAGS="-std=c++20 -Wall -Wextra -g -fsanitize=address,undefined"
g++ $FLAGS fd.cpp atomic_file.cpp parse.cpp store.cpp config.cpp snapshot.cpp main.cpp -o kvsnap || exit 1

pass=0
fail=0
for dir in tests/*/; do
    name=$(basename "$dir")
    rm -rf work
    cp -r "$dir/in" work
    (cd work && ../kvsnap kvsnap.conf > ../stdout.txt 2> ../stderr.txt)
    echo $? > status.txt

    problems=""
    cmp -s stdout.txt "$dir/expected-stdout.txt" || problems="$problems stdout"
    cmp -s stderr.txt "$dir/expected-stderr.txt" || problems="$problems stderr"
    cmp -s status.txt "$dir/expected-status.txt" || problems="$problems status"
    if [ -f "$dir/expected-snapshot.txt" ]; then
        cmp -s work/snapshot.txt "$dir/expected-snapshot.txt" || problems="$problems snapshot"
    elif [ -f "$dir/in/snapshot.txt" ]; then
        cmp -s work/snapshot.txt "$dir/in/snapshot.txt" || problems="$problems snapshot-changed"
    elif [ -e work/snapshot.txt ]; then
        problems="$problems snapshot-created"
    fi
    if [ -n "$(find work -name '*.tmp')" ]; then
        problems="$problems tmp-left-behind"
    fi

    if [ -z "$problems" ]; then
        echo "PASS $name"
        pass=$((pass + 1))
    else
        echo "FAIL $name:$problems"
        fail=$((fail + 1))
    fi
done
echo "$pass passed, $fail failed"
rm -rf work stdout.txt stderr.txt status.txt
