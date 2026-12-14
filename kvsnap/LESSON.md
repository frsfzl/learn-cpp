# Topic 6: RAII, exceptions, and error handling

This topic has two halves that turn out to be one idea.

The first half is **RAII**: tying every resource (heap memory, a file, a socket, a lock) to an object whose destructor gives it back. You've already been doing this without the name: `std::string`, `std::vector` and your `LineBuffer` all work this way. This topic makes it a deliberate technique, and finishes the copy story that topic 5 started.

The second half is **error handling**: exceptions (`throw`, `try`, `catch`), what the standard library throws, and the two non-exception tools `std::optional` and `std::expected`.

They belong together because exceptions are only safe in a program whose resources are all owned by objects. When an exception flies out of a function, nothing after the `throw` runs, so a hand-written `close(fd)` at the bottom never happens. Destructors do run. RAII is what makes exceptions usable, and exceptions are the reason RAII matters so much.

**How this builds toward your server:** the `Fd` class in the exercise is the exact class your server will wrap every socket in. `socket()`, `accept()` and `open()` all return a plain `int`, and a server that forgets to `close()` one on an error path leaks a descriptor per bad client until it hits the limit (usually 1024) and stops accepting anyone. The `AtomicFile` class you design is how a real key-value server saves its data to disk without ever leaving a half-written file. The error-handling rules in section 12 decide how your server reacts to a bad config file (stop) versus a bad client command (reply with an error and carry on).

---

## 1. The C problem: cleanup on every path

Here is a C function you could have written in your C class. It opens a file, allocates a buffer, reads into it, and parses something:

```c
int load(const char *path, struct result *out) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        return -1;
    }

    char *buf = malloc(4096);
    if (buf == NULL) {
        close(fd);              // must remember this
        return -1;
    }

    ssize_t n = read(fd, buf, 4096);
    if (n < 0) {
        free(buf);              // and these two
        close(fd);
        return -1;
    }

    if (parse(buf, n, out) != 0) {
        free(buf);              // and these two again
        close(fd);
        return -1;
    }

    free(buf);
    close(fd);
    return 0;
}
```

Every exit has to release exactly the things acquired before it, in the right combination. Add a third resource and every later exit grows another line. Forget one and nothing tells you: the program works, it just leaks a descriptor each time that path runs.

The usual C fix is `goto cleanup`:

```c
int load(const char *path, struct result *out) {
    int result = -1;
    char *buf = NULL;
    int fd = open(path, O_RDONLY);
    if (fd < 0) goto cleanup;
    buf = malloc(4096);
    if (buf == NULL) goto cleanup;
    /* ... */
    result = 0;
cleanup:
    free(buf);                  // free(NULL) is fine
    if (fd >= 0) close(fd);
    return result;
}
```

Better, but still a discipline you have to follow by hand, in every function, forever.

**Java** solves the same problem with `try`/`finally`, and later `try (var in = new FileInputStream(path)) { ... }` (try-with-resources), which calls `close()` automatically at the end of the block. Java needs that special syntax because Java objects have no destructors: the garbage collector frees memory whenever it likes, so there's no moment you can attach "close the file" to.

C++ objects do have that moment. A local object's destructor runs at the closing `}` of its block, on every way out of that block: falling off the end, `return`, `break`, `continue`, and (new in this topic) an exception passing through. So in C++ you attach the cleanup to an object once, in its destructor, and every function that uses the object gets correct cleanup for free.

---

## 2. RAII: the idea

**RAII** stands for "Resource Acquisition Is Initialization". It's a famously bad name. A clearer one is **"every resource is owned by an object, and the object's destructor releases it."**

The pattern has three parts:

1. **Acquire in the constructor** (or hand an already-acquired resource to the constructor). If acquiring fails, the constructor throws, so an object that exists always holds a valid resource (or is clearly empty).
2. **Release in the destructor.** Always, unconditionally, without throwing.
3. **Decide what copying means** (section 4), because the default copy is almost always wrong for an owner.

Here's the C function again, with RAII. Assume `Fd` is the exercise's file-descriptor class and `std::vector<char>` owns the buffer:

```cpp
Result load(const std::string& path) {
    Fd file = Fd::open_read(path);       // throws if it can't open
    std::vector<char> buf(4096);         // throws std::bad_alloc if no memory

    ssize_t n = ::read(file.get(), buf.data(), buf.size());
    if (n < 0) {
        throw std::system_error(errno, std::generic_category(), "read");
    }
    return parse(buf.data(), n);         // parse may throw too
}                                        // buf freed, then file closed. On every path.
```

There is no cleanup code at all. Whatever happens (normal return, the `read` error, `parse` throwing, even `std::bad_alloc` from the vector), the destructors of `buf` and `file` run, in reverse order, on the way out.

### 2.1 Ownership

The word that makes RAII click is **ownership**. An object **owns** a resource if it is responsible for releasing it. Every resource should have exactly one owner at a time.

You've seen ownership before, in topic 3: a `std::string` owns its characters, a `std::string_view` only points at someone else's. Topic 5 question 5 asked "which destructor frees each heap block". That is the ownership question. RAII just extends it from memory to everything:

| Resource | C acquire / release | C++ owner |
|---|---|---|
| heap memory | `malloc` / `free` | `std::string`, `std::vector`, (topic 8) `std::unique_ptr` |
| file descriptor, socket | `open`, `socket`, `accept` / `close` | the exercise's `Fd` |
| `FILE*` stream | `fopen` / `fclose` | `std::ifstream`, `std::ofstream` (or your own wrapper, section 3) |
| mutex lock | `pthread_mutex_lock` / `unlock` | `std::lock_guard` (topic 13) |
| a temporary file that should vanish on failure | `open` / `unlink` | the exercise's `AtomicFile` |

Notice the last row: a "resource" doesn't have to be something the OS hands out. It's anything that must be undone later. "I created a temp file, and unless I finish, it must be deleted" is a resource.

### 2.2 You already use RAII every day

```cpp
void f() {
    std::string name = "faris";          // heap memory if long enough
    std::vector<int> v(1000);            // heap memory
    if (v.size() > 10) {
        return;                          // both freed here
    }
    // ...
}                                        // or here
```

You never write `free` for these. That's RAII. What's new now is writing your own owners for things the standard library doesn't cover, like file descriptors.

---

## 3. Writing an RAII class, step by step

Let's wrap a C `FILE*`, since you know `fopen`/`fclose` well. (In real C++ you'd use `std::ifstream`; this is for learning.)

### 3.1 First version

