#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <string.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>

#define MAX_FILES 4096
#define MAX_LINE 1024
pthread_mutex_t all_files_lock = PTHREAD_MUTEX_INITIALIZER;

typedef struct FileLink {
    char path[512];          // files/...
    char name[256];          // filename.ext

    char **inlinks;
    int inlink_count;

    char **outlinks;
    int outlink_count;

    pthread_mutex_t link_lock;
} FileLink;

FileLink *all_files[MAX_FILES];
int all_file_count = 0;

typedef struct {
    FileLink **files;
    int capacity;
    int count;
    int front;
    int rear;
    int finished;
    pthread_mutex_t lock;
    pthread_cond_t not_empty;
} FileQueue;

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

    while (fq->count == fq->capacity) {
        pthread_cond_wait(&fq->not_empty, &fq->lock);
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
        pthread_cond_signal(&fq->not_empty);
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

// FileLink functions
FileLink* filelink_create(const char *path, const char *name) {
    FileLink *fl = malloc(sizeof(FileLink));
    strncpy(fl->path, path, sizeof(fl->path) - 1);
    strncpy(fl->name, name, sizeof(fl->name) - 1);
    fl->path[sizeof(fl->path) - 1] = '\0';
    fl->name[sizeof(fl->name) - 1] = '\0';

    fl->inlinks = NULL;
    fl->inlink_count = 0;
    fl->outlinks = NULL;
    fl->outlink_count = 0;
    pthread_mutex_init(&fl->link_lock, NULL);
    return fl;
}

int link_exists(char **list, int count, const char *name) {
    for (int i = 0; i < count; i++)
        if (strcmp(list[i], name) == 0)
            return 1;
    return 0;
}

void add_unique_link(char ***list, int *count, const char *name) {
    if (link_exists(*list, *count, name))
        return;

    *list = realloc(*list, sizeof(char*) * (*count + 1));
    (*list)[*count] = strdup(name);
    (*count)++;
}

/* Outlinks: files referenced by THIS file */
void compute_outlinks(FileLink *src) {
    char cmd[1024];
    snprintf(cmd, sizeof(cmd),
             "grep -o '[A-Za-z0-9_./-]*\\.txt' %s 2>/dev/null",
             src->path);

    FILE *fp = popen(cmd, "r");
    if (!fp) return;

    char buf[256];
    while (fgets(buf, sizeof(buf), fp)) {
        buf[strcspn(buf, "\n")] = 0;

        pthread_mutex_lock(&all_files_lock);
        for (int i = 0; i < all_file_count; i++) {
            FileLink *dst = all_files[i];
            if (strcmp(dst->name, buf) == 0 &&
                strcmp(dst->name, src->name) != 0) {

                pthread_mutex_lock(&src->link_lock);
                add_unique_link(&src->outlinks,
                                &src->outlink_count,
                                dst->name);
                pthread_mutex_unlock(&src->link_lock);
            }
        }
        pthread_mutex_unlock(&all_files_lock);
    }

    pclose(fp);
}

// Worker thread function
FileQueue tq;
void* thread_main(void *arg) {
    (void)arg;
    FileLink *fl;

    while ((fl = fq_dequeue(&tq)) != NULL) {
        compute_outlinks(fl);
    }
    return NULL;
}

// Directory traversal
void traverse(const char *dir) {
    DIR *dp = opendir(dir);
    if (!dp) return;

    struct dirent *e;
    struct stat st;
    char full[512];

    while ((e = readdir(dp))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
            continue;

        snprintf(full, sizeof(full), "%s/%s", dir, e->d_name);
        if (stat(full, &st) != 0) continue;

        if (S_ISDIR(st.st_mode)) {
            traverse(full);
        } else if (S_ISREG(st.st_mode)) {
            if (e->d_name[0] == '.'){
                continue;
            }
            FileLink *fl = filelink_create(full, e->d_name);

            pthread_mutex_lock(&all_files_lock);
            all_files[all_file_count++] = fl;
            pthread_mutex_unlock(&all_files_lock);
        }
    }
    closedir(dp);
}

FileLink* find_file_by_name(const char *name) {
    for (int i = 0; i < all_file_count; i++) {
        if (strcmp(all_files[i]->name, name) == 0)
            return all_files[i];
    }
    return NULL;
}

// Main function
int main(int argc, char **argv) {
    if (argc < 2 || argc > 3) {
        fprintf(stderr, "Usage: %s <threads> [STRUCT]\n", argv[0]);
        return 1;
    }

    int num_threads = atoi(argv[1]);
    if (num_threads <= 0) {
        fprintf(stderr, "Invalid number of threads\n");
        return 1;
    }

    /* STRUCT is OPTIONAL */
    const char *structure = "TEST_1";  // default for single-threaded sanity check
    if (argc == 3) {
        structure = argv[2];
    }

    int N = num_threads;
    pthread_t th[N];

    fq_init(&tq, MAX_FILES);

    for (int i = 0; i < N; i++)
        pthread_create(&th[i], NULL, thread_main, NULL);

    traverse("files");

    // enqueue all files after traversal
    for (int i = 0; i < all_file_count; i++) {
        fq_enqueue(&tq, all_files[i]);
    }

    fq_finish(&tq);

    for (int i = 0; i < N; i++)
        pthread_join(th[i], NULL);
    
    /* Build inlinks from outlinks (single-threaded) */
    for (int i = 0; i < all_file_count; i++) {
        FileLink *src = all_files[i];

        for (int j = 0; j < src->outlink_count; j++) {
            FileLink *dst = find_file_by_name(src->outlinks[j]);
            if (!dst) continue;

            add_unique_link(&dst->inlinks,
                            &dst->inlink_count,
                            src->name);
            }
    }

    /* Prepare output folder and file */
    char out[256];
    if (num_threads == 1 && strcmp(structure, "TEST_1") == 0) {
        snprintf(out, sizeof(out), "TEST_1_file_links.txt");
    } else {
        snprintf(out, sizeof(out), "%s_%d_file_links.txt", structure, num_threads);
    }
    FILE *f = fopen(out, "w");
    if (!f) {
        perror("fopen");
        return 1;
}

    /* Write output */
    for (int i = 0; i < all_file_count; i++) {
        FileLink *fl = all_files[i];

        fprintf(f, "%s|%s|[", fl->path, fl->name);
        for (int j = 0; j < fl->inlink_count; j++) {
            fprintf(f, "%s%s", fl->inlinks[j],
                    j + 1 < fl->inlink_count ? "," : "");
        }
        fprintf(f, "]|[");

        for (int j = 0; j < fl->outlink_count; j++) {
            fprintf(f, "%s%s", fl->outlinks[j],
                    j + 1 < fl->outlink_count ? "," : "");
        }
        fprintf(f, "]\n");
    }

    fclose(f);

    for (int i = 0; i < all_file_count; i++) {
        FileLink *fl = all_files[i];
        for (int j = 0; j < fl->inlink_count; j++)
            free(fl->inlinks[j]);
        free(fl->inlinks);

        for (int j = 0; j < fl->outlink_count; j++)
            free(fl->outlinks[j]);
        free(fl->outlinks);

        pthread_mutex_destroy(&fl->link_lock);
        free(fl);
    }

    pthread_mutex_lock(&tq.lock);
    while (tq.count > 0) {
        FileLink *fl = fq_dequeue(&tq);
        if (fl) {
            for (int j = 0; j < fl->inlink_count; j++)
                free(fl->inlinks[j]);
            free(fl->inlinks);

            for (int j = 0; j < fl->outlink_count; j++)
                free(fl->outlinks[j]);
            free(fl->outlinks);

            pthread_mutex_destroy(&fl->link_lock);
            free(fl);
        }
    }
    pthread_mutex_unlock(&tq.lock);

    free(tq.files);
    pthread_mutex_destroy(&tq.lock);
    pthread_cond_destroy(&tq.not_empty);

    return 0;
}
