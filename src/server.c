#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <errno.h>
#include <string.h>
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <pthread.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <dirent.h>
//#include "../include/lines.h"
//#include "../include/rcp.h"

// Mutex global variables
pthread_mutex_t mutex_message;
pthread_cond_t cond_message;
int message_not_copied = 1;

// Host global variable
char *host;

// ========== AUXILIARY FUNCTIONS ==========
int remove_directory(char *path) {
    DIR *dir;
    struct dirent *entry;
    char filepath[PATH_MAX];

    // Open the directory
    if ((dir = opendir(path)) == NULL) {
        perror("opendir");
        return -1;
    }

    // Iterate through the directory entries
    while ((entry = readdir(dir)) != NULL) {
        // Skip the "." and ".." entries
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }

        // Construct the full path of the entry
        snprintf(filepath, sizeof(filepath), "%s/%s", path, entry->d_name);

        // Remove the entry directory
        if (remove(filepath) == -1) {
            perror("remove");
            closedir(dir);
            return -1;
        }
    }

    // Close the directory
    closedir(dir);

    // Remove the empty directory itself
    if (rmdir(path) == -1) {
        perror("rmdir");
        return -1;
    }

    return 0;
}

// ========== SERVICES ==========

// REGISTER
int s_register(char *username) {
    // Define a path for the user's directory
    char user_dir[10 + 256];
    sprintf(user_dir, ".users/%s", username);

    // Check if the users directory already exists
    if (access("./users", F_OK) == -1) {
        // Create the users directory if it doesn't exist
        if (mkdir("./users", 0777) == -1) {
            perror("Error creating users directory");
            return 2;   // Error creating users directory
        }
    }

    // Check if the user is already registered (i.e., if the user's directory already exists)
    if (access(user_dir, F_OK) != -1) {
        return 1;   // User already registered
    }

    // Register the user by creating a directory for them
    if (mkdir(user_dir, 0777) == -1) {
        perror("Error creating user directory");
        return 2;   // Error creating user directory
    } else {
        return 0;   // User registered successfully
    }
}

// UNREGISTER
int s_unregister(char *username) {
    // Define a path for the user's directory
    char user_dir[10 + 256];
    sprintf(user_dir, "./users/%s", username);

    // Check if the user is registered (i.e., if the user's directory exists)
    if (access(user_dir, F_OK) == -1) {
        return 1;   // User not registered
    }

    // Unregister the user by removing their directory and its contents
    if (remove_directory(user_dir) == -1) {
        return 2;   // Error removing user directory
    } else {
        return 0;   // User unregistered successfully
    }
}

// CONNECT
int s_connect(char *username, char *client_ip, char *client_port) {
    // Define a path for the user's directory
    // TODO: Consider using snprintf instead of sprintf to avoid potential buffer overflows
    char user_dir[10 + 256];
    sprintf(user_dir, "./users/%s", username);

    // Check if the user is registered (i.e., if the user's directory exists)
    if (access(user_dir, F_OK) == -1) {
        return 1;   // User not registered
    }

    // Define a path for the user's address file
    char user_address_file[10 + 256];
    sprintf(user_address_file, "%s/addr", user_dir);

    // Check if the user is connected (i.e., if the user's address file exists)
    if (access(user_address_file, F_OK) != -1) {
        return 2;   // User already connected
    }

    // Create a file to store the client's IP and port
    FILE *file = fopen(user_address_file, "w");
    if (file == NULL) {
        perror("Error opening user address file");
        return 3;   // Error opening user address file
    }

    // Write the client's IP and port to the file
    // TODO: Consider encrypting IP and port information for security
    if (fprintf(file, "%s:%s\n", client_ip, client_port) < 0) {
        perror("Error writing to user address file");
        fclose(file);
        return 3;   // Error writing to user address file
    }

    // Close the file
    fclose(file);

    return 0;   // User connected successfully
}

