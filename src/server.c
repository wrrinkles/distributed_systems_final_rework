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
        closedir(dir);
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

void send_user_content(int newsd, char *target_user) {
    // Define a path for the target user's directory
    char target_user_dir[10 + 256];
    sprintf(target_user_dir, "./users/%s", target_user);

    // Open the target user's directory
    DIR *dir = opendir(target_user_dir);
    if (dir == NULL) {
        perror("opendir");
        return;
    }

    // Count the number of files in the target user's directory
    int file_count = 0;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        // Skip the "." and ".." entries
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }
        file_count++;
    }

    // Send the number of files to the client so that it knows how many filenames to expect
    // TODO: Same problem as in send_users_list. Consider changing this approach.
    char file_count_to_send = '0' + file_count;   // Convert the integer to a character
    if (send(newsd, &file_count_to_send, sizeof(file_count_to_send), 0) == -1) {
        perror("send");
        closedir(dir);
        return;
    }

    // Reset the directory stream to the beginning
    rewinddir(dir);

    // Send the filenames of the target user's files to the client
    while ((entry = readdir(dir)) != NULL) {
        // Skip the "." and ".." entries
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }

        // Define the path for the target user's file
        char target_user_file[sizeof(target_user_dir) + 256];
        sprintf(target_user_file, "%s/%s", target_user_dir, entry->d_name);

        // Attempt to open the target user's file
        FILE *file = fopen(target_user_file, "r");
        if (file == NULL) {
            perror("Error opening target user's file");
            closedir(dir);
            return;
        } else {
            // Read the content of the target user's file
            char file_content[256];  // Assuming the file content will not exceed 256 bytes; consider dynamically allocating memory for larger files later
            size_t bytes_read = fread(file_content, sizeof(char), sizeof(file_content), file);
            if (bytes_read > 0) {
                // Ensure the content is null-terminated
                file_content[bytes_read] = '\0';

                // Send the filename to the client
                if (sendMessage(newsd, entry->d_name, strlen(entry->d_name) + 1) == -1) {
                    perror("sendMessage");
                    fclose(file);
                    closedir(dir);
                    return;
                }

                // Send the file content to the client
                if (sendMessage(newsd, file_content, bytes_read + 1) == -1) {
                    perror("sendMessage");
                    fclose(file);
                    closedir(dir);
                    return;
                }
            } else {
                perror("Error reading from target user's file");
                fclose(file);
                closedir(dir);
                return;
            }

            // Close the file after reading
            fclose(file);
        }
    }

    // Close the directory
    closedir(dir);
}

// TODO: Finish RCP functions
// ========== RPC FUNCTIONS ==========


