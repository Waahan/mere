# Mere

A very simple programming language.

## Building

No dependencies other then a standard C++ 23 compiler.

```bash
mkdir build
cd build
cmake -DCMAKE_BUILD_TYPE=Release ..
cmake --build .
```

## Design Goals

* Reference counting memory managment to avoid garbage collector stalls
* Optimization favouring longer running code
* Static typing with optional dynamic typing support with dyn type
* Precompiling to bytecode then run a bytecode vm interpreter/maybe a JIT compiler later on
* Kotlin like syntax
* Some of rust features for program behavior(i. e. integer overflow warning) while avoiding borrow checker issues with reference counting
* Rust like error handling
* Nonprototype C++/java classes
* Easy native binding interface
* Inspiration from Kotlin, Rust and Swift

## TODO

* Add GNU readline to REPL on linux builds
* Errors using line output
* Check compile status result
* Switch statement quick overhall(add ||, each case gets a block scope, and default anywhere once)
* Static methods/fields

* Add different number literals
* Add string escape sequences
* Add /**/ comments

* Add auto casting for string concanation
* Add modulus
* Add integer type
* Add bitwise operators
* Add casting
* Add const variables

* Add arrays
* Add hash maps

* Have a chunk validation pass
