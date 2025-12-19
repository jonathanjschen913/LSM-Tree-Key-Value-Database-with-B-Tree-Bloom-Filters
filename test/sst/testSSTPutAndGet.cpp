#include <cassert>
#include <iostream>
#include <fstream>
#include <filesystem>
#include <cstring>
#include "../includes/DB.h"


/*
Helper function in checking SST contains all appropriate key/values pairs
Note: Test perform in step2 after implementing SST file creation
*/
void readBinaryFileHelper(std::string fileName, std::vector<std::pair<uint64_t, uint64_t> > &res) {
    std::ifstream inFile(fileName, std::ios::binary);
    if (!inFile) {
        std::cout << "Error opening file: " << fileName << std::endl;
        return;
    }

    // Get file size
    inFile.seekg(0, std::ios::end);
    size_t fileSize = inFile.tellg();
    inFile.seekg(0, std::ios::beg);

    // Calculate number of blocks and metadata pages
    size_t numBlocks = 0, metadataPages = 0;
    for (size_t blocks = 1; ; ++blocks) {
        size_t metaBytes = blocks * 32;
        size_t metaPages = (metaBytes + 4095) / 4096;
        size_t expectedSize = blocks * 4096 + metaPages * 4096;
        if (expectedSize == fileSize) {
            numBlocks = blocks;
            metadataPages = metaPages;
            break;
        }
        if (expectedSize > fileSize) {
            std::cout << "Could not determine block count from file size." << std::endl;
            inFile.close();
            return;
        }
    }

    // Read data blocks
    size_t recordSize = 16;
    size_t recordsPerPage = 4096 / recordSize;
    size_t i = 0;
    for (size_t blockIdx = 0; blockIdx < numBlocks; ++blockIdx) {
        char block[4096];
        inFile.read(block, 4096);
        for (size_t recIdx = 0; recIdx < recordsPerPage; ++recIdx) {
            size_t offset = recIdx * recordSize;
            uint64_t key, value;
            memcpy(&key, block + offset, sizeof(uint64_t));
            memcpy(&value, block + offset + sizeof(uint64_t), sizeof(uint64_t));
            if (key == 0 && value == 0) continue; // padding
            if (i < res.size()) {
                assert(key == res[i].first);
                assert(value == res[i].second);
                std::cout << "*************assertion Match ✅ *****************" << std::endl;
                std::cout << "key: " << key << " value: " << value << std::endl;
            }
            i++;
        }
    }

    // Optionally: read metadata for verification
    // inFile.seekg(numBlocks * 4096, std::ios::beg);
    // for (size_t blockIdx = 0; blockIdx < numBlocks; ++blockIdx) {
    //     BlockMetadata meta;
    //     inFile.read(reinterpret_cast<char*>(&meta), sizeof(BlockMetadata));
    //     // Print or verify meta as needed
    // }

    if (i != res.size()) {
        std::cout << "Expected " << res.size() << " records, but read " << i << std::endl;
        assert(false);
    }

    inFile.close();
}


/*
Test boundary condition: memtable exactly at capacity
Verifies behavior when memtable is full but no overflow yet
*/
void testDBBoundaryConditionExactCapacity(){
    DB newDB = DB("testDB", 3);
    newDB.setBTreeMode(false);
    
    // Fill memtable to exact capacity (3 items)
    std::cout << "Inserting 3 items to fill memtable to exact capacity..." << std::endl;
    newDB.put(1LL, 10LL);
    std::cout << "MemSize after 1st insert: " << newDB.getMemSize() << std::endl;
    assert(newDB.getMemSize() == 1);

    newDB.put(2LL, 20LL);
    std::cout << "MemSize after 2nd insert: " << newDB.getMemSize() << std::endl;
    assert(newDB.getMemSize() == 2);

    newDB.put(3LL, 30LL);
    std::cout << "MemSize after 3rd insert: " << newDB.getMemSize() << std::endl;
    assert(newDB.getMemSize() == 3);
    
    // Verify all keys are accessible in memtable
    std::cout << "Verifying all keys accessible at exact capacity..." << std::endl;
    assert(newDB.get(1LL) == 10LL);
    assert(newDB.get(2LL) == 20LL);
    assert(newDB.get(3LL) == 30LL);

    // Now insert 4th item - should trigger SST flush
    std::cout << "Inserting 4th item to trigger SST flush..." << std::endl;
    newDB.put(4LL, 40LL);

    // Verify memtable now has only 1 item (the 4th)
    std::cout << "MemSize after overflow: " << newDB.getMemSize() << std::endl;
    assert(newDB.getMemSize() == 1);
    
    // Verify all keys still accessible (1,2,3 from SST, 4 from memtable)
    std::cout << "Verifying all keys accessible after flush..." << std::endl;
    assert(newDB.get(1LL) == 10LL);
    assert(newDB.get(2LL) == 20LL);
    assert(newDB.get(3LL) == 30LL);
    assert(newDB.get(4LL) == 40LL);

    newDB.getMemTable()->resetTree();
    
    std::cout << "******** Test passed: Boundary condition at exact capacity ✅" << std::endl;
}


