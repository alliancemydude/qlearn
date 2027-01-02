#include "util.h"
#include "combat.h"
#include "movement.h"
#include "spell.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

// file functions
int safe_copy(char *dst, size_t dst_size, const char *src) {
    if (dst_size == 0) {
        return 0;
    }
    size_t i = 0;
    while (i + 1 < dst_size && src[i] != '\0') {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
    return src[i] == '\0';
}

int read_line(FILE *file, char *buffer, size_t size) {
    // Return false if at the end of the file or error
    if (fgets(buffer, size, file) == NULL) {
        return 0;
    }

    // Strip end of line and windows \r
    size_t len = strlen(buffer);
    while (len > 0 && (buffer[len - 1] == '\n' || buffer[len - 1] == '\r')) {
        buffer[len - 1] = '\0';
        len--;
    }

    return 1;
}

int read_int_field(FILE *file, int *out) {
    char line[READ_BUFFER_SIZE];
    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    *out = atoi(line);
    return 1;
}

int read_int_list(FILE *file, int *out, int count) {
    char line[READ_BUFFER_SIZE];
    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }

    const char *p = line;
    for (int i = 0; i < count; i++) {
        while (*p == ' ' || *p == '\t' || *p == ',') {
            p++;
        }
        if (*p == '\0') {
            for (int j = i; j < count; j++) {
                out[j] = 0;
            }
            return 1;
        }
        out[i] = atoi(p);
        while (*p && *p != ',') {
            p++;
        }
    }
    return 1;
}

int read_string_field(FILE *file, char *out, size_t out_size) {
    char line[READ_BUFFER_SIZE];
    if (!read_line(file, line, sizeof(line))) {
        return 0;
    }
    if (!safe_copy(out, out_size, line)) {
        printf("Warning: field truncated (source too long)\n");
    }
    return 1;
}

bool list_contains(const char *list, const char *item) {
    if (list[0] == '\0' || strcmp(list, "none") == 0) {
        return false;
    }

    size_t item_len = strlen(item);
    const char *p = list;

    while (*p) {
        while (*p == ',' || *p == ' ' || *p == '\t') p++;   // skip separators
        if (*p == '\0') break;
        const char *start = p;
        while (*p && *p != ',') p++;                          // only comma ends the token
        const char *end = p;
        while (end > start && (end[-1] == ' ' || end[-1] == '\t')) end--;  // trim trailing spaces
        size_t token_len = end - start;
        if (token_len == item_len && strncmp(start, item, token_len) == 0) return true;
    }
    return false;
}

int count_list_items(const char *list) {
    int count = 0;
    char scratch[MAX_NAME_LEN];
    while (get_list_item(list, count, scratch, sizeof(scratch))) {
        count++;
    }
    return count;
}

int get_list_item(const char *list, int n, char *out, size_t out_size) {
    // gets the nth item, returns 0 if not enough items
    for (int i = 0; i <= n; i++) {
        while (*list == ' ' || *list == '\t') {
            list++;
        }
        if (*list == '\0' || strcmp(list, "none") == 0) {
            return 0;
        }

        size_t j = 0;
        while (j < out_size - 1 && list[j] != '\0' && list[j] != ',') {
            out[j] = list[j];
            j++;
        }
        while (j > 0 && (out[j - 1] == ' ' || out[j - 1] == '\t')) {
            j--;
        }
        out[j] = '\0';

        if (i == n) {
            return 1;
        }

        // Advance past the comma
        while (*list && *list != ',') {
            list++;
        }
        if (*list == ',') {
            list++;
        }
    }
    return 0;
}


// combat functions
int save_bonus_for_ability(const struct CharacterSheet *sheet, const char *ability) {
    if (strcmp(ability, "strength") == 0)
        return ability_modifier(sheet->strength);
    if (strcmp(ability, "dexterity") == 0)
        return ability_modifier(sheet->dexterity);
    if (strcmp(ability, "constitution") == 0)
        return ability_modifier(sheet->constitution);
    if (strcmp(ability, "intelligence") == 0)
        return ability_modifier(sheet->intelligence);
    if (strcmp(ability, "wisdom") == 0)
        return ability_modifier(sheet->wisdom);
    if (strcmp(ability, "charisma") == 0)
        return ability_modifier(sheet->charisma);
    return 0;
}

