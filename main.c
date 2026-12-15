#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "types.h"
#include "util.h"
#include "character.h"
#include "weapon.h"
#include "combat.h"
#include "movement.h"
#include "spell.h"
#include "qlearn.h"

bool verbose_mode = false;
bool debug_mode = false;
int game_amount = 10000;

bool q_learning = true;
double epsilon = 0.1;
double alpha = 0.1; // learning rate
double gamma = 0.95; // discount, how much future q values matter

// possible action choices:
// 1 = attack, 2 = bonus action, 3 = move

int choose_action(struct CharacterSheet *sheet) {
    // For now, always random. Later, connect this to a learning model
    // 1 = attack, 2 = bonus action, 3 = move
    int actions[] = {123, 132, 213, 231, 312, 321};
    int action_order = roll(6) - 1;

    // temporary print statement for testing
    if (verbose_mode) {
        printf("%s chose %d\n", sheet->name, actions[action_order]);
        printf("\n");
    }
    
    return actions[action_order];
}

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

void act(int actionorder, struct CharacterSheet *attacker, struct CharacterSheet *defender, bool is_learner) {
    // Reset effects
    attacker->prone = false;
    attacker->dodging = false;
    attacker->has_reaction = true;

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
            if (is_learner) {
                int attack_state = encode_attack_state(attacker, defender);
                int attack_action = pick_attack_action(attack_state, epsilon);
                int hp_me_before = attacker->hp;
                int hp_them_before = defender->hp;

                execute_attack_slot_action(attack_action, attacker, defender);
                
                double attack_reward = (double)(hp_them_before - defender->hp) - (double)(hp_me_before - attacker->hp);
                int next_attack_state = encode_attack_state(attacker, defender);

                update_attack_q(attack_state, attack_action, next_attack_state, attack_reward, alpha, gamma);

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
            move(attacker, defender);
            if (defender->attack_of_opportunity && defender->has_reaction) {
                attack(defender, attacker);
                defender->has_reaction = false;
            }
            defender->attack_of_opportunity = false;
        }
        digit /= 10;


    }
}

