// sc::treesitter on PHP: the tree's shape, fields, positions and text, walking it, errors in bad code,
// queries with captures and text predicates, and moves.
#include <sc/treesitter/treesitter.h>
#include <sc_test.h>

#include <stdexcept>
#include <string>
#include <vector>

namespace ts = sc::treesitter;

namespace {
    const char *page = R"php(<?php
    $StandardsVersion = [1, 0, 1];
    Config::Start();

    function Basic(): bool
    {
        $Form = new InputForm();
        echo $Form;
        return true;
    }

    function helper($x)
    {
        return db()->query("select 1");
    }
)php";
}

int main() {
    SECTION("tree and root");
    {
        const ts::tree tree{ts::language::php, page};
        const auto root = tree.root();
        CHECK(!root.null());
        CHECK_EQ(root.type(), std::string_view{"program"});
        CHECK(!root.has_error());
        CHECK_EQ(root.text().size(), std::string{page}.size());
        CHECK_EQ(root.start().line(), 1u);
        CHECK(ts::version().starts_with("sc-treesitter "));
        CHECK(ts::version().find("tree-sitter-php 0.25.2") != std::string::npos);
    }

    SECTION("fields, children and positions");
    {
        const ts::tree tree{ts::language::php, page};
        std::vector<ts::node> functions;
        tree.root().visit([&](const ts::node &n) {
            if (n.type() == "function_definition") functions.push_back(n);
            return true;
        });
        CHECK_EQ(functions.size(), 2u);
        if (functions.size() == 2) {
            const auto &basic = functions[0];
            CHECK_EQ(basic.field("name").text(), std::string_view{"Basic"});
            CHECK_EQ(basic.field("return_type").text(), std::string_view{"bool"});
            CHECK_EQ(basic.start().line(), 5u);
            CHECK_EQ(basic.start().col(), 5u);
            CHECK_EQ(basic.field("name").parent(), basic);
            CHECK(functions[1].field("return_type").null());
            CHECK_EQ(functions[1].field("name").text(), std::string_view{"helper"});
            const auto params = functions[1].field("parameters");
            CHECK_EQ(params.named_child_count(), 1u);
            CHECK_EQ(params.named_child(0).type(), std::string_view{"simple_parameter"});
            CHECK(params.named_child(5).null());
            CHECK(basic.next_named_sibling() == functions[1]);
            CHECK(functions[1].previous_named_sibling() == basic);
            CHECK(basic.parent().type() == "program");
        }
    }

    SECTION("visit skips children when asked");
    {
        const ts::tree tree{ts::language::php, page};
        int bodies = 0, inside = 0;
        tree.root().visit([&](const ts::node &n) {
            if (n.type() == "compound_statement") {
                ++bodies;
                return false;
            }
            if (n.ancestor("compound_statement")) ++inside;
            return true;
        });
        CHECK_EQ(bodies, 2);
        CHECK_EQ(inside, 0);
    }

    SECTION("errors");
    {
        const ts::tree tree{ts::language::php, "<?php\nfunction ( {\n"};
        CHECK(tree.root().has_error());
        bool found = false;
        tree.root().visit([&](const ts::node &n) {
            if (n.error()) found = true;
            return true;
        });
        CHECK(found);
        const ts::node none;
        CHECK(none.null());
        CHECK(!none);
        CHECK(none.text().empty());
        CHECK(none.parent().null());
        CHECK(none.children().empty());
    }

    SECTION("queries");
    {
        const ts::tree tree{ts::language::php, page};
        const ts::query calls{ts::language::php, R"q(
            (function_call_expression function: (name) @fn (#eq? @fn "db")) @call
            (function_definition name: (name) @name (#match? @name "^[a-z]")) @lower
        )q"};
        const auto found = calls.matches(tree.root());
        CHECK_EQ(found.size(), 2u);
        int db = 0, lower = 0;
        for (const auto &m: found) {
            if (m.pattern == 0) {
                ++db;
                CHECK_EQ(m["fn"].text(), std::string_view{"db"});
                CHECK_EQ(m["call"].start().line(), 14u);
            } else {
                ++lower;
                CHECK_EQ(m["name"].text(), std::string_view{"helper"});
            }
            CHECK(m["nothing"].null());
        }
        CHECK_EQ(db, 1);
        CHECK_EQ(lower, 1);
        CHECK_THROWS_AS(ts::query(ts::language::php, "(no_such_node) @x"), std::invalid_argument);
        CHECK_THROWS_AS(ts::query(ts::language::php, "((name) @x (#frobnicate? @x \"y\"))"), std::invalid_argument);
    }

    SECTION("moves keep nodes valid");
    {
        ts::tree first{ts::language::php, "<?php echo 1;"};
        ts::tree moved{std::move(first)};
        CHECK_EQ(moved.root().type(), std::string_view{"program"});
        CHECK(moved.root().text().starts_with("<?php"));
    }

    TEST_SUMMARY();
}
