#include "util.h"
#include "combat.h"
#include "movement.h"
#include "spell.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

int safe_copy(char *dst, size_t dst_size, const char *src) {
    if (dst_size == 0) {
        return 0;
    }
    size_t i = 0;
    while (i + 1 < dst_size && src[i] != '\0') {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
    return src[i] == '\0';
}

int save_bonus_for_ability(const struct CharacterSheet *sheet, const char *ability) {
    if (strcmp(ability, "strength") == 0)
        return ability_modifier(sheet->strength);
    if (strcmp(ability, "dexterity") == 0)
        return ability_modifier(sheet->dexterity);
    if (strcmp(ability, "constitution") == 0)
        return ability_modifier(sheet->constitution);
    if (strcmp(ability, "intelligence") == 0)
        return ability_modifier(sheet->intelligence);
    if (strcmp(ability, "wisdom") == 0)
        return ability_modifier(sheet->wisdom);
    if (strcmp(ability, "charisma") == 0)
        return ability_modifier(sheet->charisma);
    return 0;
}

int read_line(FILE *file, char *buffer, size_t size) {
    // Return false if at the end of the file or error
    if (fgets(buffer, size, file) == NULL) {
        return 0;
    }

    // Strip end of line and windows \r
    size_t len = strlen(buffer);
    while (len > 0 && (buffer[len - 1] == '\n' || buffer[len - 1] == '\r')) {
        buffer[len - 1] = '\0';
        len--;
    }

    return 1;
}

int read_int_field(FILE *file, int *out) {
    char line[READ_BUFFER_SIZE];
    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    *out = atoi(line);
    return 1;
}

int read_int_list(FILE *file, int *out, int count) {
    char line[READ_BUFFER_SIZE];
    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }

    const char *p = line;
    for (int i = 0; i < count; i++) {
        while (*p == ' ' || *p == '\t' || *p == ',') {
            p++;
        }
        if (*p == '\0') {
            for (int j = i; j < count; j++) {
                out[j] = 0;
            }
            return 1;
        }
        out[i] = atoi(p);
        while (*p && *p != ',') {
            p++;
        }
    }
    return 1;
}

int read_string_field(FILE *file, char *out, size_t out_size) {
    char line[READ_BUFFER_SIZE];
    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    if (!safe_copy(out, out_size, line)) {
        printf("Warning: field truncated (source too long)\n");
    }
    return 1;
}

bool list_contains(const char *list, const char *item) {
    if (list[0] == '\0' || strcmp(list, "none") == 0) {
        return false;
    }

    size_t item_len = strlen(item);
    const char *p = list;

    while (*p) {
        while (*p == ' ' || *p == ',' || *p == '\t') p++;
        if (*p == '\0') {
            break;
        }

        const char *start = p;
        while (*p && *p != ',' && *p != ' ') {
            p++;
        }
        size_t token_len = p - start;

        if (token_len == item_len && strncmp(start, item, token_len) == 0) {
            return true;
        }
    }
    return false;
}

void first_weapon(const char *list, char *out, size_t out_size) {
    while (*list == ' ' || *list == '\t') list++;

    size_t i = 0;
    while (i < out_size - 1 && list[i] != '\0' && list[i] != ',') {
        out[i] = list[i];
        i++;
    }
    while (i > 0 && (out[i - 1] == ' ' || out[i - 1] == '\t')) i--;

    out[i] = '\0';
}

void second_weapon(const char *list, char *out, size_t out_size) {
    // Skip the first item
    while (*list && *list != ',') {
        list++;
    }
    if (*list == ',') {
        list++;
    }

    while (*list == ' ' || *list == '\t') {
        list++;
    }

    size_t i = 0;
    while (i < out_size - 1 && list[i] != '\0' && list[i] != ',') {
        out[i] = list[i];
        i++;
    }
    while (i > 0 && (out[i - 1] == ' ' || out[i - 1] == '\t')) {
        i--;
    }

    out[i] = '\0';
}

int sign(int n) {
    if (n > 0) {
        return 1;
    }
    if (n < 0) {
        return -1;
    }
    return 0;
}

int roll(int dice) {
    return 1 + (rand() % dice);
}

int ability_modifier(int score) {
    int diff = score - 10;
    if (diff >= 0) {
        return diff / 2;
    }
    return (diff - 1) / 2;
}

int spellcasting_modifier(const struct CharacterSheet *sheet) {
    if (strcmp(sheet->spellcasting_ability, "intelligence") == 0) {
        return ability_modifier(sheet->intelligence);
    }
    if (strcmp(sheet->spellcasting_ability, "wisdom") == 0) {
        return ability_modifier(sheet->wisdom);
    }
    if (strcmp(sheet->spellcasting_ability, "charisma") == 0) {
        return ability_modifier(sheet->charisma);
    }
    if (strcmp(sheet->spellcasting_ability, "none") == 0) {
        return ability_modifier(10);
    }
    return 0;
}

