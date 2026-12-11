# Topic 4 Exercise: A Sensor Reading Log

This exercise covers all of topic 4: `std::vector` (growth, `push_back`, `insert`, `erase`, `resize`, vectors of structs and of vectors), `std::array`, `std::span`, loops with `auto` vs `auto&`, reference invalidation, and `std::istringstream`. You'll build a program that keeps lists of integer readings for named sensors and answers questions about them. Like topic 3, it reads one command per line, but this time nothing has a fixed limit.

Read `LESSON.md` first.

## Files

Unzip into `~/Projects/learn-cpp/eventlog/`.

| File | What it is |
|---|---|
| `stats.h` | Declarations and specs for five helpers that work on sequences of ints. Provided. **Don't change it.** |
| `stats.cpp` | Placeholder bodies for those helpers. You implement them (TODOs 1 to 5). |
| `stats_test.cpp` | Unit tests for `stats.cpp`. Provided. Don't change it. |
| `eventlog.cpp` | The command program. Partial. You fill in TODOs 6 to 8 and fix two planted bugs (TODOs 9 and 10). |
| `input-1.txt` .. `input-3.txt` | Test inputs. |
| `expected-1.txt` .. `expected-3.txt` | Expected standard output. |
| `expected-errors-2.txt`, `expected-errors-3.txt` | Expected standard error. (Input 1 produces no errors.) |

Same structure as topic 3: `stats.cpp` is compiled separately and linked with either `stats_test.cpp` or `eventlog.cpp`.

## Program input

Everything comes from standard input, one command per line, until `QUIT` or end of input.

- Each line is split into **words** separated by any whitespace (spaces, tabs, a Windows `'\r'`). `split_words` does this.
- A line with no words is skipped. A line whose first word starts with `#` is a comment and is skipped.
- Every line counts toward the line number used in error messages, including skipped ones. The first line is line 1.
- Command words are **case-sensitive** and must be upper case: `ADD` works, `add` is an unknown command.
- A sensor name is any single word. Names are case-sensitive.
- A "value", "lo", "width", "size" or "threshold" must be an integer as accepted by the provided `parse_int` (the whole word, optional leading `-`, fits in an `int`).

Sensors are kept in a `std::vector<Sensor>` in the order they were created. There's **no limit** on the number of sensors or readings. Deleting a sensor keeps the others in order. Each sensor's readings are kept oldest first.

## Commands

| Command | Effect | Output (stdout) |
|---|---|---|
| `ADD name value...` | Append one or more readings to `name`, in the order given. Creates the sensor (at the end) if it doesn't exist | `OK N`, where N is the sensor's reading count afterwards |
| `STATS name` | Summarize the readings | `name: count=C sum=S min=L max=H mean=M` with the mean to 2 decimal places, or `name: no readings` if it has none |
| `HIST name lo width` | Histogram of the readings in `kBuckets` (5) buckets starting at `lo` | one line per bucket `[a,b): count`, then `outside: N` (readings in no bucket) |
| `CHUNK name size` | Print the readings in rows of `size` | each row's values separated by spaces, then `(sum S)`, then a final `(N chunks)` |
| `DROP name threshold` | Remove every reading less than `threshold`, keeping the order of the rest | `dropped N` |
| `CLEAR name` | Remove all readings, but keep the sensor. (Provided, has a bug.) | `OK` |
| `COPY from to` | Make `to`'s readings a copy of `from`'s, replacing any it had. Creates `to` if needed. (Provided, has a bug.) | `OK N`, where N is `to`'s reading count |
| `DEL name` | Remove the sensor entirely | `OK` |
| `SENSORS` | List all sensors in order | `name (N readings)` per sensor, then `(K sensors)` |
| `QUIT` | Stop. (Provided.) | `bye` |

Formatting details (`diff` will hold you to these):

- `STATS` example: `temp: count=6 sum=135 min=18 max=30 mean=22.50`. The mean is the sum divided by the count as a `double`. Print it with `std::fixed << std::setprecision(2)` from `<iomanip>`.
- `HIST temp 15 5` prints `[15,20): 2` then `[20,25): 2` and so on: bucket `i` is `[lo + i*width, lo + (i+1)*width)`.
- `CHUNK` rows: each value followed by one space, then `(sum S)`. Example row: `21 22 19 25 (sum 87)`. A sensor with no readings prints only `(0 chunks)`.
- Yes, it prints `(1 chunks)` and `(1 readings)`. Keeping it simple.

You may assume all sums fit in an `int`.

## Errors

Errors go to **`std::cerr`** using the provided `error()` function, which prints `line N: message`. After an error, nothing changes (no sensor is created, no reading is added) and the program continues with the next line.

Check in this order. Stop at the first error found.

