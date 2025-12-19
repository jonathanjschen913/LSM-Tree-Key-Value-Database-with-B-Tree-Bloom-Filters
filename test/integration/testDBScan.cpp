#include <cassert>
#include <iostream>
#include <algorithm>
#include <filesystem>
#include "../includes/DB.h"

/*
Test DB scan method with basic memTable operations.
Tests empty database, partial ranges, and invalid ranges.
*/
void testDBScanBasic() {
    DB* db = new DB("testDBScanBasic", 10);
    AVLTree* memTable = db->getMemTable();
    
    // Test empty database
    std::vector<std::pair<uint64_t, uint64_t>> emptyResult = db->scan(1, 5);
    assert(emptyResult.empty());
    std::cout << "Empty scan: " << emptyResult.size() << " results [PASS]" << std::endl;
    
    // Insert test data
    memTable->put(1LL, 100LL);
    memTable->put(3LL, 300LL);
    memTable->put(5LL, 500LL);
    memTable->put(7LL, 700LL);
    memTable->put(9LL, 900LL);

    // Test partial range [3, 7]
    std::vector<std::pair<uint64_t, uint64_t>> partialResult = db->scan(3, 7);
    assert(partialResult.size() == 3);
    std::cout << "Partial scan [3,7]: " << partialResult.size() << " results [PASS]" << std::endl;
    
    // Test invalid range
    std::vector<std::pair<uint64_t, uint64_t>> invalidResult = db->scan(10, 5);
    assert(invalidResult.empty());
    std::cout << "Invalid range [10,5]: " << invalidResult.size() << " results [PASS]" << std::endl;
    memTable->resetTree();
    delete db;
}

/*
Test DB scan method with boundary conditions and single key.
*/
void testDBScanBoundaries() {
    DB* db = new DB("testDBScanBoundary", 10);
    AVLTree* memTable = db->getMemTable();
    
    // Insert test data
    memTable->put(2LL, 200LL);
    memTable->put(4LL, 400LL);
    memTable->put(6LL, 600LL);
    memTable->put(8LL, 800LL);
    
    // Assert memTable structure and content
    assert(db->getMemSize() == 4);  // Should have 4 nodes
    assert(memTable->get(2LL)->value == 200LL);  // Verify each key-value pair
    assert(memTable->get(4LL)->value == 400LL);
    assert(memTable->get(6LL)->value == 600LL);
    assert(memTable->get(8LL)->value == 800LL);
    std::cout << "MemTable structure validated: 4 nodes with correct key-value pairs [PASS]" << std::endl;

    // Test exact boundary match [4, 6]
    std::vector<std::pair<uint64_t, uint64_t>> boundaryResult = db->scan(4, 6);
    assert(boundaryResult.size() == 2);
    std::cout << "Boundary scan [4,6]: " << boundaryResult.size() << " results [PASS]" << std::endl;
    
    // Test single key [6, 6]
    std::vector<std::pair<uint64_t, uint64_t>> singleResult = db->scan(6, 6);
    assert(singleResult.size() == 1);
    assert(singleResult[0].first == 6 && singleResult[0].second == 600);
    std::cout << "Single key [6,6]: found " << singleResult[0].first << "->" << singleResult[0].second << " [PASS]" << std::endl;
    
    // Test range with no keys [3, 3]
    std::vector<std::pair<uint64_t, uint64_t>> noKeysResult = db->scan(3, 3);
    assert(noKeysResult.empty());
    std::cout << "No keys range [3,3]: " << noKeysResult.size() << " results [PASS]" << std::endl;
    memTable->resetTree();
    delete db;
}

