# Topic 7: Move semantics and the rule of five

In topic 6 you built `Fd`, a class that owns a file descriptor and closes it in its destructor. You also deleted its copy constructor, because two `Fd` objects owning the same descriptor would close it twice. That made `Fd` safe, but it also made it stuck: an `Fd` could never leave the place where it was created. You couldn't put one in a `std::vector`, and you could only return one from a function in the special form `return Fd{fd};`.

Your server needs to do exactly what that `Fd` couldn't. It will hold one `Fd` per connected client in a `std::vector`, add one when a client connects, and remove one when a client leaves. Ownership of each descriptor has to travel from one object to another (from the local variable in `accept_client()` into the vector, from one slot of the vector to another when it grows) without ever being shared.

That's what **moving** is: handing ownership of a resource from one object to another, leaving the first object owning nothing. This topic covers:

- what a move is, and why C++ needs a language feature for something you've done by hand in C,
- lvalues, rvalues, and rvalue references (`T&&`), which is how the compiler knows when moving is safe,
- writing a move constructor and move assignment operator,
- `std::move`, which (surprisingly) doesn't move anything,
- what's left in an object after it has been moved from,
- why `noexcept` on a move constructor changes what `std::vector` does,
- which special member functions the compiler writes for you, and when it silently stops (the rule of zero, three and five),
- copy elision: when returning a value involves no copy and no move at all,
- and three of your weak spots seen through moves: owner vs location, short strings (SSO), and slicing.

**How this builds toward your server:** everything in the exercise is a piece of the server. `Fd` becomes movable so it can live in a `std::vector`. `ByteBuffer` is the per-client receive buffer. `Connection` is the per-client struct the server keeps in its vector. And `kvmux`, the exercise program, is a rehearsal of the server's main loop: it reads from several clients in turn, a chunk at a time, exactly like a `poll()` loop does, except that the "clients" are files, so you don't need any networking yet. When milestone 1 comes, you'll replace the files with sockets and keep most of the code.

---

## 1. The problem: copies that are expensive, or impossible

### 1.1 In C: copying a struct that owns memory

You know this one from C. Here's a struct that owns a heap array:

```c
struct buffer {
    char *data;
    size_t size;
};

struct buffer a;
a.data = malloc(100);
a.size = 100;

struct buffer b = a;   // copies the struct: both pointers now point at the same array
free(a.data);
free(b.data);          // double free
```

Assigning a struct in C copies its bytes, which is called a **shallow copy**. The pointer is copied, but not the array it points to, so now two structs think they own one array.

In C you deal with this by convention. You either write a `buffer_copy()` function that allocates a new array (a **deep copy**), or you "transfer" the buffer by hand:

```c
struct buffer b = a;   // b takes the array...
a.data = NULL;         // ...and a gives it up
a.size = 0;
```

Those last three lines are a **move**, written by hand. `b` now owns the array, `a` owns nothing, and freeing both is safe because `free(NULL)` does nothing. Keep this picture in mind, because a C++ move constructor is exactly these three lines, written once inside the class and then called automatically.

### 1.2 In C++: copies happen automatically

C++ copies objects in many places without you writing a function call: passing by value, returning, `push_back`, and every time a `std::vector` grows. For simple types that's fine. For owner types it's either expensive or impossible:

- **Expensive.** A `std::vector<std::string>` with a million strings has to put them all into a new, bigger array when it grows. If "put into the new array" meant "copy", that would be a million heap allocations and a million `memcpy`s, followed by a million `free`s for the old ones, just to rearrange memory.
- **Impossible.** An `Fd` can't be copied at all. So without moving, a `std::vector<Fd>` can't grow, because there's no way to get the old elements into the new array.

What we want in both cases is what the C code above did by hand: **steal** the resource from the old object (copy the pointer or the descriptor number, then set the old one to "nothing"). That costs a few machine instructions, no matter how big the string is.

### 1.3 In Java: the problem doesn't come up

In Java every object lives on the heap and every variable holds a **reference** to one. `list.add(obj)` stores a reference, and `b = a` copies a reference: afterwards both names refer to the same object, and nothing was copied. When an `ArrayList` grows, it copies references (small and cheap), not objects. The garbage collector decides when an object dies, so nobody needs to agree on who "owns" it.

C++ objects are **values**. A `std::vector<std::string>` holds the `std::string` objects themselves, one after another in its array, not references to them. That's faster to use (no pointer chasing, good for the cache) and it's how destructors know exactly when to run. But it means that when the vector's array moves, the objects in it have to move too. Move semantics is how C++ makes that cheap.

---

## 2. When is it safe to steal?

Stealing the resource out of an object destroys its value. So the compiler can only do it automatically when nobody will look at that object again. Consider:

```cpp
std::string a = "a long string that lives on the heap, not in the SSO buffer";
std::string b = a;                        // (1)
std::string c = a + "!";                  // (2)
```

In line (1), `a` is a named variable. You might use it on the next line, so `b` must get a copy. In line (2), the right-hand side `a + "!"` creates a **temporary** string with no name. Nobody can ever refer to it again: it is destroyed at the end of the statement. So `c` can steal that temporary's heap array instead of copying it, and nobody can tell the difference except that it was faster.

So the rule the compiler needs is: **objects that have a name can be used again, so copy them. Temporaries can't be used again, so move from them.** C++ calls these two kinds of expression *lvalues* and *rvalues*.

---

## 3. lvalues and rvalues

