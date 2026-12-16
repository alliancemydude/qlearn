#include <stdio.h>
#include <stdlib.h>
#include "util.h"
#include "types.h"
#include "qlearn.h"

const int ACTION_ORDERS[6] = {123, 132, 213, 231, 312, 321};

// forward declaration
void act(int actionorder, struct CharacterSheet *attacker, struct CharacterSheet *defender, struct QLearner *learner);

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

int dist_bucket(const struct CharacterSheet *a, const struct CharacterSheet *b) {
    // get the distance between two targets and return the "value"
    int dist = get_distance(a, b);
    if (dist <= 5) {
        return 0; // melee range
    }
    if (dist <= 60) {
        return 1; // medium range
    }
    return 2; // far away
}

int pick_action(struct QLearner *l, int state, double epsilon) {
    // explore, pick uniformly at random
    double roll_val = (double)rand() / (double)RAND_MAX;
    if (roll_val < epsilon) {
        return rand() % NUM_ACTIONS;
    }

    // pick the action with the highest Q in this state
    int best = 0;
    for (int i = 1; i < NUM_ACTIONS; i++) {
        if (l->q_table[state][i] > l->q_table[state][best]) {
            best = i;
        }
    }
    return best;
}

int pick_attack_action(struct QLearner *l, int state, double epsilon) {
    // pick an attack action based on the highest value in a state
    double roll_val = (double)rand() / (double)RAND_MAX;
    if (roll_val < epsilon) {
        return rand() % NUM_ATTACK_ACTIONS;
    }
    int best = 0;
    for (int i = 1; i < NUM_ATTACK_ACTIONS; i++) {
        if (l->attack_q[state][i] > l->attack_q[state][best]) {
            best = i;
        }
    }
    return best;
}

int pick_move_action(struct QLearner *l, int state, double epsilon) {
    // pick a move action based on the highest value in a state
    double roll_val = (double)rand() / (double)RAND_MAX;
    if (roll_val < epsilon) {
        return rand() % NUM_MOVE_ACTIONS;
    }
    int best = 0;
    for (int i = 1; i < NUM_MOVE_ACTIONS; i++) {
        if (l->move_q[state][i] > l->move_q[state][best]) {
            best = i;
        }
    }
    return best;
}

void initialize_q_table(struct QLearner *l) {
    for (int i = 0; i < NUM_STATES; i++) {
        for (int j = 0; j < NUM_ACTIONS; j++) {
            l->q_table[i][j] = 0.0;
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

void initialize_move_q_table(struct QLearner *l) {
    for (int i = 0; i < NUM_MOVE_STATES; i++) {
        for (int j = 0; j < NUM_MOVE_ACTIONS; j++) {
            l->move_q[i][j] = 0.0;
        }
    }
}

void update_q(struct QLearner *l, int state, int action, int next_state, double reward, double alpha, double gamma) {
    if (l->frozen) {
        return;
    }
    double max_next = l->q_table[next_state][0];
    for (int i = 1; i < NUM_ACTIONS; i++) {
        if (l->q_table[next_state][i] > max_next) {
            max_next = l->q_table[next_state][i];
        }
    }
    double target = reward + gamma * max_next;
    l->q_table[state][action] += alpha * (target - l->q_table[state][action]);
}

void update_attack_q(struct QLearner *l, int state, int action, int next_state, double reward, double alpha, double gamma) {
    if (l->frozen) {
        return;
    }
    double max_next = l->attack_q[next_state][0];
    for (int i = 1; i < NUM_ATTACK_ACTIONS; i++) {
        if (l->attack_q[next_state][i] > max_next) {
            max_next = l->attack_q[next_state][i];
        }
    }
    double target = reward + gamma * max_next;
    l->attack_q[state][action] += alpha * (target - l->attack_q[state][action]);
}

void update_move_q(struct QLearner *l, int state, int action, int next_state, double reward, double alpha, double gamma) {
    if (l->frozen) {
        return;
    }
    double max_next = l->move_q[next_state][0];
    for (int i = 1; i < NUM_MOVE_ACTIONS; i++) {
        if (l->move_q[next_state][i] > max_next) {
            max_next = l->move_q[next_state][i];
        }
    }
    double target = reward + gamma * max_next;
    l->move_q[state][action] += alpha * (target - l->move_q[state][action]);
}

int encode_state(const struct CharacterSheet *me, const struct CharacterSheet *them) {
    // calculate the state to be encoded in a cell based on hp
    int my_bucket = hp_bucket(me);
    int their_bucket = hp_bucket(them);
    return my_bucket * 3 + their_bucket; // 0-8
}

int encode_attack_state(const struct CharacterSheet *me, const struct CharacterSheet *them) {
    // calculate the state to be encoded in a cell based on hp and distance
    int my_hp = hp_bucket(me);
    int their_hp = hp_bucket(them);
    int dist = dist_bucket(me, them);
    return my_hp * 9 + their_hp * 3 + dist;
}

int encode_move_state(const struct CharacterSheet *me, const struct CharacterSheet *them) {
    // calculate the state to be encoded in a cell based on hp and distance
    int my_hp = hp_bucket(me);
    int their_hp = hp_bucket(them);
    int dist = dist_bucket(me, them);
    return my_hp * 9 + their_hp * 3 + dist;
}

int learner_turn(struct QLearner *l, struct CharacterSheet *actor, struct CharacterSheet *target, double alpha, double gamma, double epsilon) {
    int state = encode_state(actor, target);
    int action_index = pick_action(l, state, epsilon);

    int hp_before_me = actor->hp;
    int hp_before_them = target->hp;

    act(ACTION_ORDERS[action_index], actor, target, l);

    double reward = (double)(hp_before_them - target->hp) - (double)(hp_before_me - actor->hp);

    if (target->hp < 1) {
        reward += 10.0;
    } else if (actor->hp < 1) {
        reward -= 10.0;
    }

    int next_state = encode_state(actor, target);
    update_q(l, state, action_index, next_state, reward, alpha, gamma);

    if (target->hp < 1 || actor->hp < 1) {
        return 0;
    }
    return 1;
}