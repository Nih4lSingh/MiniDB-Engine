#include <minidb/bplus_tree.hpp>
#include <minidb/parser.hpp>
#include <minidb/tokenizer.hpp>

#include <algorithm>
#include <iostream>
#include <map>
#include <random>
#include <stdexcept>
#include <vector>

namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void treeTests() {
    minidb::BPlusTree tree;
    using Range = minidb::BPlusTree::range;
    require(tree.findRange({0, true}, {10, true}).empty(), "empty tree");
    std::map<double, std::vector<std::size_t>> reference;
    std::vector<int> keys;
    for (int i = 0; i < 3000; ++i) keys.push_back(i % 401 - 200);
    std::mt19937 random(42);
    std::shuffle(keys.begin(), keys.end(), random);
    for (std::size_t id = 0; id < keys.size(); ++id) {
        tree.insert(keys[id], id);
        reference[keys[id]].push_back(id);
    }
    for (int low = -205; low <= 205; low += 7) {
        for (int high = low - 2; high <= 207; high += 13) {
            for (bool includeLow : {false, true}) {
                for (bool includeHigh : {false, true}) {
                    std::vector<std::size_t> expected;
                    for (const auto& [key, ids] : reference) {
                        if ((key > low || (includeLow && key == low)) &&
                            (key < high || (includeHigh && key == high))) {
                            expected.insert(expected.end(), ids.begin(), ids.end());
                        }
                    }
                    auto actual = tree.findRange(Range{double(low), includeLow},
                                                 Range{double(high), includeHigh});
                    require(actual == expected, "range differs from reference");
                }
            }
        }
    }
}

void parserTests() {
    auto tokens = minidb::tokenize("SELECT name FROM users WHERE score >= -2.5;");
    auto parsed = minidb::parseStatement(tokens);
    require(parsed.has_value(), "valid SELECT rejected");
    require(parsed->kind == minidb::Statement::Kind::Select &&
            parsed->select.condition &&
            parsed->select.expression.RHS.text == "-2.5", "incorrect SELECT parse");
    auto invalid = minidb::parseStatement(minidb::tokenize("SELECT FROM users;"));
    require(!invalid.has_value(), "invalid SELECT accepted");
    auto check = minidb::parseStatement(minidb::tokenize("SELECT * FROM users WHERE score Is NoT NuLl;"));
    require(check && check->select.expression.kind == minidb::Where::Kind::IsNotNull, "incorrect null check");
    for (const auto* suffix : {"IS", "IS NOT", "IS 'NULL'", "IS NULL NULL", "= NULL"}) {
        auto sql = std::string("SELECT * FROM users WHERE score ") + suffix + ";";
        require(!minidb::parseStatement(minidb::tokenize(sql)), "invalid null check accepted");
    }
    bool failed = false;
    try { minidb::tokenize("SELECT @;"); }
    catch (const minidb::TokenizeError&) { failed = true; }
    require(failed, "invalid character accepted");
}
}

int main() {
    try {
        treeTests();
        parserTests();
        std::cout << "Unit tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}

