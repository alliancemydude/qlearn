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

bool verbose_mode = false;
bool debug_mode = false;
int game_amount = 1000;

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

void act(int actionorder, struct CharacterSheet *attacker, struct CharacterSheet *defender) {
    // Reset effects
    attacker->prone = false; // make sure to change this when movement is added
    attacker->dodging = false;

    int digit = 100;
    for (int i = 0; i < 3; i++) {
        if (defender->hp < 1) {
            break;
        }
        int current_action = (actionorder / digit) % 10;

        if (current_action == 1) {
            // attack/action

            // for now, pick randomly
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
            } else if (action == 4) {
                // Dodge
                attacker->dodging = true;
            } else if (action == 5) {
                // Cast a spell
                cast_random_spell(attacker, defender);
            }

        } else if (current_action == 2) {
            // bonus action
            bonus_action(attacker, defender);
        } else if (current_action == 3) {
            // move
            if (debug_mode) {
                printf("Trying to move\n");
            }
            move(attacker, defender);
            if (debug_mode) {
                printf("Passed trying to move\n");
            }
        }
        digit /= 10;
    }
}

int main(void) {
    // Seed battles
    srand(time(NULL));

    // Populate the structs
    struct CharacterSheet player1_template;
    struct CharacterSheet player2_template;

    if (!make_character("spattle", &player1_template)) {
        return 1;
    }
    if (!make_character("frost giant", &player2_template)) {
        return 1;
    }
    if (debug_mode) {
        printf("Passed populating the characters\n");
    }

    if (!load_all_weapons("weapons.txt")) {
        return 1;
    }
    if (!load_all_spells()) {
        return 1;
    }
    if (debug_mode) {
        printf("Passed populating the weapons\n");
    }

    // Print character sheets
    print_character_sheet(&player1_template);
    printf("\n");
    print_character_sheet(&player2_template);

    // Player wins
    int player1_wins = 0;
    int player2_wins = 0;

    int num_games = game_amount;
    if (verbose_mode) {
        num_games = 1;
    }
    int total_games = num_games;

    // Do games
    while (num_games != 0) {
        // Reset HP, items, and spell slots
        struct CharacterSheet player1 = player1_template;
        struct CharacterSheet player2 = player2_template;

        // Roll initiative (for now, force different numbers. change later)
        int player1_initiative = 0;
        int player2_initiative = 0;
        while (player1_initiative == player2_initiative) {
            player1_initiative = roll(20) + ability_modifier(player1.dexterity);
            player2_initiative = roll(20) + ability_modifier(player2.dexterity);
        }
        if (verbose_mode) {
            printf("%s rolled a %d for initiative\n", player1.name, player1_initiative);
            printf("%s rolled a %d for initiative\n", player2.name, player2_initiative);
            printf("\n");
        }
        if (debug_mode) {
            printf("Passed rolling initiative\n");
        }
        
        // Reset action order
        int player1_actionorder = 0;
        int player2_actionorder = 0;

        // randomly place the characters
        player1.x = roll(DEFAULT_MAP_SIZE);
        player1.y = roll(DEFAULT_MAP_SIZE);

        player2.x = roll(DEFAULT_MAP_SIZE);
        player2.y = roll(DEFAULT_MAP_SIZE);
        

        // Alternate turns
        bool both_alive = true;
        int winner = 0;

        while (both_alive) {
            if (player1_initiative > player2_initiative) {
                // Player 1 acts, then player 2
                player1_actionorder = choose_action(&player1);
                if (debug_mode) {
                    printf("Passed choosing an action\n");
                }
                act(player1_actionorder, &player1, &player2);
                if (debug_mode) {
                    printf("Passed making an action\n");
                }

                // Check if anyone has died
                if (player2.hp < 1) {
                    both_alive = false;
                    winner = 1;
                    break;
                }

                player2_actionorder = choose_action(&player2);
                if (debug_mode) {
                    printf("Passed choosing an action\n");
                }
                act(player2_actionorder, &player2, &player1);
                if (debug_mode) {
                    printf("Passed making an action\n");
                }

                // Check if anyone has died
                if (player1.hp < 1) {
                    both_alive = false;
                    winner = 2;
                    break;
                }


            } else if (player1_initiative < player2_initiative) {
                // Player 2 acts, then player 1
                player2_actionorder = choose_action(&player2);
                if (debug_mode) {
                    printf("Passed choosing an action\n");
                }
                act(player2_actionorder, &player2, &player1);
                if (debug_mode) {
                    printf("Passed making an action\n");
                }

                // Check if anyone has died
                if (player1.hp < 1) {
                    both_alive = false;
                    winner = 2;
                    break;
                }

                player1_actionorder = choose_action(&player1);
                if (debug_mode) {
                    printf("Passed choosing an action\n");
                }
                act(player1_actionorder, &player1, &player2);
                if (debug_mode) {
                    printf("Passed making an action\n");
                }

                // Check if anyone has died
                if (player2.hp < 1) {
                    both_alive = false;
                    winner = 1;
                    break;
                }
            }
            
        }
        if (winner == 1) {
            player1_wins++;
        } else if (winner == 2) {
            player2_wins++;
        }
        if (debug_mode) {
            printf("Passed calculating a winner\n");
        }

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

    return 0;
}