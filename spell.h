#ifndef SPELL_H
#define SPELL_H

#include <stdio.h>
#include <stdbool.h>
#include <stddef.h>
#include "types.h"

int find_spell(const char *name, struct Spell *out);
void cast_random_spell(struct CharacterSheet *attacker, struct CharacterSheet *defender, int action_type);
void cast_spell(struct CharacterSheet *attacker, struct CharacterSheet *defender, const struct Spell *spell);
bool can_cast_spells(struct CharacterSheet *attacker, int action_type);
int load_spells(const char *path, int (*reader)(FILE *, struct Spell *));
int load_all_spells(void);
int read_attack_spell(FILE *file, struct Spell *spell);
int read_buff_spell(FILE *file, struct Spell *spell);
int read_healing_spell(FILE *file, struct Spell *spell);

#endif