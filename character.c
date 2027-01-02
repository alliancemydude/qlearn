#include <stdio.h>
#include <string.h>
#include "character.h"
#include "util.h"

int read_character(FILE *file, struct CharacterSheet *sheet) {
    char line[READ_BUFFER_SIZE];

    // skip blank lines
    if (!read_line(file, line, sizeof(line))) return 0;
    while (line[0] == '\0') {
        if (!read_line(file, line, sizeof(line))) return 0;
    }
    safe_copy(sheet->name, sizeof(sheet->name), line);

    // level
    if (!read_int_field(file, &sheet->level)) {
        return 0;
    }

    // class
    if (!read_string_field(file, sheet->class, sizeof(sheet->class))) {
        return 0;
    }

    // subclass
    if (!read_string_field(file, sheet->subclass, sizeof(sheet->subclass))) {
        return 0;
    }

    // fighting style (and others????)
    if (!read_string_field(file, sheet->fighting_style, sizeof(sheet->fighting_style))) {
        return 0;
    }

    // hp (pre-calculation)
    sheet->hp = 0;
    sheet->max_hp = 0;

    // ac
    if (!read_int_field(file, &sheet->ac)) {
        return 0;
    }

    // proficiency_bonus
    if (!read_int_field(file, &sheet->proficiency_bonus)) {
        return 0;
    }

    // movement_speed
    if (!read_int_field(file, &sheet->movement_speed)) {
        return 0;
    }
    sheet->current_movement_speed = sheet->movement_speed;

    // attacks per turn
    if (!read_int_field(file, &sheet->attacks_per_turn)) {
        return 0;
    }

    // amount of items (all the same for now)
    if (!read_int_field(file, &sheet->amount_of_items)) {
        return 0;
    }

    // spellcasting ability
    if (!read_string_field(file, sheet->spellcasting_ability, sizeof(sheet->spellcasting_ability))) {
        return 0;
    }



    // strength
    if (!read_int_field(file, &sheet->strength)) {
        return 0;
    }

    // dexterity
    if (!read_int_field(file, &sheet->dexterity)) {
        return 0;
    }

    // constitution
    if (!read_int_field(file, &sheet->constitution)) {
        return 0;
    }

    // intelligence
    if (!read_int_field(file, &sheet->intelligence)) {
        return 0;
    }

    // wisdom
    if (!read_int_field(file, &sheet->wisdom)) {
        return 0;
    }

    // charisma
    if (!read_int_field(file, &sheet->charisma)) {
        return 0;
    }

    // calculate hp uhhhh i'll write this out later
    int hit_die_type = 0;
    if (strcmp(sheet->class, "barbarian") == 0) {
        hit_die_type = 12;
    } else if (strcmp(sheet->class, "fighter") == 0 || strcmp(sheet->class, "paladin") == 0 || strcmp(sheet->class, "ranger") == 0) {
        hit_die_type = 10;
    } else if (strcmp(sheet->class, "artificer") == 0 || strcmp(sheet->class, "bard") == 0 || strcmp(sheet->class, "cleric") == 0 ||
               strcmp(sheet->class, "druid") == 0 || strcmp(sheet->class, "monk") == 0 || strcmp(sheet->class, "rogue") == 0 || strcmp(sheet->class, "warlock") == 0) {
        hit_die_type = 8;
    } else if (strcmp(sheet->class, "sorcerer") == 0 || strcmp(sheet->class, "wizard") == 0) {
        hit_die_type = 6;
    }
    int hp_calculation = hit_die_type + ability_modifier(sheet->constitution);
    for (int i = 0; i < sheet->level - 1; i++) {
        hp_calculation += (hit_die_type / 2) + 1 + ability_modifier(sheet->constitution);
    }
    if (hp_calculation < sheet->level) {
        hp_calculation = sheet->level;
    }
    sheet->hp = hp_calculation;
    sheet->max_hp = sheet->hp;

    // status effects
    sheet->blinded = false;
    sheet->frightened = false;
    sheet->incapacitated = false;
    sheet->paralyzed = false;
    sheet->poisoned = false;
    sheet->prone = false;
    sheet->restrained = false;
    sheet->stunned = false;
    sheet->dodging = false;
    sheet->has_reaction = true;
    sheet->disengaging = false;
    sheet->within_melee = false;

    // spell effect
    sheet->vitriolic_sphere_saved = true;
    sheet->enfeebled = false;
    sheet->compelled_to_duel = false;
    sheet->held = false;

    // stat tracking
    sheet->num_weapon_attacks = 0;
    sheet->num_weapon_hits = 0;
    sheet->num_spell_attacks = 0;
    sheet->num_spell_hits = 0;
    sheet->num_dashes = 0;
    sheet->num_go_to_enemy = 0;
    sheet->num_go_to_ally = 0;
    sheet->num_go_away_from_enemy = 0;
    sheet->num_stay_put = 0;
    sheet->damage_dealt = 0;
    sheet->damage_taken = 0;
    sheet->healing_done = 0;
    sheet->buffs_cast = 0;
    sheet->buff_bonus_damage = 0; // damage done thanks to buffs

    // spells
    sheet->concentrating = false;
    sheet->concentration_turns_remaining = 0;
    if (!read_string_field(file, sheet->concentrating_on, sizeof(sheet->concentrating_on))) {
        return 0;
    }
    sheet->buff_count = 0;
    for (int i = 0; i < MAX_ACTIVE_BUFFS; i++) {
        sheet->active_buffs[i][0] = '\0';
        sheet->active_buff_turns[i] = 0;
    }
    

    // rogue stuff
    sheet->ally_nearby = false;
    sheet->sneak_attacked_this_turn = false;
    sheet->insightful = false;
    sheet->hidden = false;

    // paladin stuff
    sheet->lay_on_hands = 5 * sheet->level;

    // fighter stuff
    sheet->has_second_wind = true;
    if (sheet->level > 16) {
        sheet->has_indomitable = 3;
    } else if (sheet->level > 12) {
        sheet->has_indomitable = 2;
    } else if (sheet->level > 8) {
        sheet->has_indomitable = 1;
    }

    // barbarian stuff
    sheet->enraged = false;

    // bard stuff
    sheet->bardic_inspiration_casts = ability_modifier(sheet->charisma);



    // immunities
    if (!read_string_field(file, sheet->immunities, sizeof(sheet->immunities))) {
        return 0;
    }

    // resistances
    if (!read_string_field(file, sheet->resistances, sizeof(sheet->resistances))) {
        return 0;
    }

    // weapons
    if (!read_string_field(file, sheet->weapons, sizeof(sheet->weapons))) {
        return 0;
    }
    sheet->ac_bonus = 0;
    if (list_contains(sheet->weapons, "shield")) {
        sheet->ac_bonus += 2;
    }

    // spells
    if (!read_string_field(file, sheet->spells, sizeof(sheet->spells))) {
        return 0;
    }

    // spell slots (index 0 unused, 1-9 = spell levels)
    if (!read_int_list(file, sheet->spell_slots, NUM_SPELL_SLOTS)) {
        return 0;
    }

    // items
    if (!read_string_field(file, sheet->items, sizeof(sheet->items))) {
        return 0;
    }


    // position
    sheet->x = 0;
    sheet->y = 0;

    return 1;
}

