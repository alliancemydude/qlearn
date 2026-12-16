#ifndef QLEARN_H
#define QLEARN_H

#include <stdio.h>
#include "types.h"

struct QLearner {
    double q_table[NUM_STATES][NUM_ACTIONS];
    double attack_q[NUM_ATTACK_STATES][NUM_ATTACK_ACTIONS];
    double move_q[NUM_MOVE_STATES][NUM_MOVE_ACTIONS];
    bool frozen;   // when true, no updates
};

extern const int ACTION_ORDERS[6];

void initialize_q_table(struct QLearner *l);
void initialize_attack_q_table(struct QLearner *l);
void initialize_move_q_table(struct QLearner *l);
int pick_action(struct QLearner *l, int state, double epsilon);
int pick_attack_action(struct QLearner *l, int state, double epsilon);
int pick_move_action(struct QLearner *l, int state, double epsilon);
void update_q(struct QLearner *l, int state, int action, int next_state, double reward, double alpha, double gamma);
void update_attack_q(struct QLearner *l, int state, int action, int next_state, double reward, double alpha, double gamma);
void update_move_q(struct QLearner *l, int state, int action, int next_state, double reward, double alpha, double gamma);
int encode_state(const struct CharacterSheet *me, const struct CharacterSheet *them);
int encode_attack_state(const struct CharacterSheet *me, const struct CharacterSheet *them);
int encode_move_state(const struct CharacterSheet *me, const struct CharacterSheet *them);
int learner_turn(struct QLearner *l, struct CharacterSheet *actor, struct CharacterSheet *target, double alpha, double gamma, double epsilon);
int hp_bucket(const struct CharacterSheet *character);
int dist_bucket(const struct CharacterSheet *a, const struct CharacterSheet *b);

#endif