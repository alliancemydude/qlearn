#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include "turn.h"
#include "util.h"
#include "types.h"
#include "qlearn.h"
#include "combat.h"
#include "movement.h"
#include "spell.h"
#include "weapon.h"

static const struct PotionInfo POTIONS[] = {
    {"potion of healing",          2,  2},
    {"potion of greater healing",  4,  4},
    {"potion of superior healing", 8,  8},
    {"potion of supreme healing", 10, 20},
    {NULL, 0, 0},
};

void execute_attack_slot_action(int action_id, struct CharacterSheet *attacker, struct CharacterSheet *defender, struct CharacterSheet *lowest_ally, 
    struct QLearner *learner, struct CharacterSheet **combatants, int count) {
    if (action_id == 0) {
        // weapon attack
        for (int a = 0; a < attacker->attacks_per_turn; a++) {
            attack(attacker, defender, count, combatants);
        }
    } else if (action_id == 1) {
        // shove
        int distance = get_distance(attacker, defender);
        if (distance > 5) {
            if (verbose_mode) {
                printf("        %s tried to shove %s, but was too far away\n", attacker->name, defender->name);
            }
            return;
        }
        
        int attacker_roll = ability_modifier(attacker->strength) + roll(20);
        int defender_stat = ability_modifier(defender->strength);
        if (ability_modifier(defender->dexterity) > defender_stat) {
            defender_stat = ability_modifier(defender->dexterity);
        }
        int defender_roll = roll(20) + defender_stat;
        if (attacker_roll > defender_roll) {
            defender->prone = true;
            if (verbose_mode) {
                printf("        %s shoved %s\n", attacker->name, defender->name);
            }
        } else {
            if (verbose_mode) {
                printf("        %s failed to shove %s\n", attacker->name, defender->name);
            }
        }
    } else if (action_id == 2) {
        // dash
        attacker->num_dashes++;
        move(attacker, defender, learner, combatants, count);
    } else if (action_id == 3) {
        // dodge
        attacker->dodging = true;
        if (verbose_mode) {
            printf("        %s is dodging\n", attacker->name);
        }
    } else if (action_id == 4) {
        // spell
        if (learner != NULL) {
            bool hurt_ally = lowest_ally && lowest_ally->hp < lowest_ally->max_hp;

            if (hurt_ally && can_cast_spells_of_type(attacker, 1, SPELL_HEALING)) {
                cast_learned_heal_spell(attacker, lowest_ally, 1, learner, count, combatants);
            } else if (can_cast_spells_of_type(attacker, 1, SPELL_BUFF)) {
                cast_learned_buff_spell(attacker, lowest_ally, 1, learner, count, combatants);
            } else if (can_cast_spells_of_type(attacker, 1, SPELL_ATTACK)){
                cast_learned_attack_spell(attacker, defender, 1, learner, count, combatants);
            } else {
                if (verbose_mode) {
                    printf("        %s has no usable action spells\n", attacker->name);
                }
                return;
            }
        
        } else {
            cast_random_spell(attacker, defender, lowest_ally, 1, count, combatants);
        }
    } else if (action_id == 5) {
        // disengage
        attacker->disengaging = true;
        if (verbose_mode) {
            printf("        %s is disengaging\n", attacker->name);
        }
    }
}

