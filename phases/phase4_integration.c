#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/wait.h>

#define MAX_TASKS 10
#define NUM_WORKERS 2
#define MAX_FRAMES 16

typedef struct {
    int id;
    char cmd[32];
    char arg[32];
    int has_arg;
    int burst;
    int pages;
    int worker_id;
    pid_t pid;
    int exit_status;
    int frame_start;
    int start;
    int finish;
    int waiting;
    int turnaround;
} Task;

Task task_queue[MAX_TASKS];
int total_tasks = 0;
int next_task_index = 0;
int clock_time = 0;
int frames[MAX_FRAMES];
int used_frames = 0;
pthread_mutex_t queue_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mem_mutex = PTHREAD_MUTEX_INITIALIZER;

/* Reserve pages for one task, return the first frame it got */
int allocate_memory(int task_id, int pages) {
    pthread_mutex_lock(&mem_mutex);
    if (used_frames + pages > MAX_FRAMES) {
        pthread_mutex_unlock(&mem_mutex);
        return -1;
    }
    int start = -1, count = 0;
    for (int i = 0; i < MAX_FRAMES && count < pages; i++) {
        if (frames[i] == 0) {
            frames[i] = task_id;
            if (start == -1) start = i;
            count++;
        }
    }
    used_frames += pages;
    pthread_mutex_unlock(&mem_mutex);
    return start;
}

/* Give the task's pages back */
void free_memory(int task_id) {
    pthread_mutex_lock(&mem_mutex);
    for (int i = 0; i < MAX_FRAMES; i++) {
        if (frames[i] == task_id) {
            frames[i] = 0;
            used_frames--;
        }
    }
    pthread_mutex_unlock(&mem_mutex);
}

void print_table(FILE *out) {
    fprintf(out, "%-8s %-10s %-8s %-8s %-8s %-10s %-12s %-10s %-10s\n",
            "Task ID", "Command", "Worker", "Burst", "Pages", "Child PID",
            "Exit Status", "Waiting", "Turnaround");
    for (int i = 0; i < total_tasks; i++) {
        fprintf(out, "%-8d %-10s Thread %-3d %-8d %-8d %-10d %-12d %-10d %-10d\n",
                task_queue[i].id, task_queue[i].cmd, task_queue[i].worker_id,
                task_queue[i].burst, task_queue[i].pages, task_queue[i].pid,
                task_queue[i].exit_status, task_queue[i].waiting, task_queue[i].turnaround);
    }
}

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
        /* Scheduler: give the task its slice of the shared clock */
        int start = clock_time;
        clock_time += current.burst;
        task_queue[idx].start = start;
        task_queue[idx].finish = clock_time;
        task_queue[idx].waiting = start;
        task_queue[idx].turnaround = clock_time;
        /* Memory: reserve pages before the task runs */
        int start_frame = allocate_memory(current.id, current.pages);
        task_queue[idx].frame_start = start_frame;
        task_queue[idx].worker_id = worker_id;
        pthread_mutex_unlock(&queue_mutex);
        if (start_frame == -1) {
            printf("[Worker Thread %d] Task %d (%s) skipped: not enough memory\n",
                   worker_id, current.id, current.cmd);
            continue;
        }
        printf("[Worker Thread %d] Picked Task %d (%s) | frames %d-%d | clock %d-%d\n",
               worker_id, current.id, current.cmd, start_frame,
               start_frame + current.pages - 1, start, clock_time);
        fflush(stdout);
        pid_t pid = fork();
        if (pid < 0) {
            perror("Fork failed");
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
            task_queue[idx].pid = pid;
            task_queue[idx].exit_status = code;
            free_memory(current.id);
            printf("[Worker Thread %d] Finished Task %d | Child PID: %d | Exit Status: %d | clock %d\n",
                   worker_id, current.id, pid, code, clock_time);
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
    printf("=== Mini OS Task Manager - Phase 4 (Controller PID: %d) ===\n", getpid());
    fflush(stdout);
    pid_t producer_pid = fork();
    if (producer_pid < 0) {
        perror("Fork failed");
        exit(1);
    } else if (producer_pid == 0) {
        close(pipe_fd[0]);
        Task incoming[] = {
            {1, "ls",     "",       0, 3, 2, 0, 0, -1, 0, 0, 0, 0, 0},
            {2, "date",   "",       0, 1, 1, 0, 0, -1, 0, 0, 0, 0, 0},
            {3, "whoami", "",       0, 2, 1, 0, 0, -1, 0, 0, 0, 0, 0},
            {4, "uname",  "-s",     1, 4, 3, 0, 0, -1, 0, 0, 0, 0, 0}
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
    /* Shortest Job First: order the queue by burst time */
    for (int i = 0; i < total_tasks - 1; i++) {
        for (int j = i + 1; j < total_tasks; j++) {
            if (task_queue[j].burst < task_queue[i].burst) {
                Task temp = task_queue[i];
                task_queue[i] = task_queue[j];
                task_queue[j] = temp;
            }
        }
    }
    printf("[Scheduler] Order after SJF: ");
    for (int i = 0; i < total_tasks; i++) printf("%d ", task_queue[i].id);
    printf("\n\n");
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
    printf("\n");
    print_table(stdout);
    FILE *report = fopen("phase4_report.txt", "w");
    if (report) {
        fprintf(report, "Phase 4 Report - Full Pipeline\n\n");
        print_table(report);
        fclose(report);
        printf("\n[Report] phase4_report.txt written.\n");
    }
    pthread_mutex_destroy(&queue_mutex);
    pthread_mutex_destroy(&mem_mutex);
    return 0;
}
