---
title: gsc.compiler.title
layout: default
parent: gsc.index.title
nav_order: 2
---

# {% t gsc.compiler.title %} {#compiler}
{: .no_toc }

{% t gsc.compiler.compiler.1 %}

1. TOC
{:toc}

## {% t gsc.compiler.usage %} {#usage}

```text
acts gscc [options] (input...)
```

{% t gsc.compiler.usage.1 %}

```pwsh
# Compile my_script.gsc into a Cold War script
acts gscc my_script.gsc -g cw

# Compile my_script.gsc into a Cold War script for PS
acts gscc my_script.gsc -g cw -p ps

# Compile a directory (recursively) into out\my_mod.gscc
acts gscc scripts -g cw -o out\my_mod
```

## {% t gsc.compiler.inputs-and-outputs %} {#inputs-and-outputs}

{% t gsc.compiler.inputs-and-outputs.1 %}

```pwsh
# Compile the server and client scripts of the directory mod into build\mod.gscc and build\mod.cscc
acts gscc mod -g bo4 -c -o build\mod

# One script per file
acts gscc mod -g bo4 -f -o build\mod
```

## {% t gsc.compiler.options %} {#options}

{% t gsc.compiler.options.1 %}

{% t gsc.compiler.options.2 %}

{% t gsc.compiler.options.3 %}

## {% t gsc.compiler.preprocessor %} {#preprocessor}

{% t gsc.compiler.preprocessor.1 %}

{% t gsc.compiler.preprocessor.2 %}

{% t gsc.compiler.preprocessor.3 %}

```pwsh
acts gscc scripts -g cw -DMY_DEBUG
```

```gsc
#ifdef MY_DEBUG
    iprintln("debug");
#endif
```

{% t gsc.compiler.preprocessor.4 %}

## {% t gsc.compiler.compilers %} {#compilers}

{% t gsc.compiler.compilers.1 %}

## {% t gsc.compiler.errors %} {#errors}

{% t gsc.compiler.errors.1 %}

## {% t gsc.compiler.sources %} {#sources}

{% t gsc.compiler.sources.1 %}