// DISCONNECT
int s_disconnect(char *username) {
    // Define a path for the user's directory
    char user_dir[10 + 256];
    sprintf(user_dir, "./users/%s", username);

    // Check if the user is registered (i.e., if the user's directory exists)
    if (access(user_dir, F_OK) == -1) {
        return 1;   // User not registered
    }

    // Define a path for the user's address file
    char user_address_file[10 + 256];
    sprintf(user_address_file, "%s/addr", user_dir);

    // Check if the user is connected (i.e., if the user's address file exists)
    if (access(user_address_file, F_OK) == -1) {
        return 2;   // User not connected
    }

    // Remove the user's address file to disconnect them
    if (remove(user_address_file) == -1) {
        perror("Error removing user address file");
        return 3;   // Error removing user address file
    }

    return 0;   // User disconnected successfully
}

// PUBLISH
int s_publish(char *username, char *filename, char *file_content) {
    // Define a path for the user's directory
    char user_dir[10 + 256];
    sprintf(user_dir, "./users/%s", username);

    // Check if the user is registered (i.e., if the user's directory exists)
    if (access(user_dir, F_OK) == -1) {
        return 1;   // User not registered
    }

    // Define a path for the user's address file
    char user_address_file[10 + 256];
    sprintf(user_address_file, "%s/addr", user_dir);

    // Check if the user is connected (i.e., if the user's address file exists)
    if (access(user_address_file, F_OK) == -1) {
        return 2;   // User not connected
    }

    // Define a path for the user's file to publish
    char user_file[sizeof(user_dir) + 256];
    sprintf(user_file, "%s/%s", user_dir, filename);

    // Check if the file already exists
    if (access(user_file, F_OK) != -1) {
        return 3;   // File already exists
    }

    // Create and write the file content to the user's file
    FILE *file = fopen(user_file, "w");
    if (file == NULL) {
        perror("Error opening user file");
        return 4;   // Error opening user file
    }

    // Write the file content to the user's file
    if (fputs(file_content, file) == EOF) {
        perror("Error writing to user file");
        fclose(file);
        return 4;   // Error writing to user file
    }

    // Close the file
    fclose(file);

    return 0;   // File published successfully
}

// DELETE
int s_delete(char *username, char *filename) {
    // Define a path for the user's directory
    char user_dir[10 + 256];
    sprintf(user_dir, "./users/%s", username);

    // Check if the user is registered (i.e., if the user's directory exists)
    if (access(user_dir, F_OK) == -1) {
        return 1;   // User not registered
    }

    // Define a path for the user's address file
    char user_address_file[10 + 256];
    sprintf(user_address_file, "%s/addr", user_dir);

    // Check if the user is connected (i.e., if the user's address file exists)
    if (access(user_address_file, F_OK) == -1) {
        return 2;   // User not connected
    }

    // Define a path for the user's file to delete
    char user_file[sizeof(user_dir) + 256];
    sprintf(user_file, "%s/%s", user_dir, filename);

    // Check if the file exists
    if (access(user_file, F_OK) == -1) {
        return 3;   // File does not exist
    }

    // Remove the user's file to delete it
    if (remove(user_file) == -1) {
        perror("Error removing user file");
        return 4;   // Error removing user file
    }

    return 0;   // File deleted successfully
}

// LIST_USERS
// TODO: This function doesn't do much. Maybe it should take over a responsibility or be removed.
int s_list_users(char *username) {
    // Define a path for the user's directory
    char user_dir[10 + 256];
    sprintf(user_dir, "./users/%s", username);

    // Check if the user is registered (i.e., if the user's directory exists)
    if (access(user_dir, F_OK) == -1) {
        return 1;   // User not registered
    }

    // Define a path for the user's address file
    char user_address_file[10 + 256];
    sprintf(user_address_file, "%s/addr", user_dir);

    // Check if the user is connected (i.e., if the user's address file exists)
    if (access(user_address_file, F_OK) == -1) {
        return 2;   // User not connected
    }

    return 0;   // User is registered and connected and therefore can list users
}

