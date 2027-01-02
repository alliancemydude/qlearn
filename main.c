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

// settings for frozen learners (it's a lot to explain)
#define OPPONENT_POOL_SIZE 3
static struct QLearner pool[2][OPPONENT_POOL_SIZE][MAX_COMBATANTS];
static int pool_count[2] = {0, 0};

// main settings
bool verbose_mode = false; // see every individual action
bool print_q_table = false; // print all q-tables
bool print_stat_growth = true; // show stat growth between phases
bool q_learning = true; // whether you want q-learning to happen
bool print_q_table_diagnostics = false; // show missed states in a table. combine with verbose mode for hyper-specifics

static int check_team_wipeout(struct CharacterSheet **combatants, int combatant_count) {
    // loop through every team, checking if everyone is dead or not
    bool team0_alive = false;
    bool team1_alive = false;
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

    // otherwise return -1 for no wins
    return -1;
}

static void tick_concentration(struct CharacterSheet *sheet) {
    // reduce a concentration turn every round
    if (sheet->concentration_turns_remaining > 0) {
        sheet->concentration_turns_remaining--;
        if (sheet->concentration_turns_remaining == 0) {
            sheet->concentrating = false;
        }
    }
}

static void tick_buffs(struct CharacterSheet *sheet) {
    // reduce buff turns for all active buffs
    int write = 0;
    for (int i = 0; i < sheet->buff_count; i++) {
        if (sheet->active_buff_turns[i] > 1) {
            sheet->active_buff_turns[i]--;
            if (write != i) {
                safe_copy(sheet->active_buffs[write], MAX_NAME_LEN, sheet->active_buffs[i]);
                sheet->active_buff_turns[write] = sheet->active_buff_turns[i];
            }
            write++;
        }
    }
    sheet->buff_count = write;
}

static void snapshot_team_pool(struct CharacterSheet templates[], int combatant_count, int team) {
    // preserve team pools for stat counting later
    if (pool_count[team] >= OPPONENT_POOL_SIZE) {
        // shift down
        for (int slot = 0; slot < OPPONENT_POOL_SIZE - 1; slot++) {
            for (int i = 0; i < combatant_count; i++) {
                if (templates[i].team != team) {
                    continue;
                }
                pool[team][slot][i] = pool[team][slot + 1][i];
            }
        }
        pool_count[team] = OPPONENT_POOL_SIZE - 1;
    }
    int slot = pool_count[team];
    for (int i = 0; i < combatant_count; i++) {
        if (templates[i].team != team) {
            continue;
        }
        // this is the important part
        pool[team][slot][i] = *(templates[i].learner);
    }
    pool_count[team]++;
}

static void snapshot_stats(struct CharacterSheet templates[], int combatant_count, struct CharacterSheet snapshots[]) {
    // freeze stats to be compared later
    for (int i = 0; i < combatant_count; i++) {
        snapshots[i] = templates[i];
    }
}

static void take_turn(struct CharacterSheet *actor, struct CharacterSheet *target, struct CharacterSheet *lowest_ally, int learning_team, 
    struct CharacterSheet **combatants, int combatant_count) {

    // if there is no learner, choose random actions
    if (!q_learning || actor->learner == NULL) {
        act(choose_random_action(), actor, target, lowest_ally, NULL, combatants, combatant_count);
        return;
    }
    struct QLearner *learner = actor->learner;

    // determine 
    if (learning_team == -1) {
        // evaluate, both teams frozen
        learner->frozen = true;
        learner->learning = false;
    } else if (actor->team == learning_team) {
        // active learning team
        learner->frozen = false;
        learner->learning = true;
    } else if (learner->trained) {
        // trained previously, not learning this phase = frozen
        learner->frozen = true;
        learner->learning = false;
    } else {
        // not learning & not trained get a random baseline
        act(choose_random_action(), actor, target, lowest_ally, NULL, combatants, combatant_count);
        return;
    }

    int target_state = encode_target_state(actor, combatants, combatant_count);
    int chosen_target_index = pick_target_action(learner, target_state);

    target = get_target_by_action(actor, combatants, combatant_count, chosen_target_index);

    if (target == NULL) {
        return;
    }
    int hp_before_them = target->hp;
    int hp_before_me = actor->hp;
    int hp_before_lowest = 0;
    if (lowest_ally != NULL) {
        hp_before_lowest = lowest_ally->hp;
    }

    learner_turn(learner, actor, lowest_ally, target, combatants, combatant_count);

    bool kill = false;
    bool died = false;
    if (target->hp < 1) {
        kill = true;
    }
    if (actor->hp < 1) {
        died = true;
    }

    int hp_after_lowest = 0;
    if (lowest_ally != NULL) {
        hp_after_lowest = lowest_ally->hp;
    }

    double reward = compute_turn_reward(hp_before_me, actor->hp, hp_before_them, target->hp, hp_before_lowest, hp_after_lowest, kill, died);

    int next_target_state = encode_target_state(actor, combatants, combatant_count);
    update_target_q(learner, target_state, chosen_target_index, next_target_state, reward);
}

