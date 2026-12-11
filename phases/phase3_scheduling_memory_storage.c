#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/wait.h>

#define MAX_TASKS 10
#define MAX_FRAMES 16

typedef struct {
    int id;
    char name[32];
    int burst;
    int pages;
    int frame_start;
    int start;
    int finish;
    int waiting;
    int turnaround;
} Task;

Task task_queue[MAX_TASKS];
int total_tasks = 0;
int frames[MAX_FRAMES];
int used_frames = 0;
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
    fprintf(out, "\n%-8s %-12s %-8s %-8s %-8s %-10s %-12s\n",
            "Task ID", "Name", "Burst", "Pages", "Start", "Waiting", "Turnaround");
    fprintf(out, "------------------------------------------------------------------\n");
    for (int i = 0; i < total_tasks; i++) {
        fprintf(out, "%-8d %-12s %-8d %-8d %-8d %-10d %-12d\n",
                task_queue[i].id, task_queue[i].name, task_queue[i].burst,
                task_queue[i].pages, task_queue[i].start,
                task_queue[i].waiting, task_queue[i].turnaround);
    }
}

int main(void) {
    int pipe_fd[2];
    if (pipe(pipe_fd) == -1) {
        perror("Pipe failed");
        exit(1);
    }

    printf("=== Mini OS Task Manager - Phase 3 (Controller PID: %d) ===\n", getpid());
    fflush(stdout);

    pid_t producer_pid = fork();
    if (producer_pid < 0) {
        perror("Fork failed");
        exit(1);
    } else if (producer_pid == 0) {
        close(pipe_fd[0]);
        Task incoming[] = {
            {1, "compile", 4, 3, 0, 0, 0, 0, 0},
            {2, "sort",    2, 2, 0, 0, 0, 0, 0},
            {3, "scan",    5, 4, 0, 0, 0, 0, 0},
            {4, "report",  1, 1, 0, 0, 0, 0, 0}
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

    int clock = 0;
    for (int i = 0; i < total_tasks; i++) {
        Task *t = &task_queue[i];
        int start_frame = allocate_memory(t->id, t->pages);
        if (start_frame == -1) {
            printf("[Memory] Task %d (%s) cannot run: needs %d pages, only %d free\n",
                   t->id, t->name, t->pages, MAX_FRAMES - used_frames);
            continue;
        }
        t->frame_start = start_frame;
        t->start = clock;
        printf("[Scheduler] Running Task %d (%s) | burst %d | frames %d-%d | clock %d\n",
               t->id, t->name, t->burst, start_frame, start_frame + t->pages - 1, clock);
        fflush(stdout);

        usleep(t->burst * 200000);   /* simulate the burst time */

        clock += t->burst;
        t->finish = clock;
        t->waiting = t->start;
        t->turnaround = t->finish;
        free_memory(t->id);
        printf("[Memory] Task %d finished, freed %d pages | clock %d\n", t->id, t->pages, clock);
    }

    print_table(stdout);

    FILE *report = fopen("phase3_report.txt", "w");
    if (report) {
        fprintf(report, "Phase 3 Report - Scheduling and Memory\n");
        print_table(report);
        fclose(report);
        printf("\n[Report] phase3_report.txt written.\n");
    }

    pthread_mutex_destroy(&mem_mutex);
    return 0;
}
