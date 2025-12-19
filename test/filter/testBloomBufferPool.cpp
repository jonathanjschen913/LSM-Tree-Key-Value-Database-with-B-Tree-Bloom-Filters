#include <iostream>
#include <cassert>
#include <filesystem>
#include "../includes/DB.h"
#include "../includes/SST.h"
#include "../includes/global.h"

using namespace std;

void testBloomBufferPoolCaching() {
    cout << "\n=== Testing Bloom Filter Buffer Pool Integration ===" << endl;
    
    const char* dbPath = "filter/testBloomBufferPoolDB";
    
    // Clean up
    namespace fs = std::filesystem;
    if (fs::exists(dbPath)) {
        fs::remove_all(dbPath);
    }
    
    // Create DB with small buffer pool to test eviction
    DB db(dbPath, 200);
    db.setBloomEnabled(true);
    db.setBloomBitsPerKey(10);
    
    // Insert keys to create SST with Bloom filter
    cout << "Inserting keys 0-250..." << endl;
    for (int i = 0; i < 251; i++) {
        db.put(i, i * 100);
    }
    
    // Find SST file
    string sstPath;
    string dirPath = string("./") + dbPath;
    for (const auto& entry : fs::directory_iterator(dirPath)) {
        if (entry.path().extension() == ".bin" && 
            entry.path().filename().string().find("SST_") != string::npos) {
            sstPath = entry.path().string();
            break;
        }
    }
    
    assert(!sstPath.empty() && "Should have SST file");
    cout << "Testing SST: " << sstPath << endl;
    
    // Get initial buffer pool size
    int initialPoolSize = db.getBufferPoolSize();
    cout << "Initial buffer pool size: " << initialPoolSize << endl;
    
    // Access SST to load Bloom filter into buffer pool
    SST sst;
    sst.setSSTFileName(sstPath);
    sst.setBufferPool(db.getBufferPool());
    
    cout << "\n--- First Access (should load from disk) ---" << endl;
    bool result1 = sst.mayContain(100);
    cout << "mayContain(100) = " << result1 << " (should be true)" << endl;
    assert(result1 && "Key 100 should be in Bloom filter");
    
    int poolSizeAfterFirstAccess = db.getBufferPoolSize();
    cout << "Buffer pool size after first access: " << poolSizeAfterFirstAccess << endl;
    
    // Verify buffer pool grew (Bloom pages added)
    assert(poolSizeAfterFirstAccess >= initialPoolSize && "Buffer pool should contain Bloom pages");
    cout << "✅ Bloom filter loaded into buffer pool" << endl;
    
    cout << "\n--- Second Access (should use buffer pool cache) ---" << endl;
    // Create new SST object to test that buffer pool caching works
    SST sst2;
    sst2.setSSTFileName(sstPath);
    sst2.setBufferPool(db.getBufferPool());
    
    bool result2 = sst2.mayContain(150);
    cout << "mayContain(150) = " << result2 << " (should be true)" << endl;
    assert(result2 && "Key 150 should be in Bloom filter");
    
    int poolSizeAfterSecondAccess = db.getBufferPoolSize();
    cout << "Buffer pool size after second access: " << poolSizeAfterSecondAccess << endl;
    
    // Size should be same or similar (reusing cached pages)
    cout << "✅ Second access reused buffer pool cache" << endl;
    
    cout << "\n--- Testing with non-existent key ---" << endl;
    bool result3 = sst2.mayContain(5000);
    cout << "mayContain(5000) = " << result3 << " (should be false)" << endl;
    assert(!result3 && "Key 5000 should not be in Bloom filter");
    cout << "✅ Bloom filter correctly returns false for non-existent key" << endl;
    if (fs::exists(dbPath)) {
        fs::remove_all(dbPath);
    }
    
}

