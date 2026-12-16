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
bool eval_debug = false;

bool q_learning = false;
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

void act(int actionorder, struct CharacterSheet *attacker, struct CharacterSheet *defender, struct QLearner *learner) {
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
            if (learner != NULL) {
                int attack_state = encode_attack_state(attacker, defender);
                int attack_action = pick_attack_action(learner, attack_state, epsilon);
                int hp_me_before = attacker->hp;
                int hp_them_before = defender->hp;

                execute_attack_slot_action(attack_action, attacker, defender);
                
                double attack_reward = (double)(hp_them_before - defender->hp) - (double)(hp_me_before - attacker->hp);
                int next_attack_state = encode_attack_state(attacker, defender);

                update_attack_q(learner, attack_state, attack_action, next_attack_state, attack_reward, alpha, gamma);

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
                int move_action = pick_move_action(learner, move_state, epsilon);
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
                update_move_q(learner, move_state, move_action, next_move_state, move_reward, alpha, gamma);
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

int main(void) {
    // seed battles
    srand(time(NULL));

    // make the character sheets
    struct CharacterSheet team0_template;
    struct CharacterSheet team1_template;
    if (!make_character("spattle", &team0_template)) {
        return 1;
    }
    if (!make_character("leowarrin", &team1_template)) {
        return 1;
    }
    team0_template.team = 0;
    team1_template.team = 1;

    // load weapons and spells
    if (!load_all_weapons("weapons.txt")) {
        return 1;
    }
    if (!load_all_spells()) {
        return 1;
    }

    // print character sheets
    print_character_sheet(&team0_template);
    printf("\n");
    print_character_sheet(&team1_template);

    // game amount
    int train_phase_length = 20000;
    int eval_phase_length = 4000;
    int total_games = train_phase_length * 2 + eval_phase_length;

    // track all important variables
    int team0_wins = 0;
    int team1_wins = 0;
    int num_games = total_games;
    if (verbose_mode) {
        num_games = 1;
    }
    int game_index = 0;
    int recent_games = 0;
    int recent_wins = 0;

    // reset team learning
    bool team0_trained = false;
    bool team1_trained = false;
    int learning_team = 0;

    // create the q-learning table
    struct QLearner learner0;
    struct QLearner learner1;
    initialize_q_table(&learner0);
    initialize_attack_q_table(&learner0);
    initialize_move_q_table(&learner0);
    initialize_q_table(&learner1);
    initialize_attack_q_table(&learner1);
    initialize_move_q_table(&learner1);

    // do games
    while (num_games != 0) {
        // change learning phases
        if (game_index == train_phase_length) {
            team0_trained = true;
            learning_team = 1;
            recent_wins = 0;
            recent_games = 0;
        } else if (game_index == train_phase_length * 2) {
            team1_trained = true;
            learning_team = -1;
            recent_wins = 0;
            recent_games = 0;
        }

        // reset HP, items, and spell slots
        struct CharacterSheet team0 = team0_template;
        struct CharacterSheet team1 = team1_template;
        
        // build the combatant list
        struct CharacterSheet *combatants[MAX_COMBATANTS];
        int combatant_count = 2;
        combatants[0] = &team0;
        combatants[1] = &team1;

        // roll initiative
        for (int i = 0; i < combatant_count; i++) {
            combatants[i]->initiative = roll(20) + ability_modifier(combatants[i]->dexterity);
        }

        // make the turn order
        int turn_order[MAX_COMBATANTS];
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
                printf(" %s: %d\n", c->name, c->initiative);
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
                    struct QLearner *actor_learner = NULL;
                    bool use_learner = false;

                    if (learning_team == -1) {
                        // both are frozen, use trained policy
                        if (actor->team == 0) {
                            actor_learner = &learner0;
                        } else { 
                            actor_learner = &learner1;
                        }
                        actor_learner->frozen = true;
                        use_learner = true;

                    } else if (actor->team == learning_team) {
                        // team that is currently learning
                        if (actor->team == 0) {
                            actor_learner = &learner0;
                        } else { 
                            actor_learner = &learner1;
                        }
                        actor_learner->frozen = false;
                        use_learner = true;
                    } else if (actor->team == 0 && team0_trained) {
                        // trained before, freeze
                        actor_learner = &learner0;
                        actor_learner->frozen = true;
                        use_learner = true;
                        
                    } else if (actor->team == 1 && team1_trained) {
                        // trained before, freeze
                        actor_learner = &learner1;
                        actor_learner->frozen = true;
                        use_learner = true;
                    }

                    if (use_learner) {
                        if (eval_debug && learning_team == -1 && game_index % 100 == 0) {
                            printf("game %d: %s (team %d) frozen=%d\n", game_index, actor->name, actor->team, actor_learner->frozen);
                        }
                        learner_turn(actor_learner, actor, target, alpha, gamma, epsilon);
                    } else {
                        // untrained team, random actions
                        int actionorder = choose_action(actor);
                        act(actionorder, actor, target, NULL);
                    }
                    
                } else {
                    int actionorder = choose_action(actor);
                    act(actionorder, actor, target, NULL);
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
        if (winner == 0) {
            team0_wins++;
        } else if (winner == 1) {
            team1_wins++;
        }

        // track q-learning
        if (q_learning) {
            recent_games++;

            // incriment if the learner won
            bool learner_won = false;
            if (learning_team == -1) {
                learner_won = (winner == 0);
            } else {
                learner_won = (winner == learning_team);
            }
            if (learner_won) {
                recent_wins++;
            }

            if (recent_games == 100) {
                if (learning_team == -1) {
                    printf("Games %d-%d (EVAL): team0 win rate %.1f%%\n", game_index - 99, game_index, 100.0 * recent_wins / recent_games);
                } else {
                    printf("Games %d-%d: learner win rate %.1f%%\n", game_index - 99, game_index, 100.0 * recent_wins / recent_games);
                }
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

    float team0_percent = (float)team0_wins / total_games;
    float team1_percent = (float)team1_wins / total_games;

    printf("Wins percentage for %s: %5.1f%% %d / %d\n", team0_template.name, team0_percent * 100.0f, team0_wins, total_games);
    printf("Wins percentage for %s: %5.1f%% %d / %d\n", team1_template.name, team1_percent * 100.0f, team1_wins, total_games);

    if (q_learning) {
        // players
        printf("\nPlayer action-order Q-table:\n");
        printf("                123   132   213   231   312   321\n");
        for (int s = 0; s < NUM_STATES; s++) {
            int my_hp = s / 3;
            int their_hp = s % 3;
            printf("state %2d (me=%d them=%d):", s, my_hp, their_hp);
            for (int a = 0; a < NUM_ACTIONS; a++) {
                printf(" %5.2f", learner0.q_table[s][a]);
            }
            printf("\n");
        }

        // NPCs
        printf("\nNPC action-order Q-table:\n");
        printf("                          123   132   213   231   312   321\n");
        for (int s = 0; s < NUM_STATES; s++) {
            int my_hp = s / 3;
            int their_hp = s % 3;
            printf("state %2d (me=%d them=%d):", s, my_hp, their_hp);
            for (int a = 0; a < NUM_ACTIONS; a++) {
                printf(" %5.2f", learner1.q_table[s][a]);
            }
            printf("\n");
        }

        // players
        printf("\nPlayer attack-slot Q-table:\n");
        printf("                               wpn  shove  dash  dodge  spell\n");
        for (int s = 0; s < NUM_ATTACK_STATES; s++) {
            int my_hp = s / 9;
            int their_hp = (s / 3) % 3;
            int dist = s % 3;
            printf("state %2d (me=%d them=%d dist=%d):", s, my_hp, their_hp, dist);
            for (int a = 0; a < NUM_ATTACK_ACTIONS; a++) {
                printf(" %5.2f", learner0.attack_q[s][a]);
            }
            printf("\n");
        }

        
        // NPCs
        printf("\nNPC attack-slot Q-table:\n");
        printf("                               wpn  shove  dash  dodge  spell\n");
        for (int s = 0; s < NUM_ATTACK_STATES; s++) {
            int my_hp = s / 9;
            int their_hp = (s / 3) % 3;
            int dist = s % 3;
            printf("state %2d (me=%d them=%d dist=%d):", s, my_hp, their_hp, dist);
            for (int a = 0; a < NUM_ATTACK_ACTIONS; a++) {
                printf(" %5.2f", learner1.attack_q[s][a]);
            }
            printf("\n");
        }
    }

    return 0;
}