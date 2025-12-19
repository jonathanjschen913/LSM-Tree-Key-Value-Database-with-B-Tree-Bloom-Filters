
#include <iostream>
#include <cassert>
#include "../includes/MemTable.h"  // Your AVL tree implementation


AVLTree constructTree(){
    AVLNode *node = new AVLNode(10, 10);
    node -> left = new AVLNode(5, 5);
    node -> right = new AVLNode(20, 20);
    node -> right -> left = new AVLNode(15, 15);
    node -> left -> left  = new AVLNode(2, 2);
    node -> left -> right = new AVLNode(7, 7);
    AVLTree tree(10);
    tree.setRoot(node);
    return tree;
}

/* 
Test minValueSuccessor
*/
void testMinValueSuccessor(AVLNode *node){
    AVLTree tree = constructTree();
    AVLNode *root = tree.getRoot();
    AVLNode *minNode = tree.minValueSuccessor(root -> right);
    assert(minNode == root -> right -> left);
    assert(minNode -> key == 15);
    tree.resetTree();
    std::cout << "minValueSuccessor passed" << std::endl;
}


/*
Test if node exist in tree
*/
void testFindNodeExist() {
    AVLTree tree = constructTree();
    int value = tree.get(20) -> value;
    assert(value == 20);
    tree.resetTree();
    std::cout << "findNode (exist) passed" << std::endl;

}

/*
Test if node does not exist in tree
*/
void testFindNodeNotExist() {
    AVLTree tree = constructTree();
    AVLNode *node = tree.get(100);
    assert(node == nullptr);
    tree.resetTree();
    std::cout << "findNode (not exist) passed" << std::endl;
}

/*
Test if node does not exist in tree
*/
void testFindNodeOutOfRange() {
    AVLTree tree = constructTree();
    AVLNode *node = tree.get(100);
    assert(node == nullptr);
    tree.resetTree();
    std::cout << "findNode (out of range) passed" << std::endl;
}

/*
Test if node does not exist in tree
*/
void testScanMemTable() {
    AVLTree tree = constructTree();
    std::vector<std::pair<uint64_t, uint64_t> > res{};
    tree.scan(5, 15, res);

    std::vector<std::pair<uint64_t, uint64_t>> required = {
        {5, 5}, {7, 7}, {10, 10}, {15, 15}
    };

    bool containsAll = std::all_of(required.begin(), required.end(),
        [&res](const auto& target) {
            return std::find(res.begin(), res.end(), target) != res.end();
        });

    assert(containsAll == true);
    tree.resetTree();
    std::cout << "scan (valid range) passed" << std::endl;
}

/*
Test if node does not exist in tree
*/
void testScanMemTableRangeInvalid(){
    AVLTree tree = constructTree();
    std::vector<std::pair<uint64_t, uint64_t> > res{};
    tree.scan(20, 10, res);
    assert(res.size() == 0);
    tree.resetTree();
    std::cout << "scan (invalid range) passed" << std::endl;
}

/*
Test if node does not exist in tree
*/
void testScanMemTableOutOfRange(){
    AVLTree tree = constructTree();
    std::vector<std::pair<uint64_t, uint64_t> > res{};
    tree.scan(30, 40, res);
    assert(res.size() == 0);
    tree.resetTree();
    std::cout << "scan (out of range) passed" << std::endl;
}




int main() {
    std::cout << "\n=====================[ CSC443 MEMTABLE TESTS ]=====================" << std::endl;
    std::cout << "Running tests...\n" << std::endl;

    std::cout << "---------------------[ testMinValueSuccessor() ]----------------------" << std::endl;
    testMinValueSuccessor(nullptr);
    std::cout << "---------------------------------------------------------------\n" << std::endl;

    std::cout << "---------------------[ testFindNodeExist() ]-------------------------" << std::endl;
    testFindNodeExist();
    std::cout << "---------------------------------------------------------------\n" << std::endl;

    std::cout << "---------------------[ testFindNodeNotExist() ]----------------------" << std::endl;
    testFindNodeNotExist();
    std::cout << "---------------------------------------------------------------\n" << std::endl;

    std::cout << "---------------------[ testScanMemTable() ]--------------------------" << std::endl;
    testScanMemTable();
    std::cout << "---------------------------------------------------------------\n" << std::endl;

    std::cout << "---------------------[ testScanMemTableRangeInvalid() ]--------------" << std::endl;
    testScanMemTableRangeInvalid();
    std::cout << "---------------------------------------------------------------\n" << std::endl;

    std::cout << "---------------------[ testScanMemTableOutOfRange() ]---------------" << std::endl;
    testScanMemTableOutOfRange();
    std::cout << "---------------------------------------------------------------\n" << std::endl;

    std::cout << "=====================[ SUMMARY ]===============================" << std::endl;
    std::cout << "All tests passed! Total: " << 6 << std::endl;
    std::cout << "===============================================================\n" << std::endl;
    return 0;
}
