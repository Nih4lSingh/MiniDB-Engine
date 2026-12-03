#include <minidb/bplus_tree.hpp>

#include <algorithm>
#include <iterator>
#include <set>

using namespace std;

namespace minidb{
    BPlusTree::BPlusTree(): root_(make_unique<Node>(true)) {}

    vector<BPlusTree::RowId> BPlusTree::findEqual(Key key) const {
        const Node* current = root_.get();

        while(!current->isLeaf){
            auto pos = upper_bound(current->keys.begin(),current->keys.end(),key);

            size_t childIndex = static_cast<size_t>(distance(current->keys.begin(),pos));
            current = current->children[childIndex].get();
        }
        
        auto pos = lower_bound(current->keys.begin(),current->keys.end(),key);
        if(pos == current->keys.end() || *pos != key){
            return {};
        }
        size_t RowIdx = static_cast<size_t>(distance(current->keys.begin(),pos));
        return current->rowIds[RowIdx];
    }

    void BPlusTree::insert(Key key, RowId rowId){
        Node* current = root_.get();

        while(!current->isLeaf){
            auto pos = upper_bound(current->keys.begin(),current->keys.end(),key);

            size_t childIndex = static_cast<size_t>(distance(current->keys.begin(),pos));
            current = current->children[childIndex].get();
        }

        auto pos = lower_bound(current->keys.begin(),current->keys.end(),key);
        size_t RowIdx = static_cast<size_t>(distance(current->keys.begin(),pos));
        if(pos == current->keys.end()){
            if(current->keys.size() < BPlusTree::maxKeys){
                current->keys.push_back(key);
                current->rowIds.push_back({rowId});
                return;
            }
        }

        if(pos != current->keys.end() && *pos == key){
            current->rowIds[RowIdx].push_back(rowId);
            return;
        }
        
        if(current->keys.size() < BPlusTree::maxKeys){
            current->keys.insert(pos,key);
            current->rowIds.insert(current->rowIds.begin() + RowIdx,{rowId});
            return;
        }

        set<Key> temp(current->keys.begin(), current->keys.end());
        temp.insert(key);

        vector<Key> allKeys(temp.begin(), temp.end());
        size_t splitIndex = allKeys.size() / 2;

        vector<Key> left(allKeys.begin(), allKeys.begin() + splitIndex);
        vector<Key> right(allKeys.begin() + splitIndex, allKeys.end());

        vector<vector<RowId>> allRowIds = current->rowIds;
        allRowIds.insert(allRowIds.begin() + RowIdx, vector<RowId>{rowId});

        Key separator = right.front();

        auto newNode = make_unique<Node>(true);
        newNode->keys = right;
        newNode->rowIds.assign(allRowIds.begin() + splitIndex, allRowIds.end());

        auto newRoot = make_unique<Node>(false);
        newRoot->keys.push_back(separator);

        current->keys = left;
        current->rowIds.assign(allRowIds.begin(), allRowIds.begin() + splitIndex);

        current->parent = newRoot.get();
        newNode->parent = newRoot.get();

        newNode->nextLeaf = current->nextLeaf;
        current->nextLeaf = newNode.get();

        newRoot->children.push_back(move(root_));
        newRoot->children.push_back(move(newNode));

        root_ = move(newRoot);
        root_->parent = nullptr;
    }
}