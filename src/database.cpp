#include <minidb/database.hpp>

#include <vector>
#include <string>
#include <algorithm>
#include <iostream>
#include <print>
#include <filesystem>
#include <fstream>
#include <cstdint>
#include <optional>
#include <limits>
#include <numeric>

using namespace std;

namespace minidb {

    bool valueMatchesType(const Token& value, DataType type) {
        if (value.kind == TokenKind::Null) {
            return true;
        }
        switch (type) {
            case DataType::Integer:
                return value.kind == TokenKind::Number;
            case DataType::Float:
                return value.kind == TokenKind::Number;
            case DataType::Text:
                return value.kind == TokenKind::String;
        }
        return false;
    }

    string dataTypeName(DataType type) {
        switch (type) {
            case DataType::Integer: return "INT";
            case DataType::Float:   return "FLOAT";
            case DataType::Text:    return "TEXT";
        }
        return "";
    }

    DataType dataTypeFromName(const std::string& type) {
        if (type == "INT") {
            return DataType::Integer;
        }
        if (type == "FLOAT") {
            return DataType::Float;
        }
        if (type == "TEXT") {
            return DataType::Text;
        }

        throw DatabaseFileError("Database file contains unknown data type '" + type + "'.");
    }


    string valueTypeName(TokenKind kind) {
        switch (kind) {
            case TokenKind::Number: return "number";
            case TokenKind::String: return "text";
            case TokenKind::Null: return "null";
            default:                return "non-literal";
        }   
    }

    TokenKind valueTypeFromName(string kind){
        if (kind == "number") {
            return TokenKind::Number;
        }
        if (kind == "text") {
            return TokenKind::String;
        }
        if (kind == "null") {
            return TokenKind::Null;
        }
        throw DatabaseFileError("Database file contains unknown value type '" + kind + "'.");
    }

    template <typename T>
    bool check(const T& left, const T& right, TokenKind op) {
        switch (op) {
            case TokenKind::EqualTo:          return left == right;
            case TokenKind::NotEqualTo:       return left != right;
            case TokenKind::GreaterThan:      return left > right;
            case TokenKind::GreaterThanEqual: return left >= right;
            case TokenKind::LesserThan:       return left < right;
            case TokenKind::LesserThanEqual:  return left <= right;
            default: break;
        }
        return false;
    }

    namespace {
        unique_ptr<BPlusTree> buildIndex(const Table& table, size_t column) {
            auto tree = make_unique<BPlusTree>();
            for (size_t id = 0; id < table.rows.size(); ++id) {
                const auto& cell = table.rows[id][column];
                if (cell.kind != TokenKind::Null) tree->insert(stod(cell.text), id);
            }
            return tree;
        }

        size_t resolveColumn(const Table& table, const string& tableName, const string& name,
                             const string& context = "") {
            auto it = ranges::find(table.columns, name, &ColumnDefinition::name);
            if (it == table.columns.end()) {
                throw ExecutionError("Column '" + name + "'" + context + " does not exist in table '" + tableName + "'.");
            }
            return it - table.columns.begin();
        }

        vector<size_t> resolveColumns(const Table& table, const string& tableName, const vector<string>& names) {
            vector<size_t> columns;
            if (names.empty()) {
                columns.resize(table.columns.size());
                iota(columns.begin(), columns.end(), size_t{0});
            } else {
                for (const auto& name : names) columns.push_back(resolveColumn(table, tableName, name));
            }
            return columns;
        }

        optional<size_t> resolveOperand(const Table& table, const string& tableName,
                                        const Token& operand, const string& side) {
            if (operand.kind == TokenKind::Identifier) {
                return resolveColumn(table, tableName, operand.text, " on the " + side + " side of WHERE");
            }
            if (operand.kind == TokenKind::String || operand.kind == TokenKind::Number) return nullopt;
            throw ExecutionError("Invalid " + side + " operand in WHERE clause; expected a column name or literal.");
        }

        bool compareValues(const Token& lhs, const Token& rhs, TokenKind op) {
            if (lhs.kind == TokenKind::Null || rhs.kind == TokenKind::Null) return false;
            if (lhs.kind == TokenKind::String) return check(lhs.text, rhs.text, op);
            return check(stod(lhs.text), stod(rhs.text), op);
        }