// ========== THREAD MANAGEMENT FUNCTIONS ==========
void* handle_client(void *arg) {
    // Lock the mutex to ensure exclusive access to users directory (critical section)
    pthread_mutex_lock(&mutex_message);

    // Cast the argument to an integer pointer and dereference it to get the socket descriptor
    int newsd = *((int *)arg);

    // Define a variable to hold the result of the service call
    int res;

    // Define a buffer to hold the results of the list content service
    char list_content_results[256];

    // Define a buffer to hold the received message
    char service[16];

    // Read the service name from the client
    if (readLine(newsd, service, sizeof(service)) == -1) {
        // Return an error if the service name could not be read
        perror("readLine");

        // Wake up any waiting threads before returning
        message_not_copied = 0;
        pthread_cond_signal(&cond_message);
        pthread_mutex_unlock(&mutex_message);

        // Return NULL to indicate that the thread has finished execution
        pthread_exit(NULL);
    }

    // Update the interface for the user
    printf("OPERATION FROM USER\n");

    // Call the appropriate service based on the received service name
    if (strcmp(service, "REGISTER") == 0) {     // Handle the REGISTER service
        // Read the datetime from the client
        char datetime[20];

        if (readLine(newsd, datetime, sizeof(datetime)) != -1) {
            // Read the username from the client
            char username[256];

            if (readLine(newsd, username, sizeof(username)) != -1) {
                // Call the s_register function to register the user
                res = s_register(username);
                
                // Call the rpc1 function to log the operation
                rpc1(username, service, datetime);
            } else {
                perror("readLine");
                res = 2;   // Error reading username
            }
        } else {
            perror("readLine");
            res = 2;   // Error reading datetime
        }

    } else if (strcmp(service, "UNREGISTER") == 0) {   // Handle the UNREGISTER service
        // Read the datetime from the client
        char datetime[20];

        if (readLine(newsd, datetime, sizeof(datetime)) != -1) {
            // Read the username from the client
            char username[256];

            if (readLine(newsd, username, sizeof(username)) != -1) {
                // Call the s_unregister function to unregister the user
                res = s_unregister(username);

                // Call the rpc1 function to log the operation
                rpc1(username, service, datetime);
            } else {
                perror("readLine");
                res = 2;   // Error reading username
            }
        } else {
            perror("readLine");
            res = 2;   // Error reading datetime
        }

    } else if (strcmp(service, "CONNECT") == 0) {      // Handle the CONNECT service
        // Read the datetime from the client
        char datetime[20];

        if (readLine(newsd, datetime, sizeof(datetime)) != -1) {
            // Read the username from the client
            char username[256];

            if (readLine(newsd, username, sizeof(username)) != -1) {
                // Read the client IP from the client
                char client_ip[16];

                if (readLine(newsd, client_ip, sizeof(client_ip)) != -1) {
                    // Read the client port from the client
                    char client_port[6];

                    if (readLine(newsd, client_port, sizeof(client_port)) != -1) {
                        // Call the s_connect function to connect the user
                        res = s_connect(username, client_ip, client_port);

                        // Call the rpc1 function to log the operation
                        rpc1(username, service, datetime);
                    } else {
                        perror("readLine");
                        res = 2;   // Error reading client port
                    }
                } else {
                    perror("readLine");
                    res = 2;   // Error reading client IP
                }
            } else {
                perror("readLine");
                res = 2;   // Error reading username
            }
        } else {
            perror("readLine");
            res = 2;   // Error reading datetime
        }

    } else if (strcmp(service, "DISCONNECT") == 0) {   // Handle the DISCONNECT service
        // Read the datetime from the client
        char datetime[20];

        if (readLine(newsd, datetime, sizeof(datetime)) != -1) {
            // Read the username from the client
            char username[256];

            if (readLine(newsd, username, sizeof(username)) != -1) {
                // Call the s_disconnect function to disconnect the user
                res = s_disconnect(username);

                // Call the rpc1 function to log the operation
                rpc1(username, service, datetime);
            } else {
                perror("readLine");
                res = 2;   // Error reading username
            }
        } else {
            perror("readLine");
            res = 2;   // Error reading datetime
        }
    
    } else if (strcmp(service, "PUBLISH") == 0) {      // Handle the PUBLISH service
        // Read the datetime from the client
        char datetime[20];

        if (readLine(newsd, datetime, sizeof(datetime)) != -1) {
            // Read the username from the client
            char username[256];

            if (readLine(newsd, username, sizeof(username)) != -1) {
                // Read the filename from the client
                char filename[256];

                if (readLine(newsd, filename, sizeof(filename)) != -1) {
                    // Read the file content from the client
                    char file_content[256];

                    if (readLine(newsd, file_content, sizeof(file_content)) != -1) {
                        // Call the s_publish function to publish the file
                        res = s_publish(username, filename, file_content);

                        // Call the rpc2 function to log the operation
                        rpc2(username, filename, service, datetime);
                    } else {
                        perror("readLine");
                        res = 4;   // Error reading file content
                    }
                } else {
                    perror("readLine");
                    res = 4;   // Error reading filename
                }
            } else {
                perror("readLine");
                res = 4;   // Error reading username
            }
        } else {
            perror("readLine");
            res = 4;   // Error reading datetime
        }

    } else if (strcmp(service, "DELETE") == 0) {       // Handle the DELETE service
        // Read the datetime from the client
        char datetime[20];

        if (readLine(newsd, datetime, sizeof(datetime)) != -1) {
            // Read the username from the client
            char username[256];

            if (readLine(newsd, username, sizeof(username)) != -1) {
                // Read the filename from the client
                char filename[256];

                if (readLine(newsd, filename, sizeof(filename)) != -1) {
                    // Call the s_delete function to delete the file
                    res = s_delete(username, filename);

                    // Call the rpc2 function to log the operation
                    rpc2(username, filename, service, datetime);
                } else {
                    perror("readLine");
                    res = 4;   // Error reading filename
                }
            } else {
                perror("readLine");
                res = 4;   // Error reading username
            }
        } else {
            perror("readLine");
            res = 4;   // Error reading datetime
        }

    } else if (strcmp(service, "LIST_USERS") == 0) {   // Handle the LIST_USERS service
        // Read the datetime from the client
        char datetime[20];

        if (readLine(newsd, datetime, sizeof(datetime)) != -1) {
            // Read the username from the client
            char username[256];

            if (readLine(newsd, username, sizeof(username)) != -1) {
                // Call the s_list_users function to list the users
                res = s_list_users(username);

                // Call the rpc1 function to log the operation
                rpc1(username, service, datetime);
            } else {
                perror("readLine");
                res = 4;   // Error reading username
            }
        } else {
            perror("readLine");
            res = 4;   // Error reading datetime
        }
    
    } else if (strcmp(service, "LIST_CONTENT") == 0) { // Handle the LIST_CONTENT service
        // Read the datetime from the client
        char datetime[20];

        if (readLine(newsd, datetime, sizeof(datetime)) != -1) {
            // Read the username from the client
            char username[256];

            if (readLine(newsd, username, sizeof(username)) != -1) {
                // Read the target username from the client
                char target_user[256];

                if (readLine(newsd, target_user, sizeof(target_user)) != -1) {
                    // Call the s_list_content function to list the content of the target user
                    res = s_list_content(username, target_user);

                    // Call the rpc1 function to log the operation
                    rpc1(username, service, datetime);

                    // If the operation was successful, copy the target username to the list_content_results buffer
                    if (res == 0) {
                        strcpy(list_content_results, target_user);
                    }

                } else {
                    perror("readLine");
                    res = 4;   // Error reading target username
                }
            } else {
                perror("readLine");
                res = 4;   // Error reading username
            }
        } else {
            perror("readLine");
            res = 4;   // Error reading datetime
        }
    }

    // Send the result of the service call back to the client
    char service_res = '0' + res;   // Convert the integer result to a character
    if (sendMessage(newsd, &service_res, sizeof(service_res)) == -1) {
        // Return an error if the result could not be sent
        perror("sendMessage");

        // Wake up any waiting threads before returning
        message_not_copied = 0;
        pthread_cond_signal(&cond_message);
        pthread_mutex_unlock(&mutex_message);

        // Return NULL to indicate that the thread has finished execution
        pthread_exit(NULL);
    }

    // If the service was LIST_USERS or LIST_CONTENT and was successful, send the appropriate data back to the client
    if (res == 0) {
        if (strcmp(service, "LIST_USERS") == 0) {
            send_users_list(newsd);
        } else if (strcmp(service, "LIST_CONTENT") == 0) {
            send_user_content(newsd, list_content_results);
        }
    }

    // Wake up any waiting threads before returning
    message_not_copied = 0;
    pthread_cond_signal(&cond_message);
    pthread_mutex_unlock(&mutex_message);

    // Return NULL to indicate that the thread has finished execution
    pthread_exit(NULL);
}

