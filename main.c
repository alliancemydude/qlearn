#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
#include "types.h"
#include "util.h"
#include "character.h"
#include "weapon.h"
#include "combat.h"
#include "movement.h"
#include "spell.h"
#include "qlearn.h"
#include "turn.h"

bool verbose_mode = false;
bool print_q_table = false;
bool q_learning = true; // whether you want q-learning to happen

static int check_team_wipeout(struct CharacterSheet **combatants, int combatant_count) {
    bool team0_alive = false, team1_alive = false;
    for (int i = 0; i < combatant_count; i++) {
        if (combatants[i]->hp > 0) {
            if (combatants[i]->team == 0) {
                team0_alive = true;
            } else {
                team1_alive = true;
            }
        }
    }

    // return the winning team id
    if (!team0_alive) {
        return 1;
    }
    if (!team1_alive) {
        return 0;
    }

    // return -1 for no wins
    return -1;
}

static void tick_concentration(struct CharacterSheet *sheet) {
    if (sheet->concentration_turns_remaining > 0) {
        sheet->concentration_turns_remaining--;
        if (sheet->concentration_turns_remaining == 0) {
            sheet->concentrating = false;
        }
    }
}

static void take_turn(struct CharacterSheet *actor, struct CharacterSheet *target, struct CharacterSheet *lowest_ally, int learning_team, 
    struct CharacterSheet **combatants, int combatant_count) {
    // No learner, random
    if (!q_learning || actor->learner == NULL) {
        act(choose_random_action(), actor, target, lowest_ally, NULL, combatants, combatant_count);
        return;
    }

    struct QLearner *learner = actor->learner;

    if (learning_team == -1) {
        // evaluate, both teams frozen
        learner->frozen = true;
    } else if (actor->team == learning_team) {
        // active learning team
        learner->frozen = false;
    } else if (learner->trained) {
        // trained previously, not learning this phase = frozen
        learner->frozen = true;
    } else {
        // not learning& not trained get a random baseline
        act(choose_random_action(), actor, target, lowest_ally, NULL, combatants, combatant_count);
        return;
    }

    learner_turn(learner, actor, lowest_ally, target, combatants, combatant_count);
}

static void advance_phase(int game_index, int train_phase_length, int num_learning_stages, struct CharacterSheet *templates,
                          int combatant_count, int *learning_team, int *recent_wins, int *recent_games) {
    // only operate on phase edges
    if (game_index % train_phase_length != 0) {
        return;
    }

    // two teams per stage
    int current_phase = game_index / train_phase_length;
    int total_training_phases = num_learning_stages * 2;

    if (current_phase > 0) {
        int finished_phase = current_phase - 1;
        int finished_team = finished_phase % 2;

        // Mark this team's learners as trained
        for (int i = 0; i < combatant_count; i++) {
            if (templates[i].team == finished_team && templates[i].learner != NULL) {
                templates[i].learner->trained = true;
            }
        }

        printf("Phase %d (team%d learns) done: learner win rate %.1f%% (%d/%d)\n", finished_phase, finished_team, 100.0 * (*recent_wins) / (*recent_games), *recent_wins, *recent_games);
        if (finished_team == 1) {
            printf("\n");
        }
    }

    *recent_wins = 0;
    *recent_games = 0;

    if (current_phase >= total_training_phases) {
        *learning_team = -1;
        return;
    }

    if (current_phase % 2 == 0) {
        *learning_team = 0;
    } else {
        *learning_team = 1;
    }
}

