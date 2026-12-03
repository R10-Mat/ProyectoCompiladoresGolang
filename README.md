# Go Subset to x86-64 Compiler (C++20)

![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?style=flat-square&logo=c%2B%2B)
![Target](https://img.shields.io/badge/Target-x86--64%20(AT%26T%20%2F%20SysV%20ABI)-4EAA25?style=flat-square&logo=linux)
![Build](https://img.shields.io/badge/Build-CMake-064F8C?style=flat-square&logo=cmake)
![License](https://img.shields.io/badge/License-MIT-yellow?style=flat-square)

A native compiler implemented from scratch in **C++20** for a statically-typed subset of **Go**, generating **x86-64 assembly (AT&T syntax)** compliant with the **Linux/System V AMD64 ABI**.

---

## Key Features

- **Type System & Data Structures:** Supports `int`, `float64`, `bool`, `string`, fixed-size arrays (`[N]T`), structs with receiver methods (`func (r *T) Method()`), and explicit pointers (`*T`, `&x`, `*p`).
- **Control Flow:** Full support for `if / else if / else`, `for` loops , `switch / case / default` , `break`, and `continue`.
- **5-Pass Semantic Analyzer:** Resolves forward declarations, mutually recursive struct definitions, function/method signatures, compile-time constant evaluation (`const` expressions & array lengths), and lexically scoped symbol tables (`Environment<T>`).
- **Optimizations:** Compile-time **constant folding** (`tryConstFoldInt` / `tryConstFoldFloat`) for arithmetic expressions and inline power loops.
- **Native Code Generation:** Direct emission of x86-64 assembly using SSE2 instructions (`%xmm0–%xmm7`) for `float64` operations, `calloc`-backed zero-initialized heap allocations for structs/arrays, and dynamic string concatenation via `libc`.

---

## Compiler Architecture & Pipeline

The compiler follows a classic 4-stage pipeline decoupled via the **Visitor Design Pattern** (double dispatch across 38 AST node types):

```text
  Source File (.go / .txt)
         │
         ▼
  ┌─────────────────┐
  │  1. Scanner     │  Finite-state lexer (multi-base numbers, raw/interpreted strings)
  └────────┬────────┘  ──► Token stream & debug token dump
           ▼
  ┌─────────────────┐
  │  2. Parser      │  LL(1) recursive-descent parser with composite literal disambiguation
  └────────┬────────┘  ──► Abstract Syntax Tree (AST)
           ▼
  ┌─────────────────┐
  │  3. TypeChecker │  5-pass static analysis, type inference & scoped symbol resolution
  └────────┬────────┘  ──► Validated AST + function frame slot counts
           ▼
  ┌─────────────────┐
  │  4. GenCode     │  Accumulator-based x86-64 AT&T emitter (SysV AMD64 ABI)
  └────────┬────────┘
           ▼
    output_N.s (Ready for GCC / GNU Assembler)
```

### Repository Layout

```text
go-to-x86-compiler/
├── include/               # Header files (token.h, scanner.h, ast.h, visitor.h, Semantic_types.h, Enviroment.h, parser.h, TypeCheker.h, GenCode.h)
├── src/                   # Core implementation & self-contained CLI driver (main.cpp)
├── inputs/                # Test suite source files (input1.txt .. inputN.txt)
├── bench/                 # Performance & optimization benchmark suites
├── scripts/               # Visualization & metrics scripts (resultados.py)
├── docs/                  # Formal grammar, deep-dive technical docs & benchmark plots
├── CMakeLists.txt         # CMake build configuration (C++20)
└── LICENSE
```

---

## Backend Design & x86-64 ABI Details

- **Calling Convention:** System V AMD64 ABI — passes the first 6 integer/pointer arguments in `%rdi, %rsi, %rdx, %rcx, %r8, %r9` and the first 8 `float64` arguments in `%xmm0..%xmm7`. Methods implicitly bind the receiver to `%rdi`.
- **Stack Frame Management:** Each function aligns `%rsp` to a 16-byte boundary and addresses local variables via negative offsets from `%rbp` (`-8(%rbp)`, `-16(%rbp)`, ...).
- **Memory Model:** Structs and arrays are allocated on the heap via `calloc` (8 bytes per field/element) to guarantee Go's zero-value initialization semantics and uniform pointer passing.
- **Package Initialization:** Global `var` and `const` initializers are collected into a synthetic `__init_globals` routine invoked automatically at the entry of `main`.

### Code Generation Example

**Input (Go subset):**
```go
func suma(a int, b int) int {
    return a*a + b
}
```

**Generated Output (`x86-64` AT&T Assembly):**
```asm
.globl suma
suma:
  pushq %rbp
  movq  %rsp, %rbp
  subq  $528, %rsp
  movq  %rdi, -8(%rbp)     # param a
  movq  %rsi, -16(%rbp)    # param b
  movq  -8(%rbp), %rax
  pushq %rax
  movq  -8(%rbp), %rax
  movq  %rax, %rcx
  popq  %rax
  imulq %rcx, %rax         # a * a
  pushq %rax
  movq  -16(%rbp), %rax
  movq  %rax, %rcx
  popq  %rax
  addq  %rcx, %rax         # (a * a) + b
  jmp   .end_suma
  movq  $0, %rax
.end_suma:
  leave
  ret
```

---

## Build & Usage

### Prerequisites
- **Compiler:** `g++` or `clang++` supporting **C++20**
- **Build System:** `CMake` (>= 3.20)
- **Assembler/Linker (for running generated `.s` binaries):** `gcc` on Linux x86-64 or WSL2

### Building the Compiler
```bash
cmake -B build
cmake --build build
```

### Running the Compiler
The binary supports both **batch execution** (processes all `inputs/inputN.txt` files automatically) and **single-file compilation**:

```bash
# 1. Batch mode: compiles all test cases in inputs/ and writes logs, tokens & .s files to outputs/
./build/goc

# 2. Single-file mode: compiles a specific source file
./build/goc inputs/input1.txt

# 3. Assemble and run the generated x86-64 code (Linux / WSL2)
gcc -no-pie outputs/output_1.s -o program
./program
```

---

## Benchmarks & Optimization

Constant folding optimization impact and compilation throughput across test suites:

![Benchmark Results](docs/grafico_benchmark.png)

---

## Known Scope & Limitations

- **Value Semantics:** Structs and arrays are passed and assigned by reference (heap pointer) rather than deep value copy.
- **Memory Management:** No garbage collector is linked; heap allocations (`calloc`/`malloc`) persist for the lifetime of the process.
- **Language Subset:** Concurrency primitives (`goroutines`, `channels`, `select`), `interfaces`, `defer`, closures, and multi-value returns are outside the implemented subset.
- **Register Spilling:** Functions are limited to the ABI register quota (up to 6 integer and 8 floating-point arguments).

---

## Authors & Contributors

Developed as a collaborative Systems & Compilers engineering project at **UTEC (Universidad de Ingeniería y Tecnología)**:

- **Bruno Vega** ([@bruno-vega-11](https://github.com/bruno-vega-11)) — *Statements, Control Flow (`if`, `for`, `switch`), & AST/Codegen Pipeline*
- **Rayhan Matos** ([@R10-Mat](https://github.com/R10-Mat)) — *Top-Level Declarations, Structs, Methods, & Type System*
- **Nicolas Diaz** ([@DiazBv](https://github.com/DiazBv))— *Expression Parsing, Operator Precedence, & Semantic Type Checking*