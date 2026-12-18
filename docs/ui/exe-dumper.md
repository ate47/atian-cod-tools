---
title: Executable Dumper
layout: default
parent: UI
nav_order: 3
---

# Executable Dumper
{: .no_toc }

Menu: `Utilities/Executable Dumper`. Opens `.exe` files.

![Executable Dumper window]({{ '/img/ui-tools/executable-dumper.png' | relative_url }})

Dump a packed executable, the generated dump is enough for an usage with the fast file handlers.

1. Select the **Executable Path**.
2. Select the **Output Path** of the dump.
3. Check **Rebuild import table** to rebuild the import table, it might be required with protected games like Black Ops Cold War or after.
4. Click **Dump Executable**, the result is displayed under the button.

The button is disabled until an executable path is set. The same feature is available in the command line,
see [Executable Dumper]({% link tools/exe-dumper.md %}).
