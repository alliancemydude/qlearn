#ifndef QLEARN_H
#define QLEARN_H

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stdint.h>

#include "types.h"
#include "spell.h"

// NO POINTERS. this struct is serialized with fwrite
struct QLearner {
    double target_q[NUM_TARGET_STATES][NUM_TARGET_CHOICES];
    uint32_t target_visits[NUM_TARGET_STATES][NUM_TARGET_CHOICES];

    double action_order_q[NUM_ACTION_ORDER_STATES][NUM_ACTION_ORDER_CHOICES];
    uint32_t action_order_visits[NUM_ACTION_ORDER_STATES][NUM_ACTION_ORDER_CHOICES];

    double attack_q[NUM_ATTACK_STATES][NUM_ATTACK_ACTIONS];
    uint32_t attack_visits[NUM_ATTACK_STATES][NUM_ATTACK_ACTIONS];

    double bonus_q[NUM_BONUS_ACTION_STATES][NUM_BONUS_ACTIONS];
    uint32_t bonus_visits[NUM_BONUS_ACTION_STATES][NUM_BONUS_ACTIONS];

    double move_q[NUM_MOVE_STATES][NUM_MOVE_ACTIONS];
    uint32_t move_visits[NUM_MOVE_STATES][NUM_MOVE_ACTIONS];

    double action_attack_spell_q[NUM_ATTACK_SPELL_STATES][NUM_ATTACK_SPELL_ACTIONS];
    uint32_t action_attack_spell_visits[NUM_ATTACK_SPELL_STATES][NUM_ATTACK_SPELL_ACTIONS];

    double bonus_action_attack_spell_q[NUM_ATTACK_SPELL_STATES][NUM_ATTACK_SPELL_ACTIONS];
    uint32_t bonus_action_attack_spell_visits[NUM_ATTACK_SPELL_STATES][NUM_ATTACK_SPELL_ACTIONS];

    double action_heal_spell_q[NUM_HEALING_SPELL_STATES][NUM_HEALING_SPELL_ACTIONS];
    uint32_t action_heal_spell_visits[NUM_HEALING_SPELL_STATES][NUM_HEALING_SPELL_ACTIONS];

    double bonus_action_heal_spell_q[NUM_HEALING_SPELL_STATES][NUM_HEALING_SPELL_ACTIONS];
    uint32_t bonus_action_heal_spell_visits[NUM_HEALING_SPELL_STATES][NUM_HEALING_SPELL_ACTIONS];

    double action_buff_spell_q[NUM_BUFF_SPELL_STATES][NUM_BUFF_SPELL_ACTIONS];
    uint32_t action_buff_spell_visits[NUM_BUFF_SPELL_STATES][NUM_BUFF_SPELL_ACTIONS];

    double bonus_action_buff_spell_q[NUM_BUFF_SPELL_STATES][NUM_BUFF_SPELL_ACTIONS];
    uint32_t bonus_action_buff_spell_visits[NUM_BUFF_SPELL_STATES][NUM_BUFF_SPELL_ACTIONS];

    bool frozen;
    bool learning;
    bool trained;
};

extern const int ACTION_ORDERS[6];

int save_learner(const struct QLearner *l, const char *character_name);
int load_learner(struct QLearner *l, const char *character_name);

int pick_target_action(struct QLearner *l, int state);
int pick_action_order(struct QLearner *l, int state);
int pick_attack_action(struct QLearner *l, int state);
int pick_bonus_action(struct QLearner *l, int state, const int *valid, int num_valid);
int pick_move_action(struct QLearner *l, int state, const int *valid, int num_valid);
int pick_action_attack_spell(struct QLearner *l, int state, const int *valid, int num_valid);
int pick_bonus_action_attack_spell(struct QLearner *l, int state, const int *valid, int num_valid);
int pick_action_heal_spell(struct QLearner *l, int state, const int *valid, int num_valid);
int pick_bonus_action_heal_spell(struct QLearner *l, int state, const int *valid, int num_valid);
int pick_action_buff_spell(struct QLearner *l, int state, const int *valid, int num_valid);
int pick_bonus_action_buff_spell(struct QLearner *l, int state, const int *valid, int num_valid);

void initialize_target_q_table(struct QLearner *l);
void initialize_action_order_q_table(struct QLearner *l);
void initialize_attack_q_table(struct QLearner *l);
void initialize_bonus_action_q_table(struct QLearner *l);
void initialize_move_q_table(struct QLearner *l);
void initialize_action_attack_spell_q_table(struct QLearner *l);
void initialize_bonus_action_attack_spell_q_table(struct QLearner *l);
void initialize_action_heal_spell_q_table(struct QLearner *l);
void initialize_bonus_action_heal_spell_q_table(struct QLearner *l);
void initialize_action_buff_spell_q_table(struct QLearner *l);
void initialize_bonus_action_buff_spell_q_table(struct QLearner *l);

void update_target_q(struct QLearner *l, int state, int action, int next_state, double reward);
void update_action_order_q(struct QLearner *l, int state, int action, int next_state, double reward);
void update_attack_q(struct QLearner *l, int state, int action, int next_state, double reward);
void update_bonus_action_q(struct QLearner *l, int state, int action, int next_state, double reward);
void update_move_q(struct QLearner *l, int state, int action, int next_state, double reward);
void update_action_attack_spell_q(struct QLearner *l, int state, int action, int next_state, double reward);
void update_bonus_action_attack_spell_q(struct QLearner *l, int state, int action, int next_state, double reward);
void update_action_heal_spell_q(struct QLearner *l, int state, int action, int next_state, double reward);
void update_bonus_action_heal_spell_q(struct QLearner *l, int state, int action, int next_state, double reward);
void update_action_buff_spell_q(struct QLearner *l, int state, int action, int next_state, double reward);
void update_bonus_action_buff_spell_q(struct QLearner *l, int state, int action, int next_state, double reward);

int encode_target_state(const struct CharacterSheet *me, struct CharacterSheet **combatants, int combatant_count);
int encode_action_order_state(const struct CharacterSheet *me, const struct CharacterSheet *them);
int encode_attack_state(const struct CharacterSheet *me, const struct CharacterSheet *them);
int encode_bonus_action_state(const struct CharacterSheet *me, const struct CharacterSheet *them);
int encode_move_state(const struct CharacterSheet *me, const struct CharacterSheet *them);
int encode_attack_spell_state(const struct CharacterSheet *me, const struct CharacterSheet *them, struct CharacterSheet **combatants, int combatant_count);
int encode_heal_spell_state(const struct CharacterSheet *me, const struct CharacterSheet *ally);
int encode_buff_spell_state(const struct CharacterSheet *me, const struct CharacterSheet *ally, struct CharacterSheet **combatants, int combatant_count);

double compute_turn_reward(int hp_me_before, int hp_me_after, int hp_them_before, int hp_them_after, int hp_ally_before, int hp_ally_after, bool kill, bool died);

int learner_turn(struct QLearner *l, struct CharacterSheet *actor, struct CharacterSheet *lowest_ally, struct CharacterSheet *target, struct CharacterSheet **combatants, int count);

int hp_bucket(const struct CharacterSheet *character);
int dist_bucket(const struct CharacterSheet *a, const struct CharacterSheet *b);
int spell_slot_bucket(const struct CharacterSheet *sheet);
int nearest_ally_dist_bucket(const struct CharacterSheet *me, const struct CharacterSheet *target, struct CharacterSheet **combatants, int combatant_count);

#endif