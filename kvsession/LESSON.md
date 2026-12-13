# Topic 5: Classes, constructors, destructors

Read this whole lesson first, then do the exercise in `HANDOUT.md`. The exercise uses every section below.

This topic is where C++ stops being "C with nicer strings" and becomes its own language. `std::string` and `std::vector`, which you've been using for two topics, are classes. By the end of this lesson you'll be able to write your own, including the part that makes them feel magic: they clean up after themselves.

## 0. The C pattern you already know

In C, when you want a "thing" with data and operations, you write a struct plus functions that take a pointer to it. Something like a growable stack of ints:

```c
struct IntStack {
    int* data;
    size_t size;
    size_t capacity;
};

void stack_init(struct IntStack* s, size_t capacity);   // malloc the array
void stack_push(struct IntStack* s, int value);         // grow with realloc if needed
int  stack_pop(struct IntStack* s);
void stack_free(struct IntStack* s);                    // free the array
```

This works, and you've written plenty of code like it. But everything important about it is a **convention** that the compiler doesn't know about:

1. **Nothing forces you to call `stack_init`.** `struct IntStack s; stack_push(&s, 1);` compiles fine and writes through a garbage pointer.
2. **Nothing forces you to call `stack_free`.** Forget it on one return path and you leak. Call it twice and you double-free.
3. **Anyone can touch the fields.** `s.size = 100;` compiles. Now `size` is larger than the array and the next pop reads garbage. The rule "`size` is never more than `capacity`, and `data` points to `capacity` ints" (this kind of rule is called an **invariant**) is only written in a comment, if anywhere.

A C++ class fixes all three:

1. A **constructor** runs automatically when the object is created. You can't get an object without one running.
2. A **destructor** runs automatically when the object goes away. You can't forget it.
3. **`private`** fields can only be touched by the class's own functions, so the invariant can only be broken by code inside the class.

The rest of this lesson takes those one at a time.

## 1. Member functions: functions that live inside the struct

### 1.1 The syntax

You can put functions inside a struct. They're called **member functions** (Java calls them methods; C++ people use both words).

```cpp
struct Point {
    int x;
    int y;

    int manhattan() const {        // ignore the "const" until section 4
        return x + y;              // x means "this point's x"
    }

    void move_by(int dx, int dy) {
        x += dx;
        y += dy;
    }
};

int main() {
    Point p{3, 4};
    p.move_by(1, 1);                       // p is now {4, 5}
    std::cout << p.manhattan() << '\n';    // 9
}
```

Inside a member function, a bare `x` means the `x` of whichever object the function was called on. `p.move_by(1, 1)` changes `p.x`; `q.move_by(1, 1)` would change `q.x`.

### 1.2 What really happens: the hidden `this` pointer

There's no magic here. The compiler turns a member function into an ordinary function with one extra, hidden first parameter: a pointer to the object. That pointer is called **`this`**.

What you write:

```cpp
void Point::move_by(int dx, int dy) {
    x += dx;
}
p.move_by(1, 1);
```

What the compiler effectively makes of it, in C terms:

```c
void Point_move_by(struct Point* this, int dx, int dy) {
    this->x += dx;
}
Point_move_by(&p, 1, 1);
```

That's exactly your C `stack_push(&s, 1)` pattern. C++ just writes the `&s` for you. You can use `this` explicitly (`this->x`), and sometimes you have to, but usually you just write `x`.

Java has `this` too, and it means the same thing. The difference is that in Java `this` is a reference; in C++ it's a real pointer, of type `Point*`.

### 1.3 Memory: functions take no space in the object

```cpp
struct Point {
    int x;
    int y;
    int manhattan() const { return x + y; }
    void move_by(int dx, int dy) { x += dx; y += dy; }
};

static_assert(sizeof(Point) == 8);   // just the two ints
```

```
   Point p{3, 4};           (on the stack)

   +-----+-----+
   |  3  |  4  |     8 bytes: x, y. Nothing else.
   +-----+-----+
     x     y

   The code for manhattan() and move_by() exists ONCE, in the program's code,
   shared by every Point. Each call passes the address of the object it works on.
```

So a class object is laid out exactly like the C struct with the same fields. Adding member functions never makes objects bigger. (In topic 7, `virtual` functions will add one hidden pointer. That's the only exception you'll meet.)

### 1.4 The big difference from Java: objects are values

In Java, a variable of class type is always a **reference** to an object on the heap:

```java
Point p;                 // p is null. No object exists.
Point p = new Point();   // object on the heap, p refers to it
Point q = p;             // q and p refer to the SAME object
```

In C++, a variable of class type **is** the object, exactly like a C struct variable:

```cpp
Point p{3, 4};    // a real object, right here on the stack. No new.
Point q = p;      // a COPY. q and p are two separate objects.
q.x = 100;        // p.x is still 3.
```

And C++ objects can live anywhere a C struct can: on the stack, inside another object, inside a `std::vector`'s heap buffer, in a global. `new` exists in C++ (section 8), but you need it far less often than in Java, and in this course you'll almost never use it directly.

Keep this in mind for "owner vs location", which has tripped you up before: **where an object lives** (stack, heap, inside something else) is a separate question from **who is responsible for cleaning it up**. Section 7 makes the second question precise.

## 2. `public`, `private`, and the difference between `struct` and `class`

### 2.1 Access control

```cpp
class Counter {
public:
    void increment() { ++count_; }
    int value() const { return count_; }

private:
    int count_ = 0;
};

int main() {
    Counter c;
    c.increment();
    std::cout << c.value() << '\n';   // 1
    c.count_ = 50;                    // ERROR: 'int Counter::count_' is private
}
```

- **`public:`** members can be used by any code.
- **`private:`** members can be used only inside the class's own member functions.

Each label applies to everything after it, until the next label. Java puts `public`/`private` on each member; C++ uses sections.

Why bother? Because now the invariant has a fence around it. If `count_` is wrong, the bug is in one of `Counter`'s member functions, and nowhere else. For a class like `IntStack`, that means only `push`, `pop` and friends can break "`size_` is never more than `capacity_`".

### 2.2 Private is a compile-time rule only

`private` costs nothing at run time and doesn't change memory layout. It's checked by the compiler and then forgotten. (It's not a security feature: code can still reach the bytes with pointer tricks. It's a guard against mistakes, not against attackers.)

### 2.3 `struct` vs `class`

In C++, `struct` and `class` are **the same thing** with one difference: the default access.

- `struct S { int x; };`: members are `public` until you say otherwise.
- `class C { int x; };`: members are `private` until you say otherwise.

That's the entire difference. Both can have member functions, constructors, destructors, private sections, everything. The common convention, which this course follows:

