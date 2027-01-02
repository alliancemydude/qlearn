#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "movement.h"
#include "util.h"
#include "types.h"
#include "qlearn.h"
#include "combat.h"

void clamp_position(struct CharacterSheet *actor) {
    if (actor->x > DEFAULT_MAP_SIZE) {
        actor->x = DEFAULT_MAP_SIZE;
    }
    if (actor->x < 0) {
        actor->x = 0;
    }
    if (actor->y > DEFAULT_MAP_SIZE) {
        actor->y = DEFAULT_MAP_SIZE;
    }
    if (actor->y < 0) {
        actor->y = 0;
    }
}

void move_toward(struct CharacterSheet *actor, struct CharacterSheet *defender, struct CharacterSheet **combatants, int count) {
    int starting_x = actor->x;
    int starting_y = actor->y;

    // get enemies adjacent at the start
    struct CharacterSheet *adjacent_start[MAX_COMBATANTS];
    int adjacent_count = 0;
    for (int i = 0; i < count; i++) {
        if (combatants[i]->team == actor->team) {
            continue;
        }
        if (combatants[i]->hp < 1) {
            continue;
        }
        if (get_distance(actor, combatants[i]) <= DEFAULT_MELEE_RANGE) {
            adjacent_start[adjacent_count++] = combatants[i];
        }
    }

    while (actor->current_movement_speed > 0) {
        int dist = get_distance(actor, defender);
        if (dist <= DEFAULT_MELEE_RANGE) break;
        
        int dx = defender->x - actor->x;
        int dy = defender->y - actor->y;
        
        if (dx != 0) actor->x += sign(dx);
        if (dy != 0) actor->y += sign(dy);
        
        actor->current_movement_speed--;
    }
    int ending_x = actor->x;
    int ending_y = actor->y;

    // check for opportunity attacks
    for (int i = 0; i < adjacent_count; i++) {
        struct CharacterSheet *enemy = adjacent_start[i];
        if (enemy->hp < 1) {
            continue;
        }
        if (!enemy->has_reaction) {
            continue;
        }
        if (get_distance(actor, enemy) > DEFAULT_MELEE_RANGE) {
            actor->x = starting_x;
            actor->y = starting_y;
            if (verbose_mode) {
                printf("REACTION:\n");
            }
            attack(enemy, actor, count, combatants);
            actor->x = ending_x;
            actor->y = ending_y;
            enemy->has_reaction = false;
        }
    }

    if (verbose_mode) {
        printf("        %s moves toward %s, from [%d,%d] to [%d,%d]\n", actor->name, defender->name, starting_x, starting_y, ending_x, ending_y);
    }

    clamp_position(actor);
}

void move_away(struct CharacterSheet *actor, struct CharacterSheet *defender, struct CharacterSheet **combatants, int count) {
    int starting_x = actor->x;
    int starting_y = actor->y;

    // get enemies adjacent at the start
    struct CharacterSheet *adjacent_start[MAX_COMBATANTS];
    int adjacent_count = 0;
    for (int i = 0; i < count; i++) {
        if (combatants[i]->team == actor->team) {
            continue;
        }
        if (combatants[i]->hp < 1) {
            continue;
        }
        if (get_distance(actor, combatants[i]) <= DEFAULT_MELEE_RANGE) {
            adjacent_start[adjacent_count++] = combatants[i];
        }
    }

    // loop for doing each step one by one
    while (actor->current_movement_speed > 0) {
        int dx = actor->x - defender->x;
        int dy = actor->y - defender->y;

        int old_x = actor->x;
        int old_y = actor->y;

        if (dx == 0 && dy == 0) {
            // on the same square as the enemy, randomly pick a direction
            int dir = roll(4);
            if (dir == 1) {
                actor->x = actor->x + 1;
            } else if (dir == 2) {
                actor->x = actor->x - 1;
            } else if (dir == 3) {
                actor->y = actor->y + 1;
            } else {
                actor->y = actor->y - 1;
            }
        } else {
            // otherwise, move opposite the enemy
            int abs_dx = abs(dx);
            int abs_dy = abs(dy);
            if (abs_dx >= abs_dy && dx != 0) {
                actor->x = actor->x + sign(dx);
            } else if (dy != 0) {
                actor->y = actor->y + sign(dy);
            } else if (dx != 0) {
                actor->x = actor->x + sign(dx);
            }
        }

        // if we can't move, stop trying
        if (actor->x == old_x && actor->y == old_y) {
            break;
        }

        actor->current_movement_speed--;
    }
    int ending_x = actor->x;
    int ending_y = actor->y;

    // check for opportunity attacks
    for (int i = 0; i < adjacent_count; i++) {
        struct CharacterSheet *enemy = adjacent_start[i];
        if (enemy->hp < 1) {
            continue;
        }
        if (!enemy->has_reaction) {
            continue;
        }
        if (get_distance(actor, enemy) > DEFAULT_MELEE_RANGE) {
            actor->x = starting_x;
            actor->y = starting_y;
            if (verbose_mode) {
                printf("REACTION: ");
            }
            attack(enemy, actor, count, combatants);
            actor->x = ending_x;
            actor->y = ending_y;
            enemy->has_reaction = false;
        }
    }

    if (verbose_mode) {
        printf("        %s moves away from %s, from [%d,%d] to [%d,%d]\n", actor->name, defender->name, starting_x, starting_y, ending_x, ending_y);
    }

    clamp_position(actor);
}

