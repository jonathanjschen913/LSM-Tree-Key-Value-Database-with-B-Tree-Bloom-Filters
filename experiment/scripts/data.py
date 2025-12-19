import pandas as pd
import matplotlib.pyplot as plt
import seaborn as sns
import numpy as np
import os
script_dir = os.path.dirname(os.path.abspath(__file__))

# Function to generate plots comparing Binary Search and B-tree Search
def generate_binary_btree_get_plot(csv_file, param = "", title_suffix=''):
    # Read the CSV file
    df = pd.read_csv(csv_file)

    # Set style using seaborn directly
    sns.set_style("whitegrid")
    sns.set_palette("husl")

    # Create the line plot
    plt.figure(figsize=(12, 6))

    # Plot lines for both search types
    plt.plot(df[df['Type'] == 'Binary']['Size'], 
            df[df['Type'] == 'Binary'][param], 
            marker='o', label='Binary Search', linewidth=2)
    plt.plot(df[df['Type'] == 'BTree']['Size'], 
            df[df['Type'] == 'BTree'][param], 
            marker='s', label='B-tree Search', linewidth=2)

    # Adding spaces to the legend labels for better readability
    plt.xlabel('Data Size (MB)', fontsize=12)
    if "Throughput" in param:
        plt.ylabel('Throughput (MB/s)', fontsize=12)
    elif "Latency" in param:
        plt.ylabel('Latency (ms)', fontsize=12)
    else:
        plt.ylabel(param, fontsize=12)
    operation = os.path.basename(csv_file).split('_')[0]
    operation_name = operation[0].upper() + operation[1:]
    plt.title(f'{operation_name} Operation {title_suffix} Performance: (B-tree Search vs. Binary Search)', fontsize=14, pad=20)

    # Use log scale and set specific x-ticks
    plt.xscale('log', base=2)
    plt.yscale('log')
    
    # Set x-axis ticks to powers of 2 (1, 2, 4, 8, ..., 1024)
    x_ticks = [2**i for i in range(11)]  # 2^0 to 2^10
    plt.xticks(x_ticks, x_ticks)

    # Add grid
    plt.grid(True, which="both", ls="-", alpha=0.2)

    # Add legend
    plt.legend(fontsize=10)

    # Adjust layout
    plt.tight_layout()

     # Save the plot
    output_filename = f'{operation}_performance_combined_{csv_file.split("_")[-1].split(".")[0]}_{param[: param.find("(")]}.png'
    output_path = os.path.join(script_dir, output_filename)
    plt.savefig(output_path, dpi=300, bbox_inches='tight')
    plt.close()
    

def generate_bloom_performance_plot(csv_file, param, memSize):
    # Read the CSV file
    df = pd.read_csv(csv_file)
    
    # Set style
    sns.set_style("whitegrid")
    sns.set_palette("husl")
    
    # Create the plot
    plt.figure(figsize=(12, 8))
    
    # Plot Cold and Warm performance separately
    cold_data = df[df['Type'] == 'Cold']
    warm_data = df[df['Type'] == 'Warm']
    plt.plot(warm_data['Size'], warm_data[param], 
         marker='s', label='Warm Cache', linewidth=2, markersize=6)
    plt.plot(cold_data['Size'], cold_data[param], 
         marker='o', label='Cold Cache', linewidth=2, markersize=6)
   
    # Set labels and title
    plt.xlabel('Data Size (MB)', fontsize=12)
    
    if "Throughput" in param:
        plt.ylabel('Throughput (MB/s)', fontsize=12)
        metric = "Throughput"
    elif "Latency" in param:
        plt.ylabel('Latency (ms)', fontsize=12)
        metric = "Latency"
    else:
        plt.ylabel(param, fontsize=12)
        metric = param.replace('(', '_').replace(')', '')
    
    plt.title(f'GET  {metric} Performance with {memSize}MB Memtable: (Cold vs. Warm)', fontsize=14, pad=20)
    
    # Use log scale
    plt.xscale('log', base=2)
    plt.yscale('log')
    
    # Set x-axis ticks to powers of 2
    x_ticks = [2**i for i in range(11)]  # 1, 2, 4, 8, ..., 1024
    plt.xticks(x_ticks, x_ticks)
    
    # Add grid and legend
    plt.grid(True, which="both", ls="-", alpha=0.2)
    plt.legend(fontsize=10)
    plt.tight_layout()
    
    # Save the plot
    output_filename = f'get_bloom_performance_{param[:param.find("(")]}_{memSize}MB.png'
    output_path = os.path.join(script_dir, output_filename)
    plt.savefig(output_path, dpi=300, bbox_inches='tight')
    plt.close()
    
    print(f"Bloom performance plot saved to: {output_path}")

    
