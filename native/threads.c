#include <emscripten.h>
#include <emscripten/stack.h>
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>

#define THREADS 256
#define STACK (1 << 20)

enum { FREE, READY, WAITING, DONE };

typedef struct {
    int state;
    void *(*run)(void *);
    void *arg;
    void *result;
    const void *on;
    double until;
    int late;
    char *stack;
    unsigned order;
} Thread;

static Thread threads[THREADS] = {{.state = READY}};
static int current;
static unsigned order;
static const char input;

extern void _emscripten_stack_restore(uintptr_t);
extern void ff_suspend(int id);
extern int ff_input(void *to, int size);
extern ssize_t __real_read(int, void *, size_t);

static void ready(Thread *thread) {
    thread->state = READY;
    thread->on = NULL;
    thread->order = ++order;
}

static int block(const void *on, double until) {
    int id = current;
    uintptr_t stack = emscripten_stack_get_current();
    threads[id].state = WAITING;
    threads[id].on = on;
    threads[id].until = until;
    threads[id].late = 0;
    threads[id].order = ++order;
    ff_suspend(id);
    _emscripten_stack_restore(stack);
    current = id;
    return threads[id].late;
}

static void wake(const void *on, int all) {
    for (;;) {
        Thread *found = NULL;
        for (int i = 0; i < THREADS; i++) {
            Thread *each = &threads[i];
            if (each->state == WAITING && each->on == on && (!found || (int) (each->order - found->order) < 0)) {
                found = each;
            }
        }
        if (!found) {
            return;
        }
        ready(found);
        if (!all) {
            return;
        }
    }
}

EMSCRIPTEN_KEEPALIVE int ff_next(void) {
    double now = emscripten_get_now();
    int found = -1;
    for (int i = 0; i < THREADS; i++) {
        Thread *each = &threads[i];
        if (each->state == WAITING && each->until > 0 && each->until <= now) {
            ready(each);
            each->late = 1;
        }
        if (each->state == READY && (found < 0 || (int) (each->order - threads[found].order) < 0)) {
            found = i;
        }
    }
    if (found >= 0) {
        current = found;
    }
    return found;
}

EMSCRIPTEN_KEEPALIVE double ff_sleep(void) {
    double first = 0;
    for (int i = 0; i < THREADS; i++) {
        if (threads[i].state == WAITING && threads[i].until > 0 && (!first || threads[i].until < first)) {
            first = threads[i].until;
        }
    }
    if (!first) {
        return -1;
    }
    double left = first - emscripten_get_now();
    return left > 0 ? left : 0;
}

EMSCRIPTEN_KEEPALIVE void ff_wake_input(void) {
    wake(&input, 1);
}

EMSCRIPTEN_KEEPALIVE uintptr_t ff_stack(int id) {
    return (uintptr_t) threads[id].stack + STACK;
}

EMSCRIPTEN_KEEPALIVE void ff_run(int id) {
    threads[id].result = threads[id].run(threads[id].arg);
    threads[id].state = DONE;
    wake(&threads[id], 1);
}

int ff_create(pthread_t *thread, const pthread_attr_t *attr, void *(*run)(void *), void *arg) {
    for (int i = 1; i < THREADS; i++) {
        Thread *each = &threads[i];
        if (each->state == FREE) {
            char *stack = each->stack ? each->stack : aligned_alloc(16, STACK);
            if (!stack) {
                return EAGAIN;
            }
            *each = (Thread) {.run = run, .arg = arg, .stack = stack};
            ready(each);
            *thread = (pthread_t) (uintptr_t) i;
            return 0;
        }
    }
    return EAGAIN;
}

int ff_join(pthread_t thread, void **result) {
    Thread *each = &threads[(uintptr_t) thread];
    while (each->state != DONE) {
        block(each, 0);
    }
    if (result) {
        *result = each->result;
    }
    each->state = FREE;
    return 0;
}

int ff_trylock(pthread_mutex_t *mutex) {
    int *locked = (int *) mutex;
    if (*locked) {
        return EBUSY;
    }
    *locked = 1;
    return 0;
}

int ff_lock(pthread_mutex_t *mutex) {
    while (ff_trylock(mutex)) {
        block(mutex, 0);
    }
    return 0;
}

int ff_unlock(pthread_mutex_t *mutex) {
    *(int *) mutex = 0;
    wake(mutex, 0);
    return 0;
}

int ff_mutex_init(pthread_mutex_t *mutex, const pthread_mutexattr_t *attr) {
    memset(mutex, 0, sizeof(*mutex));
    return 0;
}

int ff_mutex_destroy(pthread_mutex_t *mutex) {
    return 0;
}

int ff_wait(pthread_cond_t *cond, pthread_mutex_t *mutex) {
    ff_unlock(mutex);
    block(cond, 0);
    ff_lock(mutex);
    return 0;
}

int ff_timedwait(pthread_cond_t *cond, pthread_mutex_t *mutex, const struct timespec *until) {
    struct timespec now;
    clock_gettime(CLOCK_REALTIME, &now);
    double left = (until->tv_sec - now.tv_sec) * 1e3 + (until->tv_nsec - now.tv_nsec) / 1e6;
    ff_unlock(mutex);
    int late = block(cond, emscripten_get_now() + (left > 0 ? left : 0));
    ff_lock(mutex);
    return late ? ETIMEDOUT : 0;
}

int ff_signal(pthread_cond_t *cond) {
    wake(cond, 0);
    return 0;
}

int ff_broadcast(pthread_cond_t *cond) {
    wake(cond, 1);
    return 0;
}

int ff_cond_init(pthread_cond_t *cond, const pthread_condattr_t *attr) {
    memset(cond, 0, sizeof(*cond));
    return 0;
}

int ff_cond_destroy(pthread_cond_t *cond) {
    return 0;
}

int ff_once(pthread_once_t *once, void (*run)(void)) {
    if (!*once) {
        *once = 1;
        run();
    }
    return 0;
}

ssize_t __wrap_read(int file, void *to, size_t size) {
    struct stat info;
    if (fstat(file, &info) || !S_ISCHR(info.st_mode)) {
        return __real_read(file, to, size);
    }
    for (;;) {
        int got = ff_input(to, size);
        if (got >= 0) {
            return got;
        }
        block(&input, 0);
    }
}
