#include <stdio.h>
#include <string.h>
#include "weapon.h"
#include "util.h"

struct Weapon weapon_table[MAX_WEAPONS];
int weapon_count = 0;

int read_weapon(FILE *file, struct Weapon *weapon) {
    char line[READ_BUFFER_SIZE];

    // Skip blank lines
    if (!read_line(file, line, sizeof(line))) return 0;
    while (line[0] == '\0') {
        if (!read_line(file, line, sizeof(line))) return 0;
    }
    safe_copy(weapon->name, sizeof(weapon->name), line);

    // number of damage die
    if (!read_int_field(file, &weapon->damage_die_num)) {
        return 0;
    }

    // die type
    if (!read_int_field(file, &weapon->damage_die_type)) {
        return 0;
    }

    // versatile number of damage die
    if (!read_int_field(file, &weapon->versatile_die_num)) {
        return 0;
    }

    // versatile die type
    if (!read_int_field(file, &weapon->versatile_die_type)) {
        return 0;
    }

    // damage bonus
    if (!read_int_field(file, &weapon->damage_bonus)) {
        return 0;
    }

    // damage type
    if (!read_string_field(file, weapon->damage_type, sizeof(weapon->damage_type))) {
        return 0;
    }

    // melee range
    if (!read_int_field(file, &weapon->melee_range)) {
        return 0;
    }

    // distance range
    if (!read_int_field(file, &weapon->distance_range)) {
        return 0;
    }

    // properties of the weapon
    if (!read_string_field(file, weapon->properties, sizeof(weapon->properties))) {
        return 0;
    }

    return 1;
}

int load_all_weapons(const char *path) {
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        printf("Error opening %s\n", path);
        return 0;
    }

    weapon_count = 0;
    while (weapon_count < MAX_WEAPONS &&
           read_weapon(file, &weapon_table[weapon_count])) {
        weapon_count++;
    }

    fclose(file);
    return 1;
}

int find_weapon(const char *name, struct Weapon *out) {
    for (int i = 0; i < weapon_count; i++) {
        if (strcmp(weapon_table[i].name, name) == 0) {
            *out = weapon_table[i];
            return 1;
        }
    }
    return 0;
}

int get_weapon_slot(const char *list, int slot, struct Weapon *out) {
    char name[MAX_NAME_LEN];

    if (slot == 0) {
        first_weapon(list, name, sizeof(name));
    } else if (slot == 1) {
        second_weapon(list, name, sizeof(name));
    } else if (slot == 2) {
        third_weapon(list, name, sizeof(name));
    } else {
        return 0;
    }

    if (name[0] == '\0' || strcmp(name, "none") == 0) {
        return 0;
    }
    return find_weapon(name, out);
}