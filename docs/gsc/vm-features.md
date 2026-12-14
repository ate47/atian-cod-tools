---
title: VM Features
layout: default
parent: GSC
nav_order: 4
---

# VM Features
{: .no_toc }

This page is about the different changes between the GSC VMs. This is not a full list.

Except if mentioned, the opcodes are replaced from one version to another.

# Black Ops 3

## 0x1A to 0x1B

- Usage of 8 bits opcodes instead of 16 bits opcodes

## 0x1B to 0x1C

- Usage of 16 bits opcodes with a flag used to describe the mod tool `0x4000` opcodes. 8192 limits

# Black Ops 4

## 0x1C to 0x31

- Hash the strings in switches.
- opcodes limit is now 4096, the mod tool flag is `0x1000`
- Usage of linked global variables. (OP_GetGlobal instead of OP_GetLevel)
- Usage of event_handler instead of callbacks called by the engine.
- waittill is returning a structure instead of using variables.
- waittilltimeout and waittillmatchtimeout operators.
- waittillmatch is using a struct instead of a name.
- array/struct inline init (`[...]` and `{...}`)

## 0x31 to 0x34

- Splitting into two different hashes, XHash(64 bits) and XHashScr(32 bits). The bo3 hashing isn't used any more.
- Usage of XHash to store the script names.
- requires implements array in scripts. (unknown usage)
- childthread calls.
- animations are now handled by the engine instead of custom operators.

## 0x34 to 0x35

- Strings encryption

## 0x35 to 0x36

- tbd

# Black Ops Cold War

## 0x36 to 0x37

- parameter reference (`*` in param names)
- endoncallbackparam operator
- &var operator
- new iterator style
- new merge of some operators (example: OP_Inc + OP_EvalLocalVarRef = OP_IncLocalVar)

## 0x37 to 0x38

- Checksum emit functions
- Reorder header

# Modern Warfare III

## mw22 to 0x8a

- autoexec functions
- code for varargs, not used
- usage of gscobj format instead of gscbin
- remove string encryption (probably an error, the code was there to decrypt them)
- All the variables are now created at the start of the function

## 0x8a to 0x8b

- Add strings inside inlined dev block into devblock strings
- Checksum emit functions
- Strings encryption
- OP_RegisterVariable replaced with OP_RegisterMultipleVariables

# Black Ops 6

## 0x8b to 0x06

- remove inline file calls (example: `scripts\engine\system::register`)
- flat_args operator
- Replace XHashScr algorithm, now using secure hashes
- Hash IStrings
- Usage of event_handler instead of callbacks called by the engine.
- varargs parameter

## 0x06 to 0x07

- tbd

## 0x07 to 0x0b

- Campaign version, use T10Sp XHashScr algorithm

## 0x0b to 0x0c

- Multiplayer version, use T10 XHashScr algorithm
- Keep opcodes from 0x0b

## 0x0c to 0x0d

- Campaign version, use T10Sp XHashScr algorithm
- Keep opcodes from 0x0b

## 0x0d to 0x0e 

- Multiplayer version, use T10 XHashScr algorithm

## 0x0e to 0x10

- missing 0x0f
- new foreach format using getarraykeys instead of iterators.

## 0x10 to 0x11

- better constant values optimiser

## 0x11 to 0x12

- `utility::array_contains_key` converted to operator `T10_ArrayContainsKey`
- add operators to eval multiple local variable: `EvalLocalVariableCachedTriple` / `EvalLocalVariableCachedDouble`, double was in t9

## 0x12 to 0x14

### V1

- missing 0x13
- tbd

### V2

- new opcodes

# Black Ops 7

## 0x14

### V2 (beta)

- Same structure and opcodes as Black Ops 6 0x14 revision

### V3

- add `SAT_GetOmnVarHash` opcode and omnvar hash type
- new opcodes

## 0x14 to 0x16

- use hash for notify

## 0x16 to 0x18

- optimize `return undefined;` to `return;`
- waittill returns something

## 0x18 to 0x19

- endon operator doesn't use static amount of parameters (=can be used with flat_args)
- same opcodes as vm 0x18

## 0x19 to 0x1a

- tbd

# Modern Warfare IV

## 0x1a

- new opcodes

## 0x1a to 0x1b

- Remove pointer BuiltinFunctionCallPointer and BuiltinMethodCallPointer operators

## 0x1b to 0x1c

- Replace integer encoding, no GetByte/GetNegByte operator, add NegUnsignedLongInteger
