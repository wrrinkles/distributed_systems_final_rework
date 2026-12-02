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