int get_buff_bonus(const struct CharacterSheet *sheet, const char *stat) {
    int bonus = 0;
    for (int i = 0; i < sheet->buff_count; i++) {
        struct Spell sp;
        if (!find_spell(sheet->active_buffs[i], &sp)) {
            continue;
        }
        for (int j = 0; j < sp.buff_stat_count; j++) {
            if (strcmp(sp.buff_stats[j], stat) == 0) {
                bonus += sp.buff_amounts[j];
            }
        }
    }
    return bonus;
}

void end_of_turn(struct CharacterSheet *attacker, struct CharacterSheet *defender, int count, struct CharacterSheet **combatants) {
    if (attacker->vitriolic_sphere_saved == false) {
        // unsuccessful save, take damage
        int damage = 0;
        for (int d = 0; d < 5; d++) {
            damage += roll(4);
        }

        // handle resistance/immunity
        if (list_contains(attacker->immunities, "acid")) {
            damage = 0;
        } else if (list_contains(attacker->resistances, "acid")) {
            damage = damage / 2;
        }

        if (damage > 0) {
            attacker->hp -= damage;
            check_reaction_damaged(defender, attacker, count, combatants);
        }
    }
    if (attacker->enfeebled == true) {
        for (int i = 0; i < count; i++) {
            // find the caster concentrating on ray of enfeeblement
            if (strcmp(combatants[i]->concentrating_on, "ray of enfeeblement") == 0) {
                int roll_num = roll(20) + ability_modifier(attacker->constitution);
                int spell_mod = spellcasting_modifier(combatants[i]);
                int save_dc = 8 + spell_mod + combatants[i]->proficiency_bonus + get_buff_bonus(combatants[i], "spell_dc");
                if (roll_num >= save_dc) {
                    attacker->enfeebled = false;
                }
                break;
            }
        }
    }
    if (attacker->held == true) {
        for (int i = 0; i < count; i++) {
            if (combatants[i]->concentrating && strcmp(combatants[i]->concentrating_on, "hold person") == 0) {
                int roll_num = roll(20) + ability_modifier(attacker->constitution);
                int spell_mod = spellcasting_modifier(combatants[i]);
                int save_dc = 8 + spell_mod + combatants[i]->proficiency_bonus + get_buff_bonus(combatants[i], "spell_dc");
                if (roll_num >= save_dc) {
                    attacker->held = false;
                }
                break;
            }
        }
    }
}


// weapon selection functions
void first_weapon(const char *list, char *out, size_t out_size) {
    while (*list == ' ' || *list == '\t') list++;

    size_t i = 0;
    while (i < out_size - 1 && list[i] != '\0' && list[i] != ',') {
        out[i] = list[i];
        i++;
    }
    while (i > 0 && (out[i - 1] == ' ' || out[i - 1] == '\t')) i--;

    out[i] = '\0';
}

void second_weapon(const char *list, char *out, size_t out_size) {
    // Skip the first item
    while (*list && *list != ',') {
        list++;
    }
    if (*list == ',') {
        list++;
    }

    while (*list == ' ' || *list == '\t') {
        list++;
    }

    size_t i = 0;
    while (i < out_size - 1 && list[i] != '\0' && list[i] != ',') {
        out[i] = list[i];
        i++;
    }
    while (i > 0 && (out[i - 1] == ' ' || out[i - 1] == '\t')) {
        i--;
    }

    out[i] = '\0';
}

