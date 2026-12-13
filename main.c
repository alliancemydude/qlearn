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
    int ac;
    int proficiency_bonus;
    int movement_speed;
    int attacks_per_turn;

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
};

struct Weapon {
    char name[50];
    int damage_die_num;
    int damage_die_type;
    char damage_type[50];
};

struct Weapon weapon_table[MAX_WEAPONS];
int weapon_count = 0;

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
    strncpy(weapon->damage_type, line, sizeof(weapon->damage_type) - 1);
    weapon->damage_type[sizeof(weapon->damage_type) - 1] = '\0';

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
}

// Roll function
int roll(int dice) {
    return 1 + (rand() % dice);
}

int ability_modifier(int score) {
    int diff = score - 10;
    if (diff >= 0) return diff / 2;
    return (diff - 1) / 2;
}

void attack(struct CharacterSheet *attacker, struct CharacterSheet *defender) {
    // For now, all melee attacks

    // Get the first weapon in your list
    char weapon_name[50];
    first_weapon(attacker->weapons, weapon_name, sizeof(weapon_name));

    if (weapon_name[0] == '\0' || strcmp(weapon_name, "none") == 0) {
        printf("%s has no weapons\n", attacker->name);
        return;
    }

    // Look up that weapon in the table
    struct Weapon w;
    if (!find_weapon(weapon_name, &w)) {
        printf("%s tried to attack with '%s' but it wasn't found\n", attacker->name, weapon_name);
        return;
    }

    // Roll to hit, for now with strength mod
    int d20 = roll(20);
    int attack_roll = d20 + ability_modifier(attacker->strength) + attacker->proficiency_bonus;

    // See if it missed
    if (attack_roll < defender->ac) {
        printf("%s attacks %s with %s: %d vs AC %d - MISS\n", attacker->name, defender->name, w.name, attack_roll, defender->ac);
        return;
    }

    // Roll damage
    int damage = ability_modifier(attacker->strength);
    for (int i = 0; i < w.damage_die_num; i++) {
        damage += roll(w.damage_die_type);
    }

    // Nat 20, double die (until changed to house rule)
    if (d20 == 20) {
        for (int i = 0; i < w.damage_die_num; i++) {
            damage += roll(w.damage_die_type);
        }
    }

    // Take damage
    defender->hp -= damage;

    printf("%s hits %s with %s for %d %s damage (rolled %d vs AC %d). %s HP: %d\n",
           attacker->name, defender->name, w.name, damage, w.damage_type, attack_roll, defender->ac, defender->name, defender->hp);
}

void bonus_action(struct CharacterSheet *attacker, struct CharacterSheet *defender) {
    printf("%s did a bonus action\n", attacker->name);
    printf("%s defended\n", defender->name);
}

void move(struct CharacterSheet *attacker, struct CharacterSheet *defender) {
    printf("%s moved somewhere\n", attacker->name);
    printf("%s defended\n", defender->name);
}

int choose_action(struct CharacterSheet *sheet) {
    // For now, always random. Later, connect this to a learning model
    // 1 = attack, 2 = bonus action, 3 = move
    int actions[] = {123, 132, 213, 231, 312, 321};
    int action_order = roll(6) - 1;

    // temporary print statement for testing
    printf("%s chose %d\n", sheet->name, actions[action_order]);
    printf("\n");

    return actions[action_order];
}

void act(int actionorder, struct CharacterSheet *attacker, struct CharacterSheet *defender) {
    int digit = 100;
    for (int i = 0; i < 3; i++) {
        int current_action = (actionorder / digit) % 10;

        if (current_action == 1) {
            // attack
            for (int i = 0; i < attacker->attacks_per_turn; i++) {
                attack(attacker, defender);
            }
        } else if (current_action == 2) {
            // bonus action
            bonus_action(attacker, defender);
        } else if (current_action == 3) {
            // move
            move(attacker, defender);
        }
        digit /= 10;
    }
}

int main(void) {
    // Seed battles
    srand(time(NULL));

    // Settings
    int game_amount = 2;

    // Populate the structs
    struct CharacterSheet player1;
    struct CharacterSheet player2;

    if (!make_character("spattle", &player1)) {
        return 1;
    }
    if (!make_character("goblin", &player2)) {
        return 1;
    }
    if (!load_all_weapons("weapons.txt")) {
        return 1;
    }

    // Print character sheets
    print_character_sheet(&player1);
    printf("\n");
    print_character_sheet(&player2);
    printf("\n");

    // Player wins
    int player1_wins = 0;
    int player2_wins = 0;

    // Do games
    while (game_amount != 0) {
        // Roll initiative (for now, force different numbers. change later)
        int player1_initiative = 0;
        int player2_initiative = 0;
        while (player1_initiative == player2_initiative) {
            player1_initiative = roll(20) + ability_modifier(player1.dexterity);
            player2_initiative = roll(20) + ability_modifier(player2.dexterity);
        }
        printf("%s rolled a %d for initiative\n", player1.name, player1_initiative);
        printf("%s rolled a %d for initiative\n", player2.name, player2_initiative);
        printf("\n");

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
                act(player1_actionorder, &player1, &player2);

                // Check if anyone has died
                if (player2.hp < 1) {
                    both_alive = false;
                    winner = 1;
                    break;
                }

                player2_actionorder = choose_action(&player2);
                act(player2_actionorder, &player2, &player1);

                // Check if anyone has died
                if (player1.hp < 1) {
                    both_alive = false;
                    winner = 2;
                    break;
                }


            } else if (player1_initiative < player2_initiative) {
                // Player 2 acts, then player 1
                player2_actionorder = choose_action(&player2);
                act(player2_actionorder, &player2, &player1);

                // Check if anyone has died
                if (player1.hp < 1) {
                    both_alive = false;
                    winner = 2;
                    break;
                }

                player1_actionorder = choose_action(&player1);
                act(player1_actionorder, &player1, &player2);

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

        game_amount--;
    }

    return 0;
}