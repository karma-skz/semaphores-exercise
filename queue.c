#include <stdlib.h>

typedef struct QueueNode { void *ptr; struct QueueNode *next; } QueueNode;
typedef struct Queue { QueueNode *head; QueueNode *tail; int size; } Queue;

void q_init(Queue *q) {
    q->head = q->tail = NULL;
    q->size = 0;
}

void q_push(Queue *q, void *ptr) {
    QueueNode *n = (QueueNode*)malloc(sizeof(QueueNode));
    n->ptr = ptr;
    n->next = NULL;
    if (!q->tail) {
        q->head = q->tail = n;
    } else {
        q->tail->next = n;
        q->tail = n;
    }
    q->size++;
}

void *q_pop(Queue *q) {
    if (!q->head) return NULL;
    QueueNode *n = q->head;
    void *ptr = n->ptr;
    q->head = n->next;
    if (!q->head) q->tail = NULL;
    free(n);
    q->size--;
    return ptr;
}

int q_size(Queue *q) { return q->size; }
