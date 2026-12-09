# Round-trip tests: problems found

Round-trip = compile with the AST compiler, decompile, parse the decompiled script and compare its AST with the
original. Source: `src/core/acts/tests/gsc/gsc_roundtrip_test.cpp`. The script is compiled with `CompilerConfig::dbgoutput` (and
`computeDevOption`, needed to store the hashes in the debug data) and decompiled with the debug data
(`DecompileGsc(..., dbgData, dbgSize)`), no name is registered in the hash store. The cases below are listed in `KNOWN_ISSUES` and
run by `acts test "[roundtrip-known]"` (`[!mayfail]`, they don't fail the suite). The other groups
(`[roundtrip-calls|operators|control|grammar|scripts|files]`) pass on bo3, bo4, cw, mwiii, bo6 and bo7.

Legend: `VMs` = games where the case differs (cases not listed pass, or are not supported by the game).

## Fixed during this work

| Problem | Fix |
| --- | --- |
| `VmInfo::HashField` hashed IW (mwiii) names with `HashJupScr(value, 0)` when there was no previous hash, i.e. a hash starting at 0 instead of `FNV1A_IW_SCR_PRIME`. Names compiled for mwiii couldn't be resolved by the decompiler (`function_afc76b9d61ac9ba4`, `var_61000000d553`...). | `gsc_opcodes.cpp`: use the default start when `prev == 0`. |

## Real bugs (the decompiled script is wrong or invalid)

| # | Case | VMs | Original | Decompiled | Problem |
| --- | --- | --- | --- | --- | --- |
| 1 | mixed (`continue` in a while) | all | `a = 1; while (a < 10) { if (a == 5) { a += 2; continue; } a++; }` | `for (a = 1; a < 10; a++) { if (a == 5) { a += 2; continue; } }` | **Semantic change**: `a++` is moved to the step of a `for`, so `continue` now runs it (in the original it's skipped). |
| 2 | priority mod mult | all | `a * (b % c)` | `a * b % c` | **Value change**: the parentheses are lost, `*` and `%` have the same priority and associate to the left. The associativity check only looks at the parent node. |
| 3 | array values / variables / nested / expressions / call / index | bo4, cw | `[1, 2, 3]` | `[ 2:3, 2, 0:1 ]` | Array literals are decompiled in reverse order with wrong keys/duplicated values (nested: `[ 1:[ 1:4, 0:3 ], 0:[ 1:2, 0:1 ] ]`). Same for `[a, b, c]`, `[a + 1, func(b)]`, `func([a, b])`, `[1, 2, 3][a]`. |
| 4 | array keys | bo4, cw | `[1: a, 2: b]` | `[ 2:b, a ]` | The key of the last element is kept and the first one is lost. |
| 5 | array string keys | bo4, cw | `["a": 1, "b": 2]` | `[ "b":2, "a":1 ]` | Reverse order (keys are right, order isn't). |
| 6 | array mixed keys | all but bo3 | `[a: 1, 2, 3]` | bo4/cw: `[ 1:3, 0:2, a:1 ]` | Order is reversed and implicit indexes become explicit. |
| 7 | struct fields / values / array / expressions | bo4, cw | `{ a: 1, b: 2 }` | `{ ( b ):2, ( a ):1 }` | Field names are printed as expressions `( b )` instead of names, in reverse order. |
| 8 | notify args | bo4, cw | `a notify("event", b, c)` | `a notify( "event", b )` | An argument is lost. |
| 9 | function ref lazy | bo4, cw | `@nsp<scripts/shared/util>::func` | `@nsp<script_6660b20e09b66cd5>::func` | The decompiled lazy link contains an unresolved hash, the script isn't valid GSC (syntax error). |
| 10 | foreach key | mwiii | `foreach (k, v in a) { b[k] = v; }` | `foreach ( v in a ) { b[ k ] = v; }` | The key variable is lost, `k` is used but never declared. |
| 11 | call / method / thread path | mwiii | `scripts/shared/util::func(a, b)` | `namespace_60d40f6bac6a68fa::func( a, b )` | The path of the call is printed as the hash of the namespace (not resolved, even with the debug data). Other VMs don't support path calls. |
| 12 | hash string | all | `#"hash_string"` | `#""` | The hash string is printed empty, even with the debug data (the hashes are stored by the compiler). |

## Reproduction scripts

Each real bug has a script in `known_issues/`, run by the test `roundtrip: known issues of the decompiler`
(`[!mayfail]`, only on the games supporting the syntax, remove the tag/file when fixed):

| Bug | Script | Fails on |
| --- | --- | --- |
| 1 | `bug_continue_for.gsc` | all |
| 2 | `bug_priority_mod_mult.gsc` | all |
| 3, 4, 5, 6 | `bug_array_literal.gsc` | bo4, cw, mwiii, bo6, bo7 (bo3 has no array literals) |
| 7 | `bug_struct_literal.gsc` | bo4, cw |
| 8 | `bug_notify_args.gsc` | bo4, cw |
| 9 | `bug_lazy_link.gsc` | bo4, cw |
| 10 | `bug_foreach_key.gsc` | mwiii |
| 11 | `bug_path_call.gsc` | mwiii |
| 12 | `bug_hash_string.gsc` | all |
| (`b = a++`) | `bug_incdec.gsc` | all |

The snippets of the tables (`KNOWN_ISSUES` in the test) cover the same cases one by one.

## Differences by design (the decompiler rebuilds the code another way)

Not necessarily bugs, the compiled bytecode is the same or equivalent.

| Case | VMs | Original | Decompiled |
| --- | --- | --- | --- |
| priority shifts / compare / equals / bit or / strings (user design, associativity) | all | `a << (b << c)`, `a < (b < c)`, `a == (b == c)`, `a \| (b \| c)`, `a + (b + c)` | parentheses removed (`a << b << c`...), the AST shape changes but the value is the same for `+`, `\|`. For `<<`, `<`, `==` the value can change, see bug 2. |
| coalesce | bo3, bo4, cw | `x = a ?? b` | `tmp = a; x = isdefined( tmp ) ? tmp : b;` |
| member safe / chain | bo3, bo4, cw | `x = a?.b` | `tmp = a; x = isdefined( tmp ) ? tmp.b : undefined;` |
| assign chain | all | `a = b = c` | `b = c; a = b;` |
| is undefined / is not undefined | all | `a is undefined` / `a is not undefined` | `!isdefined( a )` / `isdefined( a )` |
| is true | all | `a is true` | bo3/bo4/cw: `a === 1`, IW: `istrue( a )` |
| is function | all | `a is function` | bo3/bo4/cw: `isfunctionptr( a )`, IW: `isfunction( a )` |
| if nested else | all | `else { if (b) {...} }` | `else if ( b ) {...}` |
| if else return | all | `if (a) { return 1; } else { return 2; }` | `if ( a ) { return 1; } return 2;` |
| if / else / while without block | all | `if (a) wait 1;` | `if ( a ) { wait 1; }` (the braces aren't in the AST of the original) |
| while true | all | `while (true) {...}` | `for ( ;; ) {...}` |
| for assign step / no init | all | `for (i = 0; i < 10; i += 2)`, `for (; a < 10; a++)` | `i = 0; while ( i < 10 ) { ...; i += 2; }` |
| for no step | all | `for (i = 0; i < 10;) { i++; }` | `for ( i = 0; i < 10; i++ ) { }` |
| block / blocks / block nested | all | `{ a = 1; } { b = 2; }` | blocks are flattened: `a = 1; b = 2;` |
| dev block call | all | `/# println("text"); #/` | `println( "<dev string>" );` (the dev strings are removed by the compiler) |
| function default params | bo3, mwiii, bo6, bo7 | `function test(a, b = 1)` | `if ( !isdefined( b ) ) { b = 1; }` at the start of the function |
| lambda | bo4, cw | `x = function(b) { return b + 1; }` | `x = &function_df43b217;` (the lambda is a separate function with a generated name) |

## Not supported by the compiler or the VM (cases skipped with feature flags)

| Feature | Not available on |
| --- | --- |
| `foreach` | bo3, bo6, bo7 (the decompiled output isn't valid for the last two) |
| array / struct literals, `CreateArray`/`CreateStruct` | bo3 |
| `childthread` | bo3 |
| `builtin` calls (only with pointers: `builtin [[a]]()`) | bo3, bo4, cw |
| script path calls (`path::func`) | everything except mwiii |
| `a.(b)` (CastCanon opcode) | bo3, mwiii, bo6, bo7 |
| long integers (`GetLongInteger`) | bo3 |
| `===`, `!==` (SuperEqual / SuperNotEqual opcodes) | mwiii, bo6, bo7 |
| `^`, `^=` (Bit_Xor opcode) | bo7 |
| istrings (`GetIString` opcode) | bo4, cw |
| `nop` (Nop opcode) | mwiii, bo6, bo7 |
| `anim` (GetAnim opcode) | bo6, bo7 |
| `%anim_ref` (GetAnimation opcode) | bo4, cw, bo6, bo7 |
| lazy links (`GetLazyFunction`) | bo3, mwiii, bo6, bo7 |
| classes / class pointer calls (`->`) | mwiii, bo6, bo7 |
| `event_handler`, lambdas | bo3, mwiii (lambda also bo6, bo7) |
| `...` vararg | mwiii |
| `??`, `?.` | mwiii, bo6, bo7 (syntax error in the decompiled script) |
| struct literals with plain names (they must be hashes) | mwiii, bo6, bo7 |
| `x = a waittill(...)` | all (waittill doesn't return a value) |

## Other notes

- On IW VMs (mwiii, bo6, bo7) a call to an undefined function is compiled as a builtin: `thread func()` fails with
  "Usage of thread modifier on a builtin call" and `&func` with "Getter for builtin methods not implemented in this vm
  yet". The tests add a `function func() {}` stub to avoid it.
- The decompiler turns a final `if / else` into an early `return`, the tests add a trailing `end_marker = 0;` to the
  snippets without a `return`.
- `b = a++` / `x = a++ | b--` are not tested (see `known_issues/bug_incdec.gsc`): the decompiler outputs two statements.
- `1e3` decompiles as `1000` (float to integer, the case was removed), and `x = x + 1` decompiles as `x += 1`.
