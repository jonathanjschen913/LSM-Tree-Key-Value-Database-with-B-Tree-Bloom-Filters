#include <cassert>
#include <iostream>
#include "../includes/MemTable.h"

/*
Test resetTree method functionality.
Verifies that resetTree properly deallocates all nodes and resets tree state.
*/
void testResetTreeBasic() {
    std::cout << "Testing resetTree basic functionality..." << std::endl;
    
    AVLTree tree(10);
    
    // Insert some nodes
    tree.put(5, 500);
    tree.put(3, 300);
    tree.put(7, 700);
    tree.put(1, 100);
    tree.put(9, 900);
    
    // Verify tree has content
    assert(tree.getRoot() != nullptr);
    assert(tree.getMemSize() == 5);
    
    std::cout << "Before reset - Size: " << tree.getMemSize() << std::endl;
    tree.inorderPrint();
    
    // Reset the tree
    tree.resetTree();
    
    // Verify tree is empty after reset
    assert(tree.getRoot() == nullptr);
    assert(tree.getMemSize() == 0);
    
    std::cout << "After reset - Size: " << tree.getMemSize() << std::endl;
    tree.inorderPrint();
    
    std::cout << "Basic resetTree test [PASS]" << std::endl;
}

/*
Test resetTree on empty tree.
Should handle empty tree gracefully without errors.
*/
void testResetTreeEmpty() {
    std::cout << "Testing resetTree on empty tree..." << std::endl;
    
    AVLTree tree(10);
    
    // Verify tree is initially empty
    assert(tree.getRoot() == nullptr);
    assert(tree.getMemSize() == 0);
    
    // Reset empty tree (should not crash)
    tree.resetTree();
    
    // Verify tree is still empty
    assert(tree.getRoot() == nullptr);
    assert(tree.getMemSize() == 0);
    
    std::cout << "Empty tree resetTree test [PASS]" << std::endl;
}

/*
Test resetTree with single node.
*/
void testResetTreeSingleNode() {
    std::cout << "Testing resetTree with single node..." << std::endl;
    
    AVLTree tree(10);
    
    // Insert single node
    tree.put(42, 4200);
    
    // Verify single node exists
    assert(tree.getRoot() != nullptr);
    assert(tree.getRoot()->key == 42);
    assert(tree.getRoot()->value == 4200);
    assert(tree.getMemSize() == 1);
    
    std::cout << "Before reset - Single node: " << tree.getRoot()->key << std::endl;
    
    // Reset the tree
    tree.resetTree();
    
    // Verify tree is empty
    assert(tree.getRoot() == nullptr);
    assert(tree.getMemSize() == 0);
    
    std::cout << "Single node resetTree test [PASS]" << std::endl;
}

/*
Test resetTree followed by new insertions.
Verifies that tree can be used normally after reset.
*/
void testResetTreeReuse() {
    std::cout << "Testing tree reuse after resetTree..." << std::endl;
    
    AVLTree tree(10);
    
    // Insert initial nodes
    tree.put(10, 1000);
    tree.put(20, 2000);
    tree.put(30, 3000);
    
    assert(tree.getMemSize() == 3);
    std::cout << "Initial size: " << tree.getMemSize() << std::endl;
    
    // Reset tree
    tree.resetTree();
    assert(tree.getMemSize() == 0);
    assert(tree.getRoot() == nullptr);
    
    // Insert new nodes after reset
    tree.put(100, 10000);
    tree.put(200, 20000);
    
    // Verify new insertions work
    assert(tree.getMemSize() == 2);
    assert(tree.getRoot() != nullptr);
    
    AVLNode* node100 = tree.get(100);
    AVLNode* node200 = tree.get(200);
    
    assert(node100 != nullptr);
    assert(node100->value == 10000);
    assert(node200 != nullptr);
    assert(node200->value == 20000);
    
    std::cout << "After reuse - Size: " << tree.getMemSize() << std::endl;
    tree.inorderPrint();
    
    // Clean up for final test
    tree.resetTree();
    
    std::cout << "Tree reuse after resetTree test [PASS]" << std::endl;
}

/*
Test resetTree with complex tree structure.
Creates a larger tree to test deep recursion cleanup.
*/
void testResetTreeLargeTree() {
    std::cout << "Testing resetTree with large tree..." << std::endl;
    
    AVLTree tree(50);
    
    // Insert many nodes to create complex tree structure
    for (uint64_t i = 1LL; i <= 20LL; i++) {
        tree.put(i * 10, i * 10);
    }
    std::cout << "Large tree size before reset: " << tree.getMemSize() << std::endl;
    assert(tree.getMemSize() == 20);
    std::cout << "Large tree size before reset: " << tree.getMemSize() << std::endl;
    
    // Verify some nodes exist
    assert(tree.get(50) != nullptr);
    assert(tree.get(100) != nullptr);
    assert(tree.get(200) != nullptr);
    
    // Reset the large tree
    tree.resetTree();
    
    // Verify complete cleanup
    assert(tree.getRoot() == nullptr);
    assert(tree.getMemSize() == 0);
    
    std::cout << "Large tree resetTree test [PASS]" << std::endl;
}

/*
Test multiple consecutive resets.
Should be safe to call resetTree multiple times.
*/
void testResetTreeMultiple() {
    std::cout << "Testing multiple consecutive resetTree calls..." << std::endl;
    
    AVLTree tree(10);
    
    // Insert some nodes
    tree.put(1, 100);
    tree.put(2, 200);
    assert(tree.getMemSize() == 2);
    
    // First reset
    tree.resetTree();
    assert(tree.getRoot() == nullptr);
    assert(tree.getMemSize() == 0);
    
    // Second reset on empty tree
    tree.resetTree();
    assert(tree.getRoot() == nullptr);
    assert(tree.getMemSize() == 0);
    
    // Third reset (should still be safe)
    tree.resetTree();
    assert(tree.getRoot() == nullptr);
    assert(tree.getMemSize() == 0);
    
    std::cout << "Multiple resetTree calls test [PASS]" << std::endl;
}

int main() {
    std::cout << "\n===================[ resetTree Unit Tests ]====================" << std::endl;
    std::cout << "Testing AVLTree::resetTree() method functionality...\n" << std::endl;

    std::cout << "-------------------[ testResetTreeBasic() ]--------------------" << std::endl;
    testResetTreeBasic();
    std::cout << "---------------------------------------------------------------\n" << std::endl;

    std::cout << "-------------------[ testResetTreeEmpty() ]--------------------" << std::endl;
    testResetTreeEmpty();
    std::cout << "---------------------------------------------------------------\n" << std::endl;

    std::cout << "-----------------[ testResetTreeSingleNode() ]------------------" << std::endl;
    testResetTreeSingleNode();
    std::cout << "---------------------------------------------------------------\n" << std::endl;

    std::cout << "-------------------[ testResetTreeReuse() ]--------------------" << std::endl;
    testResetTreeReuse();
    std::cout << "---------------------------------------------------------------\n" << std::endl;

    std::cout << "-----------------[ testResetTreeLargeTree() ]-------------------" << std::endl;
    testResetTreeLargeTree();
    std::cout << "---------------------------------------------------------------\n" << std::endl;

    std::cout << "------------------[ testResetTreeMultiple() ]------------------" << std::endl;
    testResetTreeMultiple();
    std::cout << "---------------------------------------------------------------\n" << std::endl;

    std::cout << "========================[ SUMMARY ]============================" << std::endl;
    std::cout << "All resetTree tests passed! Total: 6 comprehensive test functions" << std::endl;
    std::cout << "================================================================\n" << std::endl;

    return 0;
}