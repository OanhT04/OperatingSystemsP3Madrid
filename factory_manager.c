/* 
* This thread is destined to start the threads in charge of factory 
* production. Its main function is to start the manufacturing process by starting the 
* process_manager threads. The factory_manager can start as many process_manager 
* threads as indicated in the load file.
* factory_manager.c
*/

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <pthread.h>
#include <semaphore.h>

int process_manager(int id, int belt_size, int items_to_produce, sem_t* startSem, sem_t* waitSem, sem_t* doneWaitSem);
/*#include <semaphore.h> in factory_manager.c 
sem_wait() done by process_manager */

//mutex for critical sections of p manager
static pthread_mutex_t IDmutex = PTHREAD_MUTEX_INITIALIZER;

//since the input file contains information of thread, we can not pass multiple args into the thread, instead we use structures
//the structure contains thread info, we do not include max_belts bc its just the max number of threads that can be created
typedef struct {
    int BeltID; 
    int BeltSize; //must be > 0
    int NumofElements; // >0
    sem_t* startSem; //signal for p manager to start
    sem_t* waitSem; //wait message
    sem_t* doneWaitSem; //wait for finishing wait messages
} process_args;

//we will use the thread function to process thread information
void* threadfunct(void* arg) {
    process_args* args = (process_args*) arg;
    int* status = malloc(sizeof(int));
    if (!status) {
        fprintf(stderr, "[ERROR][factory_manager] Process_manager with id %d has finished with errors.\n", 0);
        pthread_exit(NULL);
    }
    *status = process_manager(args->BeltID, args->BeltSize, args->NumofElements, args->startSem, args->waitSem, args->doneWaitSem);
    free(arg);
    pthread_exit(status);
}

int main(int argc, const char * argv[]) {
    //The program will have only one argument: the path to a file, which will be the load file 
    if (argc != 2) {
        fprintf(stderr, "[ERROR][factory_manager] Invalid file.\n");
        return -1;
    }
    //open file
    sem_t startSem;
    int fd = open(argv[1], O_RDONLY);
    if (fd == -1) {
        perror("[ERROR][factory_manager] Invalid file.");
        return -1;
    }

    char buffer[1024];
    //read file into buffer
    int bytes_read = read(fd, buffer, sizeof(buffer) - 1); // Leave space for null terminator
    if (bytes_read < 0) {
        perror("[ERROR][factory_manager] Invalid file.\n");
        close(fd);
        return -1;
    }
    buffer[bytes_read] = '\0';  // <-- Critical: null-terminate the buffer!
    
        // Reject if any '-' is detected
    for (int i = 0; i < bytes_read; i++) {
        if (buffer[i] == '-') {
            fprintf(stderr, "[ERROR][factory_manager] Invalid file.\n");
            return -1;
        }
    }


    //close file
    if (close(fd) == -1) {
        perror("[ERROR][factory_manager] Invalid file.\n");
        return -1;
    }

    //2. parse integers from contents into an array
    int values[256];
    int count = 0, temp = -1;
    for (int i = 0; i < bytes_read; i++) {
        char c = buffer[i];
        if (c >= '0' && c <= '9') {
            if (temp == -1) temp = 0;
            temp = temp * 10 + (c - '0');
        } else if (temp != -1) {
            values[count++] = temp;
            temp = -1;
        }
    }
    if (temp != -1) values[count++] = temp;


    //3. constraints values[0] = max_belts 
    int maxBelts = values[0];
    if (maxBelts <= 0) {
        fprintf(stderr, "[ERROR][factory_manager] Invalid File.\n");
        return -1;
    }

    //constraint checks
    int numBelts = (count - 1) / 3; //each belt has three values
    if (numBelts <= 0) {
        fprintf(stderr, "[ERROR][factory_manager] Invalid File.\n");
        return -1;
    }

    //no invalid  num of integers
    if ((count - 1) % 3 != 0) {
        fprintf(stderr, "[ERROR][factory_manager] Invalid File.\n");
        return -1;
    }
    
    //max belts not exceeded 
    if (numBelts > maxBelts) {
        fprintf(stderr, "[ERROR][factory_manager] Invalid File.\n");
        return -1;
    }

    // Check for duplicate BeltIDs
    for (int i = 1; i < count - 3; i += 3) {
        int currentID = values[i];
        for (int j = i + 3; j < count; j += 3) {
            if (values[j] == currentID) {
                fprintf(stderr, "[ERROR][factory_manager] Invalid File.\n");
                return -1;
            }
        }
    }


    //starts initializing semaphores
    sem_t waitSems[numBelts];
    sem_init(&startSem, 0, 0);
    for (int i = 0; i < numBelts; i++) {
        sem_init(&waitSems[i], 0, 0);
    }

    sem_t doneWaitSem;
    sem_init(&doneWaitSem, 0, 0);

    pthread_t threads[numBelts];
    process_args* args_array[numBelts];

    // 1. Create all threads (but don't start them)
    for (int i = 0, v = 1; i < numBelts; i++, v += 3) {
        int id = values[v];
        int size = values[v + 1];
        int count = values[v + 2];

        process_args* args = malloc(sizeof(process_args));
        if (!args) {
            fprintf(stderr, "[ERROR][factory_manager] Process_manager with id %d has finished with errors.\n", 0);
            return -1;
        }

        args->BeltID = id;
        args->BeltSize = size;
        args->NumofElements = count;
        args->startSem = &startSem;
        args->waitSem = &waitSems[i]; //each have its own wait control
        args->doneWaitSem = &doneWaitSem;//done wait is shared
        args_array[i] = args;

        if (pthread_create(&threads[i], NULL, threadfunct, args) != 0) {
            fprintf(stderr, "[ERROR][factory_manager] Process_manager with id %d has finished with errors.\n", id);
            return -1;
        }

        printf("[OK][factory_manager] Process_manager with id %d has been created.\n", id);
    }

    //signals for each thread to print wait message
    for (int i = 0; i < numBelts; i++) {
        sem_post(&waitSems[i]);
        sem_wait(&doneWaitSem);
    }

    //belt work

    for (int i = 0; i < numBelts; i++) {
        int IDD = args_array[i]->BeltID;
        void* status_ptr;
        sem_post(&startSem); //signals to start belt work
        pthread_join(threads[i], &status_ptr);
        int status = 0;
        if (status_ptr != NULL) {
            status = *(int*)status_ptr;
            free(status_ptr);
        }
        if (status == 0) {
            printf("[OK][factory_manager] Process_manager with id %d has finished.\n", IDD);
        } else {
            fprintf(stderr, "[ERROR][factory_manager] Process_manager with id %d has finished with errors.\n", IDD);
            return -1;
        }
    }

    // Clean up semaphores
    sem_destroy(&startSem);
    for (int i = 0; i < numBelts; i++) {
        sem_destroy(&waitSems[i]);
    }
    sem_destroy(&doneWaitSem);

    printf("[OK][factory_manager] Finishing.\n");
    return 0;
}

