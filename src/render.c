/* render.c - 화면 그리기 (담당: 하유빈)
 * ncurses 없이, 화면 한 장을 버퍼에 만든 뒤 write() 한 번으로 출력한다. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include "game.h"

#define SCR_W (MAP_W + 2)   /* 테두리 포함 가로 80 */
#define SCR_H (MAP_H + 2)   /* 테두리 포함 세로 22 */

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

/* 맵 안쪽 좌표(x, y)에 문자열을 놓음 (테두리 한 칸 안쪽부터) */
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
    static char out[SCR_H * (SCR_W + 2) + 256];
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

    /* 2. 물고기 */
    for (int i = 0; i < g->players; i++) {
        const Player *p = &g->p[i];
        put_text(grid, p->x, p->y, p->face > 0 ? "><>" : "<><");
    }

    /* 3. 버퍼에 옮기기: 처음 한 번만 화면 전체 지우기, 매번 커서를 맨 위로 */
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

    /* 4. 점수판 한 줄 (끝의 \033[K = 줄 나머지 지우기) */
    len += (size_t)snprintf(out + len, sizeof(out) - len,
                            " P1  Lv%d  Score %d    [WASD] move  [Q] quit\033[K",
                            g->p[0].level, g->p[0].score);

    /* 5. 한 번에 출력 */
    write_all(out, len);
}