        pair<BPlusTree::range, BPlusTree::range> indexBounds(TokenKind op, double key, bool columnOnLeft) {
            if (op == TokenKind::EqualTo) return {{key, true}, {key, true}};
            const bool greater = op == TokenKind::GreaterThan || op == TokenKind::GreaterThanEqual;
            const bool inclusive = op == TokenKind::GreaterThanEqual || op == TokenKind::LesserThanEqual;
            // A literal on the left reverses the direction of the range.
            if (greater == columnOnLeft) return {{key, inclusive}, {numeric_limits<double>::max(), true}};
            return {{numeric_limits<double>::lowest(), true}, {key, inclusive}};
        }

        void writeString(ostream& out, const string& value) {
            const uint64_t length = value.size();
            out.write(reinterpret_cast<const char*>(&length), sizeof(length));
            out.write(value.data(), static_cast<streamsize>(length));
        }

        void writeTableFile(const string& name, bool create, auto write) {
            const string path = "memory/" + name + ".db";
            error_code error;
            if (create) {
                filesystem::create_directories("memory", error);
                if (error) throw DatabaseFileError("Cannot create memory directory: " + error.message());
            }

            const auto mode = create ? ios::out | ios::noreplace : ios::in | ios::out | ios::ate;
            fstream out(path, ios::binary | mode);
            if (!out) throw DatabaseFileError((create ? "Cannot create table file: " : "Cannot open table file: ") + path);
            const streamoff originalSize = create ? 0 : static_cast<streamoff>(out.tellp());
            if (!create && originalSize < 4) throw DatabaseFileError("Invalid table file: " + path);

            try {
                write(out);
                out.close();
                if (!out) throw DatabaseFileError("Failed to write table file: " + path);
            } catch (...) {
                if (out.is_open()) out.close();
                if (create) filesystem::remove(path, error);
                else filesystem::resize_file(path, originalSize, error);
                if (error) throw DatabaseFileError("Failed to roll back " + path + ": " + error.message());
                throw;
            }
        }
    }

    void Database::createTableFile(const CreateTableStatement& statement) const {
        writeTableFile(statement.tableName, true, [&](ostream& out) {
            out.write("MDB3", 4);
            writeString(out, statement.tableName);
            const uint64_t columnCount = statement.columns.size();
            out.write(reinterpret_cast<const char*>(&columnCount), sizeof(columnCount));
            for (const auto& column : statement.columns) {
                writeString(out, column.name);
                writeString(out, dataTypeName(column.type));
            }
        });
    }

    void Database::appendRow(const string& tableName, const vector<Token>& row) const {
        writeTableFile(tableName, false, [&](ostream& out) {
            out.put(1);
            for (const auto& cell : row) {
                writeString(out, valueTypeName(cell.kind));
                writeString(out, cell.text);
            }
        });
    }

    void Database::appendIndex(const string& tableName, const string& indexName, const string& columnName) const {
        writeTableFile(tableName, false, [&](ostream& out) {
            out.put(2);
            writeString(out, indexName);
            writeString(out, columnName);
        });
    }

    void Database::load() {
        if(!filesystem::exists("memory")){
            return;
        }

        for(const auto& entry : filesystem::directory_iterator("memory")){
            if(!entry.is_regular_file() || entry.path().extension() != ".db"){
                continue;
            }

            string filePath = entry.path().string();
            ifstream in(filePath, ios::binary);

            if(!in){
                throw DatabaseFileError(
                    "Could not open table file: " + filePath
                );
            }

            auto readCount = [&in]() {
                uint64_t count;

                in.read(
                    reinterpret_cast<char*>(&count),
                    sizeof(count)
                );

                if(!in){
                    throw DatabaseFileError("Failed to read count");
                }

                return count;
            };

            auto readString = [&in, &readCount]() {
                uint64_t length = readCount();

                string value(length, '\0');

                in.read(
                    value.data(),
                    static_cast<streamsize>(length)
                );

                if(!in){
                    throw DatabaseFileError("Failed to read string");
                }

                return value;
            };

            char marker[4];
            in.read(marker, sizeof(marker));

            if(!in || string(marker, 4) != "MDB3"){
                throw DatabaseFileError(
                    "Invalid table file format: " + filePath
                );
            }

            Table TABLE;

            string tableName = readString();
            uint64_t columnCount = readCount();

            TABLE.columns.reserve(columnCount);
            for(uint64_t col = 0; col < columnCount; col++){
                auto& column = TABLE.columns.emplace_back();
                column.name = readString();
                column.type = dataTypeFromName(readString());
            }

            while(true){
                uint8_t type;

                in.read(
                    reinterpret_cast<char*>(&type),
                    sizeof(type)
                );

                if(in.eof() && !in.bad()){
                    break;
                }

                if(!in){
                    throw DatabaseFileError(
                        "Failed to read record type: " + filePath
                    );
                }

                if(type == 1){
                    vector<Token>ROW;
                    for(uint64_t index = 0; index < columnCount; index++){

                        const TokenKind valueKind = valueTypeFromName(readString());
                        const string valuetext = readString();

                        Token value;
                        value.kind = valueKind;
                        value.text = valuetext;
                        value.offset = 0;

                        ROW.push_back(value);
                    }

                    TABLE.rows.push_back(move(ROW));
                    TABLE.rowcount++;
                }
                else if(type == 2){
                    const string indexName = readString();
                    const string columnName = readString();
                    TABLE.indexColumnMap[indexName] = columnName;                    
                }
                else{
                    throw DatabaseFileError(
                        "Invalid record type: " + filePath
                    );
                }
            }

            for(const auto& [indexName, columnName] : TABLE.indexColumnMap){
                auto columnIt = find_if(TABLE.columns.begin(), TABLE.columns.end(),
                    [&](const ColumnDefinition& column) {
                        return column.name == columnName;
                    });

                if(columnIt == TABLE.columns.end()){
                    throw DatabaseFileError(
                        "Invalid indexed column: " + columnName
                    );
                }

                size_t columnIndex = columnIt - TABLE.columns.begin();

                TABLE.indexes[columnName] = buildIndex(TABLE, columnIndex);
            }

            tables_[tableName] = move(TABLE);

            in.close();
        }
    }

