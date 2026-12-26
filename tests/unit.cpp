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

void negativeNumberTests() {
    using namespace minidb;
    auto insert = parseStatement(tokenize("INSERT INTO readings VALUES (-17, -0.25);"));
    require(insert && insert->insert.values.size() == 2, "negative INSERT rejected");
    const auto& values = insert->insert.values;
    require(values[0].kind == TokenKind::Number && values[0].text == "-17" &&
            values[1].kind == TokenKind::Number && values[1].text == "-0.25",
            "signed INSERT values changed");
    auto select = parseStatement(tokenize("SELECT * FROM readings WHERE -0.25 < temp;"));
    require(select && select->select.expression.LHS.text == "-0.25", "negative left operand");
    for (auto sql : {"INSERT INTO readings VALUES (-);", "SELECT * FROM readings WHERE temp < --2;"})
        require(!parseStatement(tokenize(sql)), "invalid sign accepted");

    BPlusTree tree;
    using Ids = std::vector<BPlusTree::RowId>;
    std::size_t id = 0;
    for (double key : {0.0, -0.25, 1.5, -10.0, -0.25, -0.5})
        tree.insert(key, id++);
    require(tree.findRange({-0.25, true}, {-0.25, true}) == Ids{1, 4}, "negative duplicate keys");
    require(tree.findRange({-10, false}, {0, false}) == Ids{5, 1, 4}, "negative open range");
    require(tree.findRange({-0.5, true}, {0, true}) == Ids{5, 1, 4, 0}, "range through zero");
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
        negativeNumberTests();
        std::cout << "Unit tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}

