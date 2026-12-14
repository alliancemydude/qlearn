#ifndef MOVEMENT_H
#define MOVEMENT_H

#include "types.h"

void clamp_position(struct CharacterSheet *sheet);
void move_toward(struct CharacterSheet *attacker, struct CharacterSheet *defender);
void move_away(struct CharacterSheet *attacker, struct CharacterSheet *defender);
void move(struct CharacterSheet *attacker, struct CharacterSheet *defender);

#endif