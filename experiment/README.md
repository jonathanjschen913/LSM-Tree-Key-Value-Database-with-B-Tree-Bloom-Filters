# Experiment Directory

Performance benchmarking and analysis scripts for the LSM-tree database.

### General Experiment Configuration

All sizes are calculated using the binary system (1MB = 1024 × 1024 bytes).

Note: Buffer Pool size and SSTLevel are preconfigured in [DB.cpp](../includes/DB.cpp).

- Buffer pool size: 2560 pages (10MB total)
- Memtable sizes: 1MB and 4MB
- Data input size: Ranges from 1MB to 1024MB (using unique keys)
- SSTLevel: 11 levels
- Query experiments: For both GET, throughput and latency are computed by averaging 10 uniformly random queries (mixed of positive and negative queries) for each data input as we continously insert data by exponent of 2
- FOR SCAN, throughput and latency are computed by averaging 10 uniformly random positive range queries for each data input

### Core Performance Tests

- [comprehensive_test.cpp](./comprehensive_test.cpp) - Full performance suite (PUT, GET, SCAN) With Bloom Filter
- [get_combined.cpp](./get_combined.cpp) - Binary search vs B-tree comparison, without Bloom Filter

### Python Scripts

- [scripts/data.py](./scripts/data.py) - Generating experiment graph. Make sure to change appropraite `root_dir` in the script to output result graphs.
- [scripts/result_csv](./scripts/results_csv/) - Previous experiment results in csv
- [scripts/results_img](./scripts/results_img/) - Previous image results in csv

## How to Run 🚀

```bash
# Run individual experiments
make comprehensive-test-experiment # run PUT, GET, SCAN
make get_combined-experiment # B-tree vs. Binary Search GET experiment

# Generate experiment graph
# make sure python virtual environment is set up in scripts directory
make run-script

# You can also run
cd scripts
python3 data.py
```

## Troubleshooting 🛑

- For running the python file in `scripts` directory, make sure to set up the python virtual environment correctly and install all dependencies in `requirements.txt` to run the script
- Make sure you run `make clean` to remove all generated executable files for every run to ensure the experiment is working properly

## Additional Notes 📝

- Please reference [CSC443_Report.pdf]() for detailed information regarding experiment configuration

- `get_combined.cpp` experiment takes around 15-18 mins and `test_comprehensive.cpp` experiment takes around 15-20 mins. Testing time estimation is based on Mac M3 Computer
