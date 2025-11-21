This is the folder containing the solutions for assignment 4. 

The answers to the questions along with the graphs for the plots are in homework4.pdf.

parallel_spin.c will only run on linux due to pthread_spin_t not being supported on macOS.

hashtable_results.csv contains the running time results using the mechansim described in the pdf for the original code. 

mutex_results.csv contains the running time results for the mutex code. 

spin_results.csv contains ther running time results for the spinlock code.

benchmark.sh contains the scripts to generate the above csv's.

plot_results.py contains the python code to plot the csv's above into 2 line plots.
