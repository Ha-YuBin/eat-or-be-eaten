#include <unistd.h>
#include "game.h"

int main(int argc, char *argv[])
{
    Game g;
    game_init(&g);

    /* 임시: 메뉴가 생기기 전까지 ./eat 2 로 실행하면 2인 모드 */
    if (argc > 1 && argv[1][0] == '2')
        game_setup_players(&g, 2);

    term_init();
    timer_start(TICK_MS);

    while (g.running) {
        pause();                        /* SIGALRM이 올 때까지 잠자기 */
        if (!tick_flag) continue;
        tick_flag = 0;

        int k;
        while ((k = read_key()) != -1)  /* 쌓인 키 전부 처리 */
            handle_key(&g, k);

        game_update(&g);
        render(&g);
    }
    term_restore();
    return 0;
}