- `struct` for plain bundles of data with no invariant (like topic 4's `Sensor`, or a `Point`). All public.
- `class` when there's an invariant to protect, so the data is private and the outside world uses member functions.

### 2.4 Naming convention for private data

Private data members usually get a marker so you can tell them apart from parameters and locals. This course uses a trailing underscore: `count_`, `data_`, `size_`. (Other codebases use `m_count` or `mCount`. Same idea.) It also neatly avoids clashes like a member `size` and a member function `size()`.

## 3. Splitting a class across a header and a source file

In Java, a class is written in one file, all of it. In C++, like in C, you usually split it:

- The **header** (`.h`) has the class definition: data members and member function **declarations**. Every file that uses the class includes it, because the compiler needs to know the object's layout and which functions exist.
- The **source file** (`.cpp`) has the member function **definitions** (the bodies).

```cpp
// counter.h
#pragma once

class Counter {
public:
    void increment();
    int value() const;

private:
    int count_ = 0;
};
```

```cpp
// counter.cpp
#include "counter.h"

void Counter::increment() {
    ++count_;
}

int Counter::value() const {      // const must be repeated here
    return count_;
}
```

`Counter::` says "this is the `increment` that belongs to `Counter`". Without it, you'd be defining a free function named `increment` that has nothing to do with the class, and the compiler would complain that `count_` doesn't exist. Inside the body, everything works as if you were inside the class: `count_` is the member, `this` exists, private members are accessible.

Short functions are often defined right inside the class in the header, like in section 2.1. That's allowed and common for one-liners. (A function defined inside the class is automatically `inline`, so it can sit in a header included by many `.cpp` files without "multiple definition" link errors.)

## 4. `const` member functions

You know `const` on variables and on reference parameters from topic 2. Member functions add one more place for it.

### 4.1 The problem

```cpp
class Counter {
public:
    int value() { return count_; }     // no const
private:
    int count_ = 0;
};

void print(const Counter& c) {
    std::cout << c.value() << '\n';    // ERROR
}
```

The error is something like "passing 'const Counter' as 'this' argument discards qualifiers". Here's why. `c` is a `const Counter&`, so `&c` is a `const Counter*`. But `value()`, as written, takes a hidden `Counter* this` (non-const). Passing a `const Counter*` where a `Counter*` is expected would throw away the `const`, just like passing a `const int*` to a function taking `int*` in C. The compiler refuses.

The compiler doesn't look inside `value()` to see that it only reads. It goes by the declaration.

### 4.2 The fix

```cpp
int value() const { return count_; }
```

A `const` after the parameter list means: **the hidden `this` is a `const Counter*`**. Inside the function, every member is treated as `const`, so `count_ = 5;` would be a compile error. In exchange, the function can be called on const objects and through const references.

| Function | Hidden `this` | Callable on a `Counter` | Callable on a `const Counter&` |
|---|---|---|---|
| `int value();` | `Counter*` | yes | **no** |
| `int value() const;` | `const Counter*` | yes | yes |

**Rule:** every member function that doesn't change the object gets `const`. Forgetting it isn't a problem until someone holds a `const&` to your object (which is the normal way to pass objects, from topic 2), and then nothing works.

### 4.3 What this does to `auto&` (your weak spot)

Inside a `const` member function, the members are const. That flows into `auto`:

```cpp
class Store {
public:
    bool has(std::string_view key) const {
        for (auto& e : entries_) {   // entries_ is const here, so e is const Entry&
            if (e.key == key) {
                return true;
            }
        }
        return false;
    }
private:
    std::vector<Entry> entries_;
};
```

In `has`, `entries_` is a `const std::vector<Entry>` (because `this` is const). Its elements are `const Entry`. So `auto& e` deduces **`const Entry&`**. `auto&` keeps the `const` it finds; it never strips it. Write `e.key = "x";` in that loop and you get a compile error.

Compare plain `auto e`, which makes a copy, and a copy is a new object, so it drops the `const`: `e` would be a plain `Entry`. That's the topic 2 rule again: **`auto` copies and drops top-level const; `auto&` refers and keeps const**. This is the third topic in a row it's come up, because it matters everywhere.

Writing `const auto& e` here would be clearer to a reader. It deduces the same type.

### 4.4 Returning pointers or references from a const function

If a `const` member function returns a pointer to one of the members, that pointer has to be a pointer to const:

```cpp
const std::string* Store::find(std::string_view key) const {
    for (const auto& e : entries_) {
        if (e.key == key) {
            return &e.value;    // &e.value is const std::string*
        }
    }
    return nullptr;
}
```

Returning `std::string*` from a const function would let the caller modify the object through a function that promised not to. The compiler won't allow it, because `&e.value` really is a `const std::string*` here.

## 5. Constructors

### 5.1 The idea

A **constructor** is a member function that runs automatically when an object is created. Its job is to put the object into a valid state: to establish the invariant. It has the same name as the class and no return type (not even `void`).

```cpp
class IntStack {
public:
    IntStack(std::size_t capacity);    // constructor declaration
    // ...
private:
    int* data_;
    std::size_t size_;
    std::size_t capacity_;
};

IntStack s{8};     // the constructor runs here, with capacity = 8
IntStack t;        // ERROR: no constructor takes zero arguments
```

That second line is the point. In C, `struct IntStack t;` gave you an uninitialized struct and you had to remember to call `stack_init`. Here, if every constructor needs a capacity, **there is no way** to create an `IntStack` without one. The compiler enforces what used to be a convention.

Java constructors look the same. The difference is when they run: in Java, only when you write `new`. In C++, every time an object comes into existence: a local variable, a member of another object, an element pushed into a vector, a temporary.

### 5.2 The default constructor

A constructor that takes no arguments is called the **default constructor**. It's what runs for `IntStack t;` or `IntStack t{};`.

If you write **no constructors at all**, the compiler writes a default constructor for you. That's what topic 4's `Sensor` struct had: the generated one default-constructs each member (an empty `std::string`, an empty `std::vector`).

**As soon as you write any constructor**, the compiler stops generating the default one. That's why `IntStack t;` above fails. If you want both, you write both, or ask for the generated one back:

```cpp
class Widget {
public:
    Widget(int size);
    Widget() = default;   // "give me the one you would have generated"
};
```

A warning about the generated default constructor: it **doesn't initialize `int`s, pointers, or other C types**. They're garbage, just like a local `int x;` in C. `std::string` and `std::vector` members are fine because their own default constructors run. Section 5.4 shows the easy fix.

### 5.3 The member initializer list

This is the C++ feature with no counterpart in C or Java, and it matters.

```cpp
IntStack::IntStack(std::size_t capacity)
    : data_(new int[capacity]), size_(0), capacity_(capacity) {
    // body: runs AFTER all the members above are initialized
}
```

The part after the `:` and before the `{` is the **member initializer list**. Each entry `member_(args)` constructs that member with those arguments.

You might ask why not just assign in the body like Java does:

```cpp
IntStack::IntStack(std::size_t capacity) {
    data_ = new int[capacity];
    size_ = 0;
    capacity_ = capacity;
}
```

For `int`s and pointers it ends up the same. But here's what actually happens in C++, step by step:

1. **Before the body runs**, every member is initialized. Members listed in the initializer list are initialized from it. Members not listed are default-initialized (strings and vectors become empty; `int`s and pointers are left as garbage).
2. **Then** the body runs.

So assignment in the body means "first construct it one way, then overwrite it". For a `std::string` member, that's an empty string followed by an assignment. Wasteful, but it works. For some members it's **impossible**:

- A **reference member** (`KvStore& store_;`) must be bound when it's created, and can never be re-bound. There's no "assign later" for references (topic 2). It **must** go in the initializer list.
- A **`const` member** can't be assigned after creation either.
- A member of a class type that has **no default constructor** (like `IntStack` itself, which needs a capacity) can't be default-constructed in step 1. It must be in the list.

**Rule:** initialize members in the initializer list. Use the body only for work that can't be expressed there (like printing a log line, or a loop).

### 5.4 Default member initializers

You can give a member a default value right where it's declared:

```cpp
class Session {
private:
    int commands_ = 0;    // default member initializer
    bool quit_ = false;
};
```

Any constructor that doesn't mention `commands_` in its initializer list uses `0`. A constructor that does mention it uses its own value instead. This is the easy way to make sure no `int` or `bool` member is ever garbage. Use it for every member of a C type that has an obvious starting value.

### 5.5 The trap: initialization order is declaration order

This one is in the exercise.

```cpp
class Report {
public:
    Report(int id) : id_(id), title_("report " + std::to_string(id_)) {}
private:
    std::string title_;   // declared FIRST
    int id_;              // declared SECOND
};
```

This looks like it sets `id_` first, then uses it to build `title_`. It doesn't. **Members are always initialized in the order they are declared in the class**, whatever order you write them in the initializer list. The list only says *what* each member is initialized with, not *when*.

So the real order is:

```
  1. title_ = "report " + std::to_string(id_)    <- id_ hasn't been initialized yet: garbage
  2. id_    = id
```

`title_` ends up as "report 0" or "report 32765" or whatever happened to be in that memory. Undefined behavior, no crash, no sanitizer report.

Why does C++ do this? Because destruction has to happen in exactly the reverse order of construction (section 7), and a class can have several constructors with different lists. The only order that's the same for all of them is the declaration order.

The compiler helps: `-Wall` includes `-Wreorder`, which warns "`'Report::id_' will be initialized after 'std::string Report::title_'`". Treat that warning as an error. Two ways to fix it:

- Use the **parameter** instead of the member: `title_("report " + std::to_string(id))`. The parameter `id` is always valid.
- Reorder the **declarations** so dependencies come first, and write the list in the same order.

The first fix is more robust: it doesn't break if someone reorders the members later.

### 5.6 Delegating constructors

One constructor can hand off to another, to avoid repeating code:

```cpp
class IntStack {
public:
    IntStack(std::size_t capacity) : data_(new int[capacity]), size_(0), capacity_(capacity) {}
    IntStack() : IntStack(16) {}     // "construct me as IntStack(16)"
    // ...
};
```

The default constructor's initializer list contains only the call to the other constructor. That one runs completely, then the delegating constructor's body (empty here) runs. A delegating constructor can't also list members; it's all or nothing.

Java does this with `this(16);` as the first line of the body. Same idea.

### 5.7 Ways to call a constructor

```cpp
IntStack a{8};        // brace init: the style this course uses
IntStack b(8);        // paren init: same thing here
IntStack c = IntStack{8};   // also fine: builds the object directly in c
IntStack d;           // default constructor
IntStack e{};         // default constructor
IntStack f();         // TRAP: this declares a FUNCTION named f returning IntStack
```

That last one is famous enough to have a name, the "most vexing parse". `f()` with empty parens looks like a function declaration to the compiler, so that's what it is. Braces never have this problem, which is one reason to prefer them.

## 6. Implicit and explicit conversions

This is the section that explains why `std::string s = view;` doesn't compile. Go slowly here.

### 6.1 A constructor with one argument is also a conversion

```cpp
class Meters {
public:
    Meters(double value) : value_(value) {}
    double value() const { return value_; }
private:
    double value_;
};

void run(Meters distance);
```

`Meters(double)` says "you can make a `Meters` from a `double`". C++ takes that literally: **wherever a `Meters` is needed and you give a `double`, the compiler will quietly call this constructor for you**. That's an **implicit conversion**.

```cpp
run(Meters{5.0});   // you made the Meters yourself
run(5.0);           // ALSO compiles: the compiler writes run(Meters{5.0}) for you
Meters m = 5.0;     // ALSO compiles: same conversion
```

This is the same mechanism that lets you pass a string literal to a `const std::string&` parameter: `std::string` has a constructor taking `const char*`, it isn't explicit, so the compiler calls it for you.

### 6.2 Where implicit conversions happen

Not everywhere. They happen in places where C++ says a value is **copy-initialized**, which is a fancy name for "initialized with `=` or something that acts like it":

| Situation | Example | Kind |
|---|---|---|
| `=` in a declaration | `Meters m = 5.0;` | copy-initialization |
| Passing an argument | `run(5.0);` | copy-initialization of the parameter |
| Returning a value | `return 5.0;` in a function returning `Meters` | copy-initialization of the result |
| Braces after `=`, or a bare braced return | `Meters m = {5.0};`, `return {5.0};` | copy-list-initialization |

And these are **direct-initialization**, where you name the type yourself:

| Situation | Example |
|---|---|
| Braces or parens right after the variable name | `Meters m{5.0};`, `Meters m(5.0);` |
| Naming the type in an expression | `run(Meters{5.0});` |
| A member initializer list entry | `: distance_(5.0)` |
| A cast | `static_cast<Meters>(5.0)` |

### 6.3 `explicit` switches off the implicit kind

```cpp
class Meters {
public:
    explicit Meters(double value) : value_(value) {}
    // ...
};

run(Meters{5.0});    // OK: direct
Meters a{5.0};       // OK: direct
run(5.0);            // ERROR: could not convert '5.0' from 'double' to 'Meters'
Meters b = 5.0;      // ERROR: conversion from 'double' to non-scalar type 'Meters' requested
```

An `explicit` constructor can **only be used for direct-initialization**. The compiler won't call it on its own. You have to write the type name.

That's the whole mechanism: **`explicit` constructors are ignored for copy-initialization**.

### 6.4 Now: why `std::string s = view;` fails

`std::string` has a constructor that takes a `std::string_view`. In the standard library it's declared `explicit`. (It's actually a template that accepts anything convertible to a `string_view`, but that detail doesn't change anything here.)

```cpp
std::string_view view = "hello";

std::string a{view};        // direct-initialization: explicit constructor allowed. OK.
std::string b(view);        // direct. OK.
std::string c = view;       // copy-initialization: explicit constructor IGNORED.
                            // No other way to convert. ERROR.
void take(std::string s);
take(view);                 // copy-initialization of the parameter. ERROR.
take(std::string{view});    // you named the type. OK.
```

And the other direction works implicitly:

```cpp
std::string s = "hello";
std::string_view v = s;     // OK, implicit
```

This works because `std::string` has a **conversion operator** `operator std::string_view() const`, which is a member function that says "a string can turn itself into a string_view". It isn't explicit, so the compiler uses it implicitly. (Conversion operators can be marked `explicit` too, and the same rule applies. You'll see `explicit operator bool()` in topic 8.)

