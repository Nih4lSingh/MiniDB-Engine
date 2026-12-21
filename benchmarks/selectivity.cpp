#include <minidb/bplus_tree.hpp>
#include <algorithm>
#include <chrono>
#include <iostream>
#include <random>
#include <vector>

using Ids = std::vector<minidb::BPlusTree::RowId>;

template<class Lookup>
double measure(Lookup lookup, Ids& result) {
    using Clock = std::chrono::steady_clock;
    auto start = Clock::now();
    result = lookup();
    return std::chrono::duration<double, std::micro>(Clock::now() - start).count();
}

int main() {
    constexpr int count = 1'000'000;
    std::vector<double> keys(count);
    minidb::BPlusTree tree;
    for (int i = 0; i < count; ++i) {
        keys[i] = i;
        tree.insert(keys[i], i);
    }

    std::mt19937 random(42);
    std::cout << "matches,percent,index_us,scan_us,scan_over_index\n";
    for (int matches : {1, 10, 100, 1000, 10000, 25000, 50000, 75000,
                        100000, 200000, 500000, 1000000}) {
        std::uniform_int_distribution<int> pick(0, count - matches);
        std::vector<double> indexed, scanned;
        // Discard two warmup pairs and alternate which lookup goes first.
        for (int trial = 0; trial < 33; ++trial) {
            double low = pick(random);
            double high = low + matches - 1;
            auto search = [&] { return tree.findRange({low, true}, {high, true}); };
            auto scan = [&] {
                Ids ids;
                for (std::size_t id = 0; id < keys.size(); ++id)
                    if (keys[id] >= low && keys[id] <= high) ids.push_back(id);
                return ids;
            };

            Ids a, b;
            double indexTime, scanTime;
            if (trial % 2 == 0) {
                indexTime = measure(search, a);
                scanTime = measure(scan, b);
            } else {
                scanTime = measure(scan, b);
                indexTime = measure(search, a);
            }
            if (a != b || a.size() != static_cast<std::size_t>(matches)) {
                std::cerr << "Result mismatch for [" << low << ", " << high << "]\n";
                return 1;
            }
            if (trial >= 2) {
                indexed.push_back(indexTime);
                scanned.push_back(scanTime);
            }
        }
        std::sort(indexed.begin(), indexed.end());
        std::sort(scanned.begin(), scanned.end());
        double indexUs = indexed[indexed.size()/2];
        double scanUs = scanned[scanned.size()/2];
        std::cout << matches << ',' << 100.0 * matches / count << ','
                  << indexUs << ',' << scanUs << ',' << scanUs / indexUs << '\n';
    }
}
