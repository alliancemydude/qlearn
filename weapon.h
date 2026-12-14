#ifndef WEAPON_H
#define WEAPON_H

#include "types.h"

extern struct Weapon weapon_table[MAX_WEAPONS];
extern int weapon_count;

int read_weapon(FILE *file, struct Weapon *weapon);
int load_all_weapons(const char *path);
int find_weapon(const char *name, struct Weapon *out);
int get_weapon_slot(const char *list, int slot, struct Weapon *out);

#endif