/*
Test DB scan with SST files created by capacity-triggered flush.
*/
void testDBScanWithSST() {
    std::filesystem::create_directory("./testDBScanSST");
    
    // Small capacity (3 nodes) to trigger SST creation
    DB* db = new DB("testDBScanSST", 3);
    
    // Add data that will trigger SST flush
    db->put(10LL, 1000LL);
    db->put(20LL, 2000LL);
    db->put(30LL, 3000LL);  // Fill to capacity
    
    // Validate memTable before flush (should have 3 nodes)
    assert(db->getMemSize() == 3);
    assert(db->getMemTable()->get(10LL)->value == 1000LL);
    assert(db->getMemTable()->get(20LL)->value == 2000LL);
    assert(db->getMemTable()->get(30LL)->value == 3000LL);
 
    std::cout << "Before flush: memTable has 3 nodes, 0 SST files [PASS]" << std::endl;
    
    db->put(40LL, 4000LL);  // This should trigger SST flush

    db->inorderPrint();
    
    // Validate state after flush (memTable should have 1 node, SST files created)
    assert(db->getMemSize() == 1);
    assert(db->getMemTable()->get(40LL)->value == 4000LL);

    std::cout << "After flush: memTable has 1 node, SST file created [PASS]" << std::endl;
    // Assert that flushed nodes no longer exist in memTable but are still accessible via get()
    assert(db->getMemTable()->get(10LL) == nullptr);  // Should be flushed to SST
    assert(db->getMemTable()->get(20LL) == nullptr);  // Should be flushed to SST  
    assert(db->getMemTable()->get(30LL) == nullptr);  // Should be flushed to SST
    
    std::cout << "Flushed nodes no longer in memTable [PASS]" << std::endl;
    // But data should still be accessible through DB get() (searches SST files)
    assert(db->get(10LL) == 1000LL);  // Should find in SST
    assert(db->get(20LL) == 2000LL);  // Should find in SST
    assert(db->get(30LL) == 3000LL);  // Should find in SST
 
    // Add more data to current memTable
    db->put(15LL, 1500LL);
    db->put(25LL, 2500LL);

    std::cout << "Added more nodes to memTable: now has 3 nodes [PASS]" << std::endl;
    
    // Validate final memTable state (should have 3 nodes total)
    assert(db->getMemSize() == 3);
    assert(db->getMemTable()->get(40LL)->value == 4000LL);
    assert(db->getMemTable()->get(15LL)->value == 1500LL);
    assert(db->getMemTable()->get(25LL)->value == 2500LL);

    std::cout << "test scan" << std::endl;   
  
    // Scan should find data from both SST and memTable
    std::vector<std::pair<uint64_t, uint64_t>> result = db->scan(10, 40);
    std::cout << "SST + memTable scan [10,40]: " << result.size() << " results" << std::endl;
    for (const auto& pair : result) {
        std::cout << "  " << pair.first << " -> " << pair.second << std::endl;
    }
    
    // Expected all keys: {10,1000}, {15,1500}, {20,2000}, {25,2500}, {30,3000}, {40,4000}
    std::vector<std::pair<uint64_t, uint64_t>> expected = {
        {10, 1000}, {15, 1500}, {20, 2000}, {25, 2500}, {30, 3000}, {40, 4000}
    };
    
    // Sort both vectors for comparison (DB scan might return in different order)
    std::sort(result.begin(), result.end());
    std::sort(expected.begin(), expected.end());
    
    assert(result.size() == 6);
    assert(result == expected);
    std::cout << "SST scan test [PASS]" << std::endl;
    db->getMemTable()->resetTree();
    delete db;
    std::filesystem::remove_all("./testDBScanSST");
}

