/*
*
* process_manager.c
*
*/

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <stddef.h>
#include <pthread.h>
#include "queue.h"
#include <semaphore.h>

#define NUM_THREADS 2

typedef struct {
    int id; //unique ID
    int belt_size; //capacity
    int item2Produce; //num of elements to produce
    sem_t* startSem; //signals to begin exec
    sem_t* waitSem; //print wait messages
    sem_t* doneWaitSem; // Used to sync waiting output with factory_manager
    int role; // 0 for producer, 1 for consumer
} processArgs;

// Thread function for producer
void* produce(void* arg){
    processArgs* args = (processArgs*) arg;
    for (int i = 0; i < args->item2Produce; i++){
        struct element item;
        item.id_belt = args->id;
        item.num_edition = i;   // Start from 0
        if (queue_put(&item) != 0) {
            fprintf(stderr, "[ERROR][process_manager] There was an error executing process_manager with id %d.\n", args->id);
            pthread_exit((void*)-1);
        }
    }
    pthread_exit(NULL);
}

// Thread function for consumer to remove elements
void* consumer(void* arg){
    processArgs* args = (processArgs*) arg;
    for (int i = 0; i < args->item2Produce; i++) {
        struct element* item = queue_get();
        if (!item) {
            fprintf(stderr, "[ERROR][process_manager] There was an error executing process_manager with id %d.\n", args->id);
            pthread_exit((void*)-1);
        }
        free(item); //free memory
    }
    pthread_exit(NULL);
}

// Thread dispatcher for role
void* process_thread(void* arg) {
    processArgs* args = (processArgs*) arg;
    void* ret;
    if (args->role == 0)
        ret = produce(arg);
    else
        ret = consumer(arg);
    free(args); // Free the argument struct after thread is done
    return ret;
}

// This function represents the main process_manager logic
int process_manager(int id, int belt_size, int items_to_produce, sem_t* startSem, sem_t* waitSem, sem_t* doneWaitSem) {
    if (id < 0 || belt_size <= 0 || items_to_produce <= 0 || !startSem || !waitSem || !doneWaitSem) {
        fprintf(stderr, "[ERROR][process_manager] Arguments not valid.\n");
        exit(EXIT_FAILURE);
    }

    // Wait for permission to print the "waiting" message in order
    sem_wait(waitSem);
    printf("[OK][process_manager] Process_manager with id %d waiting to produce %d elements.\n", id, items_to_produce);
    sem_post(doneWaitSem); // Notify factory_manager that the message has been printed

    // Wait for permission to start work
    sem_wait(startSem);
    //initialize belt
    if (queue_init(belt_size) != 0) {
        fprintf(stderr, "[ERROR][process_manager] There was an error executing process_manager with id %d.\n", id);
        exit(EXIT_FAILURE);
    }
    
    printf("[OK][process_manager] Belt with id %d has been created with a maximum of %d elements.\n", id, belt_size);

    pthread_t threads[NUM_THREADS];
    int rc;

    // Create producer and consumer threads
    for (long t = 0; t < NUM_THREADS; t++) {
        processArgs* args = malloc(sizeof(processArgs));
        if (!args) {
            fprintf(stderr, "[ERROR][process_manager] There was an error executing process_manager with id %d.\n", id);
            return -1;
        }
        //thread specific parameters
        args->id = id;
        args->belt_size = belt_size;
        args->item2Produce = items_to_produce;
        args->startSem = startSem;
        args->waitSem = waitSem;
        args->doneWaitSem = doneWaitSem;
        args->role = (t == 0 ? 0 : 1); // 0 = producer, 1 = consumer

        //thread creation
        rc = pthread_create(&threads[t], NULL, process_thread, args);
        if (rc) {
            fprintf(stderr, "[ERROR][process_manager] There was an error executing process_manager with id %d.\n", id);
            return -1;
        }
    }

    // Wait for threads to finish
    for (int i = 0; i < NUM_THREADS; i++) {
        pthread_join(threads[i], NULL);
    }
    //clean belt
    if (queue_destroy() != 0) {
        fprintf(stderr, "[ERROR][process_manager] There was an error executing process_manager with id %d.\n", id);
        return -1;
    }

    printf("[OK][process_manager] Process_manager with id %d has produced %d elements.\n", id, items_to_produce);
    return 0;
}
