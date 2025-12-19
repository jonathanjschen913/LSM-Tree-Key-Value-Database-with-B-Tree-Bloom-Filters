#include <cassert>
#include <iostream>
#include <fstream>
#include <filesystem>
#include <vector>
#include <random>
#include <algorithm>
#include "../includes/global.h"
#include "../includes/DB.h"


const size_t MEMTABLE_SIZE = 1000; // 1 byte for existence + 8 bytes for value

/*
Helper function to check if a file containing a specific word exists in a directory.
*/
void checkIfFileContainLevel(const std::string& dirPath, const std::string& word) {
   // Iterate through files in the directory
    bool found = false;
    for (const auto& entry : std::filesystem::directory_iterator(dirPath)) {
        const std::string fileName = entry.path().filename().string();
        if (fileName.find(word) != std::string::npos) {
            found = true;
            break;
        }
    }

    // Assert that at least one file containing the word exists
    assert(found && "No SST file found for the specified level.");
    if (found) {
        std::cout << "✓ SST file found for level: " << word << std::endl;
    }
}


/*
Test case to verify that the oldest SST file is evicted from the last level when max size is exceeded.
*/
void testLastLevelEviction() {
    std::filesystem::remove_all("./TestEviction");
    DB db("TestEviction", MEMTABLE_SIZE);
    db.setSSTMaxLevels(3); // Only 3 levels: 0, 1, 2
    
    // Fill level 0: 1000 keys
    for (int i = 0; i < 1000; i++) db.put(i, i * 10);
    db.put(1000, 10000); // Trigger flush
    
    // Fill level 1: 2000 more keys  
    for (int i = 1001; i < 3001; i++) db.put(i, i * 10);
    db.put(3001, 30010); // Trigger compaction to level 1
    
    // Fill level 2: 4000 more keys
    for (int i = 3002; i < 7002; i++) db.put(i, i * 10);
    db.put(7002, 70020); // Trigger compaction to level 2
    
    // Force eviction: add more data
    for (int i = 7003; i < 9003; i++) db.put(i, i * 10);
    
    // Verify oldest data evicted
    try {
        db.get(0);
        assert(false && "Key should have been evicted");
    } catch (...) {
        std::cout << "✓ Oldest data evicted from last level" << std::endl;
    }
    std::filesystem::remove_all("./TestEviction");
}
/*
Test case for DB compaction across multiple levels.
*/
void testMultiLevelCompaction() {
        std::filesystem::remove_all("./TestMultiLevel");
    DB db("TestMultiLevel", MEMTABLE_SIZE);
    db.setSSTMaxLevels(3);
    
    // Create level 0 file
    for (int i = 0; i < 1001; i++) db.put(i, i);
    checkIfFileContainLevel("./TestMultiLevel", "0.bin");
    
    // Trigger level 0->1 compaction
    for (int i = 1001; i < 2002; i++) db.put(i, i);
    checkIfFileContainLevel("./TestMultiLevel", "1.bin");
    
    // Trigger level 1->2 compaction  
    for (int i = 2002; i < 4003; i++) db.put(i, i);
    checkIfFileContainLevel("./TestMultiLevel", "2.bin");
       std::filesystem::remove_all("./TestMultiLevel");
}

/*
Test case to verify that key overwrites during compaction retain the newest value.
*/
void testKeyOverwriteDuringCompaction() {

       // first, clean up any existing test directory
    std::filesystem::remove_all("./TestOverwrite");
    DB db("TestOverwrite", MEMTABLE_SIZE);
    db.setSSTMaxLevels(2);
    
    // Insert 2000 keys
    for (int i = 0; i < 2000; i++) db.put(i, i);
    
    // Overwrite with new values
    for (int i = 0; i < 2000; i++) db.put(i, i * 100);
    
    // Verify newest values survive
    assert(db.get(500) == 50000);
    std::filesystem::remove_all("./TestOverwrite");
    std::cout << "✓ Key overwrite works during compaction" << std::endl;
}