void third_weapon(const char *list, char *out, size_t out_size) {
    // Skip the first TWO items
    while (*list && *list != ',') {
        list++;
    }
    if (*list == ',') {
        list++;
    }

    while (*list == ' ' || *list == '\t') {
        list++;
    }

    while (*list && *list != ',') {
        list++;
    }
    if (*list == ',') {
        list++;
    }

    while (*list == ' ' || *list == '\t') {
        list++;
    }

    size_t i = 0;
    while (i < out_size - 1 && list[i] != '\0' && list[i] != ',') {
        out[i] = list[i];
        i++;
    }
    while (i > 0 && (out[i - 1] == ' ' || out[i - 1] == '\t')) {
        i--;
    }

    out[i] = '\0';
}


// math functions
int sign(int n) {
    if (n > 0) {
        return 1;
    }
    if (n < 0) {
        return -1;
    }
    return 0;
}

int roll(int dice) {
    return 1 + (rand() % dice);
}

int get_distance(const struct CharacterSheet *a, const struct CharacterSheet *b) {
    int abs_dx = abs(b->x - a->x);
    int abs_dy = abs(b->y - a->y);
    if (abs_dx > abs_dy) {
        return abs_dx;
    }
    return abs_dy;
}

int point_in_cone(const struct CharacterSheet *origin, const struct CharacterSheet *point, double axis_x, double axis_y, 
    double len, double half_angle_rad) {

    double px = (double)(point->x - origin->x);
    double py = (double)(point->y - origin->y);
    double dist = sqrt(px * px + py * py);

    if (dist > len) {
        return 0;
    }

    if (dist < 1e-6) {
        return 1;   // at the apex, so always inside
    }
    // dot product of (point-origin)
    double dot = (px * axis_x + py * axis_y) / dist;

    // dot = cos(angle between them); angle <= half_angle
    bool angle = dot >= cos(half_angle_rad);
    return angle;
}


// character sheet functions
int ability_modifier(int score) {
    int diff = score - 10;
    if (diff >= 0) {
        return diff / 2;
    }
    return (diff - 1) / 2;
}

int spellcasting_modifier(const struct CharacterSheet *sheet) {
    if (strcmp(sheet->spellcasting_ability, "intelligence") == 0) {
        return ability_modifier(sheet->intelligence);
    }
    if (strcmp(sheet->spellcasting_ability, "wisdom") == 0) {
        return ability_modifier(sheet->wisdom);
    }
    if (strcmp(sheet->spellcasting_ability, "charisma") == 0) {
        return ability_modifier(sheet->charisma);
    }
    if (strcmp(sheet->spellcasting_ability, "none") == 0) {
        return ability_modifier(10);
    }
    return 0;
}


// targeting
int ally_adjacent(struct CharacterSheet *enemy, struct CharacterSheet *actor, struct CharacterSheet **combatants, int combatant_count) {
    for (int i = 0; i < combatant_count; i++) {
        if (combatants[i] == NULL) {
            continue;
        }
        if (combatants[i] == actor) {
            continue;
        }
        if (combatants[i]->team != actor->team) {
            continue;
        }
        if (combatants[i]->hp < 1) {
            continue;
        }
        if (get_distance(combatants[i], enemy) <= 5) {
            return 1;
        }
    }
    return 0;
}

void sort_enemies_for_actor(struct CharacterSheet *actor, struct CharacterSheet **enemies, int enemy_count, struct CharacterSheet **combatants, int combatant_count) {
    bool is_rogue = (strcmp(actor->class, "rogue") == 0);
    for (int i = 0; i < enemy_count - 1; i++) {
        for (int j = 0; j < enemy_count - 1 - i; j++) {
            int a = 0;
            int b = 0;
            if (is_rogue) {
                a = ally_adjacent(enemies[j], actor, combatants, combatant_count);
                b = ally_adjacent(enemies[j + 1], actor, combatants, combatant_count);
            } else {
                a = 0;
                b = 0;
            }
            bool swap = false;
            if (a != b) {
                swap = (a < b);
            } else {
                swap = (hp_bucket(enemies[j]) > hp_bucket(enemies[j + 1]));
            }
            if (swap) {
                struct CharacterSheet *temp = enemies[j];
                enemies[j] = enemies[j + 1];
                enemies[j + 1] = temp;
            }
        }
    }
}

