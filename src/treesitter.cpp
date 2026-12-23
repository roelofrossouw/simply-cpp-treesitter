#include <sc/treesitter/treesitter.h>

#include <tree_sitter/api.h>

#include <cstdlib>
#include <cstring>
#include <regex>
#include <stdexcept>

extern "C" const TSLanguage *tree_sitter_php();

namespace sc::treesitter {
    namespace {
        static_assert(sizeof(TSNode) == sizeof(std::uint32_t) * 4 + sizeof(void *) * 2, "TSNode's layout changed");

        TSNode ts(const node::raw &value) {
            TSNode out;
            std::memcpy(out.context, value.context, sizeof out.context);
            out.id = value.id;
            out.tree = static_cast<const TSTree *>(value.tree);
            return out;
        }

        const TSLanguage *grammar(const language lang) {
            switch (lang) {
                case language::php:
                    return tree_sitter_php();
            }
            throw std::invalid_argument("sc::treesitter: unknown language");
        }
    }

    // ---- node ------------------------------------------------------------------------------------------------

#define SC_TS(n) ts((n).value_)

    bool node::null() const { return owner_ == nullptr || ts_node_is_null(SC_TS(*this)); }

    std::string_view node::type() const { return null() ? std::string_view{} : std::string_view{ts_node_type(SC_TS(*this))}; }

    bool node::named() const { return !null() && ts_node_is_named(SC_TS(*this)); }

    bool node::error() const { return !null() && (ts_node_is_error(SC_TS(*this)) || ts_node_is_missing(SC_TS(*this))); }

    bool node::has_error() const { return !null() && ts_node_has_error(SC_TS(*this)); }

    std::uint32_t node::start_byte() const { return null() ? 0 : ts_node_start_byte(SC_TS(*this)); }

    std::uint32_t node::end_byte() const { return null() ? 0 : ts_node_end_byte(SC_TS(*this)); }

    std::string_view node::text() const {
        if (null()) return {};
        const auto &source = owner_->source();
        const auto from = std::min<std::size_t>(start_byte(), source.size());
        const auto to = std::min<std::size_t>(end_byte(), source.size());
        return std::string_view{source}.substr(from, to - from);
    }

    point node::start() const {
        if (null()) return {};
        const auto p = ts_node_start_point(SC_TS(*this));
        return {p.row, p.column};
    }

    point node::end() const {
        if (null()) return {};
        const auto p = ts_node_end_point(SC_TS(*this));
        return {p.row, p.column};
    }

    namespace {
        node::raw raw_of(const TSNode &n) {
            node::raw out;
            std::memcpy(out.context, n.context, sizeof out.context);
            out.id = n.id;
            out.tree = n.tree;
            return out;
        }
    }

    std::uint32_t node::child_count() const { return null() ? 0 : ts_node_child_count(SC_TS(*this)); }

    std::uint32_t node::named_child_count() const { return null() ? 0 : ts_node_named_child_count(SC_TS(*this)); }

    node node::child(const std::uint32_t index) const {
        if (null() || index >= child_count()) return {};
        return {raw_of(ts_node_child(SC_TS(*this), index)), owner_};
    }

    node node::named_child(const std::uint32_t index) const {
        if (null() || index >= named_child_count()) return {};
        return {raw_of(ts_node_named_child(SC_TS(*this), index)), owner_};
    }

    std::vector<node> node::children() const {
        std::vector<node> out;
        const auto count = child_count();
        out.reserve(count);
        for (std::uint32_t i = 0; i < count; ++i) out.push_back(child(i));
        return out;
    }

    std::vector<node> node::named_children() const {
        std::vector<node> out;
        const auto count = named_child_count();
        out.reserve(count);
        for (std::uint32_t i = 0; i < count; ++i) out.push_back(named_child(i));
        return out;
    }

    node node::field(const std::string_view name) const {
        if (null()) return {};
        const auto found = ts_node_child_by_field_name(SC_TS(*this), name.data(), static_cast<std::uint32_t>(name.size()));
        if (ts_node_is_null(found)) return {};
        return {raw_of(found), owner_};
    }

    std::vector<node> node::fields(const std::string_view name) const {
        std::vector<node> out;
        const auto count = child_count();
        for (std::uint32_t i = 0; i < count; ++i)
            if (field_name_of(i) == name) out.push_back(child(i));
        return out;
    }

    std::string_view node::field_name_of(const std::uint32_t index) const {
        if (null() || index >= child_count()) return {};
        const char *name = ts_node_field_name_for_child(SC_TS(*this), index);
        return name ? std::string_view{name} : std::string_view{};
    }