void move_to_ally(struct CharacterSheet **combatants, int count, struct CharacterSheet *actor) {
    int starting_x = actor->x;
    int starting_y = actor->y;
    struct CharacterSheet *lowest_hp_ally = find_lowest_hp_ally(combatants, count, actor);

    if (lowest_hp_ally == NULL) {
        if (verbose_mode) {
            printf("%s has no ally to move toward\n", actor->name);
        }
        return;
    }

    // get enemies adjacent at the start
    struct CharacterSheet *adjacent_start[MAX_COMBATANTS];
    int adjacent_count = 0;
    for (int i = 0; i < count; i++) {
        if (combatants[i]->team == actor->team) {
            continue;
        }
        if (combatants[i]->hp < 1) {
            continue;
        }
        if (get_distance(actor, combatants[i]) <= DEFAULT_MELEE_RANGE) {
            adjacent_start[adjacent_count++] = combatants[i];
        }
    }
    
    // only move if the lowest ally is not yourself
    if (lowest_hp_ally != actor) {
        while (actor->current_movement_speed > 0) {
            int dist = get_distance(actor, lowest_hp_ally);
            if (dist <= DEFAULT_MELEE_RANGE) break;
            
            int dx = lowest_hp_ally->x - actor->x;
            int dy = lowest_hp_ally->y - actor->y;
            
            if (dx != 0) actor->x += sign(dx);
            if (dy != 0) actor->y += sign(dy);
            
            actor->current_movement_speed--;
        }
    } else {
    }

    int ending_x = actor->x;
    int ending_y = actor->y;

    // check for opportunity attacks
    for (int i = 0; i < adjacent_count; i++) {
        struct CharacterSheet *enemy = adjacent_start[i];
        if (enemy->hp < 1) {
            continue;
        }
        if (!enemy->has_reaction) {
            continue;
        }
        if (get_distance(actor, enemy) > DEFAULT_MELEE_RANGE) {
            actor->x = starting_x;
            actor->y = starting_y;
            if (verbose_mode) {
                printf("REACTION: ");
            }
            attack(enemy, actor, count, combatants);
            actor->x = ending_x;
            actor->y = ending_y;
            enemy->has_reaction = false;
        }
    }

    if (verbose_mode) {
        printf("        %s moves toward %s, from [%d,%d] to [%d,%d]\n", actor->name, lowest_hp_ally->name, starting_x, starting_y, ending_x, ending_y);
    } else if (verbose_mode && lowest_hp_ally == actor) {
        printf("        %s does not move at [%d,%d]\n", actor->name, ending_x, ending_y);
    }

    clamp_position(actor);
}

void stay_put(struct CharacterSheet *actor) {
    if (verbose_mode) {
        printf("        %s does not move at [%d,%d]\n", actor->name, actor->x, actor->y);
    }
    actor->x = actor->x;
    actor->y = actor->y;
}

void move(struct CharacterSheet *actor, struct CharacterSheet *defender, struct QLearner *learner, struct CharacterSheet **combatants, int count) {
    // check if this creature has any remaining allies
    bool has_other_ally = false;
    for (int i = 0; i < count; i++) {
        if (combatants[i] == actor) {
            continue;
        }
        if (combatants[i]->team != actor->team) {
            continue;
        }
        if (combatants[i]->hp < 1) {
            continue;
        }
        has_other_ally = true;
        break;
    }

    // Build valid list
    int valid[NUM_MOVE_ACTIONS];
    int num_valid = 0;
    valid[num_valid++] = 0; // toward, always available
    valid[num_valid++] = 1; // away, always available
    if (has_other_ally) {
        valid[num_valid++] = 2; // ally, only if there's another ally
    }
    valid[num_valid++] = 3; // stay, always available

    if (learner != NULL) {
        int move_state = encode_move_state(actor, defender);
        int move_action = pick_move_action(learner, move_state, valid, num_valid);
        int hp_me_before = actor->hp;
        int hp_them_before = defender->hp;
        int dist_before = get_distance(actor, defender);
        
        // pick move toward or away
        if (move_action == 0) {
            actor->num_go_to_enemy++;
            move_toward(actor, defender, combatants, count);
        } else if (move_action == 1) {
            actor->num_go_away_from_enemy++;
            move_away(actor, defender, combatants, count);
        } else if (move_action == 2) {
            actor->num_go_to_ally++;
            move_to_ally(combatants, count, actor);
        } else if (move_action == 3) {
            actor->num_stay_put++;
            stay_put(actor);
        }

        int dist_after = get_distance(actor, defender);

        // check overlaps
        if (in_hitbox(actor, defender)) {
            resolve_overlaps(actor, defender);
            clamp_position(actor);
        }

        bool died = false;
        bool kill = false;
        if (actor->hp < 1) {
            died = true;
        }
        if (defender->hp < 1) {
            kill = true;
        }
        
        double move_reward = compute_turn_reward(hp_me_before, actor->hp, hp_them_before, defender->hp, 0, 0, kill, died);
        move_reward += (double)(dist_before - dist_after) / 10.0;
        
        int next_move_state = encode_move_state(actor, defender);
        update_move_q(learner, move_state, move_action, next_move_state, move_reward);
    } else {
        // pick move toward or away
        int move_type = valid[roll(num_valid) - 1];
        if (move_type == 0) {
            actor->num_go_to_enemy++;
            move_toward(actor, defender, combatants, count);
        } else if (move_type == 1) {
            actor->num_go_away_from_enemy++;
            move_away(actor, defender, combatants, count);
        } else if (move_type == 2) {
            actor->num_go_to_ally++;
            move_to_ally(combatants, count, actor);
        } else if (move_type == 3) {
            actor->num_stay_put++;
            stay_put(actor);
        }

        // check overlaps
        if (in_hitbox(actor, defender)) {
            resolve_overlaps(actor, defender);
            clamp_position(actor);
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