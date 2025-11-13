#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <direct.h>
#include <io.h>
#include <ctype.h>

#define MAX_COMMAND_LENGTH 1024
#define MAX_ARGS 64
#define MAX_HISTORY 100
#define MAX_PATH_LENGTH 1024

// Global variables
char history_commands[MAX_HISTORY][MAX_COMMAND_LENGTH];
int history_count = 0;
char last_directory[MAX_PATH_LENGTH] = "";

// Function declarations
void execute_command(char *command);
void parse_command(char *command, char **args);
void add_to_history(const char *command);
void display_history();
void change_directory(char **args);
void print_working_directory();
void clear_screen();
void handle_exit();
char *read_input();
void handle_pipes_and_redirection(char *command);
int execute_single_command(char **args);
void handle_batch_commands(char *filename);
void show_help();
void list_directory(char **args);
void make_directory(char **args);
void remove_directory(char **args);
void copy_file(char **args);
void delete_file(char **args);
void type_file(char **args);
void find_string(char **args);
void get_environment_variable(char **args);
void set_environment_variable(char **args);

// Simple input function
char *read_input()
{
    static char buffer[MAX_COMMAND_LENGTH];
    char cwd[MAX_PATH_LENGTH];

    if (_getcwd(cwd, sizeof(cwd)) == NULL)
    {
        strcpy(cwd, "unknown");
    }

    printf("\033[1;32m%s\033[0m> ", cwd);
    fflush(stdout);

    if (fgets(buffer, MAX_COMMAND_LENGTH, stdin) == NULL)
    {
        return NULL; // Ctrl+Z or error
    }

    // Remove newline character
    buffer[strcspn(buffer, "\n")] = 0;
    return buffer;
}

// Built-in commands
int is_builtin_command(char *command)
{
    char *builtins[] = {
        "cd", "exit", "pwd", "history", "clear", "cls",
        "dir", "mkdir", "rmdir", "md", "rd",
        "copy", "del", "erase", "type", "find",
        "set", "echo", "help", "pushd", "popd", NULL};

    for (int i = 0; builtins[i] != NULL; i++)
    {
        if (_stricmp(command, builtins[i]) == 0)
        {
            return 1;
        }
    }
    return 0;
}

// Execute built-in commands
void execute_builtin(char **args)
{
    if (_stricmp(args[0], "cd") == 0)
    {
        change_directory(args);
    }
    else if (_stricmp(args[0], "exit") == 0)
    {
        handle_exit();
    }
    else if (_stricmp(args[0], "pwd") == 0)
    {
        print_working_directory();
    }
    else if (_stricmp(args[0], "history") == 0)
    {
        display_history();
    }
    else if (_stricmp(args[0], "clear") == 0 || _stricmp(args[0], "cls") == 0)
    {
        clear_screen();
    }
    else if (_stricmp(args[0], "dir") == 0)
    {
        list_directory(args);
    }
    else if (_stricmp(args[0], "mkdir") == 0 || _stricmp(args[0], "md") == 0)
    {
        make_directory(args);
    }
    else if (_stricmp(args[0], "rmdir") == 0 || _stricmp(args[0], "rd") == 0)
    {
        remove_directory(args);
    }
    else if (_stricmp(args[0], "copy") == 0)
    {
        copy_file(args);
    }
    else if (_stricmp(args[0], "del") == 0 || _stricmp(args[0], "erase") == 0)
    {
        delete_file(args);
    }
    else if (_stricmp(args[0], "type") == 0)
    {
        type_file(args);
    }
    else if (_stricmp(args[0], "find") == 0)
    {
        find_string(args);
    }
    else if (_stricmp(args[0], "set") == 0)
    {
        set_environment_variable(args);
    }
    else if (_stricmp(args[0], "echo") == 0)
    {
        // Handle echo command
        for (int i = 1; args[i] != NULL; i++)
        {
            printf("%s ", args[i]);
        }
        printf("\n");
    }
    else if (_stricmp(args[0], "help") == 0)
    {
        show_help();
    }
    else if (_stricmp(args[0], "pushd") == 0)
    {
        // Save current directory
        if (_getcwd(last_directory, sizeof(last_directory)) != NULL)
        {
            change_directory(args);
        }
    }
    else if (_stricmp(args[0], "popd") == 0)
    {
        // Restore last directory
        if (strlen(last_directory) > 0)
        {
            char *popd_args[] = {"cd", last_directory, NULL};
            change_directory(popd_args);
            last_directory[0] = '\0'; // Clear saved directory
        }
        else
        {
            printf("No directory stored.\n");
        }
    }
}

