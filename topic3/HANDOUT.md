# Topic 3 Exercise: A Line-Based Key-Value Store

This exercise covers all of topic 3: `std::string`, `std::string_view`, reading lines with `std::getline`, parsing with `find`/`substr`/`remove_prefix`, `std::from_chars`, and the dangling-view trap. You'll build a small in-memory key-value store that reads one command per line from standard input. It's the command parser your networked server will need later, without the network.

Read `LESSON.md` first.

## Files

All in this folder. Copy them into `~/Projects/learn-cpp/kvstore/`.

| File | What it is |
|---|---|
| `strutil.h` | Declarations and specs for five string helpers. Provided. **Don't change it.** |
| `strutil.cpp` | Placeholder bodies for those helpers. You implement them (TODOs 1 to 5). |
| `strutil_test.cpp` | Unit tests for `strutil.cpp`. Provided. Don't change it. |
| `kvstore.cpp` | The store and command handling. Partial. You fill in TODOs 6 to 9. |
| `input-1.txt` .. `input-3.txt` | Test inputs. |
| `expected-1.txt` .. `expected-3.txt` | Expected standard output. |
| `expected-errors-2.txt`, `expected-errors-3.txt` | Expected standard error. (Input 1 produces no errors.) |

This is a **multi-file program**: `strutil.cpp` is compiled separately and linked with either `strutil_test.cpp` or `kvstore.cpp`. Both of those `#include "strutil.h"` to learn the function declarations, just like a C header. Each `main` is in its own file, so you never compile `strutil_test.cpp` and `kvstore.cpp` together.

## Program input

Everything comes from standard input, one command per line, until `QUIT` or end of input.

- Leading and trailing whitespace on a line is ignored, including a Windows `'\r'`.
- A line that is empty (after trimming) or starts with `#` (after trimming) is skipped.
- Every line counts toward the line number used in error messages, including skipped ones. The first line is line 1.
- Words on a line are separated by one or more spaces or tabs.
- The command word is **case-insensitive** (`set`, `Set` and `SET` all work). Keys are **case-sensitive** (`greeting` and `GREETING` are different keys).
- A key must be valid (see `is_valid_key` in `strutil.h`: 1 to 32 letters, digits, `_` or `:`).
- A "value" or "text" argument is **the rest of the line** after the earlier arguments, trimmed. It may contain spaces.

The store holds at most 64 entries. Entries are kept in the order they were created. Overwriting a key keeps its position. Deleting one shifts the later entries down, so the order is preserved.

## Commands

| Command | Effect | Output (stdout) |
|---|---|---|
| `SET key value` | Create or overwrite `key` with `value` | `OK` |
| `GET key` | Look up `key` | the value, or `(nil)` if missing |
| `DEL key` | Remove `key` | `1` if it existed, `0` if not |
| `APPEND key text` | Add a space and `text` to the end of the value. If the key is missing, create it with just `text` (no space) | the new length of the value |
| `INCR key [amount]` | Add `amount` (default 1) to the value, which must be an integer. A missing key counts as 0 and is created | the new value |
| `KEYS [prefix]` | List every key that starts with `prefix` (all keys if no prefix), in store order | one key per line, then `(N found)` |
| `FIND text` | List every entry whose **value** contains `text` (case-sensitive) | `key: value` per match, then `(N found)` |
| `QUIT` | Stop. (Already written for you.) | `bye` |

For `INCR`, you may assume values and amounts stay small enough that the sum never overflows an `int`. Store the result back into the value as a string (`std::to_string`).

## Errors

Errors go to **`std::cerr`** using the provided `error()` function, which prints `line N: message`. After an error, nothing in the store changes and the program continues with the next line.

Check in this order. Stop at the first error found.

1. **Wrong arguments:** a required argument is missing, or there are extra words where none are allowed. Message: `usage: ` followed by the command's form, exactly as below.
   - `usage: SET key value`
   - `usage: APPEND key value`
   - `usage: GET key`
   - `usage: DEL key`
   - `usage: INCR key [amount]`
   - `usage: KEYS [prefix]`
   - `usage: FIND text`
   - `usage: QUIT`
2. **Bad key:** `invalid key 'KEY'` with the key as typed.
3. **Bad amount** (`INCR` only): the amount word isn't an integer per `parse_int`: `amount is not an integer`.
4. **Not a number** (`INCR` only): the key exists but its value isn't an integer per `parse_int`: `value is not an integer`.
5. **Full:** the command needs to create a new entry and there are already 64: `store full`. (Updating an existing key always works.)

Any other command word: `unknown command 'WORD'`, with the word **as typed** (not upper-cased).

Notice rule 1 for `GET greeting extra words`: the extra words are an error. That's the topic 2 "trailing garbage" problem, and with whole lines it's now a simple check that nothing is left after the key.

## What you need to do

Work in this order. Part A is the string helpers, tested on their own. Part B is the store.

Rules for the whole exercise:
- No global variables, no `new`/`malloc`, no `std::vector` (topic 4).
- No C string functions (`strlen`, `strcmp`, `strtol`, `atoi`, ...) and no `std::stoi`.
- Use `std::string_view` for every read-only string parameter you write.
- Must compile with **zero warnings** under the course flags and run with no sanitizer errors. Also look at what clangd says in the editor.

### Part A: `strutil.cpp`

Each function's spec is the comment above its declaration in `strutil.h`. Read it carefully, including the examples.

