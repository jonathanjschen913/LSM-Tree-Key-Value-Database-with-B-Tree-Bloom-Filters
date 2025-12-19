CXX = g++
CXXFLAGS = -std=c++17 -Wall -I../includes

SOURCES = ../includes/DB.cpp ../includes/MemTable.cpp ../includes/SST.cpp ../includes/pageTable.cpp ../includes/murmurhash.cpp

TARGETS = get_combined comprehensive_test

all: $(TARGETS)

get_combined: get_combined.o $(SOURCES)
	$(CXX) $(CXXFLAGS) -o $@ get_combined.o $(SOURCES)

comprehensive_test: comprehensive_test.o $(SOURCES)
	$(CXX) $(CXXFLAGS) -o $@ comprehensive_test.o $(SOURCES)

get_combined-experiment: get_combined
	./get_combined

comprehensive-test-experiment: comprehensive_test
	./comprehensive_test

run-script:
	cd ../experiment/scripts && ./run.sh

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f *.o $(TARGETS)
	
.PHONY: all get_combined-experiment compreshensive_test all-experiments run-script clean

