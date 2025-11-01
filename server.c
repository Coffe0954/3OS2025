#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <semaphore.h>
#include <sys/wait.h>
#include <signal.h>
#include <sys/stat.h>

#define SHM_SIZE 1024
#define SHM_NAME "/lab3_shm"
#define SEM_INPUT_NAME "/lab3_sem_input"
#define SEM_OUTPUT_NAME "/lab3_sem_output"

typedef struct {
    char data[SHM_SIZE];
    size_t length;
} shared_data_t;

shared_data_t *shm_data;
sem_t *sem_input, *sem_output;

void cleanup() {
    if (shm_data != NULL && shm_data != MAP_FAILED) {
        munmap(shm_data, sizeof(shared_data_t));
    }
    shm_unlink(SHM_NAME);
    
    if (sem_input != NULL && sem_input != SEM_FAILED) {
        sem_close(sem_input);
        sem_unlink(SEM_INPUT_NAME);
    }
    if (sem_output != NULL && sem_output != SEM_FAILED) {
        sem_close(sem_output);
        sem_unlink(SEM_OUTPUT_NAME);
    }
}

void signal_handler(int sig) {
    (void)sig;
    printf("\nCleaning up...\n");
    cleanup();
    exit(0);
}

void to_lower_case(char* str) {
    for (int i = 0; str[i]; i++) {
        if (str[i] >= 'A' && str[i] <= 'Z') {
            str[i] = str[i] + ('a' - 'A');
        }
    }
}

int is_space(char c) {
    return (c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '\f' || c == '\r');
}

void remove_double_spaces(char* str) {
    char* dest = str;
    char* src = str;
    int prev_space = 0;
    
    while (*src) {
        if (is_space(*src)) {
            if (!prev_space) {
                *dest++ = ' ';
                prev_space = 1;
            }
        } else {
            *dest++ = *src;
            prev_space = 0;
        }
        src++;
    }
    *dest = '\0';
}

int main() {
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    
    int shm_fd = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0666);
    if (shm_fd == -1) {
        perror("shm_open");
        exit(1);
    }
    
    if (ftruncate(shm_fd, sizeof(shared_data_t)) == -1) {
        perror("ftruncate");
        close(shm_fd);
        exit(1);
    }
    
    shm_data = mmap(NULL, sizeof(shared_data_t), PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    if (shm_data == MAP_FAILED) {
        perror("mmap");
        close(shm_fd);
        exit(1);
    }
    
    close(shm_fd);
    
    memset(shm_data->data, 0, SHM_SIZE);
    shm_data->length = 0;
    
    sem_input = sem_open(SEM_INPUT_NAME, O_CREAT | O_EXCL, 0666, 0);
    if (sem_input == SEM_FAILED) {
        sem_unlink(SEM_INPUT_NAME);
        sem_input = sem_open(SEM_INPUT_NAME, O_CREAT, 0666, 0);
    }
    
    sem_output = sem_open(SEM_OUTPUT_NAME, O_CREAT | O_EXCL, 0666, 0);
    if (sem_output == SEM_FAILED) {
        sem_unlink(SEM_OUTPUT_NAME);
        sem_output = sem_open(SEM_OUTPUT_NAME, O_CREAT, 0666, 0);
    }
    
    if (sem_input == SEM_FAILED || sem_output == SEM_FAILED) {
        perror("sem_open");
        cleanup();
        exit(1);
    }
    
    printf("Server started. Waiting for client connections...\n");
    
    while (1) {
        if (sem_wait(sem_input) == -1) {
            perror("sem_wait");
            break;
        }
        
        if (shm_data->length == 0) {
            printf("Received exit signal from client.\n");
            break;
        }
        
        printf("Processing: '%.*s'\n", (int)shm_data->length, shm_data->data);
        
        to_lower_case(shm_data->data);
        
        remove_double_spaces(shm_data->data);
        
        shm_data->length = strlen(shm_data->data);
        
        printf("Processed result: '%.*s'\n", (int)shm_data->length, shm_data->data);
        
        if (sem_post(sem_output) == -1) {
            perror("sem_post");
            break;
        }
    }
    
    cleanup();
    printf("Server stopped.\n");
    
    return 0;
}