#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <errno.h>

#define MAX_PATH 4096
#define MAX_NAME 512

/* ====================
   Data structures
   ==================== */

typedef struct FileLink {
    char *path;
    char *name;
    char **inlinks;
    int inlink_count;
    int inlink_cap;
    char **outlinks;
    int outlink_count;
    int outlink_cap;
} FileLink;

/* ------------------------
   DirQueue (Task Queue 0)
   ------------------------ */
typedef struct {
    char **items;
    int front, back;
    int capacity;
    int count;
    pthread_mutex_t lock;
    pthread_cond_t not_empty;
    int waiting;
    int thread_count;
    int terminated;  // Flag to indicate termination
} DirQueue;

void dq_init(DirQueue *q, int cap, int thread_count) {
    q->items = malloc(sizeof(char*) * cap);
    q->capacity = cap;
    q->front = q->back = q->count = 0;
    q->waiting = 0;
    q->thread_count = thread_count;
    q->terminated = 0;
    pthread_mutex_init(&q->lock, NULL);
    pthread_cond_init(&q->not_empty, NULL);
}

static void dq_expand_locked(DirQueue *q) {
    int newcap = q->capacity * 2;
    char **newitems = malloc(sizeof(char*) * newcap);
    for (int i = 0; i < q->count; ++i)
        newitems[i] = q->items[(q->front + i) % q->capacity];
    free(q->items);
    q->items = newitems;
    q->capacity = newcap;
    q->front = 0;
    q->back = q->count;
}

void dq_enqueue(DirQueue *q, const char *s) {
    pthread_mutex_lock(&q->lock);
    if (q->count == q->capacity) dq_expand_locked(q);
    q->items[q->back] = strdup(s);
    q->back = (q->back + 1) % q->capacity;
    q->count++;
    pthread_cond_broadcast(&q->not_empty);
    pthread_mutex_unlock(&q->lock);
}

/* Fixed termination detection */
char *dq_dequeue(DirQueue *q) {
    pthread_mutex_lock(&q->lock);
    
    while (q->count == 0 && !q->terminated) {
        q->waiting++;
        
        // If all threads are waiting, trigger termination
        if (q->waiting == q->thread_count) {
            q->terminated = 1;
            pthread_cond_broadcast(&q->not_empty);
            q->waiting--;
            pthread_mutex_unlock(&q->lock);
            return NULL;
        }
        
        pthread_cond_wait(&q->not_empty, &q->lock);
        q->waiting--;
    }
    
    // Check termination flag
    if (q->terminated) {
        pthread_mutex_unlock(&q->lock);
        return NULL;
    }
    
    char *res = q->items[q->front];
    q->front = (q->front + 1) % q->capacity;
    q->count--;
    pthread_mutex_unlock(&q->lock);
    return res;
}

void dq_destroy(DirQueue *q) {
    for (int i = 0; i < q->count; i++) {
        free(q->items[(q->front + i) % q->capacity]);
    }
    free(q->items);
    pthread_mutex_destroy(&q->lock);
    pthread_cond_destroy(&q->not_empty);
}

/* ------------------------
   FileQueue (Task Queue 1)
   ------------------------ */
typedef struct {
    FileLink **items;
    int front, back;
    int capacity;
    int count;
    pthread_mutex_t lock;
    pthread_cond_t not_empty;
    int no_more_tasks;
} FileQueue;

void fq_init(FileQueue *q, int cap) {
    q->items = malloc(sizeof(FileLink*) * cap);
    q->capacity = cap;
    q->front = q->back = q->count = 0;
    q->no_more_tasks = 0;
    pthread_mutex_init(&q->lock, NULL);
    pthread_cond_init(&q->not_empty, NULL);
}

static void fq_expand_locked(FileQueue *q) {
    int newcap = q->capacity * 2;
    FileLink **newitems = malloc(sizeof(FileLink*) * newcap);
    for (int i = 0; i < q->count; ++i)
        newitems[i] = q->items[(q->front + i) % q->capacity];
    free(q->items);
    q->items = newitems;
    q->capacity = newcap;
    q->front = 0;
    q->back = q->count;
}

void fq_enqueue(FileQueue *q, FileLink *fl) {
    pthread_mutex_lock(&q->lock);
    if (q->count == q->capacity) fq_expand_locked(q);
    q->items[q->back] = fl;
    q->back = (q->back + 1) % q->capacity;
    q->count++;
    pthread_cond_signal(&q->not_empty);
    pthread_mutex_unlock(&q->lock);
}

