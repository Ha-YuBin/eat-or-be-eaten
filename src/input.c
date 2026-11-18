#include <stdio.h>
#include <unistd.h>
#include <pthread.h>
#include <signal.h>
#include "game.h"

static pthread_t input_thread;

void* input_thread_func(void *arg) {
    Game *g = (Game*)arg;

    /* SIGALRM 차단 */
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGALRM);
    pthread_sigmask(SIG_BLOCK, &set, NULL);

    while (g->running) {
        int k = read_key();
        if (k != -1) {
            pthread_mutex_lock(&g->lock);
            handle_key(g, k);
            pthread_mutex_unlock(&g->lock);
        }
        usleep(10000); // 10ms 대기
    }
    return NULL;
}

void input_start(Game *g) {
    pthread_create(&input_thread, NULL, input_thread_func, g);
}
