/* game.c - 플레이어 이동과 게임 규칙 (담당: 하유빈) */
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include "game.h"

#define MOVE_EVERY_HOR 2    /* 가로: 2틱(0.1초)마다 한 칸 */
#define MOVE_EVERY_VER 4    /* 세로: 4틱(0.2초)마다 한 칸 (터미널 칸이 세로로 길어서) */
#define SWIM_CELLS_HOR 5    /* 키 한 번에 가로로 헤엄치는 칸 수 */
#define SWIM_CELLS_VER 2    /* 키 한 번에 세로로 헤엄치는 칸 수 */

#define BOOST_TICKS 60      /* @ 부스트 시간: 60틱 = 3초 */
#define FREEZE_TICKS 40     /* 얼음 바다 F 아이템: 40틱 = 2초 동안 적 정지 */
#define SLIDE_CELLS 3       /* 얼음 바다: 적이 한 번 미끄러질 때 칸 수 */
#define SLIDE_CHANCE 10     /* 얼음 바다: 적이 움직일 때 미끄러질 확률(%) */

/* 임시 테스트용 동물: 친구의 spawner가 오기 전까지만 1, 그다음 0으로 */
#define TEST_ANIMALS 0

/* 레벨별 물고기 길이. render.c의 모양 표와 반드시 같아야 함
 * Lv1 ><>  Lv2 ><o>  Lv3 ><))o>  Lv4 ><((((o> */
int fish_len(int level)
{
    static const int len[] = { 3, 4, 6, 8 };
    if (level < 1) level = 1;
    if (level > 4) level = 4;
    return len[level - 1];
}

/* 먹이 하나를 다른 먹이와 겹치지 않는 새 위치에 놓음 (김건호) */
static void place_food(Game *g, Food *f, char type)
{
    int old_x = f->x;
    int old_y = f->y;
    /* 시작점을 무작위로 정하고 맵 전체를 훑어 새 위치를 찾음 */
    int start = rand() % (MAP_W * MAP_H);

    for (int offset = 0; offset < MAP_W * MAP_H; offset++) {
        int pos = (start + offset) % (MAP_W * MAP_H);
        int x = pos % MAP_W;
        int y = pos / MAP_W;
        /* 직전 위치와 다른 먹이가 차지한 위치는 건너뜀 */
        int occupied = (x == old_x && y == old_y);

        for (int i = 0; i < MAX_FOODS && !occupied; i++) {
            Food *other = &g->foods[i];
            if (other != f && other->alive && other->x == x && other->y == y)
                occupied = 1;
        }

        if (!occupied) {
            f->x = x;
            f->y = y;
            break;
        }
    }

    f->type = type;
    /* 게임 틱으로 수명을 계산하므로 게임이 멈추면 시간도 흐르지 않음 */
    f->expires_tick = g->tick + (FOOD_LIFETIME_SECONDS * 1000L / TICK_MS);
    f->alive = 1;
}

/* 게임 시작 상태 만들기 */
void game_init(Game *g)
{
    /* 주의: lock(mutex)은 main.c에서 초기화하므로 memset으로 덮어쓰지 않게
     * game_init은 pthread_mutex_init보다 먼저 호출되어야 함 */
    memset(g, 0, sizeof(*g));
    srand((unsigned)time(NULL));    /* 랜덤 시드는 여기서 딱 한 번 */

    g->players = 1;
    g->running = 1;

    Player *p = &g->p[0];
    p->x = (MAP_W - fish_len(1)) / 2;   /* 맵 가운데 */
    p->y = MAP_H / 2;
    p->face = 1;                        /* 오른쪽을 보고 시작 */
    p->level = 1;
    p->energy = ENERGY_MAX;             /* 에너지 가득 찬 상태로 시작 */

    /* 일반 먹이와 보너스 먹이 생성 (보너스 @ 1개) */
    for (int i = 0; i < INITIAL_FOOD_COUNT; i++)
        place_food(g, &g->foods[i], i == 0 ? '@' : '*');

#if TEST_ANIMALS
    /* 테스트용 동물 3마리 (spawner 완성되면 TEST_ANIMALS를 0으로) */
    g->animals[0] = (Animal){ .x = 0,         .y = 3,  .dir =  1, .level = 1, .move_every = 4, .alive = 1 };
    g->animals[1] = (Animal){ .x = MAP_W - 6, .y = 15, .dir = -1, .level = 3, .move_every = 3, .alive = 1 };
    g->animals[2] = (Animal){ .x = 10,        .y = 6,  .dir =  1, .level = 1, .move_every = 6, .alive = 1 };
#endif
}

