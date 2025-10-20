#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <errno.h>

#define MAX_COMPONENTS 100
#define MAX_LINE_LENGTH 512
#define MAX_COMMAND_ARGS 32
#define MAX_NAME_LENGTH 64
#define BUFFER_SIZE 4096

typedef enum {
    TYPE_NODE,
    TYPE_PIPE,
    TYPE_CONCATENATE,
    TYPE_STDERR,
    TYPE_FILE
} ComponentType;

typedef struct {
    char name[MAX_NAME_LENGTH];
    ComponentType type;
    
    char command[MAX_LINE_LENGTH];
    char from[MAX_NAME_LENGTH];
    char to[MAX_NAME_LENGTH];
    char filename[MAX_NAME_LENGTH];
    int parts_count;
    char *parts[MAX_COMMAND_ARGS];

    pid_t pid;
    int output_fd; 
} Component;

Component components[MAX_COMPONENTS];
int component_count = 0;

Component* find_component(const char *name) {
    for (int i = 0; i < component_count; i++) {
        if (strcmp(components[i].name, name) == 0) {
            return &components[i];
        }
    }
    return NULL;
}

void strip_quotes(char *s) {
    size_t len = strlen(s);
    if (len >= 2) {
        if ((s[0] == '\'' && s[len - 1] == '\'') ||
            (s[0] == '"' && s[len - 1] == '"')) {
            memmove(s, s + 1, len - 2);
            s[len - 2] = '\0';
        }
    }
}

void parse_command(const char *command_str, char *argv[]) {
    char *s = strdup(command_str);
    char *token;
    int i = 0;

    token = strtok(s, " \t\n");
    while (token != NULL && i < MAX_COMMAND_ARGS - 1) {
        char *arg = strdup(token);
        strip_quotes(arg);
        argv[i] = arg;
        i++;
        token = strtok(NULL, " \t\n");
    }
    argv[i] = NULL;
    
    free(s);
}

int parse_flow_file(const char *filename) {
    FILE *file = fopen(filename, "r");
    if (!file) {
        perror("Error opening flow file");
        return 0;
    }

    char line[MAX_LINE_LENGTH];
    Component *current_comp = NULL;

    while (fgets(line, MAX_LINE_LENGTH, file)) {
        if (line[0] == '#' || line[0] == '\n' || line[0] == '\r') {
            continue;
        }

        line[strcspn(line, "\n")] = 0;

        char *key = strtok(line, "=");
        char *value = strtok(NULL, "");

        if (!key || !value) {
            continue;
        }

        while (*value == ' ' || *value == '\t') value++;
        size_t len = strlen(value);
        while (len > 0 && (value[len-1] == ' ' || value[len-1] == '\t')) {
            value[--len] = '\0';
        }

        if (strcmp(key, "node") == 0 || strcmp(key, "pipe") == 0 ||
            strcmp(key, "concatenate") == 0 || strcmp(key, "stderr") == 0 ||
            strcmp(key, "file") == 0) {
            
            if (component_count >= MAX_COMPONENTS) {
                fprintf(stderr, "Maximum component count reached.\n");
                break;
            }
            
            current_comp = &components[component_count];
            current_comp->output_fd = -1;
            current_comp->pid = 0;
            current_comp->parts_count = 0;
            
            strncpy(current_comp->name, value, MAX_NAME_LENGTH - 1);
            current_comp->name[MAX_NAME_LENGTH - 1] = '\0';

            if (strcmp(key, "node") == 0) current_comp->type = TYPE_NODE;
            else if (strcmp(key, "pipe") == 0) current_comp->type = TYPE_PIPE;
            else if (strcmp(key, "concatenate") == 0) current_comp->type = TYPE_CONCATENATE;
            else if (strcmp(key, "stderr") == 0) current_comp->type = TYPE_STDERR;
            else if (strcmp(key, "file") == 0) current_comp->type = TYPE_FILE;
            
            component_count++;
            
        } else if (current_comp) {
            if (strcmp(key, "command") == 0) {
                strncpy(current_comp->command, value, MAX_LINE_LENGTH - 1);
            } else if (strcmp(key, "from") == 0) {
                strncpy(current_comp->from, value, MAX_NAME_LENGTH - 1);
            } else if (strcmp(key, "to") == 0) {
                strncpy(current_comp->to, value, MAX_NAME_LENGTH - 1);
            } else if (strcmp(key, "parts") == 0) {
                current_comp->parts_count = atoi(value);
            } else if (strcmp(key, "name") == 0 && current_comp->type == TYPE_FILE) {
                strncpy(current_comp->filename, value, MAX_NAME_LENGTH - 1);
            } else if (strncmp(key, "part_", 5) == 0) {
                int part_index = atoi(key + 5);
                if (part_index >= 0 && part_index < MAX_COMMAND_ARGS && part_index < current_comp->parts_count) {
                    current_comp->parts[part_index] = strdup(value);
                }
            }
        }
    }

    fclose(file);
    return 1;
}

