#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "util.h"
#include "types.h"
#include "qlearn.h"
#include "turn.h"

const int ACTION_ORDERS[6] = {123, 132, 213, 231, 312, 321};

// forward declaration
void act(int actionorder, struct CharacterSheet *attacker, struct CharacterSheet *defender, struct CharacterSheet *lowest_ally, struct QLearner *learner, struct CharacterSheet **combatants, int count);

int save_learner(const struct QLearner *l, const char *character_name) {
    // struct size must match expected size (no funny business)
    const size_t expected = sizeof(struct QLearner);
    if (expected > 1024 * 1024) {
        fprintf(stderr, "Warning: QLearner is getting very large. Did you add a pointer/ array to qlearner?\n");
    }
    char path[256];
    snprintf(path, sizeof(path), "q_tables/%s.qtable", character_name);

    FILE *f = fopen(path, "wb");
    if (f == NULL) {
        printf("Error: could not save %s (path: %s)\n", character_name, path);
        return 0;
    }

    size_t written = fwrite(l, sizeof(struct QLearner), 1, f);
    fclose(f);

    if (written != 1) {
        printf("Error: wrote %zu records for %s (expected 1)\n", written, character_name);
        return 0;
    }
    return 1;
}

int load_learner(struct QLearner *l, const char *character_name) {
    char path[256];
    snprintf(path, sizeof(path), "q_tables/%s.qtable", character_name);

    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        // File doesn't exist, caller should initialize from scratch
        return 0;
    }

    size_t read_count = fread(l, sizeof(struct QLearner), 1, f);
    fclose(f);

    // un-freeze when loaded
    l->frozen = false;

    if (read_count != 1) {
        printf("Error: %s exists but couldn't be fully read\n", character_name);
        return 0;
    }
    return 1;
}

int hp_bucket(const struct CharacterSheet *character) {
    // get the percentage of HP a character is at
    float percent = (float)character->hp / (float)character->max_hp;
    if (percent < 0.33f) {
        return 0; // low
    }
    if (percent < 0.66f) {
        return 1; // mid
    }
    return 2; // high
}

int hp_bucket_alive(const struct CharacterSheet *character) {
    if (character->hp < 1) {
        return 0;
    }
    float percent = (float)character->hp / character->max_hp;
    if (percent < 0.33f) {
        return 1;
    }
    if (percent < 0.66f) {
        return 2;
    }
    return 3;
}

int dist_bucket(const struct CharacterSheet *a, const struct CharacterSheet *b) {
    // get the distance between two targets and return the "value"
    int dist = get_distance(a, b);
    if (dist <= 5) {
        return 0; // melee range
    }
    if (dist <= 20) {
        return 1; // within dash
    }
    if (dist <= 60) {
        return 2; // medium range
    }
    return 3; // far away
}

int pick_target_action(struct QLearner *l, int state) {
    if (!l->frozen) {
        // explore, pick uniformly at random
        double roll_val = (double)rand() / (double)RAND_MAX;
        if (roll_val < EPSILON) {
            return rand() % NUM_TARGET_CHOICES;
        }
    }

    // pick the action with the highest Q in this state
    int best = 0;
    for (int i = 1; i < NUM_TARGET_CHOICES; i++) {
        if (l->target_q[state][i] > l->target_q[state][best]) {
            best = i;
        }
    }
    return best;
}

int pick_action_order(struct QLearner *l, int state) {
    if (!l->frozen) {
        // explore, pick uniformly at random
        double roll_val = (double)rand() / (double)RAND_MAX;
        if (roll_val < EPSILON) {
            return rand() % NUM_ACTION_ORDER_CHOICES;
        }
    }

    // pick the action with the highest Q in this state
    int best = 0;
    for (int i = 1; i < NUM_ACTION_ORDER_CHOICES; i++) {
        if (l->action_order_q[state][i] > l->action_order_q[state][best]) {
            best = i;
        }
    }
    return best;
}

int pick_attack_action(struct QLearner *l, int state) {
    if (!l->frozen) {
        // pick an attack action based on the highest value in a state
        double roll_val = (double)rand() / (double)RAND_MAX;
        if (roll_val < EPSILON) {
            return rand() % NUM_ATTACK_ACTIONS;
        }
    }
    
    int best = 0;
    for (int i = 1; i < NUM_ATTACK_ACTIONS; i++) {
        if (l->attack_q[state][i] > l->attack_q[state][best]) {
            best = i;
        }
    }
    return best;
}

int pick_bonus_action(struct QLearner *l, int state, const int *valid, int num_valid) {
    if (!l->frozen) {
        double roll_val = (double)rand() / (double)RAND_MAX;
        if (roll_val < EPSILON) {
            return valid[rand() % num_valid];
        }
    }

    int best_idx = 0;
    for (int i = 1; i < num_valid; i++) {
        if (l->bonus_q[state][valid[i]] > l->bonus_q[state][valid[best_idx]]) {
            best_idx = i;
        }
    }
    return valid[best_idx];
}