/* 1인/2인 모드 설정: game_init 다음에 호출
 * 2인이면 P1은 왼쪽에서 오른쪽을 보고, P2는 오른쪽에서 왼쪽을 보고 시작 */
void game_setup_players(Game *g, int n)
{
    g->players = (n == 2) ? 2 : 1;
    if (g->players == 1)
        return;                         /* 1인은 game_init 상태 그대로 */

    Player *p1 = &g->p[0];
    Player *p2 = &g->p[1];
    memset(p1, 0, sizeof(*p1));
    memset(p2, 0, sizeof(*p2));

    p1->x = 5;
    p1->y = MAP_H / 2;
    p1->face = 1;
    p1->level = 1;
    p1->energy = ENERGY_MAX;

    p2->x = MAP_W - 5 - fish_len(1);
    p2->y = MAP_H / 2;
    p2->face = -1;
    p2->level = 1;
    p2->energy = ENERGY_MAX;
}

static int hits_wall(const Game *g, int x, int y, int len);

/* 먹이를 벽이 없는 랜덤 위치에 놓음 */
static void place_food_free(Game *g, Food *f, char type)
{
    do {
        place_food(g, f, type);
    } while (hits_wall(g, f->x, f->y, 1));
}

/* 빈 먹이 칸에 새 먹이를 하나 추가 */
static void add_food(Game *g, char type)
{
    for (int i = 0; i < MAX_FOODS; i++) {
        if (!g->foods[i].alive) {
            place_food_free(g, &g->foods[i], type);
            return;
        }
    }
}

/* 맵 규칙 적용: game_setup_players 다음에 호출
 * feature 1 (오염된 바다): 독 먹이 x 2개, 쓰레기 벽 # 8개
 * feature 2 (얼음 바다): 얼음 아이템 F 1개 */
void game_apply_stage(Game *g, const Stage *s)
{
    g->stage = *s;

    if (s->feature == 1) {
        add_food(g, 'x');
        add_food(g, 'x');

        /* 벽은 플레이어가 시작하는 가운데 줄에는 놓지 않음 */
        g->n_walls = MAX_WALLS;
        for (int i = 0; i < g->n_walls; i++) {
            do {
                g->wall_x[i] = rand() % MAP_W;
                g->wall_y[i] = rand() % MAP_H;
            } while (g->wall_y[i] == MAP_H / 2);
        }
        /* 이미 놓인 먹이가 벽 위에 있으면 옮김 */
        for (int i = 0; i < MAX_FOODS; i++)
            if (g->foods[i].alive && hits_wall(g, g->foods[i].x, g->foods[i].y, 1))
                place_food_free(g, &g->foods[i], g->foods[i].type);
    } else if (s->feature == 2) {
        add_food(g, 'F');
    }
}

/* (x, y)에서 시작하는 길이 len의 물고기가 벽에 닿는지 */
static int hits_wall(const Game *g, int x, int y, int len)
{
    for (int i = 0; i < g->n_walls; i++)
        if (g->wall_y[i] == y && g->wall_x[i] >= x && g->wall_x[i] < x + len)
            return 1;
    return 0;
}

/* 방향을 정하고, 헤엄칠 칸 수를 다시 채움 */
static void swim(Player *p, int dx, int dy)
{
    p->dx = dx;
    p->dy = dy;
    if (dx != 0) {
        p->face = dx;                /* 좌우로 갈 때만 그림 방향이 바뀜 */
        p->swim_left = SWIM_CELLS_HOR;
    } else {
        p->swim_left = SWIM_CELLS_VER;
    }
}

