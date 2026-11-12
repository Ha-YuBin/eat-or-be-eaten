#ifndef GAME_H
#define GAME_H

#include <signal.h>

#define MAP_W 78
#define MAP_H 20
#define TICK_MS 50          /* 0.05초 */

/* 방향키 코드 (일반 키는 'w','a','s','d','q' 그대로) */
#define K_UP    1001
#define K_DOWN  1002
#define K_LEFT  1003
#define K_RIGHT 1004

typedef struct {
    int x, y;
    int dx, dy;             /* 헤엄치는 방향 */
    int face;               /* 1 오른쪽, -1 왼쪽 (그림 방향) */
    int level, score;
    int swim_left;          /* 남은 헤엄 칸 수 */
} Player;

typedef struct {
    Player p[2];
    int players;            /* 1 또는 2 */
    long tick;
    int running;
    /* 동물, 먹이, 스테이지는 2회 모임에서 추가 */
} Game;

/* term.c  (김건호) */
void term_init(void);       /* raw 모드 켜기 + SIGINT 처리 */
void term_restore(void);    /* 원래대로 */
int  read_key(void);        /* 키 없으면 -1, 기다리지 않음 */

/* timer.c (김건호) */
extern volatile sig_atomic_t tick_flag;
void timer_start(int ms);

/* game.c  (하유빈) */
void game_init(Game *g);
void handle_key(Game *g, int key);
void game_update(Game *g);

/* render.c (하유빈) */
void render(const Game *g);

#endif