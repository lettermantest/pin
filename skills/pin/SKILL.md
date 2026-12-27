---
name: pin
description: Write, compile, run, and optimize Pin (📌) programs (`.pin` files). Use whenever a task touches `.pin` files, the `pin` CLI (`pin build`, `pin run`, `pin c`), `pin.c`, or `SPEC.md`.
---

# Pin (📌)

Ultra-small, agent-first language that transpiles 1:1 to C99 and compiles via `cc` (`gcc`/`clang`) into tiny native executables. No GC, no runtime, no hidden allocations.

## Build the Compiler
If `pin` is not built yet:
```sh
cc -std=c99 -O2 -Wall -Wextra -Werror pin.c -o pin
```
Transpiling takes ~2 ms; total build time is dominated by `cc` (~120–150 ms with `-pipe`). Override C compiler with `PIN_CC=clang` (or `gcc`, `tcc`).

## CLI
- `pin <file.pin> [--check] [-O0..-O3] [-lLIB ...] [-- args...]` — auto-build and run (default shorthand).
- `pin build <file.pin> [-o out] [--check] [-O0..-O3] [-lLIB -LDIR -IDIR -DDEF -pthread]` — transpile + compile native exe (default `-o` strips `.pin`, default `-O2`).
- `pin run <file.pin> [--check] [-O0..-O3] [-lLIB -LDIR -IDIR -DDEF -pthread] [-- args...]` — compile to temp binary, run it, delete it.
- `pin c <file.pin>` — emit generated C99 (with `#line` source maps) to stdout.

## Syntax Reference (LL(1), brace-delimited, no indentation rules)

### Top-level declarations
| Form | Meaning | C99 output |
|---|---|---|
| `I "util.pin"` | Include Pin module (once, relative) | Inlined top-level items |
| `I <raylib.h>` / `I "foo.h"` | Include C header | `#include <raylib.h>` |
| `T Name { a: i64, b: f64 }` | Struct (comma optional) | `typedef struct { int64_t a; double b; } Name;` |
| `F name(a: i64) -> i64 { ... }` | Function (`-> ret` omitted = `void`) | `int64_t name(int64_t a) { ... }` |
| `F main() { ... }` | Entry point (auto-returns `0`) | `int main() { ... return 0; }` |
| `E name(a: *char, ...) -> i32` | Extern C declaration (`...` allowed) | `int32_t name(char* a, ...);` |
| `C NAME: i64 = 200` | Module constant | `static const int64_t NAME = 200;` |

### Types (declarations, params, return types, struct fields)
`i8` `i32` `i64` `u8` `u32` `u64` `f32` `f64` `b` (`bool`) `s` (`const char*`) `v` (`void`)
Pointers: `*T` (e.g. `*char`, `*FILE`). Fixed arrays: `T[N]` (e.g. `char[65536]`). User structs by name.

### Statements
| Form | Meaning |
|---|---|
| `v x: i64 = 0` | Mutable local (omit `= expr` for `{0}` zero-init) |
| `x = expr` | Assignment (`id`, `a.b`, `arr[i]`, `*p`) |
| `? cond { ... } ! ? c2 { ... } ! { ... }` | `if` / `else if` / `else` |
| `~ cond { ... }` | `while` loop |
| `~ i: i64 = 0..n { ... }` | `for (int64_t i = 0; i < n; i++)` |
| `^ expr` / `^` | `return expr;` / `return;` |
| `brk` / `nxt` | `break;` / `continue;` |
| `fn(args)` | Expression / call statement |
| `// comment` | Line comment (`;` also ignored as whitespace) |

## Built-in Inline Helpers (emitted in every file)
- `pi(x)` — print `int64_t` + newline
- `pf(x)` — print `double` + newline
- `ps(x)` — print `const char*` + newline
- `pin_str(dst, "literal")` — compile-time-length `memcpy` into `dst`, returns bytes written
- `pin_i64(dst, x)` — fast 2-digit-LUT decimal append into `dst`, returns bytes written
- `pin_at(arr, idx, len)` — zero-cost `arr[idx]`; bounds-checked with `.pin` file:line under `--check`
- `pin_vec_push(vec, val)` / `pin_vec_free(vec)` — dynamic array ops for any `{ data: *T, len: u64, cap: u64 }` struct
- `PinMap` (`v m: PinMap`) — built-in `u64 -> i64` hash map (splitmix64, zero-cost when unused): `pin_map_set(&m, k, v)`, `pin_map_get(&m, k, &out) -> bool`, `pin_map_del(&m, k) -> bool`, `pin_map_free(&m)`

## Standard Headers Already Included
Every generated C99 file already includes `<stdbool.h>`, `<stdint.h>`, `<stdio.h>`, `<stdlib.h>`, `<string.h>`. Call `memcpy`, `strlen`, `fopen`, `fwrite`, `fclose`, `snprintf`, `malloc`, `free`, etc. directly — do **not** redeclare them with `E`.

## Fast-Code Rules & Pitfalls
1. **Hot text/HTML loops:** use `pin_str(buf + pos, "...")` and `pin_i64(buf + pos, n)` instead of `snprintf` (~5× faster).
2. **Casts inside expressions:** expressions pass straight through to C99, so write `(int64_t)x`, `(uint64_t)x`, `(unsigned char)c` — **not** `(i64)x` or `(u64)x`.
3. **Bitwise XOR `^`:** valid mid-line (`x = x ^ (x >> 13)`). Only starts a `return` statement at the beginning of a line.
4. **No Pin-level typechecker:** type/bounds errors come from `cc`. On a cryptic error, run `pin c file.pin` and inspect the emitted line.
5. **Memory safety:** Pin has no bounds checks and no GC. Keep buffers sized explicitly (e.g. `v buf: char[65536]`) and guard lengths in loops.
6. **Struct/array literals:** `v a: V2 = {3, 4}` works directly.

## Minimal Complete Example
```pin
T V2 {
    x: i64
    y: i64
}

F dot(a: V2, b: V2) -> i64 {
    ^ a.x * b.x + a.y * b.y
}

F main() {
    v a: V2 = {3, 4}
    v b: V2 = {5, 6}
    pi(dot(a, b)) // 39

    v buf: char[128]
    v pos: u64 = 0
    pos = pos + pin_str(buf + pos, "sum=")
    pos = pos + pin_i64(buf + pos, 12345)
    buf[pos] = 0
    ps(buf) // sum=12345
}
```

## Verify Loop
1. Write or edit `file.pin`.
2. Run `./pin run file.pin` (or `./pin build file.pin -O3 -o out && ./out`).
3. Confirm exit code `0` and expected output; if `cc` fails, inspect `./pin c file.pin`.
