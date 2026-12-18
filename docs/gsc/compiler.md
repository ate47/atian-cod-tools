---
title: Compiler
layout: default
parent: GSC
nav_order: 2
---

# Compiler
{: .no_toc }

The GSC compiler (`gscc`) compiles `.gsc` (server) and `.csc` (client) source files into compiled
scripts for a game VM. The accepted language is described in the [syntax page]({% link gsc/syntax.md %}).

1. TOC
{:toc}

## Usage

```text
acts gscc [options] (input...)
```

The game is required (`-g`), run `acts gscc -h` to get the list of the games and platforms supported
by your build.

```pwsh
# Compile my_script.gsc into a Cold War script
acts gscc my_script.gsc -g cw

# Compile my_script.gsc into a Cold War script for PS
acts gscc my_script.gsc -g cw -p ps

# Compile a directory (recursively) into out\my_mod.gscc
acts gscc scripts -g cw -o out\my_mod
```

## Inputs and outputs

- An input can be a file or a directory, a directory is read recursively. Without input, the current
  directory is used.
- `.gsc` files are compiled in the server script and `.csc` files in the client script (only with
  `-c`). `.gcsc` files are used for both.
- All the input files are merged in **one** script. Use `-f` to compile each file in its own script,
  the output tree then follows the input one.
- The output is `<output>.gscc` (server) and `<output>.cscc` (client), the default output is
  `compiled`.
- If debug data is produced, it is written next to the output as `<output>.gsc.gdb` or
  `<output>.csc.gdb`.

```pwsh
# Compile the server and client scripts of the directory mod into build\mod.gscc and build\mod.cscc
acts gscc mod -g bo4 -c -o build\mod

# One script per file
acts gscc mod -g bo4 -f -o build\mod
```

## Options

| Option | Description |
|--------|-------------|
| `-h`, `--help` | Print the help |
| `-g`, `--game [g]` | Game (VM) to compile for, required |
| `-p`, `--platform [p]` | Platform (`pc`, `ps`, `xbox`, `pc_alpha`, ...), the available values depend on the game |
| `-o`, `--output [f]` | Output file, without the extension (default `compiled`) |
| `-c`, `--csc` | Also build the client script from the `.csc` files |
| `-f`, `--file` | Compile each file in an independent script |
| `-D[name]` | Define a preprocessor variable, see [Preprocessor](#preprocessor) |
| `-d`, `--dbg` | Add dev options |
| `-O`, `--obfuscate` | Obfuscate some parts of the code |
| `--ast` | Use the AST compiler |
| `--mod-tool` | Use the mod tool opcodes (if available) |
| `--detour [t]` | Detour compilation type: `none` (default), `acts` or `gsic` |
| `--crc [c]`, `--crc-client [c]` | Checksum of the server/client script, in hexadecimal |
| `--gen-crc` | Don't use the default checksum of the VM |
| `--name [n]`, `--name-client [n]` | Name of the server/client script |
| `--namespace [n]`, `--namespace-client [n]` | File namespace of the server/client script |
| `--dev-block-as-comment` | Consider `/# #/` as comment markers |
| `--define-as-constxpr` | Consider `#define` as constexpr |
| `--no-devcall-inline` | Don't inline the dev calls inside `/# #/` blocks |

These options are only shown in the help with the debug logger (`acts -l d gscc -h`):

| Option | Description |
|--------|-------------|
| `--preproc [f]` | Write the result of the preprocessor into `f` |
| `--no-optimizer` | Disable the optimizer (AST compiler) |
| `--no-string-header` | Disable the string header |

## Preprocessor

The preprocessor runs before the parser. These variables are defined by the compiler:

| Variable | Defined when |
|----------|--------------|
| `_GSC` / `_CSC` | Compiling a server / client script |
| `_<GAME>` | Always, `<GAME>` is the code name of the VM in upper case |
| `_<PLATFORM>` | Always, the platform name in upper case |
| `_SUPPORTS_GCSC` | Always |
| `_SUPPORTS_DETOURS` | A detour type other than `none` is used |
| `_SUPPORTS_LAZYLINK` | The VM has the lazy link opcode |

Use `-D` to define your own variables and `#ifdef` to check them:

```pwsh
acts gscc scripts -g cw -DMY_DEBUG
```

```gsc
#ifdef MY_DEBUG
    iprintln("debug");
#endif
```

`#insert` paths are searched relative to the working directory and to the directory of the compiled
file. To see what the preprocessor produced, use `--preproc` with the debug logger enabled.

## Compilers

Two compilers are available: the default one and the AST compiler (`--ast`), which builds an
abstract syntax tree before generating the code and has an optimizer. If a script fails to compile
with one, try the other.

## Errors

- `No game set`: add `-g [game]`.
- `No file produced` (with `-f`): the inputs don't contain any `.gsc`, `.csc` or `.gcsc` file.
- `N error(s) detected, abort`: the syntax errors are printed with their line and column before
  this message, fix them first.

## Sources

The compilers are in
[gsc_compiler.cpp](https://github.com/ate47/atian-cod-tools/blob/main/src/core/acts/tools/gsc/gsc_compiler.cpp)
(default) and
[gsc_compiler2.cpp](https://github.com/ate47/atian-cod-tools/blob/main/src/core/acts/tools/gsc/gsc_compiler2.cpp)
(AST).
