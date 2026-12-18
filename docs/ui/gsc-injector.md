---
title: GSC Injector
layout: default
parent: UI
nav_order: 4
---

# GSC Injector
{: .no_toc }

Menu: `GSC/GSC Injector`

![GSC Injector window]({{ '/img/ui-tools/gsc-injector.png' | relative_url }})

Inject a compiled GSC script into a game, replacing the script used by a hook. See [GSC]({% link gsc/index.md %})
to compile a script.

| Field | Description |
|-------|-------------|
| GSC Path | Compiled script (`.gscc` or `.cscc`) |
| Hook | Script to replace, a few common ones are suggested and the field is editable |
| PS4 IP | IP of the PS4, only for the PS4 injection |

| Button | Description |
|--------|-------------|
| Decompile Script | Open the compiled script in the GSC Decompiler |
| Patch Easter Eggs (Zombies/PC) | Apply the easter egg patch to the PC game |
| Inject PC Script | Inject the script into the PC game, needs the GSC path and the hook |
| Inject PS4 Script | Inject the script into the PS4, needs the GSC path, the hook and the PS4 IP |

The result of the action is displayed at the bottom of the window. The fields are saved in the configuration.
