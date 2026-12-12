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
