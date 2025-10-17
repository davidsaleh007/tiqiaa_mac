#ifndef PLATFORM_UTILS_H
#define PLATFORM_UTILS_H

#include <stdint.h>
#include <stdbool.h>

/* Platform-specific initialization */
int platform_init(void);
void platform_cleanup(void);

/* Threading utilities */
typedef struct platform_thread platform_thread_t;
typedef void* (*platform_thread_func_t)(void* arg);

platform_thread_t* platform_thread_create(platform_thread_func_t func, void* arg);
int platform_thread_join(platform_thread_t* thread);
void platform_thread_destroy(platform_thread_t* thread);

/* Mutex utilities */
typedef struct platform_mutex platform_mutex_t;

platform_mutex_t* platform_mutex_create(void);
int platform_mutex_lock(platform_mutex_t* mutex);
int platform_mutex_unlock(platform_mutex_t* mutex);
void platform_mutex_destroy(platform_mutex_t* mutex);

/* Timing utilities */
void platform_sleep_ms(uint32_t milliseconds);
uint64_t platform_get_time_ms(void);

/* Signal handling for graceful shutdown */
typedef void (*platform_signal_handler_t)(int signal);
void platform_setup_signal_handler(platform_signal_handler_t handler);

#endif /* PLATFORM_UTILS_H */