// Enhanced change_directory function
void change_directory(char **args)
{
    if (args[1] == NULL)
    {
        // No argument, go to home directory
        char *home = getenv("USERPROFILE");
        if (home != NULL)
        {
            if (_chdir(home) != 0)
            {
                perror("cd");
            }
        }
    }
    else
    {
        // Combine all arguments to handle spaces in directory names
        char path[MAX_COMMAND_LENGTH] = "";
        for (int i = 1; args[i] != NULL; i++)
        {
            if (i > 1)
            {
                strcat(path, " ");
            }
            strcat(path, args[i]);
        }

        // Handle special cases
        if (strcmp(path, "\\") == 0 || strcmp(path, "cd\\") == 0)
        {
            // Go to root of current drive
            char current_drive[4];
            if (_getcwd(current_drive, sizeof(current_drive)) != NULL)
            {
                char root_path[4] = {current_drive[0], ':', '\\', '\0'};
                if (_chdir(root_path) != 0)
                {
                    perror("cd");
                }
            }
        }
        else if (strlen(path) == 2 && path[1] == ':')
        {
            // Drive letter only (e.g., "D:")
            char drive_path[4] = {path[0], ':', '\\', '\0'};
            if (_chdir(drive_path) != 0)
            {
                // Drive might not exist or be inaccessible
                printf("The system cannot find the drive specified.\n");
            }
        }
        else if (strcmp(path, "..") == 0)
        {
            // Go up one directory
            if (_chdir("..") != 0)
            {
                perror("cd");
            }
        }
        else if (strncmp(path, "..\\", 3) == 0)
        {
            // Handle relative paths starting with ..
            if (_chdir(path) != 0)
            {
                perror("cd");
            }
        }
        else
        {
            // Normal directory change
            if (_chdir(path) != 0)
            {
                printf("The system cannot find the path specified.\n");
            }
        }
    }
}

// Print working directory
void print_working_directory()
{
    char cwd[MAX_PATH_LENGTH];
    if (_getcwd(cwd, sizeof(cwd)) != NULL)
    {
        printf("%s\n", cwd);
    }
    else
    {
        perror("pwd");
    }
}

// Clear screen
void clear_screen()
{
    system("cls");
}

// Exit handler
void handle_exit()
{
    printf("Goodbye!\n");
    exit(0);
}

// Add command to history
void add_to_history(const char *command)
{
    if (history_count < MAX_HISTORY)
    {
        strncpy(history_commands[history_count], command, MAX_COMMAND_LENGTH - 1);
        history_commands[history_count][MAX_COMMAND_LENGTH - 1] = '\0';
        history_count++;
    }
    else
    {
        // Shift history if full
        for (int i = 1; i < MAX_HISTORY; i++)
        {
            strcpy(history_commands[i - 1], history_commands[i]);
        }
        strncpy(history_commands[MAX_HISTORY - 1], command, MAX_COMMAND_LENGTH - 1);
        history_commands[MAX_HISTORY - 1][MAX_COMMAND_LENGTH - 1] = '\0';
    }
}

// Display command history
void display_history()
{
    printf("Command History:\n");
    for (int i = 0; i < history_count; i++)
    {
        printf("%d: %s\n", i + 1, history_commands[i]);
    }
}

// Enhanced parse_command function
void parse_command(char *command, char **args)
{
    char *token;
    int i = 0;
    int in_quote = 0;
    char *start = command;

    // Skip leading spaces
    while (*command == ' ' || *command == '\t')
    {
        command++;
    }
    start = command;

    while (*command && i < MAX_ARGS - 1)
    {
        if (*command == '"')
        {
            in_quote = !in_quote;
            if (!in_quote)
            {
                // End of quoted string
                *command = '\0';
                args[i++] = start;
                start = command + 1;
            }
            else
            {
                // Start of quoted string
                start = command + 1;
            }
        }
        else if ((*command == ' ' || *command == '\t') && !in_quote)
        {
            // Space outside quotes - end of argument
            if (command > start)
            {
                *command = '\0';
                args[i++] = start;
            }
            start = command + 1;
        }
        command++;
    }

    // Handle last argument
    if (command > start)
    {
        args[i++] = start;
    }
    args[i] = NULL;
}

