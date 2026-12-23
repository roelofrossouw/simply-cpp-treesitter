// sc::treesitter: source code parsed into a syntax tree with tree-sitter, for tools that read code
// (checkers, linters, formatters). The grammars are compiled in; tree-sitter's own types stay inside the
// library, so a program needs no tree-sitter headers.
//
//     sc::treesitter::tree tree{sc::treesitter::language::php, source};
//     tree.root().visit([](const sc::treesitter::node &n) {
//         if (n.type() == "function_call_expression") std::cout << n.field("function").text() << "\n";
//         return true; // descend into n's children
//     });
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace sc::treesitter {
    // The grammars compiled in.
    enum class language {
        php, // PHP 8.x with the HTML around <?php ... ?> (tree-sitter-php's "php" grammar)
    };

    // A position in the source: row and column count from 0, the column in bytes.
    struct point {
        std::uint32_t row = 0;
        std::uint32_t column = 0;

        // 1-based line and column, as editors and compilers print them.
        [[nodiscard]] std::uint32_t line() const { return row + 1; }
        [[nodiscard]] std::uint32_t col() const { return column + 1; }

        auto operator<=>(const point &) const = default;
    };

    class tree;

    // A node of a tree: a small value, valid as long as its tree lives. A null node (no such child, no
    // parent) answers null() and empty values for everything else.
    class node {
    public:
        // tree-sitter's TSNode, kept opaque: for the library's own use.
        struct raw {
            std::uint32_t context[4]{};
            const void *id = nullptr;
            const void *tree = nullptr;
        };

        node() = default;

        [[nodiscard]] bool null() const;
        explicit operator bool() const { return !null(); }

        // The grammar's name for the node (function_definition, variable_name, "=" for an anonymous token).
        [[nodiscard]] std::string_view type() const;
        // Named nodes are the grammar's rules; anonymous ones are punctuation and keywords.
        [[nodiscard]] bool named() const;
        // An ERROR node, or one the parser inserted because it was missing.
        [[nodiscard]] bool error() const;
        // This node or one below it is an error.
        [[nodiscard]] bool has_error() const;

        [[nodiscard]] std::string_view text() const;
        [[nodiscard]] point start() const;
        [[nodiscard]] point end() const;
        [[nodiscard]] std::uint32_t start_byte() const;
        [[nodiscard]] std::uint32_t end_byte() const;

        [[nodiscard]] std::uint32_t child_count() const;
        [[nodiscard]] std::uint32_t named_child_count() const;
        [[nodiscard]] node child(std::uint32_t index) const;
        [[nodiscard]] node named_child(std::uint32_t index) const;
        [[nodiscard]] std::vector<node> children() const;
        [[nodiscard]] std::vector<node> named_children() const;
        // The child in a field of the grammar (a function_definition's "name", "parameters", "return_type").
        [[nodiscard]] node field(std::string_view name) const;
        // Every child in that field (an argument list's arguments have none; a union type's types do).
        [[nodiscard]] std::vector<node> fields(std::string_view name) const;
        // The field the child at index is in, or empty.
        [[nodiscard]] std::string_view field_name_of(std::uint32_t index) const;

        [[nodiscard]] node parent() const;
        [[nodiscard]] node next_sibling() const;
        [[nodiscard]] node previous_sibling() const;
        [[nodiscard]] node next_named_sibling() const;
        [[nodiscard]] node previous_named_sibling() const;

        // The nearest ancestor (not this node) of the given type, or a null node.
        [[nodiscard]] node ancestor(std::string_view type) const;

        // Every node from this one down, depth first in source order; descend returns false to skip a node's
        // children. Anonymous nodes are visited too.
        void visit(const std::function<bool(const node &)> &descend) const;

        // The S-expression tree-sitter prints for the node, for tests and debugging.
        [[nodiscard]] std::string sexp() const;

        // The same node of the same tree.
        bool operator==(const node &other) const;

    private:
        friend class tree;
        friend class query;

        node(const raw &value, const tree *owner) : value_{value}, owner_{owner} {}

        raw value_{};
        const tree *owner_ = nullptr;
    };

    // A parsed source. It keeps its own copy of the source, which node::text() views into. Parsing never
    // fails on bad code: the tree then holds ERROR nodes (root().has_error()).
    class tree {
    public:
        tree(sc::treesitter::language lang, std::string source);
        ~tree();
        tree(const tree &) = delete;
        tree &operator=(const tree &) = delete;
        tree(tree &&) noexcept;
        tree &operator=(tree &&) noexcept;

        [[nodiscard]] node root() const;
        [[nodiscard]] const std::string &source() const { return source_; }
        [[nodiscard]] sc::treesitter::language language() const { return language_; }

    private:
        friend class node;

        struct impl;
        std::unique_ptr<impl> impl_;
        std::string source_;
        sc::treesitter::language language_;
    };

    // A tree-sitter query (S-expression patterns with @captures and #eq?/#match? predicates), compiled once
    // and run on any node of a tree of its language. Throws std::invalid_argument with the offset of a
    // pattern it can't compile.
    class query {
    public:
        struct capture {
            std::string_view name;
            sc::treesitter::node node;
        };

        struct match {
            std::uint32_t pattern = 0;
            std::vector<capture> captures;

            // The first capture of that name, or a null node.
            [[nodiscard]] sc::treesitter::node operator[](std::string_view name) const;
        };

        query(language lang, std::string_view pattern);
        ~query();
        query(const query &) = delete;
        query &operator=(const query &) = delete;
        query(query &&) noexcept;
        query &operator=(query &&) noexcept;

        // Every match below (and including) the node, in source order, with the text predicates applied.
        [[nodiscard]] std::vector<match> matches(const node &where) const;

    private:
        struct impl;
        std::unique_ptr<impl> impl_;
    };

    // The library's version and the grammars', as "sc-treesitter <v> (tree-sitter <v>, tree-sitter-php <v>)".
    [[nodiscard]] std::string version();
}