struct CharacterSheet *get_target_by_action(struct CharacterSheet *actor, struct CharacterSheet **combatants, int combatant_count, int action) {
    struct CharacterSheet *enemies[MAX_COMBATANTS];
    int enemy_count = 0;

    // Collect living enemies only
    for (int i = 0; i < combatant_count; i++) {
        if (combatants[i]->team != actor->team && combatants[i]->hp > 0) {
            enemies[enemy_count++] = combatants[i];
        }
    }

    if (enemy_count == 0) {
        return NULL;
    }

    sort_enemies_for_actor(actor, enemies, enemy_count, combatants, combatant_count);

    // Clamp action if fewer enemies remain
    if (action >= enemy_count) {
        action = enemy_count - 1;
    }

    return enemies[action];
}

struct CharacterSheet *find_nearest_enemy(struct CharacterSheet **combatants, int combatant_count, struct CharacterSheet *actor) {
    struct CharacterSheet *nearest = NULL;
    int closest_distance = 1000000;

    for (int i = 0; i < combatant_count; i++) {
        if (combatants[i]->team == actor->team) {
            continue;
        }
        if (combatants[i]->hp < 1) {
            continue;
        }
        // update closest value
        if (nearest == NULL || get_distance(actor, combatants[i]) < closest_distance) {
            nearest = combatants[i];
            closest_distance = get_distance(actor, combatants[i]);
        }
    }
    return nearest;
}

struct CharacterSheet *find_lowest_hp_enemy(struct CharacterSheet **combatants, int combatant_count, struct CharacterSheet *actor) {
    struct CharacterSheet *lowest = NULL;
    int lowest_hp = 1000000;

    for (int i = 0; i < combatant_count; i++) {
        if (combatants[i]->team == actor->team) {
            continue;
        }
        if (combatants[i]->hp < 1) {
            continue;
        }
        // update lowest hp values
        if (lowest == NULL || combatants[i]->hp < lowest_hp) {
            lowest = combatants[i];
            lowest_hp = combatants[i]->hp;
        }
    }
    return lowest;
}

struct CharacterSheet *find_lowest_hp_ally(struct CharacterSheet **combatants, int combatant_count, struct CharacterSheet *actor) {
    struct CharacterSheet *lowest = NULL;
    int lowest_hp = 1000000;

    // loop through every creature
    for (int i = 0; i < combatant_count; i++) {
        if (combatants[i]->team != actor->team) {
            continue;
        }
        if (combatants[i]->hp < 1) {
            continue;
        }
        if (combatants[i] == actor) {
            continue;
        }
        // reset to the lower hp, if found
        if (lowest == NULL || combatants[i]->hp < lowest_hp) {
            lowest = combatants[i];
            lowest_hp = combatants[i]->hp;
        }
    }
    return lowest;
}


// q-tables
void q_table_diagnostics_target(const char *name, const struct QLearner *learner) {
    int visited_states = 0;
    int reachable_states = 0;
    for (int s = 0; s < NUM_TARGET_STATES; s++) {
        // decode
        int temp = s;
        int enemy_1_distance = temp % 4; 
        temp /= 4;
        int enemy_1_hp = temp % 3; 
        temp /= 3;
        int enemy_0_distance = temp % 4; 
        temp /= 4;
        int enemy_0_hp = temp % 3; 
        temp /= 3;
        int enemy_count = temp % 3; 
        temp /= 3;
        // skip structurally impossible
        if (enemy_count == 0 && (enemy_0_hp != 0 || enemy_0_distance != 0 || enemy_1_hp != 0 || enemy_1_distance != 0)) {
            continue;
        }
        if (enemy_count == 1 && (enemy_1_hp != 0 || enemy_1_distance != 0)) {
            continue;
        }
        if (enemy_count == 2 && enemy_0_hp > enemy_1_hp) {
            continue;
        }
        reachable_states++;
        bool any = false;
        for (int a = 0; a < NUM_TARGET_CHOICES; a++) {
            if (learner->target_visits[s][a] > 0) { any = true; break; }
        }
        if (any) visited_states++;
    }
    printf("%s target: %d/%d reachable states visited (%d unvisited)\n", name, visited_states, reachable_states, reachable_states - visited_states);

    if (verbose_mode) {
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
            int enemy_count = temp % 3;
            temp /= 3;
            int my_hp = temp;
            // skip structurally impossible states
            if (enemy_count == 0 && (enemy_0_hp != 0 || enemy_0_distance != 0 || enemy_1_hp != 0 || enemy_1_distance != 0)) {
                continue;
            }
            if (enemy_count == 1 && (enemy_1_hp != 0 || enemy_1_distance != 0)) {
                continue;
            }
            bool any_zero = false;
            for (int a = 0; a < NUM_TARGET_CHOICES; a++) {
                if (learner->target_q[s][a] == 0.0) {
                    any_zero = true;
                }
            }
            if (any_zero) {
                printf("Unvisited state at (me=%d en_count=%d en_0 hp=%d en_0 dist=%d en_1 hp=%d en_1 dist=%d):\n", my_hp, enemy_count, enemy_0_hp, enemy_0_distance, enemy_1_hp, enemy_1_distance);
            }
        }
    }
}

