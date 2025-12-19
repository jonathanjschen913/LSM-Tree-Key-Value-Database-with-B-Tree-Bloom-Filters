#include <cassert>
#include <iostream>
#include "../includes/MemTable.h"
/*
Test AVL Tree rotations: right, left, left-right, right-left
*/
void testRotateRight() {
    AVLTree* tree = new AVLTree(10);
    tree->put(20ULL, 10ULL);
    tree->put(10ULL, 5ULL);
    tree->put(5ULL, 2ULL);
    AVLNode *newRoot = tree->getRoot();

    // Check the new root
    assert(newRoot->key == 10ULL);
    // Check the left and right children
    assert(newRoot->left->key == 5ULL);
    assert(newRoot->right->key == 20ULL);
    assert(tree->getMemSize() == 3);
    tree->resetTree();
    delete tree;
    std::cout << "rotate right case passed" << std::endl;
}

void testRotateLeft() {
    AVLTree* tree = new AVLTree(10);
    tree->put(30ULL, 15ULL);
    tree->put(40ULL, 20ULL);
    tree->put(50ULL, 25ULL);
    AVLNode *newRoot = tree->getRoot();

    // Check the new root
    assert(newRoot->key == 40ULL);
    // Check the left and right children
    assert(newRoot->left->key == 30ULL);
    assert(newRoot->right->key == 50ULL);
    assert(tree->getMemSize() == 3);
    tree->resetTree();
    delete tree;
    std::cout << "rotate left case passed" << std::endl;
}

void testRotateLeftRight() {
    AVLTree* tree = new AVLTree(10);
    tree->put(30ULL, 15ULL);
    tree->put(20ULL, 10ULL);
    tree->put(25ULL, 12ULL);
    AVLNode *newRoot = tree->getRoot();

    // After left-right rotation, 25 should be the new root
    assert(newRoot->key == 25ULL);
    assert(newRoot->left->key == 20ULL);
    assert(newRoot->right->key == 30ULL);
    assert(tree->getMemSize() == 3);
    tree->resetTree();
    delete tree;
    std::cout << "rotate left-right case passed" << std::endl;
}

void testRotateRightLeft() {
    AVLTree* tree = new AVLTree(10);
    tree->put(30ULL, 15ULL);
    tree->put(40ULL, 20ULL);
    tree->put(35ULL, 17ULL);
    AVLNode *newRoot = tree->getRoot();

    // After left-right rotation, 35 should be the new root
    assert(newRoot->key == 35ULL);
    assert(newRoot->left->key == 30ULL);
    assert(newRoot->right->key == 40ULL);
    assert(tree->getMemSize() == 3);
    tree->resetTree();
    delete tree;
    std::cout << "rotate left-right case passed" << std::endl;
}

int main() {
    std::cout << "\n=====================[ CSC443 AVL ROTATION TESTS ]=====================" << std::endl;
    std::cout << "Running tests...\n" << std::endl;

    std::cout << "---------------------[ testRotateRight() ]----------------------" << std::endl;
    testRotateRight();
    std::cout << "---------------------------------------------------------------\n" << std::endl;

    std::cout << "---------------------[ testRotateLeft() ]-----------------------" << std::endl;
    testRotateLeft();
    std::cout << "---------------------------------------------------------------\n" << std::endl;

    std::cout << "---------------------[ testRotateLeftRight() ]------------------" << std::endl;
    testRotateLeftRight();
    std::cout << "---------------------------------------------------------------\n" << std::endl;

    std::cout << "---------------------[ testRotateRightLeft() ]------------------" << std::endl;
    testRotateRightLeft();
    std::cout << "---------------------------------------------------------------\n" << std::endl;

    std::cout << "=====================[ SUMMARY ]===============================" << std::endl;
    std::cout << "All tests passed! Total: " << 4 << std::endl;
    std::cout << "===============================================================\n" << std::endl;
    return 0;
}