FileLink *fq_dequeue(FileQueue *q) {
    pthread_mutex_lock(&q->lock);
    while (q->count == 0 && !q->no_more_tasks) {
        pthread_cond_wait(&q->not_empty, &q->lock);
    }
    if (q->count == 0 && q->no_more_tasks) {
        pthread_mutex_unlock(&q->lock);
        return NULL;
    }
    FileLink *res = q->items[q->front];
    q->front = (q->front + 1) % q->capacity;
    q->count--;
    pthread_mutex_unlock(&q->lock);
    return res;
}

void fq_finish(FileQueue *q) {
    pthread_mutex_lock(&q->lock);
    q->no_more_tasks = 1;
    pthread_cond_broadcast(&q->not_empty);
    pthread_mutex_unlock(&q->lock);
}

void fq_destroy(FileQueue *q) {
    free(q->items);
    pthread_mutex_destroy(&q->lock);
    pthread_cond_destroy(&q->not_empty);
}

/* ------------------------
   Custom barrier
   ------------------------ */
typedef struct {
    pthread_mutex_t mutex;
    pthread_cond_t cond;
    int count;
    int tripCount;
    int generation;
} mybarrier_t;

int mybarrier_init(mybarrier_t *b, int count) {
    if (count <= 0) return -1;
    pthread_mutex_init(&b->mutex, NULL);
    pthread_cond_init(&b->cond, NULL);
    b->count = count;
    b->tripCount = count;
    b->generation = 0;
    return 0;
}

int mybarrier_wait(mybarrier_t *b) {
    pthread_mutex_lock(&b->mutex);
    int gen = b->generation;
    b->count--;
    if (b->count == 0) {
        b->generation++;
        b->count = b->tripCount;
        pthread_cond_broadcast(&b->cond);
        pthread_mutex_unlock(&b->mutex);
        return 1;
    }
    while (gen == b->generation) {
        pthread_cond_wait(&b->cond, &b->mutex);
    }
    pthread_mutex_unlock(&b->mutex);
    return 0;
}

void mybarrier_destroy(mybarrier_t *b) {
    pthread_mutex_destroy(&b->mutex);
    pthread_cond_destroy(&b->cond);
}

/* ------------------------
   Globals
   ------------------------ */
DirQueue tq0;
FileQueue tq1;

FileLink **all_files = NULL;
int all_files_count = 0;
int all_files_cap = 0;
pthread_mutex_t all_files_lock = PTHREAD_MUTEX_INITIALIZER;

mybarrier_t phase_barrier;
pthread_mutex_t output_lock = PTHREAD_MUTEX_INITIALIZER;

char *STRUCT_LABEL = NULL;
int THREAD_COUNT = 0;

/* ------------------------
   Helpers
   ------------------------ */

FileLink *filelink_create(const char *path, const char *name) {
    FileLink *fl = malloc(sizeof(FileLink));
    fl->path = strdup(path);
    fl->name = strdup(name);
    fl->inlink_count = 0;
    fl->inlink_cap = 4;
    fl->inlinks = malloc(sizeof(char*) * fl->inlink_cap);
    fl->outlink_count = 0;
    fl->outlink_cap = 4;
    fl->outlinks = malloc(sizeof(char*) * fl->outlink_cap);
    return fl;
}

void filelink_destroy(FileLink *fl) {
    if (!fl) return;
    free(fl->path);
    free(fl->name);
    for (int i = 0; i < fl->inlink_count; i++) free(fl->inlinks[i]);
    for (int i = 0; i < fl->outlink_count; i++) free(fl->outlinks[i]);
    free(fl->inlinks);
    free(fl->outlinks);
    free(fl);
}

void filelink_add_unique(char ***arr_ptr, int *count_ptr, int *cap_ptr, const char *name) {
    if (name == NULL) return;
    int count = *count_ptr;
    char **arr = *arr_ptr;
    
    // Check for duplicates
    for (int i = 0; i < count; ++i) {
        if (strcmp(arr[i], name) == 0) return;
    }
    
    // Expand if needed
    if (count == *cap_ptr) {
        int newcap = (*cap_ptr) * 2;
        char **n = realloc(arr, sizeof(char*) * newcap);
        if (!n) return;
        arr = n;
        *arr_ptr = arr;
        *cap_ptr = newcap;
    }
    
    arr[*count_ptr] = strdup(name);
    (*count_ptr)++;
}

