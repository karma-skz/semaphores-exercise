#ifndef QUEUE_H
#define QUEUE_H

#include <stddef.h>

typedef struct QueueNode {
    void *ptr;
    struct QueueNode *next;
} QueueNode;

typedef struct Queue {
    QueueNode *head;
    QueueNode *tail;
    int size;
} Queue;

void q_init(Queue *q);
void q_push(Queue *q, void *ptr);
void *q_pop(Queue *q);
int q_size(Queue *q);

#endif // QUEUE_H