int run_node_process(Component *node, int input_fd, int output_fd, int is_stderr_capture) {
    pid_t pid = fork();
    if (pid == -1) {
        perror("fork failed");
        return -1;
    }

    if (pid == 0) {
        
        if (input_fd != -1) {
            if (dup2(input_fd, STDIN_FILENO) == -1) {
                perror("dup2 STDIN failed");
                _exit(1);
            }
            close(input_fd);
        }

        
        if (output_fd != -1) {
            if (dup2(output_fd, STDOUT_FILENO) == -1) {
                perror("dup2 STDOUT failed");
                _exit(1);
            }
            close(output_fd);
        }

        
        if (is_stderr_capture) {
            if (dup2(STDOUT_FILENO, STDERR_FILENO) == -1) {
                perror("dup2 STDERR failed");
                _exit(1);
            }
        }
        
        
        char *argv[MAX_COMMAND_ARGS];
        parse_command(node->command, argv);

        execvp(argv[0], argv);
        
        
        perror("execvp failed");
        fprintf(stderr, "Failed command: %s\n", node->command);
        _exit(1);
    }

    
    node->pid = pid;
    return pid;
}

int execute_component(Component *comp, int input_fd_override, int force_new_execution) {
    if (!comp) {
        fprintf(stderr, "Error: Referenced component is NULL.\n");
        return -1;
    }

    
    if (!force_new_execution && comp->output_fd != -1) {
        return comp->output_fd;
    }
    
    
    int input_fd = -1;
    int output_pipe[2] = {-1, -1};
    int pid = -1;

    switch (comp->type) {
        case TYPE_FILE:
        {
            if (comp->output_fd != -1) return comp->output_fd;
            
            
            int fd = open(comp->filename, O_RDONLY);
            if (fd == -1) {
                perror("Error opening input file (TYPE_FILE)");
                return -1;
            }
            comp->output_fd = fd;
            return fd;
        }

        case TYPE_NODE:
        case TYPE_STDERR:
        {
            if (pipe(output_pipe) == -1) {
                perror("pipe failed for NODE/STDERR");
                return -1;
            }
            
            
            input_fd = (input_fd_override != -1) ? input_fd_override : -1;

            
            int is_stderr_capture = (comp->type == TYPE_STDERR);

            
            Component *node_to_run = comp;
            if (comp->type == TYPE_STDERR) {
                node_to_run = find_component(comp->from);
                if (!node_to_run || node_to_run->type != TYPE_NODE) {
                    fprintf(stderr, "Error: STDERR source '%s' is not a NODE.\n", comp->from);
                    close(output_pipe[0]); close(output_pipe[1]);
                    return -1;
                }
            }
            
            
            pid = run_node_process(node_to_run, input_fd, output_pipe[1], is_stderr_capture);

            
            if (pid != -1) {
                close(output_pipe[1]);
                
                
                if (!force_new_execution) {
                    comp->output_fd = output_pipe[0];
                } else {
                    
                }
                return output_pipe[0];
            } else {
                close(output_pipe[0]);
                close(output_pipe[1]);
                return -1;
            }
        }

        case TYPE_PIPE:
        {
            
            Component *from_comp = find_component(comp->from);
            if (!from_comp) {
                fprintf(stderr, "Error: PIPE source '%s' not found.\n", comp->from);
                return -1;
            }
            
            
            
            input_fd = execute_component(from_comp, -1, 0);
            if (input_fd == -1) {
                fprintf(stderr, "Error: PIPE source '%s' execution failed.\n", comp->from);
                return -1;
            }
            
            
            Component *to_comp = find_component(comp->to);
            if (!to_comp) {
                close(input_fd);
                fprintf(stderr, "Error: PIPE destination '%s' not found.\n", comp->to);
                return -1;
            }
            
            
            
            int final_output_fd = execute_component(to_comp, input_fd, 0);
            
            
            if (input_fd != -1) close(input_fd);
            
            
            return final_output_fd;
        }

        case TYPE_CONCATENATE:
        {
            
            if (pipe(output_pipe) == -1) {
                perror("pipe failed for CONCATENATE");
                return -1;
            }
            
            
            for (int i = 0; i < comp->parts_count; i++) {
                Component *part_comp = find_component(comp->parts[i]);
                if (!part_comp) {
                    fprintf(stderr, "Error: CONCATENATE part_%d ('%s') not found.\n", i, comp->parts[i]);
                    close(output_pipe[0]); close(output_pipe[1]);
                    return -1;
                }
                
                
                int part_output_fd = execute_component(part_comp, -1, 1); 
                if (part_output_fd == -1) {
                    fprintf(stderr, "Warning: CONCATENATE part_%d ('%s') failed, skipping.\n", i, comp->parts[i]);
                    continue; 
                }
                
                
                pid_t cat_pid = fork();
                if (cat_pid == -1) {
                    perror("fork failed for CONCATENATE cat streamer");
                    close(output_pipe[0]); close(output_pipe[1]);
                    return -1;
                }
                
                if (cat_pid == 0) {
                    
                    close(output_pipe[0]);

                    
                    if (dup2(part_output_fd, STDIN_FILENO) == -1) {
                        perror("dup2 STDIN failed in CAT streamer");
                        _exit(1);
                    }
                    close(part_output_fd);

                    
                    if (dup2(output_pipe[1], STDOUT_FILENO) == -1) {
                        perror("dup2 STDOUT failed in CAT streamer");
                        _exit(1);
                    }
                    close(output_pipe[1]);
                    
                    
                    execlp("/bin/cat", "cat", (char *)NULL);
                    perror("execlp failed in CAT streamer");
                    _exit(1);
                }
                
                
                close(part_output_fd);
                
                
                int status;
                waitpid(cat_pid, &status, 0);
            }
            
            
            close(output_pipe[1]); 
            
            
            comp->output_fd = output_pipe[0];
            return output_pipe[0];
        }
        
        default:
            fprintf(stderr, "Error: Unknown component type for '%s'.\n", comp->name);
            return -1;
    }
}

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <flow_file> <final_action_name>\n", argv[0]);
        return 1;
    }

    const char *flow_file = argv[1];
    const char *final_action_name = argv[2];

    if (!parse_flow_file(flow_file)) {
        fprintf(stderr, "Failed to parse flow file.\n");
        return 1;
    }

    Component *final_comp = find_component(final_action_name);
    if (!final_comp) {
        fprintf(stderr, "Error: Final action '%s' not found in flow file.\n", final_action_name);
        return 1;
    }

    int final_output_fd = execute_component(final_comp, -1, 0);

    if (final_output_fd == -1) {
        fprintf(stderr, "Execution of final action failed.\n");
        return 1;
    }

    
    if (final_output_fd != STDOUT_FILENO) {
        char buffer[BUFFER_SIZE];
        ssize_t bytes_read;
        
        
        while ((bytes_read = read(final_output_fd, buffer, BUFFER_SIZE)) > 0) {
            ssize_t bytes_written = write(STDOUT_FILENO, buffer, bytes_read);
            if (bytes_written == -1) {
                perror("Error writing to stdout");
                break;
            }
        }
        if (bytes_read == -1) {
            perror("Error reading from pipe/file");
        }

        
        close(final_output_fd);
    }
    
    
    for (int i = 0; i < component_count; i++) {
        if (components[i].pid > 0) {
            int status;
            waitpid(components[i].pid, &status, 0);
        }
    }

    return 0;
}
