#include <minidb/bplus_tree.hpp>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <random>
#include <vector>

using Clock = std::chrono::steady_clock;

int main() {
    std::cout << "rows,build_ms,index_us_per_query,scan_us_per_query,checksum\n";
    for (std::size_t n : {1000u, 10000u, 100000u, 1000000u}) {
        minidb::BPlusTree tree;
        std::vector<double> keys(n);
        auto start = Clock::now();
        for (std::size_t i = 0; i < n; ++i) {
            keys[i] = static_cast<double>(i);
            tree.insert(keys[i], i);
        }
        double buildMs = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
        std::mt19937 rng(42);
        std::uniform_int_distribution<int> distribution(0, static_cast<int>(n) - 11);
        std::vector<int> queries(300);
        for (auto& query : queries) query = distribution(rng);
        std::vector<double> indexTimes, scanTimes;
        std::uint64_t checksum = 0;
        for (int repeat = 0; repeat < 5; ++repeat) {
            std::uint64_t indexed = 0, scanned = 0;
            start = Clock::now();
            for (int low : queries) {
                auto ids = tree.findRange({double(low), true}, {double(low + 9), true});
                for (auto id : ids) indexed += id + 1;
            }
            indexTimes.push_back(std::chrono::duration<double, std::micro>(Clock::now() - start).count() / queries.size());
            start = Clock::now();
            for (int low : queries) {
                for (std::size_t id = 0; id < keys.size(); ++id)
                    if (keys[id] >= low && keys[id] <= low + 9) scanned += id + 1;
            }
            scanTimes.push_back(std::chrono::duration<double, std::micro>(Clock::now() - start).count() / queries.size());
            if (indexed != scanned) {
                std::cerr << "Benchmark result mismatch\n";
                return 1;
            }
            checksum = indexed;
        }
        std::sort(indexTimes.begin(), indexTimes.end());
        std::sort(scanTimes.begin(), scanTimes.end());
        std::cout << n << ',' << buildMs << ',' << indexTimes[2] << ',' << scanTimes[2] << ',' << checksum << '\n';
    }
}

