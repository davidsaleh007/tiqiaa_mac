#include "platform_utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <time.h>

#ifdef __APPLE__
#include <pthread.h>
#include <unistd.h>
#include <sys/time.h>
#elif __linux__
#include <pthread.h>
#include <unistd.h>
#include <sys/time.h>
#else
#error "Unsupported platform"
#endif

/* Thread implementation using pthread */
struct platform_thread {
    pthread_t handle;
    platform_thread_func_t func;
    void* arg;
};

/* Mutex implementation using pthread */
struct platform_mutex {
    pthread_mutex_t handle;
};

static platform_signal_handler_t signal_handler = NULL;

static void internal_signal_handler(int signal) {
    if (signal_handler) {
        signal_handler(signal);
    }
}

int platform_init(void) {
    /* Platform-specific initialization */
#ifdef __APPLE__
    /* macOS specific initialization if needed */
#elif __linux__
    /* Linux specific initialization if needed */
#endif
    return 0;
}

void platform_cleanup(void) {
    /* Platform-specific cleanup */
}

platform_thread_t* platform_thread_create(platform_thread_func_t func, void* arg) {
    platform_thread_t* thread = malloc(sizeof(platform_thread_t));
    if (!thread) {
        return NULL;
    }
    
    thread->func = func;
    thread->arg = arg;
    
    if (pthread_create(&thread->handle, NULL, func, arg) != 0) {
        free(thread);
        return NULL;
    }
    
    return thread;
}

int platform_thread_join(platform_thread_t* thread) {
    if (!thread) {
        return -1;
    }
    
    return pthread_join(thread->handle, NULL);
}

void platform_thread_destroy(platform_thread_t* thread) {
    if (thread) {
        free(thread);
    }
}

platform_mutex_t* platform_mutex_create(void) {
    platform_mutex_t* mutex = malloc(sizeof(platform_mutex_t));
    if (!mutex) {
        return NULL;
    }
    
    if (pthread_mutex_init(&mutex->handle, NULL) != 0) {
        free(mutex);
        return NULL;
    }
    
    return mutex;
}

int platform_mutex_lock(platform_mutex_t* mutex) {
    if (!mutex) {
        return -1;
    }
    
    return pthread_mutex_lock(&mutex->handle);
}

int platform_mutex_unlock(platform_mutex_t* mutex) {
    if (!mutex) {
        return -1;
    }
    
    return pthread_mutex_unlock(&mutex->handle);
}

void platform_mutex_destroy(platform_mutex_t* mutex) {
    if (mutex) {
        pthread_mutex_destroy(&mutex->handle);
        free(mutex);
    }
}

void platform_sleep_ms(uint32_t milliseconds) {
    usleep(milliseconds * 1000);
}

uint64_t platform_get_time_ms(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000 + tv.tv_usec / 1000;
}

void platform_setup_signal_handler(platform_signal_handler_t handler) {
    signal_handler = handler;
    signal(SIGINT, internal_signal_handler);
    signal(SIGTERM, internal_signal_handler);
}