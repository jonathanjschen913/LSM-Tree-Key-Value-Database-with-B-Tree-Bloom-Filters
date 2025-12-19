# Organized Test Suite Makefile
CXX = g++
CXXFLAGS = -std=c++17 -Wall -I../includes

# Test Categories
CORE_TESTS = core/testAVLTreeRotate core/testResetTree core/memTable-pt2
FILTER_TESTS = filter/testBloomFilter filter/testSSTBloomWrite filter/testBloomE2E filter/testBloomMerge filter/testBloomBufferPool
SST_TESTS = sst/testSSTScan sst/testSSTPutAndGet sst/testSSTBTree sst/testSSTBinarySearch sst/testSSTFileCreationAndSearch sst/testSSTEdgeCases sst/testSSTLargeMetadata
INTEGRATION_TESTS = integration/testDBScan integration/testDBGetAndClose integration/testDBGetMethod integration/testDBCompaction integration/testBTreeIntegration integration/testBufferPoolLargeScan integration/testSSTBufferPool integration/testSSTBufferPoolScan
PERFORMANCE_TESTS = performance/testMergeSSTs performance/testMergeSSTs_units performance/testMergeSSTs_performance
ALL_TESTS = $(CORE_TESTS)  $(FILTER_TESTS) $(SST_TESTS) $(INTEGRATION_TESTS) $(PERFORMANCE_TESTS)

# Shared dependencies
COMMON_DEPS = ../includes/MemTable.cpp ../includes/DB.cpp ../includes/SST.cpp ../includes/pageTable.cpp ../includes/murmurhash.cpp

all: $(ALL_TESTS)

# Core Tests (AVL Tree, MemTable fundamentals)
core/testAVLTreeRotate: core/testAVLTreeRotate.o ../includes/MemTable.cpp
	$(CXX) $(CXXFLAGS) -o $@ core/testAVLTreeRotate.o ../includes/MemTable.cpp

core/testResetTree: core/testResetTree.o ../includes/MemTable.cpp
	$(CXX) $(CXXFLAGS) -o $@ core/testResetTree.o ../includes/MemTable.cpp

core/memTable-pt2: core/memTable-pt2.o ../includes/MemTable.cpp
	$(CXX) $(CXXFLAGS) -o $@ core/memTable-pt2.o ../includes/MemTable.cpp

#Filter Tests (Bloom Filter functionality)
filter/testBloomBufferPool: filter/testBloomBufferPool.o $(COMMON_DEPS)
	$(CXX) $(CXXFLAGS) -o $@ filter/testBloomBufferPool.o $(COMMON_DEPS)

filter/testBloomE2E: filter/testBloomE2E.o $(COMMON_DEPS)
	$(CXX) $(CXXFLAGS) -o $@ filter/testBloomE2E.o $(COMMON_DEPS)

filter/testBloomFilter: filter/testBloomFilter.o ../includes/murmurhash.cpp
	$(CXX) $(CXXFLAGS) -o $@ filter/testBloomFilter.o ../includes/murmurhash.cpp

filter/testBloomMerge: filter/testBloomMerge.o $(COMMON_DEPS)
	$(CXX) $(CXXFLAGS) -o $@ filter/testBloomMerge.o $(COMMON_DEPS)

filter/testSSTBloomWrite: filter/testSSTBloomWrite.o $(COMMON_DEPS)
	$(CXX) $(CXXFLAGS) -o $@ filter/testSSTBloomWrite.o $(COMMON_DEPS)

# SST Tests (SST file operations, search methods)
sst/testSSTScan: sst/testSSTScan.o $(COMMON_DEPS)
	$(CXX) $(CXXFLAGS) -o $@ sst/testSSTScan.o $(COMMON_DEPS)

sst/testSSTPutAndGet: sst/testSSTPutAndGet.o $(COMMON_DEPS)
	$(CXX) $(CXXFLAGS) -o $@ sst/testSSTPutAndGet.o $(COMMON_DEPS)

sst/testSSTBTree: sst/testSSTBTree.o $(COMMON_DEPS)
	$(CXX) $(CXXFLAGS) -o $@ sst/testSSTBTree.o $(COMMON_DEPS)

