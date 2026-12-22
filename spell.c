#include <stdio.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include "spell.h"
#include "util.h"
#include "types.h"
#include "combat.h"

struct Spell spell_table[MAX_SPELLS];
int spell_count = 0;

int find_spell(const char *name, struct Spell *out) {
    for (int i = 0; i < spell_count; i++) {
        if (strcmp(spell_table[i].name, name) == 0) {
            *out = spell_table[i];
            return 1;
        }
    }
    return 0;
}

bool can_cast_spells(const struct CharacterSheet *attacker, int casting_time) {
    int total = count_list_items(attacker->spells);
    int castable_count = 0;

    for (int i = 0; i < total; i++) {
        char spell_name[MAX_NAME_LEN];
        get_list_item(attacker->spells, i, spell_name, sizeof(spell_name));
        struct Spell spell;
        if (!find_spell(spell_name, &spell)) continue;

        if ((spell.level == 0 || attacker->spell_slots[spell.level] > 0)
            && spell.casting_time == casting_time) {
            castable_count++;
        }
    }
    return castable_count > 0;
}

void cast_random_spell(struct CharacterSheet *attacker, struct CharacterSheet *defender, struct CharacterSheet *lowest_ally, int action_type, int count,
    struct CharacterSheet **combatants) {
    int total = count_list_items(attacker->spells);

    // Build a list of castable spells
    char castable[MAX_SPELLS][MAX_NAME_LEN];
    int castable_count = 0;

    // find available spells
    for (int i = 0; i < total; i++) {
        char spell_name[MAX_NAME_LEN];
        get_list_item(attacker->spells, i, spell_name, sizeof(spell_name));
        struct Spell spell;
        if (!find_spell(spell_name, &spell)) {
            continue;
        }

        // Cantrips are always castable, leveled spells need a slot at their level.
        if ((spell.level == 0 || attacker->spell_slots[spell.level] > 0) && spell.casting_time == action_type) {
            safe_copy(castable[castable_count], MAX_NAME_LEN, spell_name);
            castable_count++;
        }
    }

    if (castable_count == 0) {
        if (verbose_mode) {
            if (action_type == 1) {
                printf("%s has no castable action spells (in cast_random_spell)\n", attacker->name);
            } else if (action_type == 2) {
                printf("%s has no castable bonus action spells (in cast_random_spell)\n", attacker->name);
            } else {
                printf("Somehow action_type is not valid for a spell\n");
            }
        }
        return;
    }

    int pick = roll(castable_count) - 1;
    struct Spell spell;
    if (!find_spell(castable[pick], &spell)) {
        return;
    }
    if (spell.type == SPELL_ATTACK) {
        cast_attack_spell(attacker, defender, &spell, count, combatants);
    } else if (spell.type == SPELL_HEALING) {
        cast_healing_spell(attacker, lowest_ally, &spell);
    }
    // add buff spells later
    
}

void cast_healing_spell(struct CharacterSheet *attacker, struct CharacterSheet *lowest_ally, const struct Spell *spell) {
    if (lowest_ally == NULL) {
        return;
    }
    
    // leveled spells need a slot at their level
    if (spell->level > 0 && attacker->spell_slots[spell->level] <= 0) {
        if (verbose_mode) {
            printf("%s has no level %d spell slots for %s\n", attacker->name, spell->level, spell->name);
        }
        return;
    }

    // calculate distance and available spells
    int dist = get_distance(attacker, lowest_ally);
    int effective_range = spell->range;
    if (spell->range == -1) {
        effective_range = DEFAULT_MELEE_RANGE;
    } else if (effective_range == 0) {
        effective_range = DEFAULT_MAP_SIZE;
    }

    if (dist > effective_range) {
        if (verbose_mode) {
            printf("%s is out of range of a healing spell (%d ft > %d ft)\n", attacker->name, dist, effective_range);
        }
        return;
    }

    // remove a spell slot
    if (spell->level > 0) {
        attacker->spell_slots[spell->level]--;
    }

    if (verbose_mode) {
        printf("%s casts %s at %s\n", attacker->name, spell->name, lowest_ally->name);
    }

    // heal the ally for the amount
    for (int i = 0; i < spell->healing_die_num; i++) {
        int die_type = spell->healing_die_type;
        lowest_ally->hp += roll(die_type);
    }
    lowest_ally->hp += spell->healing_bonus;
    // prevent healing overflow
    if (lowest_ally->hp > lowest_ally->max_hp) {
        lowest_ally->hp = lowest_ally->max_hp;
    }

    // set concentration
    if (spell->concentration > 0) {
        attacker->concentrating = true;
        attacker->concentration_turns_remaining = spell->concentration;
        strcpy(attacker->concentrating_on, spell->name);
    }
}