static int play_one_game(struct CharacterSheet templates[], int combatant_count, int learning_team, bool use_learners) {
    // make a copy of the characters per game
    struct CharacterSheet working[MAX_COMBATANTS];
    struct CharacterSheet *combatants[MAX_COMBATANTS];

    int turn_count = 0;
    const int max_turns = 500;

    // assign working
    for (int i = 0; i < combatant_count; i++) {
        working[i] = templates[i];
        if (!use_learners) {
            // preferences are random for the before matches
            working[i].learner = NULL;
        }
        combatants[i] = &working[i];
    }

    // roll initiative
    for (int i = 0; i < combatant_count; i++) {
        combatants[i]->initiative = roll(20) + ability_modifier(combatants[i]->dexterity);
    }

    // turn order
    int turn_order[MAX_COMBATANTS];
    for (int i = 0; i < combatant_count; i++) {
        turn_order[i] = i;
    }

    // bubble sort by initiative, use dexterity for tiebreaks
    for (int i = 0; i < combatant_count - 1; i++) {
        for (int j = 0; j < combatant_count - 1 - i; j++) {
            int a = turn_order[j], b = turn_order[j + 1];
            bool swap = false;
            if (combatants[a]->initiative < combatants[b]->initiative) {
                swap = true;
            } else if (combatants[a]->initiative == combatants[b]->initiative && ability_modifier(combatants[a]->dexterity) < ability_modifier(combatants[b]->dexterity)) {
                swap = true;
            }
            if (swap) {
                turn_order[j] = b; turn_order[j + 1] = a;
            }
        }
    }

    // place characters at random
    for (int i = 0; i < combatant_count; i++) {
        combatants[i]->x = roll(DEFAULT_MAP_SIZE);
        combatants[i]->y = roll(DEFAULT_MAP_SIZE);
    }

    // combat loop
    bool combat_continuing = true;
    int winner = -1;

    while (combat_continuing && turn_count < max_turns) {
        turn_count++;
        if (verbose_mode) {
            printf("Round %d:\n", turn_count);
        }
    
        for (int i = 0; i < combatant_count; i++) {
            struct CharacterSheet *actor = combatants[turn_order[i]];
            if (actor->hp < 1) {
                continue;
            }

            // determine targets
            struct CharacterSheet *target = find_lowest_hp_enemy(combatants, combatant_count, actor);
            struct CharacterSheet *lowest_ally = find_lowest_hp_ally(combatants, combatant_count, actor);
            if (target == NULL) {
                combat_continuing = false;
                winner = actor->team;
                break;
            }

            take_turn(actor, target, lowest_ally, learning_team, combatants, combatant_count);

            // check for team wipeouts
            int wipe = check_team_wipeout(combatants, combatant_count);
            if (wipe >= 0) {
                combat_continuing = false;
                winner = wipe;
                break;
            }
        }

        // concentration ticks
        for (int i = 0; i < combatant_count; i++) {
            tick_concentration(combatants[i]);
        }

        if (verbose_mode) {
            printf("\n");
        }
    }

    if (combat_continuing) {
        winner = -1;
    }

    if (winner == -1) {
        printf("[WARN] game hit turn limit without wipeout\n");
    }

    return winner;

    
}

static void print_win_summary(int team0_wins, int team1_wins, int total_games) {
    float team0_percent = (float)team0_wins / total_games;
    float team1_percent = (float)team1_wins / total_games;
    printf("Team 0 win rate: %5.1f%% %d / %d\n", team0_percent * 100.0f, team0_wins, total_games);
    printf("Team 1 win rate: %5.1f%% %d / %d\n", team1_percent * 100.0f, team1_wins, total_games);
}

static void run_show_matches(struct CharacterSheet templates[], int combatant_count, int num_matches, bool use_learners) {
    int team0_wins = 0;
    int team1_wins = 0;

    for (int i = 0; i < num_matches; i++) {
        // learning_team = -1, all frozen (evaluating)
        int winner = play_one_game(templates, combatant_count, -1, use_learners);

        // use old format for now, eventually change this
        if (winner == 0) {
            team0_wins++;
        } else {
            team1_wins++;
        }
    }

    print_win_summary(team0_wins, team1_wins, num_matches);
}

static void print_action_order_table(const char *name, const struct QLearner *learner) {
    printf("\n%s action-order Q-table:\n", name);
    printf("                          123   132   213   231   312   321\n");
    for (int s = 0; s < NUM_ACTION_ORDER_STATES; s++) {
        int tmp = s;
        int prone    = tmp % 2; tmp /= 2;
        int dist     = tmp % 3; tmp /= 3;
        int their_hp = tmp % 3; tmp /= 3;
        int my_hp    = tmp;

        printf("state %2d (me=%d them=%d dist=%d prone=%d):", s, my_hp, their_hp, dist, prone);
        for (int a = 0; a < NUM_ACTION_ORDER_CHOICES; a++) {
            printf(" %5.2f", learner->action_order_q[s][a]);
        }
        printf("\n");
    }
}

