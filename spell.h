#ifndef SPELL_H
#define SPELL_H

#include <stdio.h>
#include <stdbool.h>
#include <stddef.h>
#include "types.h"

int find_spell(const char *name, struct Spell *out);
void cast_random_spell(struct CharacterSheet *attacker, struct CharacterSheet *defender, struct CharacterSheet *lowest_ally, int action_type, int count, struct CharacterSheet **combatants);
void cast_healing_spell(struct CharacterSheet *attacker, struct CharacterSheet *lowest_ally, const struct Spell *spell);
void cast_attack_spell(struct CharacterSheet *attacker, struct CharacterSheet *defender, const struct Spell *spell, int count, struct CharacterSheet **combatants);
bool can_cast_spells(const struct CharacterSheet *attacker, int action_type);
int load_spells(const char *path, int (*reader)(FILE *, struct Spell *));
int load_all_spells(void);
int read_attack_spell(FILE *file, struct Spell *spell);
int read_buff_spell(FILE *file, struct Spell *spell);
int read_healing_spell(FILE *file, struct Spell *spell);

#endif