    void Database::createTable(const CreateTableStatement& statement) {
        if (tables_.find(statement.tableName) != tables_.end()) {
            throw ExecutionError("Table already exists: " + statement.tableName);
        }

        Table table{statement.columns, {}, 0, {}, {}};
        createTableFile(statement);
        tables_.emplace(statement.tableName, move(table));
    }

    void Database::createIndex(const CreateIndexStatement& statement){
        auto tableIt = tables_.find(statement.tableName);
        if(tableIt == tables_.end()){
            throw ExecutionError("Table '" + statement.tableName + "' does not exist.");
        }
        Table& table = tableIt->second;
        
        auto columnIt = find_if(table.columns.begin(), table.columns.end(),
            [&](const ColumnDefinition& column) {
                return column.name == statement.indexColumn;
            });
        if(columnIt == table.columns.end()){
            throw ExecutionError("Column '" + statement.indexColumn + "' does not exist in table '" + statement.tableName + "'.");
        }

        if(table.indexColumnMap.find(statement.indexName) != table.indexColumnMap.end()){
            throw ExecutionError("Index '" + statement.indexName + "' already exists.");
        }

        if(table.indexes.find(statement.indexColumn) != table.indexes.end()){
            throw ExecutionError("An index already exists on column '" + statement.indexColumn + "'.");
        }

        size_t columnIndex = columnIt - table.columns.begin();
        if(table.columns[columnIndex].type != DataType::Integer && table.columns[columnIndex].type != DataType::Float){
            throw ExecutionError("Cannot create an index on non-numeric column '" + statement.indexColumn + "'.");
        }

        auto index = buildIndex(table, columnIndex);
        appendIndex(statement.tableName,statement.indexName,statement.indexColumn);
        table.indexColumnMap[statement.indexName] = statement.indexColumn;
        table.indexes[statement.indexColumn] = move(index);
    }

