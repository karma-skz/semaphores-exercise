#ifndef BAKERY_H
#define BAKERY_H

#include <pthread.h>
#include <semaphore.h>
#include "queue.h"

#define MAX_CAPACITY 25
#define SOFA_SEATS 4
#define CHEF_COUNT 4

typedef struct Customer {
    int id;
    int arrival_ts;
    int seated; // bool
    sem_t can_sit;            // seat available for this customer
    sem_t cake_ready;         // baking done
    sem_t payment_accepted;   // payment accepted
} Customer;

// time
extern pthread_mutex_t time_mutex;
extern int current_time_ts;
extern int time_running;
int now_ts();
void start_clock(pthread_t *tid, int start_ts);
void stop_clock(pthread_t tid);
void wait_until(int target_ts);
void wait_for_seconds(int seconds);

// shared state
extern pthread_mutex_t state_mutex;
extern pthread_mutex_t baking_mutex;
extern pthread_mutex_t payment_mutex;
extern pthread_mutex_t register_mutex; // single cash register

extern Queue standingQ;
extern Queue bakingQ;
extern Queue paymentQ;

// work coordination
extern pthread_mutex_t work_mutex;
extern pthread_cond_t work_cv;
extern int baking_count;
extern int payment_count;
extern int closing;

extern int inside_count;
extern int seated_count;
extern int customers_alive;

// helpers
void try_seat_next_standing();
void log_customer(int ts, int id, const char *action);
void log_chef_bakes(int ts, int chef_id, int cust_id);
void log_chef_accepts(int ts, int chef_id, int cust_id);

#endif // BAKERY_H
