#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>
#include <pthread.h>
#include <signal.h>
#include "game.h"

static pthread_t spawner_thread;
static volatile int spawner_running = 0;   /* 0이 되면 스레드가 끝남 */

void* spawner_thread_func(void *arg) {
    Game *g = (Game*)arg;

    /* SIGALRM 타이머 시그널이 스레드 sleep을 방해하지 않도록 차단 */
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGALRM);
    pthread_sigmask(SIG_BLOCK, &set, NULL);

    time_t start_time = time(NULL);

    while (g->running && spawner_running) {
        usleep(600000); /* 0.6초마다 동물 생성 시도 */

        time_t elapsed = time(NULL) - start_time;
        int stage_level = (int)(elapsed / 30); /* 30초마다 난이도 상승 */

        /* 30초마다 이동 속도 감소 (move_every 작을수록 빠름, 최소 1) */
        int base_move_every = 4 - stage_level;
        if (base_move_every < 1) base_move_every = 1;

        /* 레벨 비율: 처음엔 Lv1 60%, Lv2 30%, Lv3 10% */
        int lv1_prob = 60 - (stage_level * 10);
        int lv2_prob = 30 + (stage_level * 5);
        if (lv1_prob < 20) lv1_prob = 20;
        if (lv2_prob > 50) lv2_prob = 50;

        int roll = rand() % 100;
        int animal_level = 1;
        if (roll >= lv1_prob && roll < (lv1_prob + lv2_prob)) {
            animal_level = 2;
        } else if (roll >= (lv1_prob + lv2_prob)) {
            animal_level = 3;
        }

        /* 1: 오른쪽으로 이동(왼쪽 밖에서 출발), -1: 왼쪽으로 이동(오른쪽 밖에서 출발) */
        int dir = (rand() % 2 == 0) ? 1 : -1;
        /* 화면 밖에서 시작해서 헤엄쳐 들어오게 (화면 안에서 갑자기 생기면
         * 플레이어 위에 생겨서 바로 죽을 수 있음) */
        int spawn_x = (dir == 1) ? -fish_len(animal_level) : MAP_W;
        int spawn_y = (rand() % (MAP_H - 2)) + 1;

        /* 공유 자원(g->animals) 수정 전 Mutex Lock */
        pthread_mutex_lock(&g->lock);

        /* 비어있는 슬롯(alive == 0)에 동물 생성 */
        for (int i = 0; i < MAX_ANIMALS; i++) {
            if (!g->animals[i].alive) {
                g->animals[i].x = spawn_x;
                g->animals[i].y = spawn_y;
                g->animals[i].dir = dir;
                g->animals[i].level = animal_level;
                g->animals[i].move_every = base_move_every;
                g->animals[i].alive = 1;
                break;
            }
        }

        pthread_mutex_unlock(&g->lock);
    }
    return NULL;
}

void spawner_start(Game *g) {
    spawner_running = 1;
    pthread_create(&spawner_thread, NULL, spawner_thread_func, g);
}

/* 스레드를 끝내고, 완전히 끝날 때까지 기다림 (pthread_join)
 * Game 구조체가 사라지기 전에 반드시 호출해야 함 */
void spawner_stop(void) {
    if (!spawner_running)
        return;
    spawner_running = 0;
    pthread_join(spawner_thread, NULL);
}