static int play_one_game(struct CharacterSheet templates[], int combatant_count, int learning_team, bool use_learners_team0, bool use_learners_team1) {
    // make a copy of the characters per game
    struct CharacterSheet working[MAX_COMBATANTS];
    struct CharacterSheet *combatants[MAX_COMBATANTS];

    // Decide the pool slot for each team that's frozen trained
    int pool_slot[2] = {0, 0};
    for (int t = 0; t < 2; t++) {
        if (pool_count[t] > 0) {
            pool_slot[t] = rand() % pool_count[t];
        }
    }

    int turn_count = 0;
    const int max_turns = 500;

    // assign working
    for (int i = 0; i < combatant_count; i++) {
        working[i] = templates[i];
        combatants[i] = &working[i];
        working[i].learner = templates[i].learner;
    }

    // zero stat fields
    for (int i = 0; i < combatant_count; i++) {
        working[i] = templates[i];
        working[i].num_weapon_attacks = 0;
        working[i].num_weapon_hits = 0;
        working[i].num_spell_attacks = 0;
        working[i].num_spell_hits = 0;
        working[i].num_dashes = 0;
        working[i].num_go_to_enemy = 0;
        working[i].num_go_to_ally = 0;
        working[i].num_go_away_from_enemy = 0;
        working[i].num_stay_put = 0;
        working[i].damage_dealt = 0;
        working[i].damage_taken = 0;
        working[i].healing_done = 0;
        working[i].buffs_cast = 0;
        working[i].buff_bonus_damage = 0;
        combatants[i] = &working[i];
    }

    // apply learner selection
    for (int i = 0; i < combatant_count; i++) {
        int team = working[i].team;
        bool use_learners = false;
        if (team == 0) {
            use_learners = use_learners_team0;
        } else {
            use_learners = use_learners_team1;
        } 
        if (!use_learners) {
            working[i].learner = NULL;
        } else if (team != learning_team && learning_team != -1 && pool_count[team] > 0) {
            working[i].learner = &pool[team][pool_slot[team]][i];
        } else {
            working[i].learner = templates[i].learner;
        }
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
        if (combatants[i]->team == 0) {
            combatants[i]->x = roll(40); // 0-40
            combatants[i]->y = 80 + roll(40); // 80-120
        } else {
            combatants[i]->x = 80 + roll(40); // 80-120
            combatants[i]->y = 80 + roll(40); // 80-120
        }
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
            struct CharacterSheet *target = find_nearest_enemy(combatants, combatant_count, actor);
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

        // concentration & buff ticks
        for (int i = 0; i < combatant_count; i++) {
            tick_concentration(combatants[i]);
            tick_buffs(combatants[i]);
        }


        if (verbose_mode) {
            printf("\n");
        }
    }

    if (verbose_mode) {
        printf("\n=== Game stats ===\n");
        for (int i = 0; i < combatant_count; i++) {
            struct CharacterSheet *c = combatants[i];
            if (c->num_weapon_attacks > 0 || c->num_spell_attacks > 0) {
                printf("%s: weapon %d/%d hit, spell %d/%d hit, dashes %d, toward %d, away %d, ally %d, stay %d\n",
                       c->name, c->num_weapon_hits, c->num_weapon_attacks, c->num_spell_hits, c->num_spell_attacks,
                       c->num_dashes, c->num_go_to_enemy, c->num_go_away_from_enemy, c->num_go_to_ally, c->num_stay_put);
            }
        }
    }

    // update global stats

    if (combat_continuing) {
        winner = -1;
    }

    if (winner == -1) {
        //printf("[WARN] game hit turn limit without wipeout\n");
    }

    // keep accumulating stats
    for (int i = 0; i < combatant_count; i++) {
        templates[i].num_weapon_attacks += combatants[i]->num_weapon_attacks;
        templates[i].num_weapon_hits += combatants[i]->num_weapon_hits;
        templates[i].num_spell_attacks += combatants[i]->num_spell_attacks;
        templates[i].num_spell_hits += combatants[i]->num_spell_hits;
        templates[i].num_dashes += combatants[i]->num_dashes;
        templates[i].num_go_to_enemy += combatants[i]->num_go_to_enemy;
        templates[i].num_go_to_ally += combatants[i]->num_go_to_ally;
        templates[i].num_go_away_from_enemy += combatants[i]->num_go_away_from_enemy;
        templates[i].num_stay_put += combatants[i]->num_stay_put;
        templates[i].damage_dealt += combatants[i]->damage_dealt;
        templates[i].damage_taken += combatants[i]->damage_taken;
        templates[i].healing_done += combatants[i]->healing_done;
        templates[i].buffs_cast += combatants[i]->buffs_cast;
        templates[i].buff_bonus_damage += combatants[i]->buff_bonus_damage;
    }

    return winner;

    
}

