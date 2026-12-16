#include <stdio.h>
#include <stdbool.h>
#include "turn.h"
#include "util.h"
#include "types.h"
#include "qlearn.h"
#include "combat.h"
#include "movement.h"
#include "spell.h"

void execute_attack_slot_action(int action_id, struct CharacterSheet *attacker, struct CharacterSheet *defender) {
    if (action_id == 0) {
        // weapon attack
        for (int a = 0; a < attacker->attacks_per_turn; a++) {
            attack(attacker, defender);
        }
    } else if (action_id == 1) {
        // shove
        int attacker_roll = ability_modifier(attacker->strength) + roll(20);
        int defender_stat = ability_modifier(defender->strength);
        if (ability_modifier(defender->dexterity) > defender_stat) {
            defender_stat = ability_modifier(defender->dexterity);
        }
        int defender_roll = roll(20) + defender_stat;
        if (attacker_roll > defender_roll) {
            defender->prone = true;
        }
    } else if (action_id == 2) {
        // dash
        move(attacker, defender);
        if (defender->attack_of_opportunity && defender->has_reaction) {
            attack(defender, attacker);
            defender->has_reaction = false;
            defender->attack_of_opportunity = false;
        }
    } else if (action_id == 3) {
        // dodge
        attacker->dodging = true;
    } else if (action_id == 4) {
        // spell
        cast_random_spell(attacker, defender);
    }
}

void act(int actionorder, struct CharacterSheet *attacker, struct CharacterSheet *defender, struct QLearner *learner) {
    // Reset effects
    attacker->prone = false;
    attacker->dodging = false;
    attacker->has_reaction = true;
    attacker->sneak_attacked_this_turn = false;

    int digit = 100;
    for (int i = 0; i < 3; i++) {
        // check if the defender is still alive
        if (defender->hp < 1) {
            break;
        }
        if (attacker->hp < 1) {
            break;
        }
        int current_action = (actionorder / digit) % 10;

        if (current_action == 1) {
            if (learner != NULL) {
                int attack_state = encode_attack_state(attacker, defender);
                int attack_action = pick_attack_action(learner, attack_state);
                int hp_me_before = attacker->hp;
                int hp_them_before = defender->hp;

                execute_attack_slot_action(attack_action, attacker, defender);
                
                double attack_reward = (double)(hp_them_before - defender->hp) - (double)(hp_me_before - attacker->hp);
                int next_attack_state = encode_attack_state(attacker, defender);

                update_attack_q(learner, attack_state, attack_action, next_attack_state, attack_reward);

            } else {
                int action = roll(5);

                if (action == 1) {
                    // Weapon attack
                    for (int a = 0; a < attacker->attacks_per_turn; a++) {
                        attack(attacker, defender);
                    }

                } else if (action == 2) {
                    // Shove
                    int attacker_roll = ability_modifier(attacker->strength) + roll(20);
                    int defender_stat = ability_modifier(defender->strength);
                    if (ability_modifier(defender->dexterity) > defender_stat) {
                        defender_stat = ability_modifier(defender->dexterity);
                    }
                    int defender_roll = defender_stat + roll(20);

                    if (attacker_roll > defender_roll) {
                        // Successful shove, pushed 5 feet and knocked prone
                        // push will be for later
                        defender->prone = true;
                    }

                    
                } else if (action == 3) {
                    // Dash
                    move(attacker, defender);
                    if (defender->attack_of_opportunity && defender->has_reaction) {
                        attack(defender, attacker);
                        defender->has_reaction = false;
                        defender->attack_of_opportunity = false;
                    }
                } else if (action == 4) {
                    // Dodge
                    attacker->dodging = true;
                } else if (action == 5) {
                    // Cast a spell
                    cast_random_spell(attacker, defender);
                }
            }
            
        } else if (current_action == 2) {
            // bonus action
            bonus_action(attacker, defender);
        } else if (current_action == 3) {
            // move
            if (learner != NULL) {
                int move_state = encode_move_state(attacker, defender);
                int move_action = pick_move_action(learner, move_state);
                int hp_me_before = attacker->hp;
                int hp_them_before = defender->hp;
                
                if (move_action == 0) {
                    move_toward(attacker, defender);
                } else {
                    move_away(attacker, defender);
                }
                
                // OA check
                if (defender->attack_of_opportunity && defender->has_reaction) {
                    attack(defender, attacker);
                    defender->has_reaction = false;
                }
                defender->attack_of_opportunity = false;
                
                double move_reward = (double)(hp_them_before - defender->hp) - (double)(hp_me_before - attacker->hp);
                int next_move_state = encode_move_state(attacker, defender);
                update_move_q(learner, move_state, move_action, next_move_state, move_reward);
            } else {
                // random path
                int actionorder = roll(2);
                if (actionorder == 1) move_toward(attacker, defender);
                else move_away(attacker, defender);

                // OA check 
                if (defender->attack_of_opportunity && defender->has_reaction) {
                    attack(defender, attacker);
                    defender->has_reaction = false;
                }
                defender->attack_of_opportunity = false;
            }
        }
        digit /= 10;


    }
}

int choose_action(void) {
    // For now, always random. Later, connect this to a learning model
    // 1 = attack, 2 = bonus action, 3 = move
    return ACTION_ORDERS[roll(6) - 1];
}