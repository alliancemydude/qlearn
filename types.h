#ifndef TYPES_H
#define TYPES_H

#include <stdbool.h>

// array placeholders
#define MAX_NAME_LEN 100
#define MAX_LIST_LEN 512
#define READ_BUFFER_SIZE 4096

// combat
#define MAX_COMBATANTS 20
#define MAX_WEAPONS 32

#define DEFAULT_MELEE_RANGE 5

// map
#define DEFAULT_MAP_SIZE 200

// q-learning parameters
#define EPSILON 0.1
#define ALPHA 0.1
#define GAMMA 0.95
#define QLEARNER_MAGIC 0xC0FFEE06

// spells
#define NUM_SPELL_SLOTS 10
#define SPELL_ATTACK 1
#define SPELL_HEALING 2
#define SPELL_BUFF 3
#define MAX_SPELLS 128
#define BUFF_CAST_REWARD 1.0
#define MAX_ACTIVE_BUFFS 4
#define MAX_BUFF_STATS 4

// targeting
#define NUM_TARGET_STATES (3 * 3 * 3 * 4 * 3 * 4) // enemy_count(3) * my hp (3) * enemy 0 hp (3) * enemy 0 dist (4) * enemy 1 hp (3) * enemy 1 dist (4)
#define NUM_TARGET_CHOICES 2 // enemy 1 or enemy 2

// action order states & choices
#define NUM_ACTION_ORDER_STATES (3 * 3 * 4 * 2) // my hp (3) * their hp (3) * distance (4) * enemy_prone (2)
#define NUM_ACTION_ORDER_CHOICES 6 // 123, 132, etc.

// attack states & actions
#define NUM_ATTACK_STATES (3 * 3 * 4 * 2 * 2) // my hp (3) * their hp (3) * distance (4) * enemy_prone (2) * buffed (2)
#define NUM_ATTACK_ACTIONS 6 // weapon, shove, dash, dodge, spell, disengage

// bonus states & actions
#define NUM_BONUS_ACTION_STATES (3 * 3 * 4 * 2 * 2 * 2 * 2) // my hp (3) * their hp (3) * distance (4) * disengaging (2) * enemy_prone (2) * can_cast_spells (2)  * buffed (2)
#define NUM_BONUS_ACTIONS 6 // spell, off-hand, potion, (disengage, dash, hide)

// move states & actions
#define NUM_MOVE_STATES (3 * 3 * 4 * 2 * 2)  // my hp (3) * their hp (3) * distance (4) * enemy_prone (2) * disengaging (2)
#define NUM_MOVE_ACTIONS 4 // move towards, move away, move to lowest hp ally, stay put

// attack spell states and actions
#define NUM_ATTACK_SPELL_STATES (3 * 3 * 4 * 5 * 2 * 4) // my hp (3) * their hp (3) * distance (4) * slots (5) * buffed (2) * ally distance (4)
#define NUM_ATTACK_SPELL_ACTIONS MAX_SPELLS

// healing spell states and actions
#define NUM_HEALING_SPELL_STATES (3 * 4 * 4 * 5) // my hp (3) * ally hp (4) * distance (4) * slots (5)
#define NUM_HEALING_SPELL_ACTIONS MAX_SPELLS

// buff spell states and actions
#define NUM_BUFF_SPELL_STATES (3 * 4 * 4 * 5 * 3) // my hp (3) * ally hp (4) * distance (4) * slots (5) * enemies_remaining (3)
#define NUM_BUFF_SPELL_ACTIONS MAX_SPELLS

struct QLearner;

struct CharacterSheet {
    char name[MAX_NAME_LEN];
    int level;
    char class[MAX_NAME_LEN];
    char subclass[MAX_NAME_LEN];
    char fighting_style[MAX_NAME_LEN];
    int hp;
    int max_hp;
    int ac;
    int ac_bonus;
    int proficiency_bonus;
    int movement_speed;
    int current_movement_speed;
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
    bool has_reaction;
    bool disengaging;
    bool within_melee;

    // spell_effect
    bool vitriolic_sphere_saved;
    bool enfeebled;
    bool compelled_to_duel;
    bool held;

    // stat tracking
    int num_weapon_attacks;
    int num_weapon_hits;
    int num_spell_attacks;
    int num_spell_hits;
    int num_dashes;
    int num_go_to_enemy;
    int num_go_to_ally;
    int num_go_away_from_enemy;
    int num_stay_put;
    int damage_dealt;
    int damage_taken;
    int healing_done;
    int buffs_cast;
    int buff_bonus_damage; // damage done thanks to buffs


    // learning
    struct QLearner *learner;
    int learner_index;

    // spells
    bool concentrating;
    char concentrating_on[MAX_LIST_LEN];
    int concentration_turns_remaining;
    int buff_count;
    char active_buffs[MAX_ACTIVE_BUFFS][MAX_NAME_LEN];
    int active_buff_turns[MAX_ACTIVE_BUFFS];

    // rogue stuff
    bool ally_nearby;
    bool sneak_attacked_this_turn;
    bool insightful;
    bool hidden;

    // paladin stuff
    int lay_on_hands;

    // fighter stuff
    bool has_second_wind;
    int has_indomitable;

    // barbarian stuff
    bool enraged;

    // bard stuff
    int bardic_inspiration;
    int bardic_inspiration_casts;

    char immunities[MAX_LIST_LEN];
    char resistances[MAX_LIST_LEN];
    char weapons[MAX_LIST_LEN];
    char spells[MAX_LIST_LEN];
    int spell_slots[NUM_SPELL_SLOTS];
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
    int damage_bonus;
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

    int num_attacks; // e.g. scorching ray having 3 rays
    int damage_die_num;
    int damage_die_type;
    char damage_type[MAX_NAME_LEN];
    int requires_attack_roll; // 0 = saving throw, 1 = spell attack roll
    char save_ability[20]; // strength / dexterity / constitution / intelligence / wisdom / charisma
    int half_on_save; // 1 = half damage on successful save

    int healing_die_num;
    int healing_die_type;
    int healing_bonus;

    char buff_stats[MAX_BUFF_STATS][MAX_NAME_LEN];
    int buff_amounts[MAX_BUFF_STATS];
    int buff_stat_count;

    int spell_duration; // 0 = none, > 0 = spell duration in number of rounds
    int damage_radius; // radius around the point of damage that is affected
    char shape[20]; // circle or cone
    int concentration; // 0 = no concentration, > 0 = concentration in number of rounds
    int reaction_trigger; // 0 = none, 1 = hit, 2 = damaged, 3 = spell cast
};

struct PotionInfo {
    const char *name;
    int healing_die;
    int healing_bonus;
};

#endif