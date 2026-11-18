#include <stdio.h>
#include <unistd.h>
#include <pthread.h>
#include "game.h"

int main(int argc, char *argv[])
{
    Game g;
    game_init(&g);

    /* 임시: 메뉴가 생기기 전까지 ./eat 2 로 실행하면 2인 모드 */
    if (argc > 1 && argv[1][0] == '2')
        game_setup_players(&g, 2);
    pthread_mutex_init(&g.lock, NULL); // Mutex 초기화


    term_init();
    timer_start(TICK_MS);

    /* 동물 생성 스레드 시작 (스레드 가산점 & 핵심 기능) */
    spawner_start(&g);

    while (g.running && !g.game_over) {
        pause();                        /* SIGALRM이 올 때까지 잠자기 */
        if (!tick_flag) continue;
        tick_flag = 0;

        /* spawner 스레드와의 데이터 충돌 방지 */
        pthread_mutex_lock(&g.lock);

        int k;
        while ((k = read_key()) != -1)  /* 쌓인 키 전부 처리 */
            handle_key(&g, k);

        game_update(&g);
        render(&g);

        pthread_mutex_unlock(&g.lock);
    }

    term_restore();
    pthread_mutex_destroy(&g.lock);

    /* 게임 종료 후 점수 저장 및 리더보드 출력 */
    leaderboard_add("PLAYER1", g.p[0].score);
    leaderboard_show();

    return 0;
}
