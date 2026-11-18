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

/* 색 번호: 0 기본(테두리), 1 P1, 2 P2, 3 맵 바탕(검은 글자)
 * 플레이어는 글자색이 아니라 "칸"을 칠해서 어떤 맵에서도 잘 보이게 함
 *   P1: 진한 파랑 바탕(25) + 흰 글자,  P2: 진한 빨강 바탕(160) + 흰 글자 */
#define C_DEFAULT 0
#define C_P1      1
#define C_P2      2
#define C_MAP     3
#define ENERGY_BAR_WIDTH 10

static void make_energy_bar(int energy, char bar[ENERGY_BAR_WIDTH + 1])
{
    int filled = energy * ENERGY_BAR_WIDTH / MAX_ENERGY;
    for (int i = 0; i < ENERGY_BAR_WIDTH; i++)
        bar[i] = i < filled ? '#' : '-';
    bar[ENERGY_BAR_WIDTH] = '\0';
}

static void color_code(char *buf, size_t n, int c, int bg)
{
    if (c == C_P1)
        snprintf(buf, n, "\033[0;1;97;48;5;25m");
    else if (c == C_P2)
        snprintf(buf, n, "\033[0;1;97;48;5;160m");
    else if (c == C_MAP && bg > 0)
        snprintf(buf, n, "\033[0;30;48;5;%dm", bg);   /* 맵 배경색 + 검은 글자 */
    else
        snprintf(buf, n, "\033[0m");                  /* 테두리, 배경색 없는 맵 */
}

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
    static char out[SCR_H * (SCR_W * 24 + 32) + 1024];
    int bg = g->stage.bg;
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
            /* 테두리는 기본색, 안쪽은 맵 배경색 */
            color[y][x] = (top_bottom || left_right) ? C_DEFAULT : C_MAP;
        }
    }

    /* 1-2. 오염된 바다: 쓰레기 벽 */
    for (int i = 0; i < g->n_walls; i++)
        put_text(grid, color, g->wall_x[i], g->wall_y[i], "#", C_MAP);

    /* 2. 먹이 */
    for (int i = 0; i < MAX_FOODS; i++) {
        const Food *f = &g->foods[i];
        if (f->alive) {
            char s[2] = { f->type, '\0' };
            put_text(grid, color, f->x, f->y, s, C_MAP);
        }
    }

    /* 3. 적 동물 (움직이는 방향을 보고 그림) */
    for (int i = 0; i < MAX_ANIMALS; i++) {
        const Animal *a = &g->animals[i];
        if (a->alive)
            put_text(grid, color, a->x, a->y, fish_shape(a->level, a->dir), C_MAP);
    }

    /* 4. 플레이어 (동물보다 나중에 그려서 위에 보이게)
     * 1인용도 P1 색으로 칠해서 적 물고기와 구분 */
    for (int i = 0; i < g->players; i++) {
        const Player *p = &g->p[i];
        int c = i + 1;                  /* P1 = 1, P2 = 2 */
        put_text(grid, color, p->x, p->y, fish_shape(p->level, p->face), c);
    }

    /* 5. 게임 오버면 가운데에 안내 문구 (2인용은 승자 표시) */
    if (g->game_over) {
        char msg[64];
        if (g->players == 2 && g->winner == 0)
            snprintf(msg, sizeof(msg), " DRAW!  [Q] menu ");
        else if (g->players == 2)
            snprintf(msg, sizeof(msg), " P%d WIN!  [Q] menu ", g->winner);
        else
            snprintf(msg, sizeof(msg), " GAME OVER  Score %d  [Q] menu ", g->p[0].score);
        put_text(grid, color, (MAP_W - (int)strlen(msg)) / 2, MAP_H / 2, msg,
                 g->players == 2 ? g->winner : C_MAP);
    }

    /* 6. 버퍼에 옮기기: 처음 한 번만 화면 전체 지우기, 매번 커서를 맨 위로 */
    if (first) {
        len += (size_t)snprintf(out + len, sizeof(out) - len, "\033[2J");
        first = 0;
    }
    len += (size_t)snprintf(out + len, sizeof(out) - len, "\033[H");

    /* 색이 바뀌는 곳에서만 색 코드를 넣음 (매 글자마다 넣으면 너무 길어짐) */
    for (int y = 0; y < SCR_H; y++) {
        int cur = C_DEFAULT;
        for (int x = 0; x < SCR_W; x++) {
            if (color[y][x] != cur) {
                char code[32];
                cur = color[y][x];
                color_code(code, sizeof(code), cur, bg);
                size_t n = strlen(code);
                memcpy(out + len, code, n);
                len += n;
            }
            out[len++] = grid[y][x];
        }
        if (cur != C_DEFAULT) {         /* 줄 끝에서 색 원래대로 */
            memcpy(out + len, "\033[0m", 4);
            len += 4;
        }
        out[len++] = '\r';          /* raw 모드에서도 줄 맨 앞으로 */
        out[len++] = '\n';
    }

    /* 7. 점수판 한 줄 (부스트 중이면 BOOST 표시, 끝의 \033[K = 줄 나머지 지우기) */
    const Player *p1 = &g->p[0];
    char p1_energy_bar[ENERGY_BAR_WIDTH + 1];
    make_energy_bar(p1->energy, p1_energy_bar);
    const char *freeze = g->frozen_ticks > 0 ? " FREEZE!" : "";
    if (g->players == 2) {
        const Player *p2 = &g->p[1];
        char p2_energy_bar[ENERGY_BAR_WIDTH + 1];
        make_energy_bar(p2->energy, p2_energy_bar);
        len += (size_t)snprintf(out + len, sizeof(out) - len,
                                " \033[1;97;48;5;25m P1 \033[0m Lv%d Score %d %s | "
                                "\033[1;97;48;5;160m P2 \033[0m Lv%d Score %d %s | %s%s  [Q] menu\033[K",
                                p1->level, p1->score, p1->boost_ticks > 0 ? "BOOST!" : "      ",
                                p2->level, p2->score, p2->boost_ticks > 0 ? "BOOST!" : "      ",
                                g->stage.name, freeze);
        len += (size_t)snprintf(out + len, sizeof(out) - len,
                                "\r\n Energy P1 [%s] %3d/%d | P2 [%s] %3d/%d\033[K",
                                p1_energy_bar, p1->energy, MAX_ENERGY,
                                p2_energy_bar, p2->energy, MAX_ENERGY);
    } else {
        len += (size_t)snprintf(out + len, sizeof(out) - len,
                                " \033[1;97;48;5;25m P1 \033[0m Lv%d  Score %d  %s  | %s%s   [WASD] move  [Q] menu\033[K",
                                p1->level, p1->score, p1->boost_ticks > 0 ? "BOOST!" : "      ",
                                g->stage.name, freeze);
        len += (size_t)snprintf(out + len, sizeof(out) - len,
                                "\r\n Energy P1 [%s] %3d/%d\033[K",
                                p1_energy_bar, p1->energy, MAX_ENERGY);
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

/* 맵 선택 화면 (list: 읽어온 맵들, n: 개수, sel: 선택된 번호) */
void render_stage_menu(const Stage *list, int n, int sel)
{
    char out[4096];
    size_t len = 0;

    len += (size_t)snprintf(out + len, sizeof(out) - len,
        "\033[H\033[K\r\n\033[K\r\n"
        "        +----------------------------------+\033[K\r\n"
        "        |                                  |\033[K\r\n"
        "        |           SELECT  STAGE          |\033[K\r\n"
        "        |                                  |\033[K\r\n");

    for (int i = 0; i < n; i++) {
        /* 맵 이름 앞에 그 맵의 배경색을 작은 칸으로 보여줌 */
        char swatch[48];
        if (list[i].bg > 0)
            snprintf(swatch, sizeof(swatch), "\033[48;5;%dm  \033[0m", list[i].bg);
        else
            snprintf(swatch, sizeof(swatch), "  ");

        if (i == sel)
            len += (size_t)snprintf(out + len, sizeof(out) - len,
                "        |   \033[1;34m> %d. %-20.20s\033[0m %s   |\033[K\r\n",
                i + 1, list[i].name, swatch);
        else
            len += (size_t)snprintf(out + len, sizeof(out) - len,
                "        |     %d. %-20.20s %s   |\033[K\r\n",
                i + 1, list[i].name, swatch);
    }
    if (n == 0)
        len += (size_t)snprintf(out + len, sizeof(out) - len,
            "        |   No stage files in stages/      |\033[K\r\n");

    len += (size_t)snprintf(out + len, sizeof(out) - len,
        "        |                                  |\033[K\r\n"
        "        +----------------------------------+\033[K\r\n"
        "\033[K\r\n"
        "          W/S or Up/Down : move   Enter : select\033[K\r\n"
        "          Q : back to menu\033[K\r\n\033[K\r\n\033[K\r\n\033[K");

    write_all(out, len);
}