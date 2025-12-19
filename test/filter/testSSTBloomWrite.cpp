#include <iostream>
#include <cstring>
#include <cassert>
#include <filesystem>
#include "../includes/DB.h"
#include "../includes/global.h"

using namespace std;

void testBloomWrittenToSST() {
    cout << "\n=== Testing Bloom Filter Written to SST ===" << endl;
    
    // Create a test database
    const char* dbPath = "filter/testBloomWriteDB";
    if (std::filesystem::exists(dbPath)) {
        std::filesystem::remove_all(dbPath);
    }
    DB db(dbPath, 256); // MEM_CAPACITY = 256 records
    db.setBloomEnabled(true);
    db.setBloomBitsPerKey(10);
    
    // Insert enough keys to trigger SST creation
    cout << "Inserting 300 keys..." << endl;
    for (int i = 0; i < 300; i++) {
        db.put(i, i * 100);
    }
    
    // Force flush to SST
    db.close();
    
    // Find the SST file in the directory
    string sstPath;
    namespace fs = std::filesystem;
    string dirPath = string("./") + dbPath;
    for (const auto& entry : fs::directory_iterator(dirPath)) {
        if (entry.path().extension() == ".bin" && 
            entry.path().filename().string().find("SST_") != string::npos) {
            sstPath = entry.path().string();
            break;
        }
    }
    
    assert(!sstPath.empty() && "No SST file found");
    cout << "Reading SST file: " << sstPath << endl;
    
    ifstream sstFile(sstPath, ios::binary);
    assert(sstFile.is_open() && "Failed to open SST file");
    
    // Seek to footer (last sizeof(SSTFooter) bytes)
    sstFile.seekg(-static_cast<int>(sizeof(SSTFooter)), ios::end);
    
    SSTFooter footer;
    sstFile.read(reinterpret_cast<char*>(&footer), sizeof(SSTFooter));
    sstFile.close();
    
    // Verify Bloom filter was written
    cout << "Footer Bloom fields:" << endl;
    cout << "  hasBloom: " << (footer.hasBloom ? "true" : "false") << endl;
    cout << "  bloomOffset: " << footer.bloomOffset << endl;
    cout << "  bloomBitCount: " << footer.bloomBitCount << endl;
    cout << "  bloomHashCount: " << footer.bloomHashCount << endl;
    cout << "  bloomByteLength: " << footer.bloomByteLength << endl;
    
    assert(footer.hasBloom && "Bloom filter should be enabled");
    assert(footer.bloomOffset > 0 && "Bloom offset should be set");
    assert(footer.bloomBitCount > 0 && "Bloom bit count should be > 0");
    assert(footer.bloomHashCount > 0 && "Bloom hash count should be > 0");
    assert(footer.bloomByteLength > 0 && "Bloom byte length should be > 0");
    
    // Expected: ~300 keys * 10 bits/key = 3000 bits, rounded to 4096 bytes = 32768 bits
    cout << "\n✅ Bloom filter successfully written to SST!" << endl;
    cout << "   Bitmap size: " << footer.bloomByteLength << " bytes (" << footer.bloomBitCount << " bits)" << endl;
    cout << "   Hash functions: " << footer.bloomHashCount << endl;
    if (std::filesystem::exists(dbPath)) {
        std::filesystem::remove_all(dbPath);
    }
}

void testBloomDisabled() {
    cout << "\n=== Testing Bloom Disabled ===" << endl;
    
    const char* dbPath = "filter/testBloomDisabledDB";
    DB db(dbPath, 256); // MEM_CAPACITY = 256 records
    db.setBloomEnabled(false); // Disable Bloom
    
    cout << "Inserting 300 keys with Bloom disabled..." << endl;
    for (int i = 0; i < 300; i++) {
        db.put(i, i * 100);
    }
    
    db.close();
    
    // Find the SST file
    string sstPath;
    namespace fs = std::filesystem;
    string dirPath = string("./") + dbPath;
    for (const auto& entry : fs::directory_iterator(dirPath)) {
        if (entry.path().extension() == ".bin" && 
            entry.path().filename().string().find("SST_") != string::npos) {
            sstPath = entry.path().string();
            break;
        }
    }
    
    assert(!sstPath.empty() && "No SST file found");
    cout << "Reading SST file: " << sstPath << endl;
    
    ifstream sstFile(sstPath, ios::binary);
    assert(sstFile.is_open());
    
    sstFile.seekg(-static_cast<int>(sizeof(SSTFooter)), ios::end);
    SSTFooter footer;
    sstFile.read(reinterpret_cast<char*>(&footer), sizeof(SSTFooter));
    sstFile.close();
    
    cout << "  hasBloom: " << (footer.hasBloom ? "true" : "false") << endl;
    assert(!footer.hasBloom && "Bloom should be disabled");
    
    cout << "✅ Bloom correctly disabled!" << endl;
    if (std::filesystem::exists(dbPath)) {
        std::filesystem::remove_all(dbPath);
    }
}

int main() {
    cout << "🧪 Testing Bloom Filter SST Integration" << endl;
    
    testBloomWrittenToSST();
    testBloomDisabled();
    
    cout << "\n🎉 ALL SST BLOOM INTEGRATION TESTS PASSED! 🎉" << endl;
    return 0;
}