/*
Test that compaction correctly handles duplicate keys across levels.
*/
void testCompactionWithDuplicateKeys() {
    std::cout << "Testing compaction with duplicate keys across levels..." << std::endl;
    std::filesystem::remove_all("./TestDuplicates");
    DB db("TestDuplicates", MEMTABLE_SIZE);
    db.setSSTMaxLevels(3);
    
    // Insert keys in level 0
    for (int i = 0; i < 1000; i++) db.put(i, i);
    db.put(1000, 1000); // Flush to SST
    
    // Insert same keys with different values in level 1
    for (int i = 0; i < 1000; i++) db.put(i, i * 10);
    db.put(1001, 1001); // Trigger compaction
    
    // Verify newer values win during compaction
    std::cout << "Newer values win during compaction merge "<< std::to_string(db.get(500)) << std::endl;
    assert(db.get(500) == 5000); // Should be i*10, not i
    std::cout << "✓ Newer values survive compaction merge" << std::endl;
    std::filesystem::remove_all("./TestDuplicates");
}

/*
Test that a single oversized file is promoted to the next level without merging.
*/
void testSingleFilePromotion() {
    std::cout << "Testing single file promotion to next level..." << std::endl;
    std::filesystem::remove_all("./TestPromotion");
    DB db("TestPromotion", MEMTABLE_SIZE);
    db.setSSTMaxLevels(3);
    
    // Create oversized single file at level 0
    for (int i = 0; i < 2000; i++) db.put(i, i); // 2x memtable size
    
    // trigger 1 more time to promote
    db.put(2000, 2000);
    // Should promote single file to level 1 (no merge needed)
    checkIfFileContainLevel("./TestPromotion", "1.bin");
    std::cout << "✓ Single oversized file promoted correctly" << std::endl;
    std::filesystem::remove_all("./TestPromotion");
   
}

/*
Test that compaction stops when a level is balanced (under threshold).
*/
void testCompactionStopsAtBalancedLevel() {
    std::cout << "Testing compaction stops when level is balanced..." << std::endl;
    std::filesystem::remove_all("./TestBalance");
    DB db("TestBalance", MEMTABLE_SIZE);
    db.setSSTMaxLevels(4);
    
    // Fill level 0 with exactly 1 file (under threshold)
    for (int i = 0; i < 1000; i++) db.put(i, i);
    db.put(1000, 1000); // Creates 1 file at level 0
    
    // Add one more key - should not trigger compaction
    db.put(1001, 1001);
    
    // Level 0 should still have files (no compaction needed)
    checkIfFileContainLevel("./TestBalance", "0.bin");
    std::cout << "✓ Compaction stops at balanced level" << std::endl;
    std::filesystem::remove_all("./TestBalance");
}

/*
Test cascading compaction through all levels.
*/
void testCascadingCompaction() {
    std::cout << "Testing cascading compaction through all levels..." << std::endl;
    std::filesystem::remove_all("./TestCascade");
    DB db("TestCascade", MEMTABLE_SIZE);
    db.setSSTMaxLevels(4);

    // level 0 - 1000
    // level 1 - 2000
    // level 2 - 4000
    // level 3 - 8000
    
    // Fill all levels to trigger cascade
    for (int i = 0; i < 8000; i++) db.put(i, i); // Instead of 8000
    db.put(8000, 8000); // Trigger cascade compaction
    // Should have files at multiple levels
    checkIfFileContainLevel("./TestCascade", "3.bin");
    std::cout << "✓ Cascading compaction works through all levels" << std::endl;
    std::filesystem::remove_all("./TestCascade");
 
}

