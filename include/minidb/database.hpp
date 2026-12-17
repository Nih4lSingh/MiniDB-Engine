#pragma once

#include <minidb/parser.hpp>
#include <minidb/bplus_tree.hpp>

#include <vector>
#include <map>
#include <string>
#include <stdexcept>
#include <memory>

namespace minidb{
    struct Table {
        std::vector<ColumnDefinition> columns;
        std::vector<std::vector<Token>> rows;
        std::size_t rowcount=0;
        std::map<std::string,std::string> indexColumnMap;
        std::map<std::string, std::unique_ptr<BPlusTree>> indexes;
    };
    class ExecutionError : public std::runtime_error {
    public:
        using std::runtime_error::runtime_error;
    };
    class DatabaseFileError : public std::runtime_error {
    public:
        using std::runtime_error::runtime_error;
    };

    class Database {
    public:
        void createTable(const CreateTableStatement& statement);
        void createIndex(const CreateIndexStatement& statement);
        void insertTable(const InsertStatement& statement);
        void selectTable(const SelectStatement& statement);
        void save(const std::string& filePath) const;
        void load(const std::string& filePath);
    private:
        std::map<std::string, Table> tables_;
    };

}
