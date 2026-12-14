#include "movement.h"
#include "util.h"
#include <stdlib.h>

void clamp_position(struct CharacterSheet *attacker) {
    if (attacker->x > DEFAULT_MAP_SIZE) {
        attacker->x = DEFAULT_MAP_SIZE;
    }
    if (attacker->x < 0) {
        attacker->x = 0;
    }
    if (attacker->y > DEFAULT_MAP_SIZE) {
        attacker->y = DEFAULT_MAP_SIZE;
    }
    if (attacker->y < 0) {
        attacker->y = 0;
    }
}

void move_toward(struct CharacterSheet *attacker, struct CharacterSheet *defender) {
    int remaining = attacker->movement_speed;

    while (remaining > 0) {
        int dist = get_distance(attacker, defender);
        if (dist <= DEFAULT_MELEE_RANGE) {
            break;
        }

        int dx = defender->x - attacker->x;
        int dy = defender->y - attacker->y;
        int abs_dx = abs(dx);
        int abs_dy = abs(dy);

        // always take the largest gap
        if (abs_dx >= abs_dy && dx != 0) {
            attacker->x = attacker->x + sign(dx);
        } else if (dy != 0) {
            attacker->y = attacker->y + sign(dy);
        } else if (dx != 0) {
            attacker->x = attacker->x + sign(dx);
        } else {
            break;
        }

        remaining--;
    }

    clamp_position(attacker);
}

void move_away(struct CharacterSheet *attacker, struct CharacterSheet *defender) {
    int remaining = attacker->movement_speed;

    // loop for doing each step one by one
    while (remaining > 0) {
        int dx = attacker->x - defender->x;
        int dy = attacker->y - defender->y;

        int old_x = attacker->x;
        int old_y = attacker->y;

        if (dx == 0 && dy == 0) {
            // on the same square as the enemy, randomly pick a direction
            int dir = roll(4);
            if (dir == 1) {
                attacker->x = attacker->x + 1;
            } else if (dir == 2) {
                attacker->x = attacker->x - 1;
            } else if (dir == 3) {
                attacker->y = attacker->y + 1;
            } else {
                attacker->y = attacker->y - 1;
            }
        } else {
            // otherwise, move opposite the enemy
            int abs_dx = abs(dx);
            int abs_dy = abs(dy);
            if (abs_dx >= abs_dy && dx != 0) {
                attacker->x = attacker->x + sign(dx);
            } else if (dy != 0) {
                attacker->y = attacker->y + sign(dy);
            } else if (dx != 0) {
                attacker->x = attacker->x + sign(dx);
            }
        }

        clamp_position(attacker);

        // If we couldn't move, stop trying
        if (attacker->x == old_x && attacker->y == old_y) {
            break;
        }

        remaining--;
    }
}

void move(struct CharacterSheet *attacker, struct CharacterSheet *defender) {
    // randomly decide if the character is moving toward or away from the target
    int choice = roll(2);

    if (choice == 1) {
        move_toward(attacker, defender);
    } else {
        move_away(attacker, defender);
    }

    if (verbose_mode) {
        printf("%s moved to (%d, %d)  [defender at (%d, %d)]\n", attacker->name, attacker->x, attacker->y, defender->x, defender->y);
    }
}