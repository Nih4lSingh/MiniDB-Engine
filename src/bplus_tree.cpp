#include <minidb/bplus_tree.hpp>

#include <algorithm>
#include <iterator>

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
}