/*
Test that compaction preserves key order across SST files.
*/
void testCompactionPreservesOrder() {
    std::cout << "Testing compaction preserves key order..." << std::endl;
    std::filesystem::remove_all("./TestOrder");
    DB db("TestOrder", MEMTABLE_SIZE);
    db.setSSTMaxLevels(2);
    
    // Insert keys in random order to create multiple SSTs
    for (int i = 999; i >= 0; i--) db.put(i, i); // Reverse order
    for (int i = 1000; i < 2000; i++) db.put(i, i); // Forward order
    
    // Scan should return keys in sorted order
    auto result = db.scan(0, 1999);
    for (size_t i = 1; i < result.size(); i++) {
        assert(result[i-1].first < result[i].first);
    }
    std::cout << "✓ Compaction preserves key order" << std::endl;
    std::filesystem::remove_all("./TestOrder");
}



/*
Multi-Level Compaction: Tests compaction cascades through levels 0→1→2
*/
void testDBCompaction() {
    std::string directory = "./DBCompaction";
    // first, clean up any existing test directory
    std::filesystem::remove_all(directory);
    DB db("DBCompaction", MEMTABLE_SIZE);
    db.setBTreeMode(true);


    // first insert 1000 keys to create 1 SST file
    for (uint64_t i = 1; i <= 1000; ++i) {

        db.put(i, i * 10);
    }
    db.put(1001, 10010); // trigger flush

    // check if there exist a file in level 0 by checking the directory path 

    
    // check if level 0 file exist
    checkIfFileContainLevel(directory, "0.bin");

    // next insert another 1000 keys to create another SST file
    for (uint64_t i = 1002; i <= 2001; ++i) {
        db.put(i, i * 10);
    }

    db.put(2002, 20020); // trigger flush
    // now we should only have 1 file in level 1 after compaction
    checkIfFileContainLevel(directory, "1.bin");

    // insert 1000 more keys to create another SST file at level 0
    for (uint64_t i = 2003; i <= 3002; ++i) {
        db.put(i, i * 10);
    }
    db.put(3003, 30030); // trigger flush
    // now we should have 2 files in level 1 after compaction
    checkIfFileContainLevel(directory, "0.bin");
    checkIfFileContainLevel(directory, "1.bin");


    // now, insert another 1000 keys to create another SST file, should compact to level 2
    for (uint64_t i = 3004; i <= 4003; ++i) {
        db.put(i, i * 10);
    }
    db.put(4004, 40040); // trigger flush

    // now we should have a file in level 2 after compaction
    checkIfFileContainLevel(directory, "2.bin");
}


/*
Test that merging SST files removes tombstone entries.
*/
void testMergeRemovesTombstones() {
    std::filesystem::remove_all("./testMergeTombstones");
    DB db("testMergeTombstones", 1000);
    db.setSSTMaxLevels(6); // Set max levels
    
    // Create first SST with data
    for (int i = 0; i < 1001; i++) {
        db.put(i, i * 10);
    }
    
    // Create second SST with deletions
    db.remove(100);
    db.remove(200);
    db.remove(300);
    for (int i = 1001; i < 2002; i++) {
        db.put(i, i * 10); // Fill to trigger flush
    }
    
    // Trigger compaction to merge SSTs
    for (int i = 2002; i < 3003; i++) {
        db.put(i, i * 10);
    }

    std::cout << "Verifying tombstones are removed after merge... 4" << std::endl;
    // Find all SST files in the directory
    // Verify deleted keys are gone after merge
    std::cout << "Verifying tombstones are removed after merge..." << std::endl;
   try {
    std::cout << "Verifying tombstones are removed after merge... 1" << std::endl;
    uint64_t value = db.get(100);
    std::cout << "ERROR: Key 100 still exists with value " << value << " (should be deleted)" << std::endl;
    assert(false); // Test should fail here
} catch (const std::exception& e) {
    std::cout << "SUCCESS: Key 100 correctly deleted - " << e.what() << std::endl;
}
    
   try {
    uint64_t value = db.get(200);
    std::cout << "ERROR: Key 200 still exists with value " << value << " (should be deleted)" << std::endl;
    assert(false);
} catch (const std::exception& e) {
    std::cout << "SUCCESS: Key 200 correctly deleted - " << e.what() << std::endl;
}

try {
    uint64_t value = db.get(300);
    std::cout << "ERROR: Key 300 still exists with value " << value << " (should be deleted)" << std::endl;
    assert(false);
} catch (const std::exception& e) {
    std::cout << "SUCCESS: Key 300 correctly deleted - " << e.what() << std::endl;
}
    
    // Verify other keys still exist
    std::cout<<"Verifying tombstones are removed after merge... 99" << std::endl;
    assert(db.get(99) == 990);

    std::cout<<"Verifying tombstones are removed after merge... 1010" << std::endl;
    assert(db.get(101) == 1010);

    // Verify other keys still exist
    std::cout<<"Verifying tombstones are removed after merge... 500" << std::endl;
    assert(db.get(500) == 5000);
    
    // Verify scan excludes tombstones
    auto result = db.scan(99, 301);
    for (const auto& pair : result) {
        assert(pair.first != 100);
        assert(pair.first != 200);
        assert(pair.first != 300);
    }
    
    std::filesystem::remove_all("./testMergeTombstones");
    std::cout << "✅ Merge removes tombstones test passed!" << std::endl;
}


