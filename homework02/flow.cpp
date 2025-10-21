#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <map>
#include <set>
#include <unistd.h>
#include <sys/wait.h>
#include <cstring>
#include <cstdlib>

using namespace std;

// Component type constants
const string NODE = "node";
const string PIPE = "pipe";
const string CONCATENATE = "concatenate";
const string STDERR = "stderr";
const string FILE_COMPONENT = "file";

struct Node {
    string name;
    string command;
};

struct Pipe {
    string name;
    string from;
    string to;
};

struct Concatenate {
    string name;
    int parts;
    vector<string> partNames;
};

struct Stderr {
    string name;
    string from;  // Always a node name
};

struct File {
    string name;
    string filePath;
};

class FlowGraph {
public:
    map<string, Node> nodes;
    vector<Pipe> pipes;
    vector<Concatenate> concatenates;
    vector<Stderr> stderrs;  // New stderr components
    vector<File> files;  // File components
    map<string, vector<string>> adjList;
};

// Helper function to parse command string into argv array
// Potentially needs work
vector<char*> parseCommand(const string& command) {
    vector<char*> argv;
    string token;
    bool inQuotes = false;
    char quoteChar = '\0';
    string current;

    for (size_t i = 0; i < command.size(); ++i) {
        char c = command[i];
        if (inQuotes) {
            if (c == quoteChar) {
                inQuotes = false;
            } else {
                current += c;
            }
        } else {
            if (c == '\'' || c == '"') {
                inQuotes = true;
                quoteChar = c;
            } else if (isspace(c)) {
                if (!current.empty()) {
                    char* arg = new char[current.size() + 1];
                    strcpy(arg, current.c_str());
                    argv.push_back(arg);
                    current.clear();
                }
            } else {
                current += c;
            }
        }
    }

    // Add the last token if any
    if (!current.empty()) {
        char* arg = new char[current.size() + 1];
        strcpy(arg, current.c_str());
        argv.push_back(arg);
    }

    argv.push_back(nullptr); // Null-terminate for execvp
    return argv;
}

// Helper function to free parsed command memory
void freeCommand(vector<char*>& argv) {
    for (size_t i = 0; i < argv.size() - 1; ++i) {
        delete[] argv[i];
    }
}

// Parse the .flow file and populate the component vectors along with the adjacency list to indicate the relationship
void parseFlowFile(const string& filename, FlowGraph& graph) {
    ifstream infile(filename);
    if (!infile.is_open()) {
        cerr << "Error: Filename '" << filename << "' does not exist" << endl;
        exit(1);
    }
    string line;
    Node currentNode;
    Pipe currentPipe;
    Concatenate currentConcat;
    Stderr currentStderr;
    File currentFile;
    string lastComponentType = ""; // Track last component type
    string lastNodeName = "";

    while (getline(infile, line)) {
        string keyword, arg;
        size_t pos = line.find('=');
        if (pos != string::npos) {
            keyword = line.substr(0, pos);
            arg = line.substr(pos + 1);
        } else {
            continue; // skip invalid line
        }

        if (keyword == NODE) {
            currentNode = Node{arg, ""};
            graph.nodes[arg] = currentNode;
            lastComponentType = NODE;
            lastNodeName = arg;
        }
        else if (keyword == "command") {
            if (!lastNodeName.empty()) {
                graph.nodes[lastNodeName].command = arg;
            }
        }
        else if (keyword == PIPE) {
            currentPipe = Pipe{arg, "", ""};
            graph.pipes.push_back(currentPipe);
            lastComponentType = PIPE;
        }
        else if (keyword == "from") {
            if (lastComponentType == PIPE) {
                graph.pipes.back().from = arg;
            } else if (lastComponentType == STDERR) {
                graph.stderrs.back().from = arg;
            }
        }
        else if (keyword == "to") {
            if (lastComponentType == PIPE) {
                graph.pipes.back().to = arg;
                graph.adjList[graph.pipes.back().from].push_back(arg);
            }
        }
        else if (keyword == CONCATENATE) {
            currentConcat = Concatenate{arg, 0, {}};
            graph.concatenates.push_back(currentConcat);
            lastComponentType = CONCATENATE;
        }
        else if (keyword == "parts") {
            int parts = stoi(arg);
            if (!graph.concatenates.empty()) {
                graph.concatenates.back().parts = parts;
            }
        }
        else if (keyword.find("part") == 0) {
            if (!graph.concatenates.empty()) {
                graph.concatenates.back().partNames.push_back(arg);
            }
        }
        else if (keyword == STDERR) {
            currentStderr = Stderr{arg, ""};
            graph.stderrs.push_back(currentStderr);
            lastComponentType = STDERR;
        }
        else if (keyword == FILE_COMPONENT) {
            currentFile = File{arg, ""};
            graph.files.push_back(currentFile);
            lastComponentType = FILE_COMPONENT;
        }
        else if (keyword == "name") {
            if (lastComponentType == FILE_COMPONENT) {
                graph.files.back().filePath = arg;
            }
        }
    }
}