Every expression in C++ is either an **lvalue** or an **rvalue**. (The real rules have five categories. Two are enough for everything you'll write.)

**An lvalue is something with a name or an address that lasts beyond the current expression.** You can take its address with `&`. The name comes from "can appear on the **l**eft of an assignment", which is roughly right.

- variables: `x`, `name`, `conns`
- `*p`, `v[i]`, `obj.member`, `s.front()` (these all refer to objects that live somewhere)
- a function call that returns a reference: `std::cout << x` returns `std::ostream&`, an lvalue

**An rvalue is a temporary value that dies at the end of the full expression.** You can't take its address.

- literals: `42`, `3.5`, `true` (string literals are an odd exception: they're lvalues, since they're arrays that live for the whole program)
- arithmetic results: `x + 1`, `a + "!"`
- a function call that returns by value: `client_name(path)`, `Fd::open_read(path)`, `std::string{"hi"}`

A quick test that almost always works: **can you take its address with `&`?** `&x` is fine, so `x` is an lvalue. `&(x + 1)` doesn't compile, so `x + 1` is an rvalue.

```cpp
int x = 5;
int* p1 = &x;        // fine: x is an lvalue
int* p2 = &(x + 1);  // error: x + 1 is an rvalue, it has no address you can keep
int* p3 = &42;       // error
```

Notice that being an lvalue or an rvalue is about the **expression**, not about the type. `x` and `x + 1` are both `int`. One of them is something that sticks around, the other is a temporary.

---

## 4. Rvalue references: `T&&`

### 4.1 What they bind to

You know `T&` (an lvalue reference) and `const T&`. C++11 added a third kind: `T&&`, an **rvalue reference**. The three differ in what they're allowed to refer to:

```cpp
std::string s = "hello";

std::string&  r1 = s;               // fine: T& binds to lvalues
std::string&  r2 = s + "!";         // error: T& can't bind to a temporary

const std::string& r3 = s;          // fine
const std::string& r4 = s + "!";    // fine: const T& binds to anything (topic 2)

std::string&& r5 = s + "!";         // fine: T&& binds to temporaries
std::string&& r6 = s;               // error: T&& can't bind to an lvalue
```

So `T&&` is a reference that **only** binds to things that are about to die. That's its entire point: if a function receives a `T&&`, it knows the caller won't use that object again, so it may steal from it.

(When `r4` and `r5` bind to a temporary, the temporary's life is extended to match the reference's. You saw that rule in topic 6's range-for trap. You won't need it here.)

### 4.2 Overloading on it

The real use of `T&&` is in function parameters, so that one function can have two versions: one for lvalues (copy) and one for rvalues (steal).

```cpp
void store(const std::string& s) {   // called for lvalues
    std::cout << "copying " << s << '\n';
}

void store(std::string&& s) {        // called for rvalues
    std::cout << "can steal " << s << '\n';
}

std::string name = "alice";
store(name);              // "copying alice":    name is an lvalue
store(name + "!");        // "can steal alice!": a temporary
store(std::string{"x"});  // "can steal x":      a temporary
```

The compiler picks the overload by looking at the argument. An rvalue could bind to either one (`const T&` accepts anything), but `T&&` is a better match, so it wins. An lvalue can only bind to `const T&`.

This is how `std::vector::push_back` works. It has exactly these two versions:

```cpp
void push_back(const T& value);   // copies value into the vector
void push_back(T&& value);        // moves value into the vector
```

### 4.3 The surprise: a named rvalue reference is an lvalue

Read this one twice, because it trips up everyone:

```cpp
void store(std::string&& s) {
    std::string kept = s;   // COPIES. s has a name, so inside this function s is an lvalue.
}
```

The parameter `s` has **type** "rvalue reference to string", but the **expression** `s` is a name, and names are lvalues. That's deliberate. Inside the function you might use `s` several times:

```cpp
void store(std::string&& s) {
    std::string a = s;  // if this moved from s...
    std::string b = s;  // ...this would copy an empty string
}
```

So C++ makes you say explicitly when you're done with it, and that's what `std::move` is for (section 6). The rule: **`&&` in a parameter means "the caller has given this up". It doesn't mean "it moves by itself". You still have to move from it, once, at the point where you're finished with it.**

---

## 5. Writing move operations for an owner class

### 5.1 The two new special member functions

A class gets two more special member functions alongside the three from topic 6:

```cpp
class Pixels {
public:
    Pixels(const Pixels& other);              // copy constructor      (topic 6)
    Pixels& operator=(const Pixels& other);   // copy assignment       (topic 6)
    Pixels(Pixels&& other) noexcept;          // move constructor      (new)
    Pixels& operator=(Pixels&& other) noexcept; // move assignment     (new)
    ~Pixels();                                // destructor            (topic 5)
};
```

The **move constructor** builds a new object by taking over `other`'s resources. The **move assignment operator** gives an existing object `other`'s resources, after releasing the ones it already had. Both leave `other` in a valid state that owns nothing. Both are almost always `noexcept`: stealing a pointer can't fail. Section 9 explains why that keyword matters so much.

### 5.2 A worked example: Pixels

Here's a small owner class for an image: a width, a height, and a heap array of `width * height` bytes. (Your `ByteBuffer` in the exercise is a different shape of class, but the five functions follow the same pattern.)

```cpp
#include <cstddef>
#include <cstring>
#include <utility>

class Pixels {
public:
    Pixels(std::size_t width, std::size_t height)
        : width_(width), height_(height), data_(new unsigned char[width * height]{}) {}

    ~Pixels() { delete[] data_; }

    // Copy: allocate our own array, copy the bytes into it.
    Pixels(const Pixels& other)
        : width_(other.width_), height_(other.height_),
          data_(new unsigned char[other.width_ * other.height_]) {
        if (width_ * height_ > 0) {  // memcpy from a null pointer is undefined, even for 0 bytes
            std::memcpy(data_, other.data_, width_ * height_);
        }
    }

    // Move: take other's array, and leave other owning nothing.
    Pixels(Pixels&& other) noexcept
        : width_(other.width_), height_(other.height_), data_(other.data_) {
        other.width_ = 0;
        other.height_ = 0;
        other.data_ = nullptr;
    }

    // Move assignment: free what we own, take other's, leave other owning nothing.
    Pixels& operator=(Pixels&& other) noexcept {
        if (this != &other) {
            delete[] data_;
            width_ = other.width_;
            height_ = other.height_;
            data_ = other.data_;
            other.width_ = 0;
            other.height_ = 0;
            other.data_ = nullptr;
        }
        return *this;
    }

    Pixels& operator=(const Pixels& other);  // section 11

private:
    std::size_t width_;
    std::size_t height_;
    unsigned char* data_;
};
```

Compare the move constructor with the C code in section 1.1. It's the same three steps: copy the fields, then set the source's pointer to null. And because the destructor does `delete[] data_`, and `delete[] nullptr` does nothing (like `free(NULL)`), the moved-from object can be destroyed safely later.

### 5.3 Memory pictures

Before `Pixels b{std::move(a)};`:

```
  a                          heap
  +-----------------+        +---------------------+
  | width_  = 640   |        | 307200 bytes        |
  | height_ = 480   |        | of pixel data       |
  | data_   = ------+------> |                     |
  +-----------------+        +---------------------+
```

After:

```
  a                          heap
  +-----------------+        +---------------------+
  | width_  = 0     |   +--> | 307200 bytes        |
  | height_ = 0     |   |    | of pixel data       |
  | data_   = null  |   |    | (not copied, not    |
  +-----------------+   |    |  touched at all)    |
                        |    +---------------------+
  b                     |
  +-----------------+   |
  | width_  = 640   |   |
  | height_ = 480   |   |
  | data_   = ------+---+
  +-----------------+
```

The pixel data didn't move at all. Three small fields were copied and three were reset. That's why a move costs the same for a 10-byte image and a 10-gigabyte one.

### 5.4 Four mistakes to avoid

1. **Forgetting to reset the source.** If the move constructor copies `data_` but leaves `other.data_` pointing at the array, both destructors free it: a double free. ASan reports it as `attempting double-free`. This is the number one move bug.
2. **Forgetting to free the old resource in move assignment.** The target of an assignment already owns something. If you overwrite `data_` without `delete[]`ing it first, that memory leaks. For `Fd`, the old descriptor stays open forever. The constructor doesn't have this problem, because a brand new object owns nothing yet.
3. **Self-move-assignment.** `a = std::move(a);` looks silly, but it happens in generic code, for example when an algorithm swaps an element with itself. Without the `if (this != &other)` check, move assignment frees `data_` and then "takes" the same, now freed, pointer. Your classes must survive it. (The standard library's own types only promise not to crash. A self-moved `std::string` in libstdc++ may come out empty, which you'll see in a test in the exercise.)
4. **Using `= default` on an owner.** `Pixels(Pixels&&) = default;` asks the compiler to move each member. But "moving" a raw pointer or an `int` just **copies** it: built-in types have nothing to steal, so their move is a copy and the source keeps its value. You'd get both objects pointing at the array again, which is mistake 1. `= default` is right only when every member is itself a class that moves correctly (section 10).

### 5.5 Making Fd movable

`Fd` follows the same pattern with an `int` instead of a pointer. The "nothing" value is `-1` instead of `nullptr`, and the "free" operation is `close()` instead of `delete[]`. You'll write those two functions in TODOs 1 and 2. Your topic 6 `release()` and `reset()` already do most of the work. Think about what `reset(other.release())` does, step by step, including when `other` and `*this` are the same object.

One detail specific to `Fd`: `open_count()` counts objects that own a descriptor. A move doesn't open or close anything. One object stops owning, another starts, so the count must not change.

### 5.6 Move-only types

`Fd` will end up with copying deleted and moving defined. A class like that is **move-only**: it can be transferred, never duplicated. That's the right design for anything where two owners would be a bug: a descriptor, a socket, a lock, a thread. The standard library has several: `std::unique_ptr` (topic 10), `std::thread` (topic 13), `std::unique_lock`.

```cpp
std::vector<Fd> fds;
Fd f = Fd::open_read("a.txt");
fds.push_back(f);              // error: use of deleted function Fd::Fd(const Fd&)
fds.push_back(std::move(f));   // fine: f now owns nothing
fds.push_back(Fd::open_read("b.txt"));  // fine: a temporary, moved automatically
```

---

## 6. `std::move` doesn't move anything

### 6.1 It's a cast

Here's (a simplified version of) how `std::move` is written in the standard library:

```cpp
template <typename T>
std::remove_reference_t<T>&& move(T&& t) noexcept {
    return static_cast<std::remove_reference_t<T>&&>(t);
}
```

You haven't seen templates yet (topic 12), so ignore the syntax and look at the body. It's one `static_cast` to `T&&`, nothing else. **`std::move(x)` doesn't move `x`. It turns the lvalue `x` into an rvalue, which says "I'm done with `x`, you may steal from it".** The actual moving happens later, if and when that rvalue is passed to a move constructor or move assignment operator.

So these lines do completely different things:

```cpp
std::string a = "some long text that is definitely on the heap";
std::move(a);                    // does nothing at all. a is unchanged.
std::string&& r = std::move(a);  // also nothing. r is just another name for a.
std::string b = std::move(a);    // THIS moves: b's move constructor steals a's array.
```

A better name would have been `std::movable` or `std::rvalue_cast`. Every time you write `std::move(x)`, read it as "x, as an rvalue". It's a promise you make to the compiler: *I won't rely on x's value after this.*

### 6.2 `std::move` on a const object copies

What happens with this?

```cpp
const std::string a = "text";
std::string b = std::move(a);
```

`std::move(a)` gives a `const std::string&&`. The move constructor takes a `std::string&&` (non-const, because it has to change the source: set its pointer to null). A `const` rvalue can't bind to that. But it **can** bind to the copy constructor's `const std::string&`. So the compiler quietly picks the copy constructor. No error, no warning, and it copies.

For a copyable type, that's a silent performance bug. For a move-only type like `Fd`, the copy constructor is deleted, so you get a compile error, which is what TODO 8 is about:

```
error: use of deleted function 'Fd::Fd(const Fd&)'
```

The error names the **copy** constructor even though you wrote `std::move`. Now you know why. You can't steal from something you promised not to change, so `const` and moving don't mix. "const by default" is a good habit for values you only read, but not for values you're going to hand on.

### 6.3 Parameters, and the `&&` in function signatures

To recap section 4.3 with `std::move` in it:

```cpp
class Session {
public:
    void set_name(std::string&& name) {
        name_ = name;             // copies: name is an lvalue inside this function
        name_ = std::move(name);  // moves: this is what you meant
    }
private:
    std::string name_;
};
```

And a matching rule for callers:

```cpp
std::string n = "alice";
session.set_name(n);              // error: an lvalue doesn't bind to std::string&&
session.set_name(std::move(n));   // fine. Don't use n's value afterwards.
session.set_name("alice");        // fine: a temporary std::string is made from the literal
```

---

## 7. The moved-from state

### 7.1 Valid but unspecified

After `std::string b = std::move(a);`, what is in `a`?

For standard library types, the standard says the moved-from object is in a **"valid but unspecified state"**. Valid means it's still a proper `std::string`: you can destroy it, assign to it, call `clear()` or `size()` on it. Unspecified means you can't count on what value it has. In practice, libstdc++ leaves a moved-from string empty, but that's not a promise.

So the safe things to do with a moved-from standard object are:

- destroy it (that happens automatically, and it must always work),
- assign a new value to it (`a = "fresh";`), after which it's completely normal again,
- call functions with no preconditions on its state: `a.size()`, `a.empty()`, `a.clear()`.

What you must not do is read its value and expect anything in particular. That's the **use-after-move** bug, and it's TODO 9:

```cpp
Connection conn = open_connection(path);
conns.push_back(std::move(conn));
std::cout << "connected " << conn.name << '\n';   // prints "connected " and an empty name
```

It compiles, it doesn't crash, ASan says nothing (the memory is perfectly valid), and the output is wrong. clang-tidy has a check for it (`bugprone-use-after-move`), and clangd can show clang-tidy warnings in Neovim if you enable them, but the compiler alone won't help you.

A few standard types do promise a specific moved-from state: a moved-from `std::unique_ptr` is null, a moved-from `std::vector` is empty in practice for every implementation. One surprise: a moved-from `std::optional<std::string>` **still has a value**. The optional moved the string inside it, so `has_value()` is still true and it holds a moved-from (probably empty) string.

### 7.2 Your own classes: you decide, and you document it

For classes you write, "unspecified" isn't good enough. You know exactly what your move constructor leaves behind, so say it in the header, and make sure that state is a sensible one. For owner classes the natural choice is **the empty state**, the same state a default-constructed object is in:

- a moved-from `Fd` owns nothing: `get() == -1`, `valid()` is false,
- a moved-from `ByteBuffer` is empty with capacity 0 (the exercise's spec),
- a moved-from `AtomicFile` owns no temp file: its destructor deletes nothing, and `write()` and `commit()` throw `std::logic_error` (TODO 5).

That last one is worth thinking about. In topic 6, `AtomicFile`'s destructor said "if not committed, delete the temp file". After a move, the moved-from object is not committed, so the destructor would try to delete the temp file **that now belongs to the other object**. (With libstdc++ the moved-from path string happens to be empty, so `unlink("")` fails harmlessly. That's luck, not design.) A class with "what should my destructor do?" logic needs that logic to understand the moved-from state too.

### 7.3 Moved-from objects can be reused

Since a moved-from object is valid, you can give it a new value and use it again. This is common in loops:

```cpp
std::vector<std::string> lines;
std::string current;
for (char c : text) {
    if (c == '\n') {
        lines.push_back(std::move(current));  // hand the string's array to the vector
        current.clear();                      // back to a known state (empty), then reuse
    } else {
        current += c;
    }
}
```

The `clear()` after the move is there because "unspecified" means you shouldn't assume `current` is empty, even though in practice it is.

---

## 8. Owner vs location (weak spot)

This is the idea from topics 3 to 6 that kept coming back: a view or a pointer refers to a **location** (an address), not to an **owner**. Moves are the clearest place to see the difference, because a move always changes the owner, and sometimes, but not always, the location too.

Two questions for any bytes in your program:

- **Who owns them?** Which object will free them, and when.
- **Where are they?** Their address. That's what a `string_view`, a pointer, a reference or an iterator remembers.

A move changes the answer to the first question. Whether it changes the second depends on where the bytes were stored.

### 8.1 Long string: the owner changes, the location doesn't

```cpp
std::string a(40, 'x');           // 40 chars: too long for SSO, so they're on the heap
std::string_view v = a;           // v remembers the heap address
std::string b = std::move(a);     // b takes over the heap array
std::cout << v << '\n';           // prints 40 x's
```

```
  before:                                    after:
  a: [ptr ----]--> heap: xxxx...x (40)       a: [ptr: own SSO buffer, size 0]
                     ^                       b: [ptr ----]--> heap: xxxx...x (40)
  v: [ptr ----]------+                                           ^
                                             v: [ptr ----]-------+
```

The chars never moved, so `v` still sees them. Their **owner** changed from `a` to `b`, so `v` is now only valid as long as `b` is alive and unchanged. This works in practice, but the standard doesn't promise it for `std::string` (it does for `std::vector`: after moving a vector, pointers and iterators to its elements stay valid and refer to the new vector's elements).