int main(void) {
    // seed battles
    srand(time(NULL));

    // make the character sheets
    struct CharacterSheet player1_template;
    struct CharacterSheet player2_template;
    if (!make_character("spattle", &player1_template)) {
        return 1;
    }
    if (!make_character("dummy", &player2_template)) {
        return 1;
    }
    player1_template.team = 0;
    player2_template.team = 1;

    // load weapons and spells
    if (!load_all_weapons("weapons.txt")) {
        return 1;
    }
    if (!load_all_spells()) {
        return 1;
    }

    // print character sheets
    print_character_sheet(&player1_template);
    printf("\n");
    print_character_sheet(&player2_template);

    // track player wins
    int player1_wins = 0;
    int player2_wins = 0;

    int num_games = game_amount;
    if (verbose_mode) {
        num_games = 1;
    }
    int total_games = num_games;
    int game_index = 0;
    int recent_games = 0;
    int recent_wins = 0;

    // create the q-learning table
    initialize_q_table();
    initialize_attack_q_table();

    // do games
    while (num_games != 0) {
        // reset HP, items, and spell slots
        struct CharacterSheet player1 = player1_template;
        struct CharacterSheet player2 = player2_template;
        
        // build the combatant list
        struct CharacterSheet *combatants[8];
        int combatant_count = 2;
        combatants[0] = &player1;
        combatants[1] = &player2;

        // roll initiative
        for (int i = 0; i < combatant_count; i++) {
            combatants[i]->initiative = roll(20) + ability_modifier(combatants[i]->dexterity);
        }

        // make the turn order
        int turn_order[8];
        for (int i = 0; i < combatant_count; i++) {
            turn_order[i] = i;
        }

        // sort turn order by initiative, descending (bubble sort. booo)
        for (int i = 0; i < combatant_count - 1; i++) {
            for (int j = 0; j < combatant_count - 1 - i; j++) {
                int a = turn_order[j];
                int b = turn_order[j + 1];
                bool swap = false;

                // swap if the next combatant has a higher initiative
                if (combatants[a]->initiative < combatants[b]->initiative) {
                    swap = true;
                } else if (combatants[a]->initiative == combatants[b]->initiative) {
                    // tied, higher dex takes it
                    if (ability_modifier(combatants[a]->dexterity) < ability_modifier(combatants[b]->dexterity)) {
                        swap = true;
                    }
                }

                if (swap) {
                    turn_order[j] = b;
                    turn_order[j + 1] = a;
                }
            }
        }

        // print out initiative order
        if (verbose_mode) {
            printf("Initiative order:\n");
            for (int i = 0; i < combatant_count; i++) {
                struct CharacterSheet *c = combatants[turn_order[i]];
                printf(" %s: %d]\n", c->name, c->initiative);
            }
            printf("\n");
        }

        // place characters at random
        for (int i = 0; i < combatant_count; i++) {
            combatants[i]->x = roll(DEFAULT_MAP_SIZE);
            combatants[i]->y = roll(DEFAULT_MAP_SIZE);
        }

        // game parameters
        bool combat_continuing = true;
        int winner = -1;

        // combat loop
        while (combat_continuing) {
            for (int i = 0; i < combatant_count; i++) {
                // choose the first character, in order of initiative
                int actor_index = turn_order[i];
                struct CharacterSheet *actor = combatants[actor_index];
                if (actor->hp < 1) {
                    continue;
                }

                // find target, for now the first living enemy
                struct CharacterSheet *target = NULL;
                for (int j = 0; j < combatant_count; j++) {
                    // skip allies
                    if (combatants[j]->team == actor->team) {
                        continue;
                    }
                    
                    // skip the dead
                    if (combatants[j]->hp < 1) {
                        continue;
                    }

                    target = combatants[j];
                    break;
                }

                // stop if there are no enemies left
                if (target == NULL) {
                    combat_continuing = false;
                    winner = actor->team;
                    break;
                }

                // (finally) take their turn
                if (q_learning) {
                    learner_turn(actor, target, alpha, gamma, epsilon);
                } else {
                    int actionorder = choose_action(actor);
                    act(actionorder, actor, target, false);
                }

                // check if either team is dead
                bool team0_living = false;
                bool team1_living = false;
                for (int j = 0; j < combatant_count; j++) {
                    if (combatants[j]->hp > 0) {
                        if (combatants[j]->team == 0) {
                            team0_living = true;
                        } else {
                            team1_living = true;
                        }
                    }
                }
                if (!team0_living) {
                    combat_continuing = false;
                    winner = 1;
                    break;
                }
                if (!team1_living) {
                    combat_continuing = false;
                    winner = 0;
                    break;
                }
            }
        }

        // track wins
        if (winner == 1) {
            player1_wins++;
        } else if (winner == 2) {
            player2_wins++;
        }

        // track q-learning
        if (q_learning) {
            // Logging
            recent_games++;
            if (winner == 1) {
                recent_wins++;
            }
            if (recent_games == 100) {
                printf("Games %d-%d: learner win rate %.1f%%\n",
                    game_index - 99, game_index,
                    100.0 * recent_wins / recent_games);
                recent_wins = 0;
                recent_games = 0;
            }
        }
        
        game_index++;
        num_games--;

        if (verbose_mode) {
            printf("\n");
            printf("----------\n");
            printf("\n");
        }
    }

    float player1_percent = (float)player1_wins / total_games;
    float player2_percent = (float)player2_wins / total_games;

    printf("Wins percentage for %s: %5.1f%% %d / %d\n", player1_template.name, player1_percent * 100.0f, player1_wins, total_games);
    printf("Wins percentage for %s: %5.1f%% %d / %d\n", player2_template.name, player2_percent * 100.0f, player2_wins, total_games);

    if (q_learning) {
        printf("\nLearned Q-table:\n");
            printf("               order  wpn  shove  dash  dodge  spell\n");
            for (int s = 0; s < NUM_ATTACK_STATES; s++) {
                int my_hp = s / 9;
                int their_hp = (s / 3) % 3;
                int dist = s % 3;
                printf("state %2d (me=%d them=%d dist=%d):", s, my_hp, their_hp, dist);
                for (int a = 0; a < NUM_ATTACK_ACTIONS; a++) {
                    printf(" %5.2f", attack_q[s][a]);
                }
                printf("\n");
            }
    }

    return 0;
}