def generate_combined_plot(csv_file, param, title_suffix=''):
    # Read both CSV files
    data = pd.read_csv(csv_file)

    sns.set_style("whitegrid")
    sns.set_palette("husl")

    plt.figure(figsize=(12, 6))
    
    plt.plot(data[data["MemSize"] == 1]['Size'], 
              data[data["MemSize"] == 1][param],
              marker='o', label='1MB Memtable', linewidth=2)
    
    plt.plot(data[data["MemSize"] == 4]['Size'], 
              data[data["MemSize"] == 4][param],
              marker='s', label='4MB Memtable', linewidth=2)
    
    # Adding spaces to the legend labels for better readability
    plt.xlabel('Data Size (MB)', fontsize=12)
    metric = ""
    if "Throughput" in param:
        metric = "Throughput"
        plt.ylabel('Throughput (MB/s)', fontsize=12)
    elif "Latency" in param:
        metric = "Latency"
        plt.ylabel('Latency (ms)', fontsize=12)
    else:
        plt.ylabel(param, fontsize=12)
    operation = os.path.basename(csv_file).split('_results')[0]
    operation_name = operation.replace('_', ' ').title()
    operation_title = operation_name + f' Operation ({metric} vs. Input Data Size)'
    plt.title(operation_title, fontsize=14, pad=20)

    plt.xscale('log', base=2)
    x_ticks = [2**i for i in range(11)]
    plt.xticks(x_ticks, x_ticks)
    plt.grid(True, which="both", ls="-", alpha=0.2)
    plt.legend(fontsize=10)
    plt.tight_layout()

    output_filename = f'{operation}_performance_combined_{param[: param.find("(")]}.png'
    output_path = os.path.join(script_dir, output_filename)
    plt.savefig(output_path, dpi=300, bbox_inches='tight')
    plt.close()
    
    
if __name__ == "__main__":
    try:
        root_dir = ".."
        # generate binary vs btree get plots
        generate_binary_btree_get_plot(f'{root_dir}/get_combined_results_single_1MB.csv',  "Throughput(MB/s)", "Throughput" )
        generate_binary_btree_get_plot(f'{root_dir}/get_combined_results_single_1MB.csv',  "Latency(ms)", "Latency" )
        
        # generate bloom performance plots
        generate_bloom_performance_plot(f'{root_dir}/get_bloom_results_1MB.csv', "Throughput(MB/s)", "1")
        generate_bloom_performance_plot(f'{root_dir}/get_bloom_results_1MB.csv', "Latency(ms)", "1")
        generate_bloom_performance_plot(f'{root_dir}/get_bloom_results_4MB.csv', "Throughput(MB/s)", "4")
        generate_bloom_performance_plot(f'{root_dir}/get_bloom_results_4MB.csv', "Latency(ms)", "4")

        # generate combined put and scan plots
        generate_combined_plot(f'{root_dir}/put_results.csv', "Throughput(MB/s)",  "Throughput")
        generate_combined_plot(f'{root_dir}/put_results.csv', "Latency(ms)",  "Latency")
        generate_combined_plot(f'{root_dir}/scan_results.csv', "Throughput(MB/s)", "Throughput")
        generate_combined_plot(f'{root_dir}/scan_results.csv', "Latency(ms)", "Latency")
        
    except Exception as e:
        print(f"An error occurred creating graph: {e}")