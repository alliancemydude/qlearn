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
#include "turn.h"

bool verbose_mode = false;
bool debug_mode = false;
bool eval_debug = false;

bool print_q_data = true; // whether you want learning output printed
bool print_q_table = false;
bool q_learning = true; // whether you want q-learning to happen
bool before_and_after = true; // whether you want to see the results before & after learning

static struct CharacterSheet *find_first_living_enemy(struct CharacterSheet **combatants, int count, struct CharacterSheet *actor) {
    // loop through every creature
    for (int i = 0; i < count; i++) {
        if (combatants[i]->team == actor->team) {
            continue;
        }
        if (combatants[i]->hp < 1) {
            continue;
        }
        return combatants[i];
    }

    // if no enemies are found, return null
    return NULL;
}

static int check_team_wipeout(struct CharacterSheet **combatants, int count) {
    bool team0_alive = false, team1_alive = false;
    for (int i = 0; i < count; i++) {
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

static void take_turn(struct CharacterSheet *actor, struct CharacterSheet *target, struct QLearner *l0, struct QLearner *l1, int learning_team, bool t0_trained, bool t1_trained) {
    // if not q-learning, take random actions
    if (!q_learning) {
        act(choose_action(), actor, target, NULL);
        return;
    }

    // null learners, random
    if (l0 == NULL && l1 == NULL) {
        act(choose_action(), actor, target, NULL);
        return;
    }

    struct QLearner *learner = NULL;

    if (learning_team == -1) {
        // both sides are frozen
        if (actor->team == 0) {
            learner = l0;
        } else {
            learner = l1;
        }
        learner->frozen = true;
    } else if (actor->team == learning_team) {
        // active learner
        if (actor->team == 0) {
            learner = l0;
        } else {
            learner = l1;
        }
        learner->frozen = false;
    } else if (actor->team == 0 && t0_trained) {
        learner = l0;
        learner->frozen = true;
    } else if (actor->team == 1 && t1_trained) {
        learner = l1;
        learner->frozen = true;
    }

    // if we have an active learner, have them... do their learning
    if (learner != NULL) {
        learner_turn(learner, actor, target);
    } else {
        act(choose_action(), actor, target, NULL);
    }
}

static void advance_phase(int game_index, int train_phase_length, int num_learning_stages, int *learning_team, bool *t0_trained, bool *t1_trained, int *recent_wins, int *recent_games) {
    // Only act on phase boundaries
    if (game_index % train_phase_length != 0) {
        return;
    }

    int current_phase = game_index / train_phase_length;
    int total_training_phases = num_learning_stages * 2;

     if (current_phase > 0 && print_q_data) {
        int finished_phase = current_phase - 1;
        int finished_team = 0;
        if (finished_phase % 2 == 0) {
            finished_team = 0;
         } else {
            finished_team = 1;
         }
        printf("Phase %d (team%d learns) done: learner win rate %.1f%% (%d/%d)\n", finished_phase, finished_team, 100.0 * (*recent_wins) / (*recent_games), *recent_wins, *recent_games);
        if (finished_team == 1) {
            printf("\n");
        }
    }

    // Reset logging counters
    *recent_wins = 0;
    *recent_games = 0;

    // Past all training phases, evaluate
    if (current_phase >= total_training_phases) {
        *learning_team = -1;
        return;
    }

    // Set trained flags: a team is trained once its first phase done
    if (current_phase >= 1) {
        *t0_trained = true;   // team0 learned in phase 0
    }
    if (current_phase >= 2) {
        *t1_trained = true;   // team1 learned in phase 1
    }

    // Alternate, even phases team0 learns, odd phases team1 learns
    if (current_phase % 2 == 0) {
        *learning_team = 0;
    } else {
        *learning_team = 1;
    }
}

static int play_one_game(struct CharacterSheet *team0, struct CharacterSheet *team1, struct QLearner *learner0, struct QLearner *learner1, int learning_team, bool team0_trained, bool team1_trained) {
    // load combatants
    struct CharacterSheet *combatants[MAX_COMBATANTS];
    int combatant_count = 2;
    combatants[0] = team0;
    combatants[1] = team1;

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

    while (combat_continuing) {
        for (int i = 0; i < combatant_count; i++) {
            struct CharacterSheet *actor = combatants[turn_order[i]];
            if (actor->hp < 1) {
                continue;
            }

            struct CharacterSheet *target = find_first_living_enemy(combatants, combatant_count, actor);
            if (target == NULL) {
                combat_continuing = false;
                winner = actor->team;
                break;
            }

            take_turn(actor, target, learner0, learner1, learning_team, team0_trained, team1_trained);

            // check for team wipeouts
            int wipe = check_team_wipeout(combatants, combatant_count);
            if (wipe >= 0) {
                combat_continuing = false;
                winner = wipe;
                break;
            }
        }

        // concentration ticks
        tick_concentration(team0);
        tick_concentration(team1);
    }

    return winner;
}

static void print_win_summary(const struct CharacterSheet *team0, const struct CharacterSheet *team1, int team0_wins, int team1_wins, int total_games) {
    float team0_percent = (float)team0_wins / total_games;
    float team1_percent = (float)team1_wins / total_games;
    printf("Wins percentage for %s: %5.1f%% %d / %d\n", team0->name, team0_percent * 100.0f, team0_wins, total_games);
    printf("Wins percentage for %s: %5.1f%% %d / %d\n", team1->name, team1_percent * 100.0f, team1_wins, total_games);
}

static void run_show_matches(const struct CharacterSheet *team0_template, const struct CharacterSheet *team1_template, struct QLearner *learner0, struct QLearner *learner1, int num_matches) {
    int team0_wins = 0;
    int team1_wins = 0;

    struct CharacterSheet team0 = *team0_template;
    struct CharacterSheet team1 = *team1_template;

    for (int i = 0; i < num_matches; i++) {
        struct CharacterSheet team0 = *team0_template;
        struct CharacterSheet team1 = *team1_template;

        // both frozen, use trained policies
        int winner = play_one_game(&team0, &team1, learner0, learner1, -1, true, true);

        if (winner == 0) {
            team0_wins++;
        } else {
            team1_wins++;
        }
    }
    print_win_summary(&team0, &team1, team0_wins, team1_wins, num_matches);
}

static void print_action_order_table(const char *name, const struct QLearner *learner) {
    printf("\n%s action-order Q-table:\n", name);
    printf("                          123   132   213   231   312   321\n");
    for (int s = 0; s < NUM_STATES; s++) {
        int my_hp = s / 3;
        int their_hp = s % 3;
        printf("state %2d (me=%d them=%d):", s, my_hp, their_hp);
        for (int a = 0; a < NUM_ACTIONS; a++) {
            printf(" %5.2f", learner->q_table[s][a]);
        }
        printf("\n");
    }
}

static void print_attack_slot_table(const char *name, const struct QLearner *learner) {
    printf("\n%s attack-slot Q-table:\n", name);
    printf("                               wpn  shove  dash  dodge  spell\n");
    for (int s = 0; s < NUM_ATTACK_STATES; s++) {
        int my_hp = s / 9;
        int their_hp = (s / 3) % 3;
        int dist = s % 3;
        printf("state %2d (me=%d them=%d dist=%d):", s, my_hp, their_hp, dist);
        for (int a = 0; a < NUM_ATTACK_ACTIONS; a++) {
            printf(" %5.2f", learner->attack_q[s][a]);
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

int main(void) {
    // seed battles
    srand(time(NULL));
    //srand(99);

    // make the character sheets
    struct CharacterSheet team0_template;
    struct CharacterSheet team1_template;
    if (!make_character("spattle", &team0_template)) {
        return 1;
    }
    if (!make_character("erie", &team1_template)) {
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
    int num_learning_stages = 6;
    int train_phase_length = 100000;
    int eval_phase_length = 10000;
    int before_after_game_amount = 10000; // amount of games before/after training
    int total_games = num_learning_stages * 2 * train_phase_length + eval_phase_length;

    // create the q-learning table
    struct QLearner learner0;
    struct QLearner learner1;
    if (q_learning) {
        initialize_q_table(&learner0);
        initialize_attack_q_table(&learner0);
        initialize_move_q_table(&learner0);
        initialize_q_table(&learner1);
        initialize_attack_q_table(&learner1);
        initialize_move_q_table(&learner1);
    }
    
    // track all important variables
    int team0_wins = 0;
    int team1_wins = 0;
    int recent_games = 0;
    int recent_wins = 0;
    bool team0_trained = false;
    bool team1_trained = false;
    int learning_team = 0;

    // play warm-up games to see untrained skill
    printf("\n");
    if (before_and_after) {
        if (!q_learning) {
            printf("Turn on q_learning to enable before and after\n");
        } else {
            // play some "before" matches to see average results
            run_show_matches(&team0_template, &team1_template, NULL, NULL, before_after_game_amount);
        }
    }
    printf("\n");

    // do games and learning
    for (int game_index = 0; game_index < total_games; game_index++) {
        advance_phase(game_index, train_phase_length, num_learning_stages, &learning_team, &team0_trained, &team1_trained, &recent_wins, &recent_games);

        struct CharacterSheet team0 = team0_template;
        struct CharacterSheet team1 = team1_template;

        int winner = play_one_game(&team0, &team1, &learner0, &learner1, learning_team, team0_trained, team1_trained);

        if (winner == 0) {
            team0_wins++;
        } else {
            team1_wins++;
        }

        if (q_learning && print_q_data) {
            log_eval_result(winner, learning_team, &recent_wins, &recent_games);
        }
    }

    if (q_learning && print_q_data && recent_games > 0) {
        printf("Eval done: %s win rate %.1f%% (%d/%d)\n", team0_template.name, 100.0 * recent_wins / recent_games, recent_wins, recent_games);
        printf("Eval done: %s win rate %.1f%% (%d/%d)\n", team1_template.name, 100.0 * (recent_games - recent_wins) / recent_games, (recent_games - recent_wins), recent_games);
        printf("\n");
    }

    if (q_learning) {
        // show refined games
        if (before_and_after) {
            run_show_matches(&team0_template, &team1_template, &learner0, &learner1, before_after_game_amount);
        }

        // show table
        if (print_q_table) {
            print_action_order_table("Player", &learner0);
            print_action_order_table("NPC", &learner1);
            print_attack_slot_table("Player", &learner0);
            print_attack_slot_table("NPC", &learner1);
        }

    } else {
        // deliver the summary for regular matches
        print_win_summary(&team0_template, &team1_template, team0_wins, team1_wins, total_games);
    }

    return 0;
}