    void Database::insertTable(const InsertStatement& statement){
        auto tableIt = tables_.find(statement.tableName);
        if(tableIt == tables_.end()){
            throw ExecutionError("Table '" + statement.tableName + "' does not exist.");
        }
        Table& table = tableIt->second;

        vector<Token>values = statement.values;
        const auto targetColumns = resolveColumns(table, statement.tableName, statement.columns);
        if (values.size() != targetColumns.size()) {
            throw ExecutionError("INSERT has " + to_string(values.size()) + " values for " + to_string(targetColumns.size()) + " columns.");
        }
        
        Token nullValue{TokenKind::Null, "null", 0};
        vector <Token> row(table.columns.size(), nullValue);

        for (size_t i = 0; i < values.size(); i++){
            const auto idx = targetColumns[i];
            const auto& column = table.columns[idx];
            if(!valueMatchesType(values[i], column.type)){
                throw ExecutionError(
                    "Datatype mismatch for column '" + column.name +
                    "': expected " + dataTypeName(column.type) +
                    ", got " + valueTypeName(values[i].kind));
            }

            switch (column.type) {
                case DataType::Float:
                    if(values[i].kind != TokenKind::Null && find(values[i].text.begin(),values[i].text.end(),'.') == values[i].text.end()){
                        values[i].text += ".0";
                    }
                    break;
                case DataType::Integer:
                    if(find(values[i].text.begin(),values[i].text.end(),'.') != values[i].text.end()){
                        throw ExecutionError("Column '" + column.name + "' expects INT, but received a decimal value.");
                    }
                    break;
                case DataType::Text:
                    break;
            }
            row[idx] = values[i];
        }

        vector<pair<BPlusTree*, double>> pendingKeys;
        for(const auto& indexEntry : table.indexColumnMap){
            const string& columnName = indexEntry.second;

            auto columnIt = find_if(table.columns.begin(), table.columns.end(),
                [&](const ColumnDefinition& column) {
                    return column.name == columnName;
                });
            size_t columnIndex = columnIt - table.columns.begin();

            if (row[columnIndex].kind == TokenKind::Null) {
                continue;
            }

            double key = stod(row[columnIndex].text);
            pendingKeys.emplace_back(table.indexes.at(columnName).get(), key);
        }

        appendRow(statement.tableName, row);
        const auto rowId = table.rows.size();
        table.rows.push_back(move(row));
        table.rowcount = table.rows.size();
        for (const auto& [tree, key] : pendingKeys) {
            tree->insert(key, rowId);
        }
    }

    void Database::selectTable(const SelectStatement& statement){
        auto tableIt = tables_.find(statement.tableName);
        if(tableIt == tables_.end()){
            throw ExecutionError("Table '" + statement.tableName + "' does not exist.");
        }
        const Table& table = tableIt->second;

        const auto columns = resolveColumns(table, statement.tableName, statement.columns);
        const auto& expr = statement.expression;
        const bool comparison = statement.condition && expr.kind == Where::Kind::Comparison;
        optional<size_t> left, right;
        bool constantMatch = true;
        if (statement.condition) {
            left = resolveOperand(table, statement.tableName, expr.LHS, "left");
        }
        if (comparison) {
            right = resolveOperand(table, statement.tableName, expr.RHS, "right");
            if (!left && !right) {
                if (expr.LHS.kind != expr.RHS.kind) {
                    throw ExecutionError("WHERE operands have incompatible types ('" +
                        valueTypeName(expr.LHS.kind) + "' and '" + valueTypeName(expr.RHS.kind) + "').");
                }
                constantMatch = compareValues(expr.LHS, expr.RHS, expr.Operator.kind);
            } else {
                const auto isText = [&](optional<size_t> col, const Token& token) {
                    return col ? table.columns[*col].type == DataType::Text : token.kind == TokenKind::String;
                };
                if (isText(left, expr.LHS) != isText(right, expr.RHS)) {
                    throw ExecutionError("WHERE operand type does not match the referenced column type.");
                }
            }
        }

        for (auto idx : columns) print("| {} | ", table.columns[idx].name);
        println();
        if (!constantMatch) return;
        const auto printRow = [&](const vector<Token>& row) {
            for (auto idx : columns) print("| {} | ", row[idx].text);
            println();
        };

        if (comparison && left.has_value() != right.has_value()) {
            const auto& column = left ? expr.LHS : expr.RHS;
            const auto& literal = left ? expr.RHS : expr.LHS;
            auto index = table.indexes.find(column.text);
            if (index != table.indexes.end() && literal.kind == TokenKind::Number &&
                expr.Operator.kind != TokenKind::NotEqualTo) {
                const auto [low, high] = indexBounds(expr.Operator.kind, stod(literal.text), left.has_value());
                for (auto id : index->second->findRange(low, high)) {
                    if (id >= table.rows.size()) throw ExecutionError("Index contains an invalid row ID");
                    printRow(table.rows[id]);
                }
                return;
            }
        }

        for (const auto& row : table.rows) {
            if (statement.condition && !comparison) {
                const auto& operand = left ? row[*left] : expr.LHS;
                if ((operand.kind == TokenKind::Null) != (expr.kind == Where::Kind::IsNull)) continue;
            } else if (comparison && (left || right)) {
                const auto& lhs = left ? row[*left] : expr.LHS;
                const auto& rhs = right ? row[*right] : expr.RHS;
                if (!compareValues(lhs, rhs, expr.Operator.kind)) continue;
            }
            printRow(row);
        }
    }
}
