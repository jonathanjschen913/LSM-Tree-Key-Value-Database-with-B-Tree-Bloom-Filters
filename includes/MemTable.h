#ifndef MEMTABLE_H 
#define MEMTABLE_H

#include "global.h"

/*
AVL Tree Node that stores key-value pairs
H(x), for x denotes the number of nodes in the subtree rooted at that node
H(empty) = 0
H(one node) = 1
*/
class AVLNode {
    public:
        uint64_t key;
        uint64_t value;
        AVLNode *left;
        AVLNode *right;
        int height;
        AVLNode(uint64_t k, uint64_t v);
};

/*
AVL Tree data structure for managing key-value pairs
*/
class AVLTree {
    private:
        AVLNode* root;
        int memSize;
        int memCapacity;
        int height(AVLNode * node);
        int getBalanceFactor(AVLNode * node);
        void resetTree(AVLNode* node);
        AVLNode *rotateRight(AVLNode *y);
        AVLNode *rotateLeft(AVLNode *y);
        AVLNode *insertNode(AVLNode *root, uint64_t key, uint64_t value);
        AVLNode *findNode(AVLNode *node, uint64_t key);
        void inorderHelper(AVLNode* node, std::vector<AVLNode*>& result);
        void print(AVLNode *node);
        void printKeyValue(AVLNode *node);  // Helper for better printing
         // For scan operation
        void appendNodeSST(AVLNode* node, uint64_t start, uint64_t end, std::vector<std::pair<uint64_t, uint64_t> > &res);
    public:
        AVLTree(int MEM_CAPACITY);
        // Put as public method for now for testing purposes
        AVLNode *minValueSuccessor(AVLNode *node);

        // Set the current root
        void setRoot(AVLNode* node);

        // Get the current root
        AVLNode *getRoot();

        // Insert key-value pair, update value if key exists
        void put(uint64_t key, uint64_t value);

        // Return the node with the given key
        AVLNode* get(uint64_t key); 
        
        // Scan for all key-value pairs in the range [start, end]
        void scan(uint64_t start, uint64_t end, std::vector<std::pair<uint64_t, uint64_t> > &res);

        // In order traversal
        void inorderPrint();
        // Return a list of nodes from ascending to descending order
        std::vector<AVLNode* > inorderTraversal();

        void resetTree();  // Reset entire tree safely
        
        // Set MemCapacity
        void setMemCapacity(int capacity) {
            memCapacity = capacity;
        };
        // Get MemCapacity
        int getMemCapacity() {
            return memCapacity;
        };
        // Return memSize
        int getMemSize() {
            return memSize;
        };

        // For debugging: display tree structure
        void printTreeVertical(AVLNode* root, std::string prefix = "", bool isLeft = false);
        
        // Display the entire tree
        void displayTree();

    };
#endif