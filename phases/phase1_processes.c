#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define MAX_TASKS 10
#define MAX_LEN 256
#define MAX_ARGS 32

typedef struct {
    char cmd[MAX_LEN];
    pid_t pid;
    int exit_status;
} Task;

static void run_task(int id, const char *command) {
    char buf[MAX_LEN];
    char *args[MAX_ARGS];
    int argc = 0;

    strcpy(buf, command);
    for (char *tok = strtok(buf, " \t"); tok && argc < MAX_ARGS - 1; tok = strtok(NULL, " \t")) {
        args[argc++] = tok;
    }
    args[argc] = NULL;

    if (argc == 0) _exit(2);

    printf("[Child] Task ID: %d | PID: %ld | PPID: %ld\n", id, (long)getpid(), (long)getppid());
    printf("[Child] Executing: %s\n", command);
    fflush(stdout);

    execvp(args[0], args);
    perror("[Child] execvp failed");
    _exit(127);
}

int main(void) {
    Task tasks[MAX_TASKS];
    int count = 0;
    char input[MAX_LEN];

    printf("=====================================\n");
    printf("        Mini OS Task Manager\n");
    printf("               Phase 1\n");
    printf("=====================================\n");
    printf("[Controller] Parent PID: %ld\n", (long)getpid());
    printf("[Controller] Parent PPID: %ld\n\n", (long)getppid());
    printf("Enter at least two Linux commands (e.g., ls -l, date, whoami, pwd).\n");
    printf("Type 'run' when finished:\n\n");

    while (count < MAX_TASKS) {
        printf("Task %d > ", count + 1);
        if (!fgets(input, sizeof(input), stdin)) break;

        input[strcspn(input, "\n")] = '\0';
        if (strcmp(input, "run") == 0) break;
        if (input[0] == '\0') {
            printf("Empty input. Please enter a command.\n");
            continue;
        }

        strcpy(tasks[count].cmd, input);
        tasks[count].pid = -1;
        tasks[count].exit_status = -1;
        count++;
    }

    if (count == MAX_TASKS) {
        printf("\nMaximum number of tasks (%d) reached.\n", MAX_TASKS);
    }
    if (count < 2) {
        fprintf(stderr, "\nAt least two tasks are required for this demonstration.\n");
        return EXIT_FAILURE;
    }

    printf("\n[Controller] Submitted %d tasks. Creating child processes...\n", count);
    fflush(stdout);

    for (int i = 0; i < count; i++) {
        pid_t pid = fork();
        if (pid < 0) {
            perror("[Controller] fork failed");
            break;
        }
        if (pid == 0) {
            run_task(i + 1, tasks[i].cmd);
        }
        tasks[i].pid = pid;
        printf("[Controller] Created child for Task %d: PID = %ld\n", i + 1, (long)pid);
    }

    for (int i = 0; i < count; i++) {
        int status;
        if (tasks[i].pid <= 0) continue;

        if (waitpid(tasks[i].pid, &status, 0) > 0) {
            if (WIFEXITED(status))
                tasks[i].exit_status = WEXITSTATUS(status);
            else if (WIFSIGNALED(status))
                tasks[i].exit_status = 128 + WTERMSIG(status);

            printf("[Controller] Reaped child PID %ld for Task %d\n", (long)tasks[i].pid, i + 1);
        }
    }

    printf("\n========== Execution Summary ==========\n");
    printf("%-8s %-12s %-14s %-15s\n", "Task", "Child PID", "Exit Status", "Result");
    printf("--------------------------------------------------\n");

    for (int i = 0; i < count; i++) {
        if (tasks[i].pid <= 0 || tasks[i].exit_status == -1) {
            printf("%-8d %-12s %-14s %-15s\n", i + 1, "-", "-", "Not created");
        } else {
            printf("%-8d %-12ld %-14d %-15s\n",
                   i + 1, (long)tasks[i].pid, tasks[i].exit_status,
                   tasks[i].exit_status == 0 ? "Success" : "Failed");
        }
    }

    printf("\n[Controller] All created child processes have been handled.\n");
    printf("[Controller] Parent PID: %ld | Parent PPID: %ld\n", (long)getpid(), (long)getppid());

    return EXIT_SUCCESS;
}
