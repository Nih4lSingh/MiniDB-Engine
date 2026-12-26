#include <minidb/database.hpp>
#include <filesystem>
#include <iostream>
#include <random>
#include <stdexcept>

namespace fs = std::filesystem;
using namespace minidb;

void expectFileError(auto action) {
    try {
        action();
    } catch (const DatabaseFileError&) {
        return;
    }
    throw std::runtime_error("Expected a storage failure");
}

void verify(Database& db) {
    // CTest rejects any output containing the failed row's label.
    for (auto sql : {"SELECT label FROM t;", "SELECT label FROM t WHERE id = 7;", "SELECT label FROM t WHERE id = 8;"}) {
        db.selectTable(parseStatement(tokenize(sql)).value().select);
    }
}

int main() try {
    const auto original = fs::current_path();
    const auto dir = fs::temp_directory_path() / ("minidb-test-" + std::to_string(std::random_device{}()));
    if (!fs::create_directory(dir)) throw std::runtime_error("Test directory exists");
    fs::current_path(dir);
    Database db;
    const CreateTableStatement schema{"t", {{"id", DataType::Integer}, {"label", DataType::Text}}};
    const CreateIndexStatement idx{"idx", "id", "t"};
    const fs::path file = "memory/t.db";
    fs::create_directories(file);
    expectFileError([&] { db.createTable(schema); });
    fs::remove(file);
    db.createTable(schema);

    fs::rename(file, "backup");
    expectFileError([&] { db.createIndex(idx); });
    if (fs::exists(file)) throw std::runtime_error("Recreated missing table file");
    fs::rename("backup", file);
    db.createIndex(idx);

    fs::rename(file, "backup");
    expectFileError([&] {
        db.insertTable(parseStatement(tokenize("INSERT INTO t VALUES (7, 'ghost');")).value().insert);
    });
    if (fs::exists(file)) throw std::runtime_error("Recreated missing table file");
    fs::rename("backup", file);
    db.insertTable(parseStatement(tokenize("INSERT INTO t VALUES (8, 'saved');")).value().insert);
    verify(db);
    Database restored;
    restored.load();
    verify(restored);
    fs::current_path(original);
    fs::remove_all(dir);
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
