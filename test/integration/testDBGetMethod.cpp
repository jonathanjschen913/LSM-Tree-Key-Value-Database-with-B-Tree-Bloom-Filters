#include <cassert>
#include <iostream>
#include <filesystem>
#include "../includes/DB.h"

// Global test database name
std::string dbName = "testDBGetMethod";

// Helper function to clean up test database
void cleanup() {
    std::filesystem::remove_all("./" + dbName);
}

// Test 1: Get from MemTable
void testGetFromMemTable() {
    std::cout << "Running testGetFromMemTable..." << std::endl;
    cleanup();
    
    DB db(dbName, 5);
    db.setBTreeMode(false);
    
    db.put(1, 100);
    db.put(2, 200);
    db.put(3, 300);
    
    uint64_t val1 = db.get(1);
    assert(val1 == 100);
    uint64_t val2 = db.get(2);
    assert(val2 == 200);
    uint64_t val3 = db.get(3);
    assert(val3 == 300);
    
    db.close();
    std::cout << "✅ testGetFromMemTable passed" << std::endl;
}

// Test 2: Get from SST after flush
void testGetFromSST() {
    std::cout << "Running testGetFromSST..." << std::endl;
    cleanup();
    
    DB db(dbName, 5);
    db.setBTreeMode(false);
    
    // Fill memTable to capacity
    db.put(1, 100);
    db.put(2, 200);
    db.put(3, 300);
    db.put(4, 400);
    db.put(5, 500);
    db.put(6, 600); // This should trigger SST creation
    

    
    // Get keys that should now be in SST
    uint64_t val1 = db.get(1);
    assert(val1 == 100);
    uint64_t val3 = db.get(3);
    assert(val3 == 300);
    
    db.close();
    std::cout << "✅ testGetFromSST passed" << std::endl;
}

// Test 3: Get from mixed MemTable and SST
void testGetFromMixed() {
    std::cout << "Running testGetFromMixed..." << std::endl;
    cleanup();
    
    DB db(dbName, 5);
    db.setBTreeMode(false);
    
    // Fill memTable to trigger SST creation
    db.put(1, 100);
    db.put(2, 200);
    db.put(3, 300);
    db.put(4, 400);
    db.put(5, 500);
    db.put(6, 600); // Triggers SST creation
    
    // Get from MemTable (newer entries)
    uint64_t val6 = db.get(6);
    assert(val6 == 600);
    
    // Get from SST (older entries)
    uint64_t val2 = db.get(2);
    assert(val2 == 200);
    
    db.close();
    std::cout << "✅ testGetFromMixed passed" << std::endl;
}

// Test 4: Key not found exception
void testKeyNotFound() {
    std::cout << "Running testKeyNotFound..." << std::endl;
    cleanup();
    
    DB db(dbName, 5);
    db.setBTreeMode(false);
    
    db.put(1, 100);
    db.put(2, 200);
    
    bool exceptionThrown = false;
    try {
        db.get(999); // Non-existent key
    } catch (const std::exception& e) {
        exceptionThrown = true;
        std::cout << "Expected exception caught: " << e.what() << std::endl;
    }
    assert(exceptionThrown);
    
    db.close();
    std::cout << "✅ testKeyNotFound passed" << std::endl;
}

// Test 5: MemTable priority over SST
void testMemTablePriority() {
    std::cout << "Running testMemTablePriority..." << std::endl;
    cleanup();
    
    DB db(dbName, 5);
    db.setBTreeMode(false);
    
    // Fill memTable to trigger SST creation
    db.put(1, 100);
    db.put(2, 200);
    db.put(3, 300);
    db.put(4, 400);
    db.put(5, 500);
    db.put(6, 600); // Triggers SST creation
    
    // Update a key that exists in SST
    db.put(1, 1000); // Update key 1 with new value
    uint64_t updatedVal = db.get(1);
    assert(updatedVal == 1000); // Should get newer value from MemTable
    
    db.close();
    std::cout << "✅ testMemTablePriority passed" << std::endl;
}

// Test 6: Multiple SST files
void testMultipleSST() {
    std::cout << "Running testMultipleSST..." << std::endl;
    cleanup();
    
    DB db(dbName, 5);
    db.setBTreeMode(false);
    
    // Create first SST
    db.put(1, 100);
    db.put(2, 200);
    db.put(3, 300);
    db.put(4, 400);
    db.put(5, 500);
    db.put(6, 600); // Triggers first SST
    
    // Create second SST
    for (uint64_t i = 10; i <= 15; ++i) {
        db.put(i, i * 10);
    }
    

    
    // Get keys from different SSTs
    uint64_t val10 = db.get(10);
    assert(val10 == 100);
    uint64_t val1 = db.get(1);
    assert(val1 == 100);
    
    db.close();
    std::cout << "✅ testMultipleSST passed" << std::endl;
}

// Test 7: Buffer pool interaction
void testBufferPoolInteraction() {
    std::cout << "Running testBufferPoolInteraction..." << std::endl;
    cleanup();
    
    DB db(dbName, 5);
    db.setBTreeMode(false);
    
    // Create some SST data
    for (uint64_t i = 1; i <= 10; ++i) {
        db.put(i, i * 100);
    }

    int beforeBuffer = db.getBufferPoolSize();
    std::cout << "Buffer pool size before reads: " << beforeBuffer << std::endl;
    
    // Read some keys to populate buffer pool
    db.get(3);
    db.get(8);
    
    int afterBuffer = db.getBufferPoolSize();
    std::cout << "Buffer pool size after reads: " << afterBuffer << std::endl;
    assert(afterBuffer >= beforeBuffer);
    
    db.close();
    std::cout << "✅ testBufferPoolInteraction passed" << std::endl;
}

int main() {
    std::cout << "Starting DB Get Method Tests..." << std::endl;
    
    try {
        testGetFromMemTable();
        testGetFromSST();
        testGetFromMixed();
        testKeyNotFound();
        testMemTablePriority();
        testMultipleSST();
        testBufferPoolInteraction();
        
        cleanup();
        std::cout << "\n✅ All DB get method tests passed!" << std::endl;
    } catch (const std::exception& e) {
        cleanup();
        std::cout << "\n❌ Test failed with exception: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}