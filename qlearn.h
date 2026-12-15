#ifndef QLEARN_H
#define QLEARN_H

#include <stdio.h>
#include "types.h"

static const int ACTION_ORDERS[6];

extern double q_table[NUM_STATES][NUM_ACTIONS];

int initialize_q_table(void);
int pick_action(int state, double epsilon);
void update_q(int state, int action, int next_state, double reward, double alpha, double gamma);
int encode_state(const struct CharacterSheet *character);
int learner_turn(struct CharacterSheet *learner, struct CharacterSheet *opponent, double alpha, double gamma, double epsilon);

#endif