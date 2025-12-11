#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <semaphore.h>

// Shared declarations (formerly from headers)
#define MAX_CAPACITY 25
#define SOFA_SEATS 4
#define CHEF_COUNT 4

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

// shared globals and helpers
extern pthread_mutex_t state_mutex;
extern pthread_mutex_t baking_mutex;
extern pthread_mutex_t payment_mutex;
extern pthread_mutex_t register_mutex;
extern pthread_mutex_t work_mutex;
extern pthread_cond_t work_cv;
extern int baking_count;
extern int payment_count;
extern int closing;
extern Queue standingQ, bakingQ, paymentQ;
extern int inside_count, seated_count, customers_alive;

int now_ts();
void start_clock(pthread_t *tid, int start_ts);
void stop_clock(pthread_t tid);
void wait_until(int target_ts);
void wait_for_seconds(int seconds);
void try_seat_next_standing();
void log_customer(int ts, int id, const char *action);
void log_chef_bakes(int ts, int chef_id, int cust_id);
void log_chef_accepts(int ts, int chef_id, int cust_id);

typedef struct { int chef_id; } ChefArg;
void *chef_thread(void *arg);

typedef struct { Customer *cust; } CustomerArg;

static void *customer_thread(void *arg) {
    CustomerArg *carg = (CustomerArg*)arg;
    Customer *me = carg->cust;
    free(carg);

    // Wait until arrival timestamp
    wait_until(me->arrival_ts);

    // Try to enter
    pthread_mutex_lock(&state_mutex);
    if (inside_count >= MAX_CAPACITY) {
        // Cannot enter
        pthread_mutex_unlock(&state_mutex);
        return NULL;
    }
    inside_count++;
    customers_alive++;
    pthread_mutex_unlock(&state_mutex);

    log_customer(now_ts(), me->id, "enters");
    wait_for_seconds(1); // entering takes 1s

    // Try to sit or wait standing
    pthread_mutex_lock(&state_mutex);
    if (seated_count < SOFA_SEATS) {
        seated_count++;
        me->seated = 1;
        pthread_mutex_unlock(&state_mutex);
    } else {
        // stand in queue
        q_push(&standingQ, me);
        pthread_mutex_unlock(&state_mutex);
        // wait to be allowed to sit
        sem_wait(&me->can_sit);
    }

    log_customer(now_ts(), me->id, "sits");
    wait_for_seconds(1); // sitting action takes 1s

    // Request cake (customer-side action)
    log_customer(now_ts(), me->id, "requests cake");
    // requesting takes 1s, then enqueue for baking at next tick
    wait_for_seconds(1);
    pthread_mutex_lock(&baking_mutex);
    q_push(&bakingQ, me);
    pthread_mutex_unlock(&baking_mutex);
    pthread_mutex_lock(&work_mutex);
    baking_count++;
    pthread_cond_signal(&work_cv);
    pthread_mutex_unlock(&work_mutex);

    // Wait for cake to be ready
    sem_wait(&me->cake_ready);

    // Pay (customer-side), then enqueue for acceptance
    log_customer(now_ts(), me->id, "pays");
    wait_for_seconds(1); // paying takes 1s

    pthread_mutex_lock(&payment_mutex);
    q_push(&paymentQ, me);
    pthread_mutex_unlock(&payment_mutex);
    pthread_mutex_lock(&work_mutex);
    payment_count++;
    pthread_cond_signal(&work_cv);
    pthread_mutex_unlock(&work_mutex);

    // Wait for chef to accept payment
    sem_wait(&me->payment_accepted);

    // Leave: free capacity immediately when leaving begins
    log_customer(now_ts(), me->id, "leaves");
    pthread_mutex_lock(&state_mutex);
    if (me->seated) {
        seated_count--;
        try_seat_next_standing();
    }
    inside_count--;
    customers_alive--;
    pthread_mutex_unlock(&state_mutex);
    // wait_for_seconds(1); // leaving takes 1s

    return NULL;
}

// Chef thread moved to chef.c

// ==========================
// Input parsing and main
// ==========================
typedef struct { int ts; int id; } Arrival;

static int cmp_arrival(const void *a, const void *b) {
    const Arrival *x = (const Arrival*)a;
    const Arrival *y = (const Arrival*)b;
    if (x->ts != y->ts) return x->ts - y->ts;
    return x->id - y->id;
}