void all_files_append(FileLink *fl) {
    pthread_mutex_lock(&all_files_lock);
    if (all_files_count == all_files_cap) {
        int newcap = (all_files_cap == 0) ? 64 : all_files_cap * 2;
        FileLink **n = realloc(all_files, sizeof(FileLink*) * newcap);
        if (!n) {
            pthread_mutex_unlock(&all_files_lock);
            return;
        }
        all_files = n;
        all_files_cap = newcap;
    }
    all_files[all_files_count++] = fl;
    pthread_mutex_unlock(&all_files_lock);
}

void basename_of(const char *path, char *buf, size_t bufsz) {
    const char *p = strrchr(path, '/');
    if (!p) p = path;
    else p = p + 1;
    strncpy(buf, p, bufsz - 1);
    buf[bufsz - 1] = '\0';
}

int run_grep_quiet(const char *pattern, const char *filepath) {
    char cmd[8192];
    snprintf(cmd, sizeof(cmd),
             "grep -F -- \"%s\" \"%s\" > /dev/null 2>&1",
             pattern, filepath);
    int status = system(cmd);
    if (status == -1) return 3;
    if (WIFEXITED(status)) return WEXITSTATUS(status);
    return 4;
}

int cmpstr(const void *a, const void *b) {
    const char *const *pa = a;
    const char *const *pb = b;
    return strcmp(*pa, *pb);
}

/* ------------------------
   Phase A: directory traversal
   ------------------------ */