/*
Test that removing a key before flush deletes it from the SST.
*/
void testRemoveBeforeFlush() {
    std::filesystem::remove_all("./TestRemoveBeforeFlush");
    DB db("TestRemoveBeforeFlush", 1000);

    // Insert and remove before flush
    db.put(123, 456);
    db.remove(123);
    db.put(1000, 10000); // Trigger flush

    try {
        db.get(123);
        assert(false && "Key 123 should have been deleted before flush");
    } catch (...) {
        std::cout << "✓ Remove before flush works" << std::endl;
    }
    std::filesystem::remove_all("./TestRemoveBeforeFlush");
}

/*
Test that removing a key after flush deletes it from the next SST.
*/
void testRemoveAfterFlush() {
    std::filesystem::remove_all("./TestRemoveAfterFlush");
    DB db("TestRemoveAfterFlush", 1000);

    // Insert and flush
    db.put(321, 654);
    db.put(1000, 10000); // Trigger flush

    // Remove after flush
    db.remove(321);
    db.put(2000, 20000); // Trigger next flush

    try {
        db.get(321);
        assert(false && "Key 321 should have been deleted after flush");
    } catch (...) {
        std::cout << "✓ Remove after flush works" << std::endl;
    }
    std::filesystem::remove_all("./TestRemoveAfterFlush");
}

/*
Test that removing multiple keys and scanning excludes them.
*/
void testRemoveMultipleAndScan() {
    std::filesystem::remove_all("./TestRemoveMultipleAndScan");
    DB db("TestRemoveMultipleAndScan", 1000);

    // Insert keys
    for (int i = 0; i < 1000; i++) db.put(i, i * 10);
    db.put(1000, 10000); // Trigger flush

    // Remove some keys
    db.remove(100);
    db.remove(200);
    db.remove(300);

    db.put(2000, 20000); // Trigger next flush

    // Scan should not include removed keys
    auto result = db.scan(99, 301);
    for (const auto& pair : result) {
        assert(pair.first != 100);
        assert(pair.first != 200);
        assert(pair.first != 300);
    }
    std::cout << "✓ Remove multiple keys and scan works" << std::endl;
    std::filesystem::remove_all("./TestRemoveMultipleAndScan");
}


// TODO: test case to see if last level compaction removes oldest file

int main() {
    testLastLevelEviction();
    testMultiLevelCompaction(); 
    testKeyOverwriteDuringCompaction();
    testCompactionWithDuplicateKeys();
    testSingleFilePromotion();
    testDBCompaction();
    testCompactionStopsAtBalancedLevel();
    testCascadingCompaction();
    testCompactionPreservesOrder();
    testMergeRemovesTombstones();
    testRemoveBeforeFlush();
    testRemoveAfterFlush();
    testRemoveMultipleAndScan();
    
    std::cout << "All compaction tests passed!" << std::endl;
    return 0;
}
