#ifndef UTIL_H
#define UTIL_H

#include <stdio.h>
#include <stdbool.h>
#include <stddef.h>
#include <math.h>
#include "types.h"
#include "movement.h"
#include "spell.h"

extern bool verbose_mode;
extern bool debug_mode;

int safe_copy(char *dst, size_t dst_size, const char *src);
int save_bonus_for_ability(const struct CharacterSheet *sheet, const char *ability);
int read_line(FILE *file, char *buffer, size_t size);
int read_int_field(FILE *file, int *out);
int read_int_list(FILE *file, int *out, int count);
int read_string_field(FILE *file, char *out, size_t out_size);

bool list_contains(const char *list, const char *item);
void first_weapon(const char *list, char *out, size_t out_size);
void second_weapon(const char *list, char *out, size_t out_size);

int sign(int n);
int roll(int dice);
int ability_modifier(int score);
int spellcasting_modifier(const struct CharacterSheet *sheet);

int get_distance(const struct CharacterSheet *a, const struct CharacterSheet *b);
int point_in_cone(const struct CharacterSheet *origin, const struct CharacterSheet *point, double axis_x, double axis_y, double len, double half_angle_rad);

struct CharacterSheet *get_target_by_action(struct CharacterSheet *actor, struct CharacterSheet **combatants, int combatant_count, int action);
struct CharacterSheet *find_nearest_enemy(struct CharacterSheet **combatants, int combatant_count, struct CharacterSheet *actor);
struct CharacterSheet *find_lowest_hp_enemy(struct CharacterSheet **combatants, int combatant_count, struct CharacterSheet *actor);
struct CharacterSheet *find_lowest_hp_ally(struct CharacterSheet **combatants, int combatant_count, struct CharacterSheet *actor);

int count_list_items(const char *list);
int get_buff_bonus(const struct CharacterSheet *sheet, const char *stat);
int get_list_item(const char *list, int n, char *out, size_t out_size);

#endif