void process_directory_phaseA(long tid, const char *dirpath) {
    printf("[%ld] T-0 DIR %s\n", tid, dirpath);
    DIR *d = opendir(dirpath);
    if (!d) return;
    
    struct dirent *entry;
    while ((entry = readdir(d)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;
            
        char fullpath[MAX_PATH];
        snprintf(fullpath, sizeof(fullpath), "%s/%s", dirpath, entry->d_name);

        struct stat st;
        if (stat(fullpath, &st) == -1) continue;
        
        if (S_ISDIR(st.st_mode)) {
            printf("[%ld] T-0 ENQUEUE %s\n", tid, fullpath);
            dq_enqueue(&tq0, fullpath);
        } else if (S_ISREG(st.st_mode)) {
            printf("[%ld] T-0 FILE %s\n", tid, fullpath);
            char namebuf[MAX_NAME];
            basename_of(fullpath, namebuf, sizeof(namebuf));
            FileLink *fl = filelink_create(fullpath, namebuf);
            all_files_append(fl);
            fq_enqueue(&tq1, fl);
        }
    }
    closedir(d);
}

/* ------------------------
   Phase B: Recursive traversal for inlinks
   ------------------------ */

void traverse_for_inlinks(long tid, FileLink *fl, const char *dirpath) {
    printf("[%ld] T-1 DIR %s %s\n", tid, fl->name, dirpath);
    
    DIR *d = opendir(dirpath);
    if (!d) return;
    
    struct dirent *entry;
    while ((entry = readdir(d)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;
            
        char fullpath[MAX_PATH];
        snprintf(fullpath, sizeof(fullpath), "%s/%s", dirpath, entry->d_name);
        
        struct stat st;
        if (stat(fullpath, &st) == -1) continue;
        
        if (S_ISDIR(st.st_mode)) {
            // Recurse into subdirectory
            traverse_for_inlinks(tid, fl, fullpath);
        } else if (S_ISREG(st.st_mode)) {
            // Check if this file mentions fl->name
            char inname[MAX_NAME];
            basename_of(fullpath, inname, sizeof(inname));
            
            // Skip self
            if (strcmp(inname, fl->name) == 0) continue;
            
            int rc = run_grep_quiet(fl->name, fullpath);
            if (rc == 0) {
                printf("[%ld] T-1 INLINK %s %s\n", tid, fl->name, inname);
                filelink_add_unique(&fl->inlinks, &fl->inlink_count,
                                   &fl->inlink_cap, inname);
            } else {
                printf("[%ld] T-1 NO-INLINK %s %s\n", tid, fl->name, inname);
            }
        }
    }
    closedir(d);
}

void compute_inlinks(long tid, FileLink *fl) {
    traverse_for_inlinks(tid, fl, "files");
}

void compute_outlinks(long tid, FileLink *fl) {
    // Get snapshot of all known files
    pthread_mutex_lock(&all_files_lock);
    int n = all_files_count;
    FileLink **snapshot = malloc(sizeof(FileLink*) * n);
    for (int i = 0; i < n; ++i) snapshot[i] = all_files[i];
    pthread_mutex_unlock(&all_files_lock);

    // Check if fl mentions any other file
    for (int i = 0; i < n; ++i) {
        FileLink *candidate = snapshot[i];
        if (strcmp(candidate->name, fl->name) == 0) continue;
        
        int rc = run_grep_quiet(candidate->name, fl->path);
        if (rc == 0) {
            filelink_add_unique(&fl->outlinks, &fl->outlink_count,
                               &fl->outlink_cap, candidate->name);
        }
    }
    free(snapshot);
}

/* ------------------------
   Output writer
   ------------------------ */
void write_filelink_line(FileLink *fl) {
    // Sort for consistent output
    if (fl->inlink_count > 1)
        qsort(fl->inlinks, fl->inlink_count, sizeof(char*), cmpstr);
    if (fl->outlink_count > 1)
        qsort(fl->outlinks, fl->outlink_count, sizeof(char*), cmpstr);

    char outfile[MAX_PATH];
    snprintf(outfile, sizeof(outfile), "%s_%d_file_links.txt",
             STRUCT_LABEL, THREAD_COUNT);

    pthread_mutex_lock(&output_lock);
    FILE *f = fopen(outfile, "a");
    if (!f) {
        perror("fopen output file");
        pthread_mutex_unlock(&output_lock);
        return;
    }
    
    fprintf(f, "%s|%s|[", fl->path, fl->name);
    for (int i = 0; i < fl->inlink_count; ++i) {
        fprintf(f, "%s", fl->inlinks[i]);
        if (i + 1 < fl->inlink_count) fprintf(f, ",");
    }
    fprintf(f, "]|[");
    for (int i = 0; i < fl->outlink_count; ++i) {
        fprintf(f, "%s", fl->outlinks[i]);
        if (i + 1 < fl->outlink_count) fprintf(f, ",");
    }
    fprintf(f, "]\n");
    
    fclose(f);
    pthread_mutex_unlock(&output_lock);
}

/* ------------------------
   Thread main
   ------------------------ */
void *thread_main(void *arg) {
    long tid = (long)arg;

    // Phase A: Directory traversal
    while (1) {
        char *dir = dq_dequeue(&tq0);
        if (dir == NULL) break;
        process_directory_phaseA(tid, dir);
        free(dir);
    }

    // Barrier: wait for all threads to finish Phase A
    int is_serial = mybarrier_wait(&phase_barrier);
    if (is_serial) {
        // Signal that no more tasks will be added to FileQueue
        fq_finish(&tq1);
    }

    // Phase B: Process files to find inlinks/outlinks
    while (1) {
        FileLink *fl = fq_dequeue(&tq1);
        if (fl == NULL) break;
        
        printf("[%ld] T-1 START %s\n", tid, fl->name);
        compute_inlinks(tid, fl);
        compute_outlinks(tid, fl);
        printf("[%ld] T-1 %s %d\n", tid, fl->name, fl->outlink_count);
        write_filelink_line(fl);
    }
    
    return NULL;
}

/* ------------------------
   Main
   ------------------------ */
int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "Usage: %s <N threads> <directory-structure> [DEBUG]\n",
                argv[0]);
        return 1;
    }

    int N = atoi(argv[1]);
    if (N <= 0) {
        fprintf(stderr, "Invalid thread count\n");
        return 1;
    }
    
    THREAD_COUNT = N;
    STRUCT_LABEL = strdup(argv[2]);

    // Initialize queues
    dq_init(&tq0, 256, N);
    fq_init(&tq1, 256);

    // Initialize barrier
    mybarrier_init(&phase_barrier, N);

    // Clear output file
    char outfile[MAX_PATH];
    snprintf(outfile, sizeof(outfile), "%s_%d_file_links.txt",
             STRUCT_LABEL, THREAD_COUNT);
    unlink(outfile);

    // Enqueue initial directory
    dq_enqueue(&tq0, "files");

    // Create threads
    pthread_t *tids = malloc(sizeof(pthread_t) * N);
    for (long i = 0; i < N; ++i) {
        if (pthread_create(&tids[i], NULL, thread_main, (void *)i) != 0) {
            perror("pthread_create");
            exit(1);
        }
    }

    // Wait for all threads to finish
    for (int i = 0; i < N; ++i) {
        pthread_join(tids[i], NULL);
    }

    printf("All threads finished. Wrote %s\n", outfile);

    // Cleanup
    for (int i = 0; i < all_files_count; i++) {
        filelink_destroy(all_files[i]);
    }
    free(all_files);
    free(tids);
    free(STRUCT_LABEL);
    dq_destroy(&tq0);
    fq_destroy(&tq1);
    mybarrier_destroy(&phase_barrier);

    return 0;
}