void cast_attack_spell(struct CharacterSheet *attacker, struct CharacterSheet *defender, const struct Spell *spell, int count, 
    struct CharacterSheet **combatants) {
    if (verbose_mode) {
        if (strcmp(attacker->name, defender->name) == 0) {
            printf("WARNING: CASTING SPELL AT SELF\n");
        }
    }
    // stop if the defender is dead
    if (defender->hp < 1) {
        return;
    }

    // leveled spells need a slot at their level
    if (spell->level > 0 && attacker->spell_slots[spell->level] <= 0) {
        if (verbose_mode) {
            printf("%s has no level %d spell slots for %s\n", attacker->name, spell->level, spell->name);
        }
        return;
    }

    // calculate distance and available spells
    int dist = get_distance(attacker, defender);
    int effective_range = spell->range;
    if (spell->range == -1) {
        effective_range = DEFAULT_MELEE_RANGE;
    } else if (effective_range == 0) {
        effective_range = DEFAULT_MAP_SIZE;
    }

    if (dist > effective_range) {
        if (verbose_mode) {
            printf("%s is out of range of an attack spell (%d ft > %d ft)\n", attacker->name, dist, effective_range);
        }
        return;
    }

    // remove a spell slot
    if (spell->level > 0) {
        attacker->spell_slots[spell->level]--;
    }

    if (verbose_mode) {
        printf("ACTION: %s casts %s at %s\n", attacker->name, spell->name, defender->name);
    }

    // count spell as casted
    attacker->num_spell_attacks++;

    int spell_mod = spellcasting_modifier(attacker);

    // make attack roll/save
    int damage = 0;
    if (spell->requires_attack_roll) {
        for (int j = 0; j < spell->num_attacks; j++) {
            // make an attack roll
            int d20 = roll(20);
            int attack_roll = d20 + spell_mod + attacker->proficiency_bonus;
            if (attack_roll < defender->ac + defender->ac_bonus) {
                if (verbose_mode) {
                    printf("  %s attack roll: %d vs AC %d — MISS\n", spell->name, attack_roll, defender->ac);
                }
                return;
            }

            // increase damage die num, only for cantrips
            int damage_die_num = spell->damage_die_num;
            if (spell->level == 0) {
                if (attacker->level > 16) {
                    damage_die_num = 4;
                } else if (attacker->level > 10) {
                    damage_die_num = 3;
                } else if (attacker->level > 4) {
                    damage_die_num = 2;
                }
            }

            // deal damage
            for (int i = 0; i < damage_die_num; i++) {
                damage += roll(spell->damage_die_type);
            }
            // crits for nat 20s
            if (d20 == 20) {
                for (int i = 0; i < damage_die_num; i++) {
                    damage += roll(spell->damage_die_type);
                }
            }
        }
        
    } else {
        // save spell
        int save_dc = 8 + spell_mod + attacker->proficiency_bonus;

        // determine creatures in range of the spell (for now, only circles)
        struct CharacterSheet *in_spell[MAX_COMBATANTS];
        int adjacent_count = 0;
        for (int i = 0; i < count; i++) {
            if (combatants[i]->hp < 1) {
                continue;
            }
            if (get_distance(defender, combatants[i]) <= spell->damage_radius) {
                in_spell[adjacent_count++] = combatants[i];
            }
        }

        // get all creatures making the save
        for (int i = 0; i < adjacent_count; i++) {
            struct CharacterSheet *enemy = in_spell[i];
            int save_bonus = save_bonus_for_ability(enemy, spell->save_ability);
            int save_roll = roll(20) + save_bonus;

            // determine if saved or not
            bool saved = (save_roll >= save_dc);

            // increase damage die num if applicable
            int damage_die_num = spell->damage_die_num;
            if (spell->level == 0) {
                if (attacker->level > 16) {
                    damage_die_num = 4;
                } else if (attacker->level > 10) {
                    damage_die_num = 3;
                } else if (attacker->level > 4) {
                    damage_die_num = 2;
                }
            }

            // calculate damage
            for (int i = 0; i < damage_die_num; i++) {
                damage += roll(spell->damage_die_type);
            }

            // half for saves
            if (saved) {
                if (spell->half_on_save == 1) {
                    // deal half damage on a save
                    damage = damage / 2;

                    if (strcmp(enemy->class, "rogue") == 0 && enemy->level > 6 && strcmp(spell->save_ability, "dexterity") == 0) {
                        // rogues above level 6 take no damage from saved dex attacks
                        damage = 0;
                    }
                } else {
                    damage = 0;
                }
            }

            // handle resistance/immunity
            if (list_contains(enemy->immunities, spell->damage_type)) {
                damage = 0;
            } else if (list_contains(enemy->resistances, spell->damage_type)) {
                damage = damage / 2;
            }

            attacker->num_spell_hits++;

            // set concentration
            if (spell->concentration > 0) {
                attacker->concentrating = true;
                attacker->concentration_turns_remaining = spell->concentration;
                strcpy(attacker->concentrating_on, spell->name);
            }

            enemy->hp -= damage;
            check_reaction_damaged(attacker, enemy, count, combatants);

            if (verbose_mode && damage > 0) {
                printf("%s was hit by %s's %s for %d %s damage\n", enemy->name, attacker->name, spell->name, damage, spell->damage_type);
            }
        }
    }

    
}

