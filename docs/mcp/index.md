---
title: mcp.index.title
layout: default
nav_order: 7
has_children: true
permalink: /mcp/
---

# {% t mcp.index.title %} {#mcp-server}
{: .no_toc }

{% t mcp.index.mcp-server.1 %}

1. TOC
{:toc}

## {% t mcp.index.start-the-server %} {#start-the-server}

### {% t mcp.index.using-the-ui %} {#using-the-ui}

{% t mcp.index.using-the-ui.1 %}

### {% t mcp.index.using-the-cli %} {#using-the-cli}

{% t mcp.index.using-the-cli.1 %}

```pwsh
acts http_server
```

{% t mcp.index.using-the-cli.2 %}

{% t mcp.index.using-the-cli.3 %}

{% t mcp.index.using-the-cli.4 %}

{% t mcp.index.using-the-cli.5 %}

{% t mcp.index.using-the-cli.6 %}

{% t mcp.index.using-the-cli.7 %}

### {% t mcp.index.options %} {#options}

```text
acts http_server (options)
```

{% t mcp.index.options.1 %}

{% t mcp.index.options.2 %}

{% t mcp.index.options.3 %}

## {% t mcp.index.add-the-server-to-a-client %} {#add-the-server-to-a-client}

### {% t mcp.index.claude-code %} {#claude-code}

{% t mcp.index.claude-code.1 %}

```sh
# all the tools
claude mcp add --transport http acts http://127.0.0.1:22808/mcp

# only a category, with its own name
claude mcp add --transport http acts-gsc http://127.0.0.1:22808/mcp/gsc
claude mcp add --transport http acts-common http://127.0.0.1:22808/mcp/common
```

{% t mcp.index.claude-code.2 %}

```sh
claude mcp list
```

{% t mcp.index.claude-code.3 %}

{% t mcp.index.claude-code.4 %}

```json
{
  "mcpServers": {
    "acts": {
      "type": "http",
      "url": "http://127.0.0.1:22808/mcp"
    }
  }
}
```

### {% t mcp.index.other-clients %} {#other-clients}

{% t mcp.index.other-clients.1 %}

```json
{
  "servers": {
    "acts": {
      "type": "http",
      "url": "http://127.0.0.1:22808/mcp"
    }
  }
}
```

{% t mcp.index.other-clients.2 %}

```sh
npx mcp-remote http://127.0.0.1:22808/mcp
```

## {% t mcp.index.tools %} {#tools}

{% t mcp.index.tools.1 %}

{% t mcp.index.tools.2 %}

## {% t mcp.index.sources %} {#sources}

{% t mcp.index.sources.1 %}