    node node::parent() const {
        if (null()) return {};
        const auto p = ts_node_parent(SC_TS(*this));
        return ts_node_is_null(p) ? node{} : node{raw_of(p), owner_};
    }

    node node::next_sibling() const {
        if (null()) return {};
        const auto p = ts_node_next_sibling(SC_TS(*this));
        return ts_node_is_null(p) ? node{} : node{raw_of(p), owner_};
    }

    node node::previous_sibling() const {
        if (null()) return {};
        const auto p = ts_node_prev_sibling(SC_TS(*this));
        return ts_node_is_null(p) ? node{} : node{raw_of(p), owner_};
    }

    node node::next_named_sibling() const {
        if (null()) return {};
        const auto p = ts_node_next_named_sibling(SC_TS(*this));
        return ts_node_is_null(p) ? node{} : node{raw_of(p), owner_};
    }

    node node::previous_named_sibling() const {
        if (null()) return {};
        const auto p = ts_node_prev_named_sibling(SC_TS(*this));
        return ts_node_is_null(p) ? node{} : node{raw_of(p), owner_};
    }

    node node::ancestor(const std::string_view of_type) const {
        for (auto at = parent(); !at.null(); at = at.parent())
            if (at.type() == of_type) return at;
        return {};
    }

    void node::visit(const std::function<bool(const node &)> &descend) const {
        if (null()) return;
        TSTreeCursor cursor = ts_tree_cursor_new(SC_TS(*this));
        bool going_down = true;
        while (true) {
            if (going_down) {
                const node here{raw_of(ts_tree_cursor_current_node(&cursor)), owner_};
                if (descend(here) && ts_tree_cursor_goto_first_child(&cursor)) continue;
            }
            if (ts_tree_cursor_goto_next_sibling(&cursor)) {
                going_down = true;
                continue;
            }
            if (!ts_tree_cursor_goto_parent(&cursor)) break;
            going_down = false;
        }
        ts_tree_cursor_delete(&cursor);
    }

    std::string node::sexp() const {
        if (null()) return {};
        char *text = ts_node_string(SC_TS(*this));
        std::string out{text};
        std::free(text);
        return out;
    }

    bool node::operator==(const node &other) const {
        if (null() || other.null()) return null() == other.null();
        return ts_node_eq(SC_TS(*this), SC_TS(other));
    }

    // ---- tree ------------------------------------------------------------------------------------------------

    struct tree::impl {
        TSParser *parser = nullptr;
        TSTree *tree = nullptr;

        ~impl() {
            if (tree) ts_tree_delete(tree);
            if (parser) ts_parser_delete(parser);
        }
    };

    tree::tree(const sc::treesitter::language lang, std::string source)
        : impl_{std::make_unique<impl>()}, source_{std::move(source)}, language_{lang} {
        impl_->parser = ts_parser_new();
        if (!ts_parser_set_language(impl_->parser, grammar(lang)))
            throw std::runtime_error("sc::treesitter: the grammar's ABI version doesn't match tree-sitter's");
        impl_->tree = ts_parser_parse_string(impl_->parser, nullptr, source_.data(), static_cast<std::uint32_t>(source_.size()));
        if (!impl_->tree) throw std::runtime_error("sc::treesitter: the parse was cancelled");
    }

    tree::~tree() = default;
    tree::tree(tree &&) noexcept = default;
    tree &tree::operator=(tree &&) noexcept = default;

    node tree::root() const { return {raw_of(ts_tree_root_node(impl_->tree)), this}; }

    // ---- query -----------------------------------------------------------------------------------------------

    namespace {
        // A text predicate of one pattern: #eq? / #not-eq? / #match? / #not-match? on a capture, against a
        // string or another capture.
        struct predicate {
            enum kind { eq, match } what = eq;
            bool negate = false;
            std::uint32_t capture = 0;
            bool against_capture = false;
            std::uint32_t other = 0;
            std::string text;
            std::regex pattern;
        };
    }

    struct query::impl {
        TSQuery *query = nullptr;
        std::vector<std::vector<predicate>> predicates; // by pattern

        ~impl() {
            if (query) ts_query_delete(query);
        }
    };

