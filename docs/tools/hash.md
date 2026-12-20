---
title: Hashes
layout: default
parent: Tools
nav_order: 1
---

# Hashes
{: .no_toc }

Atian Tools requires hashes to extract the information of some games, these hashes can be guessed or obtained using existing indexes.

## Lookup

To have a lookup over the extracted hashes, you can use a file named `strings.txt` when using the process, it will be loaded automatically, one string per line.

You can also use .wni or .cdb compiled files, create a directory with the name `package_index` and put the files in it.

The tool `download_hash_index` allows to download the latest hash index from [ate47/HashIndex](https://github.com/ate47/HashIndex).

## Brute force

The brute force tools search the unknown hashes (`hash_xxx`, `function_xxx`, ...) found in a directory or file, and write the strings matching them in the output file (`hash,string` lines, appended to the file). `[dir]` can be a file or a directory, `[output]` is the output file and `[algorithm]` is the name of the hash algorithm(s) to test.

The GPU tools require a GPU compatible with OpenCL.

### hashbrute

Brute force over the letters of an alphabet using the CPU.

```pwsh
acts hashbrute [dir] [output] [algorithm] (prefix) (suffix) (dict)
```

- `prefix` / `suffix`: text added before / after each generated string, an empty string can be used to skip them.
- `dict`: the characters used to generate the strings, all the default characters if not set.

### hashbrutegpu

Brute force over the letters of an alphabet using the GPU.

```pwsh
acts hashbrutegpu [dir] [output] [algorithm] (prefix=) (suffix=) (count=infinity) (dict=all)
```

### hashbrutedict

Brute force by combining the words of a dictionary using the CPU.

```pwsh
acts hashbrutedict [dir] [output] [algorithm] [dict] (prefix=) (suffix=) (middle=_) (count=infinity)
```

- `dict`: the dictionary file, one word per line.
- `prefix` / `suffix`: text added before / after each combination.
- `middle`: text added between each word of a combination, `_` by default.
- `count`: maximum number of words in a combination, infinity by default.

### hashbrutedictgpu

Same as `hashbrutedict`, using the GPU.

```pwsh
acts hashbrutedictgpu [dir] [output] [algorithm] [dict] (prefix=) (suffix=) (middle=_) (count=infinity)
```

### hashbrutedictgpu2

Same as `hashbrutedictgpu`, this version is faster but less stable.

```pwsh
acts hashbrutedictgpu2 [dir] [output] [algorithm] [dict] (prefix=) (suffix=) (middle=_) (count=infinity)
```

## Replace hashes

The tool `hashreplacer` replaces the hashes (`hash_xxx`, `file_xxx`, `var_xxx`, `function_xxx`, `namespace_xxx`, `event_xxx`, `script_xxx`, `class_xxx`, `_id_xxx`, `x64_xxx`) known by the loaded hash lookup in all the `.csv`, `.gsc`, `.csc`, `.txt`, `.json`, `.dec.lua` and `.ddl` files of a file or a directory. The files are modified in place and the replaced hashes are appended to the `[hashout]` file.

```pwsh
acts hashreplacer [input] [hashout]
```

## Files

### sort_file

Sorts, cleans and removes the duplicates of the csv hash files of a file or a directory, it is used to validate the files of [ate47/HashIndex](https://github.com/ate47/HashIndex).

```pwsh
acts sort_file [files] (--validate) (--max-errors n) (--hash-file file)
```

- `--validate` / `-v`: only validates the files, without modifying them, an error is returned if a file needs an update.
- `--max-errors` / `-e`: maximum number of errors per file, 10 by default, 0 for no limit.
- `--hash-file` / `-f`: json file linking the csv files to their hash algorithms, to check that each string matches its hash.

### wni_gen_csv

Generates a WNI file from a csv file, see the [WNI format]({% link formats/wni.md %}).

```pwsh
acts wni_gen_csv [input] (output=input.wni)
```

### dzporter_cdb_gen_csv

Generates a CDB file from a csv file, see the [CDB format]({% link formats/cdb.md %}).

```pwsh
acts dzporter_cdb_gen_csv [input] (output=input.cbd)
```
