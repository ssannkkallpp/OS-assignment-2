Design Document: Implementing flow.c (OS Homework 2)
1. Overview
The goal is to implement a C program (flow.c) to read and execute a pipeline graph described in a proprietary .flow file format. The system orchestrates process chains like a shell, but supports graphs—not just linear pipelines—with nodes, pipes, concatenations, and advanced error/file redirection. The program will create the correct Unix processes and pipes to match the .flow description.

2. Key Data Structures
A. Node
Represents a Unix process (command).

Unique name.

Attributes:

name: string

command: string

B. Pipe
Connects the STDOUT of a source component to the STDIN of a destination.

Attributes:

name: string

from: string (source node/component)

to: string (destination node/component)

C. Concatenate
Streams outputs of multiple components, one after another.

Attributes:

name: string

parts: array of strings (component names)

D. Stderr
Captures a node's STDERR stream as a separate output.

Attributes:

name: string

from: string (node name)

E. [OPTIONAL] File
For input/output file sources (extra credit).

Attributes:

name: string

filename: string

All components can be modeled using C structures and stored in hashmaps or arrays for lookup by name.

3. Flow File Parsing
Write a parser for .flow files line-by-line.

Recognize keywords (node, command, pipe, from, to, concatenate, part, parts, stderr, file, name).

For each block, create and store the appropriate component (node, pipe, etc.).

Build a graph/structure representing the full dataflow, with edges and dependencies.

4. Execution Strategy
A. Topological Planning
Resolve dependencies:

If final action is pipe, recursively identify source and destination.

If concatenate, plan sequential execution.

Detect cycles and invalid flows.

B. Process Creation
For each node, use fork() and execvp() to spawn the process as described.

When a pipe is required:

Use pipe() syscall.

Redirect STDOUT of “from” to pipe’s write-end.

Redirect STDIN of “to” to pipe’s read-end.

For concatenate:

For each component, run and join output streams in order.

For stderr:

Redirect the node’s STDERR to a pipe and treat as STDOUT of that block.

C. File Redirection
For file components (extra credit), use open(), and connect as STDIN or STDOUT appropriately.

5. Main Program Design
Entry Point:
./flow <flowfile> <final_component>

Read and parse the flowfile.

Find the execution plan for the requested final_component.

Build the necessary pipes, processes, and redirections.

Spawn child processes using fork(), manage file descriptors.

Wait for all processes to finish; collect exit codes.

Handle errors robustly (invalid flowfile, missing components, deadlocks).

6. Error Handling
Print errors to STDERR if the flowfile has missing, duplicated, or cyclic components.

Each process spawned via execvp(), with proper checking and reporting.

Propagate errors according to stderr nodes specification (see example use cases in assignment).

7. Testing & Extensibility
Supply multiple .flow test files (filecount, complicated, yourtests).

Easily extend to add support for other nodes/features or new redirection types.

Write modular, well-commented code for each subsystem (parsing, execution, structure).

Here is a sample flow file

node=list_files
command=ls

node=word_count
command=wc

pipe=doit
from=list_files
to=word_count

Here is a sample structure layout

struct Node {
    char *name;
    char *command;
    int stdin_fd;    // file descriptor for input
    int stdout_fd;   // file descriptor for output
    int stderr_fd;   // file descriptor for error (optional)
    // ... other fields as needed
};

struct Pipe {
    char *name;
    char *from;      // source node/pipeline
    char *to;        // destination node/pipeline
    int fds[2];      // pipe file descriptors
};

struct Concatenate {
    char *name;
    int nparts;
    char **part_names; // names of components to concatenate
};

struct Flow {
    struct Node *nodes;
    int num_nodes;
    struct Pipe *pipes;
    int num_pipes;
    struct Concatenate *concatenates;
    int num_concatenates;
    // Add fields for error and file nodes if needed
};

