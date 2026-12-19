#ifndef MOVEMENT_H
#define MOVEMENT_H

#include <stdlib.h>
#include "movement.h"
#include "util.h"
#include "types.h"
#include "qlearn.h"
#include "combat.h"

void clamp_position(struct CharacterSheet *sheet);
void move_toward(struct CharacterSheet *attacker, struct CharacterSheet *defender);
void move_away(struct CharacterSheet *attacker, struct CharacterSheet *defender);
void move(struct CharacterSheet *attacker, struct CharacterSheet *defender, struct QLearner *learner);
bool in_hitbox(struct CharacterSheet *mover, struct CharacterSheet *stationary);
void resolve_overlaps(struct CharacterSheet *mover, struct CharacterSheet *stationary);

#endif