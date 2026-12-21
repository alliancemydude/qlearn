#ifndef MOVEMENT_H
#define MOVEMENT_H

#include <stdlib.h>
#include "util.h"
#include "types.h"
#include "qlearn.h"
#include "combat.h"

void clamp_position(struct CharacterSheet *sheet);
void move_toward(struct CharacterSheet *actor, struct CharacterSheet *defender, struct CharacterSheet **combatants, int count);
void move_away(struct CharacterSheet *actor, struct CharacterSheet *defender, struct CharacterSheet **combatants, int count);
void move_to_ally(struct CharacterSheet **combatants, int count, struct CharacterSheet *actor);
void move(struct CharacterSheet *actor, struct CharacterSheet *defender, struct QLearner *learner, struct CharacterSheet **combatants, int count);
bool in_hitbox(struct CharacterSheet *mover, struct CharacterSheet *stationary);
void resolve_overlaps(struct CharacterSheet *mover, struct CharacterSheet *stationary);

#endif