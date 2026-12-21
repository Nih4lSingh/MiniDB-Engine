# MiniDB-Engine

MiniDB-Engine is a C++23 learning project for building a small SQL database engine from scratch. It supports basic table and index creation, row insertion, selection with a single comparison-based `WHERE` condition, and binary persistence.

## Implemented features

- **Tokenizer:** Recognizes identifiers, numeric literals, single-quoted strings, SQL punctuation, comparison operators, and `NULL`. Unquoted identifiers are normalized to lowercase; quoted string contents are preserved.
- **Parser:** Parses one statement at a time:
  - `CREATE TABLE`
  - `CREATE INDEX index_name ON table_name (column_name)`
  - `INSERT INTO ... VALUES`
  - `SELECT *` or selected columns
  - An optional single-condition `WHERE operand operator operand`
- **Data types and NULL:** Supports `INT`, `FLOAT`, and `TEXT`. Omitted INSERT columns are initialized to `NULL`; `NULL` is accepted as an INSERT value. `NULL` comparisons in `WHERE` are not implemented, and rows with `NULL` in a referenced column are skipped.
- **INSERT behavior:** Supports optional column lists and checks column names, value counts, and compatible data types. Integer-looking values inserted into `FLOAT` columns are normalized to values such as `23.0`.
- **SELECT behavior:** Reads all rows or selected columns, preserves requested column order, and filters with a single comparison. Numeric columns can be compared with other numeric columns, including `INT`/`FLOAT` pairs.
- **Comparison operators:** `=`, `!=`, `<`, `<=`, `>`, and `>=` are supported. `AND`, `OR`, and `IS NULL` are not implemented.
- **B+ tree indexes:** Supports numeric (`INT` and `FLOAT`) columns. The tree supports insertion, duplicate keys with multiple row IDs, leaf and internal node splits, parent separator propagation, and bounded range lookup. Indexed `SELECT` queries use the B+ tree for `=`, `<`, `<=`, `>`, and `>=`. `!=` uses a full table scan.
- **Persistence and serialization:** Binary format `MDB2` stores table names, column definitions, row values, and index name/column pairs. On startup, `load()` restores the rows and rebuilds each B+ tree from its indexed column. Each call to `save()` rewrites the entire database file, including all table schemas, rows, and index definitions. The CLI calls `save()` after successful `CREATE TABLE`, `CREATE INDEX`, and `INSERT` statements.
- **CLI and errors:** Accepts multiline SQL statements terminated by semicolons and processes statements sequentially in one session. Tokenization, parsing, and execution errors are reported.

## Build and run

The Windows build below uses CMake with the MinGW Makefiles generator. CMake, MinGW GCC with C++23 library support, and Make must be installed. Run these commands from the project root:

```powershell
& "C:\Program Files\CMake\bin\cmake.exe" -G "MinGW Makefiles" -S . -B build-mingw
& "C:\Program Files\CMake\bin\cmake.exe" --build build-mingw
.\build-mingw\minidb.exe
```

If CMake is on your `PATH`, use `cmake` instead of the full executable path.

Alternatively, compile the source files directly:

```powershell
g++ -std=c++23 -Wall -Wextra -pedantic -Iinclude src/main.cpp src/tokenizer.cpp src/parser.cpp src/database.cpp src/bplus_tree.cpp -o minidb.exe
.\minidb.exe
```

## Example

```sql
CREATE TABLE students (id INT, name TEXT, score FLOAT);
INSERT INTO students VALUES (1, 'Asha', 82.5);
INSERT INTO students VALUES (2, 'Ben', 67);
CREATE INDEX students_score_idx ON students (score);
SELECT name, score FROM students WHERE score >= 80;
```

The final query can use the index on `score` to find matching rows.

## Current status and next steps

The SQL workflow, binary persistence, B+ tree insertion and splitting, range lookup, and indexed numeric comparisons are implemented. The main remaining work is to verify tree invariants and indexed query results across many insert and split patterns. Automated unit and CLI integration tests are available through CTest.

Planned improvements include automated tests, `AND`/`OR` conditions, `IS NULL`, stronger validation and error handling, and performance benchmarking. B+ tree keys use `double`, so very large integer values may lose precision.

## Tests and benchmarks

Configure a Release build, then run CTest and the benchmark from the project root:

```powershell
cmake -S . -B build-validation -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build-validation --parallel
ctest --test-dir build-validation --output-on-failure
.\build-validation\minidb_benchmark.exe
```

The unit suite checks B+ tree ranges against a reference map after shuffled inserts with duplicate keys and exercises tokenization and parsing. The CLI integration suite creates an index, inserts rows, restarts the program, and queries the restored data.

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

On MinGW, CMake checks whether Unicode std::print links successfully. If it does not, the GNU compiler uses an ASCII execution character set as a fallback for source literals.


### Selectivity benchmark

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

### Memory, insertion and persistence baseline

Windows Release build. Run from the project root after configuring build-validation.

```powershell
cmake --build build-validation --target minidb_storage
foreach ($n in 1000,10000,100000,1000000) {
    foreach ($i in 0,1,3) {
        .\build-validation\minidb_storage.exe $n $i
        if ($LASTEXITCODE -ne 0) {exit $LASTEXITCODE}
    }
}
```

Each line reports rows, index count, private memory growth (MiB), total insertion time (ms), save time (ms), load time (ms), and snapshot bytes. Runs with zero indexes also report separate index construction timings before these fields.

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