void execute_bonus_action_slot_action(int action_id, struct CharacterSheet *attacker, struct CharacterSheet *defender, struct CharacterSheet *lowest_ally, 
    struct QLearner *learner, struct CharacterSheet **combatants, int count) {
    if (action_id == 0) {
        // off-hand attack

        // check if off-hand attacks are valid
        char main_name[MAX_NAME_LEN];
        first_weapon(attacker->weapons, main_name, sizeof(main_name));
        char off_name[MAX_NAME_LEN];
        second_weapon(attacker->weapons, off_name, sizeof(off_name));
        bool has_offhand = false;
        bool main_usable = !(main_name[0] == '\0' || strcmp(main_name, "none") == 0);
        bool off_usable = !(off_name[0] == '\0' || strcmp(off_name, "none") == 0);
        if (main_usable && off_usable) {
            struct Weapon main_w;
            if (find_weapon(main_name, &main_w)) {
                bool needs_both_hands = list_contains(main_w.properties, "two-handed") || main_w.versatile_die_num > 0;
                if (!needs_both_hands) {
                    has_offhand = true;
                }
            }
        }

        // attack
        if (!has_offhand) {
            if (verbose_mode) {
                printf("        %s has no off-hand weapon\n", attacker->name);
            }
            return;
        }

        struct Weapon off_w;
        if (!get_weapon_slot(attacker->weapons, 1, &off_w)) {
            return;
        }
        attack_with_weapon(attacker, defender, &off_w, true, count, combatants);
    } else if (action_id == 1) {
        // cast a spell
        bool has_spells = can_cast_spells(attacker, 2);

        if (!has_spells) {
            if (verbose_mode) {
                printf("        %s has no bonus action spells\n", attacker->name);
            }
            return;
        }
        if (learner != NULL) {
            bool hurt_ally = lowest_ally && lowest_ally->hp < lowest_ally->max_hp;

            if (hurt_ally && can_cast_spells_of_type(attacker, 2, SPELL_HEALING)) {
                cast_learned_heal_spell(attacker, lowest_ally, 2, learner, count, combatants);
            } else if (can_cast_spells_of_type(attacker, 2, SPELL_BUFF)) {
                cast_learned_buff_spell(attacker, lowest_ally, 2, learner, count, combatants);
            } else if (can_cast_spells_of_type(attacker, 2, SPELL_ATTACK)){
                cast_learned_attack_spell(attacker, defender, 2, learner, count, combatants);
            } else {
                if (verbose_mode) {
                    printf("        %s has no usable bonus action spells\n", attacker->name);
                }
                return;
            }
        
        } else {
            cast_random_spell(attacker, defender, lowest_ally, 2, count, combatants);
        }
    } else if (action_id == 2) {
        // drink a potion

        // check if valid
        bool has_items = attacker->amount_of_items > 0 && (list_contains(attacker->items, "potion of healing")
                                                    ||  list_contains(attacker->items, "potion of greater healing")
                                                    ||  list_contains(attacker->items, "potion of superior healing")
                                                    ||  list_contains(attacker->items, "potion of supreme healing"));

        if (!has_items) {
            if (verbose_mode) {
                printf("%s has no potions to drink\n", attacker->name);
            }
            return;
        }

        const struct PotionInfo *potion = NULL;
            for (int i = 0; POTIONS[i].name != NULL; i++) {
                if (list_contains(attacker->items, POTIONS[i].name)) {
                    potion = &POTIONS[i];
                    break;
                }
            }
            if (potion == NULL) {
                return;
            }

            int heal = potion->healing_bonus;
            for (int i = 0; i < potion->healing_die; i++) {
                heal += roll(4);
            }
            attacker->hp += heal;

            // prevent healing overflow
            if (attacker->hp > attacker->max_hp) {
                attacker->hp = attacker->max_hp;
            }

            // remove the item
            attacker->amount_of_items--;

            if (verbose_mode) {
                printf("        %s tried to use an invalid bonus action (potion)", attacker->name);
            }

    } else if (action_id == 3) {
        if (strcmp(attacker->class, "rogue") == 0) {
            // disengage
            attacker->disengaging = true;
            if (verbose_mode) {
                printf("        %s is disengaging\n", attacker->name);
            }
        } else if (strcmp(attacker->class, "fighter") == 0 && attacker->has_second_wind) {
            // second wind
            int before = attacker->hp;
            attacker->hp += roll(10);
            attacker->hp += attacker->level;

            // prevent healing overflow
            if (attacker->hp > attacker->max_hp) {
                attacker->hp = attacker->max_hp;
            }

            // subtract overhealing
            attacker->healing_done += attacker->hp - before;

            if (verbose_mode) {
                printf("        %s used second wind to heal for %d\n", attacker->name, attacker->hp - before);
            }

            attacker->has_second_wind = false;
        } else if (strcmp(attacker->class, "bard") == 0 && (attacker->bardic_inspiration_casts > 0)) {
            // cast at the most "immediate ally"
            for (int i = 0; i < count; i++) {
                if (combatants[i] == NULL) {
                    continue;
                }
                if (combatants[i]->team != attacker->team) {
                    continue;
                }
                if (combatants[i]->hp < 1) {
                    continue;
                }
                int bardic_inspiration_die = 0;
                if (attacker->level > 14) {
                    bardic_inspiration_die = 12;
                } else if (attacker->level > 9) {
                    bardic_inspiration_die = 10;
                } else if (attacker->level > 4) {
                    bardic_inspiration_die = 8;
                } else {
                    bardic_inspiration_die = 6;
                }

                combatants[i]->bardic_inspiration += bardic_inspiration_die / 2;
                attacker->bardic_inspiration_casts--;
                break;
            }
        } else {
            if (verbose_mode) {
                printf("        %s tried to use an invalid bonus action (class action)", attacker->name);
            }
        }
        
    } else if (action_id == 4) {
        if (strcmp(attacker->class, "rogue") == 0) {
            // dash
            attacker->num_dashes++;
            move(attacker, defender, learner, combatants, count);
        } else {
            if (verbose_mode) {
                printf("        %s tried to use an invalid bonus action (rogue dash)", attacker->name);
            }
        }
    } else if (action_id == 5) {
        if (strcmp(attacker->class, "rogue") == 0) {
            // hide
            hide(attacker, defender, learner, combatants, count);
        } else {
            if (verbose_mode) {
                printf("        %s tried to use an invalid bonus action (rogue hide)", attacker->name);
            }
        }
    }
}

