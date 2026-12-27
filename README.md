<p align="center">
  <img src="docs/logo-wordmark.svg" alt="nanopin" width="360">
</p>

# nanopin (Pin v0.2)

Ultra-small, agent-first programming language built for smaller work: tiny single-file native tools, benchmarks, and tight hot loops. Uses common 1-token keywords (`fn`, `let`, `if`, `else`, `for`, `while`, `return`, `type`, `use`, `const`, `extern`), ships with a lightweight standard library (`std.pin`), and transpiles 1:1 to C99 with no GC, no runtime, and no hidden allocations.

**Site & Benchmarks:** https://lettermantest.github.io/pin/ (generated with [`site.pin`](site.pin))

## Build & Run

```sh
cc -std=c99 -O2 -Wall -Wextra -Werror pin.c -o pin
./pin run examples/hello.pin
./pin run examples/std_demo.pin
./pin build examples/demo.pin -O3 -o demo
./pin c examples/hello.pin
```

Override the C compiler with `PIN_CC=clang` (default: `cc`). Add `--check` for bounds checking with `.pin` file:line diagnostics.

## Standard Library

Include with `use "std.pin"`:

- **Strings (`Str`):** dynamic buffer, `str_push`, `str_push_i64`, `str_eq`, `str_starts_with`, `str_ends_with`, `str_contains`, `str_split`, `parse_i64`
- **Vectors:** `VecI64` and `VecStr`
- **File I/O:** `file_exists`, `read_file`, `write_file`
- **Math:** `min_i64`, `max_i64`, `clamp_i64`, `abs_i64`
- **Hash map (preamble):** `PinMap` (`u64 -> i64`)

## Agent Skill

Give your agent this prompt to install the nanopin skill:

```text
Install the Pin skill from https://raw.githubusercontent.com/lettermantest/pin/main/skills/pin/SKILL.md into your global skills directory as `pin/SKILL.md`.
```

Or copy [skills/pin/SKILL.md](skills/pin/SKILL.md) into `~/.gemini/config/skills/pin/SKILL.md` (or `~/.agents/skills/pin/SKILL.md`).

## Spec & Benchmarks

- Language spec: [SPEC.md](SPEC.md)
- Examples: `examples/`
- Static HTML generator benchmark vs Rust and Blood (200 cards × 2,000 renders = 32.8 MB, identical SHA-256):
  - Pin (`pin_str` + `pin_i64`, `gcc -O3`): **15.40 ms** runtime, **150.9 ms** compile, **16.4 KB** binary
  - Blood (`push_str` + `push_i64`): **29.86 ms** runtime, **70.0 ms** warm / **1,783.5 ms** cold compile, **198.1 KB** binary
  - Rust (`rustc -O`, `write!`): **50.17 ms** runtime, **313.6 ms** compile, **449.5 KB** binary