// Execute external commands
void execute_external_command(char **args)
{
    // Build command string for system() call
    char command[MAX_COMMAND_LENGTH] = "";
    for (int i = 0; args[i] != NULL; i++)
    {
        // Add quotes around arguments with spaces
        if (strchr(args[i], ' ') != NULL)
        {
            strcat(command, "\"");
            strcat(command, args[i]);
            strcat(command, "\"");
        }
        else
        {
            strcat(command, args[i]);
        }
        if (args[i + 1] != NULL)
        {
            strcat(command, " ");
        }
    }

    int result = system(command);
    if (result == -1)
    {
        perror("system");
    }
}

// Handle command sequencing with semicolon
void handle_command_sequence(char *command)
{
    char sequence[MAX_COMMAND_LENGTH][MAX_COMMAND_LENGTH];
    char command_copy[MAX_COMMAND_LENGTH];
    char *token;
    int i = 0;

    strcpy(command_copy, command);
    token = strtok(command_copy, ";");
    while (token != NULL && i < MAX_COMMAND_LENGTH)
    {
        // Trim whitespace
        char *trimmed = token;
        while (*trimmed == ' ' || *trimmed == '\t')
        {
            trimmed++;
        }
        char *end = trimmed + strlen(trimmed) - 1;
        while (end > trimmed && (*end == ' ' || *end == '\t' || *end == '\n'))
        {
            *end = '\0';
            end--;
        }

        if (strlen(trimmed) > 0)
        {
            strcpy(sequence[i], trimmed);
            i++;
        }
        token = strtok(NULL, ";");
    }

    // Execute each command in sequence
    for (int j = 0; j < i; j++)
    {
        execute_command(sequence[j]);
    }
}

// Handle background execution
int handle_background_execution(char *command)
{
    int len = strlen(command);
    int background = 0;

    // Remove trailing whitespace and check for &
    while (len > 0 && (command[len - 1] == ' ' || command[len - 1] == '\t' || command[len - 1] == '\n'))
    {
        len--;
    }

    if (len > 0 && command[len - 1] == '&')
    {
        background = 1;
        command[len - 1] = '\0';

        while (len > 1 && (command[len - 2] == ' ' || command[len - 2] == '\t'))
        {
            command[len - 2] = '\0';
            len--;
        }
    }

    return background;
}

// File and directory operations
void list_directory(char **args)
{
    char command[MAX_COMMAND_LENGTH] = "dir";
    for (int i = 1; args[i] != NULL; i++)
    {
        strcat(command, " ");
        strcat(command, args[i]);
    }
    system(command);
}

void make_directory(char **args)
{
    if (args[1] == NULL)
    {
        printf("The syntax of the command is incorrect.\n");
        return;
    }

    char command[MAX_COMMAND_LENGTH] = "mkdir ";
    for (int i = 1; args[i] != NULL; i++)
    {
        strcat(command, " ");
        strcat(command, args[i]);
    }
    system(command);
}

void remove_directory(char **args)
{
    if (args[1] == NULL)
    {
        printf("The syntax of the command is incorrect.\n");
        return;
    }

    char command[MAX_COMMAND_LENGTH] = "rmdir ";
    for (int i = 1; args[i] != NULL; i++)
    {
        strcat(command, " ");
        strcat(command, args[i]);
    }
    system(command);
}

void copy_file(char **args)
{
    if (args[1] == NULL || args[2] == NULL)
    {
        printf("The syntax of the command is incorrect.\n");
        return;
    }

    char command[MAX_COMMAND_LENGTH] = "copy ";
    for (int i = 1; args[i] != NULL; i++)
    {
        strcat(command, " ");
        strcat(command, args[i]);
    }
    system(command);
}

void delete_file(char **args)
{
    if (args[1] == NULL)
    {
        printf("The syntax of the command is incorrect.\n");
        return;
    }

    char command[MAX_COMMAND_LENGTH] = "del ";
    for (int i = 1; args[i] != NULL; i++)
    {
        strcat(command, " ");
        strcat(command, args[i]);
    }
    system(command);
}