### 8.2 Short string: the owner AND the location change

```cpp
std::string a = "hi";             // 2 chars: stored INSIDE a (SSO), no heap at all
std::string_view v = a;           // v remembers an address inside the object a
std::string b = std::move(a);     // b copies the 2 chars into its own SSO buffer
std::cout << v << '\n';           // prints garbage (whatever is in a's buffer now)
```

```
  before:                                after:
  a: [ptr -+  size 2 | 'h' 'i' \0 ... ]   a: [ptr -+  size 0 | \0  'i' \0 ... ]
           |          ^                            |          ^
           +----------+                            +----------+
  v: [ptr ------------+, size 2]          v: [ptr ------------+, size 2] -> sees "\0i"
                                          b: [ptr -+  size 2 | 'h' 'i' \0 ... ]
                                                   +----------^
```

With SSO, the characters live **inside the string object itself** (topic 3). There's no heap array to hand over, so the move constructor copies the characters into `b`'s own buffer and resets `a` to empty. `v` still points into `a`, which is alive (so ASan sees nothing wrong), but `a` now holds different bytes.

So the same code works for long strings and silently breaks for short ones. That's exactly what you saw in topic 6's `09-store-full` scenario, and it's written question 3 here. The lesson: **a view into a string is a view into that string object's current storage. After the string is moved, changed, or destroyed, the view is not to be trusted, whatever length the string has.**

