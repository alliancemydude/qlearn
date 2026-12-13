#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <stdlib.h>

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
    int[] immunities;
    int[] resistances;
    int[] weapons;
    int[] spells;
};

void make_character(player1) {
    // Open and verify the file
    FILE *file = fopen("sheets.txt", "r");
    if (file == NULL) {
        perror("Error opening file.");
        return 1;
    }

    // Determine the desired name
    char line[1024];
    const char *target_name = player1->name;
    int line_num = 1;
    int found = 0;

    // Read the file one line at a time
    while (fgets(line, sizeof(line), file) != NULL) {
        if (strstr(line, target_name) != NULL) {
            // Found the target name


            found = 1;
        }
        line_num++;
    }
    if (!found) {
        perror("This character does not exist.");
    }


}

int main(void) {
    // Populate the structs
    struct CharacterSheet player1;
    make_character(player1);
    struct CharacterSheet player2;
    make_character(player2);

    // Have the structs 

    return 0;
}