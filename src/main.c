/* main.c - 메인 메뉴와 게임 흐름 */
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <signal.h>
#include <pthread.h>
#include "game.h"

/* SIGALRM 막기/풀기: 스레드를 만들기 전에 막아두면
 * 새 스레드는 막힌 상태를 물려받아 SIGALRM을 받지 않음
 * -> 타이머 시그널은 항상 메인 스레드의 pause()를 깨움 */
static void block_alarm(int block)
{
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGALRM);
    pthread_sigmask(block ? SIG_BLOCK : SIG_UNBLOCK, &set, NULL);
}

/* 다음 틱(0.05초)까지 잠자기: SIGALRM이 오면 pause()에서 깨어남 */
static void wait_tick(void)
{
    while (!tick_flag)
        pause();
    tick_flag = 0;
}

/* 화면 전체 지우고 커서를 맨 위로 */
static void clear_screen(void)
{
    write(STDOUT_FILENO, "\033[2J\033[H", 7);
}

#define MENU_COUNT 5                    /* 1 싱글, 2 2인, 3 리더보드, 4 설정, 5 종료 */
#define MENU_QUIT  4

/* 지금 닉네임 (settings.txt에서 읽어옴) */
static char nickname[NAME_MAX_LEN + 1];

/* 메인 메뉴: 고른 항목 번호(0~4)를 돌려줌 */
static int run_menu(void)
{
    int sel = 0;
    clear_screen();

    for (;;) {
        render_menu(sel);
        wait_tick();

        int k;
        while ((k = input_get()) != -1) {
            if (k == 'w' || k == 'W' || k == K_UP)
                sel = (sel + MENU_COUNT - 1) % MENU_COUNT;  /* 위로 (맨 위에서 누르면 맨 아래로) */
            else if (k == 's' || k == 'S' || k == K_DOWN)
                sel = (sel + 1) % MENU_COUNT;               /* 아래로 */
            else if (k == '\n' || k == '\r' || k == ' ')
                return sel;                     /* Enter 또는 스페이스로 선택 */
            else if (k >= '1' && k < '1' + MENU_COUNT)
                return k - '1';                 /* 숫자 키로 바로 선택 */
            else if (k == 'q' || k == 'Q')
                return MENU_QUIT;               /* q: 바로 종료 */
        }
    }
}

/* 닉네임 입력 화면: 영문, 숫자, _ 만 최대 NAME_MAX_LEN 글자
 * Enter = 저장, Backspace = 한 글자 지우기, 아무것도 안 쓰고 Enter = 취소 */
static void edit_nickname(void)
{
    char buf[NAME_MAX_LEN + 1] = "";
    int len = 0;
    clear_screen();

    for (;;) {
        char line[NAME_MAX_LEN + 8];
        snprintf(line, sizeof(line), "> %s_", buf);   /* _ 는 입력 위치 표시 */
        const char *lines[] = { line, "", "letters, numbers, _ (max 10)" };
        render_panel("ENTER NICKNAME", lines, NULL, 3, -1,
                     "Enter: save | Backspace: delete", "Enter with empty name: cancel");
        wait_tick();

        int k;
        while ((k = input_get()) != -1) {
            if (k == '\n' || k == '\r') {
                if (len > 0) {
                    strcpy(nickname, buf);
                    settings_save(nickname);    /* 파일에 저장 -> 다음 실행에도 유지 */
                }
                return;
            } else if ((k == 127 || k == 8) && len > 0) {
                buf[--len] = '\0';              /* Backspace (터미널마다 127 또는 8) */
            } else if (len < NAME_MAX_LEN && k < 128 &&
                       (isalnum(k) || k == '_')) {
                buf[len++] = (char)k;
                buf[len] = '\0';
            }
        }
    }
}

/* 설정 화면: 닉네임 바꾸기, 돌아가기 */
static void run_settings(void)
{
    int sel = 0;
    clear_screen();

    for (;;) {
        char name_line[40];
        snprintf(name_line, sizeof(name_line), "1. Nickname : %s", nickname);
        const char *lines[] = { name_line, "2. Back" };
        render_panel("SETTINGS", lines, NULL, 2, sel,
                     "W/S or arrows: move | Enter: select", "Q: back to menu");
        wait_tick();

        int k;
        while ((k = input_get()) != -1) {
            if (k == 'q' || k == 'Q')
                return;
            if (k == 'w' || k == 'W' || k == K_UP || k == 's' || k == 'S' || k == K_DOWN)
                sel = 1 - sel;                  /* 항목이 2개라 위/아래 모두 바꾸기 */
            else if (k == '2' || ((k == '\n' || k == '\r' || k == ' ') && sel == 1))
                return;
            else if (k == '1' || k == '\n' || k == '\r' || k == ' ') {
                edit_nickname();
                clear_screen();
            }
        }
    }
}