In libstdc++ the SSO buffer holds up to 15 characters. That's an implementation detail, so never write code that depends on the number. Just remember that "short strings store chars inside the object" exists, because it explains bugs that only happen with short values.

### 8.3 A vector growing: the owner stays, every location changes

When a `std::vector` runs out of capacity, it allocates a bigger array, moves every element into it, and frees the old array. The owner (the vector) doesn't change. The **location of every element** does.

```cpp
std::vector<Connection> conns;   // capacity 2, two clients in it
Connection& c = conns[0];        // c refers to an address in the current array
conns.push_back(open_connection("carol.txt"));   // no room: new array, elements moved
std::cout << c.name;             // c refers into the FREED old array: use-after-free
```

```
  before push_back:                       after push_back:
  conns: [data ---]--> [ alice | bob ]    conns: [data ---]--> [ alice | bob | carol |     ]
                         ^                                       (new array, elements moved here)
  c: --------------------+                c: --> [ freed memory ]   (the old array is gone)
```

This is TODO 10, and it's the most important bug in this exercise for your server. A server loop does exactly this: it holds a reference to "the client I'm currently serving", and while serving it, a new client connects and gets `push_back`ed. ASan catches it (`heap-use-after-free`). The fix is to stop holding a reference across anything that can add elements. Either look the client up again by index after the `push_back`, or don't add new clients until you've finished with the current one.

Note the difference from 8.1: there, the owner changed and the location stayed. Here the owner stayed and the location changed. A reference to an element is tied to the location, so it dies with the old array.

### 8.4 Bytes shifting inside a buffer: same owner, different bytes at the location

TODO 7 is the quietest version. A `string_view` into a `ByteBuffer` points at a location inside the buffer's array. `consume()` shifts the remaining bytes to the front of the same array with `memmove`. Nothing is freed, so ASan sees nothing, and the view still points at valid memory. But the bytes at that location are now different bytes: the next line, not the one you took.

### 8.5 The summary table

| What happened | Owner changes? | Location changes? | Views and references into it |
|---|---|---|---|
| Long `std::string` moved | yes | no | still point at the chars, now owned by the new string |
| Short (SSO) `std::string` moved | yes | yes, chars copied into the new object | point at the old object's buffer: wrong bytes, no ASan error |
| `std::vector` moved | yes | no | still valid (guaranteed), refer to the new vector's elements |
| `std::vector` grows | no | yes, every element | dangle: use-after-free, ASan catches it |
| `ByteBuffer::consume` | no | the bytes shift within the same array | point at different bytes: no ASan error |
| `Fd` moved | yes | (nothing to point at: it's a number) | an `int` copy of `get()` is still the same descriptor, now owned by the new `Fd` |

---

## 9. `noexcept` and why `std::vector` cares

### 9.1 The problem: growing must not lose elements

Recall the strong exception guarantee from topic 6: if an operation throws, everything is as it was before. `push_back` promises that. If it throws, the vector is unchanged.

Think about what growing involves. The vector has a full array of 4 elements and needs to put them into a new array of 8. Suppose it **moves** them across, one at a time, and the move of element 3 throws:

```
  old array: [ (moved-from) | (moved-from) | (moved-from) | elem 3 ]
  new array: [ elem 0       | elem 1       | elem 2       | ???    ]   <- the move of elem 3 threw
```

Elements 0 to 2 have already been taken out of the old array. To undo the damage, the vector would have to move them back, and those moves might throw too. There is no safe way out: the strong guarantee is broken.

If it **copies** them across instead, a throw is harmless. The old array is untouched, so the vector just frees the new array and lets the exception go on. The guarantee holds.

### 9.2 The rule: move only if moving can't throw

So `std::vector` uses this rule when it grows (the library function that implements it is called `std::move_if_noexcept`):

- if the element type's move constructor is `noexcept`, **move** the elements (fast, and can't fail),
- otherwise, if the type can be copied, **copy** them (slow, but safe),
- otherwise (a move-only type whose move might throw), move anyway and give up the strong guarantee, because there's no other choice.