void act(int actionorder, struct CharacterSheet *attacker, struct CharacterSheet *defender, struct CharacterSheet *lowest_ally, struct QLearner *learner,
    struct CharacterSheet **combatants, int count) {
    // Reset effects
    attacker->dodging = false;
    attacker->has_reaction = true;
    attacker->sneak_attacked_this_turn = false;
    attacker->disengaging = false;
    attacker->has_reaction = true;

    // do hiding checks
    if (attacker->hidden) {
        // loop through every enemy, rolling hiding checks for them
        for (int i = 0; i < count; i++) {
            if (combatants[i] == NULL) {
                continue;
            }
            if (combatants[i]->team == attacker->team) {
                continue;
            }
            if (combatants[i]->hp < 1) {
                continue;
            }
            // for now, simple logic. roll wisdom against rogue dex + proficiency
            int perception_roll = roll(20) + ability_modifier(combatants[i]->wisdom);
            int stealth_roll = roll(20) + ability_modifier(attacker->dexterity) + attacker->proficiency_bonus;
            if (perception_roll >= stealth_roll) {
                attacker->hidden = false;
            }
        }
    }

    if (verbose_mode) {
        printf("%s turn:\n", attacker->name);
    }

    // check if paralyzed. If so, do end of turn and pass
    if (attacker->paralyzed) {
        if (verbose_mode) {
            printf("ACTION:\n");
            printf("        %s is paralyzed!\n", attacker->name);
        }
        end_of_turn(attacker, defender, count, combatants);
        return;
    }


    if (attacker->prone) {
        // getting up takes half movement speed
        attacker->current_movement_speed = attacker->movement_speed / 2;
    } else {
        // attacker is not prone, movement speed stays the same
        attacker->current_movement_speed = attacker->movement_speed;
    }
    attacker->prone = false;

    // check for cunning action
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
            if (verbose_mode) {
                printf("   ACTION:\n");
            }
            action(attacker, defender, lowest_ally, learner, combatants, count);
        } else if (current_action == 2) {
            if (verbose_mode) {
                printf("   BONUS ACTION:\n");
            }
            bonus_action(attacker, defender, lowest_ally, learner, combatants, count);
        } else if (current_action == 3) {
            if (verbose_mode) {
                printf("   MOVEMENT:\n");
            }
            move(attacker, defender, learner, combatants, count);
        }
        digit /= 10;
    }

    // Take end of turn spell effect
    end_of_turn(attacker, defender, count, combatants);
    
}

void action(struct CharacterSheet *attacker, struct CharacterSheet *defender, struct CharacterSheet *lowest_ally, struct QLearner *learner,
    struct CharacterSheet **combatants, int count) {
    if (learner != NULL) {
        int attack_state = encode_attack_state(attacker, defender);
        int attack_action = pick_attack_action(learner, attack_state);
        int hp_me_before = attacker->hp;
        int hp_them_before = defender->hp;
        int hp_ally_before = 0;
        if (lowest_ally != NULL) {
            hp_ally_before = lowest_ally->hp;
        }
        bool kill = false;
        bool died = false;
        int dist_before = get_distance(attacker, defender);

        execute_attack_slot_action(attack_action, attacker, defender, lowest_ally, learner, combatants, count);

        int dist_after = get_distance(attacker, defender);
        int hp_me_after = attacker->hp;
        int hp_them_after = defender->hp;
        int hp_ally_after = 0;
        if (lowest_ally != NULL) {
            hp_ally_after = lowest_ally->hp;
        }
        if (defender->hp < 1) {
            kill = true;
        }
        if (attacker->hp < 1) {
           died = true;
        }

        double attack_reward = compute_turn_reward(hp_me_before, hp_me_after, hp_them_before, hp_them_after, hp_ally_before, hp_ally_after, kill, died);

        // encourage closing distance when dashing
        if (attack_action == 2) {
            attack_reward += (double)(dist_before - dist_after) / 10.0;
        }
        int next_attack_state = encode_attack_state(attacker, defender);
        update_attack_q(learner, attack_state, attack_action, next_attack_state, attack_reward);

    } else {
        int available_action_count = 5;
        if (can_cast_spells(attacker, 1)) {
            available_action_count = 6;
        }
        int action = roll(available_action_count);

        if (action == 1) {
            // Weapon attack
            for (int a = 0; a < attacker->attacks_per_turn; a++) {
                attack(attacker, defender, count, combatants);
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
                if (verbose_mode) {
                    printf("        %s shoved %s\n", attacker->name, defender->name);
                }
            } else {
                if (verbose_mode) {
                    printf("        %s failed to shove %s\n", attacker->name, defender->name);
                }
            }
        } else if (action == 3) {
            // Dash
            attacker->num_dashes++;
            move(attacker, defender, learner, combatants, count);
        } else if (action == 4) {
            // Dodge
            attacker->dodging = true;
            if (verbose_mode) {
                printf("        %s is dodging\n", attacker->name);
            }
        } else if (action == 5) {
            //disengage
            attacker->disengaging = true;
            if (verbose_mode) {
                printf("        %s is disengaging\n", attacker->name);
            }
        } else if (action == 6) {
            // Cast a spell
            cast_random_spell(attacker, defender, lowest_ally, 1, count, combatants);
        }
    }
}