**Why did the library designers choose it this way?** Look at what each conversion costs:

- `string` to `string_view`: copies a pointer and a length. Free. The view means the same characters. Implicit makes sense.
- `string_view` to `string`: allocates heap memory (if longer than the SSO buffer) and copies every character. That's real work, and the designers didn't want it happening silently every time you pass a view to a function that takes a `std::string`. So you have to ask for it by writing `std::string{view}`.

(And notice that the cheap implicit direction has its own danger, which you know from topic 3: `std::string_view v = std::string{"temp"};` compiles and dangles immediately.)

### 6.5 When should a constructor be explicit?

Implicit conversions are convenient, but each one is a place where the compiler does something you didn't write. Bugs hide there. Classic example:

```cpp
class Port {
public:
    Port(int number);    // not explicit
};

void listen_on(Port port, int backlog);

listen_on(16, 8080);     // compiles! port 16, backlog 8080. Arguments swapped, no error.
```

Make `Port(int)` explicit, and that line fails to compile, because `16` won't silently become a `Port`. The caller has to write `listen_on(Port{8080}, 16)`, which is also easier to read.

A good rule of thumb: **make every constructor that can be called with one argument `explicit`, unless all three of these are true:**

1. **Same meaning.** The argument and the class represent the same thing, just in a different form. An `int` really is a fraction (`3` is `3/1`). An `int` is not a port, a timeout or a buffer size, it's just a number that you're choosing to use as one.
2. **Nothing lost or invented.** Every value of the argument type turns into a valid object, with no information thrown away.
3. **Cheap, or at least unsurprising.** The conversion won't do something expensive the caller would want to know about.

