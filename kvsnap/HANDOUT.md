# Topic 6 Exercise: kvsnap, a crash-safe snapshot tool

This exercise covers all of topic 6: RAII owner classes, deleted copies, factory functions, exceptions (`throw`, `try`, `catch`, rethrow, custom types, `std::system_error`), stack unwinding, exception safety, `std::optional`, and when to use which. Read `LESSON.md` first.

You'll build **kvsnap**, the startup half of a key-value server's storage. A real key-value server (Redis works this way) keeps its data in memory and protects it with two files:

- a **snapshot**: the whole store, written now and then, one `key value` per line,
- a **journal**: every change since the last snapshot (`SET key value`, `DEL key`), appended one line at a time as clients make changes.

After a crash, the server loads the snapshot and replays the journal on top to get back to where it was. kvsnap does exactly that, and then writes the result out as the new snapshot, **safely**: if anything goes wrong at any point, the old snapshot must be left exactly as it was, and no half-written files may be left behind.

## How this builds toward your server

- **`Fd` (Part A) is the class every socket in your server will live in.** `socket()` and `accept()` return plain ints, like `open()`. In milestone 1 you'll wrap each one in an `Fd` the moment you get it, and a client that disconnects in the middle of anything can't leak a descriptor.
- **`AtomicFile` (Part B) is how the server will save its data.** Writing a snapshot in place would destroy the old one if the server crashed halfway through. Write to a temp file, then rename.
- **`load_config` (Part C) reads the config file your server will use too.** That's why it has a `port` setting kvsnap ignores.
- **Part D is the server's startup sequence**: load the snapshot, replay the journal, write a fresh snapshot. Later the server will append to the journal as clients send `SET` and `DEL`.
- The error-handling decisions you make here (what is fatal, what is a warning, what is a normal "no") are the same ones the server needs (lesson section 12).

## Files

Unzip with `unzip topic6.zip -d ~/Projects/learn-cpp/`, which creates `~/Projects/learn-cpp/kvsnap/`.

| File | What it is |
|---|---|
| `LESSON.md` | The lesson. |
| `fd.hpp` | The `Fd` class definition with a spec for every member. Provided. Don't change it. |
| `fd.cpp` | Placeholder bodies. You write them (TODOs 1 to 4). |
| `fd_test.cpp` | Unit tests for `Fd`. Provided. |
| `atomic_file.hpp`, `atomic_file.cpp` | Nearly empty. You design and write `AtomicFile` from scratch (TODO 5). |
| `atomic_file_test.cpp` | Unit tests for `AtomicFile`. Provided. It also shows exactly how the class is used. |
| `parse.hpp`, `parse.cpp` | Text helpers. You write `parse_long` (TODO 6) and fix a planted bug (TODO 7). |
| `parse_test.cpp` | Unit tests for `parse.cpp`. Provided. |
| `errors.hpp` | `ParseError`, the exception for bad lines in files. Provided. |
| `store.hpp`, `store.cpp` | `KvStore`, complete. Provided. Read `store.hpp`: `set` throws now, and `get` returns `std::optional<std::string_view>`. |
| `config.hpp`, `config.cpp` | The `Config` struct, and `load_config`, which you write (TODO 8). |
| `main.cpp` | Provided, with two planted bugs in its `catch` blocks (TODO 9). |
| `snapshot.hpp`, `snapshot.cpp` | Reading files, loading, replaying, writing. TODOs 10 to 14: one rewrite, three functions to write, two planted bugs. |
| `run_tests.sh` | Builds `kvsnap` and runs all 14 scenarios in `tests/`. |
| `tests/NN-name/` | One scenario each: `in/` holds the starting files, plus the expected stdout, stderr, exit status and (sometimes) snapshot. `run_tests.sh` explains the layout at the top. |
| `unwind.cpp`, `cin_fail.cpp` | Small experiments: `unwind.cpp` to watch unwinding (no write-up), `cin_fail.cpp` for written question 3. |
| `expected_bonus.cpp` | Optional `std::expected` task (C++23). |

Write your written answers in a new file, `ANSWERS.md` (or `.txt`), as you go.

## What kvsnap does

```
./kvsnap CONFIG
```

With the wrong number of arguments it prints `usage: kvsnap CONFIG` to stderr and exits with status 2 (provided). Otherwise it does four steps, in this order:

1. **Read the config file** (format below). Anything wrong with it is fatal.
2. **Load the snapshot** named in the config into a `KvStore` whose size limit is `max_keys`. If the snapshot file doesn't exist, that's fine (a server's very first run): start empty. Prints one of
   ```
   loaded 4 keys from snapshot.txt
   no snapshot at snapshot.txt, starting empty
   ```
3. **Replay the journal** named in the config. A missing journal is the same as an empty one. Prints a `changed` line for each `SET` that changes an existing key's value, then a summary:
   ```
   changed color: red -> blue
   journal: 8 applied, 2 skipped
   ```
4. **Write the new snapshot** over the old one, atomically. Prints
   ```
   wrote 4 keys to snapshot.txt
   ```

All of that printing is in the provided `run` function in `main.cpp` and in `replay_journal`. Exit status 0.

**Any failure** in any step throws an exception, which travels up to `main`. `main` prints one line to stderr and exits with status 1:

- a `std::system_error`: `kvsnap: ` + `what()` + ` (errno N)`, for example
  `kvsnap: journal.d: read: Is a directory (errno 21)`
- any other `std::exception`: `kvsnap: ` + `what()`, for example
  `kvsnap: kvsnap.conf:3: port must be an integer from 1 to 65535`

After a failure, the old snapshot must be **byte for byte** what it was before, and no `.tmp` file may be left. `run_tests.sh` checks both.

kvsnap never changes the journal. (A real server would empty it after a successful snapshot. Leaving it alone means you can rerun everything.)

### The config file

```
# kvsnap test config: settings are case-insensitive
Port = 7000
SNAPSHOT = snapshot.txt

journal   =   journal.txt
max_keys = 10
```

Read the whole file (`read_text_file`), split it into lines (`split_lines`), and number them from 1. For each line:

- Trim it. If it's now empty, or starts with `#`, skip it.
- It must contain `=`. The **key** is everything before the first `=`, the **value** everything after it, both trimmed. The key is case-insensitive: convert it to lower case (`to_lower`). The value is used as is.
- The key must be one of `port`, `snapshot`, `journal`, `max_keys`, and each may appear only once.
- `port` must be a whole number from 1 to 65535. `max_keys` must be a whole number from 1 to 10000 (default 100). Use `parse_long`.
- `snapshot` and `journal` are file paths, relative to the current folder.

After the last line, `port`, `snapshot` and `journal` must all have appeared.

Every problem is a `ParseError(path, line_number, message)`, thrown at the **first** problem found. A missing key uses line number 0. Messages, checked in this order for each line:

| Problem | Message |
|---|---|
| no `=` on the line | `expected key = value` |
| key is empty after trimming | `empty key` |
| value is empty after trimming | `empty value for 'KEY'` |
| key isn't one of the four | `unknown key 'KEY'` |
| key already appeared | `duplicate key 'KEY'` |
| bad port | `port must be an integer from 1 to 65535` |
| bad max_keys | `max_keys must be an integer from 1 to 10000` |
| a required key never appeared (line 0) | `missing key 'KEY'`, checked in the order port, snapshot, journal |

`KEY` in a message is always the lower-case key. If the file itself can't be read, `read_text_file`'s `std::system_error` just passes through.

### The snapshot file

One entry per line: exactly two words, `key value`, split at whitespace (`split_words`). Lines are numbered from 1. Any line that isn't exactly two words (including an empty line) means the snapshot is corrupt: throw `ParseError(path, line_number, "bad snapshot line")`. Each entry goes into the store with `set`, which throws `StoreFull` if there are more than `max_keys` keys; let that pass through.

The new snapshot is written in the same format: every entry in store order, as `key value\n`.

### The journal file

One command per line, split at whitespace:

- `SET key value` (exactly 3 words): set it. If the key already existed with a **different** value, print `changed KEY: OLD -> NEW` to stdout.
- `DEL key` (exactly 2 words): delete it. A key that isn't there is fine.
- A line with no words: skip it silently. It isn't counted.
- Anything else: print `kvsnap: JOURNAL:LINE: skipped bad line` to stderr and carry on. It counts as skipped.

Why so forgiving, when a bad snapshot line is fatal? Think about how each file is written and what a crash halfway through would leave. (No write-up, but I may ask in the quiz.)

## Rules for the whole exercise

- No `new`, `delete`, `malloc` or raw `close()` outside `fd.cpp`. Every descriptor lives in an `Fd`.
- Every exception you throw is a standard type or `ParseError`/`StoreFull`. Catch by `const&`.
- No `catch (...)` anywhere, and no `catch` that silently swallows an error.
- `.hpp` headers, `#pragma once`, members in initializer lists or default member initializers.
- Zero warnings with `-Wall -Wextra`, no sanitizer output, no `[[maybe_unused]]` left in code you wrote.
- No `<algorithm>` yet. No `<fstream>` (the point is to use your `Fd`).

## What you need to do

### Part A: `Fd` (`fd.cpp`)

Read `fd.hpp` completely first, and lesson sections 3 to 5.

Build and run the tests at any point with:

```
g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined fd.cpp fd_test.cpp -o fd_test && ./fd_test
```

1. **TODO 1: ownership.** Write the constructor, destructor, `get`, `valid`, `release` and `reset`. `open_count_` must always equal the number of `Fd` objects that currently own a descriptor, so every function that changes ownership has to update it. Write `reset` first and think about `reset(get())`; then the destructor can be a single call.
2. **TODO 2: `open_read` and `open_write`.** Call `::open` with the flags in the header. On failure, throw `std::system_error(errno, std::generic_category(), path)`. Return the new object the way lesson section 5.4 says.
3. **TODO 3: `read_all`.** Loop on `::read` into a local buffer (4096 bytes is fine), appending to a `std::string`, until it returns 0. Handle `EINTR` (try again) and every other error (throw, message `"read"`). An empty `Fd` throws `std::logic_error`.
4. **TODO 4: `write_all`.** Loop on `::write` until every byte is written: `write` may write only part of what you ask, and returns how much it did. Same error rules, message `"write"`. (`std::string_view::remove_prefix` is handy here.)

**Goal for Part A:** `All Fd tests passed`, zero warnings, no sanitizer output. If `test_exception_closes` fails, your destructor isn't closing. If `open_count` tests fail, one of your functions forgets to count.

### Part B: `AtomicFile`, designed by you (`atomic_file.hpp`, `atomic_file.cpp`)

**TODO 5.** This class is yours from scratch: the header, the members, the definitions. Here's what it must do. `atomic_file_test.cpp` uses every part of it, so read that file as part of the spec.

An `AtomicFile` replaces the file at a given path with new contents, all at once or not at all:

- **Constructing** `AtomicFile file{path};` opens (creating or truncating) the temp file `path + ".tmp"` for writing. If that fails, the constructor throws the `std::system_error` from `Fd::open_write`, so `what()` names the `.tmp` path.
- **`file.write(data)`** (`data` is a `std::string_view`) appends bytes to the temp file. It throws `std::logic_error` if called after a successful `commit()`.
- **`file.commit()`** closes the temp file, then renames it over `path` with `std::rename` (from `<cstdio>`; it returns non-zero and sets `errno` on failure). On failure it throws `std::system_error` (any message you like, as long as it says what failed). After a successful commit, the new contents are at `path` and the `.tmp` name is gone. Calling `commit()` a second time throws `std::logic_error`.
- **Destroying** an `AtomicFile` that was never successfully committed closes the temp file and deletes it (`::unlink` from `<unistd.h>`), so the file at `path` is untouched. This must work when the destruction happens because of an exception. Ignore errors here.
- **`path()`**, **`temp_path()`** return the two paths. **`committed()`** says whether `commit()` has succeeded. All three must work on a `const AtomicFile`.
- A `std::string` must not silently convert to an `AtomicFile`, and copying one must not compile. (The test checks both with `static_assert`.)

Decisions you make, and should be able to defend (written question 5 asks about two of them): which members, in which **order** (remember topic 5's `-Wreorder` bug: one member's initializer will use another), which functions are `const` and/or `noexcept`, and whether you need a destructor, copy operations, or anything else from section 4.

```
g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined fd.cpp atomic_file.cpp atomic_file_test.cpp -o atomic_file_test && ./atomic_file_test
```

**Goal for Part B:** `All AtomicFile tests passed`, zero warnings, no sanitizer output. My version of the class is about 25 lines of header and 30 of source. If yours is much longer, something is probably doing more than it needs to.

### Part C: parsing, config, and `main`'s error handling

5. **TODO 6: `parse_long`** in `parse.cpp`. Use `std::from_chars`, and return `std::nullopt` for every bad case in `parse.hpp`'s comment. Remember topic 3: `from_chars` stops at the first character it can't use, so you must check that it used **all** of them.
6. **TODO 7: `to_lower`** has a planted bug, and `parse_test` shows it. Fix it, then answer written question 2 before you move on.

   ```
   g++ -std=c++20 -Wall -Wextra -g -fsanitize=address,undefined parse.cpp parse_test.cpp -o parse_test && ./parse_test
   ```

7. **TODO 8: `load_config`** in `config.cpp`, to the spec above. Some advice: keep a `bool` per key for "seen already"; throw at the first problem; make a small `static` helper for "parse a whole number in a range", since you need it twice and `parse_long` gives you a `long`. Watch your views: `key` from `to_lower` is a new `std::string`, but `value` can stay a view into the file's text, as long as that text is alive while you use it.
8. **TODO 9: `main`'s two catch blocks** in `main.cpp` have two planted bugs. g++ warns about both. Fix them so the output matches the formats above.

Now the whole program builds. Run `sh run_tests.sh`.

**Goal for Part C:** `parse_test` passes, and the config scenarios pass: `04-bad-port`, `05-missing-key`, `06-unknown-key`, `07-duplicate-key`, `12-no-equals`, `13-empty-value`, `14-bad-max-keys`. The others need Part D.

### Part D: the snapshot pipeline (`snapshot.cpp`)

9. **TODO 10: rewrite `read_text_file`** with `Fd`. First find every way out of the original that leaks the descriptor (written question 1). Then rewrite it. Keep its error messages from `snapshot.hpp` exactly: an open failure is `Fd::open_read`'s message, but a read failure must say `PATH: read: reason`, and `Fd::read_all` only says `read: reason`. So catch the `std::system_error` from `read_all` and throw a **new** one with the same `code()` and the message `path + ": read"`. (`std::system_error(e.code(), message)` is the constructor for that.)
10. **TODO 11: `read_if_exists`.** Lesson section 8.5. Only "no such file or directory" becomes `std::nullopt`. Everything else goes up unchanged.
11. **TODO 12: `load_snapshot`.** Returns how many keys were loaded, or `std::nullopt` for a missing file.
12. **TODO 13: `replay_journal` has two planted lifetime bugs.** Both are views that outlive their characters. ASan finds the first one on the very first journal line of `01-basic`. Fix it, rerun, and ASan finds the second. Fix them without changing what the function prints. (The second one also makes `09-store-full` print the wrong thing **without** any ASan error at all. Written question 4 asks why.)
13. **TODO 14: `write_snapshot`** with your `AtomicFile`. Short. Think about what happens if `write` throws halfway: which destructor cleans up, and what is on disk afterwards?

**Goal for Part D:** `sh run_tests.sh` prints `14 passed, 0 failed`, zero warnings, no sanitizer output. Then go back to `read_text_file`, `read_if_exists` and `write_snapshot`, and check you can't find a path out of them that leaks anything or leaves a `.tmp` file.

## Written questions

Put them in `ANSWERS.md`. Five short ones, all aimed at weak spots. Two or three sentences each is enough.

1. **The leak (TODO 10).** Name the ways out of the original `read_text_file` that leak the descriptor (there are two; one isn't a `throw` you can see in that function). Which destructor saves you in your `Fd` version?
2. **auto and const (TODO 7).** What did `for (auto c : out)` actually change? If someone instead wrote `for (auto& c : s)` on the `std::string_view` parameter, what exact type is `c`, and does it compile?
3. **cin (`cin_fail.cpp`).** Write down your prediction for the four runs at the top of the file, then run them. In one sentence each: why is `n` 0 after `1 2 x 4` but 3 after `1 2 3`, and why does `1 2 3` in `throw` mode throw at all?
4. **The lifetime bugs (TODO 13).** For each of the two bugs, which object owned the characters, and when did they die or get overwritten? Why did `09-store-full` print the wrong thing with no ASan error? (Topic 3: where does a short string keep its characters?)
5. **AtomicFile (TODO 5).** What order are your members in, and why is that order required? If `write` throws halfway through `write_snapshot`, which destructor cleans up, and what's on disk afterwards?

`unwind.cpp` is a no-write-up experiment: predict its output, run it, and ask me if anything surprised you. Also try `./unwind uncaught` once.

## Extra (optional)

- **Rule of three for real.** Copy your topic 5 `LineBuffer` into a scratch folder. Replace the two `= delete` lines with a working copy constructor and copy assignment operator (lesson 4.3), then write a short test: copy a buffer, append to the copy, check the original didn't change, and assign a buffer to itself. Run it under ASan.
- **`std::expected`.** Do the task in `expected_bonus.cpp` (needs `-std=c++23`). Then write two sentences on whether `parse_long` would be better as `std::expected<long, std::string>`, and what the config error messages would gain.
- **fsync.** Read `man 2 fsync` and `man 2 rename`. Where exactly in `commit()` would an `fsync` call go so that, after a power cut, the snapshot is either the complete old one or the complete new one? (Strictly, the folder needs an `fsync` too. Why?)

## What to send back

Paste into the thread: `fd.cpp`, your `atomic_file.hpp` and `atomic_file.cpp`, `parse.cpp` (just `to_lower` and `parse_long`), `config.cpp`, your fixed `main` function, `snapshot.cpp`, `ANSWERS.md`, and the output of `sh run_tests.sh` plus the three unit tests. Parts A and B can come back first on their own: those two classes are the heart of the topic, and it's worth getting them reviewed before you build on them.
