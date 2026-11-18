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

/* 글자 색 번호: 0 기본, 1 P1(노랑), 2 P2(분홍) */
static const char *COLOR_CODE[] = { "\033[0m", "\033[1;33m", "\033[1;35m" };

/* 맵 안쪽 좌표(x, y)에 문자열을 놓음. 맵 밖으로 나간 글자는 안 그림
 * (동물이 화면 가장자리에서 반쯤 걸쳐 있을 때 필요)
 * color: 그 글자들의 색 번호 */
static void put_text(char grid[SCR_H][SCR_W], char color[SCR_H][SCR_W],
                     int x, int y, const char *s, int c)
{
    for (int i = 0; s[i] != '\0'; i++) {
        int gx = x + 1 + i;
        int gy = y + 1;
        if (gx >= 1 && gx <= MAP_W && gy >= 1 && gy <= MAP_H) {
            grid[gy][gx] = s[i];
            color[gy][gx] = (char)c;
        }
    }
}

void render(const Game *g)
{
    static int first = 1;
    char grid[SCR_H][SCR_W];
    char color[SCR_H][SCR_W];
    /* 색 코드가 들어가므로 넉넉하게 */
    static char out[SCR_H * (SCR_W * 8 + 16) + 512];
    size_t len = 0;

    /* 1. 바탕과 테두리 (색은 전부 기본으로 시작) */
    memset(color, 0, sizeof(color));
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
            put_text(grid, color, f->x, f->y, s, 0);
        }
    }

    /* 3. 적 동물 (움직이는 방향을 보고 그림) */
    for (int i = 0; i < MAX_ANIMALS; i++) {
        const Animal *a = &g->animals[i];
        if (a->alive)
            put_text(grid, color, a->x, a->y, fish_shape(a->level, a->dir), 0);
    }

    /* 4. 플레이어 (동물보다 나중에 그려서 위에 보이게)
     * 2인용일 때만 P1 노랑, P2 분홍으로 색 구분 */
    for (int i = 0; i < g->players; i++) {
        const Player *p = &g->p[i];
        int c = (g->players == 2) ? i + 1 : 0;
        put_text(grid, color, p->x, p->y, fish_shape(p->level, p->face), c);
    }

    /* 5. 게임 오버면 가운데에 안내 문구 (2인용은 승자 표시) */
    if (g->game_over) {
        char msg[64];
        if (g->players == 2)
            snprintf(msg, sizeof(msg), " P%d WIN!  [Q] quit ", g->winner);
        else
            snprintf(msg, sizeof(msg), " GAME OVER  Score %d  [Q] quit ", g->p[0].score);
        put_text(grid, color, (MAP_W - (int)strlen(msg)) / 2, MAP_H / 2, msg,
                 g->players == 2 ? g->winner : 0);
    }

    /* 6. 버퍼에 옮기기: 처음 한 번만 화면 전체 지우기, 매번 커서를 맨 위로 */
    if (first) {
        len += (size_t)snprintf(out + len, sizeof(out) - len, "\033[2J");
        first = 0;
    }
    len += (size_t)snprintf(out + len, sizeof(out) - len, "\033[H");

    /* 색이 바뀌는 곳에서만 색 코드를 넣음 (매 글자마다 넣으면 너무 길어짐) */
    for (int y = 0; y < SCR_H; y++) {
        int cur = 0;
        for (int x = 0; x < SCR_W; x++) {
            if (color[y][x] != cur) {
                cur = color[y][x];
                const char *code = COLOR_CODE[cur];
                size_t n = strlen(code);
                memcpy(out + len, code, n);
                len += n;
            }
            out[len++] = grid[y][x];
        }
        if (cur != 0) {                 /* 줄 끝에서 색 원래대로 */
            memcpy(out + len, COLOR_CODE[0], 4);
            len += 4;
        }
        out[len++] = '\r';          /* raw 모드에서도 줄 맨 앞으로 */
        out[len++] = '\n';
    }

    /* 7. 점수판 한 줄 (부스트 중이면 BOOST 표시, 끝의 \033[K = 줄 나머지 지우기) */
    const Player *p1 = &g->p[0];
    if (g->players == 2) {
        const Player *p2 = &g->p[1];
        len += (size_t)snprintf(out + len, sizeof(out) - len,
                                " \033[1;33mP1 Lv%d Score %d %s\033[0m  |  "
                                "\033[1;35mP2 Lv%d Score %d %s\033[0m   [Q] quit\033[K",
                                p1->level, p1->score, p1->boost_ticks > 0 ? "BOOST!" : "      ",
                                p2->level, p2->score, p2->boost_ticks > 0 ? "BOOST!" : "      ");
    } else {
        len += (size_t)snprintf(out + len, sizeof(out) - len,
                                " P1  Lv%d  Score %d  %s   [WASD] move  [Q] quit\033[K",
                                p1->level, p1->score, p1->boost_ticks > 0 ? "BOOST!" : "      ");
    }

    /* 8. 한 번에 출력 */
    write_all(out, len);
}

/* 메인 메뉴 그리기 (sel: 지금 선택된 항목 0~3)
 * 게임 화면과 똑같이 버퍼에 모아서 write() 한 번으로 출력 */
void render_menu(int sel)
{
    static const char *items[] = { "1. Single Play", "2. 2P Battle", "3. Leaderboard", "4. Quit" };
    char out[2048];
    size_t len = 0;

    len += (size_t)snprintf(out + len, sizeof(out) - len,
        "\033[H\033[K\r\n\033[K\r\n"
        "        +----------------------------------+\033[K\r\n"
        "        |                                  |\033[K\r\n"
        "        |         EAT  OR  BE  EATEN       |\033[K\r\n"
        "        |   ><>  ><o>  ><))o>  ><((((o>    |\033[K\r\n"
        "        |                                  |\033[K\r\n");

    for (int i = 0; i < 4; i++) {
        /* 선택된 항목은 파란색 + 화살표 */
        if (i == sel)
            len += (size_t)snprintf(out + len, sizeof(out) - len,
                "        |      \033[1;34m> %-18s\033[0m        |\033[K\r\n", items[i]);
        else
            len += (size_t)snprintf(out + len, sizeof(out) - len,
                "        |        %-18s        |\033[K\r\n", items[i]);
    }

    len += (size_t)snprintf(out + len, sizeof(out) - len,
        "        |                                  |\033[K\r\n"
        "        +----------------------------------+\033[K\r\n"
        "\033[K\r\n"
        "          W/S or Up/Down : move   Enter : select\033[K\r\n"
        "          (number keys 1~4 also work)\033[K");

    write_all(out, len);
}