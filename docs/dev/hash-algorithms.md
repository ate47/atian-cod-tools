---
title: dev.hash-algorithms.title
layout: default
parent: dev.index.title
nav_order: 3
---

# {% t dev.hash-algorithms.title %} {#hash-algorithms}
{: .no_toc }

{% t dev.hash-algorithms.hash-algorithms.1 %}

{% t dev.hash-algorithms.hash-algorithms.2 %}

### {% t dev.hash-algorithms.list-and-usages %} {#list-and-usages}

{% t dev.hash-algorithms.list-and-usages.1 %}

{% t dev.hash-algorithms.list-and-usages.2 %}


### {% t dev.hash-algorithms.fnv1a %} {#fnv1a}

{% t dev.hash-algorithms.fnv1a.1 %}

{% t dev.hash-algorithms.fnv1a.2 %}

```python
def fnv1a(string : str, hash = FNV_OFFSET, iv = FNV_PRIME, mask = RESULT_MASK):
    for c in string:
        hash = hash ^ c
        hash = hash * iv

    return hash & mask

```

{% t dev.hash-algorithms.fnv1a.3 %}

{% t dev.hash-algorithms.fnv1a.4 %}

{% t dev.hash-algorithms.fnv1a.5 %}


{% t dev.hash-algorithms.fnv1a.6 %}

```python
def fnv1a_bo3(string : str, hash = FNV_OFFSET, iv = FNV_PRIME, mask = RESULT_MASK):
    for c in string:
        hash = hash ^ c
        hash = hash * iv
    
    hash = hash * iv
    return hash & mask

```

{% t dev.hash-algorithms.fnv1a.7 %}

{% t dev.hash-algorithms.fnv1a.8 %}

```python
def fnv1a_sec(string : str, sec_string = SEC_STRING, hash = FNV_OFFSET, iv = FNV_PRIME, mask = RESULT_MASK):
    return fnv1a(string[0] + sec_string + string[1:], hash, iv, mask)

```

{% t dev.hash-algorithms.fnv1a.9 %}

{% t dev.hash-algorithms.fnv1a.10 %}

```python
def fnv1a_sec_suffix(string : str, sec_string = SEC_STRING, hash = FNV_OFFSET, iv = FNV_PRIME, mask = RESULT_MASK):
    return fnv1a(string + sec_string, hash, iv, mask)

```

{% t dev.hash-algorithms.fnv1a.11 %}

### {% t dev.hash-algorithms.black-ops-4cw-scr-hashes %} {#black-ops-4cw-scr-hashes}

{% t dev.hash-algorithms.black-ops-4cw-scr-hashes.1 %}

```python
def hash_bo4cw_scr(string : str):
    hash = 0x4B9ACE2F;

    for (c in string):
        hash = ((c + hash) ^ ((c + hash) << 10)) + (((c + hash) ^ ((c + hash) << 10)) >> 6);

    return 0x8001 * ((9 * hash) ^ ((9 * hash) >> 11));
```
