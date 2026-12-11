#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/wait.h>

#define MAX_TASKS 10
#define NUM_WORKERS 2

typedef struct {
    int id;
    char cmd[32];
    char arg[32];
    int has_arg;
    int worker_id;
    pid_t pid;
    int exit_status;
} Task;

Task task_queue[MAX_TASKS];
int total_tasks = 0;
int next_task_index = 0;
pthread_mutex_t queue_mutex = PTHREAD_MUTEX_INITIALIZER;

void *worker_thread(void *arg) {
    int worker_id = *(int *)arg;

    while (1) {
        pthread_mutex_lock(&queue_mutex);
        if (next_task_index >= total_tasks) {
            pthread_mutex_unlock(&queue_mutex);
            break;
        }
        int idx = next_task_index++;
        Task current = task_queue[idx];
        printf("[Worker Thread %d] Picked Task %d (%s)\n",
               worker_id, current.id, current.cmd);
        pthread_mutex_unlock(&queue_mutex);

        pid_t pid = fork();
        if (pid < 0) {
            perror("Fork failed");
            pthread_mutex_lock(&queue_mutex);
            task_queue[idx].worker_id = worker_id;
            task_queue[idx].pid = -1;
            task_queue[idx].exit_status = -1;
            pthread_mutex_unlock(&queue_mutex);
        } else if (pid == 0) {
            if (current.has_arg) {
                char *args[] = {current.cmd, current.arg, NULL};
                execvp(args[0], args);
            } else {
                char *args[] = {current.cmd, NULL};
                execvp(args[0], args);
            }
            perror("Exec failed");
            _exit(1);
        } else {
            int status;
            waitpid(pid, &status, 0);
            int code = WIFEXITED(status) ? WEXITSTATUS(status) : -1;

            pthread_mutex_lock(&queue_mutex);
            task_queue[idx].worker_id = worker_id;
            task_queue[idx].pid = pid;
            task_queue[idx].exit_status = code;
            printf("[Worker Thread %d] Finished Task %d | Child PID: %d | Exit Status: %d\n",
                   worker_id, current.id, pid, code);
            pthread_mutex_unlock(&queue_mutex);
        }
    }

    return NULL;
}

int main(void) {
    int pipe_fd[2];
    if (pipe(pipe_fd) == -1) {
        perror("Pipe failed");
        exit(1);
    }

    printf("=== Mini OS Task Manager - Phase 2 (Controller PID: %d) ===\n", getpid());
    fflush(stdout);

    pid_t producer_pid = fork();
    if (producer_pid < 0) {
        perror("Fork failed");
        exit(1);
    } else if (producer_pid == 0) {
        close(pipe_fd[0]); 

        Task incoming[] = {
            {1, "ls", "", 0, 0, 0, -1},
            {2, "date", "", 0, 0, 0, -1},
            {3, "whoami", "", 0, 0, 0, -1},
            {4, "uname", "-s", 1, 0, 0, -1}
        };
        int count = 4;

        printf("[Producer Process PID: %d | PPID: %d] Sending %d tasks via IPC pipe...\n",
               getpid(), getppid(), count);
        fflush(stdout);
        if (write(pipe_fd[1], incoming, sizeof(incoming)) < 0) _exit(1);
        close(pipe_fd[1]);
        _exit(0);
    }

    close(pipe_fd[1]);
    ssize_t bytes_read = read(pipe_fd[0], task_queue, sizeof(task_queue));
    close(pipe_fd[0]);
    waitpid(producer_pid, NULL, 0);

    if (bytes_read > 0) {
        total_tasks = bytes_read / sizeof(Task);
        printf("[Controller PID: %d] Received %d tasks from pipe into Shared Queue.\n\n",
               getpid(), total_tasks);
    }

    pthread_t workers[NUM_WORKERS];
    int worker_ids[NUM_WORKERS];
    for (int i = 0; i < NUM_WORKERS; i++) {
        worker_ids[i] = i + 1;
        pthread_create(&workers[i], NULL, worker_thread, &worker_ids[i]);
    }

    /* Wait for all Worker Threads to complete */
    for (int i = 0; i < NUM_WORKERS; i++) {
        pthread_join(workers[i], NULL);
    }

    pthread_mutex_destroy(&queue_mutex);

    printf("\n%-8s %-12s %-10s %-10s %-12s\n",
           "Task ID", "Command", "Worker", "Child PID", "Exit Status");
    printf("--------------------------------------------------------\n");
    for (int i = 0; i < total_tasks; i++) {
        printf("%-8d %-12s Thread %-3d %-10d %-12d\n",
               task_queue[i].id,
               task_queue[i].cmd,
               task_queue[i].worker_id,
               task_queue[i].pid,
               task_queue[i].exit_status);
    }

    return 0;
}
