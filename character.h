#ifndef CHARACTER_H
#define CHARACTER_H

#include "types.h"

int read_character(FILE *file, struct CharacterSheet *sheet);
int make_character(const char *name, struct CharacterSheet *sheet);
void print_character_sheet(const struct CharacterSheet *sheet);

#endif