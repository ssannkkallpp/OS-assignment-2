#!/bin/bash

# Benchmark configuration
THREAD_COUNTS=(1 2 4 8 16 32 64 128 256)
NUM_RUNS=10
HASHTABLE_BIN="./parallel_hashtable"
MUTEX_BIN="./parallel_mutex"
SPIN_BIN="./parallel_spin"

# Output CSV files
HASHTABLE_CSV="hashtable_results.csv"
MUTEX_CSV="mutex_results.csv"
SPIN_CSV="spin_results.csv"

# Colors for output
GREEN='\033[0;32m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

echo "Starting benchmark..."
echo "Thread counts: ${THREAD_COUNTS[@]}"
echo "Runs per configuration: $NUM_RUNS"
echo ""

# Initialize CSV files with headers
echo "threads,avg_insert_time,avg_retrieve_time,avg_total_time" > $HASHTABLE_CSV
echo "threads,avg_insert_time,avg_retrieve_time,avg_total_time" > $MUTEX_CSV
echo "threads,avg_insert_time,avg_retrieve_time,avg_total_time" > $SPIN_CSV

# Function to extract timing from program output
extract_times() {
    local output="$1"
    local insert_time=$(echo "$output" | grep "Inserted" | grep -oE "[0-9]+\.[0-9]+")
    local retrieve_time=$(echo "$output" | grep "Retrieved" | grep -oE "[0-9]+\.[0-9]+")
    echo "$insert_time $retrieve_time"
}

# Benchmark parallel_hashtable
echo -e "${GREEN}Benchmarking parallel_hashtable...${NC}"
for threads in "${THREAD_COUNTS[@]}"; do
    echo -e "${BLUE}Testing with $threads thread(s)${NC}"
    
    # Arrays to store times for averaging
    insert_times=()
    retrieve_times=()
    total_times=()
    
    for run in $(seq 1 $NUM_RUNS); do
        output=$($HASHTABLE_BIN $threads 2>&1)
        times=$(extract_times "$output")
        insert_time=$(echo $times | cut -d' ' -f1)
        retrieve_time=$(echo $times | cut -d' ' -f2)
        total_time=$(echo "$insert_time + $retrieve_time" | bc)
        
        insert_times+=($insert_time)
        retrieve_times+=($retrieve_time)
        total_times+=($total_time)
        
        echo -n "."
    done
    
    # Calculate averages
    avg_insert=$(printf "%s\n" "${insert_times[@]}" | awk '{sum+=$1} END {print sum/NR}')
    avg_retrieve=$(printf "%s\n" "${retrieve_times[@]}" | awk '{sum+=$1} END {print sum/NR}')
    avg_total=$(printf "%s\n" "${total_times[@]}" | awk '{sum+=$1} END {print sum/NR}')
    
    echo "$threads,$avg_insert,$avg_retrieve,$avg_total" >> $HASHTABLE_CSV
    echo " Complete (avg total: $avg_total s)"
done

echo ""
echo -e "${GREEN}Benchmarking parallel_mutex...${NC}"
for threads in "${THREAD_COUNTS[@]}"; do
    echo -e "${BLUE}Testing with $threads thread(s)${NC}"
    
    # Arrays to store times for averaging
    insert_times=()
    retrieve_times=()
    total_times=()
    
    for run in $(seq 1 $NUM_RUNS); do
        output=$($MUTEX_BIN $threads 2>&1)
        times=$(extract_times "$output")
        insert_time=$(echo $times | cut -d' ' -f1)
        retrieve_time=$(echo $times | cut -d' ' -f2)
        total_time=$(echo "$insert_time + $retrieve_time" | bc)
        
        insert_times+=($insert_time)
        retrieve_times+=($retrieve_time)
        total_times+=($total_time)
        
        echo -n "."
    done
    
    # Calculate averages
    avg_insert=$(printf "%s\n" "${insert_times[@]}" | awk '{sum+=$1} END {print sum/NR}')
    avg_retrieve=$(printf "%s\n" "${retrieve_times[@]}" | awk '{sum+=$1} END {print sum/NR}')
    avg_total=$(printf "%s\n" "${total_times[@]}" | awk '{sum+=$1} END {print sum/NR}')
    
    echo "$threads,$avg_insert,$avg_retrieve,$avg_total" >> $MUTEX_CSV
    echo " Complete (avg total: $avg_total s)"
done

echo ""
echo -e "${GREEN}Benchmarking parallel_spin...${NC}"
for threads in "${THREAD_COUNTS[@]}"; do
    echo -e "${BLUE}Testing with $threads thread(s)${NC}"
    
    # Arrays to store times for averaging
    insert_times=()
    retrieve_times=()
    total_times=()
    
    for run in $(seq 1 $NUM_RUNS); do
        output=$($SPIN_BIN $threads 2>&1)
        times=$(extract_times "$output")
        insert_time=$(echo $times | cut -d' ' -f1)
        retrieve_time=$(echo $times | cut -d' ' -f2)
        total_time=$(echo "$insert_time + $retrieve_time" | bc)
        
        insert_times+=($insert_time)
        retrieve_times+=($retrieve_time)
        total_times+=($total_time)
        
        echo -n "."
    done
    
    # Calculate averages
    avg_insert=$(printf "%s\n" "${insert_times[@]}" | awk '{sum+=$1} END {print sum/NR}')
    avg_retrieve=$(printf "%s\n" "${retrieve_times[@]}" | awk '{sum+=$1} END {print sum/NR}')
    avg_total=$(printf "%s\n" "${total_times[@]}" | awk '{sum+=$1} END {print sum/NR}')
    
    echo "$threads,$avg_insert,$avg_retrieve,$avg_total" >> $SPIN_CSV
    echo " Complete (avg total: $avg_total s)"
done

echo ""
echo -e "${GREEN}Benchmark complete!${NC}"
echo "Results saved to:"
echo "  - $HASHTABLE_CSV"
echo "  - $MUTEX_CSV"
echo "  - $SPIN_CSV"
echo ""
echo "You can now analyze these results with a Python plotting script."
