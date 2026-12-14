#ifndef SPELL_H
#define SPELL_H

#include <stdio.h>
#include <stdbool.h>
#include <stddef.h>
#include "types.h"

int find_spell(const char *name, struct Spell *out);
void cast_random_spell(struct CharacterSheet *attacker, struct CharacterSheet *defender);
void cast_spell(struct CharacterSheet *attacker, struct CharacterSheet *defender, const struct Spell *spell);
int get_list_item(const char *list, int n, char *out, size_t out_size);
int load_spells(const char *path, int (*reader)(FILE *, struct Spell *));
int load_all_spells(void);
int read_attack_spell(FILE *file, struct Spell *spell);
int read_buff_spell(FILE *file, struct Spell *spell);
int read_healing_spell(FILE *file, struct Spell *spell);

#endif