int load_spells(const char *path, int (*reader)(FILE *, struct Spell *)) {
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        printf("Error opening %s\n", path);
        return 0;
    }

    while (spell_count < MAX_SPELLS &&
           reader(file, &spell_table[spell_count])) {
        spell_count++;
    }

    fclose(file);
    return 1;
}

int load_all_spells(void) {
    spell_count = 0;
    if (!load_spells("spells_attack.txt", read_attack_spell)) {
        return 0;
    }
    if (!load_spells("spells_buffs.txt", read_buff_spell)) {
        return 0;
    }
    if (!load_spells("spells_healing.txt", read_healing_spell)) {
        return 0;
    }
    return 1;
}

int read_attack_spell(FILE *file, struct Spell *spell) {
    char line[READ_BUFFER_SIZE];

    // Skip blank lines
    if (!read_line(file, line, sizeof(line))) return 0;
    while (line[0] == '\0') {
        if (!read_line(file, line, sizeof(line))) return 0;
    }
    safe_copy(spell->name, sizeof(spell->name), line);

    if (!read_int_field(file, &spell->type)) {
        return 0;
    }
    if (!read_int_field(file, &spell->level)) {
        return 0;
    }
    if (!read_int_field(file, &spell->casting_time)) {
        return 0;
    }
    if (!read_int_field(file, &spell->range)) {
        return 0;
    }
    if (!read_int_field(file, &spell->num_attacks)) {
        return 0;
    }
    if (!read_int_field(file, &spell->damage_die_num)) {
        return 0;
    }
    if (!read_int_field(file, &spell->damage_die_type)) {
        return 0;
    }
    if (!read_string_field(file, spell->damage_type, sizeof(spell->damage_type))) {
        return 0;
    }
    if (!read_int_field(file, &spell->requires_attack_roll)) {
        return 0;
    }
    if (!read_string_field(file, spell->save_ability, sizeof(spell->save_ability))) {
        return 0;
    }
    if (!read_int_field(file, &spell->half_on_save)) {
        return 0;
    }
    if (!read_int_field(file, &spell->spell_duration)) {
        return 0;
    }
    if (!read_int_field(file, &spell->damage_radius)) {
        return 0;
    }
    if (!read_int_field(file, &spell->concentration)) {
        return 0;
    }
    if (!read_int_field(file, &spell->reaction_trigger)) {
        return 0;
    }

    return 1;
}

int read_buff_spell(FILE *file, struct Spell *spell) {
    char line[READ_BUFFER_SIZE];

    // Skip blank lines
    if (!read_line(file, line, sizeof(line))) return 0;
    while (line[0] == '\0') {
        if (!read_line(file, line, sizeof(line))) return 0;
    }
    safe_copy(spell->name, sizeof(spell->name), line);

    if (!read_int_field(file, &spell->type)) {
        return 0;
    }
    if (!read_int_field(file, &spell->level)) {
        return 0;
    }
    if (!read_int_field(file, &spell->casting_time)) {
        return 0;
    }
    if (!read_int_field(file, &spell->range)) {
        return 0;
    }
    if (!read_string_field(file, spell->buff_stat, sizeof(spell->buff_stat))) {
        return 0;
    }
    if (!read_int_field(file, &spell->buff_amount)) {
        return 0;
    }
    if (!read_int_field(file, &spell->spell_duration)) {
        return 0;
    }
    if (!read_int_field(file, &spell->concentration)) {
        return 0;
    }
    if (!read_int_field(file, &spell->reaction_trigger)) {
        return 0;
    }

    return 1;
}

int read_healing_spell(FILE *file, struct Spell *spell) {
    char line[READ_BUFFER_SIZE];

    // Skip blank lines
    if (!read_line(file, line, sizeof(line))) return 0;
    while (line[0] == '\0') {
        if (!read_line(file, line, sizeof(line))) return 0;
    }
    safe_copy(spell->name, sizeof(spell->name), line);

    if (!read_int_field(file, &spell->type)) {
        return 0;
    }
    if (!read_int_field(file, &spell->level)) {
        return 0;
    }
    if (!read_int_field(file, &spell->casting_time)) {
        return 0;
    }
    if (!read_int_field(file, &spell->range)) {
        return 0;
    }
    if (!read_int_field(file, &spell->healing_die_num)) {
        return 0;
    }
    if (!read_int_field(file, &spell->healing_die_type)) {
        return 0;
    }
    if (!read_int_field(file, &spell->healing_bonus)) {
        return 0;
    }
    if (!read_int_field(file, &spell->spell_duration)) {
        return 0;
    }
    if (!read_int_field(file, &spell->concentration)) {
        return 0;
    }
    if (!read_int_field(file, &spell->reaction_trigger)) {
        return 0;
    }

    return 1;
}