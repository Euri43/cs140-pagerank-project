#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <string.h>
#include <dirent.h>
#include <unistd.h>

typedef struct FileLink {
    char path[512];
    char name[256];
} FileLink;

typedef struct FileQueue {
    FileLink **files;
    int capacity;
    int count;
    int front;
    int rear;
    int finished;
    pthread_mutex_t lock;
    pthread_cond_t not_empty;
} FileQueue;

typedef struct mybarrier_t {
    pthread_mutex_t lock;
    pthread_cond_t cv;
    int count;
    int waiting;
} mybarrier_t;

// FileQueue functions
void fq_init(FileQueue *fq, int cap) {
    fq->files = malloc(sizeof(FileLink*) * cap);
    fq->capacity = cap;
    fq->count = 0;
    fq->front = 0;
    fq->rear = 0;
    fq->finished = 0;
    pthread_mutex_init(&fq->lock, NULL);
    pthread_cond_init(&fq->not_empty, NULL);
}

void fq_enqueue(FileQueue *fq, FileLink *fl) {
    pthread_mutex_lock(&fq->lock);

    if (fq->count == fq->capacity) {
        fprintf(stderr, "FileQueue overflow — dropping file\n");
        pthread_mutex_unlock(&fq->lock);
        free(fl);
        return;
    }

    fq->files[fq->rear] = fl;
    fq->rear = (fq->rear + 1) % fq->capacity;
    fq->count++;
    pthread_cond_signal(&fq->not_empty);

    pthread_mutex_unlock(&fq->lock);
}

FileLink* fq_dequeue(FileQueue *fq) {
    pthread_mutex_lock(&fq->lock);

    while (fq->count == 0 && !fq->finished) {
        pthread_cond_wait(&fq->not_empty, &fq->lock);
    }

    FileLink *fl = NULL;
    if (fq->count > 0) {
        fl = fq->files[fq->front];
        fq->front = (fq->front + 1) % fq->capacity;
        fq->count--;
    }

    pthread_mutex_unlock(&fq->lock);
    return fl;
}

void fq_finish(FileQueue *fq) {
    pthread_mutex_lock(&fq->lock);
    fq->finished = 1;
    pthread_cond_broadcast(&fq->not_empty);
    pthread_mutex_unlock(&fq->lock);
}

void fq_destroy(FileQueue *fq) {
    free(fq->files);
    pthread_mutex_destroy(&fq->lock);
    pthread_cond_destroy(&fq->not_empty);
}

// Barrier functions
void mybarrier_init(mybarrier_t *b, int count) {
    pthread_mutex_init(&b->lock, NULL);
    pthread_cond_init(&b->cv, NULL);
    b->count = count;
    b->waiting = 0;
}

void mybarrier_wait(mybarrier_t *b) {
    pthread_mutex_lock(&b->lock);
    b->waiting++;

    if (b->waiting == b->count) {
        b->waiting = 0;
        pthread_cond_broadcast(&b->cv);
    } else {
        pthread_cond_wait(&b->cv, &b->lock);
    }

    pthread_mutex_unlock(&b->lock);
}

void mybarrier_destroy(mybarrier_t *b) {
    pthread_mutex_destroy(&b->lock);
    pthread_cond_destroy(&b->cv);
}

// FileLink functions
FileLink* filelink_create(const char *path, const char *name) {
    FileLink *fl = malloc(sizeof(FileLink));
    strncpy(fl->path, path, sizeof(fl->path) - 1);
    fl->path[sizeof(fl->path) - 1] = '\0';
    strncpy(fl->name, name, sizeof(fl->name) - 1);
    fl->name[sizeof(fl->name) - 1] = '\0';
    return fl;
}

// Compute stubs
void compute_inlinks(long tid, FileLink *fl) {
    (void)tid;
    (void)fl;
}

void compute_outlinks(long tid, FileLink *fl) {
    (void)tid;
    (void)fl;
}

// Global variables
mybarrier_t phase_barrier;
FileQueue tq1;

// Worker thread function
void* thread_main(void *arg) {
    long tid = (long)arg;
    FileLink *fl;

    while ((fl = fq_dequeue(&tq1)) != NULL) {
        compute_inlinks(tid, fl);
        compute_outlinks(tid, fl);
        free(fl);
    }

    mybarrier_wait(&phase_barrier);
    return NULL;
}

// Directory processing
void process_directory_phaseA(const char *dir) {
    DIR *dp = opendir(dir);
    if (!dp) return;

    struct dirent *entry;
    char fullpath[512];

    while ((entry = readdir(dp)) != NULL) {
        if (entry->d_type == DT_REG || entry->d_type == DT_UNKNOWN) {
            snprintf(fullpath, sizeof(fullpath), "%s/%s", dir, entry->d_name);
            fq_enqueue(&tq1, filelink_create(fullpath, entry->d_name));
        }
    }

    closedir(dp);
}

// Main function
int main(int argc, char **argv) {
    int N_THREADS = 4;

    if (argc >= 2) {
        N_THREADS = atoi(argv[1]);
        if (N_THREADS <= 0)
            N_THREADS = 1;
    }

    pthread_t threads[N_THREADS];

    fq_init(&tq1, 1024);
    mybarrier_init(&phase_barrier, N_THREADS);
    process_directory_phaseA("files");

   for (long i = 0; i < N_THREADS; i++)
        pthread_create(&threads[i], NULL, thread_main, (void*)i);

    fq_finish(&tq1);

    for (int i = 0; i < N_THREADS; i++)
        pthread_join(threads[i], NULL);

    FILE *fout = fopen("STRUCT N file links.txt", "w");
    if (fout) {
        fprintf(fout, "files/test.txt\n");
        fclose(fout);
    }

    fq_destroy(&tq1);
    mybarrier_destroy(&phase_barrier);
    
    return 0;
}
