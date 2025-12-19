#include "MemTable.h"

using namespace std;

AVLNode::AVLNode(uint64_t k, uint64_t v)
            : key(k),
            value(v),
            left(nullptr),
            right(nullptr),
            height(1) {};
        
AVLTree::AVLTree(int MEM_CAPACITY) 
          : root(nullptr), 
          memSize(0),
          memCapacity(MEM_CAPACITY) {}

// ** PRIVATE METHOD **
int AVLTree::height(AVLNode *node) {
    if (node == nullptr)
        return 0;
    return node->height;
}

/*
Get balance factor of a node
*/
int AVLTree::getBalanceFactor(AVLNode *node) {
    if (node == nullptr)
        return 0;
    return height(node->left) - height(node->right);
}

/*
Find minimum value node in a subtree
*/
AVLNode* AVLTree::minValueSuccessor(AVLNode *node) {
    AVLNode *current = node;
    while (current -> left != nullptr) {
        current = current -> left;
    }
    return current;
};

/*
Helper function to print tree
*/
void AVLTree::print(AVLNode* node) {
    if (node == nullptr) {
        return;
    }
    print(node -> left);
    cout << node -> key << " ";

    print(node -> right);
}

/*
Helper function to perform left rotation
*/
AVLNode* AVLTree::rotateLeft(AVLNode* y) {
   AVLNode *mid = y -> right; // b
   AVLNode *midLeftTree = mid -> left;  //d 
   mid -> left = y; // a
   y -> right = midLeftTree; // a has right children d

   // increment height
   y -> height = max(height(y -> left), height(y -> right)) + 1;
   mid -> height = max(height(mid -> left), height(mid -> right)) + 1;
   return mid;
}

/*
Helper function to perform right rotation
*/
AVLNode* AVLTree::rotateRight(AVLNode* y) {
    AVLNode *mid = y -> left; 
    AVLNode *midRightTree = mid -> right; 

    mid -> right = y;
    y -> left = midRightTree;

    // need to update y height first before mid
    y -> height = max(height(y -> left), height(y -> right)) + 1;
    mid -> height = max(height(mid -> left), height(mid -> right)) + 1;
    
    return mid;
}



/*
Helper function to find a node with a given key, and return node pointer
*/
AVLNode* AVLTree::findNode(AVLNode* node, uint64_t key) {
    if (node == nullptr) {
        // cout << "Node not found in memtable 🛑 " << endl;
        return nullptr;
    }
    if (node -> key == key) {
        // cout << "Node found ✅" << endl;
        return node;
    }
    if (key < node -> key) {
        return findNode(node -> left, key);
    } else {
        return findNode(node -> right, key);
    }
}

/*
Insert AVL node with given key and value
Precondition: Assume inserted key are unique here
*/
AVLNode* AVLTree::insertNode(AVLNode* root, uint64_t key, uint64_t value) {
    // either this is the first node to be inserted OR
    // we reach a spot that we can insert the node
    if (root == nullptr) {
        return new AVLNode(key, value);
    }
    // perform basic binary insertion
    if (key < root -> key) {
        root -> left = insertNode(root -> left, key, value);
    } else if (key > root -> key) {
        root -> right = insertNode(root -> right, key,value);
    }

    // update height
    root -> height = 1 + max(height(root -> left), height(root -> right));

    // fix unbalance here
    // note: postiive balance is left heavy, negative balance is right heavy
    int balance = getBalanceFactor(root);

    // left left case
    if (balance > 1 && key < root -> left -> key) {
        return rotateRight(root);
    }

    // left right case
    // left child has right child
    if (balance > 1 && key > root -> left -> key) {
        root -> left = rotateLeft(root -> left);
        return rotateRight(root);
    }

    // right right case
    if (balance < -1 && key > root -> right -> key) {
        return rotateLeft(root);
    }

    // right left case
    if (balance < -1 && key < root -> right -> key) {
        root -> right = rotateRight(root -> right);
        return rotateLeft(root);
    }
    return root;
};

/* 
Recursive helper to store nodes in sorted order
*/

