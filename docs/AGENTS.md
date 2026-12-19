# Guidelines for the documentation

This directory is the source of the public documentation website of atian-cod-tools (ACTS), published
with GitHub Pages (custom domain in `CNAME`). It is a [Jekyll](https://jekyllrb.com/) site using the
[just-the-docs](https://just-the-docs.com/) remote theme. The root `AGENTS.md` rules still apply,
this file only describes the documentation.

## Layout

```text
_config.yml      site config (theme, plugins, permalink, search, light color scheme, edit links, author)
_data/lod.yml    linked data of the site (software, games, datasets), used by graph.jsonld
_includes/       errors_table.html (table + search box of an error list), head_custom.html (graph links)
graph.jsonld     linked data of the whole site (JSON-LD), graph.ttl (Turtle) is generated from it
index.md         home page (layout: home), links to every section and the credits
tools/           CLI/UI tools: hashes, exe dumper, xasset dumper, T8/T9 error coder
ui/              UI tools
data/            lists generated from config/ (runtime errors of Black Ops 4/Cold War and Black Ops 6)
gsc/             GSC syntax, compiler, decompiler, VM differences
fastfiles/       fast file dumper and linker
formats/         file formats (ACEF, CDB, WNI, GSC addon, GSC debug file)
mcp/             MCP server: how to start it (index.md), one page per tool category (common.md, gsc.md)
dev/             developer pages: build from source (compile.md), dictionary, hashes, errors
  lib/           the library package (include/, lib/, bin/) and how to use the C API
img/             images used by the pages
_plugins/        Jekyll plugins, loaded by the build only (see below):
                   rouge_gsc.rb          syntax highlighting of the ```gsc blocks
                   errors_data.rb        loads config/errors_*.tsv and config/t89-errors/ into site.data
                   acts_git.rb           git dates of the files (last modification, first commit)
                   last_modified_date.rb page.last_modified_date (theme footer) and page.date_published
                   graph_ttl.rb          validates graph.jsonld and writes graph.ttl
```

Each section has an `index.md` (the parent page, `has_children: true`) and one file per child page.
`AGENTS.md` is excluded from the site in `_config.yml`.

## Writing a page

Every page needs a front matter, `layout: default` is mandatory (without it, the page is generated
without the theme and CSS):

```markdown
---
title: My Page
layout: default
parent: Tools          # title of the parent index.md, omit for a top-level page
nav_order: 5           # order inside the parent
---

# My Page
{: .no_toc }
```

- A new section is a directory with an `index.md` containing `has_children: true`, a `permalink` (for
  example `/tools/`) and a `nav_order`.
- Link to another page with `{% link dir/page.md %}` (an anchor can be appended:
  `{% link dir/page.md %}#anchor`), a plain `page.md` link is not rewritten and
  breaks on the site. Use `{{ '/img/file.png' | relative_url }}` for images.
- Callouts: `{: .note }`, `{: .important }`, `{: .warning }` on the line before a paragraph.
- Code blocks use the tools' languages: `pwsh`, `sh`, `gsc`, `cpp`. The `gsc` highlighting comes from the
  Rouge lexer `_plugins/rouge_gsc.rb` (syntax from `grammar/gsc.g4`), update it when the GSC syntax changes.
  Custom plugins are only loaded when the site is built with `jekyll`/`bundle exec` (like the CI), not by
  the GitHub Pages "deploy from a branch" builder.
- Link the sources with absolute `https://github.com/ate47/atian-cod-tools/blob/main/<path>` links and
  check that the path exists.
- Don't use math (LaTeX), the theme doesn't render it.
- The URLs have no extension (`permalink: /:title`, `/tools/hash`), the files are still written as `.html`.
- The theme compresses the HTML on one line, use `/* */` comments in the inline scripts, a `//` comment
  would disable the rest of the script.

## Generated data and linked data

- The error lists of `config/errors_*.tsv` (no header: name, code, description) are loaded by
  `_plugins/errors_data.rb` as `site.data.errors_<name>` and displayed with
  `{% include errors_table.html errors=site.data.errors_t89 show_name=true %}`. The code of an error is the anchor
  of its row and the URI of its term in the graph (`/data/bo4-cw#<code>`), keep the format of the file.
  A new list needs a page in `data/` and an entry in `_data/lod.yml` (`datasets`).
- The word lists of the T8/T9 error coder are `config/t89-errors/type<j>/words<i>.csv` (one word per line), they are
  a copy of the lists of `src/core/acts/tools/coder/error_coder.cpp`, update both. `tools/t89-error-coder.md` uses them.
- `graph.jsonld` describes the site as linked data (schema.org and DCAT): the pages with their parent, the
  software, the author, the games linked to Wikidata, and one term per error. The build fails if it isn't valid
  JSON-LD, and writes `graph.ttl` from it. The values to edit (author in `_config.yml`, games, datasets, pages
  `about`) are in `_data/lod.yml`.
- The dates need the git history (`fetch-depth: 0` in the CI), a page not committed yet has no `datePublished`.

## Keeping it up to date

- `dev/compile.md` documents the build process, update it when the CMake options, presets,
  dependencies, supported platforms, GPL build or packaging scripts change (see the root `AGENTS.md`).
- When a tool or option is added or changed, update the page of its section, or add one.
- When an MCP tool is added, renamed or changed (`ADD_MCP_TOOL`), update the page of its category in
  `mcp/`, or add a page for a new category.
- The command lines in the pages should be runnable, check them with `acts <tool> --help`.

## UI screenshots with the MCP server

The Qt UI embeds the ACTS MCP server, its `ui` tools (see `mcp/ui.md`) list and open the UI tools,
resize their windows and take a screenshot of them. Use them to illustrate the documentation of a UI
tool, and suggest it to the user when writing or updating a page about a UI widget:

1. Ask the user to start the UI (`acts-ui3`) and to enable the server in its MCP widget, the `ui` tools
   are only available when the server is started from the UI (not with `acts http_server`). If the
   `acts` MCP server isn't connected, tell the user instead of falling back to another way.
2. `ui_list_tools` to find the id of the widget, then `ui_open_tool` to open it (with `file` to load
   an example file).
3. `ui_resize_window` to get a readable size, `ui_screenshot` with `output` set to a `.png` file in
   `docs/img/` (the directory must exist). The window is selected before the capture.
4. Use the image in the page with `{{ '/img/file.png' | relative_url }}`.

Check the screenshot before using it, it shouldn't show private data (paths, game files, local
settings), and ask the user to prepare the widget when it needs a state only they can set up.

## Build and preview locally

Requires Ruby with the gems of `docs/Gemfile` (`bundle install`, the theme is downloaded from GitHub,
internet access is required).

```pwsh
cd docs
jekyll serve --livereload     # http://127.0.0.1:4000, rebuilds on save
jekyll build --destination $env:TEMP\acts-site   # build only, to check the warnings
```

- `_site/` is generated and ignored by git, never commit it.
- The only expected warnings are the Sass deprecations (`@import`, `darken()`, global built-in
  functions) from the theme. Any other warning (Liquid, missing include, link) should be fixed.
- On Windows, native gems (`http_parser.rb`) need a C toolchain (MSYS2 `make`). If the install fails,
  use RubyInstaller with Devkit, or Docker (`jekyll/jekyll` image).
- Check that a new page has the theme (stylesheet in its HTML) and appears in the sidebar.

## Validation (CI)

The workflow `.github/workflows/docs.yml` runs on every push or pull request changing `docs/`. It
builds the site with `docs/Gemfile`, fails on any build warning other than the theme's Sass
deprecations, then runs `htmlproofer` on the generated site to check the internal links, anchors and
images (external links are not checked). To reproduce it locally:

```sh
cd docs
bundle install
bundle exec jekyll build --destination _site
bundle exec htmlproofer _site --disable-external --no-enforce-https
```

`htmlproofer` needs libcurl, so it only runs on Linux/macOS (and in the CI), on Windows only the build step can be
reproduced. `Gemfile.lock` is ignored by git. On Windows, if the theme download fails with a certificate
error, set `SSL_CERT_FILE` to a CA bundle (for example the one shipped with Git for Windows).