Most single-argument constructors fail rule 1. That's why many style guides (Google's, for example, and clang-tidy's `google-explicit-constructor` check) simply say "always `explicit`, and justify any exception".

Two details that catch people:

- **Default arguments count.** `Fraction(int num, int den = 1)` can be called with one argument, so it's a converting constructor from `int`, and the question applies to it.
- **Multi-argument constructors can convert too, through braces.** `return {"localhost", port};` in a function returning `Endpoint` uses the two-argument constructor implicitly (copy-list-initialization). If that constructor is `explicit`, the line doesn't compile and you must write `return Endpoint{"localhost", port};`. Marking multi-argument constructors explicit is less common, but it's a real choice.

The standard library follows the rule: `std::vector<int> v = 5;` doesn't compile, because `vector`'s size constructor is explicit. (Imagine passing `5` to a function taking `const std::vector<int>&` and silently getting a vector of five zeros.)

## 7. Destructors

### 7.1 The idea

A **destructor** is a member function that runs automatically when an object's lifetime ends. Its job is to release whatever the object owns: free heap memory, close a file, close a socket. Its name is `~` plus the class name. No parameters, no return type.

```cpp
class IntStack {
public:
    IntStack(std::size_t capacity) : data_(new int[capacity]), size_(0), capacity_(capacity) {}
    ~IntStack() {
        delete[] data_;     // give back the array the constructor allocated
    }
    // ...
};
```

