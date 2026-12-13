#include <minidb/bplus_tree.hpp>

#include <algorithm>
#include <iterator>
#include <set>
#include <optional>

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

    vector<BPlusTree::RowId> BPlusTree::findRange(optional<range> lowerBound, optional<range> upperBound) const {

        if (lowerBound && upperBound) {
            if (lowerBound->Bound > upperBound->Bound ||
                (lowerBound->Bound == upperBound->Bound &&
                 (!lowerBound->IsInclusive || !upperBound->IsInclusive))) {
                return {};
            }
        }

        if(lowerBound && !upperBound){
            upperBound = range{std::numeric_limits<Key>::max(), true};
        } else if(!lowerBound && upperBound){
            lowerBound = range{std::numeric_limits<Key>::lowest(), true};
        }

        const Node* lower = root_.get();
        
        while(!lower->isLeaf){
            auto pos = upper_bound(lower->keys.begin(),lower->keys.end(),lowerBound ? lowerBound->Bound : std::numeric_limits<Key>::lowest());
            size_t childIndex = static_cast<size_t>(distance(lower->keys.begin(),pos));
            lower = lower->children[childIndex].get();
        }

        auto lowerPos = lowerBound && lowerBound->IsInclusive ? lower_bound(lower->keys.begin(),lower->keys.end(),lowerBound->Bound) : upper_bound(lower->keys.begin(),lower->keys.end(),lowerBound->Bound);

        vector<RowId> result;
        bool firstIteration = true;
        while(lower!=nullptr){
            auto it = firstIteration ? lowerPos : lower->keys.begin();
            firstIteration = false;
            
            for(; it != lower->keys.end(); ++it){
                Key currentKey = *it;
                if(currentKey>upperBound->Bound || (currentKey == upperBound->Bound && !upperBound->IsInclusive)){
                    return result;
                }
                size_t RowIdx = static_cast<size_t>(distance(lower->keys.begin(),it));
                result.insert(result.end(), lower->rowIds[RowIdx].begin(), lower->rowIds[RowIdx].end());
            }

            lower = lower->nextLeaf;
        }

        return result;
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

        vector<Key> allKeys = current->keys;

        allKeys.insert(allKeys.begin() + RowIdx, key);
        size_t splitIndex = allKeys.size() / 2;
        
        vector<vector<RowId>> allRowIds = current->rowIds;
        allRowIds.insert(allRowIds.begin() + RowIdx, vector<RowId>{rowId});

        Key separator = allKeys[splitIndex];

        auto rightLeaf = make_unique<Node>(true);
        rightLeaf->rowIds.assign(allRowIds.begin() + splitIndex, allRowIds.end());
        rightLeaf->keys.assign(allKeys.begin() + splitIndex, allKeys.end());

        current->keys.assign(allKeys.begin(), allKeys.begin() + splitIndex);
        current->rowIds.assign(allRowIds.begin(), allRowIds.begin() + splitIndex);


        rightLeaf->nextLeaf = current->nextLeaf;
        current->nextLeaf = rightLeaf.get();

        Node *parent = current->parent;
        if(parent == nullptr){
            auto newRoot = make_unique<Node>(false);
            newRoot->keys.push_back(separator);

            current->parent = newRoot.get();
            rightLeaf->parent = newRoot.get();

            newRoot->children.push_back(move(root_));
            newRoot->children.push_back(move(rightLeaf));

            root_ = move(newRoot);
        } else {
            insertIntoParent(parent, separator, move(rightLeaf));
        }
    }

    void BPlusTree::insertIntoParent(Node* parent, Key separator, std::unique_ptr<Node> rightChild){

        auto pos = upper_bound(parent->keys.begin(), parent->keys.end(), separator);
        size_t index = static_cast<size_t>(distance(parent->keys.begin(), pos));
        parent->keys.insert(pos, separator);

        rightChild->parent = parent;
        parent->children.insert(parent->children.begin() + index + 1, move(rightChild));

        if(parent->keys.size() > BPlusTree::maxKeys){
            set<Key> temp(parent->keys.begin(), parent->keys.end());
            vector<Key> allKeys(temp.begin(), temp.end());
            size_t splitIndex = allKeys.size() / 2;

            Key newSeparator = allKeys[splitIndex];

            auto newRight = make_unique<Node>(false);
            newRight->keys = vector<Key>(parent->keys.begin() + splitIndex + 1, parent->keys.end());
            
            for (size_t i = splitIndex + 1; i < parent->children.size(); ++i) {
                parent->children[i]->parent = newRight.get();
                newRight->children.push_back(move(parent->children[i]));
            }

            for(auto& child : newRight->children){
                child->parent = newRight.get();
            }

            parent->keys = vector<Key>(parent->keys.begin(), parent->keys.begin() + splitIndex);
            parent->children.resize(splitIndex + 1);

            if(parent->parent == nullptr){
                auto newRoot = make_unique<Node>(false);
                newRoot->keys.push_back(newSeparator);

                parent->parent = newRoot.get();
                newRight->parent = newRoot.get();

                newRoot->children.push_back(move(root_));
                newRoot->children.push_back(move(newRight));

                root_ = move(newRoot);
                root_->parent = nullptr;
            } else {
                insertIntoParent(parent->parent, newSeparator, move(newRight));
            }
        }
    }
}