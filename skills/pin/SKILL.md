---
name: pin
description: Write, compile, run, and optimize nanopin / Pin v0.2 programs (`.pin` files). Use whenever a task touches `.pin` files, `std.pin`, `pin.c`, or `SPEC.md`.
---

# nanopin (Pin v0.2)

Ultra-small, agent-first language using common 1-token keywords (`fn`, `let`, `if`, `else`, `for`, `while`, `return`, `type`, `use`, `const`, `extern`) that transpiles 1:1 to C99 and compiles into tiny native executables. No GC, no runtime, no hidden allocations.

## Build the Compiler
```sh
cc -std=c99 -O2 -Wall -Wextra -Werror pin.c -o pin
```
Override C compiler with `PIN_CC=clang`. Set `PIN_STD=/dir` if `std.pin` is not beside the `pin` binary.

## CLI
- `pin <file.pin> [--check] [--strict] [--asan] [-O0..-O3] [-lLIB ...] [-- args...]` (shorthand for `pin run`)
- `pin build <file.pin> [-o out] [--check] [--strict] [--asan] [-O0..-O3] [-lLIB -LDIR -IDIR -DDEF -pthread]`
- `pin run <file.pin> [--check] [--strict] [--asan] [-O0..-O3] [-lLIB -LDIR -IDIR -DDEF -pthread] [-- args...]`
- `pin c <file.pin>` (emit generated C99 with `#line` directives)

## Syntax Reference
| Form | Meaning | C99 output |
|---|---|---|
| `use "std.pin"` / `use <raylib.h>` | Include `.pin` module (include-once) or C header | inline / `#include` |
| `type Name { a: i64, b: f64 }` | Struct (comma optional) | `typedef struct { ... } Name;` |
| `fn name(a: i64) -> i64 { ... }` | Function (`-> ret` omitted = `void`) | `int64_t name(int64_t a) { ... }` |
| `fn main() { ... }` | Entry point (auto-returns `0`) | `int main() { ... return 0; }` |
| `extern name(a: *char, ...) -> i32` | Extern C declaration | `int32_t name(char* a, ...);` |
| `const NAME: i64 = 200` | Module constant | `static const int64_t NAME = 200;` |
| `let x: i64 = 0` | Mutable local (omit `= expr` for `{0}`) | `int64_t x = 0;` |
| `if c { ... } else if c2 { ... } else { ... }` | Branching | `if / else if / else` |
| `while cond { ... }` | While loop | `while (cond) { ... }` |
| `for i: i64 = 0..n { ... }` | Range loop `[0, n)` | `for (int64_t i = 0; i < n; i++)` |
| `return expr` / `return` | Return | `return expr;` / `return;` |
| `break` / `continue` | Loop control | `break;` / `continue;` |

Types: `i8` `i32` `i64` `u8` `u32` `u64` `f32` `f64` `bool` `str` (`const char*`) `void`, pointers `*T`, fixed arrays `T[N]`, user structs.

Standard C operators (`!`, `? :`, `~`, `^`) all work normally inside expressions.

## Preamble Helpers (always available)
- `pi(x)`, `pf(x)`, `ps(x)`
- `pin_str(dst, "literal")`, `pin_i64(dst, x)`
- `pin_at(arr, idx, len)` (bounds-checked with `--check`)
- `pin_vec_push(vec, val)`, `pin_vec_free(vec)`
- `PinMap` (`u64 -> i64`): `pin_map_set`, `pin_map_get`, `pin_map_del`, `pin_map_free`
- C headers already included: `<stdbool.h>`, `<stdint.h>`, `<stdio.h>`, `<stdlib.h>`, `<string.h>`

## Standard Library (`use "std.pin"`)
- `Str`: `str_reserve`, `str_push`, `str_push_n`, `str_push_c`, `str_push_i64`, `str_cstr`, `str_clear`, `str_free`
- String ops: `str_eq`, `str_starts_with`, `str_ends_with`, `str_contains`, `str_split -> VecStr`, `parse_i64`
- `VecI64`: `vec_i64_push`, `vec_i64_get`, `vec_i64_set`, `vec_i64_pop`, `vec_i64_free`
- `VecStr`: `vec_str_push`, `vec_str_free`
- File I/O: `file_exists`, `read_file -> Str`, `write_file -> bool`
- Math: `min_i64`, `max_i64`, `clamp_i64`, `abs_i64`

## Pitfalls
- Pin scalar casts like `(i64)x`, `(u64)x`, `(f64)x` are rewritten to C99 types automatically; C pointer casts like `(char*)p` or `(unsigned char)c` also work.
- Run `pin --asan file.pin` during development to enable `--check` bounds checks plus AddressSanitizer and UBSan (catches leaks, use-after-free, and UB).
- Run `pin --strict file.pin` for `-Wall -Wextra` warnings, or `pin c file.pin` to inspect emitted C99.
