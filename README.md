# MiniDB-Engine

MiniDB is a small SQL database engine built from scratch in C++23. It parses SQL, stores rows in memory, and uses a custom B+ tree to find matching rows. Per-table binary files preserve tables and index definitions across sessions.

[Quick start](#quick-start) · [SQL support](#sql-support) · [Architecture](#architecture) · [Tests](#tests) · [Benchmark results](docs/benchmarks.md)

## Performance highlights

How much does an index help on **one million numeric keys**? It depends on how many keys match.

| Experiment | Result |
|---|---|
| Range lookup matching 10 keys | 5.146 µs with the index vs. 1,059.600 µs for a scan (**205.9× speedup**) |
| Varying the percentage of matches | The index was faster at 2.5% and the scan was faster at 5%. |
| Indexing one of three integer columns | Private memory grew from 183 to 388 MiB. Inserting all rows took 325 ms without an index and 1,064 ms with one. |

These local Windows Release measurements cover separate experiments. Lookup timings exclude parsing, row retrieval, and disk I/O. Insertion timings exclude per-row saves. See [methodology, results, and reproduction commands](docs/benchmarks.md).

## Quick start

On Windows, use PowerShell from the repository root with CMake, MinGW Make, and a C++23 compiler supporting `std::expected` and `std::print` on your PATH. The benchmarks used MSYS2 UCRT64 GCC 16.2.0.

```powershell
cmake -S . -B build-validation -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build-validation --parallel
.\build-validation\minidb.exe
```

<details>
<summary>Build just the CLI with g++</summary>

```powershell
g++ -std=c++23 -Wall -Wextra -pedantic -Iinclude src/main.cpp src/tokenizer.cpp src/parser.cpp src/database.cpp src/bplus_tree.cpp -o minidb.exe
.\minidb.exe
```

If MinGW reports missing Unicode print symbols, use the CMake build above. It checks for this issue and selects a fallback automatically.

</details>

### Try an indexed query

Start in a directory without an existing `students` table. Enter one statement at a time. Statements can span lines and must end with a semicolon.

```sql
CREATE TABLE students (id INT, name TEXT, score FLOAT);
INSERT INTO students VALUES (1, 'Asha', 82.5);
INSERT INTO students VALUES (2, 'Ben', 67);
CREATE INDEX students_score_idx ON students (score);
INSERT INTO students (id, name) VALUES (3, 'Cara');
SELECT name, score FROM students WHERE score >= 80;
```

Only Asha matches. Ben scored below 80, and Cara’s omitted score is `NULL`. Restart MiniDB from the same directory and repeat the final query to see the restored data.

## SQL support

| Statement | Supported behavior |
|---|---|
| `CREATE TABLE` | Define `INT`, `FLOAT`, and `TEXT` columns. |
| `INSERT INTO … VALUES` | Insert one row, optionally naming columns in any order. Omitted columns default to `NULL`. A value of `23` in a `FLOAT` column becomes `23.0`. |
| `CREATE INDEX` | Build one named index per numeric column. Existing rows populate the tree and later inserts update it. |
| `SELECT` | Return all columns with `*` or list columns in the desired order. |
| `WHERE` | Compare two columns or literals in either order with `=`, `!=`, `<`, `<=`, `>`, or `>=`. Numeric comparisons can mix `INT` and `FLOAT`. |

Unquoted identifiers are normalized to lowercase. Single-quoted strings preserve case. Use `WHERE score IS NULL` or `WHERE score IS NOT NULL` to check for missing values. These checks scan the table because indexes omit nulls. A comparison skips rows where either operand resolves to `NULL`.

## Architecture

```mermaid
flowchart LR
    CLI[SQL input] --> T[Tokenizer] --> P[Parser] --> E[Executor]
    E -->|Numeric index lookup| B[B+ tree]
    B -->|Row IDs| R[In-memory rows]
    E -->|Table scan| R
    R --> O[Selected columns]
```

- [Tokenizer](src/tokenizer.cpp) and [parser](src/parser.cpp) turn SQL into a statement. The [CLI](src/main.cpp) reports tokenization, parsing, execution, and file errors separately.
- [Query execution](src/database.cpp) uses an index for comparisons between an indexed column and a numeric literal, except for `!=`. Comparisons between columns and queries without a usable index use a scan.
- [B+ tree](src/bplus_tree.cpp) leaves store sorted keys and lists of row IDs for duplicates. A row ID is its position in the table’s row vector. Splits propagate separators up the tree. Range searches descend once and follow linked leaves until the upper bound is passed.

### Storage and persistence

MiniDB creates `memory/<table>.db` in the working directory for each table. The MDB3 header stores the schema. INSERT appends a row and CREATE INDEX appends an index definition. Startup reads each file and rebuilds indexes from non-null values after loading all rows.

Older MDB2 files (`minidb.db`) are not imported automatically. An incomplete record can prevent startup. See the [per-insert persistence comparison](docs/benchmarks.md#per-insert-persistence).

## Tests

After the CMake build, run both suites from the repository root.

```powershell
ctest --test-dir build-validation --output-on-failure
```

- [Unit tests](tests/unit.cpp) compare B+ tree ranges with a reference map after 3,000 shuffled insertions and cover tokenizer and parser errors.
- [CLI integration tests](tests/integration.cmake) exercise inserts, filtering, duplicate keys, `NULL`, index restoration across restarts, append boundaries, table isolation and truncated records.

## Limitations and roadmap

The database must fit in memory. Numeric keys use `double`, so very large integers can lose precision. Each `WHERE` clause supports one comparison, and the parser rejects a literal `NULL` operand.

- [x] Reduce write costs with incremental persistence.
- [ ] Support `AND` and `OR`.
- [ ] Strengthen file validation and error handling.
