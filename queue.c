#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <semaphore.h>
#include "queue.h"
#include <pthread.h>

sem_t qAvail, qNotEmpty;
static pthread_mutex_t queue_mutex = PTHREAD_MUTEX_INITIALIZER; 
// prevents two threads from modifying the queue at once

static struct element* queue_array = NULL;
static int max_size = 0; // max capacity
static int head = 0;     // track 1st item
static int tail = 0;     // track last item
static int count = 0;    // track num of elements
// created for each producer-consumer

// To create a queue
int queue_init(int size) {
    queue_array = (struct element*) malloc(sizeof(struct element) * size); // dynamic memory allocation 
    if (!queue_array) return -1;
    // max capacity of queue
    sem_init(&qAvail, 0, size);
    sem_init(&qNotEmpty, 0, 0);
    max_size = size;
    head = tail = count = 0;
    return 0;
}

// To Enqueue an element
int queue_put(struct element* x) {
    if (x == NULL) {
        fprintf(stderr, "[ERROR][queue] There was an error while using queue with id: %d.\n", -1);
        return -1;
    }

    // check and wait for empty slot to be available
    sem_wait(&qAvail);

    // critical section
    pthread_mutex_lock(&queue_mutex);
    queue_array[tail] = *x; // assign tail to value
    tail = (tail + 1) % max_size; // update tail
    count++;
    pthread_mutex_unlock(&queue_mutex);

    printf("[OK][queue] Introduced element with id %d in belt %d\n", x->num_edition, x->id_belt);

    sem_post(&qNotEmpty);
    return 0;
}

// To Dequeue an element
struct element* queue_get(void) {
    sem_wait(&qNotEmpty);
    pthread_mutex_lock(&queue_mutex);

    // critical section
    struct element* item = (struct element*) malloc(sizeof(struct element));
    if (!item) {
        fprintf(stderr, "[ERROR][queue] There was an error while using queue with id: %d.\n", -1);
        pthread_mutex_unlock(&queue_mutex);
        return NULL;
    }

    *item = queue_array[head];
    head = (head + 1) % max_size;
    count--;

    pthread_mutex_unlock(&queue_mutex);

    printf("[OK][queue] Obtained element with id %d in belt %d\n", item->num_edition, item->id_belt);

    sem_post(&qAvail);
    return item;
}

// To check queue state
int queue_empty(void) {
    return count == 0;
}

int queue_full(void) {
    return count == max_size;
}

// To destroy the queue and free the resources
int queue_destroy(void) {
    if (queue_array != NULL) {
        free(queue_array);           // deallocates memory
        queue_array = NULL;          // avoid dangling pointer
    }
    pthread_mutex_destroy(&queue_mutex);
    sem_destroy(&qAvail);
    sem_destroy(&qNotEmpty);
    head = tail = count = max_size = 0;
    return 0;
}