static float evaluate_team_vs_random(struct CharacterSheet templates[], int combatant_count, int team, int num_games) {
    int wins = 0;
    for (int i = 0; i < num_games; i++) {
        int winner = play_one_game(templates, combatant_count, -1, team == 0, team == 1);
        if (winner == team) {
            wins++;
        }
    }
    return (float)wins / num_games;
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

        snapshot_team_pool(templates, combatant_count, finished_team);

        printf("Phase %d (team%d learns) done: learner win rate %.1f%% (%d/%d)\n", finished_phase, finished_team, 100.0 * (*recent_wins) / (*recent_games), *recent_wins, *recent_games);

        // show off what that phase learned over 1000 games
        float vs_random_percent = evaluate_team_vs_random(templates, combatant_count, finished_team, 1000);
        printf("Phase %d (team%d learns) win rate against random enemies after: %.1f%%\n\n", finished_phase, finished_team, vs_random_percent * 100.0);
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
        int winner = play_one_game(templates, combatant_count, -1, use_learners, use_learners);

        // use old format for now, eventually change this
        if (winner == 0) {
            team0_wins++;
        } else {
            team1_wins++;
        }
    }

    print_win_summary(team0_wins, team1_wins, num_matches);
}

static void print_stat_changes(struct CharacterSheet current[], struct CharacterSheet snapshot[], int combatant_count, const char *label) {
    printf("\n=== Stat changes: %s ===\n", label);

    // compute team totals once
    int team_total_damage[2] = {0, 0};
    int team_total_damage_taken[2] = {0, 0};
    int team_total_healing[2] = {0, 0};

    for (int i = 0; i < combatant_count; i++) {
        int team = current[i].team;
        team_total_damage[team] += current[i].damage_dealt - snapshot[i].damage_dealt;
        team_total_damage_taken[team] += current[i].damage_taken - snapshot[i].damage_taken;
        team_total_healing[team] += current[i].healing_done - snapshot[i].healing_done;
    }

    // print character stats with share of team
    bool printed_space = false;
    for (int i = 0; i < combatant_count; i++) {
        // add an extra space for different teams
        if (current[i].team == 1 && printed_space == false) {
            printf("\n");
            printed_space = true;
        }
        int weapon_attacks = current[i].num_weapon_attacks - snapshot[i].num_weapon_attacks;
        int weapon_hits = current[i].num_weapon_hits - snapshot[i].num_weapon_hits;
        int spell_attacks = current[i].num_spell_attacks - snapshot[i].num_spell_attacks;
        int spell_hits = current[i].num_spell_hits - snapshot[i].num_spell_hits;
        int dashes = current[i].num_dashes - snapshot[i].num_dashes;
        int go_to_enemy = current[i].num_go_to_enemy - snapshot[i].num_go_to_enemy;
        int go_to_ally = current[i].num_go_to_ally - snapshot[i].num_go_to_ally;
        int go_away = current[i].num_go_away_from_enemy - snapshot[i].num_go_away_from_enemy;
        int stay = current[i].num_stay_put - snapshot[i].num_stay_put;

        int damage_dealt = current[i].damage_dealt - snapshot[i].damage_dealt;
        int damage_taken = current[i].damage_taken - snapshot[i].damage_taken;
        int healing_done = current[i].healing_done - snapshot[i].healing_done;
        int buffs_cast = current[i].buffs_cast - snapshot[i].buffs_cast;
        int buff_bonus_damage = current[i].buff_bonus_damage - snapshot[i].buff_bonus_damage;

        int total_movement = go_to_enemy + go_to_ally + go_away + stay;
        int team = current[i].team;

        float damage_share = 0.0f;
        if (team_total_damage[team] > 0) {
            damage_share = 100.0f * damage_dealt / team_total_damage[team];
        }
        float damage_taken_share = 0.0f;
        if (team_total_damage_taken[team] > 0) {
            damage_taken_share = 100.0f * damage_taken / team_total_damage_taken[team];
        }
        float healing_share = 0.0f;
        if (team_total_healing[team] > 0) {
            healing_share = 100.0f * healing_done / team_total_healing[team];
        }

        printf("%s (team %d):\n", current[i].name, team);
        printf("  weapon attacks: %d (hits: %d", weapon_attacks, weapon_hits);
        if (weapon_attacks > 0) {
            printf(", %.1f%%", 100.0 * weapon_hits / weapon_attacks);
        }
        printf(")\n");
        printf("  spell attacks: %d (hits: %d", spell_attacks, spell_hits);
        if (spell_attacks > 0) {
            printf(", %.1f%%", 100.0 * spell_hits / spell_attacks);
        }
        printf(")\n");
        printf("  buffs cast: %d (bonus damage: %d)\n", buffs_cast, buff_bonus_damage);
        printf("  dashes: %d\n", dashes);
        if (total_movement > 0) {
            printf("  moves: toward-enemy %.1f%%, away %.1f%%, ally %.1f%%, stay %.1f%%\n", 100.0 * go_to_enemy / total_movement,
                100.0 * go_away / total_movement,
                100.0 * go_to_ally / total_movement,
                100.0 * stay / total_movement);
        } else {
            printf("  moves: (none)\n");
        }
        printf("\n");
        printf("  damage dealt: %d (%.1f%% of team)\n", damage_dealt, damage_share);
        printf("  damage taken: %d (%.1f%% of team)\n", damage_taken, damage_taken_share);
        printf("  healing done: %d (%.1f%% of team)\n", healing_done, healing_share);
        printf("\n");
    }
}