```cpp
#include <cstdio>
#include <stdexcept>
#include <string>

class File {
public:
    File(const std::string& path, const char* mode)
        : fp_(std::fopen(path.c_str(), mode)) {
        if (fp_ == nullptr) {
            throw std::runtime_error("cannot open " + path);
        }
    }

    ~File() {
        std::fclose(fp_);
    }

    std::FILE* get() const {
        return fp_;
    }

private:
    std::FILE* fp_;
};
```

Use:

```cpp
void print_first_line(const std::string& path) {
    File f{path, "r"};                   // opened
    char line[256];
    if (std::fgets(line, sizeof line, f.get()) != nullptr) {
        std::fputs(line, stdout);
    }
}                                        // closed, always
```

Two important details:

- **The constructor throws if opening fails.** That means a `File` object can never exist with a null `fp_`. That's the class's **invariant** (topic 5): "`fp_` is a valid open stream". Because the invariant always holds, the destructor can call `fclose` without checking.
- **The destructor doesn't check `fclose`'s return value**, because there's nothing useful it could do with a failure (section 9.1 explains why it must not throw). Classes that care, like `AtomicFile`, offer an explicit function (`commit()`) that does the risky final step and *can* throw, and leave only the harmless part to the destructor.

### 3.2 This version has a bug: copying

```cpp
File a{"notes.txt", "r"};
File b = a;          // compiles!
```

The compiler-generated copy constructor copies `fp_`, the pointer. Now `a` and `b` both think they own the same `FILE`, and both destructors call `fclose` on it. That's the double free from topic 5, section 9.2, with a file instead of memory. Section 4 is about this.

### 3.3 Owning nothing: the empty state

For `File` we made "always valid" the invariant. For a descriptor class it's often more useful to allow an **empty** state: an object that currently owns nothing. Then:

- the default constructor can make an empty one (useful as a class member that gets its value later),
- you can give up ownership (`release()`) and the object becomes empty,
- the destructor checks: "if I own something, release it".

For file descriptors the natural empty value is `-1`, since no valid descriptor is negative. That's what the exercise's `Fd` does:

```cpp
class Fd {
public:
    Fd() noexcept = default;             // owns nothing: fd_ is -1
    explicit Fd(int fd) noexcept;        // takes ownership of fd
    ~Fd();                               // closes fd_ if it's >= 0
    // ...
private:
    int fd_ = -1;
};
```

`= default` on the default constructor means "the compiler's version is fine". Together with the default member initializer `fd_ = -1`, it makes an empty `Fd`.

Why is `Fd(int)` **explicit**? Topic 5, section 6.5: a one-argument constructor is an implicit conversion unless you say otherwise. Without `explicit`, `Fd f = 3;` would compile and silently make `f` the owner of descriptor 3, which it will close later. Taking ownership of something is a big deal and should be visible in the code: `Fd f{3};`.

### 3.4 release and reset

Two member functions show up on nearly every owner class (`std::unique_ptr` in topic 8 has exactly these):

- **`release()`**: "stop owning this, give it back to me, don't close it". Returns the raw handle and leaves the object empty. Use it when you hand the resource to something else that will close it.
- **`reset(new_handle)`**: "close what you own now, and own this instead". `reset()` with no argument just closes and becomes empty.

```cpp
Fd f{::open("a.txt", O_RDONLY)};
int raw = f.release();     // f is empty now; you must close raw yourself
::close(raw);

Fd g{::open("a.txt", O_RDONLY)};
g.reset(::open("b.txt", O_RDONLY));   // a.txt's descriptor closed, g owns b.txt's
g.reset();                             // b.txt's descriptor closed, g is empty
```

One trap in `reset`: what if someone calls `g.reset(g.get())`? A naive version closes the descriptor, then stores the now-closed number. The exercise requires you to handle it.

### 3.5 One class, one resource

Notice that `File` and `Fd` each own **exactly one** thing. That's deliberate, and section 7.4 shows why it matters: a class that acquires two raw resources in its constructor can leak the first one if acquiring the second throws. A class that needs two resources should have two owner **members** instead.

---

## 4. Copying an owner: the rule of three

Topic 5 deleted the copy operations and promised this section. Here's the whole story.

### 4.1 The three special functions

If a class needs a hand-written destructor, it almost certainly needs to say something about the two copy operations as well:

1. the **destructor** `~T()`
2. the **copy constructor** `T(const T& other)`: makes a new object as a copy of `other` (`T b = a;`, `T b{a};`, passing by value, returning a named local in some cases)
3. the **copy assignment operator** `T& operator=(const T& other)`: overwrites an **existing** object with a copy of `other` (`b = a;` where `b` already exists)

That's the **rule of three**: if you write one of them, you need to think about all three. The reason is the one you just saw: a hand-written destructor means the class owns something, and the compiler-generated copies don't know that. They copy members one by one, so they copy the handle and not the thing it points to.

You have three honest choices.

### 4.2 Choice 1: forbid copying

```cpp
class Fd {
public:
    Fd(const Fd&) = delete;
    Fd& operator=(const Fd&) = delete;
};
```

Right for anything where "a second independent copy" makes no sense or is expensive: a socket, a lock, a running thread, a temp file. It's what `Fd`, `AtomicFile`, `LineBuffer` and `Session` do.

