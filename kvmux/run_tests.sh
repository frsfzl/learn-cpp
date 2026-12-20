#!/bin/sh
# run_tests.sh: builds and runs the unit tests, then builds kvmux and runs every scenario
# in tests/. Provided. Run it from this folder:  sh run_tests.sh
#
# Each scenario folder tests/NAME/ has:
#   args                   the command-line arguments for kvmux (CHUNK SNAPSHOT CLIENT...)
#   in/                    the files kvmux starts with (client files, maybe an old snapshot)
#   expected-stdout.txt    what kvmux must print to standard output
#   expected-stderr.txt    what kvmux must print to standard error
#   expected-status.txt    its exit status
#   expected-snapshot.txt  the snapshot afterwards. If this file is missing, the snapshot
#                          must be exactly what it was before (or still not exist).
# Every run happens in a fresh copy of in/, called work/. No .tmp file may be left behind.
#
# For a FAIL, look at it by hand, for example:
#   rm -rf work && cp -r tests/06-join/in work && cd work && ../kvmux $(cat ../tests/06-join/args); echo "status $?"; cd ..
# and compare with tests/06-join/expected-stdout.txt (diff is your friend).

FLAGS="-std=c++20 -Wall -Wextra -g -fsanitize=address,undefined"

echo "== unit tests"
for t in fd byte_buffer atomic_file line_buffer; do
    case $t in
        fd)          srcs="fd.cpp" ;;
        byte_buffer) srcs="byte_buffer.cpp" ;;
        atomic_file) srcs="fd.cpp atomic_file.cpp" ;;
        line_buffer) srcs="fd.cpp byte_buffer.cpp line_buffer.cpp" ;;
    esac
    if g++ $FLAGS $srcs ${t}_test.cpp -o ${t}_test 2> build.txt; then
        ./${t}_test 2>&1 | tail -n 1
    else
        echo "${t}_test does not compile yet (first error below)"
        grep -m 1 'error' build.txt
    fi
done
rm -f build.txt

echo "== kvmux scenarios"
g++ $FLAGS fd.cpp byte_buffer.cpp atomic_file.cpp line_buffer.cpp store.cpp commands.cpp mux.cpp main.cpp -o kvmux || exit 1

pass=0
fail=0
for dir in tests/*/; do
    name=$(basename "$dir")
    rm -rf work
    cp -r "$dir/in" work
    (cd work && ../kvmux $(cat "../$dir/args") > ../stdout.txt 2> ../stderr.txt)
    echo $? > status.txt

    problems=""
    cmp -s stdout.txt "$dir/expected-stdout.txt" || problems="$problems stdout"
    cmp -s stderr.txt "$dir/expected-stderr.txt" || problems="$problems stderr"
    cmp -s status.txt "$dir/expected-status.txt" || problems="$problems status"
    snap=$(cut -d ' ' -f 2 "$dir/args")
    if [ -f "$dir/expected-snapshot.txt" ]; then
        cmp -s "work/$snap" "$dir/expected-snapshot.txt" || problems="$problems snapshot"
    elif [ -f "$dir/in/$snap" ]; then
        cmp -s "work/$snap" "$dir/in/$snap" || problems="$problems snapshot-changed"
    elif [ -e "work/$snap" ]; then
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