    query::query(const language lang, const std::string_view pattern) : impl_{std::make_unique<impl>()} {
        std::uint32_t error_offset = 0;
        TSQueryError error = TSQueryErrorNone;
        impl_->query = ts_query_new(grammar(lang), pattern.data(), static_cast<std::uint32_t>(pattern.size()), &error_offset, &error);
        if (!impl_->query)
            throw std::invalid_argument("sc::treesitter: query error " + std::to_string(static_cast<int>(error)) + " at offset " +
                                        std::to_string(error_offset));
        const auto patterns = ts_query_pattern_count(impl_->query);
        impl_->predicates.resize(patterns);
        for (std::uint32_t p = 0; p < patterns; ++p) {
            std::uint32_t steps = 0;
            const TSQueryPredicateStep *step = ts_query_predicates_for_pattern(impl_->query, p, &steps);
            std::vector<const TSQueryPredicateStep *> one;
            auto string_of = [&](const std::uint32_t id) {
                std::uint32_t length = 0;
                const char *s = ts_query_string_value_for_id(impl_->query, id, &length);
                return std::string{s, length};
            };
            for (std::uint32_t i = 0; i < steps; ++i) {
                if (step[i].type != TSQueryPredicateStepTypeDone) {
                    one.push_back(&step[i]);
                    continue;
                }
                if (one.size() == 3 && one[0]->type == TSQueryPredicateStepTypeString && one[1]->type == TSQueryPredicateStepTypeCapture) {
                    const auto name = string_of(one[0]->value_id);
                    predicate pr;
                    if (name == "eq?" || name == "not-eq?") pr.what = predicate::eq;
                    else if (name == "match?" || name == "not-match?") pr.what = predicate::match;
                    else throw std::invalid_argument("sc::treesitter: unknown predicate #" + name);
                    pr.negate = name.starts_with("not-");
                    pr.capture = one[1]->value_id;
                    if (one[2]->type == TSQueryPredicateStepTypeCapture) {
                        if (pr.what == predicate::match) throw std::invalid_argument("sc::treesitter: #match? needs a string");
                        pr.against_capture = true;
                        pr.other = one[2]->value_id;
                    } else {
                        pr.text = string_of(one[2]->value_id);
                        if (pr.what == predicate::match) pr.pattern = std::regex{pr.text, std::regex::ECMAScript};
                    }
                    impl_->predicates[p].push_back(std::move(pr));
                } else if (!one.empty()) {
                    throw std::invalid_argument("sc::treesitter: unsupported predicate in pattern " + std::to_string(p));
                }
                one.clear();
            }
        }
    }

    query::~query() = default;
    query::query(query &&) noexcept = default;
    query &query::operator=(query &&) noexcept = default;

    node query::match::operator[](const std::string_view name) const {
        for (const auto &c: captures)
            if (c.name == name) return c.node;
        return {};
    }

    std::vector<query::match> query::matches(const node &where) const {
        std::vector<match> out;
        if (where.null()) return out;
        TSQueryCursor *cursor = ts_query_cursor_new();
        ts_query_cursor_exec(cursor, impl_->query, SC_TS(where));
        TSQueryMatch found;
        while (ts_query_cursor_next_match(cursor, &found)) {
            match m;
            m.pattern = found.pattern_index;
            for (std::uint16_t i = 0; i < found.capture_count; ++i) {
                std::uint32_t length = 0;
                const char *name = ts_query_capture_name_for_id(impl_->query, found.captures[i].index, &length);
                m.captures.push_back({std::string_view{name, length}, node{raw_of(found.captures[i].node), where.owner_}});
            }
            auto text_of = [&](const std::uint32_t capture_id) -> std::string_view {
                for (std::uint16_t i = 0; i < found.capture_count; ++i)
                    if (found.captures[i].index == capture_id) return m.captures[i].node.text();
                return {};
            };
            bool keep = true;
            for (const auto &pr: impl_->predicates[found.pattern_index]) {
                const auto text = text_of(pr.capture);
                bool ok;
                if (pr.what == predicate::eq) ok = text == (pr.against_capture ? text_of(pr.other) : std::string_view{pr.text});
                else ok = std::regex_search(text.begin(), text.end(), pr.pattern);
                if (ok == pr.negate) {
                    keep = false;
                    break;
                }
            }
            if (keep) out.push_back(std::move(m));
        }
        ts_query_cursor_delete(cursor);
        return out;
    }

#undef SC_TS

    std::string version() {
        return std::string{"sc-treesitter "} + SC_TREESITTER_VERSION + " (tree-sitter " + SC_TREESITTER_TS_VERSION + ", tree-sitter-php " +
               SC_TREESITTER_PHP_VERSION + ")";
    }
}
