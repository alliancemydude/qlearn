#ifndef TURN_H
#define TURN_H

#include <stdio.h>
#include <stdbool.h>
#include "util.h"
#include "types.h"
#include "qlearn.h"
#include "combat.h"
#include "movement.h"
#include "spell.h"
#include "weapon.h"

void execute_attack_slot_action(int action_id, struct CharacterSheet *attacker, struct CharacterSheet *defender, struct CharacterSheet *lowest_ally, struct QLearner *learner, struct CharacterSheet **combatants, int count);
void execute_bonus_action_slot_action(int action_id, struct CharacterSheet *attacker, struct CharacterSheet *defender, struct CharacterSheet *lowest_ally, struct QLearner *learner, struct CharacterSheet **combatants, int count);
void act(int actionorder, struct CharacterSheet *attacker, struct CharacterSheet *defender, struct CharacterSheet *lowest_ally, struct QLearner *learner, struct CharacterSheet **combatants, int count);
void action(struct CharacterSheet *attacker, struct CharacterSheet *defender, struct CharacterSheet *lowest_ally, struct QLearner *learner, struct CharacterSheet **combatants, int count);
void bonus_action(struct CharacterSheet *attacker, struct CharacterSheet *defender, struct CharacterSheet *lowest_ally, struct QLearner *learner, struct CharacterSheet **combatants, int count);
int choose_random_action(void);

#endif