static void print_attack_slot_table(const char *name, const struct QLearner *learner) {
    printf("\n%s attack-slot Q-table:\n", name);
    printf("                               wpn  shove  dash  dodge  spell  disengage\n");
    for (int s = 0; s < NUM_ATTACK_STATES; s++) {
        int tmp = s;
        int prone    = tmp % 2; tmp /= 2;
        int dist     = tmp % 3; tmp /= 3;
        int their_hp = tmp % 3; tmp /= 3;
        int my_hp    = tmp;

        printf("state %2d (me=%d them=%d dist=%d prone=%d):", s, my_hp, their_hp, dist, prone);
        for (int a = 0; a < NUM_ATTACK_ACTIONS; a++) {
            printf(" %5.2f", learner->attack_q[s][a]);
        }
        printf("\n");
    }
}

static void print_bonus_action_table(const char *name, const struct QLearner *learner) {
    printf("\n%s bonus action Q-table:\n", name);
    printf("                               off   spell  potion  dis    dash\n");
    for (int s = 0; s < NUM_BONUS_ACTION_STATES; s++) {
        int tmp = s;
        int prone    = tmp % 2; tmp /= 2;
        int dist     = tmp % 3; tmp /= 3;
        int their_hp = tmp % 3; tmp /= 3;
        int my_hp    = tmp;

        printf("state %2d (me=%d them=%d dist=%d prone=%d):", s, my_hp, their_hp, dist, prone);
        for (int a = 0; a < NUM_BONUS_ACTIONS; a++) {
            printf(" %5.2f", learner->bonus_q[s][a]);
        }
        printf("\n");
    }
}

static void print_move_table(const char *name, const struct QLearner *learner) {
    printf("\n%s move Q-table:\n", name);
    printf("                               toward away ally none\n");
    for (int s = 0; s < NUM_MOVE_STATES; s++) {
        int my_hp = s / 9;
        int their_hp = (s / 3) % 3;
        int dist = s % 3;
        printf("state %2d (me=%d them=%d dist=%d):", s, my_hp, their_hp, dist);
        for (int a = 0; a < NUM_MOVE_ACTIONS; a++) {
            printf(" %5.2f", learner->move_q[s][a]);
        }
        printf("\n");
    }
}

static void log_eval_result(int winner, int learning_team, int *recent_wins, int *recent_games) {
    (*recent_games)++;
    bool learner_won = false;
    if (learning_team == -1) {
        learner_won = (winner == 0);
    } else {
        learner_won = (winner == learning_team);
    }

    if (learner_won) {
        (*recent_wins)++;
    }
}

void initialize_learner(struct QLearner *l) {
    initialize_action_order_q_table(l);
    initialize_attack_q_table(l);
    initialize_bonus_action_q_table(l);
    initialize_move_q_table(l);
    l->frozen = false;
    l->trained = false;
}

