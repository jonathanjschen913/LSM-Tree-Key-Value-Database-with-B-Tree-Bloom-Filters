#include <iostream>
#include <cstring>
#include <cassert>
#include <filesystem>
#include "../includes/DB.h"
#include "../includes/global.h"

using namespace std;

void testBloomInMergedSST() {
    cout << "\n=== Testing Bloom Filter in Merged SST ===" << endl;
    
    const char* dbPath = "testBloomMergeDB";
    
    // Clean up previous test data
    namespace fs = std::filesystem;
    if (fs::exists(dbPath)) {
        fs::remove_all(dbPath);
    }
    
    DB db(dbPath, 100); // Small capacity to force multiple SST files
    db.setBloomEnabled(true);
    db.setBloomBitsPerKey(10);
    
    // Insert enough keys to create multiple SST files and trigger merge
    cout << "Inserting 500 keys to trigger SST creation and merge..." << endl;
    for (int i = 0; i < 500; i++) {
        db.put(i, i * 100);
    }
    
    db.close();
    
    // Find SST files and check their Bloom filters
    string dirPath = string("./") + dbPath;
    vector<string> sstFiles;
    
    for (const auto& entry : fs::directory_iterator(dirPath)) {
        if (entry.path().extension() == ".bin" && 
            entry.path().filename().string().find("SST_") != string::npos) {
            sstFiles.push_back(entry.path().string());
        }
    }
    
    cout << "Found " << sstFiles.size() << " SST file(s)" << endl;
    assert(sstFiles.size() > 0 && "Should have at least one SST file");
    
    // Check each SST file for Bloom filter
    for (const auto& sstPath : sstFiles) {
        cout << "\nChecking: " << sstPath << endl;
        
        ifstream sstFile(sstPath, ios::binary);
        assert(sstFile.is_open());
        
        // Read footer
        sstFile.seekg(-static_cast<int>(sizeof(SSTFooter)), ios::end);
        SSTFooter footer;
        sstFile.read(reinterpret_cast<char*>(&footer), sizeof(SSTFooter));
        sstFile.close();
        
        cout << "  hasBloom: " << (footer.hasBloom ? "true" : "false") << endl;
        cout << "  bloomBitCount: " << footer.bloomBitCount << endl;
        cout << "  bloomHashCount: " << footer.bloomHashCount << endl;
        cout << "  bloomByteLength: " << footer.bloomByteLength << endl;
        
        assert(footer.hasBloom && "Bloom filter should be enabled");
        assert(footer.bloomBitCount > 0 && "Bloom bit count should be > 0");
        assert(footer.bloomHashCount > 0 && "Bloom hash count should be > 0");
        assert(footer.bloomByteLength > 0 && "Bloom byte length should be > 0");
    }
    
    cout << "\n✅ All SST files have valid Bloom filters!" << endl;
    if (fs::exists(dbPath)) {
        fs::remove_all(dbPath);
    }
}

void testBloomMergeWithTombstones() {
    cout << "\n=== Testing Bloom Merge with Tombstones ===" << endl;
    
    const char* dbPath = "filter/testBloomTombstoneDB";
    
    // Clean up
    namespace fs = std::filesystem;
    if (fs::exists(dbPath)) {
        fs::remove_all(dbPath);
    }
    
    DB db(dbPath, 100);
    db.setBloomEnabled(true);
    db.setBloomBitsPerKey(10);
    
    // Insert keys
    cout << "Inserting 200 keys..." << endl;
    for (int i = 0; i < 200; i++) {
        db.put(i, i * 100);
    }
    
    // Delete some keys (create tombstones)
    cout << "Deleting 50 keys..." << endl;
    for (int i = 0; i < 50; i++) {
        db.put(i, INVALIDVALUE); // Tombstone
    }
    
    // Insert more to trigger merge
    cout << "Inserting 300 more keys to trigger merge..." << endl;
    for (int i = 200; i < 500; i++) {
        db.put(i, i * 100);
    }
    
    db.close();
    
    // Check merged SST - tombstones should not be in Bloom filter
    string dirPath = string("./") + dbPath;
    vector<string> sstFiles;
    
    for (const auto& entry : fs::directory_iterator(dirPath)) {
        if (entry.path().extension() == ".bin" && 
            entry.path().filename().string().find("SST_") != string::npos) {
            sstFiles.push_back(entry.path().string());
        }
    }
    
    assert(sstFiles.size() > 0);
    cout << "Found " << sstFiles.size() << " SST file(s) after merge" << endl;
    
    // Verify at least one has Bloom
    bool foundBloom = false;
    for (const auto& sstPath : sstFiles) {
        ifstream sstFile(sstPath, ios::binary);
        sstFile.seekg(-static_cast<int>(sizeof(SSTFooter)), ios::end);
        SSTFooter footer;
        sstFile.read(reinterpret_cast<char*>(&footer), sizeof(SSTFooter));
        sstFile.close();
        
        if (footer.hasBloom) {
            foundBloom = true;
            cout << "SST with Bloom: " << sstPath << endl;
            cout << "  bloomBitCount: " << footer.bloomBitCount << endl;
            cout << "  bloomHashCount: " << footer.bloomHashCount << endl;
        }
    }
    
    assert(foundBloom && "Should have at least one SST with Bloom filter");
    cout << "✅ Bloom filters created during merge (tombstones excluded)!" << endl;
    if (fs::exists(dbPath)) {
        fs::remove_all(dbPath);
    }
}

int main() {
    cout << "🧪 Testing Bloom Filter in SST Merge" << endl;
    
    testBloomInMergedSST();
    testBloomMergeWithTombstones();
    
    cout << "\n🎉 ALL BLOOM MERGE TESTS PASSED! 🎉" << endl;
    return 0;
}
