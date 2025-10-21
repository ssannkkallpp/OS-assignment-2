
# Homework 2: Pipe Flow

The below is the design and implementation approach of our flow graph interpreter code.

To implement our flow graph interpreter, we model the flow components with structs – Node, Pipe, Concatenate, Stderr and File and store these as fields in the FlowGraph struct, along with an adjacency list (adjList) that maps each pipe’s from-endpoint to its downstream to-endpoints, populated while parsing pipes for debugging/inspection. 

parseFlowFile reads the key=value entries in the flow file, tracking the last component to populate fields correctly; 

parseCommand tokenizes command strings with quote handling and freeCommand frees argv memory for the corresponding command. 

spawnNodeProcess fork/execs a node with optional stdin/stdout redirection; spawnComponent is the recursive dispatcher for component types: node (spawn), pipe (create pipe(), wire left→right via dup2—i.e., connect the from component’s stdout to the to component’s stdin), concatenate (run parts sequentially with waits), and stderr (run a node with STDERR_FILENO redirected to STDOUT_FILENO). executeComponent validates the target, delegates to spawnComponent, and waitpid’s all children; 

spawnComponent which is the recursive dispatcher also contains a visiting set that tracks the current recursion path, detecting cycles by checking if a component is already being processed and terminating immediately with exit(1) to prevent infinite process spawning. 

printGraph dumps the model for debugging; main parses args, builds the graph, and runs the requested component. High level: parse the input → build graph → recursively execute using Unix primitives (fork, exec, dup2, pipe, waitpid).

I have added a rather lengthy test in your_test.flow where the same component (cat_foo) is executed multiple times in the same execution flow, depending on how people are checking for cyclic dependencies, this can potentially be flagged as a cyclic dependency where the expected behaviour is to terminate but in this case, it is a valid command. The component name to execute is combined_to_sort.



