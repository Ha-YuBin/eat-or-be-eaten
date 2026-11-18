#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <string.h>
#include "game.h"

static pthread_t spawner_thread;
static atomic_int spawner_running; /* 메인 스레드가 안전하게 스폰 스레드를 종료 */
static int spawner_started;

typedef struct {
    int max_level;
    int max_animals;
} SpawnStage;

/* 단계별 물고기 레벨 상한과 동시에 살아 있을 수 있는 마릿수 */
static const SpawnStage spawn_stages[] = {
    { 1,  15 },          /* 시작 단계: 최대 Lv1, 15마리 */
    { 2,  20 },          /* 1단계 이후: 최대 Lv2, 20마리 */
    { 3,  30 },          /* 2단계 이후: 최대 Lv3, 30마리 */
    { 4, MAX_ANIMALS }  /* 마지막 단계: 최대 Lv4, 전체 슬롯 */
};

void* spawner_thread_func(void *arg) {
    Game *g = (Game*)arg;

    /* SIGALRM 타이머 시그널이 스레드 sleep을 방해하지 않도록 차단 */
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGALRM);
    pthread_sigmask(SIG_BLOCK, &set, NULL);

    time_t start_time = time(NULL);

    while (atomic_load(&spawner_running)) {
        usleep(ANIMAL_SPAWN_INTERVAL_MS * 1000);
        if (!atomic_load(&spawner_running))
            break;

        /* 경과 시간에 맞는 단계를 고르고, 마지막 단계 이후에는 상한을 유지 */
        time_t elapsed = time(NULL) - start_time;
        int stage = (int)(elapsed / ANIMAL_STAGE_SECONDS);
        int stage_count = (int)(sizeof(spawn_stages) / sizeof(spawn_stages[0]));
        if (stage >= stage_count)
            stage = stage_count - 1;

        /* 단계가 오를수록 더 자주 움직이게 함. 최소 간격은 1틱 */
        int base_move_every = 4 - stage;
        if (base_move_every < 1) base_move_every = 1;

        /* 게임 업데이트와 동시 접근하지 않도록 동물 배열을 잠금 */
        pthread_mutex_lock(&g->lock);

        /* 얼음 바다: F를 먹어서 적이 멈춘 동안에는 새로 만들지 않음 */
        if (g->frozen_ticks > 0) {
            pthread_mutex_unlock(&g->lock);
            continue;
        }

        int alive_count = 0;
        int free_slot = -1;
        /* 현재 생존 수를 세고 재사용할 빈 배열 칸을 찾음 */
        for (int i = 0; i < MAX_ANIMALS; i++) {
            if (g->animals[i].alive)
                alive_count++;
            else if (free_slot == -1)
                free_slot = i;
        }

        if (alive_count < spawn_stages[stage].max_animals && free_slot != -1) {
            /* 현재 단계의 레벨 상한 안에서 레벨을 정하고 가장자리에서 입장 */
            int animal_level = (rand() % spawn_stages[stage].max_level) + 1;
            int dir = (rand() % 2 == 0) ? 1 : -1;
            int spawn_x = (dir == 1) ? -fish_len(animal_level) : MAP_W;
            int first_y = (rand() % (MAP_H - 2)) + 1;
            int spawn_y = -1;

            /* 무작위 행부터 검사해 같은 행의 기존 물고기와 최소 간격을 확보 */
            for (int offset = 0; offset < MAP_H - 2; offset++) {
                int y = 1 + (first_y - 1 + offset) % (MAP_H - 2);
                int separated = 1;

                for (int i = 0; i < MAX_ANIMALS; i++) {
                    Animal *other = &g->animals[i];
                    if (!other->alive || other->y != y)
                        continue;

                    int new_len = fish_len(animal_level);
                    int other_len = fish_len(other->level);
                    if (spawn_x < other->x + other_len + ANIMAL_MIN_GAP &&
                        other->x < spawn_x + new_len + ANIMAL_MIN_GAP) {
                        separated = 0;
                        break;
                    }
                }

                if (separated) {
                    spawn_y = y;
                    break;
                }
            }

            if (spawn_y != -1) {
                Animal *animal = &g->animals[free_slot];
                animal->x = spawn_x;
                animal->y = spawn_y;
                animal->dir = dir;
                animal->level = animal_level;
                animal->move_every = base_move_every;
                animal->slide_left = 0;         /* 얼음 바다 미끄러짐 초기화 */
                animal->alive = 1;
            }
        }

        pthread_mutex_unlock(&g->lock);
    }
    return NULL;
}

void spawner_start(Game *g) {
    atomic_store(&spawner_running, 1);
    int error = pthread_create(&spawner_thread, NULL, spawner_thread_func, g);
    if (error != 0) {
        atomic_store(&spawner_running, 0);
        fprintf(stderr, "동물 생성 스레드를 시작하지 못했습니다: %s\n", strerror(error));
        return;
    }
    spawner_started = 1;
}

/* 게임 상태와 뮤텍스를 정리하기 전에 스폰 스레드 종료를 기다림 */
void spawner_stop(void) {
    atomic_store(&spawner_running, 0);
    if (spawner_started) {
        pthread_join(spawner_thread, NULL);
        spawner_started = 0;
    }
}