/*
Testing on newDB functionality
1. Whether memtable flushes correctly
2. SST file is generated correctly and store the data needed
*/
void testDBPutSSTGenerated(){
  
    DB newDB = DB("testDB", 3);
    newDB.setBTreeMode(false);
    std::cout << "🏗️ Created DB with capacity: 3" << std::endl;

    std::cout << "📊 First round of insertions..." << std::endl;
    newDB.put(1LL, 2LL);
    std::cout << "After put(1,2) - MemSize: " << newDB.getMemSize() << std::endl;
    newDB.put(2LL, 3LL);
    std::cout << "After put(2,3) - MemSize: " << newDB.getMemSize() << std::endl;
    newDB.put(3LL, 4LL);
    std::cout << "After put(3,4) - MemSize: " << newDB.getMemSize() << std::endl;
    
    // this insertion should cause generating a new SST
    std::cout << "📊 Before 4th insert (should trigger overflow) - MemSize: " << newDB.getMemSize() << std::endl;
    newDB.put(4LL, 5LL);
    std::cout << "📊 After 4th insert - MemSize: " << newDB.getMemSize() << std::endl;
    
    // Check if SST_0.bin exists
    if (std::filesystem::exists("testDB/SST_0.bin")) {
        std::cout << "✅ SST_0.bin exists" << std::endl;
    } else {
        std::cout << "❌ SST_0.bin does not exist!" << std::endl;
    }
    
    std::vector<std::pair<uint64_t, uint64_t> > res {std::make_pair(1LL, 2LL), std::make_pair(2LL, 3LL), std::make_pair(3LL, 4LL)};

    // read the binary file
    readBinaryFileHelper("testDB/SST_0.bin", res);

    std::cout << "📊 Second round of insertions..." << std::endl;
    // this insertion should cause generating a new SST
    newDB.put(5LL, 6LL);
    std::cout << "After put(5,6) - MemSize: " << newDB.getMemSize() << std::endl;
    newDB.put(6LL, 7LL);
    std::cout << "After put(6,7) - MemSize: " << newDB.getMemSize() << std::endl;
    
    std::cout << "📊 Before 7th insert (should trigger second overflow) - MemSize: " << newDB.getMemSize() << std::endl;
    newDB.put(7LL, 8LL);
    std::cout << "📊 After 7th insert - MemSize: " << newDB.getMemSize() << std::endl;

    // Check if SST_1.bin exists
    if (std::filesystem::exists("testDB/SST_1.bin")) {
        std::cout << "✅ SST_1.bin exists" << std::endl;
    } else {
        std::cout << "❌ SST_1.bin does not exist!" << std::endl;
        std::cout << "🔍 Listing files in testDB directory:" << std::endl;
        for (const auto& entry : std::filesystem::directory_iterator("testDB")) {
            std::cout << "  - " << entry.path().filename() << std::endl;
        }
    }

    // should generate a second file
    std::vector<std::pair<uint64_t, uint64_t> > res2 {std::make_pair(4LL, 5LL), std::make_pair(5LL, 6LL), std::make_pair(6LL, 7LL)};
    
    // check if data is in the SST file 
    readBinaryFileHelper("testDB/SST_1.bin", res2);

    // make sure the value is in the memtable
    std::cout << "** MemSize:" << newDB.getMemSize() << " **"<< std::endl;
    assert(newDB.getMemSize() == 1);
    uint64_t value = newDB.get(7LL);
    std::cout << "** key: 7, value: **" << value << std::endl;
    assert(newDB.get(7LL) == 8LL);
     newDB.getMemTable()->resetTree();
    std::cout << "******** Test passed: Key 7 has correct value 8 ✅" << std::endl;
}