static void print_target_table(const char *name, const struct QLearner *learner) {
    printf("\n%s targeting Q-table:\n", name);
    printf("                               en_0 en_1\n");
    for (int s = 0; s < NUM_TARGET_STATES; s++) {
        int temp = s;
        int enemy_1_distance = temp % 4;
        temp /= 4;
        int enemy_1_hp = temp % 3;
        temp /= 3;
        int enemy_0_distance = temp % 4;
        temp /= 4;
        int enemy_0_hp = temp % 3;
        temp /= 3;
        int my_hp = temp;

        printf("state %2d (me=%d en_0 hp=%d en_0 dist=%d en_1 hp=%d en_1 dist=%d):", s, my_hp, enemy_0_hp, enemy_0_distance, enemy_1_hp, enemy_1_distance);
        for (int a = 0; a < NUM_TARGET_CHOICES; a++) {
            printf(" %5.2f", learner->target_q[s][a]);
        }
        printf("\n");
    }
}

static void print_action_order_table(const char *name, const struct QLearner *learner) {
    printf("\n%s action-order Q-table:\n", name);
    printf("                                     123   132   213   231   312   321\n");
    for (int s = 0; s < NUM_ACTION_ORDER_STATES; s++) {
        int tmp = s;
        int prone = tmp % 2; 
        tmp /= 2;
        int dist = tmp % 4; 
        tmp /= 4;
        int their_hp = tmp % 3; 
        tmp /= 3;
        int my_hp = tmp;

        printf("state %2d (me=%d them=%d dist=%d prone=%d):", s, my_hp, their_hp, dist, prone);
        for (int a = 0; a < NUM_ACTION_ORDER_CHOICES; a++) {
            printf(" %5.2f", learner->action_order_q[s][a]);
        }
        printf("\n");
    }
}