int get_distance(const struct CharacterSheet *a, const struct CharacterSheet *b) {
    int abs_dx = abs(b->x - a->x);
    int abs_dy = abs(b->y - a->y);
    if (abs_dx > abs_dy) {
        return abs_dx;
    }
    return abs_dy;
}

int point_in_cone(const struct CharacterSheet *origin, const struct CharacterSheet *point, double axis_x, double axis_y, 
    double len, double half_angle_rad) {

    double px = (double)(point->x - origin->x);
    double py = (double)(point->y - origin->y);
    double dist = sqrt(px * px + py * py);

    if (dist > len) {
        return 0;
    }

    if (dist < 1e-6) {
        return 1;   // at the apex, so always inside
    }
    // dot product of (point-origin)
    double dot = (px * axis_x + py * axis_y) / dist;

    // dot = cos(angle between them); we want angle <= half_angle
    bool angle = dot >= cos(half_angle_rad);
    return angle;
}

struct CharacterSheet *get_target_by_action(struct CharacterSheet *actor, struct CharacterSheet **combatants, int combatant_count, int action) {
    struct CharacterSheet *enemies[MAX_COMBATANTS];
    int enemy_count = 0;

    // Collect living enemies only
    for (int i = 0; i < combatant_count; i++) {
        if (combatants[i]->team != actor->team && combatants[i]->hp > 0) {
            enemies[enemy_count++] = combatants[i];
        }
    }

    if (enemy_count == 0) {
        return NULL;
    }

    // Sort by HP, matching encode_target_state()
    for (int i = 0; i < enemy_count - 1; i++) {
        for (int j = 0; j < enemy_count - 1 - i; j++) {
            if (enemies[j]->hp > enemies[j + 1]->hp) {
                struct CharacterSheet *temp = enemies[j];
                enemies[j] = enemies[j + 1];
                enemies[j + 1] = temp;
            }
        }
    }

    // Clamp action if fewer enemies remain
    if (action >= enemy_count) {
        action = enemy_count - 1;
    }

    return enemies[action];
}

struct CharacterSheet *find_nearest_enemy(struct CharacterSheet **combatants, int combatant_count, struct CharacterSheet *actor) {
    struct CharacterSheet *nearest = NULL;
    int closest_distance = 1000000;

    for (int i = 0; i < combatant_count; i++) {
        if (combatants[i]->team == actor->team) {
            continue;
        }
        if (combatants[i]->hp < 1) {
            continue;
        }
        // update closest value
        if (nearest == NULL || get_distance(actor, combatants[i]) < closest_distance) {
            nearest = combatants[i];
            closest_distance = get_distance(actor, combatants[i]);
        }
    }
    return nearest;
}

struct CharacterSheet *find_lowest_hp_enemy(struct CharacterSheet **combatants, int combatant_count, struct CharacterSheet *actor) {
    struct CharacterSheet *lowest = NULL;
    int lowest_hp = 1000000;

    for (int i = 0; i < combatant_count; i++) {
        if (combatants[i]->team == actor->team) {
            continue;
        }
        if (combatants[i]->hp < 1) {
            continue;
        }
        // update lowest hp values
        if (lowest == NULL || combatants[i]->hp < lowest_hp) {
            lowest = combatants[i];
            lowest_hp = combatants[i]->hp;
        }
    }
    return lowest;
}

struct CharacterSheet *find_lowest_hp_ally(struct CharacterSheet **combatants, int combatant_count, struct CharacterSheet *actor) {
    struct CharacterSheet *lowest = NULL;
    int lowest_hp = 1000000;

    // loop through every creature
    for (int i = 0; i < combatant_count; i++) {
        if (combatants[i]->team != actor->team) {
            continue;
        }
        if (combatants[i]->hp < 1) {
            continue;
        }
        if (combatants[i] == actor) {
            continue;
        }
        // reset to the lower hp, if found
        if (lowest == NULL || combatants[i]->hp < lowest_hp) {
            lowest = combatants[i];
            lowest_hp = combatants[i]->hp;
        }
    }
    return lowest;
}

int count_list_items(const char *list) {
    int count = 0;
    char scratch[MAX_NAME_LEN];
    while (get_list_item(list, count, scratch, sizeof(scratch))) {
        count++;
    }
    return count;
}

int get_buff_bonus(const struct CharacterSheet *sheet, const char *stat) {
    int bonus = 0;
    for (int i = 0; i < sheet->buff_count; i++) {
        struct Spell sp;
        if (!find_spell(sheet->active_buffs[i], &sp)) {
            continue;
        }
        for (int j = 0; j < sp.buff_stat_count; j++) {
            if (strcmp(sp.buff_stats[j], stat) == 0) {
                bonus += sp.buff_amounts[j];
            }
        }
    }
    return bonus;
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