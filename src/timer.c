#include <stdio.h>
#include <string.h>
#include <signal.h>
#include <sys/time.h>
#include "game.h"

volatile sig_atomic_t tick_flag = 0;

static void sigalrm_handler(int sig) {
    (void)sig;
    tick_flag = 1;
}

void timer_start(int ms) {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = sigalrm_handler;
    sigaction(SIGALRM, &sa, NULL);

    struct itimerval timer;
    long usec = ms * 1000;

    timer.it_interval.tv_sec = usec / 1000000;
    timer.it_interval.tv_usec = usec % 1000000;
    timer.it_value = timer.it_interval;

    setitimer(ITIMER_REAL, &timer, NULL);
}
