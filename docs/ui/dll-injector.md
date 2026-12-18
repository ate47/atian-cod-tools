---
title: DLL Injector
layout: default
parent: UI
nav_order: 2
---

# DLL Injector
{: .no_toc }

Menu: `Utilities/DLL Injector` (window title: *DLL Auto Injector*). Opens `.dll` files.

![DLL Auto Injector window]({{ '/img/ui-tools/dll-auto-injector.png' | relative_url }})

Wait for a game to start and inject a DLL into it automatically.

1. Select a preset in the list (`Black Ops 3`, `COD2020`, `Black Ops ColdWar`), or fill the fields
   manually:
   - the **DLL** to inject, a relative path is resolved from the ACTS directory,
   - the **name of the executable** to wait for (only the file name is kept when using `Open...`).
2. Leave the window open. Every second, the tool looks for a new process with this executable name and
   injects the DLL into it. A process is only injected once.

The status line at the bottom shows `Waiting....`, then the result of the injection. The two fields are
saved in the configuration.
