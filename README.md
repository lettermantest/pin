# Pin 📌

Ultra-small, agent-first programming language that transpiles 1:1 to C99 and compiles into tiny native executables. No GC, no runtime, no hidden allocations.

## Build & Run

```sh
cc -std=c99 -O2 -Wall -Wextra -Werror pin.c -o pin
./pin run examples/hello.pin
./pin build examples/demo.pin -O3 -o demo
./pin c examples/hello.pin
```

Override the C compiler with `PIN_CC=clang` (default: `cc`).

## Agent Skill

Install [skills/pin/SKILL.md](skills/pin/SKILL.md) into your agent's skills directory (for example `~/.gemini/config/skills/pin/SKILL.md` or `~/.agents/skills/pin/SKILL.md`) so any agent can write, build, and optimize `.pin` programs immediately.

## Spec & Benchmarks

- Language spec: [SPEC.md](SPEC.md)
- Examples: `examples/`
- Static HTML generator benchmark vs Rust and Blood (200 cards × 2,000 renders = 32.8 MB, identical SHA-256):
  - Pin (`pin_str` + `pin_i64`, `gcc -O3`): **15.40 ms** runtime, **150.9 ms** compile, **16.4 KB** binary
  - Blood (`push_str` + `push_i64`): **29.86 ms** runtime, **70.0 ms** warm / **1,783.5 ms** cold compile, **198.1 KB** binary
  - Rust (`rustc -O`, `write!`): **50.17 ms** runtime, **313.6 ms** compile, **449.5 KB** binary