void q_table_diagnostics_action_order(const char *name, const struct QLearner *learner) {
    int visited_states = 0;
    int unvisited_states = 0;
    for (int s = 0; s < NUM_ACTION_ORDER_STATES; s++) {
        bool any = false;
        for (int a = 0; a < NUM_ACTION_ORDER_CHOICES; a++) {
            if (learner->action_order_visits[s][a] > 0) { 
                any = true; 
                break; 
            }
        }
        if (any) {
            visited_states++; 
        } else {
            unvisited_states++;
        }
    }
    printf("%s action-order: %d/%d states visited (%d unvisited)\n", name, visited_states, NUM_ACTION_ORDER_STATES, unvisited_states);
    if (verbose_mode) {
        for (int s = 0; s < NUM_ACTION_ORDER_STATES; s++) {
            int tmp = s;
            int prone = tmp % 2; 
            tmp /= 2;
            int dist = tmp % 4; 
            tmp /= 4;
            int their_hp = tmp % 3; 
            tmp /= 3;
            int my_hp = tmp;
            bool any_zero = false;
            for (int a = 0; a < NUM_ACTION_ORDER_CHOICES; a++) {
                if (learner->action_order_q[s][a] == 0.0) {
                    any_zero = true;
                }
            }
            if (any_zero) {
                printf("Unvisited state at (me=%d them=%d dist=%d prone=%d):\n", my_hp, their_hp, dist, prone);
            }
        }
    }
}

void q_table_diagnostics_attack(const char *name, const struct QLearner *learner) {
    int visited_states = 0;
    int unvisited_states = 0;
    for (int s = 0; s < NUM_ATTACK_STATES; s++) {
        bool any = false;
        for (int a = 0; a < NUM_ATTACK_ACTIONS; a++) {
            if (learner->attack_visits[s][a] > 0) { 
                any = true; 
                break; 
            }
        }
        if (any) {
            visited_states++; 
        } else {
            unvisited_states++;
        }
    }
    printf("%s attack: %d/%d states visited (%d unvisited)\n", name, visited_states, NUM_ATTACK_STATES, unvisited_states);
    if (verbose_mode) {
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
            bool any_zero = false;
            for (int a = 0; a < NUM_ATTACK_ACTIONS; a++) {
                if (learner->attack_q[s][a] == 0.0) {
                    any_zero = true;
                }
            }
            if (any_zero) {
                printf("Unvisited state at (me=%d them=%d dist=%d prone=%d buffed=%d):\n", my_hp, their_hp, dist, prone, buffed);
            }
        }
    }
}