// ========== MAIN ==========
int main(int argc, char*argv[]) {
    // Define variables and structures necessary for sockets
    int sd;
    int newsd;
    int val;
    int err;
    socklen_t size;
    struct sockaddr_in server_addr, client_addr;

    // Validate arguments
    if (argc != 3) {
        perror("Usage: ./server -p <port>\nExample: ./server -p 8080");
        exit(1);
    }

    // Define server port
    int server_port = atoi(argv[2]);

    // Create socket
    sd = socket(AF_INET, SOCK_STREAM, 0);
    if (sd < 0) {
        perror("socket error");
        exit(1);
    }

    // Socket configurations
    val = 1;
    err = setsockopt(sd, SOL_SOCKET, SO_REUSEADDR, (char *) &val, sizeof(int));
    if (err < 0) {
        perror("setsockopt");
        exit(1);
    }

    // Define server address
    bzero((char *)&server_addr, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(server_port);
    server_addr.sin_addr.s_addr = inet_addr("127.0.0.1");   // Default IP address for localhost

    // Bind socket
    err = bind(sd, (const struct sockaddr *)&server_addr, sizeof(server_addr));
    if (err < 0) {
        perror("bind");
        exit(1);
    }

    // Listen for incoming connections
    err = listen(sd, SOMAXCONN);
    if (err < 0) {
        perror("listen");
        exit(1);
    }

    size = sizeof(client_addr);

    // Define thread variables and their attributes
    pthread_t thread_id;
    pthread_attr_t t_attr;
    pthread_mutex_init(&mutex_message, NULL);
    pthread_cond_init(&cond_message, NULL);
    pthread_attr_init(&t_attr);
    pthread_attr_setdetachstate(&t_attr, PTHREAD_CREATE_DETACHED);

    // Update user interface
    printf("s> Init server %s:%d\n", inet_ntoa(server_addr.sin_addr), ntohs(server_addr.sin_port));

    // Catch petitions from clients
    while (1) {
        // Update user interface
        printf("s> ");

        // Accept incoming connection
        newsd = accept(sd, (struct sockaddr *)&client_addr, (socklen_t *)&size);

        // If a connection fails, the server continues to listen for connections from clients
        if (newsd < 0) {
            perror("accept");
        } else {
            // On success, we launch a thread that will be responsible for handling the client's request
            if (pthread_create(&thread_id, &t_attr, (void *)handle_client, (void *)&newsd) == 0) {
                // We wait for the thread to copy the message
                pthread_mutex_lock(&mutex_message);
                while (message_not_copied) {
                    pthread_cond_wait(&cond_message, &mutex_message);
                }
                message_not_copied = 1;
                pthread_mutex_unlock(&mutex_message);
            }
        }

        // Close new socket descriptor
        close(newsd);
    }
    
    // Close socket descriptor and finish
    close(sd);
    return 0;
}