---
title: T8/T9 Runtime Errors
layout: default
parent: Developer
nav_order: 4
---

# T8/T9 Runtime Errors
{: .no_toc }

## Runtime errors

In Black Ops 4 and Cold War, the runtime errors are displayed using 3 words and 1 number, for example `Zebra 112 Vicious Stallion`.

These 4 words are a string representation of a 32 bits unsigned integer, each part has respectively 2^6, 2^10, 2^8 and 2^8 possibilities, for a total of 2^6 × 2^10 × 2^8 × 2^8 = 2^32 possibilities. This is why each part is important, and anyone saying I have the error "Zebra something" is useless without context.

The UI tool T8/9 Error or the `errdec/errenc` tools can be used to convert these errors to numbers.

**Using the UI**

![image](https://github.com/user-attachments/assets/c7cf54fe-1029-4998-bb93-f66ad1bc596c)

**Using the CLI**

```
$ acts errdec Zebra 112 Vicious Stallion
Atian tools Dev CLI
946363963=Zebra 112 Vicious Stallion
```

## Find errors

The number can then be searched inside an exe dump to find the reason.

**IDA decompilation with the number**

![image](https://github.com/user-attachments/assets/07200782-c564-467c-9090-98192f19ef4a)


## Errors list

The errors from CW and BO4 are using the same ID, I have a list in [config/errors_t89.tsv](https://github.com/ate47/atian-cod-tools/blob/main/config/errors_t89.tsv), also available on the [Black Ops 4/Cold War errors]({% link data/bo4-cw.md %}) page.

## C++ info

A list of each word extracted from the game with the code to decode them is available in [error_coder.cpp](https://github.com/ate47/atian-cod-tools/blob/main/src/core/acts/tools/coder/error_coder.cpp)
