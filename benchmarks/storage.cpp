#include <minidb/database.hpp>
#include <windows.h>
#include <psapi.h>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <stdexcept>

using namespace minidb;
namespace fs = std::filesystem;

double privateMiB() {
    PROCESS_MEMORY_COUNTERS_EX info{};
    if (!GetProcessMemoryInfo(GetCurrentProcess(),
            reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&info), sizeof(info)))
        throw std::runtime_error("Cannot read process memory");
    return info.PrivateUsage / 1048576.0;
}

double elapsed(auto action) {
    using Clock = std::chrono::steady_clock;
    auto start = Clock::now();
    action();
    return std::chrono::duration<double, std::milli>(Clock::now()-start).count();
}

struct Scratch {
    fs::path dir = fs::temp_directory_path() /
        ("minidb-bench-" + std::to_string(GetCurrentProcessId()));
    Scratch() {
        if (!fs::create_directory(dir)) throw std::runtime_error("Scratch directory exists");
    }
    ~Scratch() {
        std::error_code ec;
        fs::remove(dir / "snapshot.db", ec);
        fs::remove(dir, ec);
    }
};

int main(int argc, char** argv) try {
    if (argc != 3) throw std::runtime_error("Usage: minidb_storage rows indexes");
    int rows = std::stoi(argv[1]), indexes = std::stoi(argv[2]);
    if (rows < 1 || indexes < 0 || indexes > 3) throw std::runtime_error("Invalid parameters");
    Scratch scratch;
    auto file = (scratch.dir / "snapshot.db").string();
    auto build = [&](Database& db) {
        for (int i = 0; i < indexes; ++i) {
            std::string column(1, char('a' + i));
            db.createIndex({"idx_" + column, column, "data"});
        }
    };
    double memory, insertMs, saveMs, rebuildMs = 0;
    {
        Database db;
        db.createTable({"data", {{"a",DataType::Integer},{"b",DataType::Integer},{"c",DataType::Integer}}});
        InsertStatement row{"data", {}, std::vector<Token>(3, {TokenKind::Number,"0",0})};
        auto baseline = privateMiB();
        build(db);
        insertMs = elapsed([&] {
            for (int i = 0; i < rows; ++i) {
                for (int j = 0; j < 3; ++j)
                    row.values[j].text = std::to_string(i + j);
                db.insertTable(row);
            }
        });
        memory = privateMiB() - baseline;
        saveMs = elapsed([&] { db.save(file); });
    }
    Database restored;
    double loadMs = elapsed([&] { restored.load(file); });
    // Time the equivalent rebuild separately on the unindexed snapshot.
    if (!indexes) {
        auto add = [&](std::string name) {
            return elapsed([&] { restored.createIndex({"idx_" + name, name, "data"}); });
        };
        rebuildMs = add("a");
        std::cout << "build1_ms=" << rebuildMs << " ";
        rebuildMs += add("b");
        rebuildMs += add("c");
        std::cout << "build3_ms=" << rebuildMs << " ";
    }
    std::cout << rows << "," << indexes << "," << memory << "," << insertMs
              << "," << saveMs << "," << loadMs << "," << fs::file_size(file) << std::endl;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