int main(void) {
    // assign random seeds
    srand(time(NULL));

    // make teams and count variables
    char *team_0[] = {"spattle", "erie"};
    char *team_1[] = {"leowarrin", "edward"};
    int team_0_count = sizeof(team_0) / sizeof(team_0[0]);
    int team_1_count = sizeof(team_1) / sizeof(team_1[0]);

    // create character sheets of each combatants
    struct CharacterSheet templates[MAX_COMBATANTS];
    int template_index = 0;

    // make each character according to their character sheet
    for (int i = 0; i < team_0_count; i++) {
        if (!make_character(team_0[i], &templates[template_index])) {
            return 1;
        }
        templates[template_index].team = 0;
        template_index++;
    }
    for (int i = 0; i < team_1_count; i++) {
        if (!make_character(team_1[i], &templates[template_index])) {
            return 1;
        }
        templates[template_index].team = 1;
        template_index++;
    }
    int combatant_count = template_index;

    // load weapons and spells
    if (!load_all_weapons("weapons.txt")) {
        return 1;
    }
    if (!load_all_spells()) {
        return 1;
    }

    // print character sheets
    if (verbose_mode) {
        for (int i = 0; i < combatant_count; i++) {
            print_character_sheet(&templates[i]);
            printf("\n");
        }
    }

    // q-learning parameters (dude this is important)
    int num_learning_stages = 6;
    int train_phase_length = 100000;
    int eval_phase_length = 10000;
    int before_after_game_amount = 10000;
    int total_games = num_learning_stages * 2 * train_phase_length + eval_phase_length;

    // create a q-table for each (unique) combatant
    struct QLearner learners[MAX_COMBATANTS];
    int unique_name_count = 0;
    char unique_names[MAX_COMBATANTS][MAX_NAME_LEN];

    if (q_learning) {
        for (int i = 0; i < combatant_count; i++) {
            // look for existing learner for this sheet
            struct QLearner *learner = NULL;
            for (int j = 0; j < unique_name_count; j++) {
                if (strcmp(unique_names[j], templates[i].name) == 0) {
                    learner = &learners[j];
                    break;
                }
            }
            if (learner == NULL) {
                // new sheet, so make a new learner
                learner = &learners[unique_name_count];
                strcpy(unique_names[unique_name_count], templates[i].name);
                unique_name_count++;

                if (load_learner(learner, templates[i].name)) {
                    printf("Loaded Q-tables for %s\n", templates[i].name);
                } else {
                    printf("No saved Q-tables for %s, making a new one\n", templates[i].name);
                    initialize_learner(learner);
                }
            }
            templates[i].learner = learner;
        }
    }

    // track wins and game amounts
    int team0_wins = 0;
    int team1_wins = 0;
    int recent_games = 0;
    int recent_wins = 0;
    int learning_team = 0;

    // play the before matches to show team growth
    printf("\n");
    if (q_learning) {
        run_show_matches(templates, combatant_count, before_after_game_amount, false);
    }
    printf("\n");

    if (verbose_mode) {
        total_games = 1;
    }

    // the training loop
    for (int game_index = 0; game_index < total_games; game_index++) {
        advance_phase(game_index, train_phase_length, num_learning_stages, templates, combatant_count, &learning_team, &recent_wins, &recent_games);

        int winner = play_one_game(templates, combatant_count, learning_team, true);

        if (winner == 0) {
            team0_wins++;
        } else if (winner == 1) {
            team1_wins++;
        }

        if (q_learning) {
            log_eval_result(winner, learning_team, &recent_wins, &recent_games);
        }
    }

    // show team win rates
    if (q_learning && recent_games > 0) {
        printf("Eval done: Team 0 win rate %.1f%% (%d/%d)\n", 100.0 * recent_wins / recent_games, recent_wins, recent_games);
        printf("Eval done: Team 1 win rate %.1f%% (%d/%d)\n", 100.0 * (recent_games - recent_wins) / recent_games, recent_games - recent_wins, recent_games);
        printf("\n");
    }

    if (q_learning) {
        // show the end matches
        run_show_matches(templates, combatant_count, before_after_game_amount, true);
        if (print_q_table) {
            // per-character q-tables
            for (int i = 0; i < combatant_count; i++) {
                // skip nulls
                if (!learners[i].trained) {
                    continue;
                }
                print_action_order_table(templates[i].name, &learners[i]);
                print_attack_slot_table(templates[i].name, &learners[i]);
                print_bonus_action_table(templates[i].name, &learners[i]);
                print_move_table(templates[i].name, &learners[i]);
            }
        }
        for (int i = 0; i < combatant_count; i++) {
            if (templates[i].learner != NULL && templates[i].learner->trained) {
                save_learner(templates[i].learner, templates[i].name);
            }
    }
    } else {
        // if not q-learning, print the win summary
        print_win_summary(team0_wins, team1_wins, total_games);
    }

    return 0;
}