static void print_attack_slot_table(const char *name, const struct QLearner *learner) {
    printf("\n%s attack-slot Q-table:\n", name);
    printf("                                        wpn  shove  dash  dodge  spell  disengage\n");
    for (int s = 0; s < NUM_ATTACK_STATES; s++) {
        int tmp = s;
        int buffed = tmp % 2;
        tmp /= 2;
        int prone = tmp % 2; 
        tmp /= 2;
        int dist = tmp % 4; 
        tmp /= 4;
        int their_hp = tmp % 3;
        tmp /= 3;
        int my_hp = tmp;

        printf("state %2d (me=%d them=%d dist=%d prone=%d buffed=%d):", s, my_hp, their_hp, dist, prone, buffed);
        for (int a = 0; a < NUM_ATTACK_ACTIONS; a++) {
            printf(" %5.2f", learner->attack_q[s][a]);
        }
        printf("\n");
    }
}

static void print_bonus_action_table(const char *name, const struct QLearner *learner) {
    printf("\n%s bonus action Q-table:\n", name);
    printf("                                                  off   spell  potion  dis    dash\n");
    for (int s = 0; s < NUM_BONUS_ACTION_STATES; s++) {
        int tmp = s;
        int buffed = tmp % 2;
        tmp /= 2;
        int able = tmp % 2; 
        tmp /= 2;
        int dis = tmp % 2; 
        tmp /= 2;
        int prone = tmp % 2; 
        tmp /= 2;
        int dist = tmp % 4; 
        tmp /= 4;
        int their_hp = tmp % 3; 
        tmp /= 3;
        int my_hp = tmp;

        printf("state %2d (me=%d them=%d dist=%d prone=%d dis=%d able=%d buffed=%d):", s, my_hp, their_hp, dist, prone, dis, able, buffed);
        for (int a = 0; a < NUM_BONUS_ACTIONS; a++) {
            printf(" %5.2f", learner->bonus_q[s][a]);
        }
        printf("\n");
    }
}