// Process spawning helpers for recursive component execution

// Spawn a single node, wiring optional stdin/stdout via provided fds
pid_t spawnNodeProcess(const Node& node, int in_fd = -1, int out_fd = -1) {
    vector<char*> argv = parseCommand(node.command);
    pid_t pid = fork();
    if (pid == 0) {
        // Child process
        if (in_fd != -1) {
            dup2(in_fd, STDIN_FILENO);
            close(in_fd);
        }
        if (out_fd != -1) {
            dup2(out_fd, STDOUT_FILENO);
            close(out_fd);
        }
        execvp(argv[0], argv.data());
        _exit(1);
    } else if (pid > 0) {
        // Parent process
        freeCommand(argv);
        return pid;
    } else {
        freeCommand(argv);
        return -1;
    }
}

// Recursively spawn any component (node/pipe/concatenate). Returns all leaf PIDs
vector<pid_t> spawnComponent(const string& componentName, const FlowGraph& graph, int in_fd = -1, int out_fd = -1, set<string>* visitedPtr = nullptr) {
    vector<pid_t> pids;

    // Initialize visited set if this is the top-level call
    bool isRoot = false;
    if (visitedPtr == nullptr) { // Need this check since the first call is made without the ptr being passed
        visitedPtr = new set<string>();
        isRoot = true;
    }

    // Detect circular reference
    if (visitedPtr->count(componentName)) {
        exit(1);
    }

    // Mark current component as visited
    visitedPtr->insert(componentName);

    // Node
    auto nodeIt = graph.nodes.find(componentName);
    if (nodeIt != graph.nodes.end()) {
        pid_t pid = spawnNodeProcess(nodeIt->second, in_fd, out_fd);
        if (pid > 0) pids.push_back(pid);
        
        // Unmark this component before returning
        visitedPtr->erase(componentName);
        
        // Clean up if this was the top-level call
        if (isRoot) {
            delete visitedPtr;
        }
        
        return pids;
    }

    // Stderr component
    for (const Stderr& stderrComp : graph.stderrs) {
        if (stderrComp.name == componentName) {
            // Find the source node
            auto sourceNodeIt = graph.nodes.find(stderrComp.from);
            if (sourceNodeIt != graph.nodes.end()) {
                // Spawn the source node with stderr redirected to stdout
                vector<char*> argv = parseCommand(sourceNodeIt->second.command);
                pid_t pid = fork();
                if (pid == 0) {
                    // Child process
                    if (in_fd != -1) {
                        dup2(in_fd, STDIN_FILENO);
                        close(in_fd);
                    }
                    if (out_fd != -1) {
                        dup2(out_fd, STDOUT_FILENO);
                        close(out_fd);
                    }
                    // Redirect stderr to stdout so stderr output goes through the pipe
                    dup2(STDOUT_FILENO, STDERR_FILENO);
                    execvp(argv[0], argv.data());
                    _exit(1);
                } else if (pid > 0) {
                    freeCommand(argv);
                    pids.push_back(pid);
                } else {
                    freeCommand(argv);
                }
            }
            
            // Unmark this component before returning
            visitedPtr->erase(componentName);
            
            // Clean up if this was the top-level call
            if (isRoot) {
                delete visitedPtr;
            }
            
            return pids;
        }
    }

    // File component
    for (const File& fileComp : graph.files) {
        if (fileComp.name == componentName) {
            // Open and read the file, then write contents to output
            ifstream file(fileComp.filePath);
            if (!file.is_open()) {
                cerr << "Error: Cannot open file '" << fileComp.filePath << "'" << endl;
                
                // Unmark this component before returning
                visitedPtr->erase(componentName);
                
                // Clean up if this was the top-level call
                if (isRoot) {
                    delete visitedPtr;
                }
                
                return pids;
            }
            
            // Determine output file descriptor
            int output_fd = (out_fd != -1) ? out_fd : STDOUT_FILENO;
            
            // Read file content and write to output
            // Use a simpler approach: read the entire file and write it as-is
            file.seekg(0, ios::end);
            size_t fileSize = file.tellg();
            file.seekg(0, ios::beg);
            
            if (fileSize > 0) {
                vector<char> buffer(fileSize);
                file.read(buffer.data(), fileSize);
                write(output_fd, buffer.data(), fileSize);
            }
            file.close();
            
            // Unmark this component before returning
            visitedPtr->erase(componentName);
            
            // Clean up if this was the top-level call
            if (isRoot) {
                delete visitedPtr;
            }
            
            return pids;
        }
    }

    // Pipe (component -> component)
    for (const Pipe& pipeComp : graph.pipes) {
        if (pipeComp.name == componentName) {
            int mid[2];
            if (::pipe(mid) == -1) {
                // Unmark this component before returning
                visitedPtr->erase(componentName);
                
                // Clean up if this was the top-level call
                if (isRoot) {
                    delete visitedPtr;
                }
                
                return pids;
            }
            // Left side writes to mid[1]
            vector<pid_t> left = spawnComponent(pipeComp.from, graph, in_fd, mid[1], visitedPtr);
            close(mid[1]);
            // Right side reads from mid[0]
            vector<pid_t> right = spawnComponent(pipeComp.to, graph, mid[0], out_fd, visitedPtr);
            close(mid[0]);
            pids.insert(pids.end(), left.begin(), left.end());
            pids.insert(pids.end(), right.begin(), right.end());
            
            // Unmark this component before returning
            visitedPtr->erase(componentName);
            
            // Clean up if this was the top-level call
            if (isRoot) {
                delete visitedPtr;
            }
            
            return pids;
        }
    }

    // Concatenation: execute parts sequentially, each outputting to stdout
    for (const Concatenate& concat : graph.concatenates) {
        if (concat.name == componentName) {
            if (concat.partNames.empty()) return pids;
            // Execute each part independently and sequentially
            for (size_t i = 0; i < concat.partNames.size(); ++i) {
                vector<pid_t> partPids = spawnComponent(concat.partNames[i], graph, in_fd, out_fd, visitedPtr);
                // Wait for this part to complete before starting the next
                int status;
                for (pid_t pid : partPids) {
                    if (pid > 0) {
                        waitpid(pid, &status, 0);
                    }
                }
                pids.insert(pids.end(), partPids.begin(), partPids.end());
            }
            
            // Unmark this component before returning
            visitedPtr->erase(componentName);
            
            // Clean up if this was the top-level call
            if (isRoot) {
                delete visitedPtr;
            }
            
            return pids;
        }
    }

    // Unknown component, do nothing
    
    // Unmark this component before returning
    visitedPtr->erase(componentName);

    // Clean up if this was the top-level call
    if (isRoot) {
        delete visitedPtr;
    }

    return pids;
}


