#include <stdio.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include "spell.h"
#include "util.h"
#include "types.h"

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

void cast_random_spell(struct CharacterSheet *attacker, struct CharacterSheet *defender) {
    int count = 0;
    char temp[MAX_NAME_LEN];
    while (get_list_item(attacker->spells, count, temp, sizeof(temp))) {
        count++;
    }
    (void)temp;
    if (count == 0) {
        if (verbose_mode) {
            printf("%s has no spells\n", attacker->name);
        }
        return;
    }

    // Pick a random spell
    int pick = roll(count) - 1;
    char spell_name[MAX_NAME_LEN] = {0};
    get_list_item(attacker->spells, pick, spell_name, sizeof(spell_name));

    // Find the spell
    struct Spell spell;
    if (!find_spell(spell_name, &spell)) {
        if (verbose_mode) {
            printf("%s tried to cast '%s' but it wasn't found\n", attacker->name, spell_name);
        }
        return;
    }
    cast_spell(attacker, defender, &spell);
}

void cast_spell(struct CharacterSheet *attacker, struct CharacterSheet *defender, const struct Spell *spell) {
    if (verbose_mode) {
        printf("%s begins casting %s at %s\n", attacker->name, spell->name, defender->name);
    }
    // actually cast spells someday
}

int get_list_item(const char *list, int n, char *out, size_t out_size) {
    // gets the nth item, returns 0 if not enough items
    for (int i = 0; i <= n; i++) {
        while (*list == ' ' || *list == '\t') {
            list++;
        }
        if (*list == '\0' || strcmp(list, "none") == 0) {
            return 0;
        }

        size_t j = 0;
        while (j < out_size - 1 && list[j] != '\0' && list[j] != ',') {
            out[j] = list[j];
            j++;
        }
        while (j > 0 && (out[j - 1] == ' ' || out[j - 1] == '\t')) {
            j--;
        }
        out[j] = '\0';

        if (i == n) {
            return 1;
        }

        // Advance past the comma
        while (*list && *list != ',') {
            list++;
        }
        if (*list == ',') {
            list++;
        }
    }
    return 0;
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
    if (!read_int_field(file, &spell->concentration)) {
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

    return 1;
}