#ifndef TYPES_H
#define TYPES_H

#include <stdbool.h>

#define MAX_WEAPONS 32
#define MAX_NAME_LEN 50
#define MAX_LIST_LEN 256
#define READ_BUFFER_SIZE 1024
#define DEFAULT_MELEE_RANGE 5
#define DEFAULT_MAP_SIZE 120

struct CharacterSheet {
    char name[MAX_NAME_LEN];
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

    bool blinded;
    bool frightened;
    bool incapacitated;
    bool paralyzed;
    bool poisoned;
    bool prone;
    bool restrained;
    bool stunned;
    bool dodging;

    char immunities[MAX_LIST_LEN];
    char resistances[MAX_LIST_LEN];
    char weapons[MAX_LIST_LEN];
    char spells[MAX_LIST_LEN];
    char items[MAX_LIST_LEN];

    int x;
    int y;
};

struct Weapon {
    char name[MAX_NAME_LEN];
    int damage_die_num;
    int damage_die_type;
    int versatile_die_num;
    int versatile_die_type;
    char damage_type[MAX_NAME_LEN];
    int melee_range;
    int distance_range;
    char properties[MAX_NAME_LEN];
};

struct PotionInfo {
    const char *name;
    int healing_die;
    int healing_bonus;
};

#endif