The vector checks the **declaration**, not what your function actually does. A move constructor that only copies a pointer, but isn't marked `noexcept`, still gets the slow path. Part 10 of `tracer.cpp` shows this: `Risky` has a perfectly harmless move constructor without `noexcept`, and every time the vector grows it copies every element instead.

That's why the rule for your own classes is: **mark move constructors and move assignment operators `noexcept`.** They only steal pointers and reset fields, so they really can't throw, and saying so makes every container faster. (Also mark `swap` functions `noexcept`, and destructors are `noexcept` by default.)

### 9.3 Checking it: `static_assert` and type traits

The exercise's tests check this at compile time with **type traits** from `<type_traits>`. They're compile-time questions about a type, answered `true` or `false`:

```cpp
#include <type_traits>

static_assert(std::is_nothrow_move_constructible_v<Fd>, "moving an Fd must be noexcept");
static_assert(!std::is_copy_constructible_v<Fd>, "Fd must not be copyable");
```

`static_assert(condition, "message")` stops the compilation with your message if the condition is false. You saw these in topic 6's tests. In TODO 6 one of them fails for a reason that's hard to see from the code, which brings us to the next section.

---

## 10. Which functions the compiler writes for you

### 10.1 The five, and the default behavior of each

If you don't declare them, the compiler can write all five special member functions (plus the default constructor) for you. The generated versions work **member by member**:

- the copy constructor copies each member,
- copy assignment copy-assigns each member,
- the move constructor moves each member,
- move assignment move-assigns each member,
- the destructor destroys each member (in reverse order of declaration, topic 5).

And a generated move constructor is `noexcept` if all the members' move constructors are. So for a class whose members are all well-behaved types (`std::string`, `std::vector`, `Fd`, `ByteBuffer`, `int`), the generated versions are exactly right, and you write nothing.

### 10.2 The suppression rules

Here's the part that causes real bugs. The compiler **stops** writing some of these functions when you declare others. The rules were chosen for backwards compatibility with C++98, which didn't have moves, so they're not entirely logical. Here they are, in plain words:

1. **If you declare any of: copy constructor, copy assignment, destructor, then the compiler does NOT write a move constructor or move assignment.** (Declaring one of the two move functions also stops it writing the other.) "Declare" includes `= default` and `= delete`. The idea: if you wrote a custom destructor or copy, the class probably manages a resource, and a memberwise move might be wrong, so the compiler won't guess.
2. **If you declare a move constructor or move assignment, the compiler does NOT write the copy constructor or copy assignment** (they become deleted). The idea: if you wrote a custom move, a memberwise copy is probably wrong too.
3. **The copy functions are still written when you declare a destructor or the other copy function**, for compatibility with old code. This is officially deprecated, but compilers still do it, and `-Wall -Wextra` don't warn about it (`-Wdeprecated-copy-dtor` would).

Now combine rules 1 and 3, and look at this class from the exercise:

```cpp
class LineBuffer {
public:
    // Nothing to free here: buf_'s own destructor frees the memory. Declared anyway, to make
    // it obvious that cleanup was thought about.
    ~LineBuffer() = default;
    // ...
private:
    ByteBuffer buf_;
};
```

That harmless-looking line declares a destructor. By rule 1, `LineBuffer` gets no move constructor and no move assignment. By rule 3, it still gets a copy constructor. So what happens on `LineBuffer b{std::move(a)};`?

`std::move(a)` is an rvalue. There's no move constructor to bind it to. But an rvalue can bind to the copy constructor's `const LineBuffer&`, so **the copy constructor is called**. It compiles. It runs correctly. It just quietly copies the whole buffer (a heap allocation and a `memcpy`) every time you think you're moving. And since `ByteBuffer`'s copy constructor can throw (`new` can throw `std::bad_alloc`), the "move" is no longer `noexcept`, so `std::vector<LineBuffer>` copies on every growth, and so does `std::vector<Connection>`, because `Connection` contains a `LineBuffer`.

That's TODO 6: `line_buffer_test.cpp` has a `static_assert` that catches it. The program itself would never tell you.

Also notice what's **not** a problem: declaring a constructor, even `LineBuffer() = default;`, doesn't affect any of this. Only the destructor and the copy and move functions do.

### 10.3 Rule of zero, rule of three, rule of five

With those rules in mind, here's the guidance every C++ style guide gives:

**The rule of zero (the best case): declare none of the five.** If every member manages itself, the compiler-generated versions are correct, `noexcept` where possible, and they stay correct when you add members later. `Connection` is the example: a `std::string`, an `Fd`, a `LineBuffer` and an `int`. No destructor, no copy, no move written. It's automatically move-only (because `Fd` is) and its moves are `noexcept` (because all its members' moves are).

**The rule of five: if you declare any of the five, think about all five.** That's for the rare class that directly manages a resource. Declare all five, each one either written by hand, `= default`, or `= delete`, so that nothing is left to the suppression rules. `ByteBuffer` is the example: it holds a raw `new[]` pointer, so it needs a destructor, a deep copy, and a stealing move.

**The rule of three** is the C++98 version of the same idea (destructor, copy constructor, copy assignment), from before moves existed. You'll see it in older code and older books. Today, "three" means "five".

The practical design rule that follows: **put each resource in its own small owner class (rule of five), and build everything else out of those owners (rule of zero).** That's what topic 6 meant by "one class, one resource", and it's how this exercise is built:

| Class | Manages directly | Rule | Special members written by hand |
|---|---|---|---|
| `Fd` | a file descriptor | five (move-only) | destructor, move constructor, move assignment; copies deleted |
| `ByteBuffer` | a `new[]` array | five | all five |
| `AtomicFile` | a temp file on disk | five (move-only) | destructor, moves; copies deleted |
| `LineBuffer` | nothing (uses a `ByteBuffer`) | zero | none (once TODO 6 is fixed) |
| `Connection` | nothing (uses `Fd`, `LineBuffer`, `std::string`) | zero | none |

### 10.4 `= default` and `= delete`, revisited

You can be explicit about any of the five:

```cpp
class Fd {
public:
    Fd(const Fd&) = delete;               // copying is forbidden
    Fd& operator=(const Fd&) = delete;
    Fd(Fd&& other) noexcept;              // moving is written by hand
    Fd& operator=(Fd&& other) noexcept;
    ~Fd();
};
```

