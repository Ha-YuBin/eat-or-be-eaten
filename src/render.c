/* render.c - 화면 그리기 (담당: 하유빈)
 * ncurses 없이, 화면 한 장을 버퍼에 만든 뒤 write() 한 번으로 출력한다. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include "game.h"

#define SCR_W (MAP_W + 2)   /* 테두리 포함 가로 80 */
#define SCR_H (MAP_H + 2)   /* 테두리 포함 세로 22 */

/* 레벨별 물고기 모양. 길이는 game.c의 fish_len()과 반드시 같아야 함 */
static const char *FISH_RIGHT[] = { "><>", "><o>", "><))o>", "><((((o>" };
static const char *FISH_LEFT[]  = { "<><", "<o><", "<o))><", "<o))))><" };

static const char *fish_shape(int level, int face)
{
    if (level < 1) level = 1;
    if (level > 4) level = 4;
    return face > 0 ? FISH_RIGHT[level - 1] : FISH_LEFT[level - 1];
}

/* write()는 한 번에 다 못 쓸 수도 있고, 시그널(SIGALRM)에 끊길 수도 있어서
 * 다 쓸 때까지 반복한다. */
static void write_all(const char *s, size_t n)
{
    while (n > 0) {
        ssize_t w = write(STDOUT_FILENO, s, n);
        if (w < 0) {
            if (errno == EINTR)
                continue;           /* 시그널에 끊김 -> 다시 시도 */
            return;
        }
        s += w;
        n -= (size_t)w;
    }
}

/* 맵 안쪽 좌표(x, y)에 문자열을 놓음. 맵 밖으로 나간 글자는 안 그림
 * (동물이 화면 가장자리에서 반쯤 걸쳐 있을 때 필요) */
static void put_text(char grid[SCR_H][SCR_W], int x, int y, const char *s)
{
    for (int i = 0; s[i] != '\0'; i++) {
        int gx = x + 1 + i;
        int gy = y + 1;
        if (gx >= 1 && gx <= MAP_W && gy >= 1 && gy <= MAP_H)
            grid[gy][gx] = s[i];
    }
}

void render(const Game *g)
{
    static int first = 1;
    char grid[SCR_H][SCR_W];
    static char out[SCR_H * (SCR_W + 2) + 512];
    size_t len = 0;

    /* 1. 바탕과 테두리 */
    for (int y = 0; y < SCR_H; y++) {
        for (int x = 0; x < SCR_W; x++) {
            int top_bottom = (y == 0 || y == SCR_H - 1);
            int left_right = (x == 0 || x == SCR_W - 1);
            if (top_bottom && left_right) grid[y][x] = '+';
            else if (top_bottom)          grid[y][x] = '-';
            else if (left_right)          grid[y][x] = '|';
            else                          grid[y][x] = ' ';
        }
    }

    /* 2. 먹이 */
    for (int i = 0; i < MAX_FOODS; i++) {
        const Food *f = &g->foods[i];
        if (f->alive) {
            char s[2] = { f->type, '\0' };
            put_text(grid, f->x, f->y, s);
        }
    }

    /* 3. 적 동물 (움직이는 방향을 보고 그림) */
    for (int i = 0; i < MAX_ANIMALS; i++) {
        const Animal *a = &g->animals[i];
        if (a->alive)
            put_text(grid, a->x, a->y, fish_shape(a->level, a->dir));
    }

    /* 4. 플레이어 (동물보다 나중에 그려서 위에 보이게) */
    for (int i = 0; i < g->players; i++) {
        const Player *p = &g->p[i];
        put_text(grid, p->x, p->y, fish_shape(p->level, p->face));
    }

    /* 5. 게임 오버면 가운데에 안내 문구 */
    if (g->game_over) {
        char msg[64];
        snprintf(msg, sizeof(msg), " GAME OVER  Score %d  [Q] quit ", g->p[0].score);
        put_text(grid, (MAP_W - (int)strlen(msg)) / 2, MAP_H / 2, msg);
    }

    /* 6. 버퍼에 옮기기: 처음 한 번만 화면 전체 지우기, 매번 커서를 맨 위로 */
    if (first) {
        len += (size_t)snprintf(out + len, sizeof(out) - len, "\033[2J");
        first = 0;
    }
    len += (size_t)snprintf(out + len, sizeof(out) - len, "\033[H");

    for (int y = 0; y < SCR_H; y++) {
        memcpy(out + len, grid[y], SCR_W);
        len += SCR_W;
        out[len++] = '\r';          /* raw 모드에서도 줄 맨 앞으로 */
        out[len++] = '\n';
    }

    /* 7. 점수판 한 줄 (부스트 중이면 BOOST 표시, 끝의 \033[K = 줄 나머지 지우기) */
    const Player *p1 = &g->p[0];
    len += (size_t)snprintf(out + len, sizeof(out) - len,
                            " P1  Lv%d  Score %d  %s   [WASD] move  [Q] quit\033[K",
                            p1->level, p1->score, p1->boost_ticks > 0 ? "BOOST!" : "      ");

    /* 8. 한 번에 출력 */
    write_all(out, len);
}