//LIST_CONTENT
// TODO: This function also doesn't do much. Maybe it should take over a responsibility or be removed.
int s_list_content(char *username, char *target_user) {
    // Define a path for the user's directory
    char user_dir[10 + 256];
    sprintf(user_dir, "./users/%s", username);

    // Check if the user is registered (i.e., if the user's directory exists)
    if (access(user_dir, F_OK) == -1) {
        return 1;   // User not registered
    }

    // Define a path for the user's address file
    char user_address_file[10 + 256];
    sprintf(user_address_file, "%s/addr", user_dir);

    // Check if the user is connected (i.e., if the user's address file exists)
    if (access(user_address_file, F_OK) == -1) {
        return 2;   // User not connected
    }

    // Define a path for the target user's directory
    char target_user_dir[10 + 256];
    sprintf(target_user_dir, "./users/%s", target_user);

    // Check if the target user is registered (i.e., if the target user's directory exists)
    if (access(target_user_dir, F_OK) == -1) {
        return 3;   // Target user not registered
    }

    return 0;   // User is registered and connected and target user is registered and therefore its content can be listed
}

// TODO: Consider just refactoring the code to integrate these functions directly into the services without real responsibilities.
// ========== FUNCTIONS THAT SEND MESSAGES ==========
void send_users_list(int newsd) {
    // Define the path to the users directory
    const char *users_dir = "./users";

    // Open the users directory
    DIR *dir = opendir(users_dir);
    if (dir == NULL) {
        perror("opendir");
        return;
    }

    // Define a variable to count the number of connected users
    int user_count = 0;

    // Count the number of connected users
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        // Skip the "." and ".." entries
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }
        
        // Define a path for the user's directory
        char user_dir[sizeof(users_dir) + 256];
        sprintf(user_dir, "%s/%s", users_dir, entry->d_name);

        // Define a path for the user's address file
        char user_address_file[sizeof(user_dir) + 256];
        sprintf(user_address_file, "%s/addr", user_dir);

        // Check if the user is connected (i.e., if the user's address file exists)
        if (access(user_address_file, F_OK) == -1) {
            continue;
        }

        user_count++;   // We only count connected users
    }
    
    // Send the number of connected users to the client so that it knows how many usernames to expect
    // TODO: This current approach only works for up to 9 users. Consider sending the number as a string or using a different approach to handle more users.
    char user_count_to_send = '0' + user_count;   // Convert the integer to a character
    if (send(newsd, &user_count_to_send, sizeof(user_count_to_send), 0) == -1) {
        perror("send");
        return;
    }

    // Reset the directory stream to the beginning
    rewinddir(dir);

    // Send the usernames of the connected users to the client
    while ((entry = readdir(dir)) != NULL) {
        // Skip the "." and ".." entries
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }

        // Define a path for the user's directory
        char user_dir[sizeof(users_dir) + 256];
        sprintf(user_dir, "%s/%s", users_dir, entry->d_name);

        // Define a path for the user's address file
        char user_address_file[sizeof(user_dir) + 256];
        sprintf(user_address_file, "%s/addr", user_dir);

        // Check if the user is connected (i.e., if the user's address file exists)
        if (access(user_address_file, F_OK) == -1) {
            continue;
        }

        // Read the ip address and port from the user's address file
        FILE *file = fopen(user_address_file, "r");

        if (file == NULL) {
            perror("Error opening user address file");
            continue;
        } else {
            char line[24], ip[16], port[6];

            if (fgets(line, sizeof(line), file) != NULL) {
                // Parse the line to extract the IP address and port
                char *token = strtok(line, ":");

                if (token != NULL) {
                    strcpy(ip, token);
                    token = strtok(NULL, ":");

                    if (token != NULL) {
                        strcpy(port, token);
                        
                        // Send the username to the client
                        if (sendMessage(newsd, entry->d_name, strlen(entry->d_name) + 1) == -1) {
                            perror("sendMessage");
                            return;
                        }

                        // Send the IP address to the client
                        if (sendMessage(newsd, ip, strlen(ip) + 1) == -1) {
                            perror("sendMessage");
                            return;
                        }

                        // Send the port to the client
                        if (sendMessage(newsd, port, strlen(port) + 1) == -1) {
                            perror("sendMessage");
                            return;
                        }

                        // Close the file after reading
                        fclose(file);
                        
                    } else {
                        perror("Error parsing port from user address file");
                        fclose(file);
                        closedir(dir);
                        return;
                    }

                } else {
                    perror("Error parsing IP from user address file");
                    fclose(file);
                    closedir(dir);
                    return;
                }

            } else {
                perror("Error reading from user address file");
                fclose(file);
                closedir(dir);
                return;
            }
        }
    }

    // Close the directory
    closedir(dir);
}
