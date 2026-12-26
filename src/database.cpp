#include <minidb/database.hpp>

#include <vector>
#include <string>
#include <algorithm>
#include <iostream>
#include <print>
#include <filesystem>
#include <fstream>
#include <cstdint>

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

    void Database::createTableFile(const string& tableName) const {
        filesystem::create_directories("memory");

        string filePath = "memory/" + tableName + ".db";

        ofstream out(filePath, ios::binary | ios::noreplace);

        if(!out){
            throw DatabaseFileError(
                "Could not create table file: " + filePath
            );
        }

        const char marker[] = {'M', 'D', 'B', '3'};
        out.write(marker, sizeof(marker));

        auto writeString = [&out](const string& value) {
            const uint64_t length = value.size();

            out.write(
                reinterpret_cast<const char*>(&length),
                sizeof(length)
            );
            out.write(
                value.data(),
                static_cast<streamsize>(value.size())
            );
        };

        writeString(tableName);
        const auto& table = tables_.at(tableName);

        const uint64_t columnCount = table.columns.size();
        out.write(
            reinterpret_cast<const char*>(&columnCount),
            sizeof(columnCount)
        );

        for(const auto& column : table.columns){
            writeString(column.name);
            writeString(dataTypeName(column.type));
        }
        out.close();
        if(!out){
            throw DatabaseFileError(
                "Failed to write table file: " + filePath
            );
        }
    }

    void Database::appendRow(const string& tableName, const vector<Token>& row) const {

        string filePath = "memory/" + tableName + ".db";

        ofstream out(filePath, ios::binary | ios::app);

        if(!out){
            throw DatabaseFileError(
                "Could not open table file: " + filePath
            );
        }

        const uint8_t type = 1;
        out.write(reinterpret_cast<const char*>(&type), sizeof(type));

        auto writeString = [&out](const string& value) {
            const uint64_t length = value.size();

            out.write(
                reinterpret_cast<const char*>(&length),
                sizeof(length)
            );
            out.write(
                value.data(),
                static_cast<streamsize>(value.size())
            );
        };
        
        for(const auto& rowData : row){
            writeString(valueTypeName(rowData.kind));
            writeString(rowData.text);
        }

        out.close();
        if(!out){
            throw DatabaseFileError(
                "Failed to append row: " + filePath
            );
        }
    }

    void Database::appendIndex(const string& tableName, const string& indexName, const string& columnName) const {

        string filePath = "memory/" + tableName + ".db";

        ofstream out(filePath, ios::binary | ios::app);

        if(!out){
            throw DatabaseFileError(
                "Could not open table file: " + filePath
            );
        }

        const uint8_t type = 2;
        out.write(reinterpret_cast<const char*>(&type), sizeof(type));

        auto writeString = [&out](const string& value) {
            const uint64_t length = value.size();

            out.write(
                reinterpret_cast<const char*>(&length),
                sizeof(length)
            );
            out.write(
                value.data(),
                static_cast<streamsize>(value.size())
            );
        };

        writeString(indexName);
        writeString(columnName);

        out.close();
        if(!out){
            throw DatabaseFileError(
                "Failed to append index: " + filePath
            );
        }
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

                auto index = make_unique<BPlusTree>();

                for(size_t rowId = 0; rowId < TABLE.rowcount; rowId++){
                    const auto& row = TABLE.rows[rowId];

                    if(row[columnIndex].kind == TokenKind::Null){
                        continue;
                    }

                    double key = stod(row[columnIndex].text);
                    index->insert(key, rowId);
                }

                TABLE.indexes[columnName] = move(index);
            }

            tables_[tableName] = move(TABLE);

            in.close();
        }
    }

    void Database::createTable(const CreateTableStatement& statement) {
        if (tables_.find(statement.tableName) != tables_.end()) {
            throw ExecutionError("Table already exists: " + statement.tableName);
        }

        tables_.emplace(statement.tableName
            ,Table{statement.columns, {}, 0, {}, {}});
        
        createTableFile(statement.tableName);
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

        unique_ptr<BPlusTree> index = make_unique<BPlusTree>();

        for(size_t rowId = 0; rowId < tableIt->second.rowcount; rowId++){
            const auto& row = table.rows[rowId];
            if (row[columnIndex].kind == TokenKind::Null) {
                continue;
            }
            double key = stod(row[columnIndex].text);
            index->insert(key, rowId);
        }

        table.indexColumnMap[statement.indexName] = statement.indexColumn;
        table.indexes[statement.indexColumn] = move(index);

        appendIndex(statement.tableName,statement.indexName,statement.indexColumn);
    }

    void Database::insertTable(const InsertStatement& statement){
        auto tableIt = tables_.find(statement.tableName);
        if(tableIt == tables_.end()){
            throw ExecutionError("Table '" + statement.tableName + "' does not exist.");
        }
        Table& table = tableIt->second;

        vector<Token>values = statement.values;
        vector<ColumnDefinition> targetColumns;

        if(statement.columns.empty()){
            targetColumns = table.columns;
        }
        else{
            for(const auto& name : statement.columns){
                auto columnIt = find_if(table.columns.begin(), table.columns.end(),
                    [&](const ColumnDefinition& column) {
                        return column.name == name;
                    });
                if(columnIt == table.columns.end()){
                    throw ExecutionError("Column '" + name + "' does not exist in table '" + statement.tableName + "'.");
                }
                targetColumns.push_back(*columnIt);
            }
        }
        if (values.size() != targetColumns.size()) {
            throw ExecutionError("INSERT has " + to_string(values.size()) + " values for " + to_string(targetColumns.size()) + " columns.");
        }
        
        Token nullValue{TokenKind::Null, "null", 0};
        vector <Token> row(table.columns.size(), nullValue);

        for (size_t i = 0; i < values.size(); i++){
            if(!valueMatchesType(values[i],targetColumns[i].type)){
                throw ExecutionError(
                    "Datatype mismatch for column '" + targetColumns[i].name +
                    "': expected " + dataTypeName(targetColumns[i].type) +
                    ", got " + valueTypeName(values[i].kind));
            }

            size_t idx = (find_if(table.columns.begin(), table.columns.end(),
                [&](const ColumnDefinition& column) {
                    return column.name == targetColumns[i].name;
                    })) - table.columns.begin();

            switch (targetColumns[i].type) {
                case DataType::Float:
                    if(values[i].kind != TokenKind::Null && find(values[i].text.begin(),values[i].text.end(),'.') == values[i].text.end()){
                        values[i].text += ".0";
                    }
                    break;
                case DataType::Integer:
                    if(find(values[i].text.begin(),values[i].text.end(),'.') != values[i].text.end()){
                        throw ExecutionError("Column '" + targetColumns[i].name + "' expects INT, but received a decimal value.");
                    }
                    break;
                case DataType::Text:
                    break;
            }
            row[idx] = values[i];
        }

        table.rows.push_back(row);
        table.rowcount++;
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
            table.indexes[columnName]->insert(key, table.rowcount - 1);
        }

        appendRow(statement.tableName,row);
    }

    void Database::selectTable(const SelectStatement& statement){
        auto tableIt = tables_.find(statement.tableName);
        if(tableIt == tables_.end()){
            throw ExecutionError("Table '" + statement.tableName + "' does not exist.");
        }
        const Table& table = tableIt->second;

        vector<ColumnDefinition> targetColumns;

        if(statement.columns.empty()){
            targetColumns = table.columns;
        }
        else{
            for(const auto& name : statement.columns){
                auto columnIt = find_if(table.columns.begin(), table.columns.end(),
                    [&](const ColumnDefinition& column) {
                        return column.name == name;
                    });
                if(columnIt == table.columns.end()){
                    throw ExecutionError("Column '" + name + "' does not exist in table '" + statement.tableName + "'.");
                }
                targetColumns.push_back(*columnIt);
            }
        }

        bool decision = false;
        int LcolIndex = -1;
        int RcolIndex = -1;
        const bool nullCheck = statement.condition && statement.expression.kind != Where::Kind::Comparison;
        if (statement.condition) {
            if(statement.expression.LHS.kind == TokenKind::Identifier){
                string name = statement.expression.LHS.text;
                auto columnIt = find_if(table.columns.begin(), table.columns.end(),
                    [&](const ColumnDefinition& column) {
                        return column.name == name;
                    });
                if(columnIt == table.columns.end()){
                    throw ExecutionError("Column '" + name + "' on the left side of WHERE does not exist in table '" + statement.tableName + "'.");
                }
                LcolIndex = columnIt - table.columns.begin();
            }
        }

        if (statement.condition && !nullCheck) {

            if(statement.expression.LHS.kind != TokenKind::Identifier 
                && statement.expression.LHS.kind != TokenKind::String
                && statement.expression.LHS.kind != TokenKind::Number){
                    throw ExecutionError("Invalid left operand in WHERE clause; expected a column name or literal.");
                };

            if(statement.expression.RHS.kind != TokenKind::Identifier 
                && statement.expression.RHS.kind != TokenKind::String
                && statement.expression.RHS.kind != TokenKind::Number){
                    throw ExecutionError("Invalid right operand in WHERE clause; expected a column name or literal.");
                };
            
            if(statement.expression.LHS.kind != TokenKind::Identifier 
                && statement.expression.RHS.kind != TokenKind::Identifier){

                if(statement.expression.RHS.kind != statement.expression.LHS.kind){
                    throw ExecutionError("WHERE operands have incompatible types ('" + valueTypeName(statement.expression.LHS.kind) + "' and '" + valueTypeName(statement.expression.RHS.kind) + "').");
                }

                if(statement.expression.LHS.kind == TokenKind::Number){
                    double L = stod(statement.expression.LHS.text);
                    double R = stod(statement.expression.RHS.text);

                    switch(statement.expression.Operator.kind){
                        case TokenKind::EqualTo: decision = L == R; break;
                        case TokenKind::NotEqualTo: decision = L != R; break;
                        case TokenKind::GreaterThan: decision = L > R; break;
                        case TokenKind::GreaterThanEqual: decision = L >= R; break;
                        case TokenKind::LesserThan: decision = L < R; break;
                        case TokenKind::LesserThanEqual: decision = L <= R; break;
                        default: break;
                    }
                }

                if(statement.expression.LHS.kind == TokenKind::String){
                    string L = statement.expression.LHS.text;
                    string R = statement.expression.RHS.text;

                    switch(statement.expression.Operator.kind){
                        case TokenKind::EqualTo: decision = L == R; break;
                        case TokenKind::NotEqualTo: decision = L != R; break;
                        case TokenKind::GreaterThan: decision = L > R; break;
                        case TokenKind::GreaterThanEqual: decision = L >= R; break;
                        case TokenKind::LesserThan: decision = L < R; break;
                        case TokenKind::LesserThanEqual: decision = L <= R; break;
                        default: break;
                    }
                }
            }



            if(statement.expression.RHS.kind == TokenKind::Identifier){
                string name = statement.expression.RHS.text;
                auto columnIt = find_if(table.columns.begin(), table.columns.end(),
                    [&](const ColumnDefinition& column) {
                        return column.name == name;
                    });
                if(columnIt == table.columns.end()){
                    throw ExecutionError("Column '" + name + "' on the right side of WHERE does not exist in table '" + statement.tableName + "'.");
                }
                RcolIndex = columnIt - table.columns.begin();
            }

            if (statement.expression.LHS.kind == TokenKind::Identifier 
                && statement.expression.RHS.kind == TokenKind::Identifier){
                string Lname = statement.expression.LHS.text, Rname = statement.expression.RHS.text;

                auto Lcolumn = *find_if(table.columns.begin(), table.columns.end(),
                    [&](const ColumnDefinition& column) {
                        return column.name == Lname;
                    });
                auto Rcolumn = *find_if(table.columns.begin(), table.columns.end(),
                    [&](const ColumnDefinition& column) {
                        return column.name == Rname;
                    });
                
                if((Lcolumn.type != Rcolumn.type) 
                    && (Rcolumn.type == DataType::Text 
                    || Lcolumn.type == DataType::Text)){
                    throw ExecutionError("WHERE operand type does not match the referenced column type.");
                }
            }
            else if(statement.expression.LHS.kind == TokenKind::Identifier){
                string Lname = statement.expression.LHS.text;

                auto Lcolumn = *find_if(table.columns.begin(), table.columns.end(),
                    [&](const ColumnDefinition& column) {
                        return column.name == Lname;
                    });
                if(Lcolumn.type == DataType::Text 
                    && statement.expression.RHS.kind != TokenKind::String){
                    throw ExecutionError("WHERE operand type does not match the referenced column type.");
                }
                if((Lcolumn.type == DataType::Float || Lcolumn.type == DataType::Integer) 
                    && statement.expression.RHS.kind != TokenKind::Number){
                    throw ExecutionError("WHERE operand type does not match the referenced column type.");
                }
            }
            else if(statement.expression.RHS.kind == TokenKind::Identifier){
                string Rname = statement.expression.RHS.text;

                auto Rcolumn = *find_if(table.columns.begin(), table.columns.end(),
                    [&](const ColumnDefinition& column) {
                        return column.name == Rname;
                    });
                if(Rcolumn.type == DataType::Text 
                    && statement.expression.LHS.kind != TokenKind::String){
                    throw ExecutionError("WHERE operand type does not match the referenced column type.");
                }
                if((Rcolumn.type == DataType::Float || Rcolumn.type == DataType::Integer) 
                    && statement.expression.LHS.kind != TokenKind::Number){
                    throw ExecutionError("WHERE operand type does not match the referenced column type.");
                }
            }
        }

        for (const auto& column : targetColumns){
            print("| {} | ", column.name);
        }
        println();

        vector <size_t> colIndex;
        for (size_t i = 0; i < targetColumns.size(); i++){
            size_t idx = (find_if(table.columns.begin(), table.columns.end(),
                [&](const ColumnDefinition& column) {
                    return column.name == targetColumns[i].name;
                    })) - table.columns.begin();
            colIndex.push_back(idx);
        }

        if (statement.condition && !nullCheck) {

            BPlusTree::range lowerBound, upperBound;

            if(statement.expression.Operator.kind == TokenKind::EqualTo) {

                const Token* columnOperand = nullptr;
                const Token* numberOperand = nullptr;

                if (statement.expression.LHS.kind == TokenKind::Identifier &&
                    statement.expression.RHS.kind == TokenKind::Number) {
                    columnOperand = &statement.expression.LHS;
                    numberOperand = &statement.expression.RHS;
                }

                else if (statement.expression.RHS.kind == TokenKind::Identifier &&
                        statement.expression.LHS.kind == TokenKind::Number) {
                    columnOperand = &statement.expression.RHS;
                    numberOperand = &statement.expression.LHS;
                }

                if (columnOperand != nullptr) {

                    auto indexIt = table.indexes.find(columnOperand->text);

                    if (indexIt != table.indexes.end()) {
                        double key = stod(numberOperand->text);
                        lowerBound = {key, true};
                        upperBound = {key, true};
                        vector<BPlusTree::RowId> rowIds = indexIt->second->findRange(lowerBound, upperBound);

                        for (BPlusTree::RowId rowId : rowIds) {
                            if (rowId >= table.rows.size()) {
                                throw ExecutionError("Index contains an invalid row ID");
                            }

                            const auto& row = table.rows[rowId];
                            for (size_t idx : colIndex) {
                                print("| {} | ", row[idx].text);
                            }
                            println();
                        }

                        return;
                    }
                }
            }

            if(statement.expression.Operator.kind == TokenKind::GreaterThan 
                || statement.expression.Operator.kind == TokenKind::GreaterThanEqual) {

                const Token* columnOperand = nullptr;
                const Token* numberOperand = nullptr;

                if (statement.expression.LHS.kind == TokenKind::Identifier &&
                    statement.expression.RHS.kind == TokenKind::Number) {
                    columnOperand = &statement.expression.LHS;
                    numberOperand = &statement.expression.RHS;
                }

                else if (statement.expression.RHS.kind == TokenKind::Identifier &&
                        statement.expression.LHS.kind == TokenKind::Number) {
                    columnOperand = &statement.expression.RHS;
                    numberOperand = &statement.expression.LHS;
                }

                if (columnOperand != nullptr) {

                    if(statement.expression.LHS.kind == TokenKind::Identifier){
                        double key = stod(numberOperand->text);
                        if(statement.expression.Operator.kind == TokenKind::GreaterThan){
                            lowerBound = {key, false};
                        } else {
                            lowerBound = {key, true};
                        }
                        upperBound = {std::numeric_limits<double>::max(), true};
                    } else {
                        double key = stod(numberOperand->text);
                        lowerBound = {std::numeric_limits<double>::lowest(), true};
                        if(statement.expression.Operator.kind == TokenKind::GreaterThan){
                            upperBound = {key, false};
                        } else {
                            upperBound = {key, true};
                        }
                    }

                    auto indexIt = table.indexes.find(columnOperand->text);

                    if (indexIt != table.indexes.end()) {
                        vector<BPlusTree::RowId> rowIds = indexIt->second->findRange(lowerBound, upperBound);

                        for (BPlusTree::RowId rowId : rowIds) {
                            if (rowId >= table.rows.size()) {
                                throw ExecutionError("Index contains an invalid row ID");
                            }

                            const auto& row = table.rows[rowId];
                            for (size_t idx : colIndex) {
                                print("| {} | ", row[idx].text);
                            }
                            println();
                        }

                        return;
                    }
                }
            }

            if(statement.expression.Operator.kind == TokenKind::LesserThan 
                || statement.expression.Operator.kind == TokenKind::LesserThanEqual) {

                const Token* columnOperand = nullptr;
                const Token* numberOperand = nullptr;

                if (statement.expression.LHS.kind == TokenKind::Identifier &&
                    statement.expression.RHS.kind == TokenKind::Number) {
                    columnOperand = &statement.expression.LHS;
                    numberOperand = &statement.expression.RHS;
                }

                else if (statement.expression.RHS.kind == TokenKind::Identifier &&
                        statement.expression.LHS.kind == TokenKind::Number) {
                    columnOperand = &statement.expression.RHS;
                    numberOperand = &statement.expression.LHS;
                }

                if (columnOperand != nullptr) {

                    if(statement.expression.LHS.kind == TokenKind::Identifier){
                        double key = stod(numberOperand->text);
                        if(statement.expression.Operator.kind == TokenKind::LesserThan){
                            upperBound = {key, false};
                        } else {
                            upperBound = {key, true};
                        }
                        lowerBound = {std::numeric_limits<double>::lowest(), true};
                    } else {
                        double key = stod(numberOperand->text);
                        upperBound = {std::numeric_limits<double>::max(), true};
                        if(statement.expression.Operator.kind == TokenKind::LesserThan){
                            lowerBound = {key, false};
                        } else {
                            lowerBound = {key, true};
                        }
                    }

                    auto indexIt = table.indexes.find(columnOperand->text);

                    if (indexIt != table.indexes.end()) {
                        vector<BPlusTree::RowId> rowIds = indexIt->second->findRange(lowerBound, upperBound);

                        for (BPlusTree::RowId rowId : rowIds) {
                            if (rowId >= table.rows.size()) {
                                throw ExecutionError("Index contains an invalid row ID");
                            }

                            const auto& row = table.rows[rowId];
                            for (size_t idx : colIndex) {
                                print("| {} | ", row[idx].text);
                            }
                            println();
                        }

                        return;
                    }
                }
            }
        }

        for (const auto& row : table.rows) {
            bool matches = true;

            if (nullCheck) {
                const auto& operand = LcolIndex >= 0 ? row[LcolIndex] : statement.expression.LHS;
                matches = (operand.kind == TokenKind::Null) == (statement.expression.kind == Where::Kind::IsNull);
            } else if (statement.condition) {
                const auto& LHS = statement.expression.LHS;
                const auto& RHS = statement.expression.RHS;
                auto op = statement.expression.Operator.kind;

                if (LHS.kind != TokenKind::Identifier && RHS.kind != TokenKind::Identifier) {
                    matches = decision;
                }
                else if (LHS.kind == TokenKind::Identifier &&
                        RHS.kind == TokenKind::Identifier) {
                    if(row[LcolIndex].kind == TokenKind::Null || row[RcolIndex].kind == TokenKind::Null){
                        continue;
                    }
                    if (table.columns[LcolIndex].type == DataType::Text) {
                        matches = check(row[LcolIndex].text, row[RcolIndex].text, op);
                    } else {
                        double L = stod(row[LcolIndex].text);
                        double R = stod(row[RcolIndex].text);
                        matches = check(L, R, op);
                    }
                }
                else if (LHS.kind == TokenKind::Identifier) {
                    if(row[LcolIndex].kind == TokenKind::Null){
                        continue;
                    }
                    if (RHS.kind == TokenKind::String) {
                        matches = check(row[LcolIndex].text, RHS.text, op);
                    } else {
                        double L = stod(row[LcolIndex].text);
                        double R = stod(RHS.text);
                        matches = check(L, R, op);
                    }
                }
                else {
                    if(row[RcolIndex].kind == TokenKind::Null){
                        continue;
                    }
                    if (LHS.kind == TokenKind::String) {
                        matches = check(LHS.text, row[RcolIndex].text, op);
                    } else {
                        double L = stod(LHS.text);
                        double R = stod(row[RcolIndex].text);
                        matches = check(L, R, op);
                    }
                }
            }

            if (!matches) {
                continue;
            }

            for (size_t idx : colIndex) {
                print("| {} | ", row[idx].text);
            }
            println();
        }
    }
}
