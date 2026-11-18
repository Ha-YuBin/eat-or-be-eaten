/* hunger.c - 에너지 (담당: 김건호)
 * 시간이 지나면 에너지가 줄고, 먹으면 다시 찬다. 0이 되면 사망.
 * game.c가 아래 두 함수를 호출하므로 함수 이름과 모양은 바꾸지 말 것. */
#include "game.h"

/* 매 틱(0.05초)마다 game.c의 game_update에서 호출됨
 * TODO(김건호)
 *  - 플레이어마다 energy 감소 (얼마나 자주, 얼마나 줄지)
 *  - energy가 0 이하가 되면 g->game_over = 1
 *  - 2인용이면 g->winner = 상대 번호 (P1이 죽으면 2, P2가 죽으면 1) */
void energy_update(Game *g)
{
    (void)g;
}

/* 먹이나 동물을 먹었을 때 game.c에서 호출됨
 * amount = 먹은 것의 점수 (* 는 1, @ 는 3, 동물은 레벨×2)
 * TODO(김건호)
 *  - amount를 에너지로 바꿔서 더하기 (비율은 자유)
 *  - ENERGY_MAX를 넘지 않게 */
void energy_eat(Player *p, int amount)
{
    (void)p;
    (void)amount;
}