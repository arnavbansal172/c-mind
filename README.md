# c-mind

A zero-heap, sub-millisecond Pure C Markdown Mind-Map & Knowledge Graph Engine for terminal workflows and AI agents.

## Features
- **Ultra-Fast & Zero-Runtime**: Written in pure C11, compiled with `-O2 -D_FORTIFY_SOURCE=3 -fstack-protector-strong`. Binary size is only ~35 KB and executes in < 2ms using < 1.5MB RAM.
- **Hierarchical Outline Mind-Map (`c-mind tree <file.md>`)**: Renders structural tree outlines of headers and bullet points with line numbers and nesting levels.
- **Knowledge Graph Visualizer (`c-mind graph <dir>`)**: Scans Markdown notes directories, extracts `[[wikilinks]]`, computes backlinks, identifies hub notes, and prints an interactive ASCII/Unicode network graph.
- **AGY CLI Structured JSON (`c-mind json <dir>`)**: Emits structured JSON matrices of notes, titles, word counts, backlinks, and edges directly consumable by `agy` and autonomous agents.
- **Instant Keyword Search (`c-mind search <dir> <keyword>`)**: Fast multi-file search across note headers and content.

## Build & Install
```bash
make
make install
```

Installed to `~/.local/bin/c-mind`.

## Usage
```bash
# Mind-map tree of a markdown file:
c-mind tree document.md

# Visualize relationship graph of a notes vault:
c-mind graph ~/notes/

# Output structured JSON for AGY CLI:
c-mind json ~/notes/

# Search keyword across notes vault:
c-mind search ~/notes/ "search query"
```
