# MiniDB benchmarks

[Back to MiniDB](../README.md) · [Build instructions](../README.md#quick-start)

Run the commands from the project root after building in Release mode.

## Range lookup by dataset size

```powershell
.\build-validation\minidb_benchmark.exe
```

The benchmark compares B+ tree range lookups against a linear scan of numeric keys. It uses 300 seeded queries, each matching 10 keys, and reports the median time per query across five runs. It also checks that both paths produce the same checksum. Times depend on the machine and build settings.

### Measured results

Release build, Windows, GCC 16.2.0 (MSYS2 UCRT64). One local run, times rounded.

**Speedup = linear scan time per query ÷ B+ tree lookup time per query**

| Rows | Build tree (ms) | Index (µs/query) | Scan (µs/query) | Speedup |
|---:|---:|---:|---:|---:|
| 1,000 | 0.511 | 0.226 | 0.532 | 2.4× |
| 10,000 | 4.219 | 0.285 | 5.225 | 18.3× |
| 100,000 | 41.669 | 2.410 | 52.392 | 21.7× |
| 1,000,000 | 911.064 | 5.146 | 1,059.600 | 205.9× |

For 1,000,000 rows, 1,059.600 ÷ 5.146 ≈ 205.9×. This comparison excludes the time to build the index.

These measurements cover in-memory numeric range lookups, excluding SQL parsing, printing and disk I/O. They do not measure every query workload.




## Selectivity benchmark

Run `.\build-validation\minidb_selectivity.exe` after the Release build above.

Selectivity is the percentage of keys a query matches. This run used one million distinct numeric keys inserted in ascending order. Each lookup returned a vector of matching row IDs. Both paths produced identical vectors and the expected counts in every trial.

| Matches | Selectivity | Index (µs) | Scan (µs) | Scan time ÷ index time |
|---:|---:|---:|---:|---:|
| 1 | 0.0001% | 5.4 | 662.8 | 122.74× |
| 10 | 0.001% | 6.1 | 578.7 | 94.87× |
| 100 | 0.01% | 9.2 | 566.9 | 61.62× |
| 1,000 | 0.1% | 32.5 | 514.4 | 15.83× |
| 10,000 | 1% | 252.7 | 638.6 | 2.53× |
| 25,000 | 2.5% | 632.6 | 680.5 | 1.08× |
| 50,000 | 5% | 1,269.7 | 678.3 | 0.53× |
| 75,000 | 7.5% | 1,988.9 | 759.7 | 0.38× |
| 100,000 | 10% | 2,645.4 | 786.7 | 0.30× |
| 200,000 | 20% | 6,612.6 | 1,445.1 | 0.22× |
| 500,000 | 50% | 16,105.2 | 2,490.5 | 0.15× |
| 1,000,000 | 100% | 29,296.9 | 3,666.1 | 0.13× |

Ratios above 1 favor the index. The faster method changed between 2.5% and 5% in this local Release run. The crossover can vary with hardware, data layout, and query workload.

Each row reports median latency over 31 paired queries after two warmups. The benchmark uses seeded range starts and alternates which method runs first. The earlier benchmark times batches and accumulates a checksum during the scan. This one times individual queries and includes building both result vectors. It excludes verification, tree construction, SQL processing, row retrieval, and disk I/O.

## Per-insert persistence

Each INSERT persisted one row. MDB2 (bd0ea8f) called save() after each mutation as the old CLI did. MDB3 (3b25e21) appended each row inside insertTable(). Both used one table with three ascending INT columns and zero or one prebuilt index.

| Rows | Indexes | MDB2 insert ms | MDB3 insert ms | Speedup | MDB2 load ms | MDB3 load ms |
|---:|---:|---:|---:|---:|---:|---:|
| 100 | 0 | 178.12 | 16.91 | 10.5x | 6.73 | 3.82 |
| 100 | 1 | 178.33 | 31.78 | 5.6x | 6.12 | 9.62 |
| 1,000 | 0 | 2,838.88 | 169.78 | 16.7x | 7.74 | 5.79 |
| 1,000 | 1 | 3,740.74 | 150.50 | 24.9x | 8.36 | 6.39 |
| 3,000 | 0 | 11,540.40 | 569.22 | 20.3x | 7.88 | 7.27 |
| 3,000 | 1 | 12,863.30 | 753.45 | 17.1x | 9.80 | 12.94 |

Speedup = median MDB2 insert time / median MDB3 insert time. [All 36 measurements](storage-results.csv) used Windows UCRT64 GCC 16.2, C++23, -O3 and three fresh processes per configuration, reversing order on trial two. Insert time includes value generation, index maintenance and file writes. It excludes schema setup, parsing and loading. Load measures an immediate reopen including index reconstruction. These are buffered writes without forced disk synchronization. Cache effects and background activity can affect timings.

The comparison stops at 3,000 rows because repeated snapshots write a quadratic total number of bytes. The extra record tags slightly increase MDB3 file size. At 3,000 rows without indexes the file grew from 230,787 to 233,763 bytes.

Run with Git and MSYS2 UCRT64 g++ on PATH and commit bd0ea8f available locally.

~~~powershell
./benchmarks/compare_storage.ps1 | Set-Content results.csv
~~~

For just the current version, run `./build-validation/minidb_storage.exe 3000 1`. Fields are rows, indexes, private MiB growth, total insert ms, file bytes and load ms. Unindexed runs also time subsequent index creation.

## Historical MDB2 memory and snapshot baseline

The earlier benchmark at bd0ea8f saved once after the batch. Its insert timings exclude persistence and cannot be used to calculate the speedup above.

| Rows | Indexes | Private MiB | Insert ms | Save ms | Load ms | File bytes |
|---:|---:|---:|---:|---:|---:|---:|
| 1,000 | 0 | 0.18 | 0.27 | 0.66 | 4.82 | 74,787 |
| 1,000 | 1 | 0.38 | 0.89 | 0.62 | 8.51 | 74,809 |
| 1,000 | 3 | 0.85 | 2.10 | 0.58 | 6.24 | 74,853 |
| 10,000 | 0 | 2.06 | 2.54 | 3.23 | 11.35 | 776,790 |
| 10,000 | 1 | 4.20 | 8.36 | 2.61 | 12.32 | 776,812 |
| 10,000 | 3 | 8.54 | 20.42 | 3.20 | 22.01 | 776,856 |
| 100,000 | 0 | 19.19 | 30.49 | 27.30 | 45.95 | 8,066,793 |
| 100,000 | 1 | 39.71 | 95.99 | 26.96 | 95.57 | 8,066,815 |
| 100,000 | 3 | 81.31 | 230.29 | 26.47 | 245.07 | 8,066,859 |
| 1,000,000 | 0 | 182.84 | 325.44 | 346.82 | 378.69 | 83,666,796 |
| 1,000,000 | 1 | 388.25 | 1,063.83 | 308.03 | 1,100.50 | 83,666,818 |
| 1,000,000 | 3 | 804.69 | 2,511.87 | 320.98 | 2,470.51 | 83,666,862 |

Each configuration ran once in a fresh process with three ascending, distinct INT columns. Private memory growth measures committed process memory above the empty table baseline, including allocator overhead. At one million rows, one index added about 205 MiB (+112%) and three added 622 MiB (+340%).

Insertion includes generating values and updating indexes. It excludes SQL parsing and per-row saves. Each run writes one complete snapshot to a temporary directory and immediately reloads it. Load includes rebuilding any indexes. OS caching and timing noise affect these measurements. Save measures the function call without forcing physical disk synchronization.

Separate CREATE INDEX timings on the restored unindexed table estimate rebuild costs. Three indexes include the first. These times are independent of the load measurements.

| Rows | One index (ms) | Three indexes (ms) |
|---:|---:|---:|
| 1,000 | 0.53 | 1.51 |
| 10,000 | 7.53 | 17.57 |
| 100,000 | 70.30 | 197.41 |
| 1,000,000 | 657.16 | 2,107.94 |
