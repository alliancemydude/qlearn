#include <stdlib.h>
#include "movement.h"
#include "util.h"
#include "types.h"
#include "qlearn.h"
#include "combat.h"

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
    int smallest_distance_between = get_distance(attacker, defender);
    bool within_five_feet = false;
    if (smallest_distance_between <= 5) {
        within_five_feet = true;
    }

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

        // if we can't move, stop trying
        if (attacker->x == old_x && attacker->y == old_y) {
            break;
        }

        remaining--;

        // update the closest range if reached
        int current_distance_between = get_distance(attacker, defender);
        if (current_distance_between <= 5) {
            // mark if within 5 feet
            smallest_distance_between = current_distance_between;
            within_five_feet = true;
        } else if (current_distance_between > 5 && within_five_feet && !attacker->disengaging) {
            // if this creature leaves melee range, they can be hit with an opportunity attack
            defender->attack_of_opportunity = true;
        }
    }
}

void move(struct CharacterSheet *attacker, struct CharacterSheet *defender, struct QLearner *learner) {
    if (learner != NULL) {
        int move_state = encode_move_state(attacker, defender);
        int move_action = pick_move_action(learner, move_state);
        int hp_me_before = attacker->hp;
        int hp_them_before = defender->hp;
        
        // pick move toward or away
        if (move_action == 0) {
            move_toward(attacker, defender);
        } else {
            move_away(attacker, defender);
        }
        
        // opportunity attack check
        if (defender->attack_of_opportunity && defender->has_reaction) {
            attack(defender, attacker);
            defender->has_reaction = false;
        }
        defender->attack_of_opportunity = false;

        // check overlaps
        if (in_hitbox(attacker, defender)) {
            resolve_overlaps(attacker, defender);
            clamp_position(attacker);
        }
        
        double move_reward = (double)(hp_them_before - defender->hp) - (double)(hp_me_before - attacker->hp);
        int next_move_state = encode_move_state(attacker, defender);
        update_move_q(learner, move_state, move_action, next_move_state, move_reward);
    } else {
        // pick move toward or away
        int actionorder = roll(2);
        if (actionorder == 1) {
            move_toward(attacker, defender);
        } else {
            move_away(attacker, defender);
        }

        // opportunity attack check 
        if (defender->attack_of_opportunity && defender->has_reaction) {
            attack(defender, attacker);
            defender->has_reaction = false;
        }
        defender->attack_of_opportunity = false;

        // check overlaps
        if (in_hitbox(attacker, defender)) {
            resolve_overlaps(attacker, defender);
            clamp_position(attacker);
        }
    }
}

bool in_hitbox(struct CharacterSheet *mover, struct CharacterSheet *stationary) {
    // check if within the same space (for now all creatures are 5x5)
    if (get_distance(mover, stationary) < 5) {
        return true;
    }
    return false;
}

void resolve_overlaps(struct CharacterSheet *mover, struct CharacterSheet *stationary) {
    // move left or right first
    int diff_x = stationary->x - mover->x;
    if (diff_x > 0) {
        // to the left of stationary, move to be 5 feet left
        mover->x = stationary->x - 5;
    } else if (diff_x < 0) {
        // to the right of stationary, move to be 5 feet right
        mover->x = stationary->x + 5;
    } else {
        // equal, check up and down
        int diff_y = stationary->y - mover->y;

        if (diff_y > 0) {
            // below stationary, move 5 feet below
            mover->y = stationary->y - 5;
        } else if (diff_y < 0) {
            // above stationary, move 5 feet above
            mover->y = stationary->y + 5;
        } else {
            // equal, on the same tile. move to be 5 feet left and below
            mover->x = stationary->x - 5;
            mover->y = stationary->y - 5;
        }
    }
}