// Main execution dispatcher recursive
void executeComponent(const string& componentName, const FlowGraph& graph) {
    bool isNode = graph.nodes.find(componentName) != graph.nodes.end();
    bool isPipe = false, isConcat = false, isStderr = false, isFile = false;
    for (const Pipe& p : graph.pipes) if (p.name == componentName) { isPipe = true; break; }
    for (const Concatenate& c : graph.concatenates) if (c.name == componentName) { isConcat = true; break; }
    for (const Stderr& s : graph.stderrs) if (s.name == componentName) { isStderr = true; break; }
    for (const File& f : graph.files) if (f.name == componentName) { isFile = true; break; }

    if (!isNode && !isPipe && !isConcat && !isStderr && !isFile) {
        cerr << "Error: Component '" << componentName << "' not found" << endl;
        return;
    }

    vector<pid_t> pids = spawnComponent(componentName, graph);
    int status;
    for (pid_t pid : pids) {
        if (pid > 0) {
            waitpid(pid, &status, 0);
        }
    }
}

// For debugging only - print out all components and relationships in the flow graph
void printGraph(const FlowGraph& graph) {
    cout << "Nodes:\n";
    for (const auto& pair : graph.nodes) {
        cout << "  " << pair.second.name << " runs " << pair.second.command << "\n";
    }
    cout << "Pipes:\n";
    for (const auto& pipe : graph.pipes) {
        cout << "  " << pipe.name << " from " << pipe.from << " to " << pipe.to << "\n";
    }
    cout << "Concatenations:\n";
    for (const auto& concat : graph.concatenates) {
        cout << "  " << concat.name << " parts=" << concat.parts << " [";
        for (size_t i = 0; i < concat.partNames.size(); ++i) {
            cout << concat.partNames[i];
            if (i < concat.partNames.size() - 1) cout << ", ";
        }
        cout << "]\n";
    }
    cout << "Stderr Components:\n";
    for (const auto& stderrComp : graph.stderrs) {
        cout << "  " << stderrComp.name << " from " << stderrComp.from << "\n";
    }
    cout << "File Components:\n";
    for (const auto& fileComp : graph.files) {
        cout << "  " << fileComp.name << " file " << fileComp.filePath << "\n";
    }
    cout << "Adjacency List:\n";
    for (const auto& entry : graph.adjList) {
        cout << "  " << entry.first << " -> ";
        for (auto& neighbor : entry.second) cout << neighbor << " ";
        cout << "\n";
    }
}

int main(int argc, char* argv[]) {
    if (argc != 3) {
        cerr << "Usage: " << argv[0] << " <flowfile> <component_name>" << endl;
        return 1;
    }
    
    FlowGraph graph;
    parseFlowFile(argv[1], graph);
    
    // printGraph(graph);
    
    // Execute the specified component
    executeComponent(argv[2], graph);
    
    return 0;
}
 