### 7.2 When it runs

You never call a destructor yourself (well, almost never). The compiler inserts the call at the right place:

| Object | Its destructor runs |
|---|---|
| A local variable | at the closing `}` of the block it was declared in, including on `return` and `break` out of the block |
| A member of another object | when that object is destroyed, right after its destructor's body |
| An element of a `std::vector` | when it's erased, or the vector is destroyed or cleared |
| A temporary like `std::string{"x"}` | at the end of the full statement it appears in (the `;`) |
| A global | after `main` returns |
| An object made with `new` | when you call `delete` on it (section 8) |

```cpp
void f() {
    IntStack a{4};
    if (something) {
        IntStack b{4};
        return;            // b's destructor runs, then a's. Both, automatically.
    }
    IntStack c{4};
}                          // c's destructor runs, then a's.
```

In C, every `return` in that function would need its own `stack_free` calls, in the right combination. Here the compiler does it, and can't get it wrong.

### 7.3 Order: reverse of construction

Objects in a block are destroyed in the **reverse** order they were created. It has to be that way: something created later might depend on something created earlier (it might hold a reference to it), so the later one must go first.

A little class that prints is the best way to see this. Try it:

```cpp
#include <iostream>
#include <string>

class Tracer {
public:
    explicit Tracer(std::string name) : name_(name) {
        std::cout << "construct " << name_ << '\n';
    }
    ~Tracer() {
        std::cout << "destroy " << name_ << '\n';
    }
private:
    std::string name_;
};

int main() {
    Tracer a{"a"};
    {
        Tracer b{"b"};
        Tracer c{"c"};
        std::cout << "end of inner block\n";
    }
    Tracer d{"d"};
    std::cout << "end of main\n";
}
```

Output:

```
construct a
construct b
construct c
end of inner block
destroy c
destroy b
construct d
end of main
destroy d
destroy a
```

Notice that **an inner `{ }` block is a tool**: it lets you choose exactly when a destructor runs. The exercise needs that.

### 7.4 Members are destroyed after the destructor body

For an object with members, the order is:

```
  construction:  members, in declaration order   ->   then the constructor body
  destruction:   the destructor body             ->   then members, in REVERSE declaration order
```

So inside your destructor's body, all the members are still alive and usable. You can read `buffer_.size()` in `~Session()` because `buffer_` is destroyed only after `~Session()`'s body finishes. After the body, the compiler destroys each member by calling its own destructor: a `std::string` member frees its heap characters, a `LineBuffer` member frees its array, and so on, automatically.

This is how cleanup composes. Topic 4's `Sensor` has a `std::string` and a `std::vector<int>`. It has no destructor written, yet destroying a `Sensor` frees both heap buffers, because the compiler-generated destructor destroys each member. When the `std::vector<Sensor>` is destroyed, it destroys each `Sensor`, which destroys each string and vector. A whole tree of heap memory, freed in the right order, and you never wrote a line of cleanup.

### 7.5 This is how `std::string` frees its memory

You asked earlier how `std::string` manages heap vs stack. Now you can see the whole picture:

```
   std::string s = "a long string, longer than fifteen characters";

   s (on the stack, 32 bytes)               heap
   +------------------+
   | ptr  -------------------------------->  "a long string, longer than..."
   | size = 45        |
   | capacity = 45    |
   +------------------+

   At the closing } of s's block, std::string's destructor runs:
       if ptr points to the heap (not to the SSO buffer inside s): delete[] the heap chars.
   Then the 32 bytes of s itself disappear with the stack frame.
```

The string object **lives** on the stack. It **owns** the heap characters. The destructor is the link: when the owner's lifetime ends, it frees what it owns. That's what "owner" means in C++: **the object whose destructor releases the resource**. Where the owner lives (stack, heap, inside a vector) is a separate question.

