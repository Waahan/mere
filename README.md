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

## Grammer

### Literals

```
true | false | 123 | .12 | "String" | null
```

### Expressions

```
value1 + value2
num1 - num2
num1 * num2
num1 / num2
-num

num1 < num2
num1 <= num2
num1 > num2
num1 >= num2

value == value

!value

value and value
value or value

(value1 + value2)

(value) ? value1 : value2
```

### Statements

```
let variableName = value;
variableName += value;
variableName -= value;
variableName *= value;
variableName

{
    let q = "local";
}

if(condition1) {
    print "condition1";
} else if(condition2) {
    print "condition2";
} else if(condition3) {
    print "condition3";
} else {
    print "else";
}

switch(value) {
    case 1:
        print "One";

    case 2:
        print "Two";

    default:
        print "Default";
}

while(condition) {
    print "Looping";
}

for(let a = 0; a < 10; a += 1)
    print a;

fun thrice(fn) {
    for(let a = 0; a < 3; a += 1)
        fn(a);
}

thrice(fun (a) { print a; });

fun returnFunction() {
    let outside = "outside";

    fun inner() {
        print outside;
    }

    return inner;
}

class Person {
    fun init(name) {
        this.name = name;
    }

    fun printName() {
        print "My name is " + this.name;
    }
}

class Manager : Person {
    fun printName() {
        super.printName();
        print "And I am a manager";
    }
}

let person = Person("Jane");
person.printName();

let saysName = person.printName;
saysName();

let manager = Manager();
manager.printName();

print time();

```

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
* Add modules

* Have a chunk validation pass
