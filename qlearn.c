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
    const size_t expected = sizeof(struct QLearner);
    if (expected > 6144 * 6144) {
        fprintf(stderr, "Warning: QLearner is getting very large. Did you add a pointer/ array to qlearner?\n");
    }
    char path[256];
    snprintf(path, sizeof(path), "q_tables/%s.qtable", character_name);

    FILE *f = fopen(path, "wb");
    if (f == NULL) {
        printf("Error: could not save %s (path: %s)\n", character_name, path);
        return 0;
    }

    uint32_t magic = QLEARNER_MAGIC;
    size_t w1 = fwrite(&magic, sizeof(magic), 1, f);
    size_t w2 = fwrite(l, sizeof(struct QLearner), 1, f);
    fclose(f);

    if (w1 != 1 || w2 != 1) {
        printf("Error: wrote %zu magic + %zu records for %s (expected 1 + 1)\n", w1, w2, character_name);
        return 0;
    }
    return 1;
}

int load_learner(struct QLearner *l, const char *character_name) {
    char path[256];
    snprintf(path, sizeof(path), "q_tables/%s.qtable", character_name);

    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        // File doesn't exist — caller will initialize fresh
        return 0;
    }

    uint32_t magic = 0;
    size_t r1 = fread(&magic, sizeof(magic), 1, f);
    if (r1 != 1 || magic != QLEARNER_MAGIC) {
        fclose(f);
        return 0;   // wrong format / stale struct size — caller will initialize fresh
    }

    size_t r2 = fread(l, sizeof(struct QLearner), 1, f);
    fclose(f);
    if (r2 != 1) {
        return 0;   // truncated file — caller will initialize fresh
    }

    l->frozen = false;
    l->learning = true;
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

int spell_slot_bucket(const struct CharacterSheet *sheet) {
    // 0 = cantrips only, 1 = has L1-2, 2 = has L3-4, 3 = has L5-6, 4 = has L7+
    for (int level = 7; level <= 9; level++) {
        if (sheet->spell_slots[level] > 0) return 4;
    }
    for (int level = 5; level <= 6; level++) {
        if (sheet->spell_slots[level] > 0) return 3;
    }
    for (int level = 3; level <= 4; level++) {
        if (sheet->spell_slots[level] > 0) return 2;
    }
    for (int level = 1; level <= 2; level++) {
        if (sheet->spell_slots[level] > 0) return 1;
    }
    return 0;
}

int enemies_remaining_bucket(const struct CharacterSheet *me, struct CharacterSheet **combatants, int combatant_count) {
    int enemies_remaining = 0;
    for (int i = 0; i < combatant_count; i++) {
        if (combatants[i] == NULL) {
            continue;
        }
        if (combatants[i]->hp < 1) {
            continue;
        }
        if (combatants[i]->team == me->team) {
            continue;
        }
        enemies_remaining++;
    }

    if (enemies_remaining > 1) {
        // still in the fight for a while
        return 2;
    } else if (enemies_remaining == 1) {
        // hunting down the last enemy (but could be valid in a 1v1)
        return 1;
    }
    return 0;
}

