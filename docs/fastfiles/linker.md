---
title: fastfiles.linker.title
layout: default
parent: fastfiles.index.title
nav_order: 2
---

# {% t fastfiles.linker.title %} {#linker}
{: .no_toc }

{% t fastfiles.linker.linker.1 %}

{% t fastfiles.linker.linker.2 %}

```pwsh
acts fastfilelinker <path/to/file.zone>
```

## {% t fastfiles.linker.usage %} {#usage}

{% t fastfiles.linker.usage.1 %}

{% t fastfiles.linker.usage.2 %}

{% t fastfiles.linker.usage.3 %}

{% t fastfiles.linker.usage.4 %}

{% t fastfiles.linker.usage.5 %}

### {% t fastfiles.linker.zone-configs %} {#zone-configs}

{% t fastfiles.linker.zone-configs.1 %}

{% t fastfiles.linker.zone-configs.2 %}
```
>game=bo4              // the game to use
>name=demo             // fastfile name
>compression=zlib      // compression type, by default no compression is used
```

{% t fastfiles.linker.zone-configs.3 %}

{% t fastfiles.linker.zone-configs.4 %}

### {% t fastfiles.linker.zone-assets %} {#zone-assets}

{% t fastfiles.linker.zone-assets.1 %}

{% t fastfiles.linker.zone-assets.2 %}

{% t fastfiles.linker.zone-assets.3 %}
```
scriptparsetree,scripts/core_common/acts/demo.gsc
```

{% t fastfiles.linker.zone-assets.4 %}

{% t fastfiles.linker.zone-assets.5 %}
```
scriptparsetree,!scripts/core_common/acts/demo_forced.gsc
```