And in topic 6, `Fd` had the two `= delete` lines but no move functions. By rule 1, deleting the copies (declaring them) suppressed the moves, which is why the topic 6 `Fd` couldn't be moved at all, not even into a vector. Now you add them by hand.

`= default` is useful when you need to declare a function but want the generated behavior, for example if one function's declaration would otherwise suppress the others:

```cpp
class Config {
public:
    virtual ~Config() = default;              // needed for inheritance (topic 9)...
    Config(const Config&) = default;          // ...so bring the other four back explicitly
    Config& operator=(const Config&) = default;
    Config(Config&&) noexcept = default;
    Config& operator=(Config&&) noexcept = default;
};
```

---

## 11. Writing copy assignment well

### 11.1 The naive version and its two bugs

Copy assignment is the trickiest of the five. Here's the obvious version for `Pixels`:

```cpp
Pixels& Pixels::operator=(const Pixels& other) {
    delete[] data_;                                      // 1. free ours
    data_ = new unsigned char[other.width_ * other.height_];  // 2. allocate
    std::memcpy(data_, other.data_, other.width_ * other.height_);
    width_ = other.width_;
    height_ = other.height_;
    return *this;
}
```

It has two bugs:

- **Self-assignment.** `p = p;` frees `data_`, allocates a new array, and copies from `other.data_`, which is the array it just freed. That's a use-after-free.
- **Exception safety.** If `new` throws in step 2, `data_` still holds the pointer that step 1 freed. When the object is destroyed later, its destructor frees it a second time. The object is broken, not "unchanged", so the strong guarantee is gone.

### 11.2 The fix: build first, then swap

Both bugs come from destroying the old state before the new state exists. So reverse the order: build the new state first, in a way that can throw, and only then replace the old state, in a way that can't.

```cpp
Pixels& Pixels::operator=(const Pixels& other) {
    Pixels copy{other};   // may throw: if it does, *this hasn't been touched
    swap(copy);           // can't throw: exchange the fields with copy
    return *this;
}                         // copy's destructor frees OUR old array

void Pixels::swap(Pixels& other) noexcept {
    std::swap(width_, other.width_);
    std::swap(height_, other.height_);
    std::swap(data_, other.data_);
}
```

This is called **copy-and-swap**. Walk through it:

1. `Pixels copy{other};` uses the copy constructor, which you've already written. If it throws, nothing else has happened yet, so `*this` is unchanged. Strong guarantee.
2. `swap(copy)` exchanges the fields. Now `*this` holds the new array, and `copy` holds the old one.
3. At the `}`, `copy` is destroyed, and its destructor frees the old array.

Self-assignment is fine too: `copy` is a separate new array, so nothing is freed before it's used. It does a pointless allocation in that case, which is fine, because self-assignment is rare.

The cost: copy-and-swap always allocates, even when the target already has a big enough array that could have been reused. For a buffer class that's usually an acceptable price for correctness. You're free to use either approach in `ByteBuffer`, as long as both bugs are handled.

### 11.3 `std::exchange`

A small utility from `<utility>` that's handy in move functions: `std::exchange(x, new_value)` sets `x` to `new_value` and returns the **old** value of `x`. It turns the "take it and reset the source" pattern into one line:

```cpp
Pixels::Pixels(Pixels&& other) noexcept
    : width_(std::exchange(other.width_, 0)),
      height_(std::exchange(other.height_, 0)),
      data_(std::exchange(other.data_, nullptr)) {}
```

Read `data_(std::exchange(other.data_, nullptr))` as: "initialize `data_` with `other.data_`, and set `other.data_` to null." Same as section 5.2, shorter. Use whichever you find clearer.

---

## 12. Returning and passing objects

### 12.1 Returning a temporary: guaranteed copy elision

You saw this in topic 6, section 5.4, as a rule without much explanation: `return Fd{fd};` compiles even though `Fd` couldn't be copied or moved, but `Fd result{fd}; return result;` didn't. Here's why.

Since C++17, when you **initialize an object from a temporary of the same type**, no temporary is ever created. The compiler builds the object directly in its final place. This is **guaranteed copy elision**, and it's not an optimization, it's how the language defines the meaning of the code. So no copy or move constructor is called, and none needs to exist:

```cpp
Fd make() {
    return Fd{42};         // builds the result directly in the caller's variable
}
Fd f = make();             // f IS the Fd{42}. No copy, no move, at any point.
Fd g = Fd{Fd{Fd{42}}};     // still just one object
```

Part 3 of `tracer.cpp` shows it: `Tracer d = make("d");` prints only `construct d`.

### 12.2 Returning a named local: NRVO, and implicit move

Returning a **named** local variable is different:

```cpp
AtomicFile prepare_snapshot(const std::string& path, const KvStore& store) {
    AtomicFile file{path};
    // ... write to file ...
    return file;
}
```

Here `file` has to exist as a real object inside the function while you use it. The compiler is **allowed**, but not required, to build `file` directly in the caller's variable anyway. That optimization is called **NRVO** (named return value optimization), and g++ and clang do it whenever they can. Part 4 of `tracer.cpp` shows it happening: only `construct e`.

But because it's not guaranteed, the language still requires that the type **could** be moved or copied. And when NRVO isn't possible (part 5 of `tracer.cpp`: the function returns one of two locals, so the compiler can't build both in the same place), C++ automatically treats `return file;` as `return std::move(file);`. A local variable that's being returned is about to die anyway, so moving from it is always safe. This is called **implicit move**.

So:

- `return Fd{fd};` (a temporary): compiles with no copy or move constructor. Guaranteed elision.
- `return result;` (a named local): needs a move constructor (or a copy constructor). Usually elided by NRVO; otherwise moved automatically.

That's why TODO 12, `prepare_snapshot`, only compiles once TODO 5 has made `AtomicFile` movable. And why `atomic_file_test.cpp` doesn't compile at all until then: it contains a function that returns a named `AtomicFile`.

### 12.3 Don't write `return std::move(local);`

Given implicit move, it's tempting to write `std::move` in return statements "to make sure". Don't:

```cpp
std::string make_line() {
    std::string line = "...";
    return std::move(line);    // warning: moving a local object in a return statement
}                              // prevents copy elision [-Wpessimizing-move]
```

`std::move(line)` isn't the name of a local variable any more, it's a cast expression, so NRVO can't apply. You've turned "no operation at all" into "a move". g++ warns with `-Wpessimizing-move` (in `-Wall`). And when the return type is different from the variable's type, for example returning a `std::string` local from a function that returns `std::optional<std::string>`, implicit move still applies, so the `std::move` is useless and g++ warns with `-Wredundant-move` (in `-Wextra`). That second one is one of TODO 7's two bugs.

The rule: **in a return statement, write `return local;`. Write `std::move` only to return a member or a parameter you want to move out**, for example `return std::move(member_);` in a function that gives up a member. Parameters and locals get the implicit move; members don't (the object they belong to isn't dying).

