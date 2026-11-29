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

        set<Key>temp(current->keys.begin(),current->keys.end());
        temp.insert(key);
        vector<Key> allKeys(temp.begin(), temp.end());
        size_t splitIndex = allKeys.size() / 2;
        vector<Key> left(allKeys.begin(), allKeys.begin() + splitIndex);
        vector<Key> right(allKeys.begin() + splitIndex, allKeys.end());

        Key separator = right.front();
    }
}