int nearest_ally_dist_bucket(const struct CharacterSheet *me, const struct CharacterSheet *target, struct CharacterSheet **combatants, int combatant_count) {
    int best = 1000000;
    for (int i = 0; i < combatant_count; i++) {
        if (combatants[i] == NULL) {
            continue;
        }
        if (combatants[i] == me) {
            continue;
        }
        if (combatants[i]->team != me->team) {
            continue;
        }
        if (combatants[i]->hp < 1) {
            continue;
        }
        int d = get_distance(combatants[i], target);
        if (d < best) {
            best = d;
        }
    }
    if (best == 1000000) {
        return 3; // no living ally
    }
    if (best <= 5) {
        return 0;
    }
    if (best <= 20) {
        return 1;
    }
    if (best <= 60) {
        return 2;
    }
    return 3;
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

int pick_action_attack_spell(struct QLearner *l, int state, const int *valid, int num_valid) {
    if (!l->frozen) {
        double roll_val = (double)rand() / (double)RAND_MAX;
        if (roll_val < EPSILON) {
            return valid[rand() % num_valid];
        }
    }
    int best_idx = 0;
    for (int i = 1; i < num_valid; i++) {
        if (l->action_attack_spell_q[state][valid[i]] >
            l->action_attack_spell_q[state][valid[best_idx]]) {
            best_idx = i;
        }
    }
    return valid[best_idx];
}

int pick_bonus_action_attack_spell(struct QLearner *l, int state, const int *valid, int num_valid) {
    if (!l->frozen) {
        double roll_val = (double)rand() / (double)RAND_MAX;
        if (roll_val < EPSILON) {
            return valid[rand() % num_valid];
        }
    }
    int best_idx = 0;
    for (int i = 1; i < num_valid; i++) {
        if (l->bonus_action_attack_spell_q[state][valid[i]] >
            l->bonus_action_attack_spell_q[state][valid[best_idx]]) {
            best_idx = i;
        }
    }
    return valid[best_idx];
}

int pick_action_heal_spell(struct QLearner *l, int state, const int *valid, int num_valid) {
    if (!l->frozen) {
        double roll_val = (double)rand() / (double)RAND_MAX;
        if (roll_val < EPSILON) {
            return valid[rand() % num_valid];
        }
    }
    int best_idx = 0;
    for (int i = 1; i < num_valid; i++) {
        if (l->action_heal_spell_q[state][valid[i]] >
            l->action_heal_spell_q[state][valid[best_idx]]) {
            best_idx = i;
        }
    }
    return valid[best_idx];
}

int pick_bonus_action_heal_spell(struct QLearner *l, int state, const int *valid, int num_valid) {
    if (!l->frozen) {
        double roll_val = (double)rand() / (double)RAND_MAX;
        if (roll_val < EPSILON) {
            return valid[rand() % num_valid];
        }
    }
    int best_idx = 0;
    for (int i = 1; i < num_valid; i++) {
        if (l->bonus_action_heal_spell_q[state][valid[i]] >
            l->bonus_action_heal_spell_q[state][valid[best_idx]]) {
            best_idx = i;
        }
    }
    return valid[best_idx];
}

int pick_action_buff_spell(struct QLearner *l, int state, const int *valid, int num_valid) {
    if (!l->frozen) {
        double roll_val = (double)rand() / (double)RAND_MAX;
        if (roll_val < EPSILON) {
            return valid[rand() % num_valid];
        }
    }
    int best_idx = 0;
    for (int i = 1; i < num_valid; i++) {
        if (l->action_buff_spell_q[state][valid[i]] >
            l->action_buff_spell_q[state][valid[best_idx]]) {
            best_idx = i;
        }
    }
    return valid[best_idx];
}

int pick_bonus_action_buff_spell(struct QLearner *l, int state, const int *valid, int num_valid) {
    if (!l->frozen) {
        double roll_val = (double)rand() / (double)RAND_MAX;
        if (roll_val < EPSILON) {
            return valid[rand() % num_valid];
        }
    }
    int best_idx = 0;
    for (int i = 1; i < num_valid; i++) {
        if (l->bonus_action_buff_spell_q[state][valid[i]] >
            l->bonus_action_buff_spell_q[state][valid[best_idx]]) {
            best_idx = i;
        }
    }
    return valid[best_idx];
}



void initialize_target_q_table(struct QLearner *l) {
    for (int i = 0; i < NUM_TARGET_STATES; i++) {
        for (int j = 0; j < NUM_TARGET_CHOICES; j++) {
            l->target_q[i][j] = 0.0;
            l->target_visits[i][j] = 0;
        }
    }
    l->frozen = false;
}

void initialize_action_order_q_table(struct QLearner *l) {
    for (int i = 0; i < NUM_ACTION_ORDER_STATES; i++) {
        for (int j = 0; j < NUM_ACTION_ORDER_CHOICES; j++) {
            l->action_order_q[i][j] = 0.0;
            l->action_order_visits[i][j] = 0;
        }
    }
    l->frozen = false;
}

void initialize_attack_q_table(struct QLearner *l) {
    for (int i = 0; i < NUM_ATTACK_STATES; i++) {
        for (int j = 0; j < NUM_ATTACK_ACTIONS; j++) {
            l->attack_q[i][j] = 0.0;
            l->attack_visits[i][j] = 0;
        }
    }
}

void initialize_bonus_action_q_table(struct QLearner *l) {
    for (int i = 0; i < NUM_BONUS_ACTION_STATES; i++) {
        for (int j = 0; j < NUM_BONUS_ACTIONS; j++) {
            l->bonus_q[i][j] = 0.0;
            l->bonus_visits[i][j] = 0;
        }
    }
}

void initialize_move_q_table(struct QLearner *l) {
    for (int i = 0; i < NUM_MOVE_STATES; i++) {
        for (int j = 0; j < NUM_MOVE_ACTIONS; j++) {
            l->move_q[i][j] = 0.0;
            l->move_visits[i][j] = 0;
        }
    }
}

void initialize_action_attack_spell_q_table(struct QLearner *l) {
    for (int i = 0; i < NUM_ATTACK_SPELL_STATES; i++) {
        for (int j = 0; j < NUM_ATTACK_SPELL_ACTIONS; j++) {
            // set as 1s so the agent actually tries things
            l->action_attack_spell_q[i][j] = 1.0;
            l->action_attack_spell_visits[i][j] = 0;
        }
    }
}

void initialize_bonus_action_attack_spell_q_table(struct QLearner *l) {
    for (int i = 0; i < NUM_ATTACK_SPELL_STATES; i++) {
        for (int j = 0; j < NUM_ATTACK_SPELL_ACTIONS; j++) {
            // set as 1s so the agent actually tries things
            l->bonus_action_attack_spell_q[i][j] = 1.0;
            l->bonus_action_attack_spell_visits[i][j] = 0;
        }
    }
}

void initialize_action_heal_spell_q_table(struct QLearner *l) {
    for (int i = 0; i < NUM_HEALING_SPELL_STATES; i++) {
        for (int j = 0; j < NUM_HEALING_SPELL_ACTIONS; j++) {
            // set as 1s so the agent actually tries things
            l->action_heal_spell_q[i][j] = 1.0;
            l->action_heal_spell_visits[i][j] = 0;
        }
    }
}

void initialize_bonus_action_heal_spell_q_table(struct QLearner *l) {
    for (int i = 0; i < NUM_HEALING_SPELL_STATES; i++) {
        for (int j = 0; j < NUM_HEALING_SPELL_ACTIONS; j++) {
            // set as 1s so the agent actually tries things
            l->bonus_action_heal_spell_q[i][j] = 1.0;
            l->bonus_action_heal_spell_visits[i][j] = 0;
        }
    }
}

void initialize_action_buff_spell_q_table(struct QLearner *l) {
    for (int i = 0; i < NUM_BUFF_SPELL_STATES; i++) {
        for (int j = 0; j < NUM_BUFF_SPELL_ACTIONS; j++) {
            // set as 1s so the agent actually tries things
            l->action_buff_spell_q[i][j] = 1.0;
            l->action_buff_spell_visits[i][j] = 0;
        }
    }
}

void initialize_bonus_action_buff_spell_q_table(struct QLearner *l) {
    for (int i = 0; i < NUM_BUFF_SPELL_STATES; i++) {
        for (int j = 0; j < NUM_BUFF_SPELL_ACTIONS; j++) {
            // set as 1s so the agent actually tries things
            l->bonus_action_buff_spell_q[i][j] = 1.0;
            l->bonus_action_buff_spell_visits[i][j] = 0;
        }
    }
}



void update_target_q(struct QLearner *l, int state, int action, int next_state, double reward) {
    if (l->frozen || !l->learning) {
        return;
    }
    l->target_visits[state][action]++;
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
    if (l->frozen || !l->learning) {
        return;
    }
    l->action_order_visits[state][action]++;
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
    if (l->frozen || !l->learning) {
        return;
    }
    l->attack_visits[state][action]++;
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
    if (l->frozen || !l->learning) {
        return;
    }
    l->bonus_visits[state][action]++;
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
    if (l->frozen || !l->learning) {
        return;
    }
    l->move_visits[state][action]++;
    double max_next = l->move_q[next_state][0];
    for (int i = 1; i < NUM_MOVE_ACTIONS; i++) {
        if (l->move_q[next_state][i] > max_next) {
            max_next = l->move_q[next_state][i];
        }
    }
    double target = reward + GAMMA * max_next;
    l->move_q[state][action] += ALPHA * (target - l->move_q[state][action]);
}

void update_action_attack_spell_q(struct QLearner *l, int state, int action, int next_state, double reward) {
    if (l->frozen || !l->learning) {
        return;
    }
    l->action_attack_spell_visits[state][action]++;
    double max_next = l->action_attack_spell_q[next_state][0];
    for (int i = 1; i < NUM_ATTACK_SPELL_ACTIONS; i++) {
        if (l->action_attack_spell_q[next_state][i] > max_next) {
            max_next = l->action_attack_spell_q[next_state][i];
        }
    }
    double target = reward + GAMMA * max_next;
    l->action_attack_spell_q[state][action] += ALPHA * (target - l->action_attack_spell_q[state][action]);
}

void update_bonus_action_attack_spell_q(struct QLearner *l, int state, int action, int next_state, double reward) {
    if (l->frozen || !l->learning) {
        return;
    }
    l->bonus_action_attack_spell_visits[state][action]++;
    double max_next = l->bonus_action_attack_spell_q[next_state][0];
    for (int i = 1; i < NUM_ATTACK_SPELL_ACTIONS; i++) {
        if (l->bonus_action_attack_spell_q[next_state][i] > max_next) {
            max_next = l->bonus_action_attack_spell_q[next_state][i];
        }
    }
    double target = reward + GAMMA * max_next;
    l->bonus_action_attack_spell_q[state][action] += ALPHA * (target - l->bonus_action_attack_spell_q[state][action]);
}

void update_action_heal_spell_q(struct QLearner *l, int state, int action, int next_state, double reward) {
    if (l->frozen || !l->learning) {
        return;
    }
    l->action_heal_spell_visits[state][action]++;
    double max_next = l->action_heal_spell_q[next_state][0];
    for (int i = 1; i < NUM_HEALING_SPELL_ACTIONS; i++) {
        if (l->action_heal_spell_q[next_state][i] > max_next) {
            max_next = l->action_heal_spell_q[next_state][i];
        }
    }
    double target = reward + GAMMA * max_next;
    l->action_heal_spell_q[state][action] += ALPHA * (target - l->action_heal_spell_q[state][action]);
}

void update_bonus_action_heal_spell_q(struct QLearner *l, int state, int action, int next_state, double reward) {
    if (l->frozen || !l->learning) {
        return;
    }
    l->bonus_action_heal_spell_visits[state][action]++;
    double max_next = l->bonus_action_heal_spell_q[next_state][0];
    for (int i = 1; i < NUM_HEALING_SPELL_ACTIONS; i++) {
        if (l->bonus_action_heal_spell_q[next_state][i] > max_next) {
            max_next = l->bonus_action_heal_spell_q[next_state][i];
        }
    }
    double target = reward + GAMMA * max_next;
    l->bonus_action_heal_spell_q[state][action] += ALPHA * (target - l->bonus_action_heal_spell_q[state][action]);
}

void update_action_buff_spell_q(struct QLearner *l, int state, int action, int next_state, double reward) {
    if (l->frozen || !l->learning) {
        return;
    }
    l->action_buff_spell_visits[state][action]++;
    double max_next = l->action_buff_spell_q[next_state][0];
    for (int i = 1; i < NUM_BUFF_SPELL_ACTIONS; i++) {
        if (l->action_buff_spell_q[next_state][i] > max_next) {
            max_next = l->action_buff_spell_q[next_state][i];
        }
    }
    double target = reward + GAMMA * max_next;
    l->action_buff_spell_q[state][action] += ALPHA * (target - l->action_buff_spell_q[state][action]);
}

void update_bonus_action_buff_spell_q(struct QLearner *l, int state, int action, int next_state, double reward) {
    if (l->frozen || !l->learning) {
        return;
    }
    l->bonus_action_buff_spell_visits[state][action]++;
    double max_next = l->bonus_action_buff_spell_q[next_state][0];
    for (int i = 1; i < NUM_BUFF_SPELL_ACTIONS; i++) {
        if (l->bonus_action_buff_spell_q[next_state][i] > max_next) {
            max_next = l->bonus_action_buff_spell_q[next_state][i];
        }
    }
    double target = reward + GAMMA * max_next;
    l->bonus_action_buff_spell_q[state][action] += ALPHA * (target - l->bonus_action_buff_spell_q[state][action]);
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
    sort_enemies_for_actor((struct CharacterSheet *)me, enemies, enemy_count, combatants, combatant_count);

    int enemy_count_bucket = 0;
    if (enemy_count >= 1) {
        enemy_count_bucket = 1;
    }
    if (enemy_count >= 2) {
        enemy_count_bucket = 2;
    }

    if (enemy_count >= 1) {
        enemy_0_hp = hp_bucket(enemies[0]);
        enemy_0_dist = dist_bucket(me, enemies[0]);
    }
    if (enemy_count >= 2) {
        enemy_1_hp = hp_bucket(enemies[1]);
        enemy_1_dist = dist_bucket(me, enemies[1]);
    }

    int state = my_hp;
    state = state * 3 + enemy_count_bucket;
    state = state * 3 + enemy_0_hp;
    state = state * 4 + enemy_0_dist;
    state = state * 3 + enemy_1_hp;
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
    int buffed = 0;
    if (me->buff_count > 0) {
        buffed = 1;
    }

    int state = my_hp;
    state = state * 3 + their_hp;
    state = state * 4 + dist;
    state = state * 2 + enemy_prone;
    state = state * 2 + buffed;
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

    int buffed = 0;
    if (me->buff_count > 0) {
        buffed = 1;
    }


    int state = my_hp;
    state = state * 3 + their_hp;
    state = state * 4 + dist;
    state = state * 2 + enemy_prone;
    state = state * 2 + dis;
    state = state * 2 + able_to_cast_spells;
    state = state * 2 + buffed;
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
    int disengaging = 0;
    if (me->disengaging) {
        disengaging = 1;
    } else {
        disengaging = 0;
    }
    int state = my_hp;
    state = state * 3 + their_hp;
    state = state * 4 + dist;
    state = state * 2 + enemy_prone;
    state = state * 2 + disengaging;
    return state;
}

int encode_attack_spell_state(const struct CharacterSheet *me, const struct CharacterSheet *them, struct CharacterSheet **combatants, int combatant_count) {
    int my_hp = hp_bucket(me);
    int their_hp = hp_bucket(them);
    int dist = dist_bucket(me, them);
    int slots = spell_slot_bucket(me);
    int buffed = 0;
    if (me->buff_count > 0) {
        buffed = 1;
    }
    int ally_dist = nearest_ally_dist_bucket(me, them, combatants, combatant_count);
    
    int state = my_hp;
    state = state * 3 + their_hp;
    state = state * 4 + dist;
    state = state * 5 + slots;
    state = state * 2 + buffed;
    state = state * 4 + ally_dist;
    return state;
}

int encode_heal_spell_state(const struct CharacterSheet *me, const struct CharacterSheet *ally) {
    int my_hp = hp_bucket(me);
    int ally_hp = hp_bucket_alive(ally);
    int ally_dist = dist_bucket(me, ally);
    int slots = spell_slot_bucket(me);

    int state = my_hp;
    state = state * 4 + ally_hp;
    state = state * 4 + ally_dist;
    state = state * 5 + slots;
    return state;
}

int encode_buff_spell_state(const struct CharacterSheet *me, const struct CharacterSheet *ally, struct CharacterSheet **combatants, int combatant_count) {
    int my_hp = hp_bucket(me);
    int ally_hp = hp_bucket_alive(ally);
    int ally_dist = dist_bucket(me, ally);
    int slots = spell_slot_bucket(me);
    int enemies_remaining = enemies_remaining_bucket(me, combatants, combatant_count);

    int state = my_hp;
    state = state * 4 + ally_hp;
    state = state * 4 + ally_dist;
    state = state * 5 + slots;
    state = state * 3 + enemies_remaining;
    return state;
}



double compute_turn_reward(int hp_me_before, int hp_me_after, int hp_them_before, int hp_them_after, int hp_ally_before, int hp_ally_after, bool kill, bool died) {
    double reward = 0.0;
    reward += (double)(hp_them_before - hp_them_after);   // damage dealt
    reward -= (double)(hp_me_before - hp_me_after);       // damage taken
    reward += (double)(hp_ally_after - hp_ally_before);   // damage healed
    if (kill) {
        reward += 10.0;
    }
    if (died) {
        reward -= 10.0;
    }
    return reward;
}

int learner_turn(struct QLearner *l, struct CharacterSheet *actor, struct CharacterSheet *lowest_ally, struct CharacterSheet *target, struct CharacterSheet **combatants, int count) {
    int state = encode_action_order_state(actor, target);
    int action_index = pick_action_order(l, state);

    int hp_before_me = actor->hp;
    int hp_before_them = target->hp;
    int hp_before_ally = 0;
    if (lowest_ally != NULL) {
        hp_before_ally = lowest_ally->hp;
    }
    bool kill = false;
    bool died = false;

    int actionorder = ACTION_ORDERS[action_index];
    act(actionorder, actor, target, lowest_ally, l, combatants, count);

    int hp_after_ally = 0;
    if (lowest_ally != NULL) {
        hp_after_ally = lowest_ally->hp;
    }

    if (target->hp < 1) {
        kill = true;
    }
    if (actor->hp < 1) {
        died = true;
    }

    double reward = compute_turn_reward(hp_before_me, actor->hp, hp_before_them, target->hp, hp_before_ally, hp_after_ally, kill, died);

    int next_state = encode_action_order_state(actor, target);
    update_action_order_q(l, state, action_index, next_state, reward);

    if (target->hp < 1 || actor->hp < 1) {
        return 0;
    }
    return 1;
}