1. **Wrong number of words.** `ADD` needs at least 3 words (command, name, one value). Every other command needs exactly the number of words in its form below. Message: `usage: ` followed by the form, exactly:
   - `usage: ADD name value...`
   - `usage: STATS name`
   - `usage: HIST name lo width`
   - `usage: CHUNK name size`
   - `usage: DROP name threshold`
   - `usage: CLEAR name`
   - `usage: COPY from to`
   - `usage: DEL name`
   - `usage: SENSORS`
   - `usage: QUIT`
2. **Not an integer.** Check the number arguments left to right. The first one `parse_int` rejects gives `'WORD' is not an integer`. For `ADD`, this means **all** values are checked before anything is added: `ADD temp 1 2 x3 4` adds nothing.
3. **Out of range.** `HIST` width below 1: `width must be positive`. `CHUNK` size below 1: `size must be positive`.
4. **No such sensor.** For every command except `ADD` (which creates), and except `COPY`'s `to`: `no sensor 'NAME'`.

Any other first word: `unknown command 'WORD'`.

## What you need to do

Rules for the whole exercise:
- No C arrays (`int a[5]`), no `new`/`malloc`, no global variables. Use `std::vector` and `std::array`.
- No `std::erase_if`, `std::sort`, `std::min_element` or other `<algorithm>` functions yet (topic 10). Writing these loops yourself is the point.
- In range-for loops, use `const auto&` (or a plain `int` for ints) unless the loop changes the elements.
- Must compile with **zero warnings** under the course flags and run with no sanitizer errors. Also check what clangd says in the editor.

### Part A: `stats.cpp`

Each function's spec is the comment above its declaration in `stats.h`. Read it carefully, including the examples. All of them take `std::span<const int>` (lesson section 7), except `remove_below`, which must change the vector itself.

1. **TODO 1: `sum(xs)`.** Range-for over the span. Warm-up.
2. **TODO 2: `min_max(xs, lo, hi)`.** Empty: return `false` without touching `lo` and `hi`. Otherwise start from the first element, **not** from 0 or some made-up large number (a test checks an all-negative input). Only write `lo` and `hi` at the end.
3. **TODO 3: `histogram(xs, lo, width)`.** Start with `std::array<int, kBuckets> counts{};` (the `{}` matters, lesson 2.2). For each value, skip it if it's below `lo`; otherwise compute its bucket index with integer division and count it if the index is below `kBuckets`. Watch the types: the index should be a `std::size_t`, and converting a computed `int` to `std::size_t` needs a `static_cast`. Think about why you have to rule out values below `lo` **before** dividing.
4. **TODO 4: `remove_below(v, threshold)`.** The read/write index compaction from lesson section 6(b), then `resize`. The tests check that `v.data()` and `v.capacity()` don't change, so no second vector and no `erase` loop.
5. **TODO 5: `chunk(xs, n)`.** Build a `std::vector<std::vector<int>>` and return it by value. For each row: use `subspan` to view the next up-to-`n` values, then turn that view into a `std::vector<int>` (lesson section 7) and `push_back` it. Make sure the last row's length can't run past the end of `xs`.

Then build and run the tests:

```
g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined stats.cpp stats_test.cpp -o stats_test
./stats_test
```

**Goal for Part A:** `All stats tests passed`, no warnings, no sanitizer output. Remove every `[[maybe_unused]]`.

### Part B: `eventlog.cpp`

