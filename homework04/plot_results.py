#!/usr/bin/env python3
import pandas as pd
import matplotlib.pyplot as plt

# Read the CSV files
hashtable_df = pd.read_csv('hashtable_results.csv')
mutex_df = pd.read_csv('mutex_results.csv')
spin_df = pd.read_csv('spin_results.csv')

# Create figure with 2 subplots
fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(14, 6))

# Plot 1: Hashtable vs Mutex
ax1.plot(hashtable_df['threads'], hashtable_df['avg_total_time'], 
         marker='o', label='Hashtable', linewidth=2)
ax1.plot(mutex_df['threads'], mutex_df['avg_total_time'], 
         marker='s', label='Mutex', linewidth=2)
ax1.set_xlabel('Number of Threads', fontsize=12)
ax1.set_ylabel('Average Total Time (seconds)', fontsize=12)
ax1.set_title('Performance Comparison: Hashtable vs Mutex', fontsize=14, fontweight='bold')
ax1.legend(fontsize=10)
ax1.grid(True, alpha=0.3)

# Plot 2: All three
ax2.plot(hashtable_df['threads'], hashtable_df['avg_total_time'], 
         marker='o', label='Hashtable', linewidth=2)
ax2.plot(mutex_df['threads'], mutex_df['avg_total_time'], 
         marker='s', label='Mutex', linewidth=2)
ax2.plot(spin_df['threads'], spin_df['avg_total_time'], 
         marker='^', label='Spin Lock', linewidth=2)
ax2.set_xlabel('Number of Threads', fontsize=12)
ax2.set_ylabel('Average Total Time (seconds)', fontsize=12)
ax2.set_title('Performance Comparison: All Methods', fontsize=14, fontweight='bold')
ax2.legend(fontsize=10)
ax2.grid(True, alpha=0.3)

# Adjust layout and save
plt.tight_layout()
plt.savefig('performance_comparison.png', dpi=300, bbox_inches='tight')
print("Plot saved as 'performance_comparison.png'")
plt.show()