(A file descriptor *could* be duplicated with `dup()`, which gives a second descriptor for the same open file. Think about why `Fd` still shouldn't do that in its copy constructor.)

### 4.3 Choice 2: deep copy

For something that *is* a value, like a buffer or a container, a copy should be a full independent copy: new memory, same contents. That's what `std::string` and `std::vector` do.

Here's the topic 5 `IntStack` made copyable:

```cpp
class IntStack {
public:
    explicit IntStack(std::size_t capacity)
        : data_(new int[capacity]), size_(0), capacity_(capacity) {}

    ~IntStack() {
        delete[] data_;
    }

    // Copy constructor: a brand-new object. Allocate our own array, copy the elements.
    IntStack(const IntStack& other)
        : data_(new int[other.capacity_]), size_(other.size_), capacity_(other.capacity_) {
        for (std::size_t i = 0; i < size_; ++i) {
            data_[i] = other.data_[i];
        }
    }

    // Copy assignment: *this already exists and already owns an array.
    IntStack& operator=(const IntStack& other) {
        if (this == &other) {
            return *this;                         // a = a; must not free our own array
        }
        int* fresh = new int[other.capacity_];   // 1. get the new memory first
        for (std::size_t i = 0; i < other.size_; ++i) {
            fresh[i] = other.data_[i];
        }
        delete[] data_;                           // 2. only then free the old memory
        data_ = fresh;
        size_ = other.size_;
        capacity_ = other.capacity_;
        return *this;                             // lets you write a = b = c;
    }

    // ... push, size, etc.

private:
    int* data_;
    std::size_t size_;
    std::size_t capacity_;
};
```

Memory picture after `IntStack b = a;`:

```
   a: data_ ------> [ 1 | 2 | ? | ? ]     a's own array
      size_ 2
      cap_  4

   b: data_ ------> [ 1 | 2 | ? | ? ]     b's own array (a separate new[])
      size_ 2
      cap_  4
```

Each destructor frees its own array. No double free.

Three things to notice in `operator=`:

- **Self-assignment** (`a = a;`, or more often `v[i] = v[j]` where `i == j`): without the check, the "free old" step would free `other`'s array too, since it's the same array.
- **Order: allocate first, free second.** `new` can throw `std::bad_alloc`. If we freed the old array first and then `new` threw, the object would be left holding a dangling pointer, and its destructor would free it a second time. Doing the risky step first means that if it throws, the object is untouched. That's the **strong exception guarantee** (section 9.3). This "do everything that can fail into a temporary, then commit with operations that can't fail" shape is exactly what `AtomicFile` does with files.
- **It returns `*this` by reference.** Every assignment operator does, by convention.

### 4.4 Choice 3: the rule of zero (the best choice when it fits)

Look at a class like the exercise's `KvStore`:

```cpp
class KvStore {
    // ...
private:
    std::vector<Entry> entries_;
    std::size_t max_keys_;
};
```

It owns heap memory, but it doesn't have a destructor, a copy constructor or a copy assignment operator, and copying it works perfectly. Why? Because its members are owners themselves. The compiler-generated copy copies each member, and copying a `std::vector` is a deep copy. The generated destructor destroys each member, and the vector frees its memory.

That's the **rule of zero**: if every member manages itself, write **none** of the special functions. Most of your classes should look like this. Only small, dedicated owner classes (`Fd`, `LineBuffer`, `IntStack`) should ever touch a raw resource, and everything else is built out of them.

The exercise's `AtomicFile` is a good example of a class in between: it contains an `Fd`, so the descriptor closes itself, but it also has its own job on destruction (delete the temp file), so it still needs a destructor, and you'll have to think about copying.

### 4.5 A preview of the rule of five

There are two more special functions, the **move constructor** and **move assignment**, which "steal" the resource from an object that's about to die instead of copying it. Together with the three above they make the **rule of five**. They're topic 9. For this topic: a class with deleted copy operations, like `Fd`, also has no move operations, and that's fine for everything the exercise does. Section 5.4 shows the one place you'll notice.

---

## 5. Small but important details for owner classes

### 5.1 The destructor of an owner must cope with the empty state

```cpp
Fd::~Fd() {
    if (fd_ >= 0) {
        ::close(fd_);
    }
}
```

`close(-1)` would just fail with `EBADF`, but writing the check makes the invariant visible, and for heap pointers you'd check for `nullptr` (well, `delete nullptr` is actually safe too, just like `free(NULL)`).

### 5.2 The :: prefix

Inside a class with a member function called `read`, writing `read(fd_, buf, n)` could find the member instead of the POSIX function. Writing `::read(...)` means "the `read` in the global namespace", which is where the C library functions live. It's also a signal to the reader: "this is the raw system call".

### 5.3 static counters for testing

The exercise's `Fd` keeps a static `open_count_`, like `LineBuffer::live_` in topic 5. Tests use it to prove that every descriptor got closed, including when an exception was thrown. Real code wouldn't need it, but it's a cheap and convincing way to test RAII.

### 5.4 Returning a non-copyable object from a function

`Fd::open_read` is a **static** member function that creates an `Fd` and returns it by value. A static member function belongs to the class, not to an object (topic 5, section 10): you call it as `Fd::open_read("x")`. This is called a **factory function**, and it exists so that "open, and throw if it fails" has one obvious place to live.

But how can you return an `Fd` by value if `Fd` can't be copied? There are two ways to write it, and only one compiles:

```cpp
Fd Fd::open_read(const std::string& path) {
    int fd = ::open(path.c_str(), O_RDONLY);
    if (fd < 0) {
        throw std::system_error(errno, std::generic_category(), path);
    }
    return Fd{fd};          // OK
}
```

```cpp
    Fd result{fd};
    return result;          // error: use of deleted function 'Fd::Fd(const Fd&)'
```

The difference: `Fd{fd}` in a `return` statement is a temporary (in standard terms, a **prvalue**: a value that doesn't have a name yet). Since C++17, the language **guarantees** that returning a prvalue builds the object directly in the caller's variable. There's no copy, not even in theory, so the copy constructor doesn't need to exist. This is called **guaranteed copy elision**.

`result` is a named local variable. Returning it means moving or copying it out to the caller. Compilers usually skip that too (it's called NRVO), but it's an optimization, not a guarantee, so the language still requires a usable copy or move constructor. `Fd` has neither, so it's an error.

Same rule on the receiving side:

```cpp
Fd a = Fd::open_read("x.txt");   // OK: initialized straight from a prvalue
Fd b = a;                        // error: copy
```

And for members, in an initializer list:

```cpp
SomeClass::SomeClass(const std::string& path) : file_(Fd::open_read(path)) {}   // OK
```

Topic 9 adds a move constructor to `Fd`, and then both forms work. Until then, return owners as `return Fd{...};`.

---

## 6. Exceptions: the basics

### 6.1 Compared with C error codes

In C, a function reports failure through its return value (`-1`, `NULL`) plus `errno`, and every caller has to check and pass it up:

```c
if (load(path, &r) != 0) {
    return -1;      // and my caller checks me, and so on up
}
```

An **exception** is a different channel. A function that can't do its job **throws** an object describing the problem. That object travels up the call stack, skipping all the normal code, until it reaches a `catch` block that wants it. Every function in between is exited, and their local objects are destroyed on the way (section 7).

```cpp
#include <iostream>
#include <stdexcept>
#include <string>

int parse_percent(const std::string& text) {
    int value = std::stoi(text);                 // throws if text isn't a number
    if (value < 0 || value > 100) {
        throw std::out_of_range("percent must be 0 to 100: " + text);
    }
    return value;
}

int main() {
    try {
        int p = parse_percent("250");
        std::cout << "got " << p << '\n';        // skipped: the throw jumps past it
    } catch (const std::out_of_range& e) {
        std::cout << "bad input: " << e.what() << '\n';
    }
    std::cout << "carrying on\n";
}
```

Output:

```
bad input: percent must be 0 to 100: 250
carrying on
```

The pieces:

- **`throw expression;`** creates an exception object and starts the search for a handler. The function stops right there.
- **`try { ... }`** marks a block whose exceptions you want to handle.
- **`catch (const SomeType& e) { ... }`** handles exceptions of type `SomeType` (or anything derived from it, section 6.3) thrown anywhere inside the `try` block, including deep inside functions it called. After the `catch` block finishes, the program continues **after the whole try/catch**, not back where the throw happened.
- **`e.what()`** returns the message, as a `const char*`.

The middle functions don't need any code at all. If `main` called `a()`, which called `b()`, which called `parse_percent`, the exception would pass straight through `b` and `a`, and only `main` would mention it. That's the big win over error codes: the code between "where it went wrong" and "who can deal with it" stays clean.

### 6.2 Compared with Java

Mostly familiar, with these differences:

| | Java | C++ |
|---|---|---|
| What can be thrown | only `Throwable` subclasses | any type at all (even `int`), but always throw something derived from `std::exception` |
| How to catch | `catch (IOException e)` (a reference, always) | `catch (const std::exception& e)`: you must write the `&` yourself (section 6.4) |
| Checked exceptions | yes, `throws` clauses enforced | no. Any function may throw anything, except ones marked `noexcept` (section 9) |
| `finally` | yes | no. Destructors do that job (RAII) |
| Throw with `new` | `throw new X(...)` | `throw X(...)`, never `new` (that would throw a pointer) |
| Stack trace in the exception | yes | no. `what()` is just a message (C++23 adds `std::stacktrace`, separately) |
| Uncaught exception | thread dies with a stack trace | the whole program is killed by `std::terminate` (section 7.3) |

### 6.3 The standard exception types

The standard library's exceptions form a family tree. All of them are kinds of `std::exception`, so `catch (const std::exception& e)` catches every one of them:

```
std::exception                       <exception>
├── std::logic_error                 <stdexcept>   "the programmer made a mistake"
│   ├── std::invalid_argument            e.g. std::stoi("abc")
│   ├── std::out_of_range                e.g. vec.at(99), str.substr(99)
│   └── std::length_error                e.g. asking a vector for more than max_size()
├── std::runtime_error               <stdexcept>   "something outside the program went wrong"
│   ├── std::range_error, std::overflow_error, ...
│   └── std::system_error            <system_error>  an OS error with an error code (errno)
│       └── std::ios_base::failure       stream errors, if you switch them on (section 8.4)
├── std::bad_alloc                   <new>         new couldn't get memory
└── std::bad_optional_access         <optional>    .value() on an empty optional
```

"Is a kind of" is inheritance, which is topic 7. For now all you need is this one rule: **a `catch` for a type also catches every type below it in the tree.** `catch (const std::runtime_error&)` catches a `std::system_error`. `catch (const std::logic_error&)` does not.

When you throw your own, pick the closest standard type, or make your own type (section 7.5).

### 6.4 Always catch by const reference

```cpp
catch (const std::exception& e)     // right
catch (std::exception e)            // wrong: g++ -Wall warns "catching polymorphic type by value"
```

Catching by value **copies** the exception into a variable of the type you named. If what was thrown was a `std::system_error`, and you named `std::exception`, only the `std::exception` part of it is copied. The extra parts (the error code, the real message) are sliced off. Then `e.what()` doesn't return your message at all, just a generic string like `"std::exception"`. This is called **slicing**. Topic 7 explains why it happens; for now the rule is simple: `const&`, always. Java programmers never see this because Java always uses references.

### 6.5 Catch order: first match wins

When an exception arrives at a list of `catch` blocks, they're tried **top to bottom**, and the **first** one that matches handles it. So specific types must come before general ones:

```cpp
try {
    run();
} catch (const std::system_error& e) {     // specific first
    std::cerr << e.what() << " (errno " << e.code().value() << ")\n";
} catch (const std::exception& e) {        // then the general case
    std::cerr << e.what() << '\n';
}
```

Swap the two and the `system_error` handler can never run, because `std::exception` already matches every `system_error`. g++ warns about that: `exception of type 'std::system_error' will be caught by earlier handler`. This is not like `if`/`else if` ordering by preference: it's purely "first match", and the compiler won't reorder for you.

### 6.6 catch (...) and rethrowing

`catch (...)` catches anything at all, including non-`std::exception` things. You can't see what it was. It's mostly used for "clean up, then pass it on".

Inside any `catch` block, a bare **`throw;`** rethrows the **same** exception object, unchanged, to the next handler up:

```cpp
try {
    something();
} catch (const std::system_error& e) {
    if (e.code() == std::errc::no_such_file_or_directory) {
        // handled: carry on
    } else {
        throw;          // not ours: send the original up, untouched
    }
}
```

Write `throw;`, not `throw e;`. `throw e;` throws a **copy** of `e` with the type you named in the `catch`, which has the same slicing problem as section 6.4.

### 6.7 std::system_error and errno

POSIX functions report errors with `-1` and `errno`. `std::system_error` is the standard way to turn that into an exception:

```cpp
#include <cerrno>
#include <system_error>

int fd = ::open(path.c_str(), O_RDONLY);
if (fd < 0) {
    throw std::system_error(errno, std::generic_category(), path);
}
```

The three arguments: the error number, its **category** (`std::generic_category()` means "these are standard `errno` values"), and your own text. In libstdc++, `what()` is your text, a colon, and the system's description, for example:

```
notes.txt: No such file or directory
```

That's the same text `perror(path)` would print in C.

To find out **which** error it was, compare `e.code()` with a value from the `std::errc` list, which has readable names for the `errno` constants:

```cpp
catch (const std::system_error& e) {
    if (e.code() == std::errc::no_such_file_or_directory) { ... }   // ENOENT
    if (e.code() == std::errc::is_a_directory) { ... }              // EISDIR
    int raw = e.code().value();                                     // the plain errno number
}
```

Read `errno` **immediately** after the failing call, in the same expression. Any other library call in between (even printing) is allowed to change it.

---

## 7. What happens when an exception is thrown: stack unwinding

### 7.1 Step by step

When a `throw` runs, the program:

1. creates the exception object (in a special place the runtime manages, not in your stack frame, so it survives the trip),
2. looks for a matching `catch`, starting in the current function and going outward through the callers,
3. **unwinds the stack**: every function between the `throw` and the matching `catch` is exited, and all of their fully constructed local objects are destroyed, in reverse order of construction, just as if each function had returned,
4. runs the `catch` block,
5. destroys the exception object at the end of the `catch` block (unless it was rethrown),
6. continues after the try/catch.

```cpp
void c() {
    std::string s3 = "c's string";
    throw std::runtime_error("boom");
    std::cout << "never printed\n";
}

void b() {
    std::vector<int> v(100);
    c();
    std::cout << "never printed either\n";
}

void a() {
    try {
        std::string s1 = "a's string";
        b();
    } catch (const std::runtime_error& e) {
        std::cout << "caught " << e.what() << '\n';
    }
}
```

When `c` throws: `s3` is destroyed (c's frame unwinds), then `v` (b's frame), then `s1` (the `try` block in `a`), and then the `catch` runs. No leak, though neither `b` nor `c` contain any error-handling code.

That's the whole connection between the two halves of this topic. Unwinding runs **destructors**. It doesn't run the `close(fd)` you wrote at the bottom of the function. So:

> In code where exceptions can happen (which is all C++ code that uses `new`, `std::string`, `std::vector`, ...), any resource that isn't owned by an object is a leak waiting to happen.

The exercise's `read_text_file` (TODO 10) is a function written the C way. It's correct when nothing goes wrong, and it leaks on the paths where something throws.

### 7.2 Partial work is not undone

Unwinding destroys objects. It does **not** undo other effects. If a function has already printed a line, written half a file, or changed a global, those stay. That's why the exercise writes the new snapshot through `AtomicFile`: if anything throws halfway, the destructor deletes the half-written temp file, and the old snapshot was never touched. You'll also see in `tests/09-store-full` that kvsnap prints some `changed` lines before it fails: printing can't be undone.

### 7.3 Nobody catches it: std::terminate

If an exception gets all the way out of `main` with no matching `catch`, the program calls `std::terminate()`, which by default prints something like

```
terminate called after throwing an instance of 'std::runtime_error'
  what():  boom
Aborted (core dumped)
```

and kills the process with `SIGABRT` (exit status 134). Whether the stack is unwound first is **up to the implementation**, and with g++ it usually isn't: no destructors run at all. That's one reason `main` in every program you write from now on should have a `try`/`catch (const std::exception&)` around its work. The exercise's `main` does.

### 7.4 A constructor that throws

This is the subtle one, and it's why section 3.5 says "one class, one resource".

**An object whose constructor throws never existed.** Its destructor will **not** run. But any **members** that were already fully constructed before the throw **are** destroyed, in reverse order.

```cpp
class Widget {
public:
    Widget() : first_("a"), second_("b") {
        throw std::runtime_error("no");      // ~Widget will NOT run
    }                                        // but second_ and first_ ARE destroyed
    ~Widget() { ... }
private:
    std::string first_;
    std::string second_;
};
```

Now look at a class that owns two raw resources directly:

```cpp
class Pair {
public:
    Pair(const char* a, const char* b)
        : fa_(std::fopen(a, "r")), fb_(std::fopen(b, "r")) {
        if (fa_ == nullptr || fb_ == nullptr) {
            throw std::runtime_error("open failed");    // leaks fa_ if only fb_ failed
        }
    }
    ~Pair() { std::fclose(fa_); std::fclose(fb_); }      // never runs: the object never existed
private:
    std::FILE* fa_;
    std::FILE* fb_;
};
```

If `a` opens and `b` doesn't, the constructor throws, `~Pair` doesn't run, and raw pointers have no destructors. `fa_` leaks.

Now with owner members:

```cpp
class Pair {
public:
    Pair(const std::string& a, const std::string& b) : fa_(a, "r"), fb_(b, "r") {}
private:
    File fa_;     // the File class from section 3
    File fb_;
};
```

If `fb_`'s constructor throws, `fa_` is already a fully constructed member, so **its** destructor runs and closes the file. No leak, and no code. And `Pair` doesn't need a destructor at all (rule of zero).

`unwind.cpp` in the exercise lets you watch this happen (a quick predict-then-run experiment).

### 7.5 Your own exception types

When the standard types don't say enough, make your own by building on `std::runtime_error`:

```cpp
#include <stdexcept>
#include <string>

class ParseError : public std::runtime_error {
public:
    ParseError(const std::string& file, int line, const std::string& message)
        : std::runtime_error(file + ":" + std::to_string(line) + ": " + message),
          line_(line) {}

    int line() const noexcept { return line_; }

private:
    int line_;
};
```

Treat this as a recipe until topic 7:

- `: public std::runtime_error` after the class name makes `ParseError` a kind of `std::runtime_error` (and so of `std::exception`). Any `catch (const std::exception&)` will catch it, and `what()` works.
- In the initializer list, `std::runtime_error(...)` passes the message up to the `runtime_error` part of the object, the same way you initialize a member. It has to come first.
- You can add your own members (`line_`) and accessors.

The exercise's `errors.hpp` and `store.hpp` have one each (`ParseError`, `StoreFull`).

---

## 8. What throws in the standard library

### 8.1 Checked and unchecked access

Many containers give you two ways to access an element: one that checks and throws, one that trusts you:

```cpp
std::vector<int> v{10, 20, 30};

v[5];          // no check: undefined behavior (ASan: heap-buffer-overflow)
v.at(5);       // checked: throws std::out_of_range
               //   what(): "vector::_M_range_check: __n (which is 5) >= this->size() (which is 3)"

std::string s = "hi";
s[10];         // undefined behavior
s.at(10);      // throws std::out_of_range
s.substr(10);  // throws std::out_of_range (start past the end)
s.substr(2);   // fine: "" (start == size is allowed)
```

`std::string_view` has the same `[]` / `at()` / `substr()` behavior. `std::array` too.

When to use which: `[]` when the index is guaranteed correct by the code around it (a `for` loop up to `size()`). `at()` when the index comes from outside (user input, a file) and an exception is the right reaction to a bad one. In the server, an index from a client should be checked with an `if` and answered with an error reply, not with `at()` (section 12).

### 8.2 new throws, malloc returns NULL

```cpp
int* p = new int[n];      // never returns nullptr. Throws std::bad_alloc if it fails.
if (p == nullptr) { }     // useless check
```

This is a real difference from C. Checking `new`'s result is dead code. Every `std::string`, `std::vector` and `std::to_string` call that allocates can throw `std::bad_alloc` the same way. On Linux this almost never happens in practice (the OS overcommits memory), but a huge size from a bad input can trigger it: `std::vector<char> v(n)` with `n` read from a corrupted file.

(`new (std::nothrow) int[n]` returns `nullptr` instead. You'll rarely see it outside embedded code.)

### 8.3 Text to number: stoi throws, from_chars doesn't

| | `std::stoi(s)`, `std::stol(s)` | `std::from_chars` (topic 3) |
|---|---|---|
| bad text (`"abc"`) | throws `std::invalid_argument` | `ec == std::errc::invalid_argument` |
| too big | throws `std::out_of_range` | `ec == std::errc::result_out_of_range` |
| trailing junk (`"42x"`) | **silently returns 42** | returns `ptr` pointing at `x`: you check it |
| leading spaces, `+` | accepted | rejected |
| needs a `std::string` | yes | no, works on any char range (views) |

`stoi` looks convenient, but quietly accepting `"42x"` is a bug in a protocol parser. In the exercise you write `parse_long` with `from_chars` and wrap the result in a `std::optional` (section 10), which gives you the strictness of `from_chars` with a nicer interface.

### 8.4 Streams don't throw (unless you ask)

`std::cin >> n` doesn't throw on bad input. It sets **failbit**, and from then on every `>>` does nothing until you call `clear()`. That's your weak spot from topics 1 to 4, so here it is once more, as a picture of the input buffer for the input `1 2 x 4\n`:

```
start:          [1][ ][2][ ][x][ ][4][\n]      flags: good
>> n  (n = 1):        [ ][2][ ][x][ ][4][\n]   flags: good
>> n  (n = 2):              [ ][x][ ][4][\n]   flags: good
>> n:  skips ' ', sees 'x', not a digit.
       Nothing is taken out.  [x][ ][4][\n]    flags: FAIL. n is set to 0.
>> n:  does nothing at all (failbit is set)    flags: FAIL
clear():                      [x][ ][4][\n]    flags: good. 'x' is still there!
>> word (a std::string):            [ ][4][\n] word = "x"
```

And at the real end of input (`1 2 3\n`, after reading 3): the next `>> n` skips the `\n`, finds end of file, and sets **eofbit and failbit**, without touching `n` at all. The check that does this (it's called the **sentry**) runs before any number parsing, so `n` keeps its old value, 3. Only when parsing actually starts and fails (`'x'`) is `n` set to 0.

You can ask a stream to throw instead:

```cpp
std::cin.exceptions(std::ios::failbit);   // throw std::ios_base::failure when failbit is set
```

It sounds attractive, but think about the normal end of input: that sets failbit too. So `while (std::cin >> n)` with exceptions switched on throws at the end of **perfectly good** input. That's why almost nobody uses stream exceptions for parsing. `cin_fail.cpp` (written question 4) lets you check all four combinations.

### 8.5 Catching one kind of error, passing on the rest

A common need: "a missing file is fine, any other error is not". You catch the general type, check the details, and either handle it or rethrow it:

```cpp
std::optional<std::string> read_config_if_present(const std::string& path) {
    try {
        return read_whole_file(path);
    } catch (const std::system_error& e) {
        if (e.code() == std::errc::no_such_file_or_directory) {
            return std::nullopt;                // expected: no file means "use defaults"
        }
        throw;                                  // permission denied, is a directory, ...: not ours
    }
}
```

This is TODO 11 in the exercise. Two details:

- Only catch what you can actually do something about. A `catch` that swallows everything (`catch (...) {}`) hides real bugs.
- `return` inside a `try` block is fine. The `try` block ends, its locals are destroyed, and the function returns normally.

---

## 9. noexcept and exception safety

### 9.1 Destructors must not throw

During stack unwinding the program is already handling one exception. If a destructor that runs during unwinding throws a **second** one, C++ has no way to handle two at once, and calls `std::terminate`. To make that rule easy to follow, **destructors are `noexcept` by default**: if an exception tries to leave a destructor, the program terminates on the spot, unwinding or not.

So a destructor:

- ignores errors from cleanup calls (`close`, `unlink`, `fclose`), or logs them,
- never calls something that might throw without catching it inside the destructor.

That's also why `AtomicFile` has a separate `commit()`: the important, can-fail step (the rename) happens in a normal function that can throw, and the destructor only does the harmless "delete the temp file if we didn't finish".

### 9.2 noexcept on other functions

You can mark any function `noexcept`:

```cpp
int get() const noexcept { return fd_; }
```

It's a promise that the function never throws. If it does anyway, `std::terminate` is called right there. It's useful for two reasons:

- **Documentation**: callers know they don't need to plan for failure.
- **Optimization**: some library code picks a faster path when an operation is `noexcept`. The famous case is `std::vector` growing: it will only **move** your elements into the new array (instead of copying them) if the move constructor is `noexcept`. That's topic 9.

Rule of thumb: mark simple getters, `release`, `reset` (when they can't fail), and swap-like functions `noexcept`. Don't mark anything that allocates memory or calls the OS and might fail.

### 9.3 Exception safety guarantees

When a function throws, what state does it leave things in? There are three standard levels:

| Guarantee | Meaning | Example |
|---|---|---|
| **No-throw** | It never fails. | destructors, `swap`, `Fd::release`, `Fd::get` |
| **Strong** | If it throws, it's as if it was never called: everything is exactly as before. "Commit or roll back." | `KvStore::set` (checks for room before changing anything), `IntStack::operator=` from 4.3, `std::vector::push_back` (usually), `AtomicFile` for files |
| **Basic** | If it throws, nothing leaks and every object is still valid (its invariants hold), but the contents may have changed. | a function that inserts 10 items and fails on the 6th: the first 5 are in |

Every function should give at least the basic guarantee. RAII gives you most of that for free: if every resource is owned, nothing can leak. The strong guarantee costs design work: do the risky parts into something temporary first, then commit with steps that can't fail. `AtomicFile` is that idea applied to a file: write everything into `snapshot.txt.tmp`, and only when it's all there, `rename()` it over the real file. `rename` within one filesystem is atomic: anyone looking sees either the whole old file or the whole new one, never half.

(A real database also calls `fsync()` before the rename, so the data is actually on the disk and not just in the OS's cache if the power goes out. kvsnap skips that.)

### 9.4 What exceptions cost

In g++ and clang, a `try` block that doesn't throw costs nothing at run time (this is called "zero-cost exceptions"). A throw that happens is slow, thousands of times slower than returning an error code, because the runtime has to search tables to unwind the stack. That's fine for rare errors and bad for anything that happens often, which leads straight to section 12.

Embedded code (you mentioned a Pico track later) often builds with `-fno-exceptions`, where `throw` is a compile error. There, `std::optional`, `std::expected` and error codes are the only tools. That's one more reason to know them well.

---

## 10. std::optional: a value, or nothing

### 10.1 The problem it solves

A function that looks something up might not find it. Your options in C were all a bit awkward:

```c
int find(const char *key);                     // returns -1 if missing: but what if -1 is a valid value?
int find(const char *key, int *out);           // returns 0/1, writes *out: an out-parameter
const char *find(const char *key);             // NULL if missing: only works for pointers
```

In Java you'd return `null` (for objects) or `Optional<Integer>`. C++17 has `std::optional<T>`: an object that either holds a `T` or holds nothing.

```cpp
#include <optional>

std::optional<int> find_port(std::string_view name) {
    if (name == "http") {
        return 80;                  // holds 80 (converts automatically)
    }
    if (name == "ssh") {
        return 22;
    }
    return std::nullopt;            // holds nothing
}
```

### 10.2 Using one

```cpp
std::optional<int> p = find_port("http");

if (p.has_value()) { ... }         // is there a value?
if (p) { ... }                     // same thing, shorter (explicit conversion to bool, topic 5)

int a = *p;                        // the value. Undefined behavior if empty! Like *ptr.
int b = p.value();                 // the value. Throws std::bad_optional_access if empty.
int c = p.value_or(8080);          // the value, or 8080 if empty. Returns a copy.

p = std::nullopt;                  // make it empty
p = 443;                           // give it a value
```

Very often you want "call it, and if there's a value, use it". There's a neat form of `if` for that, an **if with initializer**, which you saw in topic 3 with `from_chars`:

```cpp
if (auto port = find_port(name)) {
    std::cout << "port " << *port << '\n';
} else {
    std::cout << "unknown service\n";
}
// port doesn't exist here: its scope is the if and the else
```

`auto port = find_port(name)` makes `port` a `std::optional<int>`, and the condition tests it. The exercise's `KvStore::set` uses this exact form with `find_index`.

### 10.3 Memory: no heap, no pointer

An `std::optional<int>` is not a pointer to an `int` somewhere. It's the `int` itself plus a `bool`, side by side, inside the optional object:

```
std::optional<int> p = 80;
   p: [ value: 80 | has_value: true ]      sizeof(p) == 8 on x86-64 (4 + 1, padded)

std::optional<int> q;
   q: [ value: ?? | has_value: false ]     the int isn't constructed at all
```

Copying an optional copies the value. Destroying it destroys the value if there is one. No allocation, ever. That's a big difference from Java's `Optional`, which is an object on the heap that refers to another object on the heap.

### 10.4 optional vs a pointer

Before optional, C++ code used `const T*` and `nullptr` for "maybe a value" (topic 5's `KvStore::get` did). Rough rule:

- **Return `std::optional<T>`** when the function produces a new value (a parsed number, a computed result).
- **Return a pointer** (or, in topic 5's style, `const T*`) when you're pointing at an existing object that lives somewhere else and you want the caller to see that one, not a copy.

There's no `std::optional<T&>` in C++20 (C++26 adds it), so for "maybe a reference to something" you'd use a pointer.

### 10.5 optional<string_view>: a view is still a view

The exercise's `KvStore::get` returns `std::optional<std::string_view>`. It avoids copying the value, but the view inside the optional points **into the store's string**, exactly as in topics 3 and 4. Wrapping a view in an optional doesn't change its lifetime at all. If the store changes or moves that string, the view dangles:

```cpp
std::optional<std::string_view> v = store.get("motto");   // points into the stored string
store.set("motto", "a much longer value that needs a new heap allocation");
std::cout << *v;    // heap-use-after-free: the old characters were freed
```

`store.hpp` says so in a comment. `replay_journal` (TODO 13) ignores that comment. If you need the old value after changing the store, take a **copy**: a `std::string`, or a `std::optional<std::string>`.

---

## 11. std::expected: a value, or an explanation (C++23)

`std::optional` says "nothing" but not **why**. For a parser, "why" matters: empty input, not a number, or out of range? C++23 adds `std::expected<T, E>`: it holds either a `T` (success) or an `E` (the error).

```cpp
// needs -std=c++23 (g++ 12 or newer)
#include <expected>
#include <string>

std::expected<int, std::string> parse_percent(std::string_view text) {
    std::optional<long> n = parse_long(text);
    if (!n) {
        return std::unexpected("not a number: " + std::string{text});
    }
    if (*n < 0 || *n > 100) {
        return std::unexpected("out of range: " + std::to_string(*n));
    }
    return static_cast<int>(*n);
}

auto r = parse_percent("250");
if (r) {
    std::cout << "ok: " << *r << '\n';            // same * and if (r) as optional
} else {
    std::cout << "error: " << r.error() << '\n';  // the E
}
```

`std::unexpected(...)` wraps the error value so the compiler knows which side you mean (otherwise `return 5;` in an `expected<int, int>` would be ambiguous).

It's like Rust's `Result<T, E>`, if you've seen that. It's error codes done right: the error travels in the return value (cheap, visible in the function's type, works with `-fno-exceptions`), but it can't be ignored by accident, because you can't get at the value without checking.

The exercise is C++20, so it uses `std::optional`. `expected_bonus.cpp` is an optional task built with `-std=c++23`. Your g++ 16 supports it fully.

---

## 12. Choosing: exception, optional, expected, or error reply

You now have four ways to say "that didn't work". The question to ask is: **how normal is this failure, and who can do something about it?**

| Situation | Tool | Why |
|---|---|---|
| A lookup that may legitimately miss (`GET` of a missing key, a missing optional file) | `std::optional` (or a pointer) | Not an error at all. Missing is a normal answer. |
| Parsing input where the caller needs to know what was wrong | `std::expected`, or an optional plus a separate message | Failure is common, so it should be cheap and in plain sight. |
| Something that should basically never fail, where the caller right above can't fix it (config file broken at startup, disk full, out of memory, a socket call failing) | **exception** | The handler is far away (in `main`). Every function in between stays clean. Being slow doesn't matter for rare events. |
| A broken promise inside your own code (an index you computed is out of range, `commit()` called twice) | `std::logic_error` (or `assert`) | That's a bug, and it should be loud. |
| A client sends a bad command to your server | a normal **error reply** (`ERR ...`) | Bad input from the network is completely normal. It happens all the time and must never take the server down, so it isn't exceptional at all. |

Applied to your server later:

- `socket()`, `bind()` or `listen()` fails at startup: **throw** `std::system_error`, `main` catches it, prints, exits with status 1.
- `accept()` fails with `EINTR`: **retry** in the loop. Not an error.
- A client disconnects in the middle of a command: normal. Close its `Fd` (its destructor does that), end its `Session`.
- A client sends `SET` with no value: `ERR usage: SET key value`, keep serving.
- Out of memory while handling a client: let `std::bad_alloc` propagate. You can't do anything clever.

And one firm rule: **don't use exceptions for normal control flow**, such as ending a loop or signalling "not found". They're slow when thrown, and they hide the path the program takes.

kvsnap in the exercise mixes all of these on purpose. Notice which is which as you write it: a missing snapshot is an optional, a bad journal line is a warning and the run continues (the journal is append-only, and a crash can leave a torn last line), a bad config line or a corrupt snapshot is a `ParseError` that stops everything before anything is written.

---

## 13. Your weak spots, revisited

### 13.1 auto& keeps const (fourth time, with a twist)

```cpp
const std::vector<KvStore::Entry>& all = store.entries();
for (auto& e : all) {
    e.value = "x";       // error: no match for 'operator=' (operand types are 'const std::string' ...)
}
```

`auto&` deduces `const KvStore::Entry&` because the elements are `const` (they're reached through a `const&`). `auto` never removes `const` when it's part of what a reference refers to. Only plain `auto` (a copy) drops it: then you get a separate, modifiable copy, and changing it changes nothing in the store.

The twist, which you'll meet in TODO 7 and written question 2:

```cpp
std::string_view text = "Port";
for (auto& c : text) {
    c = 'x';             // error: assignment of read-only reference 'c'
}
```

A `std::string_view` only gives **read-only** access to its characters (its elements are `const char`), whether or not the view itself is `const`. `auto&` faithfully keeps that `const`. So "just add `&`" can't fix a function that tries to modify characters through a view. You need a `std::string` that owns its own characters first.

### 13.2 View lifetime: the range-for temporary trap

This one is new, and it catches experienced programmers too.

```cpp
std::string read_file(const std::string& path);                 // returns a new string
std::vector<std::string_view> split_lines(std::string_view text);  // views into text

for (std::string_view line : split_lines(read_file("journal.txt"))) {
    std::cout << line << '\n';        // heap-use-after-free
}
```

Here's what the compiler turns that loop into (roughly):

```cpp
{
    auto&& range = split_lines(read_file("journal.txt"));
    // <- end of the full expression: the temporary string from read_file is destroyed HERE
    for (auto it = range.begin(); it != range.end(); ++it) {
        std::string_view line = *it;   // a view into the destroyed string
        ...
    }
}
```

The rule from topic 5 (section 7.2): a temporary is destroyed at the end of the full expression it appears in. The **vector** returned by `split_lines` is kept alive, because it's bound to the reference `range` (binding a temporary to a reference extends its life). But the **string** returned by `read_file` was only an argument to `split_lines`. Nothing binds to it, so it dies before the loop body runs, and every view in the vector points at freed memory.

The fix is to give the string a name, so it lives for the whole block:

```cpp
const std::string text = read_file("journal.txt");
for (std::string_view line : split_lines(text)) {
    ...
}
```

(C++23 changed the rules so that every temporary in a range-`for` header lives until the end of the loop, exactly because this bug was so common. Your code is C++20, where it's still a bug. Better to write the version that's correct in both.)

This is the first planted bug in `replay_journal`. ASan finds it on the first line of the journal.

### 13.3 cin fail state

Section 8.4 has the full picture again, plus what changes with `exceptions()`. Written question 3 makes you predict before running.

---

## 14. Experiments before the exercise

These take a few minutes each and are worth it. Use your normal flags.

1. **Slicing.** Write a tiny program that throws `std::system_error(ENOENT, std::generic_category(), "x.txt")` and catches it first with `catch (std::exception e)` and then with `catch (const std::exception& e)`. Print `e.what()` both times. Read the warning g++ gives you for the first one.
2. **Catch order.** Put `catch (const std::exception&)` above `catch (const std::runtime_error&)`. Read the warning, then run it and see which handler runs.
3. **Returning non-copyables.** In a scratch file, make a class with deleted copy operations, and a function that returns one. Try both `return T{...};` and `T t{...}; return t;`. Read the second error message carefully: it names the deleted copy constructor.
4. **at vs [].** Make a 3-element vector, then read element 5 with `[]` (watch ASan) and with `at()` inside a `try` (print `what()`).

---

## Summary

- **RAII**: every resource has exactly one owner object. Acquire in the constructor (throw if you can't), release in the destructor (never throw). Then cleanup happens on every path, including exceptions, with no cleanup code.
- **Rule of three**: a class with a destructor that releases something must also decide about copying: delete the copy operations (handles like `Fd`), or deep-copy (values like `IntStack`). In copy assignment, check self-assignment and get the new resource before freeing the old one.
- **Rule of zero**: build classes out of owner members (`std::string`, `std::vector`, `Fd`) and write none of the special functions. This should be most of your classes.
- Return a non-copyable object as a prvalue (`return Fd{fd};`), which is guaranteed copy elision. Returning a named local needs a move constructor (topic 9).
- **Exceptions**: `throw` an object derived from `std::exception`. Catch by `const&`. Specific `catch` blocks before general ones. `throw;` rethrows the original.
- **Stack unwinding** destroys every fully constructed local and member on the way out. It doesn't run your hand-written cleanup and doesn't undo side effects.
- A constructor that throws means the object never existed: no destructor, but finished members are destroyed. So: one raw resource per class.
- Uncaught exception: `std::terminate`, probably no destructors. Put a `try`/`catch` in `main`.
- `at()` throws `std::out_of_range`, `[]` doesn't check. `new` throws `std::bad_alloc`, never returns `nullptr`. `stoi` throws (and accepts `"42x"`); `from_chars` doesn't throw. Streams set failbit unless you call `exceptions()`.
- `std::system_error(errno, std::generic_category(), text)` turns a POSIX error into an exception; compare `e.code()` with `std::errc::...`.
- Destructors are `noexcept`. Use `noexcept` on things that truly can't fail.
- Guarantees: no-throw, strong (commit or roll back), basic (no leaks, still valid).
- `std::optional<T>`: value or nothing, stored inline, no heap. `*`, `value()`, `value_or()`, `if (auto x = f())`. An optional view is still a view.
- `std::expected<T, E>` (C++23): value or error, cheap and explicit.
- Exceptions for rare failures handled far away. Optional or expected for normal "no" answers. Error replies for bad client input. Never exceptions for normal control flow.
