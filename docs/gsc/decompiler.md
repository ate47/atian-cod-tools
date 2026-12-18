---
title: Decompiler
layout: default
parent: GSC
nav_order: 3
---

# Decompiler
{: .no_toc }

The GSC decompiler (`gscd`) decompiles the compiled GSC scripts of a dump into GSC code, or
disassembles them into ASM. It supports the different game VMs, see [VM features]({% link gsc/vm-features.md %}).

1. TOC
{:toc}

## Usage

```text
acts gscd [options] (input)
```

The input is a compiled script or a directory (read recursively). At least `-g` or `-a` is needed to
produce something.

## Options

To get the full list of options you can use:

```pwsh
acts gscd -h
```

| Option | Description |
|--------|-------------|
| `-g`, `--gsc` | Produce GSC (decompile the scripts) |
| `-a`, `--asm` | Produce ASM (disassemble the scripts) |
| `-t`, `--type [t]` | Platform of the scripts: `pc` (default), `ps`, `xbox` or `pc_alpha` |
| `-o`, `--output [d]` | Output directory for the ASM/GSC (default: next to the input, in `.gscasm`) |
| `-v`, `--vm` | Only decompile a particular VM |
| `-H`, `--header` | Write the file header |
| `-f`, `--format [f]` | Code formatter: `treyarch` (default), `serious`, `xen`, `iw`, `acts_old` or `custom` |
| `-l`, `--rloc` | Write the relative location of the function code |
| `-L`, `--floc` | Write the file location of the function code |
| `-C`, `--copyright [t]` | Comment text put in front of every file |
| `-m`, `--hashmap [f]` | Write the hash map into `f` |
| `--dumpstrings [f]` | Dump the strings into `f` |
| `--vtable-dump [f]` | Dump the vtable information into `f` |
| `--path-output` | Use the script path for the output name |
| `-s`, `--skip-data` | Dump the skip data (gscbin VMs only), requires `--path-output` |
| `-d`, `--gdb` | Dump the GDB (debug) data |
| `--gdb-small` | Dump only the important GDB data |
| `--gdb-dump [zip]` | Write a zip containing the GDB data |
| `-O`, `--output-dbg [d]` | Output directory for the debug data (default: same as `--output`) |
| `--input-dbg [d]` | Input directory of the debug data (default: none) |

## Debug options

The dev options are only shown with the debug logger:

```pwsh
acts -l d gscd -h
```

Some useful ones:

| Option | Description |
|--------|-------------|
| `-V`, `--vars` | Show all the function variables |
| `-I`, `--imports` | Write the imports |
| `-S`, `--strings` | Write the strings |
| `-F`, `--nofuncheader` | No function header |
| `-U`, `--noincludes` | No includes |
| `--hideop` | Hide the opcode values in the disassembly |
| `--displaystack` | Display the stack in the disassembly |
| `--jumpdelta`, `--markjump` | Show the jump delta / jump type |
| `--rawhash` | Add the raw hashes to the export dump |
| `--ignore-devblocks` | Ignore the dev blocks data |
| `--no-str-decrypt` | Don't decrypt the strings |
| `--vm-split` | Split the output by VM |
| `-i`, `--ignore [t]` | Ignore decompilation steps, to see the code before a pattern is applied (`a` all, `d` devblocks, `s` switch, `e` foreach, `w` while, `i` if, `f` for, `r` return, `R` bool return, `c` class members, `D` inline devblocks, `S` special patterns) |

## Decompile scripts

Assuming you have a dump in the directory `gsc_dump`, you might want to decompile all of them into `gsc_dump_decomp`. The base command to do that is:

```pwsh
acts gscd gsc_dump -o gsc_dump_decomp -g
```

If the dump is from a PlayStation game, only `-t ps` should be added

```pwsh
acts gscd gsc_dump -o gsc_dump_decomp -g -t ps
```

## Using non-public VMs

If the decompiler for the VM you are using isn't public or fully public, you might have `InvalidOpCode` lines in the decompilation, for example

```gsc
// Namespace emp_debuff
// Params 0, eflags: 0x2 linked
// Offset: 0x53b
// Size: 0x50
function function_3a7131767e718c6f() {
    if (vehicle::is_killstreak()) {
        InvalidOpCode(0x61);
        // Unknown operator (0x61, t10_6, PC)
    }
    return true;
}
```

It means that the code cannot be properly decompiled.

## Using encrypted scripts

All the VMs after BO4 are encrypted (except the scripts from the MWIII vm before June), for BO4 the decryption function is available inside acts, but for the other VMs, you need first to decrypt the scripts.

If the script isn't decrypted first, the strings won't be available, giving results like:

```gsc
// Namespace emp_debuff
// Params 0, eflags: 0x2 linked
// Offset: 0x98c
// Size: 0x29
function function_3e4ae1cf64f66600() {
    level utility::waittill_any_3("7_+\242\247Qp\233\2078", "\306\340\363M\371\257\311\30<)\375\314u'.\253\35\311", "\222\303@:\3\220\367\267\237\353\270Zn\320I\317");
    self.victim notify("]\355\213083\260\220\330J\337\365@\242\\323\233x\264x");
}
```

To decrypt the scripts, you need first to get a dump of the game.

### Decrypting while decompiling

The global option `--decrypt-mod [exe]` can be used to decrypt the strings while decompiling.

The command to use the exe to decrypt is

```pwsh
acts --decrypt-mod BlackOpsColdWar.exe gscd gsc_dump -o gsc_dump_decomp -g
```

By decompiling again, you will have all the strings decrypted:

```gsc
// Namespace emp_debuff
// Params 0, eflags: 0x2 linked
// Offset: 0x98c
// Size: 0x29
function function_3e4ae1cf64f66600() {
    level utility::waittill_any_3("game_ended", "round_end_finished", "start_game_ended");
    self.victim notify("buttonComboEarlyExit");
}
```

### Decrypting before decompiling

The tool `scripts_decrypt` can be used to decrypt a dump before using the decompiler.

For example to decrypt the directory `gsc_dump` into `gsc_dump_dec` for Black Ops Cold War(cw) using the dumped exe `BlackOpsColdWar.exe`, you can use this command

```pwsh
acts scripts_decrypt BlackOpsColdWar.exe cw gsc_dump gsc_dump_dec
```

By decompiling again, you will have all the strings decrypted.
