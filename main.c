#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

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
int d4(void) {
    int min = 1;
    int max = 4;
    return min + (rand() % (max - min + 1));
}

int d6(void) {
    int min = 1;
    int max = 6;
    return min + (rand() % (max - min + 1));
}

int d8(void) {
    int min = 1;
    int max = 8;
    return min + (rand() % (max - min + 1));
}

int d12(void) {
    int min = 1;
    int max = 12;
    return min + (rand() % (max - min + 1));
}

int d20(void) {
    int min = 1;
    int max = 20;
    return min + (rand() % (max - min + 1));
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

    print_character_sheet(&player1);
    printf("\n");
    print_character_sheet(&player2);
    printf("\n");

    while (true) {
        // Seed battles
        srand(time(NULL));
    }

    return 0;
}