int pick_move_action(struct QLearner *l, int state, const int *valid, int num_valid) {
    if (!l->frozen) {
        double roll_val = (double)rand() / (double)RAND_MAX;
        if (roll_val < EPSILON) {
            return valid[rand() % num_valid];
        }
    }
    int best_idx = 0;
    for (int i = 1; i < num_valid; i++) {
        if (l->move_q[state][valid[i]] > l->move_q[state][valid[best_idx]]) {
            best_idx = i;
        }
    }
    return valid[best_idx];
}

void initialize_target_q_table(struct QLearner *l) {
    for (int i = 0; i < NUM_TARGET_STATES; i++) {
        for (int j = 0; j < NUM_TARGET_CHOICES; j++) {
            l->target_q[i][j] = 0.0;
        }
    }
    l->frozen = false;
}

void initialize_action_order_q_table(struct QLearner *l) {
    for (int i = 0; i < NUM_ACTION_ORDER_STATES; i++) {
        for (int j = 0; j < NUM_ACTION_ORDER_CHOICES; j++) {
            l->action_order_q[i][j] = 0.0;
        }
    }
    l->frozen = false;
}

void initialize_attack_q_table(struct QLearner *l) {
    for (int i = 0; i < NUM_ATTACK_STATES; i++) {
        for (int j = 0; j < NUM_ATTACK_ACTIONS; j++) {
            l->attack_q[i][j] = 0.0;
        }
    }
}

void initialize_bonus_action_q_table(struct QLearner *l) {
    for (int i = 0; i < NUM_BONUS_ACTION_STATES; i++) {
        for (int j = 0; j < NUM_BONUS_ACTIONS; j++) {
            l->bonus_q[i][j] = 0.0;
        }
    }
}

void initialize_move_q_table(struct QLearner *l) {
    for (int i = 0; i < NUM_MOVE_STATES; i++) {
        for (int j = 0; j < NUM_MOVE_ACTIONS; j++) {
            l->move_q[i][j] = 0.0;
        }
    }
}

void update_target_q(struct QLearner *l, int state, int action, int next_state, double reward) {
    if (l->frozen) {
        return;
    }
    double max_next = l->target_q[next_state][0];
    for (int i = 1; i < NUM_TARGET_CHOICES; i++) {
        if (l->target_q[next_state][i] > max_next) {
            max_next = l->target_q[next_state][i];
        }
    }
    double target = reward + GAMMA * max_next;
    l->target_q[state][action] += ALPHA * (target - l->target_q[state][action]);
}

void update_action_order_q(struct QLearner *l, int state, int action, int next_state, double reward) {
    if (l->frozen) {
        return;
    }
    double max_next = l->action_order_q[next_state][0];
    for (int i = 1; i < NUM_ACTION_ORDER_CHOICES; i++) {
        if (l->action_order_q[next_state][i] > max_next) {
            max_next = l->action_order_q[next_state][i];
        }
    }
    double target = reward + GAMMA * max_next;
    l->action_order_q[state][action] += ALPHA * (target - l->action_order_q[state][action]);
}

void update_attack_q(struct QLearner *l, int state, int action, int next_state, double reward) {
    if (l->frozen) {
        return;
    }
    double max_next = l->attack_q[next_state][0];
    for (int i = 1; i < NUM_ATTACK_ACTIONS; i++) {
        if (l->attack_q[next_state][i] > max_next) {
            max_next = l->attack_q[next_state][i];
        }
    }
    double target = reward + GAMMA * max_next;
    l->attack_q[state][action] += ALPHA * (target - l->attack_q[state][action]);
}

void update_bonus_action_q(struct QLearner *l, int state, int action, int next_state, double reward) {
    if (l->frozen) {
        return;
    }
    double max_next = l->bonus_q[next_state][0];
    for (int i = 1; i < NUM_BONUS_ACTIONS; i++) {
        if (l->bonus_q[next_state][i] > max_next) {
            max_next = l->bonus_q[next_state][i];
        }
    }
    double target = reward + GAMMA * max_next;
    l->bonus_q[state][action] += ALPHA * (target - l->bonus_q[state][action]);
    
}

void update_move_q(struct QLearner *l, int state, int action, int next_state, double reward) {
    if (l->frozen) {
        return;
    }
    double max_next = l->move_q[next_state][0];
    for (int i = 1; i < NUM_MOVE_ACTIONS; i++) {
        if (l->move_q[next_state][i] > max_next) {
            max_next = l->move_q[next_state][i];
        }
    }
    double target = reward + GAMMA * max_next;
    l->move_q[state][action] += ALPHA * (target - l->move_q[state][action]);
}