void q_table_diagnostics_bonus_action(const char *name, const struct QLearner *learner) {
    int visited_states = 0;
    int unvisited_states = 0;
    for (int s = 0; s < NUM_BONUS_ACTION_STATES; s++) {
        bool any = false;
        for (int a = 0; a < NUM_BONUS_ACTIONS; a++) {
            if (learner->bonus_visits[s][a] > 0) { 
                any = true; 
                break; 
            }
        }
        if (any) {
            visited_states++; 
        } else {
            unvisited_states++;
        }
    }
    printf("%s bonus action: %d/%d states visited (%d unvisited)\n", name, visited_states, NUM_BONUS_ACTION_STATES, unvisited_states);
    if (verbose_mode) {
        for (int s = 0; s < NUM_BONUS_ACTION_STATES; s++) {
            int tmp = s;
            int buffed = tmp % 2;
            tmp /= 2;
            int can_cast = tmp % 2;
            tmp /= 2;
            int prone = tmp % 2; 
            tmp /= 2;
            int dist = tmp % 4; 
            tmp /= 4;
            int their_hp = tmp % 3; 
            tmp /= 3;
            int my_hp = tmp;
            bool any_zero = false;
            for (int a = 0; a < NUM_BONUS_ACTIONS; a++) {
                if (learner->bonus_q[s][a] == 0.0) {
                    any_zero = true;
                }
            }
            if (any_zero) {
                printf("Unvisited state at (me=%d them=%d dist=%d prone=%d can_cast=%d buffed=%d):\n", my_hp, their_hp, dist, prone, can_cast, buffed);
            }
        }
    }
}

void q_table_diagnostics_move(const char *name, const struct QLearner *learner) {
    int visited_states = 0;
    int unvisited_states = 0;
    for (int s = 0; s < NUM_MOVE_STATES; s++) {
        bool any = false;
        for (int a = 0; a < NUM_MOVE_ACTIONS; a++) {
            if (learner->move_visits[s][a] > 0) { 
                any = true; 
                break; 
            }
        }
        if (any) {
            visited_states++; 
        } else {
            unvisited_states++;
        }
    }
    printf("%s move: %d/%d states visited (%d unvisited)\n", name, visited_states, NUM_MOVE_STATES, unvisited_states);
    if (verbose_mode) {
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
            bool any_zero = false;
            for (int a = 0; a < NUM_MOVE_ACTIONS; a++) {
                if (learner->move_q[s][a] == 0.0) {
                    any_zero = true;
                }
            }
            if (any_zero) {
                printf("Unvisited state at (me=%d them=%d dist=%d prone=%d disengaging=%d):\n", my_hp, their_hp, dist, prone, disengaging);
            }
        }
    }
}

void q_table_diagnostics_action_attack_spell(const char *name, const struct QLearner *learner) {
    int visited_states = 0;
    int unvisited_states = 0;
    for (int s = 0; s < NUM_ATTACK_SPELL_STATES; s++) {
        bool any = false;
        for (int a = 0; a < NUM_ATTACK_SPELL_ACTIONS; a++) {
            if (learner->action_attack_spell_visits[s][a] > 0) { 
                any = true; 
                break; 
            }
        }
        if (any) {
            visited_states++; 
        } else {
            unvisited_states++;
        }
    }
    printf("%s action attack spell: %d/%d states visited (%d unvisited)\n", name, visited_states, NUM_ATTACK_SPELL_STATES, unvisited_states);
    if (verbose_mode) {
        for (int s = 0; s < NUM_ATTACK_SPELL_STATES; s++) {
            int tmp = s;
            int ally_dist = tmp % 4;
            tmp /= 4;
            int buffed = tmp % 2;
            tmp /= 2;
            int slots = tmp % 5;
            tmp /= 5;
            int dist = tmp % 4; 
            tmp /= 4;
            int their_hp = tmp % 3; 
            tmp /= 3;
            int my_hp = tmp;
            bool any_zero = false;
            for (int a = 0; a < NUM_ATTACK_SPELL_ACTIONS; a++) {
                if (learner->action_attack_spell_q[s][a] == 1.0) {
                    any_zero = true;
                }
            }
            if (any_zero) {
                printf("Unvisited state at (me=%d them=%d dist=%d slots=%d buffed=%d ally_dist=%d):\n", my_hp, their_hp, dist, slots, buffed, ally_dist);
            }
        }
    }
}