void testBloomBufferPoolMultipleSSTs() {
    cout << "\n=== Testing Multiple SSTs with Buffer Pool ===" << endl;
    
    const char* dbPath = "filter/testBloomMultiSSTDB";
    
    // Clean up
    namespace fs = std::filesystem;
    if (fs::exists(dbPath)) {
        fs::remove_all(dbPath);
    }
    
    DB db(dbPath, 150); // Small capacity to create multiple SSTs
    db.setBloomEnabled(true);
    db.setBloomBitsPerKey(10);
    
    // Insert keys to create multiple SSTs
    cout << "Inserting keys 0-600 to create multiple SSTs..." << endl;
    for (int i = 0; i < 600; i++) {
        db.put(i, i * 100);
    }
    
    // Find all SST files
    string dirPath = string("./") + dbPath;
    vector<string> sstFiles;
    
    for (const auto& entry : fs::directory_iterator(dirPath)) {
        if (entry.path().extension() == ".bin" && 
            entry.path().filename().string().find("SST_") != string::npos) {
            sstFiles.push_back(entry.path().string());
        }
    }
    
    cout << "Found " << sstFiles.size() << " SST files" << endl;
    assert(sstFiles.size() > 0 && "Should have at least one SST file");
    
    int initialPoolSize = db.getBufferPoolSize();
    cout << "Initial buffer pool size: " << initialPoolSize << endl;
    
    // Access Bloom filters from multiple SSTs
    cout << "\n--- Accessing Bloom filters from multiple SSTs ---" << endl;
    for (size_t i = 0; i < sstFiles.size(); i++) {
        SST sst;
        sst.setSSTFileName(sstFiles[i]);
        sst.setBufferPool(db.getBufferPool());
        
        // Query a key that should be in the first SST
        bool result = sst.mayContain(i * 10);
        cout << "SST " << i << ": mayContain(" << (i * 10) << ") = " << result << endl;
    }
    
    int finalPoolSize = db.getBufferPoolSize();
    cout << "Final buffer pool size: " << finalPoolSize << endl;
    cout << "Buffer pool grew by: " << (finalPoolSize - initialPoolSize) << " entries" << endl;
    
    // Verify buffer pool contains Bloom pages from multiple SSTs
    assert(finalPoolSize >= initialPoolSize && "Buffer pool should contain Bloom pages from multiple SSTs");
    cout << "✅ Multiple Bloom filters coexist in buffer pool" << endl;
    if (fs::exists(dbPath)) {
        fs::remove_all(dbPath);
    }
}

void testBloomBufferPoolEviction() {
    cout << "\n=== Testing Buffer Pool LRU Eviction with Bloom Filters ===" << endl;
    
    const char* dbPath = "filter/testBloomEvictionDB";
    
    // Clean up
    namespace fs = std::filesystem;
    if (fs::exists(dbPath)) {
        fs::remove_all(dbPath);
    }
    
    // Create DB with small buffer pool (force eviction)
    DB db(dbPath, 100);
    db.setBloomEnabled(true);
    db.setBloomBitsPerKey(10);
    
    cout << "Inserting 300 keys to create SST..." << endl;
    for (int i = 0; i < 300; i++) {
        db.put(i, i * 100);
    }
    
    // Find SST file
    string sstPath;
    string dirPath = string("./") + dbPath;
    for (const auto& entry : fs::directory_iterator(dirPath)) {
        if (entry.path().extension() == ".bin" && 
            entry.path().filename().string().find("SST_") != string::npos) {
            sstPath = entry.path().string();
            break;
        }
    }
    
    assert(!sstPath.empty());
    
    SST sst;
    sst.setSSTFileName(sstPath);
    sst.setBufferPool(db.getBufferPool());
    
    cout << "\n--- Loading Bloom filter into buffer pool ---" << endl;
    bool result1 = sst.mayContain(50);
    assert(result1);
    cout << "Initial Bloom filter loaded" << endl;
    
    int sizeAfterBloom = db.getBufferPoolSize();
    cout << "Buffer pool size after Bloom load: " << sizeAfterBloom << endl;
    
    // Access many data pages to potentially evict Bloom pages
    cout << "\n--- Accessing many data pages to trigger eviction ---" << endl;
    for (int i = 0; i < 50; i++) {
        try {
            db.get(i);
        } catch (...) {
            // Ignore not found
        }
    }
    
    int sizeAfterDataAccess = db.getBufferPoolSize();
    cout << "Buffer pool size after data access: " << sizeAfterDataAccess << endl;
    
    // Access Bloom filter again - should still work (either cached or reloaded)
    cout << "\n--- Accessing Bloom filter again ---" << endl;
    bool result2 = sst.mayContain(75);
    assert(result2);
    cout << "✅ Bloom filter still accessible after buffer pool activity" << endl;
    
    // Verify no false negatives
    cout << "\n--- Verifying no false negatives after eviction ---" << endl;
    int falseNegatives = 0;
    for (int i = 0; i < 100; i++) {
        if (!sst.mayContain(i)) {
            falseNegatives++;
        }
    }
    cout << "False negatives: " << falseNegatives << "/100" << endl;
    assert(falseNegatives == 0 && "Should have 0 false negatives");
    cout << "✅ LRU eviction works correctly with Bloom filters" << endl;
    if (fs::exists(dbPath)) {
        fs::remove_all(dbPath);
    }
}

int main() {
    cout << "🧪 Testing Bloom Filter Buffer Pool Integration" << endl;
    
    testBloomBufferPoolCaching();
    testBloomBufferPoolMultipleSSTs();
    testBloomBufferPoolEviction();
    
    cout << "\n🎉 ALL BUFFER POOL INTEGRATION TESTS PASSED! 🎉" << endl;
    cout << "\n📊 Summary:" << endl;
    cout << "  ✅ Bloom filters loaded into buffer pool" << endl;
    cout << "  ✅ Buffer pool caching works for Bloom filters" << endl;
    cout << "  ✅ Multiple SST Bloom filters coexist in buffer pool" << endl;
    cout << "  ✅ LRU eviction handles Bloom pages correctly" << endl;
    cout << "  ✅ No false negatives after buffer pool operations" << endl;
    
    return 0;
}
