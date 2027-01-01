---
title: tools.hash.title
layout: default
parent: tools.index.title
nav_order: 1
---

# {% t tools.hash.title %} {#hashes}
{: .no_toc }

{% t tools.hash.hashes.1 %}

## {% t tools.hash.lookup %} {#lookup}

{% t tools.hash.lookup.1 %}

{% t tools.hash.lookup.2 %}

{% t tools.hash.lookup.3 %}

## {% t tools.hash.brute-force %} {#brute-force}

{% t tools.hash.brute-force.1 %}

{% t tools.hash.brute-force.2 %}

### {% t tools.hash.hashbrute %} {#hashbrute}

{% t tools.hash.hashbrute.1 %}

```pwsh
acts hashbrute [dir] [output] [algorithm] (prefix) (suffix) (dict)
```

{% t tools.hash.hashbrute.2 %}

### {% t tools.hash.hashbrutegpu %} {#hashbrutegpu}

{% t tools.hash.hashbrutegpu.1 %}

```pwsh
acts hashbrutegpu [dir] [output] [algorithm] (prefix=) (suffix=) (count=infinity) (dict=all)
```

### {% t tools.hash.hashbrutedict %} {#hashbrutedict}

{% t tools.hash.hashbrutedict.1 %}

```pwsh
acts hashbrutedict [dir] [output] [algorithm] [dict] (prefix=) (suffix=) (middle=_) (count=infinity)
```

{% t tools.hash.hashbrutedict.2 %}

### {% t tools.hash.hashbrutedictgpu %} {#hashbrutedictgpu}

{% t tools.hash.hashbrutedictgpu.1 %}

```pwsh
acts hashbrutedictgpu [dir] [output] [algorithm] [dict] (prefix=) (suffix=) (middle=_) (count=infinity)
```

### {% t tools.hash.hashbrutedictgpu2 %} {#hashbrutedictgpu2}

{% t tools.hash.hashbrutedictgpu2.1 %}

```pwsh
acts hashbrutedictgpu2 [dir] [output] [algorithm] [dict] (prefix=) (suffix=) (middle=_) (count=infinity)
```

## {% t tools.hash.replace-hashes %} {#replace-hashes}

{% t tools.hash.replace-hashes.1 %}

```pwsh
acts hashreplacer [input] [hashout]
```

## {% t tools.hash.files %} {#files}

### {% t tools.hash.sort_file %} {#sort_file}

{% t tools.hash.sort_file.1 %}

```pwsh
acts sort_file [files] (--validate) (--max-errors n) (--hash-file file)
```

{% t tools.hash.sort_file.2 %}

### {% t tools.hash.wni_gen_csv %} {#wni_gen_csv}

{% t tools.hash.wni_gen_csv.1 %}

```pwsh
acts wni_gen_csv [input] (output=input.wni)
```

### {% t tools.hash.dzporter_cdb_gen_csv %} {#dzporter_cdb_gen_csv}

{% t tools.hash.dzporter_cdb_gen_csv.1 %}

```pwsh
acts dzporter_cdb_gen_csv [input] (output=input.cbd)
```