For a short string using SSO, the characters live inside `s` itself, on the stack. The destructor sees that and frees nothing. Same owner, different location.

### 7.6 Java comparison

Java has a garbage collector: objects are freed "at some point" after nothing refers to them, and you can't know when. Java's `finalize()` was never guaranteed to run and is now deprecated. For files and sockets, Java uses `try (var f = ...) { }` (try-with-resources), which calls `close()` at the end of the block.

C++ destructors are like try-with-resources applied to **every** object, automatically: deterministic, at a known point, in a known order. There's no garbage collector. Topic 6 (RAII) is entirely about using this on purpose.

## 8. `new` and `delete`

You need these for this topic's exercise, because a class that owns raw heap memory is the clearest way to see a destructor do its job. After this exercise, you'll go back to letting `std::vector`, `std::string` and (topic 8) smart pointers do it for you. Topic 4's "no `new` in this course" rule gets one exception: inside `LineBuffer`.

```cpp
int* one = new int{5};          // allocate ONE int, initialize it to 5
delete one;                     // free it

char* many = new char[64];      // allocate an array of 64 chars (uninitialized, like malloc)
delete[] many;                  // free an array: note the []
```

Compared to `malloc`/`free`:

- `new T` allocates **and runs T's constructor**. `delete p` runs the **destructor**, then frees. `malloc` and `free` know nothing about constructors and destructors, so never use them for class types.
- `new` doesn't need a size calculation or a cast: `new char[64]` gives a `char*`.
- If there's no memory, `new` throws `std::bad_alloc` instead of returning `nullptr`. You don't need to check for null.
- **Match them exactly.** `new` with `delete`, `new[]` with `delete[]`. Mixing them up (`delete` on something from `new[]`) is undefined behavior. ASan reports it as `alloc-dealloc-mismatch`.
- `delete nullptr;` and `delete[] nullptr;` are allowed and do nothing, like `free(NULL)`.

## 9. A class that owns memory, and the copy problem

### 9.1 Putting it together

Here's a complete version of the stack from section 0:

```cpp
class IntStack {
public:
    explicit IntStack(std::size_t capacity)
        : data_(new int[capacity]), size_(0), capacity_(capacity) {}

    ~IntStack() {
        delete[] data_;
    }

    void push(int value) {
        if (size_ == capacity_) {
            grow();
        }
        data_[size_] = value;
        ++size_;
    }

    std::size_t size() const { return size_; }

private:
    void grow() {
        std::size_t bigger = capacity_ * 2;
        int* fresh = new int[bigger];
        for (std::size_t i = 0; i < size_; ++i) {
            fresh[i] = data_[i];
        }
        delete[] data_;      // free the old array
        data_ = fresh;       // and use the new one
        capacity_ = bigger;
    }

    int* data_;
    std::size_t size_;
    std::size_t capacity_;
};
```

This is what `std::vector` does inside (topic 4, section 3.4), and it's what `LineBuffer` in the exercise does with `char`s. The constructor establishes the invariant, the member functions keep it, the destructor frees. (A capacity of 0 would break `grow`, since 0 times 2 is 0. The exercise's `LineBuffer` handles that in its constructor.)

### 9.2 The copy problem (a preview of topic 6)

What happens if you copy an `IntStack`?

```cpp
IntStack a{4};
a.push(1);
IntStack b = a;     // copy
```

You didn't write a copy constructor, so the compiler generated one. The generated copy constructor copies **each member**, like `memcpy` of a C struct. That copies the **pointer**, not the array:

```
   a: data_ -----+
      size_ 1    |
      cap_  4    +-----> [ 1 | ? | ? | ? ]   (one heap array)
                 |
   b: data_ -----+
      size_ 1
      cap_  4
```

Two objects, one array, and each one thinks it owns it. At the end of the block, `b`'s destructor runs `delete[]` on the array, then `a`'s destructor runs `delete[]` on **the same array**. Double free. ASan reports `attempting double-free`. (And before that, `a.push(2)` would write into an array `b` also uses.)

Doing copies properly is topic 6 (the "rule of three"). For now, the honest move is to forbid copying:

```cpp
class IntStack {
public:
    IntStack(const IntStack&) = delete;             // no copy construction
    IntStack& operator=(const IntStack&) = delete;  // no copy assignment
    // ...
};
```

`= delete` means "this function exists, but using it is a compile error". Now `IntStack b = a;` fails with "use of deleted function", and passing an `IntStack` by value fails too. You can still pass it by reference, which is what you'd want anyway.

The rule for this topic: **if your class has a destructor that frees something, delete the copy operations.** `LineBuffer` and `Session` in the exercise do exactly that.

## 10. `static` members