sst/testSSTBinarySearch: sst/testSSTBinarySearch.o $(COMMON_DEPS)
	$(CXX) $(CXXFLAGS) -o $@ sst/testSSTBinarySearch.o $(COMMON_DEPS)

sst/testSSTFileCreationAndSearch: sst/testSSTFileCreationAndSearch.o $(COMMON_DEPS)
	$(CXX) $(CXXFLAGS) -o $@ sst/testSSTFileCreationAndSearch.o $(COMMON_DEPS)

sst/testSSTEdgeCases: sst/testSSTEdgeCases.o $(COMMON_DEPS)
	$(CXX) $(CXXFLAGS) -o $@ sst/testSSTEdgeCases.o $(COMMON_DEPS)

sst/testSSTLargeMetadata: sst/testSSTLargeMetadata.o $(COMMON_DEPS)
	$(CXX) $(CXXFLAGS) -o $@ sst/testSSTLargeMetadata.o $(COMMON_DEPS)

# Integration Tests (DB operations, Buffer Pool, System Integration)
integration/testDBScan: integration/testDBScan.o $(COMMON_DEPS)
	$(CXX) $(CXXFLAGS) -o $@ integration/testDBScan.o $(COMMON_DEPS)

integration/testDBGetAndClose: integration/testDBGetAndClose.o $(COMMON_DEPS)
	$(CXX) $(CXXFLAGS) -o $@ integration/testDBGetAndClose.o $(COMMON_DEPS)

integration/testDBGetMethod: integration/testDBGetMethod.o $(COMMON_DEPS)
	$(CXX) $(CXXFLAGS) -o $@ integration/testDBGetMethod.o $(COMMON_DEPS)

integration/testDBCompaction: integration/testDBCompaction.o $(COMMON_DEPS)
	$(CXX) $(CXXFLAGS) -o $@ integration/testDBCompaction.o $(COMMON_DEPS)

integration/testBTreeIntegration: integration/testBTreeIntegration.o $(COMMON_DEPS)
	$(CXX) $(CXXFLAGS) -o $@ integration/testBTreeIntegration.o $(COMMON_DEPS)

integration/testBufferPoolLargeScan: integration/testBufferPoolLargeScan.o $(COMMON_DEPS)
	$(CXX) $(CXXFLAGS) -o $@ integration/testBufferPoolLargeScan.o $(COMMON_DEPS)

integration/testSSTBufferPool: integration/testSSTBufferPool.o $(COMMON_DEPS)
	$(CXX) $(CXXFLAGS) -o $@ integration/testSSTBufferPool.o $(COMMON_DEPS)

integration/testSSTBufferPoolScan: integration/testSSTBufferPoolScan.o $(COMMON_DEPS)
	$(CXX) $(CXXFLAGS) -o $@ integration/testSSTBufferPoolScan.o $(COMMON_DEPS)

# Performance Tests (Merge operations, benchmarks)
performance/testMergeSSTs: performance/testMergeSSTs.o $(COMMON_DEPS)
	$(CXX) $(CXXFLAGS) -o $@ performance/testMergeSSTs.o $(COMMON_DEPS)

performance/testMergeSSTs_units: performance/testMergeSSTs_units.o $(COMMON_DEPS)
	$(CXX) $(CXXFLAGS) -o $@ performance/testMergeSSTs_units.o $(COMMON_DEPS)

performance/testMergeSSTs_performance: performance/testMergeSSTs_performance.o $(COMMON_DEPS)
	$(CXX) $(CXXFLAGS) -o $@ performance/testMergeSSTs_performance.o $(COMMON_DEPS)

# Test running targets with cleanup
run-all: $(ALL_TESTS)
	@echo "Running all tests with cleanup..."
	@$(MAKE) clean-test-files
	@for test in $(ALL_TESTS); do \
		echo "Running $$test..."; \
		./$$test || exit 1; \
	done
	@$(MAKE) clean-test-files
	@echo "All tests completed and cleaned up."

