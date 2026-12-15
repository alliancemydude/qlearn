#include <stdio.h>
#include <stdlib.h>
#include "types.h"

double q_table[NUM_STATES][NUM_ACTIONS];
const int ACTION_ORDERS[6] = {123, 132, 213, 231, 312, 321};

void act(int actionorder, struct CharacterSheet *attacker, struct CharacterSheet *defender);

void initialize_q_table(void) {
    for (int i = 0; i < NUM_STATES; i++) {
        for (int j = 0; j < NUM_ACTIONS; j++) {
            q_table[i][j] = 0.0;
        }
    }
}

// epsilon greedy
int pick_action(int state, double epsilon) {
    // explore, pick uniformly at random
    double roll_val = (double)rand() / (double)RAND_MAX;
    if (roll_val < epsilon) {
        return rand() % NUM_ACTIONS;
    }

    // pick the action with the highest Q in this state
    int best = 0;
    for (int i = 1; i < NUM_ACTIONS; i++) {
        if (q_table[state][i] > q_table[state][best]) {
            best = i;
        }
    }
    return best;
}

// update q-value
void update_q(int state, int action, int next_state, double reward, double alpha, double gamma) {
    double max_next = q_table[next_state][0];
    for (int i = 1; i < NUM_ACTIONS; i++) {
        if (q_table[next_state][i] > max_next) {
            max_next = q_table[next_state][i];
        }
    }
    double target = reward + gamma * max_next;
    q_table[state][action] += alpha * (target - q_table[state][action]);
}

int encode_state(const struct CharacterSheet *character) {
    float percent = (float)character->hp / (float)character->max_hp;
    if (percent < 0.33f) {
        return 0;   // low hp
    }
    if (percent < 0.66f) {
        return 1;   // mid hp
    }
    return 2;       // high hp
}

// returns 1 if the game continues, 0 if someone died
int learner_turn(struct CharacterSheet *learner, struct CharacterSheet *opponent, double alpha, double gamma, double epsilon) {
    int state = encode_state(learner);
    int action_index = pick_action(state, epsilon);

    int hp_before_me = learner->hp;
    int hp_before_them = opponent->hp;

    act(ACTION_ORDERS[action_index], learner, opponent);

    double reward = (double)(hp_before_them - opponent->hp) - (double)(hp_before_me - learner->hp);

    if (opponent->hp < 1) {
        reward += 10.0;
    } else if (learner->hp < 1) {
        reward -= 10.0;
    }

    int next_state = encode_state(learner);
    update_q(state, action_index, next_state, reward, alpha, gamma);

    if (opponent->hp < 1 || learner->hp < 1) {
        return 0;
    }
    return 1;
}