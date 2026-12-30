# nanopin (Pin v0.2) — Common-Word C99 Language + stdlib

Minimal, token-efficient language using familiar 1-token keywords (`fn`, `let`, `if`, `else`, `for`, `while`, `return`, `type`, `use`, `const`, `extern`) that transpiles 1:1 to C99. No GC, no runtime, no hidden allocations.

Because `!`, `?`, `~`, and `^` are no longer control-flow keywords, all standard C operators (`!flag`, `cond ? a : b`, `~mask`, `a ^ b`) work naturally everywhere.

## CLI
- `pin <file.pin> [--check] [--strict] [--asan] [-O0..-O3] [-lLIB ...] [-- args...]` (shorthand for `pin run`)
- `pin build <file.pin> [-o out] [--check] [--strict] [--asan] [-O0..-O3] [-lLIB -LDIR -IDIR -DDEF -pthread]`
- `pin run <file.pin> [--check] [--strict] [--asan] [-O0..-O3] [-lLIB -LDIR -IDIR -DDEF -pthread] [-- args...]`
- `pin c <file.pin>` emits generated C99 (with `#line` directives) to stdout

`--check` enables array bounds checks with `.pin` file:line diagnostics. `--strict` enables `-Wall -Wextra`. `--asan` enables AddressSanitizer + UBSan + `--check`. Duplicate top-level `type`/`const`/`fn` names are rejected before invoking `cc`, and Pin scalar casts like `(i64)x` / `(u64)x` are rewritten to C99 types automatically.

Override compiler with `PIN_CC=clang`. Set `PIN_STD=/path/to/pin` if `std.pin` is not beside the `pin` binary.

## Types
`i8` `i32` `i64` `u8` `u32` `u64` `f32` `f64` `bool` `str` (`const char*`) `void`
Pointers: `*T` (e.g. `*char`, `*FILE`). Fixed arrays: `T[N]`. User structs by name.

## Top-Level Declarations
- `use "std.pin"` / `use "util.pin"` (include-once module; checks source dir, `PIN_STD`, then `pin` binary dir)
- `use <raylib.h>` / `use "game.h"` (`#include`)
- `type Name { field: type, field2: type }` (comma optional)
- `fn name(a: type, b: type) -> ret { ... }` (omit `-> ret` for `void`; `fn main()` auto-returns `0`)
- `extern name(a: type, ...) -> ret`
- `const NAME: type = expr`

## Statements
- `let name: type = expr` (omit `= expr` for zero-init `{0}`)
- `lhs = expr`
- `if cond { ... } else if cond2 { ... } else { ... }`
- `while cond { ... }`
- `for i: type = start..end { ... }` (`[start, end)`)
- `return expr` / `return`
- `break` / `continue`
- `fn(args)`
- `// line comment`

## Built-in Preamble Helpers
- `pi(i64)`, `pf(f64)`, `ps(str)`
- `pin_str(dst, "literal")`, `pin_i64(dst, i64)`
- `pin_at(arr, idx, len)` (raw index by default; bounds-checked under `--check`)
- `pin_vec_push(vec, val)` / `pin_vec_free(vec)`
- `PinMap` (`u64 -> i64`): `pin_map_set`, `pin_map_get`, `pin_map_del`, `pin_map_free`

## Standard Library (`use "std.pin"`)
- **Strings (`Str`):** `str_reserve`, `str_push`, `str_push_n`, `str_push_c`, `str_push_i64`, `str_cstr`, `str_clear`, `str_free`, `str_eq`, `str_starts_with`, `str_ends_with`, `str_contains`, `str_split`, `parse_i64`
- **Vectors:** `VecI64` (`vec_i64_push`, `vec_i64_get`, `vec_i64_set`, `vec_i64_pop`, `vec_i64_free`), `VecStr` (`vec_str_push`, `vec_str_free`)
- **File I/O:** `file_exists(path)`, `read_file(path) -> Str`, `write_file(path, data, len) -> bool`
- **Math:** `min_i64`, `max_i64`, `clamp_i64`, `abs_i64`
