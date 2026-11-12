#include <unistd.h>
#include "game.h"

int main(void)
{
    Game g;
    game_init(&g);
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