void AVLTree::inorderHelper(AVLNode* node, std::vector<AVLNode*>& result) {
    if (!node) {
        return;
    }
    
    if (node->left) {
        inorderHelper(node->left, result);
    }
    
    result.push_back(node);
    
    if (node->right) {
        inorderHelper(node->right, result);
    }
}

// ** PUBLIC METHOD ** 

/*
Insert a key-value pair into the AVL tree
1. If key exists, update value only (do not increment size)
2. If key does not exist, insert new node and increment size
*/
void AVLTree::put(uint64_t key, uint64_t value) {
  AVLNode* existingNode = findNode(root, key);
  if (existingNode == nullptr) {
    // New key, will add a node
    root = insertNode(root, key, value); // increment size only for new keys
    memSize++;
  } else {
    // Existing key, just update value
    existingNode->value = value;
    // Don't increment memSize for updates
  }
};

/*
Get the value associated with a key
*/
AVLNode* AVLTree::get(uint64_t key) {
    AVLNode* node = findNode(root, key);
    if (node) {
        return node;
    }
    // Handle not found case
    return nullptr;
};

/*
Scan the AVL tree for key-value pairs within a specific range
*/
void AVLTree::scan(uint64_t start, uint64_t end,  std::vector<std::pair<uint64_t, uint64_t> > &res ) {
    if (end < start) {
        cout << "Invalid range" << endl;
        return;
    }
    AVLNode *temp = root;
    appendNodeSST(temp, start, end, res);
   
};

/*
Helper method to print all key-value pairs in the tree in sorted order
*/
void AVLTree::inorderPrint() {
    std::cout << "MemTable contents (in-order): ";
    if (root == nullptr) {
        std::cout << "empty" << std::endl;
    } else {
        printKeyValue(root);
        std::cout << std::endl;
    }
}

/*
Helper method to print key-value pairs
*/
void AVLTree::printKeyValue(AVLNode* node) {
    if (node == nullptr) {
        return;
    }
    printKeyValue(node->left);
    std::cout << "[" << node->key << ":" << node->value << "] ";
    printKeyValue(node->right);
}

/*
Helper method to append nodes within range [start, end] to result vector
*/
void AVLTree::appendNodeSST(AVLNode* node, uint64_t start, uint64_t end, std::vector<std::pair<uint64_t, uint64_t> > &res) {
    if (node == nullptr) return;

    // Always recurse left first (to keep in-order traversal)
    appendNodeSST(node->left, start, end, res);

    // Append only if within range
    if (node->key >= start && node->key <= end) {
 
            res.push_back(std::make_pair(node->key, node->value)); 
    }
    // Then recurse right
    appendNodeSST(node->right, start, end, res);
}

/*
Set the root of the AVL tree
*/
void AVLTree::setRoot(AVLNode *node) {
    root = node;
}
    
/*
Get the root of the AVL tree
*/
AVLNode* AVLTree::getRoot() {
    return root;
}


/*
In-order traversal of the AVL tree
*/
std::vector<AVLNode*> AVLTree::inorderTraversal() {
    std::vector<AVLNode*> result;
    if (root == nullptr) {
        return result;
    }
    inorderHelper(root, result);  // Start from the root
    return result;
}

/*
Recursive helper to safely delete all nodes in the tree
*/
void AVLTree::resetTree(AVLNode* node) {
    if (!node) {
        return;
    }
    resetTree(node->left);
    resetTree(node->right);
    delete node;
}

/*
Properly remove all nodes from the tree and reset the size
*/
void AVLTree::resetTree() {
    if (root != nullptr) {
        resetTree(root);
        root = nullptr;
        memSize = 0;
    }
}

/*
Helper method to print the tree vertically for better visualization
*/
void AVLTree::printTreeVertical(AVLNode* root, std::string prefix, bool isLeft) {
    if (root == nullptr) {
        return;
    }

    cout << prefix;
    cout << (isLeft ? "├── " : "└── " );
    cout << root->key << "(height: " << root->height << ")" << endl;

    // Enter the next tree level - left and right branch
    printTreeVertical(root->left, prefix + (isLeft ? "│   " : "    "), true);
    printTreeVertical(root->right, prefix + (isLeft ? "│   " : "    "), false);
}

/*
Helper method to display the entire tree structure
*/
void AVLTree::displayTree() {
    printTreeVertical(root, "", false);
}