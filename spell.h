#ifndef SPELL_H
#define SPELL_H

#include <stdio.h>
#include <stdbool.h>
#include <stddef.h>

int find_spell(const char *name, struct Spell *out);
int load_spells(const char *path, int (*reader)(FILE *, struct Spell *));
int load_all_spells(void);
int read_attack_spell(FILE *file, struct Spell *spell);
int read_buff_spell(FILE *file, struct Spell *spell);
int read_healing_spell(FILE *file, struct Spell *spell);