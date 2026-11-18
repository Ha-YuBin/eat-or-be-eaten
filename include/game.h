#ifndef GAME_H
#define GAME_H

#include <signal.h>
#include <pthread.h>

#define MAP_W 78
#define MAP_H 20
#define TICK_MS 50          /* 0.05초 */

#define MAX_FOODS 10
#define MAX_ANIMALS 30

/* 방향키 코드 (일반 키는 'w','a','s','d','q' 그대로) */
#define K_UP    1001
#define K_DOWN  1002
#define K_LEFT  1003
#define K_RIGHT 1004

typedef struct {
    int x, y;
    int dir;            /* 1 오른쪽으로, -1 왼쪽으로 */
    int level;          /* 1~4 */
    int move_every;     /* 몇 틱마다 한 칸 (작을수록 빠름) */
    int alive;
} Animal;

typedef struct {
    int x, y;
    int dx, dy;             /* 헤엄치는 방향 */
    int face;               /* 1 오른쪽, -1 왼쪽 (그림 방향) */
    int level, score;       /* level 1~4 */
    int swim_left;          /* 남은 헤엄 칸 수 */
    int boost_ticks;        /* @ 부스트 남은 틱 */
} Player;

typedef struct {
    int x, y;
    char type;              /* '*' 일반 +1점, '@' 보너스 +3점 */
    int alive;
} Food;

typedef struct {
    Player p[2];
    int players;            /* 1 또는 2 */
    Food foods[MAX_FOODS];
    Animal animals[MAX_ANIMALS];
    int game_over;
    int winner;             /* 2인용: 0 진행 중, 1 P1 승리, 2 P2 승리 */
    long tick;
    int running;
    pthread_mutex_t lock;   /* 여러 스레드가 같이 쓸 때 보호 */
} Game;

/* term.c  (김건호) */
void term_init(void);       /* raw 모드 켜기 + SIGINT 처리 */
void term_restore(void);    /* 원래대로 */
int  read_key(void);        /* 키 없으면 -1 */

/* timer.c (김건호) */
extern volatile sig_atomic_t tick_flag;
void timer_start(int ms);

/* input.c (김건호) */
void input_start(Game *g);  /* 입력 스레드 시작 */

/* spawner.c (김건호) */
void spawner_start(Game *g);  /* 동물 생성 스레드 시작 */
void spawner_stop(void);      /* 동물 생성 스레드 끝내기 (끝날 때까지 기다림) */

/* leaderboard.c (김건호) */
void leaderboard_add(const char *name, int score);
void leaderboard_show(void);

/* game.c  (하유빈) */
void game_init(Game *g);
void game_setup_players(Game *g, int n);  /* 1인/2인 시작 위치 설정 */
void handle_key(Game *g, int key);
void game_update(Game *g);
int  fish_len(int level);   /* 레벨별 물고기 길이 */

/* render.c (하유빈) */
void render(const Game *g);
void render_menu(int sel);  /* 메인 메뉴 그리기 (sel: 선택된 항목 0~3) */

#endif