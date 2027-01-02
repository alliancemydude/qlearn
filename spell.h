#ifndef SPELL_H
#define SPELL_H

#include <stdio.h>
#include <stdbool.h>
#include <stddef.h>
#include <math.h>
#include "types.h"
#include "util.h"

bool can_cast_spells_of_type(const struct CharacterSheet *attacker, int casting_time, int spell_type);

int find_spell(const char *name, struct Spell *out);

void cast_learned_attack_spell(struct CharacterSheet *attacker, struct CharacterSheet *defender, int action_type, struct QLearner *learner, int count, struct CharacterSheet **combatants);
void cast_learned_heal_spell(struct CharacterSheet *attacker, struct CharacterSheet *lowest_ally, int action_type, struct QLearner *learner, int count, struct CharacterSheet **combatants);
void cast_learned_buff_spell(struct CharacterSheet *attacker, struct CharacterSheet *lowest_ally, int action_type, struct QLearner *learner, int count, struct CharacterSheet **combatants);

void cast_random_spell(struct CharacterSheet *attacker, struct CharacterSheet *defender, struct CharacterSheet *lowest_ally, int action_type, int count, struct CharacterSheet **combatants);

void cast_healing_spell(struct CharacterSheet *attacker, struct CharacterSheet *lowest_ally, const struct Spell *spell, int count, struct CharacterSheet **combatants);
void cast_attack_spell(struct CharacterSheet *attacker, struct CharacterSheet *defender, const struct Spell *spell, int count, struct CharacterSheet **combatants);
void cast_buff_spell(struct CharacterSheet *attacker, struct CharacterSheet *lowest_ally, const struct Spell *spell, int count, struct CharacterSheet **combatants);

int spell_id_of(const char *name);
void get_valid_spell_ids(const struct CharacterSheet *attacker, const struct CharacterSheet *defender, int spell_type, int casting_time, int *valid_ids, int *num_valid);
bool can_cast_spells(const struct CharacterSheet *attacker, int action_type);

void concentration_check(struct CharacterSheet *defender, int count, struct CharacterSheet **combatants, int damage);
void end_concentration(struct CharacterSheet *caster, struct CharacterSheet **combatants, int count);

int load_spells(const char *path, int (*reader)(FILE *, struct Spell *));
int load_all_spells(void);

char *trim(char *s);
int read_spell(FILE *file, struct Spell *spell, const char **recognized);
int read_attack_spell(FILE *file, struct Spell *spell);
int read_buff_spell(FILE *file, struct Spell *spell);
int read_healing_spell(FILE *file, struct Spell *spell);

#endif