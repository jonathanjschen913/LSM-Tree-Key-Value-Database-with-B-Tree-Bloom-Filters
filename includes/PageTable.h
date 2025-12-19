#ifndef _PAGETABLE_H
#define _PAGETABLE_H
#include "global.h"

/*
Page types for buffer pool
*/
enum PageType {
    DATA_PAGE,      // Leaf nodes (current data blocks)
    BTREE_NODE,     // Internal B-tree nodes
    METADATA_PAGE   // Current metadata
};

struct Page {
  public:
   keyTuple tupleKey; // <fileName, offset, min_key, max_key>
    // <=256 records, cache all data in the page
    std::vector<std::pair<uint64_t, uint64_t>> data; // page data (key, value)
   int numRecords;
   PageType pageType;  // Identify page type
    Page(keyTuple tk, std::vector<std::pair<uint64_t, uint64_t>> d, int nRecords, PageType pType = DATA_PAGE)
        : tupleKey(tk), data(std::move(d)), numRecords(nRecords), pageType(pType), btreeNode(std::nullopt) {}

    // Deserialized B-tree node cached as part of Page (only for BTREE_NODE type)
    std::optional<BTreeNode> btreeNode;

    // Constructor for B-tree node pages
    Page(keyTuple tk, const BTreeNode &node, int nRecords, PageType pType)
        : tupleKey(tk), data(), numRecords(nRecords), pageType(pType), btreeNode(node) {}
    
    // Default copy and move constructors/assignment operators
    Page(const Page&) = default;
    Page(Page&&) = default;
    Page& operator=(const Page&) = default;
    Page& operator=(Page&&) = default;
};


class BufferPool {
    public:
        BufferPool(size_t capacity) : capacity(capacity), size(0), lruList{} {
            hashTable.resize(capacity);
        }
        size_t capacity;
        // keyTuple: <filename, offset, min_key, max_key> 
        // Use filename + offset to identify page, min_key and max_key allows us to quickly skip unrelated pages during search
        std::vector<std::list<Page>> hashTable; // hash table of pages, vector for chaining
        size_t size = 0;

         // Track recency of pages for LRU eviction
        std::list<keyTuple> lruList;
       
        // Add a page to the buffer pool
        void addPage(Page&& page);

        // Convenience overload to support existing callers with lvalue Pages
        void addPage(const Page& page);

        // Clear all pages from the buffer pool
        // Empties cache and LRU list
        void clear();

        // Find key in the buffer pool
        void movePageToFrontLRU(keyTuple keyTuple);

        // Evict least recently used page if needed
        // Get the least recently used page from lruList back
        // Remove it from hashTable and lruList
        void evictPageIfNeeded(); 

        // With LRU
        uint64_t findRecordFromPageByRecentUse(uint64_t key);

        // Get value for a given key
        // LRU, use lruList to track recency -> remove the key <file name, min_key, max_key> from lruList and re-add to front when accessed
        uint64_t getRecordFromPage(keyTuple pageTuple, uint64_t key);

        // Hash key to index in hash table
        size_t hashKeyToIndex(const keyTuple *page);
        int getSize();
        
        // Find page by exact tuple key; returns true if found and copies page into outPage
        // Note we use filename + offset for exact match
        bool findPage(const keyTuple& pageTuple, Page &outPage);
};

#endif // _PAGETABLE_H