1. **TODO 1: `trim(s)`.** Return a view of `s` without whitespace at either end. Use `is_space`, `remove_prefix` and `remove_suffix`. Don't build a `std::string`. A test checks that the result points into the original characters.
2. **TODO 2: `next_token(rest)`.** Return the first word of `rest` and advance `rest` past it. Suggested approach: `find_first_not_of` to skip leading whitespace, then `find_first_of` to find the end of the word, then `substr` and `remove_prefix`. Handle `npos` in both places. When there are no words left, return an empty view and leave `rest` empty.
3. **TODO 3: `to_upper(s)`.** Copy `s` into a `std::string`, then change each `a`-`z` to upper case with a range-for loop over `char&`. Don't use `std::toupper` (it has a C pitfall with negative `char` values that you don't need to deal with here).
4. **TODO 4: `parse_int(s, out)`.** Use `std::from_chars` on `s.data()` to `s.data() + s.size()`. Succeed only if there's no error **and** every character was used. Only write to `out` on success.
5. **TODO 5: `is_valid_key(key)`.** Check the length, then every character.

Then build and run the tests:

```
g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined strutil.cpp strutil_test.cpp -o strutil_test
./strutil_test
```

**Goal for Part A:** `All strutil tests passed`, no warnings, no sanitizer output. Remove the `[[maybe_unused]]` and the `(void)` lines once they're no longer needed.

### Part B: `kvstore.cpp`

6. **TODO 6: the input loop in `main`.** Read lines with `std::getline` into one `std::string`. Count line numbers. Trim, skip blank and `#` lines, pass the rest to `handle_line`, stop when it returns `false`. Run `input-1.txt` now: everything except `QUIT` will say `unknown command`, and the line numbers in those errors let you check your counting.
7. **TODO 7: helpers for the store.** At least `find_entry(store, key)`, which returns the entry with that key or "nothing". You choose the parameter and return types (topic 2 rules apply: reference vs pointer, `const` or not). You'll probably also want one helper that finds-or-creates an entry (reporting "full" somehow) and one that removes an entry while keeping order. Above each helper, write a one-line comment on why you chose its types.
8. **TODO 8: the commands in `handle_line`.** Follow the `QUIT` example: take arguments off `rest` with `next_token`, or take "the rest of the line" with `trim(rest)`, check them in the error order above, then do the work. Implement them in this order and re-run `input-1.txt` after each: `SET` and `GET`, then `DEL`, `KEYS`, `APPEND`, `INCR`, `FIND`. Splitting each command into its own function is a good idea but not required.
9. **TODO 9: the `format_entry` bug.** Once `FIND` works, run `input-1.txt`. ASan will report a **heap-use-after-free** inside `FIND`'s output. Read the ASan report (the first stack trace is where the bad read happened; the "freed by" trace is where the memory was released), find the cause in `format_entry`, and fix it with the smallest change. Explain the bug in a comment above it. Then check what clangd shows on the original line.

**Goal for Part B:** all three tests below produce no `diff` output, exit status 0, no warnings, no sanitizer errors.

## Building and testing

```
g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined strutil.cpp kvstore.cpp -o kvstore

./kvstore < input-1.txt > output.txt
echo $?                                   # should print 0
diff output.txt expected-1.txt

./kvstore < input-2.txt > output.txt 2> errors.txt
diff output.txt expected-2.txt
diff errors.txt expected-errors-2.txt

./kvstore < input-3.txt > output.txt 2> errors.txt
diff output.txt expected-3.txt
diff errors.txt expected-errors-3.txt
```

What each input tests:
- `input-1.txt`: every command on the happy path, mixed-case command words, extra spaces, a blank line, a comment, a long value (needed to expose TODO 9), and a line after `QUIT` that must be ignored.
- `input-2.txt`: every error message, `parse_int` edge cases (`+4`, `12abc`, `2147483648`), a 33-character key, an indented comment, a line of only tabs, and a final two lines with Windows `\r\n` endings.
- `input-3.txt`: filling the store to 64 entries, `store full`, updating a key while full, and creating a key after a `DEL` frees a slot.

If `cat -A input-2.txt` looks odd at the end, that's the `^M` (the `'\r'`) on purpose.

## Written questions

Answer in a comment block at the bottom of `kvstore.cpp`, a few sentences each.

1. `trim` returns `std::string_view`, but `to_upper` returns `std::string`. Explain why each return type is the right one, and what would go wrong if `to_upper` returned a view.
2. In topic 2, `sell widget 4 junk` made `junk` run as the next command. What does your program do with `GET greeting extra words`, and what about reading whole lines made that easy to handle?
3. `Entry` stores `std::string`. Change **only** `Entry::key` to `std::string_view`. One line stops compiling; make the smallest fix to get it building (and note what the error taught you about `+`). Then run `input-1.txt` and describe what happens. Explain exactly why, using what you know about the `line` variable in `main`. Does ASan catch it? Why or why not? Change it back afterwards.
4. Explain the TODO 9 bug: what object owned the characters, when was it destroyed, and why does the bug print fine for some entries but ASan catches it for `user:1:name: Ada Lovelace`? (Hint: the lesson's section on SSO.)
5. Why does `parse_int` use `std::from_chars` instead of `strtol(s.data(), ...)`? Use the last check in `test_parse_int` as your example: what would `strtol` return for that view, and why?
6. In this program, can `std::cin` ever enter the failed state other than at end of input? How does that make error handling simpler than in topic 2, where you needed `std::cin.clear()` and `skip_line()`?

When you're done, paste `strutil.cpp` and `kvstore.cpp` (with answers) into the thread for review.
