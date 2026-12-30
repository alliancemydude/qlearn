#ifndef CLASS_FEATURES_H
#define CLASS_FEATURES_H

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "types.h"
#include "util.h"

int sneak_attack(struct CharacterSheet *attacker, struct CharacterSheet *defender, struct CharacterSheet **combatants, int count, bool has_advantage, bool has_disadvantage);
int uncanny_dodge(struct CharacterSheet *defender, int damage);
void divine_smite(struct CharacterSheet *attacker, struct CharacterSheet *defender);
int radiant_strike(struct CharacterSheet *defender);

#endif