/* 키 하나를 처리 */
void handle_key(Game *g, int key)
{
    Player *p1 = &g->p[0];
    /* 1인 모드에서는 방향키도 P1이 씀 */
    Player *p2 = (g->players == 2) ? &g->p[1] : &g->p[0];

    if (key == 'q' || key == 'Q') {
        g->running = 0;
        return;
    }
    if (g->game_over)               /* 게임 오버 뒤에는 q만 받음 */
        return;

    switch (key) {
    case 'w': case 'W': swim(p1,  0, -1); break;
    case 's': case 'S': swim(p1,  0,  1); break;
    case 'a': case 'A': swim(p1, -1,  0); break;
    case 'd': case 'D': swim(p1,  1,  0); break;

    case K_UP:    swim(p2,  0, -1); break;
    case K_DOWN:  swim(p2,  0,  1); break;
    case K_LEFT:  swim(p2, -1,  0); break;
    case K_RIGHT: swim(p2,  1,  0); break;
    }
}

/* 점수를 더하고, 기준 점수를 넘으면 레벨업 */
static void add_score(Player *p, int points)
{
    p->score += points;
    if (p->score < 0)
        p->score = 0;                   /* 독 먹이를 먹어도 0점 아래로는 안 내려감 */

    int new_level = 1;
    if (p->score >= 10) new_level = 2;
    if (p->score >= 25) new_level = 3;
    if (p->score >= 50) new_level = 4;

    if (new_level > p->level) {
        p->level = new_level;
        /* 몸이 길어져서 오른쪽 테두리 밖으로 나가면 안쪽으로 당김 */
        int max_x = MAP_W - fish_len(p->level);
        if (p->x > max_x)
            p->x = max_x;
    }
}

/* 플레이어 한 명을 한 칸 움직임 */
static void move_player(Game *g, Player *p)
{
    if (p->swim_left <= 0)
        return;

    int nx = p->x + p->dx;
    int ny = p->y + p->dy;

    /* 맵 밖으로 나가면 그 자리에서 멈춤 (몸 길이는 레벨마다 다름) */
    if (nx < 0 || nx > MAP_W - fish_len(p->level) || ny < 0 || ny > MAP_H - 1) {
        p->swim_left = 0;
        return;
    }
    /* 오염된 바다: 쓰레기 벽에 막히면 멈춤 */
    if (hits_wall(g, nx, ny, fish_len(p->level))) {
        p->swim_left = 0;
        return;
    }
    p->x = nx;
    p->y = ny;
    p->swim_left--;
}

/* 플레이어가 먹이 위에 있으면 먹기 */
static void eat_food(Game *g, Player *p)
{
    int len = fish_len(p->level);
    for (int i = 0; i < MAX_FOODS; i++) {
        Food *f = &g->foods[i];
        /* 같은 줄이고, 먹이가 물고기 몸통 범위 [x, x+len) 안에 있으면 */
        if (!f->alive || f->y != p->y || f->x < p->x || f->x >= p->x + len)
            continue;

        if (f->type == '@') {
            add_score(p, 3);
            energy_eat(p, 3);               /* 에너지 충전 (김건호 hunger.c) */
            p->boost_ticks = BOOST_TICKS;   /* 3초 동안 빨라짐 */
        } else if (f->type == 'x') {
            add_score(p, -2);               /* 오염된 바다: 독 먹이 */
        } else if (f->type == 'F') {
            g->frozen_ticks = FREEZE_TICKS; /* 얼음 바다: 2초 동안 적 정지 */
        } else {
            add_score(p, 1);
            energy_eat(p, 1);               /* 에너지 충전 (김건호 hunger.c) */
        }
        place_food_free(g, f, f->type);     /* 벽이 없는 다른 곳에 다시 생성 */
    }
}

/* 먹히지 않고 수명이 다 된 먹이를 다른 곳으로 옮김 (김건호) */
static void expire_foods(Game *g)
{
    for (int i = 0; i < MAX_FOODS; i++) {
        Food *f = &g->foods[i];
        if (f->alive && g->tick >= f->expires_tick)
            place_food_free(g, f, f->type);   /* 벽 위에는 놓지 않음 */
    }
}