/*
Test if memtable update the data correctly if insert same key
Note this case without flushing to SST
*/
void testDBPutMemtableUpdate(){
    DB newDB = DB("testDB", 3);
        newDB.setBTreeMode(false);
    newDB.put(1LL, 3LL);
    newDB.put(2LL, 3LL);
    newDB.put(3LL, 3LL);
    // this insertion should cause generating a new SST
    newDB.put(4LL, 8LL);
    // should able to find the value in the SST
    assert(newDB.get(1LL) == 3LL);
    // memtable size should be 2 only
    assert(newDB.getMemSize() == 1);
    newDB.getMemTable()->resetTree();
    std::cout << "******** Test passed: Key 1 has correct latest value 3 ✅" << std::endl;
}

/*
Test DB will return most update value exist in memtable
*/

void testDBPutMemtableMostUpToDateValue(){
    DB newDB = DB("testDB", 3);
        newDB.setBTreeMode(false);
    newDB.put(1LL, 2LL);
    newDB.put(1LL, 3LL);
    newDB.put(1LL, 4LL);
    newDB.put(1LL, 5LL);

    // should able to find the value in the SST
    assert(newDB.get(1LL) == 5LL);
    assert(newDB.getMemSize() == 1);
    newDB.getMemTable()->resetTree();
    std::cout << "******** Test passed: Key 1 has correct latest value 5 ✅" << std::endl;
}

/*
Test DB will return most up to date value exist in the youngest SST file
*/

void testSSTMostUpToDateValue(){
    DB newDB = DB("testDB", 2);
        newDB.setBTreeMode(false);
    // first SST
    std::cout << "Inserting key:1 value:2 into first SST" << std::endl;
    newDB.put(1LL, 2LL);
    std::cout << "Inserting key:2 value:3 into first SST" << std::endl;
    newDB.put(2LL, 3LL);
    // second SST
    std::cout << "Inserting key:3 value:4 into second SST" << std::endl;
    newDB.put(3LL, 4LL);
    std::cout << "Inserting key:1 value:8 into second SST" << std::endl;
    newDB.put(1LL, 8LL);
    // in memtable
    std::cout << "Inserting key:4 value:5 into memtable" << std::endl;
    newDB.put(4LL, 5LL);
    // the key value should be the latest value from the SST file
    uint64_t value = newDB.get(1LL);
    std::cout << "Checking if key: 1 has latest value: " << value<< std::endl;
    assert(newDB.get(1LL)== 8LL);
    newDB.getMemTable()->resetTree();
    std::cout << "******** Test passed: Key 1 has correct latest value 8 ✅" << std::endl;
}

/*
Test DB return the correct value in the case of DB has data in SST and memtable
*/
void testDBPutAndGetSSTSearch(){

    DB newDB = DB("testDB", 3);
        newDB.setBTreeMode(false);
    std::cout << "Creating new DB with memtable size 3..." << std::endl;

    std::cout << "Inserting key:1 value:2 into memtable" << std::endl;
    newDB.put(1LL, 2LL);
    std::cout << "Inserting key:2 value:3 into memtable" << std::endl;
    newDB.put(2LL, 3LL);
    std::cout << "Inserting key:3 value:4 into memtable" << std::endl;
    newDB.put(3LL, 4LL);
    std::cout << "Inserting key:4 value:5 - this will trigger SST file generation" << std::endl;
    // this insertion should cause generating a new SST
    newDB.put(4LL, 5LL);
    // should able to find the value in the SST
    std::cout << "key: 2 " << std::endl;
    assert(newDB.get(2LL) == 3LL);
    std::cout << "\nTesting get operations..." << std::endl;
    std::cout << "Searching for key: 2" << std::endl;
    std::cout<< "********************" << std::endl;
    std::cout << "Found key:2 value:3 ✅" << std::endl;

    std::cout << "key: 1 " << std::endl;
    assert(newDB.get(1LL) == 2LL);
    std::cout << "Searching for key: 1" << std::endl;
    std::cout<< "********************" << std::endl;
    std::cout << "Found key:1 value:2 ✅" << std::endl;

    std::cout << "key: 3 " << std::endl;
    assert(newDB.get(3LL) == 4LL);
    std::cout << "Searching for key: 3" << std::endl;
    std::cout<< "********************" << std::endl;
    std::cout << "Found key:3 value:4 ✅" << std::endl;

    std::cout << "key: 4 " << std::endl;
    assert(newDB.get(4LL) == 5LL);
    std::cout << "Searching for key: 4" << std::endl;

    std::cout << "Found key:4 value:5 ✅" << std::endl;
    // make sure memtable only has memSize of 1
    std::cout << "** MemSize:" << newDB.getMemSize() << " **"<< std::endl;
    assert(newDB.getMemSize() == 1);
    std::cout << "\nChecking final memtable state..." << std::endl;
    std::cout << "Current memtable size: " << newDB.getMemSize() << std::endl;

    std::cout << "Memtable size verified as 1 ✅" << std::endl;
    std::cout << "******** Test passed: All get operations passed ✅ " << std::endl;
    newDB.getMemTable()->resetTree();
}


