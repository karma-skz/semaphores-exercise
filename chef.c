#include <unistd.h>
#include <stdlib.h>
#include <pthread.h>
#include <semaphore.h>

// Duplicate shared types and externs to avoid headers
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

// shared globals
extern pthread_mutex_t work_mutex;
extern pthread_cond_t work_cv;
extern int baking_count;
extern int payment_count;
extern int closing;

extern pthread_mutex_t payment_mutex;
extern pthread_mutex_t baking_mutex;
extern pthread_mutex_t register_mutex;

extern Queue paymentQ;
extern Queue bakingQ;

// time/log helpers
int now_ts();
void wait_for_seconds(int seconds);
void log_chef_bakes(int ts, int chef_id, int cust_id);
void log_chef_accepts(int ts, int chef_id, int cust_id);

typedef struct { int chef_id; } ChefArg;
#include <stdlib.h>
#include <stdio.h>
#include <semaphore.h>
#include <pthread.h>

void *chef_thread(void *arg) {
    ChefArg *carg = (ChefArg*)arg;
    int my_id = carg->chef_id;
    free(carg);

    while (1) {
        // Wait for available work or closing signal
        pthread_mutex_lock(&work_mutex);
        while (payment_count == 0 && baking_count == 0 && !closing) {
            pthread_cond_wait(&work_cv, &work_mutex);
        }
        if (closing && payment_count == 0 && baking_count == 0) {
            pthread_mutex_unlock(&work_mutex);
            break;
        }
        int do_payment = 0;
        if (payment_count > 0) { do_payment = 1; payment_count--; }
        else if (baking_count > 0) { do_payment = 0; baking_count--; }
        pthread_mutex_unlock(&work_mutex);

        if (do_payment) {
            pthread_mutex_lock(&payment_mutex);
            Customer *c = (Customer*)q_pop(&paymentQ);
            pthread_mutex_unlock(&payment_mutex);
            if (c) {
                pthread_mutex_lock(&register_mutex);
                log_chef_accepts(now_ts(), my_id, c->id);
                wait_for_seconds(2);
                pthread_mutex_unlock(&register_mutex);
                sem_post(&c->payment_accepted);
            }
            continue;
        } else {
            pthread_mutex_lock(&baking_mutex);
            Customer *c = (Customer*)q_pop(&bakingQ);
            pthread_mutex_unlock(&baking_mutex);
            if (c) {
                log_chef_bakes(now_ts(), my_id, c->id);
                wait_for_seconds(2);
                sem_post(&c->cake_ready);
            }
            continue;
        }
    }

    return NULL;
}
