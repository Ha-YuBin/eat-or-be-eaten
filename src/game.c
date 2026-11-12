/* game.c - 플레이어 이동과 게임 규칙 (담당: 하유빈) */
#include <string.h>
#include "game.h"

#define MOVE_EVERY_VER 2    /* 몇 틱마다 세로로 한 칸 움직이는지 (2틱 = 0.1초) */
#define MOVE_EVERY_HOR 2    /* 몇 틱마다 가로로 한 칸 움직이는지 (2틱 = 0.1초) */
#define SWIM_CELLS_VER 2    /* 키 한 번에 세로로 헤엄치는 칸 수 */
#define SWIM_CELLS_HOR 5    /* 키 한 번에 가로로 헤엄치는 칸 수 */
#define FISH_LEN   3    /* Lv1 물고기 "><>" 의 길이 */

/* 게임 시작 상태 만들기 */
void game_init(Game *g)
{
    memset(g, 0, sizeof(*g));
    g->players = 1;
    g->running = 1;

    Player *p = &g->p[0];
    p->x = (MAP_W - FISH_LEN) / 2;   /* 맵 가운데 */
    p->y = MAP_H / 2;
    p->face = 1;                     /* 오른쪽을 보고 시작 */
    p->level = 1;
}

/* 방향을 정하고, 헤엄칠 칸 수를 다시 채움 */
static void swim(Player *p, int dx, int dy)
{
    p->dx = dx;
    p->dy = dy;
    if (dx != 0){
        p->face = dx;                /* 좌우로 갈 때만 그림 방향이 바뀜 */
        p->swim_left = SWIM_CELLS_HOR;
    }
    else
        p->swim_left = SWIM_CELLS_VER;
}

/* 키 하나를 처리 */
void handle_key(Game *g, int key)
{
    Player *p1 = &g->p[0];
    /* 1인 모드에서는 방향키도 P1이 씀 */
    Player *p2 = (g->players == 2) ? &g->p[1] : &g->p[0];

    switch (key) {
    case 'w': case 'W': swim(p1,  0, -1); break;
    case 's': case 'S': swim(p1,  0,  1); break;
    case 'a': case 'A': swim(p1, -1,  0); break;
    case 'd': case 'D': swim(p1,  1,  0); break;

    case K_UP:    swim(p2,  0, -1); break;
    case K_DOWN:  swim(p2,  0,  1); break;
    case K_LEFT:  swim(p2, -1,  0); break;
    case K_RIGHT: swim(p2,  1,  0); break;

    case 'q': case 'Q': g->running = 0; break;
    }
}

/* 플레이어 한 명을 한 칸 움직임 */
static void move_player(Player *p)
{
    if (p->swim_left <= 0)
        return;

    int nx = p->x + p->dx;
    int ny = p->y + p->dy;

    /* 맵 밖으로 나가면 그 자리에서 멈춤 */
    if (nx < 0 || nx > MAP_W - FISH_LEN || ny < 0 || ny > MAP_H - 1) {
        p->swim_left = 0;
        return;
    }
    p->x = nx;
    p->y = ny;
    p->swim_left--;
}

/* 매 틱마다 호출됨 */
void game_update(Game *g)
{
    g->tick++;

    for (int i = 0; i < g->players; i++) {
        Player *p = &g->p[i];

        /* 세로로 헤엄치는 중이면 세로 간격, 아니면 가로 간격 */
        int every = (p->dy != 0) ? MOVE_EVERY_VER : MOVE_EVERY_HOR;

        if (g->tick % every == 0)
            move_player(p);
    }
}