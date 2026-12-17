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
- **Persistence and serialization:** Binary format `MDB2` stores table names, column definitions, row values, and index name/column pairs. On startup, `load()` restores the rows and rebuilds each B+ tree from its indexed column. The CLI saves after successful `CREATE TABLE`, `CREATE INDEX`, and `INSERT` statements.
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

The SQL workflow, binary persistence, B+ tree insertion and splitting, range lookup, and indexed numeric comparisons are implemented. The main remaining work is to verify tree invariants and indexed query results across many insert and split patterns. The repository currently has no automated test suite.

Planned improvements include automated tests, `AND`/`OR` conditions, `IS NULL`, stronger validation and error handling, and performance benchmarking. B+ tree keys use `double`, so very large integer values may lose precision.