### 12.4 Passing in: sink parameters

A **sink** is a function that keeps its argument: a constructor that stores a string in a member, `push_back`, `set_name`. How should it take that argument?

Topic 6's `AtomicFile` took `const std::string& path` and copied it into `path_`. That's always one copy, even when the caller passed a temporary that could have been moved:

```cpp
AtomicFile file{dir + "/snapshot.txt"};   // a temporary string, copied into path_, then destroyed
```

The modern way is to take the parameter **by value**, then move it into the member:

```cpp
class AtomicFile {
public:
    explicit AtomicFile(std::string path)        // by value
        : path_(std::move(path)),                // move the parameter into the member
          temp_path_(path_ + ".tmp"),            // use path_ from here on: path is moved-from
          fd_(Fd::open_write(temp_path_)) {}
    // ...
};
```

What does it cost?

- Caller passes an **lvalue** (`AtomicFile f{config.snapshot};`): the parameter is copy-constructed (one copy), then moved into `path_` (cheap). One copy, same as before.
- Caller passes an **rvalue** (`AtomicFile f{dir + "/x"};`): the parameter is move-constructed or elided (no copy), then moved into `path_`. No copies at all.

So "by value, then `std::move`" is never worse than `const&` by more than one cheap move, and often better. Use it for parameters a function **keeps**. For parameters a function only **reads**, keep using `const std::string&` or `std::string_view` (topic 3), because a by-value parameter that's only read is a wasted copy.

Watch out for one trap, the one in the comment above: after `path_(std::move(path))`, the parameter `path` is moved-from. In the initializers that follow, use `path_`, not `path`. And this depends on member order (topic 5, `-Wreorder`): `path_` must be declared before `temp_path_`, and `temp_path_` before `fd_`.

### 12.5 Summary of parameter styles

| You want to... | Parameter type | Example |
|---|---|---|
| read it | `const T&`, or `std::string_view` for strings | `void print(const Connection& c)` |
| change the caller's object | `T&` | `void serve(std::vector<Connection>& conns)` |
| keep it (sink) | `T` by value, then `std::move` it | `explicit AtomicFile(std::string path)` |
| keep a move-only object | `T` by value or `T&&` | `void add(Fd fd)`, called as `add(std::move(fd))` |
| copy a small type | `T` by value | `void wait(int ms)` |

For a move-only type like `Fd`, a by-value parameter can only be initialized by moving, so a caller has to write `add(std::move(fd))` or pass a temporary. The call site then shows clearly that ownership is being given away, which is a good thing.

---

## 13. Moves and slicing (weak spot)

Slicing came up twice in topic 6's quiz, so here it is again, with moves.

### 13.1 What slicing is

