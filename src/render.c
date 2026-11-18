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
#define C_WARN    4         /* 복어 부풀기: 노랑 칸 */
#define C_DANGER  5         /* 복어 터지기 직전: 빨강 칸 */
#define C_SPIKE   6         /* 가시: 빨간 글자 */

static void color_code(char *buf, size_t n, int c, int bg)
{
    if (c == C_P1)
        snprintf(buf, n, "\033[0;1;97;48;5;25m");
    else if (c == C_P2)
        snprintf(buf, n, "\033[0;1;97;48;5;160m");
    else if (c == C_WARN)
        snprintf(buf, n, "\033[0;1;30;48;5;220m");
    else if (c == C_DANGER)
        snprintf(buf, n, "\033[0;1;97;48;5;196m");
    else if (c == C_SPIKE && bg > 0)
        snprintf(buf, n, "\033[0;1;31;48;5;%dm", bg);
    else if (c == C_SPIKE)
        snprintf(buf, n, "\033[0;1;31m");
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

/* 에너지 바: [########] 8칸, 에너지 비율만큼 # 로 채움 */
static void energy_bar(char *buf, int energy)
{
    int cells = 8;
    int filled = (energy * cells + ENERGY_MAX - 1) / ENERGY_MAX;   /* 조금이라도 있으면 1칸 */
    if (energy <= 0) filled = 0;
    if (filled > cells) filled = cells;

    buf[0] = '[';
    for (int i = 0; i < cells; i++)
        buf[1 + i] = (i < filled) ? '#' : ' ';
    buf[cells + 1] = ']';
    buf[cells + 2] = '\0';
}

static size_t append_spaces(char *out, size_t len, int count)
{
    while (count-- > 0)
        out[len++] = ' ';
    return len;
}

static size_t append_panel_row(char *out, size_t len, const char *text,
                               int selected, int title, int has_swatch, int bg)
{
    int text_width = (int)strlen(text);
    int prefix_width = selected ? 2 : 0;
    int swatch_width = has_swatch ? 3 : 0;
    int visible_width = text_width + prefix_width + swatch_width;

    if (visible_width > MAP_W) {
        text_width -= visible_width - MAP_W;
        if (text_width < 0)
            text_width = 0;
        visible_width = MAP_W;
    }

    int left = (MAP_W - visible_width) / 2;
    int right = MAP_W - visible_width - left;
    out[len++] = '|';
    len = append_spaces(out, len, left);

    if (title)
        len += (size_t)snprintf(out + len, 32, "\033[1;36m");
    else if (selected)
        len += (size_t)snprintf(out + len, 32, "\033[1;34m> ");

    memcpy(out + len, text, (size_t)text_width);
    len += (size_t)text_width;

    if (title || selected)
        len += (size_t)snprintf(out + len, 32, "\033[0m");

    if (has_swatch) {
        out[len++] = ' ';
        if (bg > 0)
            len += (size_t)snprintf(out + len, 32, "\033[48;5;%dm  \033[0m", bg);
        else {
            out[len++] = ' ';
            out[len++] = ' ';
        }
    }

    len = append_spaces(out, len, right);
    out[len++] = '|';
    out[len++] = '\r';
    out[len++] = '\n';
    return len;
}

static size_t append_panel_footer(char *out, size_t len, const char *text, int newline)
{
    int text_width = (int)strlen(text);
    int left = (SCR_W - text_width) / 2;
    len = append_spaces(out, len, left);
    memcpy(out + len, text, (size_t)text_width);
    len += (size_t)text_width;
    len += (size_t)snprintf(out + len, 16, "\033[K%s", newline ? "\r\n" : "");
    return len;
}

void render_panel(const char *title, const char *const *lines,
                  const int *swatches, int line_count, int selected,
                  const char *footer1, const char *footer2)
{
    char out[SCR_H * (SCR_W + 64) + 1024];
    size_t len = 0;
    int content_rows = line_count + 2;
    int first_row = (MAP_H - content_rows) / 2;

    len += (size_t)snprintf(out + len, sizeof(out) - len, "\033[H");
    out[len++] = '+';
    for (int x = 0; x < MAP_W; x++)
        out[len++] = '-';
    len += (size_t)snprintf(out + len, sizeof(out) - len, "+\r\n");

    for (int y = 0; y < MAP_H; y++) {
        int content_row = y - first_row;
        if (content_row == 0) {
            len = append_panel_row(out, len, title, 0, 1, 0, 0);
        } else if (content_row >= 2 && content_row < content_rows) {
            int i = content_row - 2;
            len = append_panel_row(out, len, lines[i], i == selected, 0,
                                   swatches != NULL, swatches ? swatches[i] : 0);
        } else {
            len = append_panel_row(out, len, "", 0, 0, 0, 0);
        }
    }

    out[len++] = '+';
    for (int x = 0; x < MAP_W; x++)
        out[len++] = '-';
    len += (size_t)snprintf(out + len, sizeof(out) - len, "+\r\n");

    len = append_panel_footer(out, len, footer1, 1);
    len = append_panel_footer(out, len, footer2, 0);
    write_all(out, len);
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

    /* 3-2. 복어: 시간에 따라 모양과 색이 바뀜 (game.c의 PUFFER_* 와 같은 시간) */
    for (int i = 0; i < MAX_PUFFERS; i++) {
        const Puffer *f = &g->puffers[i];
        if (!f->alive)
            continue;
        if (f->age < 60)
            put_text(grid, color, f->x, f->y, "(o)", C_MAP);
        else if (f->age < 100)
            put_text(grid, color, f->x, f->y, "(O)", C_WARN);
        else    /* 터지기 직전: 빨강과 노랑을 번갈아 보여서 깜빡임 */
            put_text(grid, color, f->x, f->y, "(@)", (f->age / 3) % 2 ? C_DANGER : C_WARN);
    }

    /* 3-3. 가시: 날아가는 방향에 맞는 모양 */
    for (int i = 0; i < MAX_SPIKES; i++) {
        const Spike *k = &g->spikes[i];
        if (!k->alive)
            continue;
        const char *ch = (k->dy == 0) ? "-" : (k->dx == 0) ? "|" : (k->dx == k->dy) ? "\\" : "/";
        put_text(grid, color, k->x, k->y, ch, C_SPIKE);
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

    /* 7. 점수판 두 줄
     *  첫 줄: 플레이어 정보 (레벨, 점수, 에너지 바, 부스트)
     *  둘째 줄: 맵 이름, 얼음 정지, 조작 안내 */
    for (int i = 0; i < g->players; i++) {
        const Player *p = &g->p[i];
        char bar[16];
        energy_bar(bar, p->energy);
        int low = p->energy * 4 < ENERGY_MAX;       /* 25% 미만이면 빨간 경고 */

        len += (size_t)snprintf(out + len, sizeof(out) - len,
                                "%s\033[1;97;48;5;%dm P%d \033[0m Lv%d %3dpt EN%s%s\033[0m %s",
                                i == 0 ? " " : " | ",
                                i == 0 ? 25 : 160, i + 1,
                                p->level, p->score,
                                low ? "\033[1;31m" : "", bar,
                                p->boost_ticks > 0 ? "BOOST" : "     ");
    }
    len += (size_t)snprintf(out + len, sizeof(out) - len, "\033[K\r\n");

    len += (size_t)snprintf(out + len, sizeof(out) - len,
                            " %s%s   %s[Q] menu\033[K",
                            g->stage.name,
                            g->frozen_ticks > 0 ? "  FREEZE!" : "",
                            g->players == 2 ? "P1 WASD  P2 Arrows  " : "[WASD] move  ");

    /* 8. 한 번에 출력 */
    write_all(out, len);
}

/* 게임 화면과 같은 프레임에 메인 메뉴를 중앙 배치 */
void render_menu(int sel)
{
    static const char *lines[] = {
        "><>  ><o>  ><))o>  ><((((o>",
        "1. Single Play",
        "2. 2P Battle",
        "3. Leaderboard",
        "4. Settings",
        "5. Quit"
    };
    render_panel("EAT OR BE EATEN", lines, NULL,
                 (int)(sizeof(lines) / sizeof(lines[0])), sel + 1,
                 "W/S or arrows: move | Enter: select | 1-5: shortcut", "Q: quit");
}

/* 게임 화면과 같은 프레임에 맵 목록을 중앙 배치 */
void render_stage_menu(const Stage *list, int n, int sel)
{
    char stage_lines[MAX_STAGES][48];
    const char *lines[MAX_STAGES];
    int swatches[MAX_STAGES];

    if (n > MAX_STAGES)
        n = MAX_STAGES;
    if (n == 0) {
        snprintf(stage_lines[0], sizeof(stage_lines[0]), "No stage files in stages/");
        lines[0] = stage_lines[0];
        swatches[0] = 0;
        n = 1;
        sel = -1;
    } else {
        for (int i = 0; i < n; i++) {
            snprintf(stage_lines[i], sizeof(stage_lines[i]), "%d. %s", i + 1, list[i].name);
            lines[i] = stage_lines[i];
            swatches[i] = list[i].bg;
        }
    }

    render_panel("SELECT STAGE", lines, swatches, n, sel,
                 "W/S or arrows: move | Enter or number: select", "Q: back to menu");
}