---
title: dev.compile.title
layout: default
parent: dev.index.title
nav_order: 1
permalink: /dev/compile
---

# {% t dev.compile.title %} {#build-from-source}
{: .no_toc }

{% t dev.compile.build-from-source.1 %}

<details open markdown="block">
  <summary>{% t ui.toc %}</summary>
  {: .text-delta }
- TOC
{:toc}
</details>

---

## {% t dev.compile.overview %} {#overview}

{% t dev.compile.overview.1 %}

{% t dev.compile.overview.2 %}

## {% t dev.compile.get-the-sources %} {#get-the-sources}

{% t dev.compile.get-the-sources.1 %}

```sh
git clone --recursive https://github.com/ate47/atian-cod-tools.git
cd atian-cod-tools
# or, if you already cloned it
git submodule update --init --recursive
```

## {% t dev.compile.windows %} {#windows}

### {% t dev.compile.requirements %} {#requirements}

{% t dev.compile.requirements.1 %}

### {% t dev.compile.configure %} {#configure}

```pwsh
.\vcpkg\bootstrap-vcpkg.bat
cmake -S . -B build --preset default
```

{% t dev.compile.configure.1 %}

### {% t dev.compile.compile %} {#compile}

```pwsh
cmake --build build --config Release
```

{% t dev.compile.compile.1 %}

### {% t dev.compile.tests %} {#tests}

{% t dev.compile.tests.1 %}

```pwsh
build\bin\Release\acts.exe test
build\bin\Release\acts.exe test "[gsc]"
```

### {% t dev.compile.visual-studio %} {#visual-studio}

{% t dev.compile.visual-studio.1 %}

{% t dev.compile.visual-studio.2 %}

### {% t dev.compile.package %} {#package}

```pwsh
scripts\package.ps1 -deployQt
```

{% t dev.compile.package.1 %}

{% t dev.compile.package.2 %}

## {% t dev.compile.linux %} {#linux}

{% t dev.compile.linux.1 %}

```sh
sudo apt install build-essential python3 pkg-config ninja-build cmake
./vcpkg/bootstrap-vcpkg.sh
cmake --preset linux            # or linux-tests to build the tests
cmake --build build
build/bin/acts --help
```

{% t dev.compile.linux.2 %}

## {% t dev.compile.cmake-options %} {#cmake-options}

{% t dev.compile.cmake-options.1 %}

## {% t dev.compile.formatting %} {#formatting}

{% t dev.compile.formatting.1 %}

```sh
cmake --build build --target format        # format the project
cmake --build build --target check-format  # check only (used by the CI)
```

## {% t dev.compile.gpl-3-build %} {#gpl-3-build}

{% t dev.compile.gpl-3-build.1 %}

{% t dev.compile.gpl-3-build.2 %}

```pwsh
cmake -S . -B build --preset gpl       # or ci-gpl for the CI configuration
cmake --build build --config Release
```

{% t dev.compile.gpl-3-build.3 %}

## {% t dev.compile.release %} {#release}

### {% t dev.compile.custom-release %} {#custom-release}

{% t dev.compile.custom-release.1 %}

### {% t dev.compile.deploy-a-release %} {#deploy-a-release}

{% t dev.compile.deploy-a-release.1 %}

{% t dev.compile.deploy-a-release.2 %}

```pwsh
scripts/setversion.ps1 3.2.1
```

{% t dev.compile.deploy-a-release.3 %}

## {% t dev.compile.contribute %} {#contribute}

{% t dev.compile.contribute.1 %}

## {% t dev.compile.continuous-integration %} {#continuous-integration}

{% t dev.compile.continuous-integration.1 %}
