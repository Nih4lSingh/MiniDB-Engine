#include <minidb/tokenizer.hpp>
#include <minidb/parser.hpp>
#include <minidb/database.hpp>

#include <iostream>
#include <print>
#include <cstdio>
#include <string>
#include <utility>

using namespace std;

bool isQueryComplete(const string& query) {
    bool insideString = false;

    for (size_t i = 0; i < query.size(); i++) {
        if (query[i] == '\'') {
            if (insideString && i + 1 < query.size() && query[i + 1] == '\'') {
                i++;
            }
            else {
                insideString = !insideString;
            }
        }
        else if (query[i] == ';' && !insideString) {
            return true;
        }
    }

    return false;
}

int main() {
    string query;
    string sql;
    minidb::Database database;

    string FILE_PATH = "minidb.db";
    try {
        database.load(FILE_PATH);
    } catch (const minidb::DatabaseFileError& e) {
        println(cerr, "Database file error: {}", e.what());
        return 1;
    }

    while (true) {
        print(">> ");
        fflush(stdout);

        if (!getline(cin, sql)) {
            if (!query.empty()) {
                println(cerr, "  Incomplete SQL statement");
            }
            break;
        }
        query += sql + " ";

        if (isQueryComplete(query)) {
            string querycopy = move(query);
            query.clear();
            try {
            auto tokens = minidb::tokenize(querycopy);
            auto parsed = minidb::parseStatement(tokens);
            if (!parsed) {
                println(cerr, "  Parse error: {}", parsed.error().what());
                continue;
            }
            const auto& statement = *parsed;

            switch (statement.kind) {
                case minidb::Statement::Kind::CreateTable:
                    database.createTable(statement.createTable);
                    database.save(FILE_PATH);
                    println("  Table created successfully");
                    break;

                case minidb::Statement::Kind::CreateIndex:
                    database.createIndex(statement.createIndex);
                    database.save(FILE_PATH);
                    println("  Index created successfully");
                    break;

                case minidb::Statement::Kind::Insert:
                    database.insertTable(statement.insert);
                    database.save(FILE_PATH);
                    println("  Added a new row successfully");
                    break;

                case minidb::Statement::Kind::Select:
                    database.selectTable(statement.select);
                    break;
            }

            } catch (const minidb::TokenizeError& e) {
                println(cerr, "  Tokenization error: {}", e.what());
            } catch (const minidb::DatabaseFileError& e) {
                println(cerr, "  Database file error: {}", e.what());
            } catch (const minidb::ExecutionError & e){
                println(cerr, "  Execution error: {}", e.what());
            }
        }
    }

    return 0;
}
