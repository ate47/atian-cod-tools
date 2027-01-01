# Atian Tools GSC Support

VS Code syntax and editor support for the GSC family of scripts used by Acts.

## Supported files

- `.gsc` GSC scripts
- `.csc` CSC scripts
- `.gsh` GSC header/include scripts

## Features

- Syntax highlighting for directives such as `#using`, `#namespace`, `#define`, and `#constexpr`.
- Highlighting for functions, detours, hashes, paths, strings, numbers, control flow, and operators from `grammar/gsc.g4`.
- GSC developer blocks using `/# ... #/`.
- Bracket, quote, and comment behavior.
- Connects to the native Acts GSC Language Server over stdio.

The native server is expected to implement the Language Server Protocol and provide completion, hover, symbols, diagnostics, and compiler integration. The extension does not duplicate parsing or invoke `gscc` directly.

## Requirements

Syntax highlighting works on its own. The language server requires [ACTS](https://github.com/ate47/atian-cod-tools/releases): add `acts` to your `PATH`, or set `acts.languageServerPath`.

## Language server configuration

By default, the extension starts:

```text
acts --no-title --noUpdater --log w language_server gsc
```

Configure another executable or extra arguments in VS Code settings:

```json
{
  "acts.languageServerPath": "N:\\path\\to\\acts.exe",
  "acts.languageServerArgs": [
    "--no-title",
    "--noUpdater",
    "--log",
    "w",
    "language_server",
    "gsc"
  ],
  "acts.languageServerCwd": "N:\\path\\to\\project"
}
```

## Development

```bash
npm install
npm run compile
npm test
```

Press `F5` in VS Code to launch an Extension Development Host.

## Release

1. Update `version` in `package.json` (and `npm install` to update the lock file) and `CHANGELOG.md`.
2. Merge into `main`.
3. Run the `VS Code extension` GitHub workflow on `main` with `publish` checked.

The publication uses the Marketplace trusted publishing: the `AntoineWillerval` publisher needs a policy for the repository
`ate47/atian-cod-tools` and the workflow `vscode-extension.yml`, without environment.
