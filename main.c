#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>

// Main struct
struct CharacterSheet {
    char name[50];
    int hp;
    int ac;
    int proficiency_bonus;
    int movement_speed;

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

// Roll functions
int roll(int dice) {
    return 1 + (rand() % dice);
}

int choose_action(struct CharacterSheet *sheet) {
    // For now, always random. Later, connect this to a learning model
    // 1 = attack, 2 = bonus action, 3 = move
    int actions[] = {123, 132, 213, 231, 312, 321};
    int action_order = roll(6) - 1;

    // temporary print statement for testing
    printf("%s chose %d\n", sheet->name, actions[action_order]);

    return actions[action_order];
}

void act(int actionorder) {
    int digit = 100;
    for (int i = 0; i < 3; i++) {
        int current_action = actionorder % digit;

        if (current_action == 1) {
            // attack
            
        } else if (current_action == 2) {
            // bonus action
        } else if (current_action == 3) {
            // move
        }
        digit = digit / 10;
    }
}

int main(void) {
    // Populate the structs
    struct CharacterSheet player1;
    struct CharacterSheet player2;

    if (!make_character("spattle", &player1)) {
        return 1;
    }
    if (!make_character("goblin", &player2)) {
        return 1;
    }

    // Print character sheets
    print_character_sheet(&player1);
    printf("\n");
    print_character_sheet(&player2);
    printf("\n");

    // Do turns
    while (true) {
        // Seed battles
        srand(time(NULL));

        // Roll initiative (for now, force different numbers. change later)
        int player1_initiative = 0;
        int player2_initiative = 0;
        while (player1_initiative == player2_initiative) {
            player1_initiative = roll(20) + player1.dexterity;
            player2_initiative = roll(20) + player2.dexterity;
        }
        printf("%s rolled a %d for initiative\n", player1.name, player1_initiative);
        printf("%s rolled a %d for initiative\n", player2.name, player2_initiative);

        // Reset action order
        int player1_actionorder = 0;
        int player2_actionorder = 0;
        

        // Alternate turns
        bool both_alive = true;
        while (both_alive) {
            if (player1_initiative > player2_initiative) {
                // Player 1 acts, then player 2
                player1_actionorder = choose_action(&player1);
                act(player1_actionorder);

                player2_actionorder = choose_action(&player2);
                act(player2_actionorder);


            } else if (player1_initiative < player2_initiative) {
                // Player 2 acts, then player 1
                player2_actionorder = choose_action(&player2);
                act(player2_actionorder);

                player1_actionorder = choose_action(&player1);
                act(player1_actionorder);
            }
        }
    }

    return 0;
}