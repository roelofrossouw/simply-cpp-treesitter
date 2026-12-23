# simply-cpp-treesitter

Syntax trees of source code for C++20, from [tree-sitter](https://tree-sitter.github.io/) with its grammars compiled in. It's for tools that read code, like checkers, linters and formatters. The grammar compiled in so far is PHP 8.x (tree-sitter-php's `php` grammar, which also reads the HTML around `<?php ... ?>`).

tree-sitter's own types and symbols stay inside the library, so a program needs no tree-sitter headers, and it can still link a tree-sitter of its own.

```cpp
#include <sc/treesitter/treesitter.h>

namespace ts = sc::treesitter;

const ts::tree tree{ts::language::php, source};      // never fails: bad code gives ERROR nodes
tree.root().visit([](const ts::node &n) {
    if (n.type() == "function_definition")
        std::cout << n.field("name").text() << " at line " << n.start().line() << "\n";
    return true;                                     // false: skip the node's children
});

// Queries: S-expression patterns with @captures and #eq? / #not-eq? / #match? / #not-match?
const ts::query calls{ts::language::php, R"((function_call_expression function: (name) @fn (#eq? @fn "db")) @call)"};
for (const auto &m: calls.matches(tree.root()))
    std::cout << m["call"].start().line() << ": " << m["call"].text() << "\n";
```

- `sc::treesitter::tree`: a parsed source; it keeps its own copy of the source, and `node::text()` views into it.
- `sc::treesitter::node`: a small value, valid as long as its tree lives. It has `type()`, `named()`, `error()`, `has_error()`, `text()`, `start()`/`end()` (row and column from 0; `line()`/`col()` from 1), children, fields (`field("name")`), siblings, `parent()`, `ancestor(type)`, `visit()` and `sexp()`. A missing node is null, and its values are empty.
- `sc::treesitter::query`: compiled once, it runs on any node of a tree of its language.

The node and field names are the grammar's own. tree-sitter-php's are listed in its `node-types.json`.

## Building

```bash
scripts/install.sh
```

The only dependency is sc-core, for the suite's build helpers. tree-sitter 0.27.3 and tree-sitter-php 0.25.2 are in `third_party`, as released (both MIT; see NOTICE).

## Licence

Apache-2.0. tree-sitter and tree-sitter-php are MIT; their licences are in NOTICE, which the packages install.
