#ifndef TURN_H
#define TURN_H

#include <stdio.h>
#include <stdbool.h>
#include "turn.h"
#include "util.h"
#include "types.h"
#include "qlearn.h"
#include "combat.h"
#include "movement.h"
#include "spell.h"

void execute_attack_slot_action(int action_id, struct CharacterSheet *attacker, struct CharacterSheet *defender);
void act(int actionorder, struct CharacterSheet *attacker, struct CharacterSheet *defender, struct QLearner *learner);
int choose_action();

#endif