6. **TODO 6: `split_words` and the input loop in `main`.** `split_words` puts each word from a `std::istringstream` into a vector (lesson section 8). In `main`, read lines with `std::getline`, count them, split them, skip blanks and comments, pass the rest to `handle_line`, and stop when it returns `false`. Remove the `(void)` lines. Run `input-1.txt`: every command except `QUIT` will say `unknown command` (or misbehave in `COPY`/`CLEAR`), and the error line numbers let you check your counting.
7. **TODO 7: `find_sensor` and `find_or_create`.** Their types are fixed because the provided code calls them. `find_sensor` loops over the vector and returns the address of the matching element, or `nullptr`. Think about which kind of range-for variable you need to be able to return the address **of the element in the vector** (and what you'd be returning the address of with plain `auto`). `find_or_create` uses `find_sensor`, and if that fails, `push_back`s a new `Sensor` and returns `sensors.back()`.
8. **TODO 8: the commands.** Implement them in this order and re-run `input-1.txt` after each: `ADD` and `STATS`, then `SENSORS`, `DEL`, `DROP`, `HIST`, `CHUNK`. Use the Part A functions; don't re-write their loops in `eventlog.cpp`. For `ADD`, parse all the values into a temporary vector first, and only then find or create the sensor and append them all with `insert` (lesson 3.7). For `DEL`, you have a `Sensor*` from `find_sensor`; turn it into a position for `erase` (hint: pointer subtraction against `sensors.data()` gives an index, just like in C). Splitting each command into its own function is a good idea, but not required.
9. **TODO 9: the `COPY` bug.** Run `input-1.txt` once `ADD`, `STATS` and `SENSORS` work. ASan will report a **heap-use-after-free** inside `COPY`. Read the report: the first stack trace is where the bad read happened, and the "freed by" trace shows what freed the memory. Find the cause using lesson section 5, and fix it with a small change. Explain the bug in a comment above it, including why it happens on this particular `COPY` and not on every `COPY`.
10. **TODO 10: the `CLEAR` bug.** Once `COPY` is fixed, `diff` will show that `CLEAR` doesn't clear anything. No crash, no warning, no ASan report. Find it (lesson section 4), fix it with the smallest change, and explain it in a comment.

**Goal for Part B:** all three tests below produce no `diff` output, exit status 0, no warnings, no sanitizer errors.

## Building and testing

```
g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined stats.cpp eventlog.cpp -o eventlog

./eventlog < input-1.txt > output.txt
echo $?                                   # should print 0
diff output.txt expected-1.txt

./eventlog < input-2.txt > output.txt 2> errors.txt
diff output.txt expected-2.txt
diff errors.txt expected-errors-2.txt

./eventlog < input-3.txt > output.txt 2> errors.txt
diff output.txt expected-3.txt
diff errors.txt expected-errors-3.txt
```

What each input tests:
- `input-1.txt`: every command on the happy path, extra spaces, a blank line, comments, negative readings, the `COPY` that exposes TODO 9, the `CLEAR` that exposes TODO 10, and a line after `QUIT` that must be ignored.
- `input-2.txt`: every error message, in the right order; `ADD` being all-or-nothing; `parse_int` edge cases (`+4`, `10.5`, `2147483648`, `-2147483648`); lower-case commands; a line of only tabs; an indented comment; and two final lines with Windows `\r\n` endings.
- `input-3.txt`: 100 sensors (more than topic 3's 64), one sensor with 1000 readings on a single line, `COPY` onto an existing sensor and onto itself, copies being independent, deleting 50 sensors while keeping order, and operations on an empty sensor.

## Written questions

Answer in a comment block at the bottom of `eventlog.cpp`, a few sentences each.

1. `histogram` returns `std::array<int, kBuckets>`, but `chunk` returns `std::vector<std::vector<int>>`. Why is each the right choice? What would go wrong (or get awkward) if `histogram` returned a C array `int[5]` instead?
2. Every Part A function takes `std::span<const int>`, but `remove_below` takes `std::vector<int>&`. Why can't `remove_below` take a span? What would change if the others took `const std::vector<int>&` instead? (Look at `test_sum`.)
3. Explain the TODO 9 bug fully: what `from` pointed to, which line freed that memory and why, and why `COPY temp backup` crashes in `input-1.txt` but `COPY big s5` in `input-3.txt` would not crash even with the original code. Then: if `main` called `sensors.reserve(1000)` at the start, would `input-1.txt` still crash? Would the bug be fixed?
4. Explain the TODO 10 bug: what type does `auto` deduce on that line, and what did `clear()` actually clear? Why did nothing (compiler, ASan, UBSan) complain? Write the general rule you'll use to avoid this. Then suppose `find_sensor` returned `const Sensor*`. What type would `auto& sensor = *found;` deduce, and would `sensor.readings.clear()` compile? (Plain `auto` drops `const`. Does `auto&`?)
5. Your `DEL` uses `erase`. Describe what happens in memory to the sensors **after** the deleted one. Name one pointer or reference that would be invalid after the `erase` if your code still held it.
6. In `split_words`, what happens inside the `std::istringstream` on the last loop iteration, the one that ends the loop? Then predict the output of the `12abc 7` experiment in lesson section 8 **before** running it, run it, and say whether you were right. (This is the `std::cin` fail state again, so be precise about where the stream's position is.)

## Part C (optional): finish topic 3 with a vector

Your topic 3 `kvstore` passes all its diffs now. To move it onto a vector:

1. Replace `Entry entries[kMaxEntries]` and `int count` with a `std::vector<Entry>`. Delete the shift loop in favor of `erase`, and the "full" checks entirely.
2. Check whether any helper of yours holds an `Entry&` or `Entry*` across a call that can add an entry. That's the TODO 9 bug again, now in your own code.
3. `input-3.txt` will now differ only where it expected `store full`. Confirm that's the only difference, and explain in one sentence why the "update while full" case still behaves the same.

When you're done, paste `stats.cpp` and `eventlog.cpp` (with answers) into the thread for review.
