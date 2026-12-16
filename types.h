#ifndef TYPES_H
#define TYPES_H

#include <stdbool.h>

#define MAX_WEAPONS 32
#define MAX_NAME_LEN 50
#define MAX_LIST_LEN 256
#define READ_BUFFER_SIZE 1024

#define MAX_COMBATANTS 8

#define DEFAULT_MELEE_RANGE 5

#define DEFAULT_MAP_SIZE 120

#define EPSILON 0.1
#define ALPHA 0.1
#define GAMMA 0.95

#define SPELL_ATTACK 1
#define SPELL_HEALING 2
#define SPELL_BUFF 3
#define MAX_SPELLS 32

#define NUM_STATES 9
#define NUM_ATTACK_STATES 27
#define NUM_ATTACK_ACTIONS 5 // weapon, shove, dash, dodge, spell
#define NUM_ACTIONS 6

#define NUM_MOVE_STATES 27
#define NUM_MOVE_ACTIONS 2

struct CharacterSheet {
    char name[MAX_NAME_LEN];
    int level;
    char class[MAX_NAME_LEN];
    int hp;
    int max_hp;
    int ac;
    int ac_bonus;
    int proficiency_bonus;
    int movement_speed;
    int attacks_per_turn;
    int amount_of_items;
    char spellcasting_ability[MAX_NAME_LEN];

    int strength;
    int dexterity;
    int constitution;
    int intelligence;
    int wisdom;
    int charisma;

    int initiative;
    int team; // 0 = players, 1 = npcs

    bool blinded;
    bool frightened;
    bool incapacitated;
    bool paralyzed;
    bool poisoned;
    bool prone;
    bool restrained;
    bool stunned;
    bool dodging;
    bool attack_of_opportunity;
    bool has_reaction;

    // spells
    bool concentrating;
    int concentration_turns_remaining;

    // rogue stuff
    bool ally_nearby;
    bool sneak_attacked_this_turn;

    char immunities[MAX_LIST_LEN];
    char resistances[MAX_LIST_LEN];
    char weapons[MAX_LIST_LEN];
    char spells[MAX_LIST_LEN];
    int spell_slots[10];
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

struct Spell {
    char name[MAX_NAME_LEN];
    int type; // attack, healing, or buff
    int level; // 0 for cantrip, 1-9 for spell level
    int casting_time; // 1 = action, 2 = bonus action, 3 = reaction
    int range; // -1 = touch, 0 = self, > 0 = distance in feet

    int damage_die_num;
    int damage_die_type;
    char damage_type[MAX_NAME_LEN];
    int requires_attack_roll; // 0 = saving throw, 1 = spell attack roll
    char save_ability[20]; // strength / dexterity / constitution / intelligence / wisdom / charisma
    int half_on_save; // 1 = half damage on successful save

    int healing_die_num;
    int healing_die_type;
    int healing_bonus;

    char buff_stat[MAX_NAME_LEN];
    int buff_amount;

    int spell_duration; // 0 = none, > 0 = spell duration in number of rounds
    int concentration; // 0 = no concentration, > 0 = concentration in number of rounds
    int reaction_trigger; // 0 = none, 1 = hit, 2 = damaged, 3 = spell cast
};

struct PotionInfo {
    const char *name;
    int healing_die;
    int healing_bonus;
};

#endif