#include "game.h"

void energy_update(Game *g)
{
    if (g->tick % ENERGY_DRAIN_INTERVAL_TICKS != 0)
        return;

    int exhausted_player = -1;
    int multiple_exhausted = 0;

    for (int i = 0; i < g->players; i++) {
        Player *p = &g->p[i];
        int drain = p->level * ENERGY_DRAIN_PER_LEVEL;

        p->energy -= drain;
        if (p->energy <= 0) {
            p->energy = 0;
            if (exhausted_player == -1)
                exhausted_player = i;
            else
                multiple_exhausted = 1;
        }
    }

    if (exhausted_player == -1)
        return;

    g->game_over = 1;
    if (g->players == 2 && !multiple_exhausted)
        g->winner = exhausted_player == 0 ? 2 : 1;
}

void energy_eat(Player *p, int amount)
{
    if (amount <= 0)
        return;

    p->energy += amount;
    if (p->energy > MAX_ENERGY)
        p->energy = MAX_ENERGY;
}