static void print_move_table(const char *name, const struct QLearner *learner) {
    printf("\n%s move Q-table:\n", name);
    printf("                                        toward away ally none\n");
    for (int s = 0; s < NUM_MOVE_STATES; s++) {
        int tmp = s;
        int disengaging = tmp % 2;
        tmp /= 2;
        int prone = tmp % 2;
        tmp /= 2;
        int dist = tmp % 4;
        tmp /= 4;
        int their_hp = tmp % 3;
        tmp /= 3;
        int my_hp = tmp;

        printf("state %2d (me=%d them=%d dist=%d prone=%d disengaging=%d):", s, my_hp, their_hp, dist, prone, disengaging);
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
    initialize_target_q_table(l);
    initialize_action_order_q_table(l);
    initialize_attack_q_table(l);
    initialize_bonus_action_q_table(l);
    initialize_move_q_table(l);
    initialize_action_attack_spell_q_table(l);
    initialize_bonus_action_attack_spell_q_table(l);
    initialize_action_heal_spell_q_table(l);
    initialize_bonus_action_heal_spell_q_table(l);
    initialize_action_buff_spell_q_table(l);
    initialize_bonus_action_buff_spell_q_table(l);
    l->frozen = false;
    l->learning = true;
    l->trained = false;
}

int main(void) {
    // assign random seeds
    srand(time(NULL));

    // make teams and count variables
    char *team_0[] = {"fighter", "barbarian", "sorcerer", "warlock"};
    char *team_1[] = {"paladin", "rogue", "wizard", "cleric"};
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
    int num_learning_stages = 12;
    int train_phase_length = 10000;
    int eval_phase_length = 1000;
    int before_after_game_amount = 1000;
    int total_games = num_learning_stages * 2 * train_phase_length + eval_phase_length;

    // create a q-table for each (unique) combatant
    static struct QLearner learners[MAX_COMBATANTS];
    int unique_name_count = 0;
    char unique_names[MAX_COMBATANTS][MAX_NAME_LEN];

    for (int i = 0; i < combatant_count; i++) {
        struct QLearner *learner = NULL;
        for (int j = 0; j < unique_name_count; j++) {
            if (strcmp(unique_names[j], templates[i].name) == 0) {
                learner = &learners[j];
                break;
            }
        }
        if (learner == NULL) {
            learner = &learners[unique_name_count];
            strcpy(unique_names[unique_name_count], templates[i].name);
            unique_name_count++;
            if (!load_learner(learner, templates[i].name)) {
                initialize_learner(learner);
            }
        }
        templates[i].learner = learner;
    }

    // print diagnostics
    if (print_q_table_diagnostics) {
    // per-character q-tables
        for (int i = 0; i < combatant_count; i++) {
            // skip nulls and untrained
            if (templates[i].learner == NULL || !templates[i].learner->trained) {
                continue;
            }
            q_table_diagnostics_target(templates[i].name, templates[i].learner);
            q_table_diagnostics_action_order(templates[i].name, templates[i].learner);
            q_table_diagnostics_attack(templates[i].name, templates[i].learner);
            q_table_diagnostics_bonus_action(templates[i].name, templates[i].learner);
            q_table_diagnostics_move(templates[i].name, templates[i].learner);
            q_table_diagnostics_action_attack_spell(templates[i].name, templates[i].learner);
            q_table_diagnostics_bonus_action_attack_spell(templates[i].name, templates[i].learner);
            q_table_diagnostics_action_healing_spell(templates[i].name, templates[i].learner);
            q_table_diagnostics_bonus_action_healing_spell(templates[i].name, templates[i].learner);
            q_table_diagnostics_action_buff_spell(templates[i].name, templates[i].learner);
            q_table_diagnostics_bonus_action_buff_spell(templates[i].name, templates[i].learner);
        }
        return 0;
    }

    // track wins and game amounts
    int team0_wins = 0;
    int team1_wins = 0;
    int recent_games = 0;
    int recent_wins = 0;
    int learning_team = 0;

    // make sheets for stat comparisons
    struct CharacterSheet zero_snapshot[MAX_COMBATANTS];
    struct CharacterSheet post_before[MAX_COMBATANTS];
    snapshot_stats(templates, combatant_count, zero_snapshot);

    // play the before matches to show team growth
    printf("\n");
    if (q_learning && !verbose_mode) {
        run_show_matches(templates, combatant_count, before_after_game_amount, false);

        if (print_stat_growth) {
            snapshot_stats(templates, combatant_count, post_before);
            print_stat_changes(post_before, zero_snapshot, combatant_count, "before-matches (random policy)");
        }
    }
    printf("\n");

    if (verbose_mode) {
        print_stat_growth = false;
        total_games = 1;
        learning_team = -1;
    }

    // the training loop
    for (int game_index = 0; game_index < total_games; game_index++) {
        if (!verbose_mode) {
            advance_phase(game_index, train_phase_length, num_learning_stages, templates, combatant_count, &learning_team, &recent_wins, &recent_games);
        }

        int winner = play_one_game(templates, combatant_count, learning_team, true, true);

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

    if (q_learning && !verbose_mode) {
        // show stats from before & training
        struct CharacterSheet pre_after[MAX_COMBATANTS];
        snapshot_stats(templates, combatant_count, pre_after);

        // show the end matches
        run_show_matches(templates, combatant_count, before_after_game_amount, true);

        // keep the stats
        struct CharacterSheet post_after[MAX_COMBATANTS];
        snapshot_stats(templates, combatant_count, post_after);

        // print stats
        if (print_stat_growth) {
            print_stat_changes(post_after, pre_after, combatant_count, "after-matches (trained policy)");
        }
        if (print_q_table) {
            // per-character q-tables
            for (int i = 0; i < combatant_count; i++) {
                // skip nulls
                if (!learners[i].trained) {
                    continue;
                }
                print_target_table(templates[i].name, templates[i].learner);
                print_action_order_table(templates[i].name, templates[i].learner);
                print_attack_slot_table(templates[i].name, templates[i].learner);
                print_bonus_action_table(templates[i].name, templates[i].learner);
                print_move_table(templates[i].name, templates[i].learner);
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