A `static` data member belongs to the **class**, not to any one object. There's exactly one copy, shared by all objects (like a global, but scoped inside the class and subject to `private`). Java's `static` fields are the same idea.

```cpp
class Tracer {
public:
    Tracer() { ++live_; }
    ~Tracer() { --live_; }
    static int live_count() { return live_; }   // static member function: no 'this'
private:
    inline static int live_ = 0;                // one int, shared by every Tracer
};

int main() {
    std::cout << Tracer::live_count() << '\n';  // 0
    {
        Tracer a;
        Tracer b;
        std::cout << Tracer::live_count() << '\n';  // 2
    }
    std::cout << Tracer::live_count() << '\n';  // 0: both destructors ran
}
```

- `inline static int live_ = 0;` declares and defines it in one go (C++17). Without `inline`, you'd also have to write `int Tracer::live_ = 0;` in exactly one `.cpp` file.
- A `static` **member function** has no `this` pointer, so it can't touch non-static members. You call it on the class: `Tracer::live_count()`.
- `static` objects don't take up space inside each object: `sizeof(Tracer)` doesn't include `live_`.

The exercise's `LineBuffer` keeps a live count like this, and the unit tests use it to check that your destructor really runs.

## 11. Reference members and lifetimes

A class can hold a reference to an object it doesn't own:

```cpp
class Session {
public:
    Session(KvStore& store) : store_(store) {}   // must be in the initializer list
private:
    KvStore& store_;    // uses the store, doesn't own it
};
```

That's the cleanest way to say "this object uses that one, but isn't responsible for it". The session's destructor doesn't destroy the store; a reference member's "destruction" does nothing to the object it refers to.

The cost: **the referred-to object must outlive the one holding the reference**. If the store is destroyed first, `store_` dangles, and any use is undefined behavior, exactly like topic 3's dangling `string_view`. In `main`, this means: declare the store **before** the session (so it's constructed first and destroyed last), and if you need the session to end before something else happens, put it in an inner block.

```cpp
int main() {
    KvStore store{5};             // created first, destroyed last
    {
        Session session{store};   // created second
        // ...
    }                             // session destroyed here; store still alive
    std::cout << store.size();    // fine
}
```

## 12. Experiments before the exercise

Do these in a scratch file. Five minutes each, and they make the exercise much easier.

1. **Tracer.** Type in the `Tracer` program from section 7.3 and run it. Then add a `Tracer` member to a second class, give that class its own printing destructor, and predict the order before running it. (Section 7.4.)
2. **Reorder.** Type in the `Report` class from section 5.5, print `title_` from a member function, compile with the course flags, and read the warning. Then fix it both ways.
3. **const.** Write a class with a non-const `value()`, call it through a `const&`, and read the error message. Add `const` and watch it go away.
4. **explicit.** Type in `Meters` and `run` from section 6.1. Try all three calls with and without `explicit`. Then try `std::string s = view;` and `std::string s{view};` and read both outcomes.
5. **Double free.** Type in `IntStack` from section 9.1 *without* the `= delete` lines. Write `IntStack b = a;` and run with ASan. Read the report: it shows where the memory was first freed and where the second free happened. Then add the `= delete` lines and read the compile error instead.

## Summary

- A class is a C struct whose functions live inside it. Member functions get a hidden `this` pointer. They take no space in the object.
- C++ objects are values, like C structs, not references like Java. `Point q = p;` copies.
- `private` members can only be used by the class's own functions. `struct` and `class` differ only in default access. Use `class` when there's an invariant.
- Mark every member function that doesn't modify the object `const`. Inside one, members are const, so `auto&` deduces a `const` reference.
- Constructors put an object into a valid state; you can't create an object without one running. Writing any constructor removes the generated default constructor.
- Initialize members in the initializer list. Members are initialized in **declaration order**, not list order. Heed `-Wreorder`.
- Give C-type members default member initializers (`int count_ = 0;`).
- A constructor callable with one argument is an implicit conversion unless it's `explicit`. `explicit` constructors are used only when you name the type (direct-initialization). Default to `explicit`; allow implicit only for same-meaning, lossless, cheap conversions.
- `std::string s = view;` fails because `string`'s `string_view` constructor is explicit (it allocates). `std::string_view v = s;` works because `string` has an implicit conversion operator (it's free).
- Destructors run automatically at the end of an object's lifetime, in reverse order of construction. Members are destroyed after the destructor body, in reverse declaration order.
- The owner of a resource is the object whose destructor releases it. That's separate from where the object lives.
- `new`/`delete` construct and destroy; match `new[]` with `delete[]`.
- A class whose destructor frees memory must not be copied with the generated copy operations: `= delete` them until topic 6.
- A reference member must be initialized in the initializer list, and the object it refers to must outlive the holder.
