#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <semaphore.h>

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
    if (sem_input != NULL && sem_input != SEM_FAILED) {
        sem_close(sem_input);
    }
    if (sem_output != NULL && sem_output != SEM_FAILED) {
        sem_close(sem_output);
    }
}

int read_input(char* buffer, int size) {
    int i = 0;
    char c;
    
    while (i < size - 1) {
        if (read(STDIN_FILENO, &c, 1) <= 0) {
            break;
        }
        if (c == '\n') {
            break;
        }
        buffer[i++] = c;
    }
    buffer[i] = '\0';
    return i;
}

void print_string(const char* str) {
    write(STDOUT_FILENO, str, strlen(str));
}

void print_result(const char* result) {
    print_string("Result: ");
    print_string(result);
    print_string("\n");
}

int main() {
    int shm_fd = shm_open(SHM_NAME, O_RDWR, 0666);
    if (shm_fd == -1) {
        perror("shm_open");
        fprintf(stderr, "Error: Make sure server is running first!\n");
        exit(1);
    }
    
    shm_data = mmap(NULL, sizeof(shared_data_t), PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    if (shm_data == MAP_FAILED) {
        perror("mmap");
        close(shm_fd);
        exit(1);
    }
    
    close(shm_fd);
    
    sem_input = sem_open(SEM_INPUT_NAME, 0);
    sem_output = sem_open(SEM_OUTPUT_NAME, 0);
    
    if (sem_input == SEM_FAILED || sem_output == SEM_FAILED) {
        perror("sem_open");
        fprintf(stderr, "Error: Make sure server is running first!\n");
        cleanup();
        exit(1);
    }
    
    printf("Client connected to server successfully!\n");
    printf("Enter strings (empty line to exit):\n");
    
    while (1) {
        print_string("> ");
        
        char buffer[SHM_SIZE];
        int len = read_input(buffer, SHM_SIZE);
        
        if (len == 0) {
            printf("Exiting...\n");
            shm_data->length = 0;
            sem_post(sem_input);
            break;
        }
        
        strncpy(shm_data->data, buffer, SHM_SIZE - 1);
        shm_data->data[SHM_SIZE - 1] = '\0';
        shm_data->length = len;
        
        if (sem_post(sem_input) == -1) {
            perror("sem_post");
            break;
        }
        
        if (sem_wait(sem_output) == -1) {
            perror("sem_wait");
            break;
        }
        
        print_result(shm_data->data);
    }
    
    cleanup();
    printf("Client disconnected.\n");
    
    return 0;
}