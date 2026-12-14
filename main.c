#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>

#define MAX_WEAPONS 32

// Main struct
struct CharacterSheet {
    char name[50];
    int hp;
    int max_hp;
    int ac;
    int proficiency_bonus;
    int movement_speed;
    int attacks_per_turn;
    int amount_of_items;

    int strength;
    int dexterity;
    int constitution;
    int intelligence;
    int wisdom;
    int charisma;

    char immunities[256];
    char resistances[256];
    char weapons[256];
    char spells[256];
    char items[256];
};

struct Weapon {
    char name[50];
    int damage_die_num;
    int damage_die_type;
    int versatile_die_num;
    int versatile_die_type;
    char damage_type[50];
    int melee_range;
    int distance_range;
    char properties[50];
};

struct Weapon weapon_table[MAX_WEAPONS];
int weapon_count = 0;
bool verbose_mode = false;
bool debug_mode = false;
int game_amount = 10000;

// Helpers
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

int read_weapon(FILE *file, struct Weapon *weapon) {
    char line[1024];

    // Skip blank lines
    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    while (line[0] == '\0') {
        if (!read_line(file, line, sizeof(line))) {
            return 0;
        }
    }

    strncpy(weapon->name, line, sizeof(weapon->name) - 1);
    weapon->name[sizeof(weapon->name) - 1] = '\0';

    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    weapon->damage_die_num = atoi(line);

    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    weapon->damage_die_type = atoi(line);

    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    weapon->versatile_die_num = atoi(line);

    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    weapon->versatile_die_type = atoi(line);

    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    strncpy(weapon->damage_type, line, sizeof(weapon->damage_type) - 1);
    weapon->damage_type[sizeof(weapon->damage_type) - 1] = '\0';

    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    weapon->melee_range = atoi(line);

    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    weapon->distance_range = atoi(line);

    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    strncpy(weapon->properties, line, sizeof(weapon->properties) - 1);
    weapon->properties[sizeof(weapon->properties) - 1] = '\0';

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

bool weapon_has_property(const struct Weapon *w, const char *property) {
    size_t property_len = strlen(property);
    const char *p = w->properties;

    while (*p) {
        // Skip separators
        while (*p == ' ' || *p == ',' || *p == '\t') p++;
        if (*p == '\0') {
            break;
        }

        // Find end of this token
        const char *start = p;
        while (*p && *p != ',' && *p != ' ') {
            p++;
        }
        size_t token_len = p - start;

        if (token_len == property_len && strncmp(start, property, token_len) == 0) {
            return true;
        }
    }
    return false;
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

int ability_modifier(int score) {
    int diff = score - 10;
    if (diff >= 0) return diff / 2;
    return (diff - 1) / 2;
}

int attack_ability_modifier(const struct CharacterSheet *attacker, const struct Weapon *w) {
    if (weapon_has_property(w, "finesse")) {
        int str_mod = ability_modifier(attacker->strength);
        int dex_mod = ability_modifier(attacker->dexterity);
        return (dex_mod > str_mod) ? dex_mod : str_mod;
    }
    return ability_modifier(attacker->strength);
}

int read_character(FILE *file, struct CharacterSheet *sheet) {
    char line[1024];

    // skip blank lines
    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    while (line[0] == '\0') {
        if (!read_line(file, line, sizeof(line))) {
            return 0;
        }
    }

    // name
    strncpy(sheet->name, line, sizeof(sheet->name) - 1);
    sheet->name[sizeof(sheet->name) - 1] = '\0';

    // hp
    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    sheet->hp = atoi(line);
    sheet->max_hp = sheet->hp;

    // ac
    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    sheet->ac = atoi(line);

    // proficiency_bonus
    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    sheet->proficiency_bonus = atoi(line);

    // movement_speed
    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    sheet->movement_speed = atoi(line);

    // attacks per turn
    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    sheet->attacks_per_turn = atoi(line);

    // amount of items (all the same for now)
    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    sheet->amount_of_items = atoi(line);



    // strength
    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    sheet->strength = atoi(line);

    // dexterity
    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    sheet->dexterity = atoi(line);

    // constitution
    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    sheet->constitution = atoi(line);

    // intelligence
    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    sheet->intelligence = atoi(line);

    // wisdom
    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    sheet->wisdom = atoi(line);

    // charisma
    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    sheet->charisma = atoi(line);



    // immunities
    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    strncpy(sheet->immunities, line, sizeof(sheet->immunities) - 1);
    sheet->immunities[sizeof(sheet->immunities) - 1] = '\0';

    // resistances
    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    strncpy(sheet->resistances, line, sizeof(sheet->resistances) - 1);
    sheet->resistances[sizeof(sheet->resistances) - 1] = '\0';

    // weapons
    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    strncpy(sheet->weapons, line, sizeof(sheet->weapons) - 1);
    sheet->weapons[sizeof(sheet->weapons) - 1] = '\0';

    // spells
    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    strncpy(sheet->spells, line, sizeof(sheet->spells) - 1);
    sheet->spells[sizeof(sheet->spells) - 1] = '\0';

    // items
    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    strncpy(sheet->items, line, sizeof(sheet->items) - 1);
    sheet->items[sizeof(sheet->items) - 1] = '\0';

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

// Roll function
int roll(int dice) {
    return 1 + (rand() % dice);
}

int deal_damage(struct CharacterSheet *attacker, struct CharacterSheet *defender, const struct Weapon *w, int d20, bool off_hand) {
    // Roll damage
    int damage = 0;
    if (!off_hand) {
        damage = attack_ability_modifier(attacker, w);
    }

    int die_num = w->damage_die_num;
    int die_type = w->damage_die_type;
    if (w->versatile_die_num > 0) {
        die_num = w->versatile_die_num;
        die_type = w->versatile_die_type;
    }

    for (int i = 0; i < die_num; i++) {
        damage += roll(die_type);
    }

    // Nat 20, double die (until changed to house rule)
    if (d20 == 20) {
        for (int i = 0; i < die_num; i++) {
            damage += roll(die_type);
        }
    }

    if (damage < 0) {
        damage = 0;
    }

    // Resistance and immunity
    if (list_contains(defender->immunities, w->damage_type)) {
        damage = 0;
    } else if (list_contains(defender->resistances, w->damage_type)) {
        damage = damage / 2;
    }

    // Take damage
    defender->hp -= damage;

    return damage;
}

void attack_with_weapon(struct CharacterSheet *attacker, struct CharacterSheet *defender, const struct Weapon *w, bool off_hand) {
    if (defender->hp < 1) {
        return;
    }

    int attack_ability_mod = attack_ability_modifier(attacker, w);
    int d20 = roll(20);
    int attack_roll = d20 + attack_ability_mod + attacker->proficiency_bonus;

    if (attack_roll < defender->ac) {
        if (verbose_mode) {
            printf("%s attacks %s with %s%s: %d vs AC %d - MISS\n", attacker->name, defender->name, w->name, off_hand ? " (off-hand)" : "", attack_roll, defender->ac);
        }
        return;
    }

    int damage = deal_damage(attacker, defender, w, d20, off_hand);

    if (verbose_mode) {
        printf("%s hits %s with %s%s for %d %s damage (rolled %d vs AC %d). %s HP: %d\n", attacker->name, defender->name, w->name, off_hand ? " (off-hand)" : "",
               damage, w->damage_type, attack_roll, defender->ac, defender->name, defender->hp);
    }
}

void attack(struct CharacterSheet *attacker, struct CharacterSheet *defender) {
    char weapon_name[50];
    first_weapon(attacker->weapons, weapon_name, sizeof(weapon_name));

    if (weapon_name[0] == '\0' || strcmp(weapon_name, "none") == 0) {
        if (verbose_mode) {
            printf("%s has no weapons\n", attacker->name);
        }
        return;
    }

    struct Weapon w;
    if (!find_weapon(weapon_name, &w)) {
        if (verbose_mode) {
            printf("%s tried to attack with '%s' but it wasn't found\n", attacker->name, weapon_name);
        }
        return;
    }

    attack_with_weapon(attacker, defender, &w, false);
}

void bonus_action(struct CharacterSheet *attacker, struct CharacterSheet *defender) {
    // Check if character has spells (not yet implemented)
    bool has_spells = false;

    // Check if the character has items
    bool has_items = attacker->amount_of_items > 0;
    char main_name[50];
    first_weapon(attacker->weapons, main_name, sizeof(main_name));
    char off_name[50];
    second_weapon(attacker->weapons, off_name, sizeof(off_name));
    bool has_offhand = !(main_name[0] == '\0' || strcmp(main_name, "none") == 0) && !(off_name[0]  == '\0' || strcmp(off_name,  "none") == 0);

    // Put valid actions in a list
    char valid[3];
    int num_valid = 0;
    if (has_spells) {
        valid[num_valid++] = 's';
    }
    if (has_offhand) {
        valid[num_valid++] = 'o';
    }
    if (has_items) {
        valid[num_valid++] = 'i';
    }

    if (num_valid == 0) {
        if (verbose_mode) {
            printf("%s has no valid bonus action\n", attacker->name);
        }
        return;
    }

    // Pick from what's allowed
    char action_to_take = valid[roll(num_valid) - 1];

    // If the action is not valid, stop
    if (action_to_take == 'n') {
        return;
    }

    if (debug_mode) {
        printf("Trying to take a bonus action\n");
    }
    if (action_to_take == 's') {
        // Cast a spell
        printf("How did you even get here\n");

    } else if (action_to_take == 'o') {
        // Attack with your offhand
        struct Weapon main_w;
        if (!find_weapon(main_name, &main_w)) {
            return;
        }

        // Check that a hand is free
        if (weapon_has_property(&main_w, "two-handed") || main_w.versatile_die_num > 0) {
            if (verbose_mode) {
                printf("%s can't use a bonus action to attack (%s needs both hands)\n", attacker->name, main_w.name);
            }
            return;
        }

        struct Weapon off_w;
        if (!find_weapon(off_name, &off_w)) {
            if (verbose_mode) {
                printf("%s tried to use '%s' off-hand but it wasn't found\n", attacker->name, off_name);
            }
            return;
        }

        // Attack
        if (verbose_mode) {
            printf("%s uses a bonus action to attack with %s\n", attacker->name, off_w.name);
        }
        attack_with_weapon(attacker, defender, &off_w, true);
    } else if (action_to_take == 'i') {
        // Use items

        // For now, only health potions
        int healing_die = 0;
        int healing_bonus = 0;
        if (list_contains(attacker->items, "potion of healing")) {
            healing_die = 2;
            healing_bonus = 2;
        } else if (list_contains(attacker->items, "potion of greater healing")) {
            healing_die = 4;
            healing_bonus = 4;
        } else if (list_contains(attacker->items, "potion of superior healing")) {
            healing_die = 8;
            healing_bonus = 8;
        } else if (list_contains(attacker->items, "potion of supreme healing")) {
            healing_die = 10;
            healing_bonus = 20;
        }

        if (healing_die == 0) {
            return;
        }

        // roll for full amount of die
        for (int i = 0; i < healing_die; i++) {
            attacker->hp += roll(4);
        }
        attacker->hp += healing_bonus;

        // no overflow on hp
        if (attacker->hp > attacker->max_hp) {
            attacker->hp = attacker->max_hp;
        }

        // remove the item
        attacker->amount_of_items--;
    }
}

void move(struct CharacterSheet *attacker, struct CharacterSheet *defender) {
    if (verbose_mode) {
        printf("%s moved somewhere\n", attacker->name);
        printf("%s defended\n", defender->name);
    }
}

int choose_action(struct CharacterSheet *sheet) {
    // For now, always random. Later, connect this to a learning model
    // 1 = attack, 2 = bonus action, 3 = move
    int actions[] = {123, 132, 213, 231, 312, 321};
    int action_order = roll(6) - 1;

    // temporary print statement for testing
    if (verbose_mode) {
        printf("%s chose %d\n", sheet->name, actions[action_order]);
        printf("\n");
    }
    
    return actions[action_order];
}

void act(int actionorder, struct CharacterSheet *attacker, struct CharacterSheet *defender) {
    int digit = 100;
    for (int i = 0; i < 3; i++) {
        if (defender->hp < 1) {
            break;
        }
        int current_action = (actionorder / digit) % 10;

        if (current_action == 1) {
            // attack
            if (debug_mode) {
                printf("Trying to attack\n");
            }
            for (int a = 0; a < attacker->attacks_per_turn; a++) {
                attack(attacker, defender);
            }
            if (debug_mode) {
                printf("Passed attacking\n");
            }
        } else if (current_action == 2) {
            // bonus action
            if (debug_mode) {
                printf("Trying to use a bonus action\n");
            }
            bonus_action(attacker, defender);
            if (debug_mode) {
                printf("Passed using a bonus action\n");
            }
        } else if (current_action == 3) {
            // move
            if (debug_mode) {
                printf("Trying to move\n");
            }
            move(attacker, defender);
            if (debug_mode) {
                printf("Passed trying to move\n");
            }
        }
        digit /= 10;
    }
}

int main(void) {
    // Seed battles
    srand(time(NULL));

    // Populate the structs
    struct CharacterSheet player1_template;
    struct CharacterSheet player2_template;

    if (!make_character("spattle", &player1_template)) {
        return 1;
    }
    if (!make_character("frost giant", &player2_template)) {
        return 1;
    }
    if (debug_mode) {
        printf("Passed populating the characters\n");
    }

    if (!load_all_weapons("weapons.txt")) {
        return 1;
    }
    if (debug_mode) {
        printf("Passed populating the weapons\n");
    }

    // Print character sheets
    print_character_sheet(&player1_template);
    printf("\n");
    print_character_sheet(&player2_template);

    // Player wins
    int player1_wins = 0;
    int player2_wins = 0;

    int num_games = game_amount;
    if (verbose_mode) {
        num_games = 1;
    }

    // Do games
    while (num_games != 0) {
        // Reset HP, items, and spell slots
        struct CharacterSheet player1 = player1_template;
        struct CharacterSheet player2 = player2_template;

        // Roll initiative (for now, force different numbers. change later)
        int player1_initiative = 0;
        int player2_initiative = 0;
        while (player1_initiative == player2_initiative) {
            player1_initiative = roll(20) + ability_modifier(player1.dexterity);
            player2_initiative = roll(20) + ability_modifier(player2.dexterity);
        }
        if (verbose_mode) {
            printf("%s rolled a %d for initiative\n", player1.name, player1_initiative);
            printf("%s rolled a %d for initiative\n", player2.name, player2_initiative);
            printf("\n");
        }
        if (debug_mode) {
            printf("Passed rolling initiative\n");
        }
        
        // Reset action order
        int player1_actionorder = 0;
        int player2_actionorder = 0;
        

        // Alternate turns
        bool both_alive = true;
        int winner = 0;

        while (both_alive) {
            if (player1_initiative > player2_initiative) {
                // Player 1 acts, then player 2
                player1_actionorder = choose_action(&player1);
                if (debug_mode) {
                    printf("Passed choosing an action\n");
                }
                act(player1_actionorder, &player1, &player2);
                if (debug_mode) {
                    printf("Passed making an action\n");
                }

                // Check if anyone has died
                if (player2.hp < 1) {
                    both_alive = false;
                    winner = 1;
                    break;
                }

                player2_actionorder = choose_action(&player2);
                if (debug_mode) {
                    printf("Passed choosing an action\n");
                }
                act(player2_actionorder, &player2, &player1);
                if (debug_mode) {
                    printf("Passed making an action\n");
                }

                // Check if anyone has died
                if (player1.hp < 1) {
                    both_alive = false;
                    winner = 2;
                    break;
                }


            } else if (player1_initiative < player2_initiative) {
                // Player 2 acts, then player 1
                player2_actionorder = choose_action(&player2);
                if (debug_mode) {
                    printf("Passed choosing an action\n");
                }
                act(player2_actionorder, &player2, &player1);
                if (debug_mode) {
                    printf("Passed making an action\n");
                }

                // Check if anyone has died
                if (player1.hp < 1) {
                    both_alive = false;
                    winner = 2;
                    break;
                }

                player1_actionorder = choose_action(&player1);
                if (debug_mode) {
                    printf("Passed choosing an action\n");
                }
                act(player1_actionorder, &player1, &player2);
                if (debug_mode) {
                    printf("Passed making an action\n");
                }

                // Check if anyone has died
                if (player2.hp < 1) {
                    both_alive = false;
                    winner = 1;
                    break;
                }
            }
            
        }
        if (winner == 1) {
            player1_wins++;
        } else if (winner == 2) {
            player2_wins++;
        }
        if (debug_mode) {
            printf("Passed calculating a winner\n");
        }

        num_games--;

        if (verbose_mode) {
            printf("\n");
            printf("----------\n");
            printf("\n");
        }
    }

    float player1_percent = (float)player1_wins / game_amount;
    float player2_percent = (float)player2_wins / game_amount;

    printf("Wins percentage for %s: %5.1f%% %d / %d\n", player1_template.name, player1_percent * 100.0f, player1_wins, game_amount);
    printf("Wins percentage for %s: %5.1f%% %d / %d\n", player2_template.name, player2_percent * 100.0f, player2_wins, game_amount);

    return 0;
}