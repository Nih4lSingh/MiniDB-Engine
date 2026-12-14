# MiniDB-Engine

MiniDB-Engine is a C++23 learning project for building a small SQL database engine from scratch. It supports basic schema creation, row insertion, selection with a single comparison-based `WHERE` condition, and binary persistence for table schemas and rows.

## Implemented features

- **Tokenizer:** Recognizes identifiers, numeric literals, single-quoted strings, SQL punctuation, comparison operators, and the `NULL` value. Unquoted identifiers are normalized to lowercase; quoted string contents are preserved.
- **Parser:** Parses one SQL statement at a time:
  - `CREATE TABLE`
  - `CREATE INDEX` for one column
  - `INSERT INTO ... VALUES`
  - `SELECT *` or selected columns
  - An optional single-condition `WHERE operand operator operand`
- **Comparison operators:** `=`, `!=`, `<`, `<=`, `>`, and `>=` are supported by the `WHERE` evaluator.
- **In-memory tables:** Supports `INT`, `FLOAT`, and `TEXT` columns. It checks table and column existence, duplicate column names, value counts, and compatible values during insertion.
- **INSERT behavior:** Supports optional column lists. Omitted columns are initialized to `NULL`. Integer-looking values inserted into `FLOAT` columns are stored/displayed with a decimal part, such as `23.0`.
- **SELECT behavior:** Reads all rows or selected columns, preserves requested column order, and filters rows using the single `WHERE` comparison. Numeric columns can be compared with other numeric columns, including `INT`/`FLOAT` pairs. Rows with `NULL` in a column used by the comparison are skipped. `NULL` is not accepted as a `WHERE` operand; `IS NULL`, `AND`, and `OR` are not implemented.
- **Persistence and serialization:** `save()` serializes table names, column definitions, and row values to a binary file. `load()` restores them at startup. The CLI saves after successful `CREATE TABLE`, `CREATE INDEX`, and `INSERT` statements. The table and row save/reload flow has been manually verified.
- **CLI:** Accepts multiline SQL input and processes statements sequentially in one session. Each statement must end with a semicolon. Multiple statements in a single SQL statement are not supported.
- **Errors:** Tokenization, parsing, and execution errors are reported separately. The parser uses `std::expected` for parse results.

## B+ tree indexing progress

- A B+ tree implementation exists with insertion, leaf/internal node splitting, parent separator propagation, duplicate-key row ID lists, and equality lookup (`findEqual`).
- `CREATE INDEX` builds an index for a numeric (`INT` or `FLOAT`) column from existing rows. New inserts are intended to update the table's indexes.
- `SELECT ... WHERE indexed_column = numeric_literal` has an equality-index lookup path. Other operators currently use the regular row scan.
- A bounded range lookup method (`findRange`) has been started in the B+ tree, but it is not yet connected to `SELECT` and still needs validation.
- Index definitions and B+ tree contents are not serialized. They must be recreated after loading the database.
- Index insertion and row ID maintenance still need verification before indexing should be considered complete.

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
SELECT name, score FROM students WHERE score > 80;
```

The final query returns Asha's row.

## Current status and next steps

The SQL workflow, single-condition filtering, and persistence for table schemas and row data are implemented and have been manually exercised. B+ tree indexing is in progress: equality lookup is connected for indexed numeric columns, while range lookup integration, index persistence/rebuilding, and further insertion/split verification remain.

Further planned work includes automated tests, `AND`/`OR` conditions, `IS NULL`, stronger error handling, and performance benchmarking.
