#ifndef QLEARN_H
#define QLEARN_H

#include <stdio.h>
#include "types.h"

static const int ACTION_ORDERS[6];

extern double q_table[NUM_STATES][NUM_ACTIONS];
extern double attack_q[NUM_ATTACK_STATES][NUM_ATTACK_ACTIONS];

void initialize_q_table(void);
void initialize_attack_q_table(void);
int pick_action(int state, double epsilon);
int pick_attack_action(int state, double epsilon);
void update_q(int state, int action, int next_state, double reward, double alpha, double gamma);
void update_attack_q(int state, int action, int next_state, double reward, double alpha, double gamma);
int encode_state(const struct CharacterSheet *me, const struct CharacterSheet *them);
int encode_attack_state(const struct CharacterSheet *me, const struct CharacterSheet *them);
int learner_turn(struct CharacterSheet *actor, struct CharacterSheet *target, double alpha, double gamma, double epsilon);
int hp_bucket(const struct CharacterSheet *character);
int dist_bucket(const struct CharacterSheet *a, const struct CharacterSheet *b);

#endif