void type_file(char **args)
{
    if (args[1] == NULL)
    {
        printf("The syntax of the command is incorrect.\n");
        return;
    }

    char command[MAX_COMMAND_LENGTH] = "type ";
    for (int i = 1; args[i] != NULL; i++)
    {
        strcat(command, " ");
        strcat(command, args[i]);
    }
    system(command);
}

void find_string(char **args)
{
    if (args[1] == NULL)
    {
        printf("The syntax of the command is incorrect.\n");
        return;
    }

    char command[MAX_COMMAND_LENGTH] = "find ";
    for (int i = 1; args[i] != NULL; i++)
    {
        strcat(command, " ");
        strcat(command, args[i]);
    }
    system(command);
}

void set_environment_variable(char **args)
{
    if (args[1] == NULL)
    {
        // Show all environment variables
        system("set");
    }
    else
    {
        char command[MAX_COMMAND_LENGTH] = "set ";
        for (int i = 1; args[i] != NULL; i++)
        {
            strcat(command, " ");
            strcat(command, args[i]);
        }
        system(command);
    }
}

void show_help()
{
    printf("Windows Shell Help\n");
    printf("Built-in commands:\n");
    printf("  cd, pwd, exit, history, clear/cls, help\n");
    printf("  dir, mkdir/md, rmdir/rd, copy, del/erase, type, find, set, echo\n");
    printf("  pushd, popd (directory stack)\n");
    printf("Features:\n");
    printf("  Command sequencing with ;\n");
    printf("  Background execution with &\n");
    printf("  Command history\n");
    printf("  Quoted arguments with spaces\n");
}

// Handle batch files
void handle_batch_commands(char *filename)
{
    FILE *file = fopen(filename, "r");
    if (file == NULL)
    {
        printf("Could not open file: %s\n", filename);
        return;
    }

    char line[MAX_COMMAND_LENGTH];
    while (fgets(line, sizeof(line), file))
    {
        // Remove newline
        line[strcspn(line, "\n")] = 0;

        // Skip empty lines and comments
        if (strlen(line) == 0 || line[0] == ':' || (line[0] == 'r' && line[1] == 'e' && line[2] == 'm'))
        {
            continue;
        }

        printf("[BATCH] %s\n", line);
        execute_command(line);
    }

    fclose(file);
}

// Main command execution function
void execute_command(char *command)
{
    if (command == NULL || strlen(command) == 0)
    {
        return;
    }

    // Skip leading whitespace
    while (*command == ' ' || *command == '\t')
    {
        command++;
    }

    // Check for batch file execution
    if (strstr(command, ".bat") != NULL || strstr(command, ".cmd") != NULL)
    {
        handle_batch_commands(command);
        return;
    }

    // Add to history
    add_to_history(command);

    // Check for command sequencing
    if (strstr(command, ";") != NULL)
    {
        handle_command_sequence(command);
        return;
    }

    // Handle background execution
    int background = handle_background_execution(command);

    char *args[MAX_ARGS];
    char command_copy[MAX_COMMAND_LENGTH];
    strcpy(command_copy, command);
    parse_command(command_copy, args);

    if (args[0] == NULL)
    {
        return; // Empty command
    }

    if (is_builtin_command(args[0]))
    {
        execute_builtin(args);
    }
    else
    {
        if (background)
        {
            // Background execution
            char bg_command[MAX_COMMAND_LENGTH + 10];
            snprintf(bg_command, sizeof(bg_command), "start /B %s", command);
            system(bg_command);
            printf("[Background process started]\n");
        }
        else
        {
            // Foreground execution
            execute_external_command(args);
        }
    }
}

// Main shell loop
int main()
{
    printf("Welcome to Enhanced Windows Shell!\n");
    printf("Type 'help' for available commands, 'exit' to quit.\n\n");

    // Initialize last directory
    last_directory[0] = '\0';

    while (1)
    {
        char *command = read_input();

        if (command == NULL)
        {
            printf("\n");
            handle_exit(); // Handle Ctrl+Z
        }

        if (strlen(command) > 0)
        {
            execute_command(command);
        }
    }

    return 0;
}