run-core: $(CORE_TESTS)
	@echo "Running Core Tests with cleanup..."
	@$(MAKE) clean-test-files
	@for test in $(CORE_TESTS); do \
		echo "Running $$test..."; \
		./$$test || exit 1; \
	done
	@$(MAKE) clean-test-files

run-filter: $(FILTER_TESTS)
	@echo "Running Filter Tests with cleanup..."
	@$(MAKE) clean-test-files
	@for test in $(FILTER_TESTS); do \
		echo "Running $$test..."; \
		./$$test || exit 1; \
	done
	@$(MAKE) clean-test-files

run-sst: $(SST_TESTS)
	@echo "Running SST Tests with cleanup..."
	@$(MAKE) clean-test-files
	@for test in $(SST_TESTS); do \
		echo "Running $$test..."; \
		./$$test || exit 1; \
	done
	@$(MAKE) clean-test-files

run-integration: $(INTEGRATION_TESTS)
	@echo "Running Integration Tests with cleanup..."
	@$(MAKE) clean-test-files
	@for test in $(INTEGRATION_TESTS); do \
		echo "Running $$test..."; \
		./$$test || exit 1; \
	done
	@$(MAKE) clean-test-files

run-performance: $(PERFORMANCE_TESTS)
	@echo "Running Performance Tests with cleanup..."
	@$(MAKE) clean-test-files
	@for test in $(PERFORMANCE_TESTS); do \
		echo "Running $$test..."; \
		./$$test || exit 1; \
	done
	@$(MAKE) clean-test-files

# Object file compilation
%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Clean targets
clean:
	rm -f $(ALL_TESTS) core/*.o filter/*.o sst/*.o integration/*.o performance/*.o 

clean-test-files:
	@echo "Cleaning test-generated files and directories..."
	@rm -rf testDB* test_* ./testDBScan* ./testMerge* ./testBuffer* ./testSequential ./testRandom 2>/dev/null || true
	@rm -rf testSSTEdgeCases testSSTBufferPool* testDBGetMethod testLargeSST testMultiSST 2>/dev/null || true
	@rm -rf testSSTFileCreationAndSearch testBTreeConstruction testDBCompaction* 2>/dev/null || true
	@rm -rf perfSmall perfLarge perfDup perfCompare perfStress testStress testBufferFill 2>/dev/null || true
	@rm -rf test_metadata testOpenNew testOpenSST testOpenMem testOpenBoth 2>/dev/null || true
	@rm -rf DBCompaction perf_Small perfLarge perfDup perfCompare stressTest 2>/dev/null || true
	@rm -rf testLastLevel testMultiLevel testKeyOverwrite testDuplicateKeys testSinglePromotion 2>/dev/null || true
	@rm -rf testBalanced testCascading testOrderPreserve testTombstones 2>/dev/null || true
	@rm -rf TestRemoveBeforeFlush TestRemoveAfterFlush TestRemoveMultipleAndScan 2>/dev/null || true
	@rm -f *.bin *.txt SSTCounter.txt memTable.bin 2>/dev/null || true
	@echo "Test files cleanup completed."

clean-all: clean clean-test-files
	@echo "Performing deep cleanup..."
	find . -name "*.o" -delete 2>/dev/null || true
	find . -name "test*" -type d -exec rm -rf {} + 2>/dev/null || true
	find . -name "SST_*" -delete 2>/dev/null || true
	find . -name "*.bin" -delete 2>/dev/null || true
	find . -name "*.txt" -delete 2>/dev/null || true
	@echo "Deep cleanup completed."

# Force cleanup (for stuck test files)
force-clean: 
	@echo "Force cleaning all test artifacts..."
	@chmod -R 755 . 2>/dev/null || true
	@rm -rf test* Test* TEST* 2>/dev/null || true
	@rm -rf *test* *Test* *TEST* 2>/dev/null || true
	@rm -f *.bin *.txt *.log 2>/dev/null || true
	@find -name "*DB*" -type d -exec rm -rf {} + 2>/dev/null || true
	@echo "Force cleanup completed."

.PHONY: all run-all run-core run-filter run-sst run-integration run-performance valgrind-all clean clean-test-files clean-all force-clean