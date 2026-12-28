#pragma once
#include <pthread.h>

int ff_create(pthread_t *, const pthread_attr_t *, void *(*)(void *), void *);
int ff_join(pthread_t, void **);
int ff_lock(pthread_mutex_t *);
int ff_trylock(pthread_mutex_t *);
int ff_unlock(pthread_mutex_t *);
int ff_mutex_init(pthread_mutex_t *, const pthread_mutexattr_t *);
int ff_mutex_destroy(pthread_mutex_t *);
int ff_wait(pthread_cond_t *, pthread_mutex_t *);
int ff_timedwait(pthread_cond_t *, pthread_mutex_t *, const struct timespec *);
int ff_signal(pthread_cond_t *);
int ff_broadcast(pthread_cond_t *);
int ff_cond_init(pthread_cond_t *, const pthread_condattr_t *);
int ff_cond_destroy(pthread_cond_t *);
int ff_once(pthread_once_t *, void (*)(void));

#define pthread_create ff_create
#define pthread_join ff_join
#define pthread_mutex_lock ff_lock
#define pthread_mutex_trylock ff_trylock
#define pthread_mutex_unlock ff_unlock
#define pthread_mutex_init ff_mutex_init
#define pthread_mutex_destroy ff_mutex_destroy
#define pthread_cond_wait ff_wait
#define pthread_cond_timedwait ff_timedwait
#define pthread_cond_signal ff_signal
#define pthread_cond_broadcast ff_broadcast
#define pthread_cond_init ff_cond_init
#define pthread_cond_destroy ff_cond_destroy
#define pthread_once ff_once