`ParseError` is a kind of `std::runtime_error`, which is a kind of `std::exception` (that's what `class ParseError : public std::runtime_error` means; topic 9 covers inheritance properly). A `ParseError` object contains a `std::runtime_error` part, which contains a `std::exception` part, plus its own extra members:

```
  a ParseError object:
  +-------------------------------+
  | std::exception part           |  <- a std::exception variable has room for only this
  | std::runtime_error part       |
  |   (the message)               |
  | ParseError part               |
  |   line_ = 3                   |
  +-------------------------------+
```

A variable of type `std::exception` is exactly as big as a `std::exception`, and it's always a `std::exception`, never anything else. So when you copy a `ParseError` **into a `std::exception` variable**, only the `std::exception` part fits. The rest is cut off: **sliced**. The new object is a plain `std::exception`, and its `what()` returns whatever `std::exception::what()` returns (in libstdc++, the text `"std::exception"`).

### 13.2 Moving doesn't help

Moving into a base-type variable slices exactly the same way:

```cpp
std::runtime_error err{"disk on fire"};
std::exception copied = err;              // sliced
std::exception moved = std::move(err);    // also sliced
std::cout << copied.what() << '\n';       // "std::exception"
std::cout << moved.what() << '\n';        // "std::exception"
```

A move changes **how** the parts that fit get into the new object (stolen instead of copied). It doesn't change **which** parts fit. The target is a `std::exception`, so only a `std::exception` comes out. Part 12 of `tracer.cpp` shows this.

### 13.3 Where slicing bites, and the fixes

Slicing happens whenever a derived object ends up in a base-typed **value**: a variable, a by-value parameter, a container element. It never happens through a **reference** or a **pointer**, because those refer to the original object instead of making a new one.

- **`catch (std::exception e)`**: the caught object is copied into `e`, a `std::exception` value. Sliced. Fix: `catch (const std::exception& e)` (topic 6).
- **`throw e;` inside a `catch (const std::exception& e)`**: `throw e;` throws a **copy** of `e`, and the type of that copy comes from the static type of `e`, which is `std::exception`. Sliced, even though `e` itself was a reference. Fix: `throw;` rethrows the original object.
- **A vector of base-type values**: `std::vector<std::exception> errors; errors.push_back(parse_error);` stores sliced copies. Fix: store what you actually need, such as `std::string{e.what()}`. (Or `std::exception_ptr`, from `std::current_exception()`, which keeps the whole original exception alive. You won't need it until threads.) Topic 10 shows `std::vector<std::unique_ptr<Base>>`, the general fix for keeping different derived types in one container.
- **A by-value base parameter**: `void report(std::exception e)` slices every argument. Fix: `const std::exception&`.

The one-line rule: **a variable of a base type holds a base object, full stop. Copying or moving into it slices. Use a reference or a pointer to refer to a derived object as its base.**

---

## 14. Everyday patterns and pitfalls

### 14.1 push_back vs emplace_back

```cpp
std::vector<Connection> conns;
conns.push_back(open_connection(path));   // temporary Connection, moved into the vector
conns.emplace_back();                     // constructs a Connection directly in the vector
```

`push_back(x)` takes an already-made object and copies or moves it in. `emplace_back(args...)` takes **constructor arguments** and builds the object in place, with no temporary at all. Part 11 of `tracer.cpp` shows the difference: `push_back(Tracer{"p"})` does a construct plus a move, while `emplace_back("q")` does only a construct.

For types that are cheap to move (almost everything in this exercise), the difference doesn't matter, and `push_back` is often clearer. `emplace_back` helps for types that are expensive or impossible to move. Two cautions: `emplace_back` calls constructors directly, including `explicit` ones, so it can quietly do a conversion that `push_back` would refuse. And `emplace_back` on an aggregate like `Connection` (no constructors, just public members) works since C++20.

### 14.2 Moving into and out of containers

```cpp
std::string line = read_line();
lines.push_back(std::move(line));         // into: steal line's array

std::string first = std::move(lines[0]);  // out of: lines[0] is now moved-from, but still there
lines.erase(lines.begin());               // so remove it, or give it a new value
```

Moving out of a container element doesn't remove the element. It leaves a moved-from object in its slot, which you then remove or overwrite.

### 14.3 Removing from the middle of a vector

Your `disconnect` (TODO 11) removes element `i` of a `std::vector<Connection>` while keeping the order. That's what `vector::erase` does internally, and it's worth writing once by hand to see the moves:

```
  remove index 1 (bob) from [alice, bob, carol, dave]:

  conns[1] = std::move(conns[2]);   [alice, carol, (moved-from), dave]      bob's Fd closed HERE
  conns[2] = std::move(conns[3]);   [alice, carol, dave, (moved-from)]
  conns.pop_back();                 [alice, carol, dave]                    destroys the empty last one
```

Each step is a **move assignment**. Look at the first step: the target `conns[1]` (bob) already owns a descriptor, and move assignment has to close it before taking carol's. That's mistake 2 from section 5.4. If your `Fd` move assignment forgets to close the old descriptor, bob's descriptor leaks, and `open fds` in kvmux's output is one too high from then on. Also notice that bob's name is overwritten in step 1, so anything you want to print about bob has to be saved before the loop.

If you don't care about order, there's a faster way: move the last element into slot `i` and `pop_back`. That's one move instead of many. kvmux keeps the order because its output has to be predictable.

### 14.4 std::swap

`std::swap(a, b)` from `<utility>` exchanges two objects using three moves:

```cpp
T tmp = std::move(a);
a = std::move(b);
b = std::move(tmp);
```

So any type with a working move constructor and move assignment can be swapped efficiently, without writing anything.

### 14.5 Pitfall checklist

- **Use after move.** Don't read an object's value after you `std::move` it. Save what you need first (TODO 9 and TODO 11).
- **`std::move` on `const`.** Silently copies, or fails to compile for move-only types (TODO 8).
- **`return std::move(local);`.** Defeats elision. Write `return local;` (TODO 7).
- **Forgetting to move a `T&&` parameter.** Inside the function it's an lvalue, so using it copies.
- **Moving the same object twice.** The second move gets a moved-from object. Typical in loops: `for (...) { v.push_back(std::move(x)); }` without giving `x` a new value each time round.
- **References into a vector across `push_back`** (TODO 10). Or across `insert`, `emplace_back`, `resize`, `reserve`, `erase`: anything that can reallocate or shift.
- **A declared destructor that silently disables moves** (TODO 6).

---

## 15. Experiment: tracer.cpp

Do this before the exercise. `tracer.cpp` has a class `Tracer` whose five special member functions each print a line, so you can see exactly which one runs. It has 12 numbered parts. For each part, first write down what you expect it to print (just the words: `construct`, `COPY`, `move`, `move assign`, `destroy`), then build and run it:

```
g++ -std=c++20 -Wall -Wextra -g tracer.cpp -o tracer && ./tracer
```

Things to look out for:

- Part 2: what does `a.name()` print, and why is it allowed to print anything at all?
- Parts 3, 4 and 5: when there's no copy and no move at all, and when there's a move.
- Part 6: `std::move` on a `const` object (section 6.2).
- Part 8: passing by value, with and without `std::move`.
- Parts 9 and 10: count the moves and copies as each vector grows. libstdc++ grows capacity 1, 2, 4. Notice the order: it builds the new element in the new array **first**, then moves the old ones across. Then compare with `Risky`.
- Part 12: slicing, with copy and with move.
- The end of `main`: some objects are destroyed with the name `(moved-from)`. Destructors run for moved-from objects too, which is why the moved-from state must be safe to destroy.

Written question 1 asks about this.

---

## 16. Weak spots, revisited

**Owner vs location.** For any bytes, ask "who frees them?" and "what address are they at?" separately. A move always changes the first. Whether it changes the second depends on where the bytes were (inside the object, like SSO chars or a `Connection` in a vector's array, or on the heap behind a pointer). Views, pointers, references and iterators remember the address only. Section 8.

**SSO.** A short `std::string` keeps its chars inside itself, so moving it copies them and leaves the source empty. A view into the old string then sees the wrong bytes, with no ASan error. A long string's chars stay where they are and change owner. Neither is something to rely on: after a string is moved or changed, re-take any view. Section 8.2.

**Slicing.** A base-type variable holds only a base object. Copying or moving a derived object into it cuts the rest off, and `std::move` changes nothing about that. Catch by `const&`, rethrow with `throw;`, store `what()` as a `std::string` if you need to keep an error. Section 13.

---

## Summary

- A **move** transfers ownership of a resource from one object to another, leaving the source owning nothing. It's the C pattern "copy the pointer, set the old one to NULL", written once in the class and called automatically.
- **lvalues** have names and stick around; **rvalues** are temporaries. The compiler moves from rvalues automatically and copies lvalues.
- **`T&&`** binds only to rvalues. Overloading on `const T&` vs `T&&` is how `push_back` and constructors choose between copy and move. Inside a function, a named `T&&` parameter is an lvalue.
- **`std::move(x)`** is just a cast to an rvalue. It moves nothing. On a `const` object it leads to a copy.
- **Moved-from** standard objects are valid but unspecified: destroy them, assign to them, don't read them. Your own classes should document a specific moved-from state, usually "empty".
- **Mark moves `noexcept`**, or `std::vector` copies instead of moving when it grows.
- Declaring a **destructor or a copy function** stops the compiler from writing moves. Rule of zero for most classes; rule of five for the few that own a resource directly.
- **Copy assignment**: handle self-assignment and exceptions. Copy-and-swap does both.
- **Returning**: a temporary is never copied or moved (guaranteed elision). A named local is elided (NRVO) or moved (implicit move). Never `return std::move(local);`.
- **Sink parameters**: by value, then `std::move` into the member.
- **Slicing** happens on copy **and** move into a base-type value. References and pointers don't slice.

## What exists (cheatsheet)

| Thing | Header | What it's for |
|---|---|---|
| `T&&` | (language) | rvalue reference: parameter type for "you may steal from this" |
| `std::move(x)` | `<utility>` | cast `x` to an rvalue so it can be moved from |
| `std::exchange(x, v)` | `<utility>` | set `x` to `v`, return the old value: handy in move constructors |
| `std::swap(a, b)` | `<utility>` | exchange two objects using moves |
| `T(T&&) noexcept` | (language) | move constructor |
| `T& operator=(T&&) noexcept` | (language) | move assignment |
| `= default`, `= delete` | (language) | ask for the generated version, or forbid the function |
| `v.emplace_back(args...)` | `<vector>` | construct an element in place from constructor arguments |
| `std::is_nothrow_move_constructible_v<T>` | `<type_traits>` | compile-time check that `T`'s move can't throw |
| `std::is_copy_constructible_v<T>` | `<type_traits>` | compile-time check that `T` can be copied |
| `static_assert(cond, "msg")` | (language) | stop compilation if `cond` is false |
| `-Wpessimizing-move`, `-Wredundant-move` | g++ flags | warn about `return std::move(local);` (in `-Wall` / `-Wextra`) |
| `bugprone-use-after-move` | clang-tidy | finds reads of moved-from objects |