/* 맵 선택 화면: 고른 번호를 돌려주고, q를 누르면 -1 (메뉴로 돌아감) */
static int run_stage_menu(const Stage *list, int n)
{
    int sel = 0;
    clear_screen();

    for (;;) {
        render_stage_menu(list, n, sel);
        wait_tick();

        int k;
        while ((k = input_get()) != -1) {
            if (k == 'q' || k == 'Q')
                return -1;
            if (n == 0)
                continue;
            if (k == 'w' || k == 'W' || k == K_UP)
                sel = (sel + n - 1) % n;
            else if (k == 's' || k == 'S' || k == K_DOWN)
                sel = (sel + 1) % n;
            else if (k == '\n' || k == '\r' || k == ' ')
                return sel;
            else if (k >= '1' && k < '1' + n)
                return k - '1';
        }
    }
}

/* 게임 한 판: players = 1 또는 2, stage = 고른 맵 */
static void play_game(int players, const Stage *stage)
{
    Game g;
    game_init(&g);                      /* 구조체 전체를 0으로 초기화하므로 */
    game_setup_players(&g, players);
    game_apply_stage(&g, stage);        /* 맵 규칙(벽, 독 먹이, 얼음 아이템) 적용 */
    pthread_mutex_init(&g.lock, NULL);  /* mutex 초기화는 반드시 game_init 다음 */

    clear_screen();
    block_alarm(1);
    spawner_start(&g);                  /* 동물 생성 스레드 시작 */
    block_alarm(0);

    while (g.running) {                 /* q를 누르면 running = 0 -> 메뉴로 */
        wait_tick();

        /* spawner 스레드와 같은 데이터(g.animals)를 쓰므로 잠금 */
        pthread_mutex_lock(&g.lock);

        int k;
        while ((k = input_get()) != -1)  /* 쌓인 키 전부 처리 */
            handle_key(&g, k);

        game_update(&g);
        render(&g);

        pthread_mutex_unlock(&g.lock);
    }

    /* 스레드가 g를 아직 쓰고 있을 수 있으므로,
     * 스레드가 끝날 때까지 기다린 뒤에 mutex를 없애야 함 */
    spawner_stop();
    pthread_mutex_destroy(&g.lock);

    if (players == 1)                   /* 1인용 점수만 리더보드에 기록 */
        leaderboard_add(nickname, g.p[0].score);   /* 설정한 닉네임으로 기록 */
}

/* 리더보드 화면: 아무 키나 누르면 메뉴로 */
static void show_leaderboard(void)
{
    clear_screen();
    leaderboard_show();

    for (;;) {
        wait_tick();
        if (input_get() != -1)
            break;
    }
}

int main(void)
{
    /* stages 폴더에서 맵 목록 읽기 (opendir/readdir)
     * 폴더가 없으면 기본 맵 하나로 시작 */
    Stage stages[MAX_STAGES];
    int n_stages = stage_load_all(stages, MAX_STAGES);
    if (n_stages == 0) {
        stages[0] = (Stage){ .name = "Shallow Sea", .bg = 159, .feature = 0 };
        n_stages = 1;
    }

    settings_load(nickname, sizeof(nickname));   /* 저장된 닉네임 불러오기 */

    term_init();

    block_alarm(1);
    input_start();                      /* 입력 스레드 시작 (끝날 때까지 계속 돎) */
    block_alarm(0);

    timer_start(TICK_MS);

    for (;;) {
        int choice = run_menu();
        if (choice == 0 || choice == 1) {
            int s = run_stage_menu(stages, n_stages);
            if (s >= 0)
                play_game(choice == 0 ? 1 : 2, &stages[s]);
        } else if (choice == 2)
            show_leaderboard();
        else if (choice == 3)
            run_settings();
        else
            break;                      /* 5. Quit */
    }

    clear_screen();
    term_restore();
    return 0;
}