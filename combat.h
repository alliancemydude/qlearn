#ifndef COMBAT_H
#define COMBAT_H

#include "types.h"

int attack_ability_modifier(const struct CharacterSheet *attacker, const struct Weapon *w);
int deal_damage(struct CharacterSheet *attacker, struct CharacterSheet *defender, const struct Weapon *w, int d20, bool off_hand, int count, struct CharacterSheet **combatants, bool has_advantage, bool has_disadvantage);
void attack_with_weapon(struct CharacterSheet *attacker, struct CharacterSheet *defender, const struct Weapon *w, bool off_hand, int count, struct CharacterSheet **combatants);
void attack(struct CharacterSheet *attacker, struct CharacterSheet *defender, int count, struct CharacterSheet **combatants);
void check_reaction_damaged(struct CharacterSheet *attacker, struct CharacterSheet *defender, int count, struct CharacterSheet **combatants);

#endif