void q_table_diagnostics_bonus_action_attack_spell(const char *name, const struct QLearner *learner) {
    int visited_states = 0;
    int unvisited_states = 0;
    for (int s = 0; s < NUM_ATTACK_SPELL_STATES; s++) {
        bool any = false;
        for (int a = 0; a < NUM_ATTACK_SPELL_ACTIONS; a++) {
            if (learner->bonus_action_attack_spell_visits[s][a] > 0) { 
                any = true; 
                break; 
            }
        }
        if (any) {
            visited_states++; 
        } else {
            unvisited_states++;
        }
    }
    printf("%s bonus action attack spell: %d/%d states visited (%d unvisited)\n", name, visited_states, NUM_ATTACK_SPELL_STATES, unvisited_states);
    if (verbose_mode) {
        for (int s = 0; s < NUM_ATTACK_SPELL_STATES; s++) {
            int tmp = s;
            int buffed = tmp % 2;
            tmp /= 2;
            int slots = tmp % 5;
            tmp /= 5;
            int dist = tmp % 4; 
            tmp /= 4;
            int their_hp = tmp % 3; 
            tmp /= 3;
            int my_hp = tmp;
            bool any_zero = false;
            for (int a = 0; a < NUM_ATTACK_SPELL_ACTIONS; a++) {
                if (learner->bonus_action_attack_spell_q[s][a] == 1.0) {
                    any_zero = true;
                }
            }
            if (any_zero) {
                printf("Unvisited state at (me=%d them=%d dist=%d slots=%d buffed=%d):\n", my_hp, their_hp, dist, slots, buffed);
            }
        }
    }
}

void q_table_diagnostics_action_healing_spell(const char *name, const struct QLearner *learner) {
    int visited_states = 0;
    int unvisited_states = 0;
    for (int s = 0; s < NUM_HEALING_SPELL_STATES; s++) {
        bool any = false;
        for (int a = 0; a < NUM_HEALING_SPELL_ACTIONS; a++) {
            if (learner->action_heal_spell_visits[s][a] > 0) { 
                any = true; 
                break; 
            }
        }
        if (any) {
            visited_states++; 
        } else {
            unvisited_states++;
        }
    }
    printf("%s action healing spell: %d/%d states visited (%d unvisited)\n", name, visited_states, NUM_HEALING_SPELL_STATES, unvisited_states);
    if (verbose_mode) {
        for (int s = 0; s < NUM_HEALING_SPELL_STATES; s++) {
            int tmp = s;
            int slots = tmp % 5;
            tmp /= 5;
            int dist = tmp % 4; 
            tmp /= 4;
            int ally_hp = tmp % 4; 
            tmp /= 4;
            int my_hp = tmp;
            bool any_zero = false;
            for (int a = 0; a < NUM_HEALING_SPELL_ACTIONS; a++) {
                if (learner->action_heal_spell_q[s][a] == 1.0) {
                    any_zero = true;
                }
            }
            if (any_zero) {
                printf("Unvisited state at (me=%d ally=%d dist=%d slots=%d):\n", my_hp, ally_hp, dist, slots);
            }
        }
    }
}

void q_table_diagnostics_bonus_action_healing_spell(const char *name, const struct QLearner *learner) {
    int visited_states = 0;
    int unvisited_states = 0;
    for (int s = 0; s < NUM_HEALING_SPELL_STATES; s++) {
        bool any = false;
        for (int a = 0; a < NUM_HEALING_SPELL_ACTIONS; a++) {
            if (learner->bonus_action_heal_spell_visits[s][a] > 0) { 
                any = true; 
                break; 
            }
        }
        if (any) {
            visited_states++; 
        } else {
            unvisited_states++;
        }
    }
    printf("%s bonus action heal spell: %d/%d states visited (%d unvisited)\n", name, visited_states, NUM_HEALING_SPELL_STATES, unvisited_states);
    if (verbose_mode) {
        for (int s = 0; s < NUM_HEALING_SPELL_STATES; s++) {
            int tmp = s;
            int slots = tmp % 5;
            tmp /= 5;
            int dist = tmp % 4; 
            tmp /= 4;
            int ally_hp = tmp % 4; 
            tmp /= 4;
            int my_hp = tmp;
            bool any_zero = false;
            for (int a = 0; a < NUM_HEALING_SPELL_ACTIONS; a++) {
                if (learner->bonus_action_heal_spell_q[s][a] == 1.0) {
                    any_zero = true;
                }
            }
            if (any_zero) {
                printf("Unvisited state at (me=%d ally=%d dist=%d slots=%d):\n", my_hp, ally_hp, dist, slots);
            }
        }
    }
}

