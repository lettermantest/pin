# Pin (📌) v0.1 — Agent-First Native Language

Minimal, regular, low-token language that transpiles 1:1 to C99 for fast compile, fast runtime, and minimal RAM. No GC, no runtime, no hidden allocations.

## CLI
- `pin <file.pin> [--check] [-O0..-O3] [-lLIB ...] [-- args...]` — auto-build and run (shorthand for `pin run`).
- `pin build <file.pin> [-o out] [--check] [-O0..-O3] [-lLIB -LDIR -IDIR -DDEF -pthread]` — transpile and compile to native executable (default `-o` strips `.pin`, default `-O2`, compiler overridable via `PIN_CC`).
- `pin run <file.pin> [--check] [-O0..-O3] [-lLIB -LDIR -IDIR -DDEF -pthread] [-- args...]` — build to a temp binary, run it, remove it.
- `pin c <file.pin>` — emit generated C99 (with `#line` directives) to stdout.

## Types
`i8` `i32` `i64` `u8` `u32` `u64` `f32` `f64` `b` (bool) `s` (`const char*`) `v` (void)
Pointers: `*T` (e.g. `*i64`). Fixed arrays: `T[N]` (e.g. `i64[8]`). User structs by name.

## Top-Level Declarations
- Include module or C header: `I "util.pin"` (include-once, relative to file), `I <raylib.h>`, or `I "game.h"`
- Struct: `T Name { field: type, field2: type }` (comma optional)
- Function: `F name(a: type, b: type) -> ret { ... }` (omit `-> ret` for `void`; `F main() -> i32` or `F main()`)
- Extern C: `E name(a: type) -> ret` (use `...` for variadic C functions)
- Const: `C NAME: type = expr`

## Statements
- Local var: `v name: type = expr` (omit `= expr` for zero-init `{0}`)
- Assign: `lhs = expr`
- If / else-if / else: `? cond { ... } ! ? cond2 { ... } ! { ... }`
- While: `~ cond { ... }`
- Range for (`[start, end)`): `~ i: type = start..end { ... }`
- Return: `^ expr` or `^`
- Break / continue: `brk` / `nxt`
- Expr / call: `fn(args)`
- Comments: `// line comment`

## Built-in Inline Helpers (emitted in C preamble)
- `pi(i64)` — print integer + newline
- `pf(f64)` — print float + newline
- `ps(s)` — print string + newline
- `pin_str(dst, "literal")` — compile-time-length `memcpy` into `dst`, returns bytes written
- `pin_i64(dst, i64)` — fast 2-digit-LUT decimal append into `dst`, returns bytes written
- `pin_at(arr, idx, len)` — array index; raw `arr[idx]` by default, aborts with `.pin` file:line under `--check`
- `pin_vec_push(vec, val)` / `pin_vec_free(vec)` — dynamic array helpers for any `{ data: *T, len: u64, cap: u64 }` struct
- `PinMap` (`v m: PinMap`) — built-in `u64 -> i64` open-addressing hash map (zero-cost when unused): `pin_map_set(&m, k, v)`, `pin_map_get(&m, k, &out) -> bool`, `pin_map_del(&m, k) -> bool`, `pin_map_free(&m)`

## Expressions
Standard C expressions: `+ - * / % == != < <= > >= && || & | ^ << >>`, unary `! - ~ * &`, postfix `()` `[]` `.` `->`, literals (`42`, `3.14`, `"str"`, `'c'`, `true`, `false`).
Casting uses C syntax `(type)expr` or Pin scalar type names inside parens are rewritten? Use standard C cast `(int64_t)expr` or helper functions.
