#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <semaphore.h>

// Shared declarations (replacing headers)
#define SOFA_SEATS 4

typedef struct Customer {
    int id;
    int arrival_ts;
    int seated;
    sem_t can_sit;
    sem_t cake_ready;
    sem_t payment_accepted;
} Customer;

typedef struct QueueNode { void *ptr; struct QueueNode *next; } QueueNode;
typedef struct Queue { QueueNode *head; QueueNode *tail; int size; } Queue;

// queue API
void q_init(Queue *q);
void q_push(Queue *q, void *ptr);
void *q_pop(Queue *q);
int q_size(Queue *q);

// Timekeeping
pthread_mutex_t time_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t time_cv = PTHREAD_COND_INITIALIZER;
int current_time_ts = 0;
int time_running = 1;

static void *clock_thread(void *arg) {
    (void)arg;
    while (1) {
        pthread_mutex_lock(&time_mutex);
        int running = time_running;
    pthread_mutex_unlock(&time_mutex);
        if (!running) break;
        sleep(1);
        pthread_mutex_lock(&time_mutex);
        current_time_ts++;
    pthread_cond_broadcast(&time_cv);
    pthread_mutex_unlock(&time_mutex);
    }
    return NULL;
}

int now_ts() {
    pthread_mutex_lock(&time_mutex);
    int t = current_time_ts;
    pthread_mutex_unlock(&time_mutex);
    return t;
}

void wait_until(int target_ts) {
    pthread_mutex_lock(&time_mutex);
    while (current_time_ts < target_ts) {
        pthread_cond_wait(&time_cv, &time_mutex);
    }
    pthread_mutex_unlock(&time_mutex);
}

void wait_for_seconds(int seconds) {
    pthread_mutex_lock(&time_mutex);
    int target = current_time_ts + seconds;
    while (current_time_ts < target) {
        pthread_cond_wait(&time_cv, &time_mutex);
    }
    pthread_mutex_unlock(&time_mutex);
}

// Shared state
pthread_mutex_t state_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t baking_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t payment_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t register_mutex = PTHREAD_MUTEX_INITIALIZER;

Queue standingQ;
Queue bakingQ;
Queue paymentQ;

pthread_mutex_t work_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t work_cv = PTHREAD_COND_INITIALIZER;
int baking_count = 0;
int payment_count = 0;
int closing = 0;

int inside_count = 0;
int seated_count = 0;
int customers_alive = 0;

// Logging
void log_customer(int ts, int id, const char *action) {
    printf("%d Customer %d %s\n", ts, id, action);
    fflush(stdout);
}

void log_chef_bakes(int ts, int chef_id, int cust_id) {
    printf("%d Chef %d bakes for Customer %d\n", ts, chef_id, cust_id);
    fflush(stdout);
}

void log_chef_accepts(int ts, int chef_id, int cust_id) {
    printf("%d Chef %d accepts payment for Customer %d\n", ts, chef_id, cust_id);
    fflush(stdout);
}

// Seating
void try_seat_next_standing() {
    if (seated_count >= SOFA_SEATS) return;
    Customer *next = (Customer*)q_pop(&standingQ);
    if (next) {
        seated_count++;
        next->seated = 1;
        sem_post(&next->can_sit);
    }
}

// Expose a function to start clock for main
void start_clock(pthread_t *tid, int start_ts) {
    pthread_mutex_lock(&time_mutex);
    current_time_ts = start_ts;
    time_running = 1;
    pthread_mutex_unlock(&time_mutex);
    pthread_create(tid, NULL, clock_thread, NULL);
}

void stop_clock(pthread_t tid) {
    pthread_mutex_lock(&time_mutex);
    time_running = 0;
    pthread_mutex_unlock(&time_mutex);
    pthread_join(tid, NULL);
}
