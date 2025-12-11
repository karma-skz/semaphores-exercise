#ifndef CHEF_H
#define CHEF_H

#include <pthread.h>

typedef struct {
    int chef_id;
} ChefArg;

void *chef_thread(void *arg);

#endif // CHEF_H