int main(void) {
    // Read input lines until EOF or a line containing <EOF>
    Arrival *arr = NULL;
    size_t arr_cap = 0, arr_len = 0;

    char line[256];
    while (fgets(line, sizeof(line), stdin)) {
        // stop if line contains <EOF>
        if (strstr(line, "<EOF>") != NULL) break;
        // expected format: <time_stamp> Customer <id>
        int ts, id;
        char word[64];
        if (sscanf(line, "%d %63s %d", &ts, word, &id) == 3) {
            if (strcmp(word, "Customer") != 0) {
                continue; // ignore malformed line
            }
            if (arr_len == arr_cap) {
                arr_cap = arr_cap ? arr_cap * 2 : 16;
                arr = (Arrival*)realloc(arr, arr_cap * sizeof(Arrival));
            }
            arr[arr_len].ts = ts;
            arr[arr_len].id = id;
            arr_len++;
        }
    }

    if (arr_len == 0) {
        free(arr);
        return 0;
    }

    // Sort arrivals by time then id (to stabilize deterministic thread create order)
    qsort(arr, arr_len, sizeof(Arrival), cmp_arrival);

    // Initialize queues
    q_init(&standingQ);
    q_init(&bakingQ);
    q_init(&paymentQ);

    // Start clock at min timestamp
    pthread_t clock_tid;
    start_clock(&clock_tid, arr[0].ts);

    // Create chef threads
    pthread_t chef_tids[CHEF_COUNT];
    for (int i = 0; i < CHEF_COUNT; ++i) {
        ChefArg *carg = (ChefArg*)malloc(sizeof(ChefArg));
        carg->chef_id = i + 1; // 1-based
        pthread_create(&chef_tids[i], NULL, chef_thread, carg);
    }

    // Create customer threads (one per arrival)
    pthread_t *cust_tids = (pthread_t*)malloc(sizeof(pthread_t) * arr_len);
    Customer **cust_objs = (Customer**)malloc(sizeof(Customer*) * arr_len);
    for (size_t i = 0; i < arr_len; ++i) {
        Customer *c = (Customer*)calloc(1, sizeof(Customer));
        c->id = arr[i].id;
        c->arrival_ts = arr[i].ts;
        c->seated = 0;
        sem_init(&c->can_sit, 0, 0);
        sem_init(&c->cake_ready, 0, 0);
        sem_init(&c->payment_accepted, 0, 0);
        cust_objs[i] = c;

        CustomerArg *carg = (CustomerArg*)malloc(sizeof(CustomerArg));
        carg->cust = c;
        pthread_create(&cust_tids[i], NULL, customer_thread, carg);
    }

    // Wait for all customers to finish
    for (size_t i = 0; i < arr_len; ++i) {
        pthread_join(cust_tids[i], NULL);
    }

    // Stop clock
    stop_clock(clock_tid);

    // At this point, no customers remain; wait until queues drain, then signal closing
    while (1) {
        pthread_mutex_lock(&payment_mutex);
        int pq = q_size(&paymentQ);
        pthread_mutex_unlock(&payment_mutex);
        pthread_mutex_lock(&baking_mutex);
        int bq = q_size(&bakingQ);
        pthread_mutex_unlock(&baking_mutex);
        if (pq == 0 && bq == 0) break;
        sleep(1);
    }
    
    pthread_mutex_lock(&work_mutex);
    closing = 1;
    pthread_cond_broadcast(&work_cv);
    pthread_mutex_unlock(&work_mutex);

    // Join chef threads
    for (int i = 0; i < CHEF_COUNT; ++i) {
        pthread_join(chef_tids[i], NULL);
    }

    // Cleanup
    for (size_t i = 0; i < arr_len; ++i) {
        sem_destroy(&cust_objs[i]->can_sit);
        sem_destroy(&cust_objs[i]->cake_ready);
        sem_destroy(&cust_objs[i]->payment_accepted);
        free(cust_objs[i]);
    }
    free(cust_tids);
    free(cust_objs);
    free(arr);

    // no global semaphores to destroy

    // drain queues if any (should be empty)
    while (q_pop(&standingQ));
    while (q_pop(&bakingQ));
    while (q_pop(&paymentQ));

    return 0;
}