#pragma once

#include <cstddef>
#include <memory>
#include <vector>
#include <optional>

namespace minidb {

    class BPlusTree {
    public:
        using Key = double;
        using RowId = std::size_t;

        BPlusTree();

        struct range {
            Key Bound;
            bool IsInclusive;
        };

        void insert(Key key, RowId rowId);
        std::vector<RowId> findEqual(Key key) const;
        std::vector<RowId> findRange(std::optional<range> lowerBound, std::optional<range> upperBound) const;
       
    private:
        struct Node {
            explicit Node(bool isLeafNode)
                : isLeaf(isLeafNode) {}

            bool isLeaf;
            std::vector<Key> keys;

            std::vector<std::vector<RowId>> rowIds;

            std::vector<std::unique_ptr<Node>> children;

            Node* nextLeaf = nullptr;
            Node* parent = nullptr;
        };

        static constexpr std::size_t maxKeys = 3;

        std::unique_ptr<Node> root_; 

        void insertIntoParent(Node* parent, Key separator, std::unique_ptr<Node> rightChild);

    };
}