void bonus_action(struct CharacterSheet *attacker, struct CharacterSheet *defender, struct CharacterSheet *lowest_ally, struct QLearner *learner,
    struct CharacterSheet **combatants, int count) {
    int valid[NUM_BONUS_ACTIONS];
    int num_valid = 0;

    // 0 — off-hand attack available
    char main_name[MAX_NAME_LEN];
    first_weapon(attacker->weapons, main_name, sizeof(main_name));

    char off_name[MAX_NAME_LEN];
    second_weapon(attacker->weapons, off_name, sizeof(off_name));

    bool main_usable = !(main_name[0] == '\0' || strcmp(main_name, "none") == 0);
    // fix this later for shield master feat
    bool off_usable  = !(off_name[0]  == '\0' || strcmp(off_name,  "none") == 0) && strcmp(off_name, "shield") == 0;
    bool has_offhand = false;

    if (main_usable && off_usable) {
        struct Weapon main_w;
        if (find_weapon(main_name, &main_w)) {
            bool needs_both_hands = list_contains(main_w.properties, "two-handed") || main_w.versatile_die_num > 0;
            if (!needs_both_hands) {
                has_offhand = true;
            }
        }
    }
    if (has_offhand) {
        valid[num_valid++] = 0;
    }

    // 1 — bonus-action spell available
    if (can_cast_spells(attacker, 2)) {
        valid[num_valid++] = 1;
    }

    // 2 — potion available
    bool has_items = attacker->amount_of_items > 0 &&
                     (list_contains(attacker->items, "potion of healing")
                   || list_contains(attacker->items, "potion of greater healing")
                   || list_contains(attacker->items, "potion of superior healing")
                   || list_contains(attacker->items, "potion of supreme healing"));
    if (has_items) {
        valid[num_valid++] = 2;
    }

    // 3, 4, 5 - cunning actions
    if (strcmp(attacker->class, "rogue") == 0) {
        valid[num_valid++] = 3; // disengage
        valid[num_valid++] = 4; // dash
        valid[num_valid++] = 5; // hide
    }

    // 3 (kinda) second wind
    if (strcmp(attacker->class, "fighter") == 0 && attacker->has_second_wind) {
        valid[num_valid++] = 3; // second wind
    }

    // 3 (also kinda) bardic inspiration
    if (strcmp(attacker->class, "bard") == 0 && attacker->bardic_inspiration_casts > 0) {
        valid[num_valid++] = 3; // bardic inspiration
    }

    if (num_valid == 0) {
        if (verbose_mode) {
            printf("        %s has no valid bonus action\n", attacker->name);
        }
        return;
    }

    // Pick an action from the valid list
    int chosen_id;
    if (learner != NULL) {
        int state = encode_bonus_action_state(attacker, defender);
        int hp_me_before = attacker->hp;
        int hp_them_before = defender->hp;
        int hp_ally_before = 0;
        if (lowest_ally != NULL) {
            hp_ally_before = lowest_ally->hp;
        }
        bool kill = false;
        bool died = false;

        chosen_id = pick_bonus_action(learner, state, valid, num_valid);

        execute_bonus_action_slot_action(chosen_id, attacker, defender, lowest_ally, learner, combatants, count);

        int hp_me_after = attacker->hp;
        int hp_them_after = defender->hp;
        int hp_ally_after = 0;
        if (lowest_ally != NULL) {
            hp_ally_after = lowest_ally->hp;
        }
        if (defender->hp < 1) {
            kill = true;
        }
        if (attacker->hp < 1) {
            died = true;
        }

        double reward = compute_turn_reward(hp_me_before, hp_me_after, hp_them_before, hp_them_after, hp_ally_before, hp_ally_after, kill, died);

        int next_state = encode_bonus_action_state(attacker, defender);
        update_bonus_action_q(learner, state, chosen_id, next_state, reward);
    } else {
        chosen_id = valid[roll(num_valid) - 1];
        execute_bonus_action_slot_action(chosen_id, attacker, defender, lowest_ally, learner, combatants, count);
    }
}

int choose_random_action(void) {
    return ACTION_ORDERS[roll(NUM_ACTION_ORDER_CHOICES) - 1];
}