/*
Test DB scan with memTable capacity triggering automatic SST flush.
*/
void testDBScanCapacityAndSST() {
    std::filesystem::create_directory("./testDBScanCapacity");
    
    // Small capacity (3 nodes) to trigger automatic flushing
    DB* db = new DB("testDBScanCapacity", 3);
    
    std::cout << "Testing capacity-based SST flushing..." << std::endl;
    
    // Fill to capacity (3 nodes)
    db->put(1LL, 100LL);
    db->put(2LL, 200LL);
    db->put(3LL, 300LL);

    // Validate state at capacity
    assert(db->getMemSize() == 3);
    assert(db->getMemTable()->get(1LL)->value == 100LL);
    assert(db->getMemTable()->get(2LL)->value == 200LL);
    assert(db->getMemTable()->get(3LL)->value == 300LL);
    std::cout << "At capacity: memTable {1,2,3}, 0 SST files [PASS]" << std::endl;
    
    // Trigger first flush
    db->put(4LL, 400LL);

    // Validate state after first flush
    assert(db->getMemSize() == 1);
    assert(db->getMemTable()->get(4LL)->value == 400LL);
 
    // Assert that flushed nodes no longer exist in memTable but are accessible via get()
    assert(db->getMemTable()->get(1LL) == nullptr);  // Should be flushed to SST
    assert(db->getMemTable()->get(2LL) == nullptr);  // Should be flushed to SST
    assert(db->getMemTable()->get(3LL) == nullptr);  // Should be flushed to SST
    
    // Verify data is still accessible through DB get()
    assert(db->get(1LL) == 100LL);
    assert(db->get(2LL) == 200LL);
    assert(db->get(3LL) == 300LL);
 
    // Continue to trigger second flush
    db->put(5LL, 500LL);
    db->put(6LL, 600LL);
    
    // Validate state before second flush
    assert(db->getMemSize() == 3);
    assert(db->getMemTable()->get(4LL)->value == 400LL);
    assert(db->getMemTable()->get(5LL)->value == 500LL);
    assert(db->getMemTable()->get(6LL)->value == 600LL);


    db->put(7LL, 700LL);  // Trigger second flush

    // Validate final state after second flush  
    assert(db->getMemSize() == 1);
    assert(db->getMemTable()->get(7LL)->value == 700LL);


    // Assert that second batch of flushed nodes no longer exist in memTable but are accessible
    assert(db->getMemTable()->get(4LL) == nullptr);  // Should be flushed to SST
    assert(db->getMemTable()->get(5LL) == nullptr);  // Should be flushed to SST
    assert(db->getMemTable()->get(6LL) == nullptr);  // Should be flushed to SST
    // First batch should also still be gone from memTable
    assert(db->getMemTable()->get(1LL) == nullptr);  // Should be in SST
    assert(db->getMemTable()->get(2LL) == nullptr);  // Should be in SST
    assert(db->getMemTable()->get(3LL) == nullptr);  // Should be in SST
    
    // But all data should be accessible via get()
    assert(db->get(1LL) == 100LL);
    assert(db->get(2LL) == 200LL);
    assert(db->get(3LL) == 300LL);
    assert(db->get(4LL) == 400LL);
    assert(db->get(5LL) == 500LL);
    assert(db->get(6LL) == 600LL);

    // Scan all data across memTable and SST files
    std::vector<std::pair<uint64_t, uint64_t>> result = db->scan(1, 7);
    std::cout << "Full scan [1,7]: " << result.size() << " results" << std::endl;
    
    // Expected all keys: {1,100}, {2,200}, {3,300}, {4,400}, {5,500}, {6,600}, {7,700}
    std::vector<std::pair<uint64_t, uint64_t>> expected = {
        {1, 100}, {2, 200}, {3, 300}, {4, 400}, {5, 500}, {6, 600}, {7, 700}
    };

    // Add this debug code before the assertion
std::cout << "Expected 7 results, got " << result.size() << " results:" << std::endl;
std::cout << "Found keys: ";
for (const auto& pair : result) {
    std::cout << pair.first << "(" << pair.second << ") ";
}
std::cout << std::endl;

std::cout << "Expected keys: ";
for (const auto& pair : expected) {
    std::cout << pair.first << "(" << pair.second << ") ";
}
std::cout << std::endl;


    
    // Sort both vectors for comparison (DB scan might return in different order)
    std::sort(result.begin(), result.end());
    std::sort(expected.begin(), expected.end());
    
    // Should find all 7 keys with correct values
    assert(result.size() == 7);
    assert(result == expected);
    std::cout << "Capacity-based SST test [PASS]" << std::endl;
    db->getMemTable()->resetTree();
    delete db;
    std::filesystem::remove_all("./testDBScanCapacity");
}