int make_character(const char *name, struct CharacterSheet *sheet) {
    // Open and verify the file
    FILE *file = fopen("sheets.txt", "r");
    if (file == NULL) {
        printf("Error opening file.\n");
        return 0;
    }

    // Determine the desired name
    struct CharacterSheet temp;
    int found = 0;

    // Read the file one line at a time
    while (read_character(file, &temp)) {
        if (strcmp(temp.name, name) == 0) {
            // copy the struct
            *sheet = temp;
            found = 1;
            break;

        }
    }

    fclose(file);

    if (!found) {
        printf("Character '%s' was not found.\n", name);
        return 0;
    }
    return 1;
}

void print_character_sheet(const struct CharacterSheet *sheet) {
    printf("name: %s\n", sheet->name);
    printf("hp: %d\n", sheet->hp);
    printf("ac: %d\n", sheet->ac);
    printf("proficiency: %d\n", sheet->proficiency_bonus);
    printf("movement speed: %d\n", sheet->movement_speed);
    printf("attacks per turn: %d\n", sheet->attacks_per_turn);
    printf("spellcasting ability: %s\n", sheet->spellcasting_ability);

    printf("strength: %d\n", sheet->strength);
    printf("dexterity: %d\n", sheet->dexterity);
    printf("constitution: %d\n", sheet->constitution);
    printf("intelligence: %d\n", sheet->intelligence);
    printf("wisdom: %d\n", sheet->wisdom);
    printf("charisma: %d\n", sheet->charisma);

    printf("immunities: %s\n", sheet->immunities);
    printf("resistances: %s\n", sheet->resistances);
    printf("weapons: %s\n", sheet->weapons);
    printf("spells: %s\n", sheet->spells);
    printf("items: %s\n", sheet->items);
}