void q_table_diagnostics_action_buff_spell(const char *name, const struct QLearner *learner) {
    int visited_states = 0;
    int unvisited_states = 0;
    for (int s = 0; s < NUM_BUFF_SPELL_STATES; s++) {
        bool any = false;
        for (int a = 0; a < NUM_BUFF_SPELL_ACTIONS; a++) {
            if (learner->action_buff_spell_visits[s][a] > 0) { 
                any = true; 
                break; 
            }
        }
        if (any) {
            visited_states++; 
        } else {
            unvisited_states++;
        }
    }
    printf("%s action buff spell: %d/%d states visited (%d unvisited)\n", name, visited_states, NUM_BUFF_SPELL_STATES, unvisited_states);
    if (verbose_mode) {
        for (int s = 0; s < NUM_BUFF_SPELL_STATES; s++) {
            int tmp = s;
            int enemies_remaining = tmp % 3;
            tmp /= 3;
            int slots = tmp % 5;
            tmp /= 5;
            int dist = tmp % 4; 
            tmp /= 4;
            int ally_hp = tmp % 4; 
            tmp /= 4;
            int my_hp = tmp;
            bool any_zero = false;
            for (int a = 0; a < NUM_BUFF_SPELL_ACTIONS; a++) {
                if (learner->action_buff_spell_q[s][a] == 1.0) {
                    any_zero = true;
                }
            }
            if (any_zero) {
                printf("Unvisited state at (me=%d ally=%d dist=%d slots=%d enemies_remaining=%d):\n", my_hp, ally_hp, dist, slots, enemies_remaining);
            }
        }
    }
}

void q_table_diagnostics_bonus_action_buff_spell(const char *name, const struct QLearner *learner) {
    int visited_states = 0;
    int unvisited_states = 0;
    for (int s = 0; s < NUM_BUFF_SPELL_STATES; s++) {
        bool any = false;
        for (int a = 0; a < NUM_BUFF_SPELL_ACTIONS; a++) {
            if (learner->bonus_action_buff_spell_visits[s][a] > 0) { 
                any = true; 
                break; 
            }
        }
        if (any) {
            visited_states++; 
        } else {
            unvisited_states++;
        }
    }
    printf("%s bonus action buff spell: %d/%d states visited (%d unvisited)\n", name, visited_states, NUM_BUFF_SPELL_STATES, unvisited_states);
    if (verbose_mode) {
        for (int s = 0; s < NUM_BUFF_SPELL_STATES; s++) {
            int tmp = s;
            int enemies_remaining = tmp % 3;
            tmp /= 3;
            int slots = tmp % 5;
            tmp /= 5;
            int dist = tmp % 4; 
            tmp /= 4;
            int ally_hp = tmp % 4; 
            tmp /= 4;
            int my_hp = tmp;
            bool any_zero = false;
            for (int a = 0; a < NUM_BUFF_SPELL_ACTIONS; a++) {
                if (learner->bonus_action_buff_spell_q[s][a] == 1.0) {
                    any_zero = true;
                }
            }
            if (any_zero) {
                printf("Unvisited state at (me=%d ally=%d dist=%d slots=%d enemies_remaining=%d):\n", my_hp, ally_hp, dist, slots, enemies_remaining);
            }
        }
    }
}