int encode_target_state(const struct CharacterSheet *me, struct CharacterSheet **combatants, int combatant_count) {
    int my_hp = hp_bucket(me);
    int enemy_0_hp = 0;
    int enemy_0_dist = 0;
    int enemy_1_hp = 0;
    int enemy_1_dist = 0;

    // sort enemies by HP
    struct CharacterSheet *enemies[MAX_COMBATANTS];
    int enemy_count = 0;
    for (int i = 0; i < combatant_count; i++) {
        if (combatants[i]->team == me->team) {
            continue;
        }
        if (combatants[i]->hp < 1) {
            continue;
        }
        enemies[enemy_count++] = combatants[i];
    }

    // bubba sort
    for (int i = 0; i < enemy_count - 1; i++) {
        bool swapped = false;
        for (int j = 0; j < enemy_count - 1 - i; j++) {
            if (enemies[j]->hp > enemies[j + 1]->hp) {
                struct CharacterSheet *temp = enemies[j];
                enemies[j] = enemies[j + 1];
                enemies[j + 1] = temp;
                swapped = true;
            }
        }
        if (swapped == false) {
            break;
        }
    }

    if (enemy_count >= 1) {
        enemy_0_hp = hp_bucket_alive(enemies[0]);
        enemy_0_dist = dist_bucket(me, enemies[0]);
    }
    if (enemy_count >= 2) {
        enemy_1_hp = hp_bucket_alive(enemies[1]);
        enemy_1_dist = dist_bucket(me, enemies[1]);
    }

    int state = my_hp;
    state = state * 4 + enemy_0_hp;
    state = state * 4 + enemy_0_dist;
    state = state * 4 + enemy_1_hp;
    state = state * 4 + enemy_1_dist;
    return state;
}

int encode_action_order_state(const struct CharacterSheet *me, const struct CharacterSheet *them) {
    // calculate the state to be encoded in a cell
    int my_hp = hp_bucket(me);
    int their_hp = hp_bucket(them);
    int dist = dist_bucket(me, them);
    int enemy_prone = 0;
    if (them->prone) {
        enemy_prone = 1;
    } else {
        enemy_prone = 0;
    }
    int state = my_hp;
    state = state * 3 + their_hp;
    state = state * 4 + dist;
    state = state * 2 + enemy_prone;
    return state;
}

int encode_attack_state(const struct CharacterSheet *me, const struct CharacterSheet *them) {
    // calculate the state to be encoded in a cell
    int my_hp = hp_bucket(me);
    int their_hp = hp_bucket(them);
    int dist = dist_bucket(me, them);
    int enemy_prone = 0;
    if (them->prone) {
        enemy_prone = 1;
    } else {
        enemy_prone = 0;
    }
    int state = my_hp;
    state = state * 3 + their_hp;
    state = state * 4 + dist;
    state = state * 2 + enemy_prone;
    return state;
}

int encode_bonus_action_state(const struct CharacterSheet *me, const struct CharacterSheet *them) {
    // calculate the state to be encoded in a cell
    int my_hp = hp_bucket(me);
    int their_hp = hp_bucket(them);
    int dist = dist_bucket(me, them);
    int enemy_prone = 0;
    if (them->prone) {
        enemy_prone = 1;
    } else {
        enemy_prone = 0;
    }

    int dis = 0;
    if (me->disengaging) {
        dis = 1;
    } else {
        dis = 0;
    }

    int able_to_cast_spells = 0;
    if (can_cast_spells(me, 2)) {
        able_to_cast_spells = 1;
    }


    int state = my_hp;
    state = state * 3 + their_hp;
    state = state * 4 + dist;
    state = state * 2 + enemy_prone;
    state = state * 2 + dis;
    state = state * 2 + able_to_cast_spells;
    return state;
}

int encode_move_state(const struct CharacterSheet *me, const struct CharacterSheet *them) {
    // calculate the state to be encoded in a cell
    int my_hp = hp_bucket(me);
    int their_hp = hp_bucket(them);
    int dist = dist_bucket(me, them);
    int enemy_prone = 0;
    if (them->prone) {
        enemy_prone = 1;
    } else {
        enemy_prone = 0;
    }
    int state = my_hp;
    state = state * 3 + their_hp;
    state = state * 4 + dist;
    state = state * 2 + enemy_prone;
    return state;
}

int learner_turn(struct QLearner *l, struct CharacterSheet *actor, struct CharacterSheet *lowest_ally, struct CharacterSheet *target, struct CharacterSheet **combatants, int count) {
    int state = encode_action_order_state(actor, target);
    int action_index = pick_action_order(l, state);

    int hp_before_me = actor->hp;
    int hp_before_them = target->hp;

    int actionorder = ACTION_ORDERS[action_index];
    act(actionorder, actor, target, lowest_ally, l, combatants, count);

    double reward = (double)(hp_before_them - target->hp) - (double)(hp_before_me - actor->hp);

    if (target->hp < 1) {
        reward += 10.0;
    } else if (actor->hp < 1) {
        reward -= 10.0;
    }

    int next_state = encode_action_order_state(actor, target);
    update_action_order_q(l, state, action_index, next_state, reward);

    if (target->hp < 1 || actor->hp < 1) {
        return 0;
    }
    return 1;
}