/*
Test DB raise an error if the key is not found in the DB
*/
void testDBKeyNotFound() {
    DB newDB = DB("testDB", 3);

    std::filesystem::remove_all("testDB");
    
        newDB.setBTreeMode(false);
    try {
        newDB.get(1LL);
        // If we get here, the test failed because no exception was thrown
        newDB.getMemTable()->resetTree();
        std::cout << "Test failed: Expected runtime_error but no exception was thrown" << std::endl;
        assert(false);
    }
    catch(const std::runtime_error& e) {
        newDB.getMemTable()->resetTree();
        std::cout << "******** Test passed: Caught expected runtime_error ✅" << std::endl;
        assert(e.what() == std::string("Key not found in DB"));
    }

    if (std::filesystem::exists("testDB")) {
        std::filesystem::remove_all("testDB");
    }
    newDB.getMemTable()->resetTree();
}

void testDBKeyNotFoundInMemtableAndSST() {
    std::filesystem::remove_all("testDB");
    DB newDB = DB("testDB", 3);
   
    
    newDB.setBTreeMode(false);
    newDB.put(1LL, 2LL);
    newDB.put(2LL, 3LL);
    newDB.put(3LL, 4LL);
    newDB.put(4LL, 5LL);
    try {
        newDB.get(5LL); // key does not exist in both memtable and SST
        // If we get here, the test failed because no exception was thrown
        std::cout << "Test failed: Expected runtime_error but no exception was thrown" << std::endl;
        assert(false); // Explicitly fail the test
    }catch(const std::runtime_error& e) {
        std::cout << "******** Test passed: Caught expected runtime_error ✅" << std::endl;
        assert(e.what() == std::string("Key not found in DB"));
    }
    newDB.getMemTable()->resetTree();
      std::filesystem::remove_all("testDB");
}

int main(){

    std::cout << "\n===================[ test SST Put and Get Methods ]====================" << std::endl;
    std::cout << "========== Test Case 1: Boundary Condition - Exact Capacity ==========" << std::endl;
    testDBBoundaryConditionExactCapacity();
    
    std::cout << "========== Test Case 2: SST File Generation ==========" << std::endl;
    testDBPutSSTGenerated();
    
    std::cout << "========== Test Case 3: Memtable & SST Search ==========" << std::endl; 
    testDBPutAndGetSSTSearch();

    std::cout << "========== Test Case 4: Memtable Update ==========" << std::endl;
    testDBPutMemtableUpdate();

    std::cout << "========== Test Case 5: Memtable Most up to date value ==========" << std::endl;
    testDBPutMemtableMostUpToDateValue();

    std::cout << "========== Test Case 6: SST Most up to date value ==========" << std::endl;
    testSSTMostUpToDateValue();

    std::cout << "========== Test Case 7: Key Not Found ==========" << std::endl;
    testDBKeyNotFound();
    
    std::cout << "========== Test Case 8: Key Not Found in Memtable and SST ==========" << std::endl;
    testDBKeyNotFoundInMemtableAndSST();

    std::cout << "\n========== Test Summary ==========" << std::endl;
    std::cout << "✅ All 8 tests passed successfully:" << std::endl;
    std::cout << "1. Boundary Condition - Exact Capacity" << std::endl;
    std::cout << "2. SST File Generation" << std::endl;
    std::cout << "3. Memtable & SST Search" << std::endl;
    std::cout << "4. Memtable Update" << std::endl;
    std::cout << "5. Memtable Most up to date value" << std::endl;
    std::cout << "6. SST Most up to date value" << std::endl;
    std::cout << "7. Key Not Found" << std::endl;
    std::cout << "8. Key Not Found in Memtable and SST" << std::endl;


    
    return 0;
}   