/* 적 동물 한 마리를 움직이고, 화면 밖으로 완전히 나가면 없앰 */
static void move_animal(Game *g, Animal *a)
{
    if (a->slide_left > 0) {
        /* 얼음 바다: 미끄러지는 중이면 매 틱 한 칸씩 빠르게 */
        a->x += a->dir;
        a->slide_left--;
    } else if (a->move_every > 0 && g->tick % a->move_every == 0) {
        a->x += a->dir;
        /* 얼음 바다: 가끔 미끄러지기 시작 */
        if (g->stage.feature == 2 && rand() % 100 < SLIDE_CHANCE)
            a->slide_left = SLIDE_CELLS;
    } else {
        return;
    }

    if (a->x + fish_len(a->level) < 0 || a->x >= MAP_W) {
        a->alive = 0;
        a->slide_left = 0;              /* 칸을 다시 쓸 때를 대비해 초기화 */
    }
}

/* 플레이어와 동물이 부딪혔는지 확인하고 결과 처리 */
static void check_animals(Game *g, int idx)
{
    Player *p = &g->p[idx];
    int plen = fish_len(p->level);
    for (int i = 0; i < MAX_ANIMALS; i++) {
        Animal *a = &g->animals[i];
        if (!a->alive || a->y != p->y)
            continue;

        /* 두 가로 범위 [p.x, p.x+plen) 와 [a.x, a.x+alen) 가 겹치는지 */
        int alen = fish_len(a->level);
        if (p->x >= a->x + alen || a->x >= p->x + plen)
            continue;

        if (a->level < p->level) {
            add_score(p, a->level * 2);     /* 약한 동물: 먹고 레벨×2점 */
            energy_eat(p, a->level * 2);    /* 에너지 충전 (김건호 hunger.c) */
            a->alive = 0;
            a->slide_left = 0;
        } else {
            g->game_over = 1;               /* 같거나 강한 동물: 사망 */
            if (g->players == 2)
                g->winner = (idx == 0) ? 2 : 1;   /* 2인용: 죽은 사람의 상대가 승리 */
            return;
        }
    }
}

/* 2인용: 플레이어끼리 부딪혔는지 확인
 * 레벨이 높은 쪽이 승리, 레벨이 같으면 점수가 높은 쪽이 승리
 * 레벨과 점수가 모두 같으면 아무 일도 없이 지나감 */
static void check_players(Game *g)
{
    Player *a = &g->p[0];
    Player *b = &g->p[1];

    if (a->y != b->y)
        return;
    if (a->x >= b->x + fish_len(b->level) || b->x >= a->x + fish_len(a->level))
        return;                         /* 가로 범위가 안 겹침 */

    int win = 0;
    if (a->level != b->level)
        win = (a->level > b->level) ? 1 : 2;
    else if (a->score != b->score)
        win = (a->score > b->score) ? 1 : 2;

    if (win != 0) {
        g->winner = win;
        g->game_over = 1;
    }
}

/* 매 틱마다 호출됨 */
void game_update(Game *g)
{
    if (g->game_over)
        return;
    g->tick++;
    expire_foods(g);

    for (int i = 0; i < g->players; i++) {
        Player *p = &g->p[i];

        /* 세로로 헤엄치는 중이면 세로 간격, 아니면 가로 간격 */
        int every = (p->dy != 0) ? MOVE_EVERY_VER : MOVE_EVERY_HOR;

        /* 부스트 중이면 간격 절반 (최소 1틱) */
        if (p->boost_ticks > 0) {
            every /= 2;
            if (every < 1) every = 1;
            p->boost_ticks--;
        }

        if (g->tick % every == 0)
            move_player(g, p);

        eat_food(g, p);
    }

    /* 얼음 바다: F를 먹었으면 적이 잠깐 멈춤 */
    if (g->frozen_ticks > 0) {
        g->frozen_ticks--;
    } else {
        for (int i = 0; i < MAX_ANIMALS; i++)
            if (g->animals[i].alive)
                move_animal(g, &g->animals[i]);
    }

    /* 동물이 움직인 뒤에 충돌 확인 (플레이어가 가만히 있어도 부딪힐 수 있음) */
    for (int i = 0; i < g->players && !g->game_over; i++)
        check_animals(g, i);

    if (g->players == 2 && !g->game_over)
        check_players(g);

    /* 에너지 감소, 0이 되면 사망 (김건호 hunger.c) */
    if (!g->game_over)
        energy_update(g);
}