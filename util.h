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
void third_weapon(const char *list, char *out, size_t out_size);
void end_of_turn(struct CharacterSheet *attacker, struct CharacterSheet *defender, int count, struct CharacterSheet **combatants);

int sign(int n);
int roll(int dice);
int ability_modifier(int score);
int spellcasting_modifier(const struct CharacterSheet *sheet);

int get_distance(const struct CharacterSheet *a, const struct CharacterSheet *b);
int point_in_cone(const struct CharacterSheet *origin, const struct CharacterSheet *point, double axis_x, double axis_y, double len, double half_angle_rad);

int ally_adjacent(struct CharacterSheet *enemy, struct CharacterSheet *actor, struct CharacterSheet **combatants, int combatant_count);
void sort_enemies_for_actor(struct CharacterSheet *actor, struct CharacterSheet **enemies, int enemy_count, struct CharacterSheet **combatants, int combatant_count);
struct CharacterSheet *get_target_by_action(struct CharacterSheet *actor, struct CharacterSheet **combatants, int combatant_count, int action);
struct CharacterSheet *find_nearest_enemy(struct CharacterSheet **combatants, int combatant_count, struct CharacterSheet *actor);
struct CharacterSheet *find_lowest_hp_enemy(struct CharacterSheet **combatants, int combatant_count, struct CharacterSheet *actor);
struct CharacterSheet *find_lowest_hp_ally(struct CharacterSheet **combatants, int combatant_count, struct CharacterSheet *actor);

void q_table_diagnostics_target(const char *name, const struct QLearner *learner);
void q_table_diagnostics_action_order(const char *name, const struct QLearner *learner);
void q_table_diagnostics_attack(const char *name, const struct QLearner *learner);
void q_table_diagnostics_bonus_action(const char *name, const struct QLearner *learner);
void q_table_diagnostics_move(const char *name, const struct QLearner *learner);
void q_table_diagnostics_action_attack_spell(const char *name, const struct QLearner *learner);
void q_table_diagnostics_bonus_action_attack_spell(const char *name, const struct QLearner *learner);
void q_table_diagnostics_action_healing_spell(const char *name, const struct QLearner *learner);
void q_table_diagnostics_bonus_action_healing_spell(const char *name, const struct QLearner *learner);
void q_table_diagnostics_action_buff_spell(const char *name, const struct QLearner *learner);
void q_table_diagnostics_bonus_action_buff_spell(const char *name, const struct QLearner *learner);

int count_list_items(const char *list);
int get_buff_bonus(const struct CharacterSheet *sheet, const char *stat);
int get_list_item(const char *list, int n, char *out, size_t out_size);

#endif