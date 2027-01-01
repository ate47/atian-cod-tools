---
title: gsc.decompiler.title
layout: default
parent: gsc.index.title
nav_order: 3
---

# {% t gsc.decompiler.title %} {#decompiler}
{: .no_toc }

{% t gsc.decompiler.decompiler.1 %}

1. TOC
{:toc}

## {% t gsc.decompiler.usage %} {#usage}

```text
acts gscd [options] (input)
```

{% t gsc.decompiler.usage.1 %}

## {% t gsc.decompiler.options %} {#options}

{% t gsc.decompiler.options.1 %}

```pwsh
acts gscd -h
```

{% t gsc.decompiler.options.2 %}

## {% t gsc.decompiler.debug-options %} {#debug-options}

{% t gsc.decompiler.debug-options.1 %}

```pwsh
acts -l d gscd -h
```

{% t gsc.decompiler.debug-options.2 %}

{% t gsc.decompiler.debug-options.3 %}

## {% t gsc.decompiler.decompile-scripts %} {#decompile-scripts}

{% t gsc.decompiler.decompile-scripts.1 %}

```pwsh
acts gscd gsc_dump -o gsc_dump_decomp -g
```

{% t gsc.decompiler.decompile-scripts.2 %}

```pwsh
acts gscd gsc_dump -o gsc_dump_decomp -g -t ps
```

## {% t gsc.decompiler.using-non-public-vms %} {#using-non-public-vms}

{% t gsc.decompiler.using-non-public-vms.1 %}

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

{% t gsc.decompiler.using-non-public-vms.2 %}

## {% t gsc.decompiler.using-encrypted-scripts %} {#using-encrypted-scripts}

{% t gsc.decompiler.using-encrypted-scripts.1 %}

{% t gsc.decompiler.using-encrypted-scripts.2 %}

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

{% t gsc.decompiler.using-encrypted-scripts.3 %}

### {% t gsc.decompiler.decrypting-while-decompiling %} {#decrypting-while-decompiling}

{% t gsc.decompiler.decrypting-while-decompiling.1 %}

{% t gsc.decompiler.decrypting-while-decompiling.2 %}

```pwsh
acts --decrypt-mod BlackOpsColdWar.exe gscd gsc_dump -o gsc_dump_decomp -g
```

{% t gsc.decompiler.decrypting-while-decompiling.3 %}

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

### {% t gsc.decompiler.decrypting-before-decompiling %} {#decrypting-before-decompiling}

{% t gsc.decompiler.decrypting-before-decompiling.1 %}

{% t gsc.decompiler.decrypting-before-decompiling.2 %}

```pwsh
acts scripts_decrypt BlackOpsColdWar.exe cw gsc_dump gsc_dump_dec
```

{% t gsc.decompiler.decrypting-before-decompiling.3 %}