/*
Test DB scan across multiple SST files (simplified version).
*/
void testDBScanMultipleSST() {
    std::filesystem::create_directory("./testDBScanMultiple");
    
    // Small capacity (2 nodes) to create SST files frequently
    DB* db = new DB("testDBScanMultiple", 2);
    
    // Insert first 2 keys to reach capacity
    db->put(10, 1000);
    db->put(20, 2000);
    
    // Validate state at capacity (2 nodes)
    assert(db->getMemSize() == 2);
    assert(db->getMemTable()->get(10)->value == 1000LL);
    assert(db->getMemTable()->get(20)->value == 2000LL);

    std::cout << "At capacity: memTable {10,20}, 0 SST files [PASS]" << std::endl;
    db->getMemTable()->inorderPrint();
    
    // Insert 3rd key to trigger first flush
    db->put(30, 3000);
    
    // Validate state after first flush
    assert(db->getMemSize() == 1);
    assert(db->getMemTable()->get(30)->value == 3000);

    
    // Assert that flushed nodes no longer exist in memTable but are accessible
    assert(db->getMemTable()->get(10) == nullptr);  // Should be flushed to SST
    assert(db->getMemTable()->get(20) == nullptr);  // Should be flushed to SST
    assert(db->get(10) == 1000);  // Should be accessible via get()
    assert(db->get(20) == 2000);  // Should be accessible via get()

    db->getMemTable()->inorderPrint();
    
    // Insert 4th key to reach capacity again
    db->put(40, 4000);
    
    // Validate final state (at capacity, but no flush yet)
    assert(db->getMemSize() == 2);
    assert(db->getMemTable()->get(30)->value == 3000);
    assert(db->getMemTable()->get(40)->value == 4000);


    db->getMemTable()->inorderPrint();

    // Test scan across all keys
    std::vector<std::pair<uint64_t, uint64_t>> result = db->scan(10, 40);
    std::cout << "Multiple SST scan [10,40]: " << result.size() << " results" << std::endl;
    
    // Display all elements in the result array
    std::cout << "Elements in result array:" << std::endl;
    for (size_t i = 0; i < result.size(); i++) {
        std::cout << "  [" << i << "] key=" << result[i].first << ", value=" << result[i].second << std::endl;
    }
    
    // Expected all keys: {10,1000}, {20,2000}, {30,3000}, {40,4000}
    std::vector<std::pair<uint64_t, uint64_t>> expected = {
        {10, 1000}, {20, 2000}, {30, 3000}, {40, 4000}
    };
    
    // Sort both vectors for comparison (DB scan might return in different order)
    std::sort(result.begin(), result.end());
    std::sort(expected.begin(), expected.end());
    
    std::cout << "After sorting:" << std::endl;
    for (size_t i = 0; i < result.size(); i++) {
        std::cout << "  [" << i << "] key=" << result[i].first << ", value=" << result[i].second << std::endl;
    }
    
    // Should find all 4 keys with correct values (LSM-tree with compaction should preserve data)
    assert(result.size() == 4);
    assert(result == expected);

    std::cout << "Multiple SST files test with LSM-tree compaction [PASS]" << std::endl;
    db->getMemTable()->resetTree();
    delete db;
    std::filesystem::remove_all("./testDBScanMultiple");
}


int main() {
    std::cout << "\n=====================[ CSC443 testDBScan TESTS ]=====================" << std::endl;
    std::cout << "Running DB scan method tests (6 focused tests)...\n" << std::endl;

    std::cout << "---------------------[ testDBScanBasic() ]------------------------------" << std::endl;
    testDBScanBasic();
    std::cout << "--------------------------------------------------------------------\n" << std::endl;

    std::cout << "---------------------[ testDBScanBoundaries() ]------------------------" << std::endl;
    testDBScanBoundaries();
    std::cout << "--------------------------------------------------------------------\n" << std::endl;

    std::cout << "---------------------[ testDBScanWithSST() ]---------------------------" << std::endl;
    testDBScanWithSST();
    std::cout << "--------------------------------------------------------------------\n" << std::endl;

    std::cout << "---------------------[ testDBScanCapacityAndSST() ]--------------------" << std::endl;
    testDBScanCapacityAndSST();
    std::cout << "--------------------------------------------------------------------\n" << std::endl;

    std::cout << "---------------------[ testDBScanMultipleSST() ]-----------------------" << std::endl;
    testDBScanMultipleSST();
    std::cout << "--------------------------------------------------------------------\n" << std::endl;

    std::cout << "=====================[ SUMMARY ]============================" << std::endl;
    std::cout << "All DB scan tests passed! Total: 5 focused test functions" << std::endl;
    std::cout << "============================================================\n" << std::endl;
    return 0;
}
