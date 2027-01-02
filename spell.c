#include <stdio.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include "spell.h"
#include "util.h"
#include "types.h"
#include "combat.h"

struct Spell spell_table[MAX_SPELLS];
int spell_count = 0;

int find_spell(const char *name, struct Spell *out) {
    for (int i = 0; i < spell_count; i++) {
        if (strcmp(spell_table[i].name, name) == 0) {
            *out = spell_table[i];
            return 1;
        }
    }
    return 0;
}

bool can_cast_spells(const struct CharacterSheet *attacker, int casting_time) {
    int total = count_list_items(attacker->spells);
    int castable_count = 0;

    for (int i = 0; i < total; i++) {
        char spell_name[MAX_NAME_LEN];
        get_list_item(attacker->spells, i, spell_name, sizeof(spell_name));
        struct Spell spell;
        if (!find_spell(spell_name, &spell)) continue;

        if ((spell.level == 0 || attacker->spell_slots[spell.level] > 0)
            && spell.casting_time == casting_time) {
            castable_count++;
        }
    }
    return castable_count > 0;
}

bool can_cast_spells_of_type(const struct CharacterSheet *attacker, int casting_time, int spell_type) {
    int total = count_list_items(attacker->spells);
    for (int i = 0; i < total; i++) {
        char spell_name[MAX_NAME_LEN];
        get_list_item(attacker->spells, i, spell_name, sizeof(spell_name));
        struct Spell spell;
        if (!find_spell(spell_name, &spell)) {
            continue;
        }
        if (spell.type != spell_type) {
            continue;
        }
        if (spell.casting_time != casting_time) {
            continue;
        }
        if (spell.level > 0 && attacker->spell_slots[spell.level] <= 0) {
            continue;
        }
        return true;
    }
    return false;
}

void cast_learned_attack_spell(struct CharacterSheet *attacker, struct CharacterSheet *defender, int action_type, struct QLearner *learner, int count, 
    struct CharacterSheet **combatants) {
    int valid_ids[MAX_SPELLS];
    int num_valid = 0;
    get_valid_spell_ids(attacker, defender, SPELL_ATTACK, action_type, valid_ids, &num_valid);
    if (num_valid == 0) {
        return;
    }

    int state = encode_attack_spell_state(attacker, defender, combatants, count);
    int hp_me_before = attacker->hp;
    int hp_them_before = defender->hp;
    bool kill = false;
    bool died = false;

    int chosen_id;
    if (action_type == 1) {
        chosen_id = pick_action_attack_spell(learner, state, valid_ids, num_valid);
    } else {
        chosen_id = pick_bonus_action_attack_spell(learner, state, valid_ids, num_valid);
    }

    int team_ally_before = 0;
    for (int i = 0; i < count; i++) {
        if (combatants[i] == NULL) {
            continue;
        }
        if (combatants[i] == attacker) {
            continue;
        }
        if (combatants[i]->team != attacker->team) {
            continue;
        }
        if (combatants[i]->hp < 1) {
            continue;
        }
        team_ally_before += combatants[i]->hp;
    }
    
    struct Spell spell = spell_table[chosen_id];
    cast_attack_spell(attacker, defender, &spell, count, combatants);

    int team_ally_after = 0;
    for (int i = 0; i < count; i++) {
        if (combatants[i] == NULL) {
            continue;
        }
        if (combatants[i] == attacker) {
            continue;
        }
        if (combatants[i]->team != attacker->team) {
            continue;
        }
        if (combatants[i]->hp < 1) {
            continue;
        }
        team_ally_after += combatants[i]->hp;
    }

    // reward
    if (defender->hp < 1) {
        kill = true;
    }
    if (attacker->hp < 1) {
        died = true;
    }
    double reward = compute_turn_reward(hp_me_before, attacker->hp, hp_them_before, defender->hp, team_ally_before, team_ally_after, kill, died);

    int next_state = encode_attack_spell_state(attacker, defender, combatants, count);

    if (action_type == 1) {
        update_action_attack_spell_q(learner, state, chosen_id, next_state, reward);
    } else {
        update_bonus_action_attack_spell_q(learner, state, chosen_id, next_state, reward);
    }
}

void cast_learned_heal_spell(struct CharacterSheet *attacker, struct CharacterSheet *lowest_ally, int action_type, struct QLearner *learner, int count, 
    struct CharacterSheet **combatants) {
    (void)count;
    (void)combatants;
    if (lowest_ally == NULL || lowest_ally->hp < 1) {
        return;
    }

    int valid_ids[MAX_SPELLS];
    int num_valid = 0;
    get_valid_spell_ids(attacker, lowest_ally, SPELL_HEALING, action_type, valid_ids, &num_valid);
    if (num_valid == 0) {
        return;
    }

    int state = encode_heal_spell_state(attacker, lowest_ally);
    int hp_me_before = attacker->hp;
    int hp_ally_before = 0;
    if (lowest_ally != NULL) {
        hp_ally_before = lowest_ally->hp;
    }
    bool died = false;

    int chosen_id;
    if (action_type == 1) {
        chosen_id = pick_action_heal_spell(learner, state, valid_ids, num_valid);
    } else {
        chosen_id = pick_bonus_action_heal_spell(learner, state, valid_ids, num_valid);
    }

    struct Spell spell = spell_table[chosen_id];
    cast_healing_spell(attacker, lowest_ally, &spell, count, combatants);

    double reward = compute_turn_reward(hp_me_before, attacker->hp, 0, 0, hp_ally_before, lowest_ally->hp, false, died);

    int next_state = encode_heal_spell_state(attacker, lowest_ally);
    
    if (action_type == 1) {
        update_action_heal_spell_q(learner, state, chosen_id, next_state, reward);
    } else {
        update_bonus_action_heal_spell_q(learner, state, chosen_id, next_state, reward);
    }
}

void cast_learned_buff_spell(struct CharacterSheet *attacker, struct CharacterSheet *lowest_ally, int action_type, struct QLearner *learner, int count,
    struct CharacterSheet **combatants) {
        (void)count;
        (void)combatants;
        if (lowest_ally == NULL || lowest_ally->hp < 1) {
            return;
        }

        int valid_ids[MAX_SPELLS];
        int num_valid = 0;
        get_valid_spell_ids(attacker, lowest_ally, SPELL_BUFF, action_type, valid_ids, &num_valid);
        if (num_valid == 0) {
            return;
        }

        int provisional_state = encode_buff_spell_state(attacker, lowest_ally, combatants, count);

        int chosen_id;
        if (action_type == 1) {
            chosen_id = pick_action_buff_spell(learner, provisional_state, valid_ids, num_valid);
        } else {
            chosen_id = pick_bonus_action_buff_spell(learner, provisional_state, valid_ids, num_valid);
        }

        struct Spell spell = spell_table[chosen_id];

        struct CharacterSheet *buff_target;
        if (spell.range == 0) {
            buff_target = attacker; // self-buff
        } else {
            buff_target = lowest_ally; // ally-buff
        }

        int state = encode_buff_spell_state(attacker, buff_target, combatants, count);

        // note the current status of buffs on the target
        int first_buff_count = buff_target->buff_count;

        cast_buff_spell(attacker, buff_target, &spell, count, combatants);

        // give a reward no matter what, if a buff is applied
        double reward = 0.0;
        if (buff_target->buff_count > first_buff_count) {
            reward += BUFF_CAST_REWARD;
        }

        int next_state = encode_buff_spell_state(attacker, buff_target, combatants, count);

        if (action_type == 1) {
            update_action_buff_spell_q(learner, state, chosen_id, next_state, reward);
        } else {
            update_bonus_action_buff_spell_q(learner, state, chosen_id, next_state, reward);
        }
    }

void cast_random_spell(struct CharacterSheet *attacker, struct CharacterSheet *defender, struct CharacterSheet *lowest_ally, int action_type, int count,
    struct CharacterSheet **combatants) {
    int total = count_list_items(attacker->spells);

    // Build a list of castable spells
    char castable[MAX_SPELLS][MAX_NAME_LEN];
    int castable_count = 0;

    // find available spells
    for (int i = 0; i < total; i++) {
        char spell_name[MAX_NAME_LEN];
        get_list_item(attacker->spells, i, spell_name, sizeof(spell_name));
        struct Spell spell;
        if (!find_spell(spell_name, &spell)) {
            continue;
        }

        // only get spells in range
        int effective_range = spell.range;
        if (spell.range == -1) {
            effective_range = DEFAULT_MELEE_RANGE;
        } else if (effective_range == 0) {
            effective_range = DEFAULT_MAP_SIZE;
        }
        int dist = 0;
        if (spell.type == SPELL_ATTACK) {
            dist = get_distance(attacker, defender);
        } else {
            if (lowest_ally == NULL) {
                continue; // no ally to heal or buff
            }
            dist = get_distance(attacker, lowest_ally);
        }
        
        if (dist > effective_range) {
            continue;
        }

        // Cantrips are always castable, leveled spells need a slot at their level.
        if ((spell.level == 0 || attacker->spell_slots[spell.level] > 0) && spell.casting_time == action_type) {
            safe_copy(castable[castable_count], MAX_NAME_LEN, spell_name);
            castable_count++;
        }
    }

    if (castable_count == 0) {
        if (verbose_mode) {
            if (action_type == 1) {
                printf("        %s has no castable action spells (in cast_random_spell)\n", attacker->name);
            } else if (action_type == 2) {
                printf("        %s has no castable bonus action spells (in cast_random_spell)\n", attacker->name);
            } else {
                printf("        Somehow action_type is not valid for a spell\n");
            }
        }
        return;
    }

    int pick = roll(castable_count) - 1;
    struct Spell spell;
    if (!find_spell(castable[pick], &spell)) {
        return;
    }
    if (spell.type == SPELL_ATTACK) {
        cast_attack_spell(attacker, defender, &spell, count, combatants);
    } else if (spell.type == SPELL_HEALING) {
        cast_healing_spell(attacker, lowest_ally, &spell, count, combatants);
    } else if (spell.type == SPELL_BUFF) {
        cast_buff_spell(attacker, lowest_ally, &spell, count, combatants);
    }
    
}

void cast_attack_spell(struct CharacterSheet *attacker, struct CharacterSheet *defender, const struct Spell *spell, int count, 
    struct CharacterSheet **combatants) {
    if (verbose_mode) {
        if (strcmp(attacker->name, defender->name) == 0) {
            printf("WARNING: CASTING SPELL AT SELF\n");
        }
    }
    // stop if the defender is dead
    if (defender->hp < 1) {
        if (verbose_mode) {
            printf("        %s tried to use an attack spell on a corpse\n", attacker->name);
        }
        return;
    }

    // leveled spells need a slot at their level
    if (spell->level > 0 && attacker->spell_slots[spell->level] <= 0) {
        if (verbose_mode) {
            printf("        %s has no level %d spell slots for %s\n", attacker->name, spell->level, spell->name);
        }
        return;
    }

    // calculate distance and available spells
    int dist = get_distance(attacker, defender);
    int effective_range = spell->range;
    if (spell->range == -1) {
        effective_range = DEFAULT_MELEE_RANGE;
    } else if (effective_range == 0) {
        effective_range = DEFAULT_MAP_SIZE;
    }

    // return if the target is out of range
    if (dist > effective_range) {
        if (verbose_mode) {
            printf("        %s is out of range of an attack spell from %s (%d ft > %d ft)\n", defender->name, attacker->name, dist, effective_range);
        }
        return;
    }

    // remove a spell slot
    if (spell->level > 0) {
        attacker->spell_slots[spell->level]--;
    }

    // count spell as casted
    attacker->num_spell_attacks++;

    int spell_mod = spellcasting_modifier(attacker);

    // make attack roll/save
    int damage = 0;
    if (spell->requires_attack_roll) {
        // increase number of attacks, only for eldritch blast for now
        int num_attacks = spell->num_attacks;
        if (strcmp(spell->name, "eldritch blast") == 0) {
            if (attacker->level > 16) {
                num_attacks = 4;
            } else if (attacker->level > 10) {
                num_attacks = 3;
            } else if (attacker->level > 4) {
                num_attacks = 2;
            }
        }

        for (int j = 0; j < num_attacks; j++) {
            int d20 = roll(20);

            // do advantage/disadvantage logic
            bool has_advantage = false;
            bool has_disadvantage = false;
            if (defender->dodging) {
                has_disadvantage = true;
            }
            if (defender->prone) {
                has_advantage = true;
            }
            if (attacker->prone) {
                has_disadvantage = true;
            }
            // have disadvantage if under compelled duel and attempting to attack someone else
            if (attacker->compelled_to_duel && !list_contains(defender->concentrating_on, "compelled duel")) {
                has_disadvantage = true;
            }
            // being hidden gives advantage
            if (attacker->hidden) {
                has_advantage = true;
            }
            // being "threatened" (within 5 feet) gives disadvantage
            struct CharacterSheet *closest_enemy = find_nearest_enemy(combatants, count, attacker);
            if (closest_enemy != NULL && get_distance(attacker, closest_enemy) <= 5) {
                has_disadvantage = true;
            }
            if (has_advantage && has_disadvantage) {
                // cancel out, turn both off
                has_advantage = false;
                has_disadvantage = false;
            } else if (has_advantage) {
                int extra = roll(20);
                if (extra > d20) {
                    d20 = extra;
                }
            } else if (has_disadvantage) {
                int extra = roll(20);
                if (extra < d20) {
                    d20 = extra;
                }
            }

            // make an attack roll
            int attack_roll = d20 + spell_mod + attacker->proficiency_bonus + get_buff_bonus(attacker, "spell_attack") + attacker->bardic_inspiration;
            if (attacker->bardic_inspiration > 0) {
                attacker->bardic_inspiration = 0;
            }

            // get defender AC
            int effective_ac = defender->ac + defender->ac_bonus + get_buff_bonus(defender, "ac");

            if (attack_roll < effective_ac) {
                if (verbose_mode) {
                    printf("        %s casts %s at %s for 0 damage - MISS\n", attacker->name, spell->name, defender->name);
                }
                continue;
            }

            // increase damage die num, only for non-eldritch blast cantrips
            int damage_die_num = spell->damage_die_num;
            if (spell->level == 0 && strcmp(spell->name, "eldritch blast") != 0) {
                if (attacker->level > 16) {
                    damage_die_num = 4;
                } else if (attacker->level > 10) {
                    damage_die_num = 3;
                } else if (attacker->level > 4) {
                    damage_die_num = 2;
                }
            }

            // calculate added bonuses (for now just agonizing blast)
            int damage_bonus = 0;
            if (strcmp(spell->name, "eldritch blast") == 0) {
                damage_bonus = ability_modifier(attacker->charisma);
            }

            int ray_damage = 0;
            for (int i = 0; i < damage_die_num; i++) {
                ray_damage += roll(spell->damage_die_type) + damage_bonus;
            }
            if (d20 == 20) {
                for (int i = 0; i < damage_die_num; i++) {
                    ray_damage += roll(spell->damage_die_type);
                }
            }

            bool near_paladin = false;
            for (int i = 0; i < count; i++) {
                if (combatants[i] == NULL || combatants[i] == attacker) {
                    continue;
                }
                if (combatants[i]->team != defender->team) {
                    continue;
                }
                if (combatants[i]->hp < 1) {
                    continue;
                }
                if (strcmp(combatants[i]->class, "paladin") != 0) {
                    continue;
                }
                if (get_distance(defender, combatants[i]) <= 10) {
                    near_paladin = true;
                    break;
                }
            }
            if (near_paladin) {
                ray_damage /= 2;
            }

            if (ray_damage > 0) {
                defender->hp -= ray_damage;
                attacker->damage_dealt += ray_damage;
                defender->damage_taken += ray_damage;
                attacker->num_spell_hits++;
                damage += ray_damage;
                check_reaction_damaged(attacker, defender, count, combatants);
            }

            if (verbose_mode) {
                printf("        %s casts %s at %s for %d %s damage", attacker->name, spell->name, defender->name, damage, spell->damage_type);
            }

            if (verbose_mode && j != num_attacks - 1) {
                printf("\n");
            }

            // raulothim's psychic lance logic, do later
            /*
            if (strcmp(spell->name, "raulothim's psychic lance") == 0) {

            }
            */

            // do concentration checks for defenders
            concentration_check(defender, count, combatants, ray_damage);

            if (defender->hp < 1) {
                break;
            }
        }
        
    } else {
        // save spell
        int save_dc = 8 + spell_mod + attacker->proficiency_bonus + get_buff_bonus(attacker, "spell_dc");

        // determine creatures in range of the spell
        struct CharacterSheet *in_spell[MAX_COMBATANTS];
        int adjacent_count = 0;
        int saved_by_subclass = spell->level + 1;
        for (int i = 0; i < count; i++) {
            if (spell->damage_radius == 0) {
                // no radius, no adjacent damage. the only person affected is the main target
                in_spell[i] = defender;
                adjacent_count++;
                break;
            }
            if (combatants[i]->hp < 1) {
                continue;
            }
            if (strcmp(attacker->subclass, "evocation") == 0 && saved_by_subclass > 0) {
                saved_by_subclass--;
                continue;
            }
            if (strcmp(spell->shape, "circle") == 0) {
                if (get_distance(defender, combatants[i]) <= spell->damage_radius) {
                    in_spell[adjacent_count++] = combatants[i];
                }
            }
            if (strcmp(spell->shape, "cone") == 0) {
                // direction from caster toward the target
                double ax = (double)(defender->x - attacker->x);
                double ay = (double)(defender->y - attacker->y);
                double alen = sqrt(ax * ax + ay * ay);

                if (alen < 1e-6) {
                    // target is on top of caster, so +x as the axis
                    ax = 1.0;
                    ay = 0.0;
                } else {
                    ax /= alen;
                    ay /= alen;
                }
                // cones are quarter circles
                double half_angle = atan(0.5);
                double len = (double)spell->damage_radius; // cone length is stored in damage radius

                // casters shouldn't be in their own cone damage
                if (strcmp(combatants[i]->name, attacker->name) == 0) {
                    continue;
                }

                if (point_in_cone(attacker, combatants[i], ax, ay, len, half_angle) && strcmp(defender->name, combatants[i]->name) != 0) {
                    if (adjacent_count < count) {
                        in_spell[adjacent_count++] = combatants[i];
                    }
                }
            }
        }

        // get all creatures making the save
        for (int i = 0; i < adjacent_count; i++) {
            struct CharacterSheet *enemy = in_spell[i];
            int damage = 0; // reset damage per target
            int save_bonus = save_bonus_for_ability(enemy, spell->save_ability);
            int save_roll = roll(20) + save_bonus;

            // skip the primary target (they were already hit)
            if (enemy == defender) {
                continue;
            }

            if (strcmp(enemy->class, "fighter") == 0 && enemy->has_indomitable > 0 && save_roll < save_dc) {
                save_roll = roll(20) + save_bonus;
                enemy->has_indomitable--;
            }

            // determine if saved or not
            bool saved = (save_roll >= save_dc);

            // increase damage die num if applicable
            int damage_die_num = spell->damage_die_num;
            if (spell->level == 0) {
                if (attacker->level > 16) {
                    damage_die_num = 4;
                } else if (attacker->level > 10) {
                    damage_die_num = 3;
                } else if (attacker->level > 4) {
                    damage_die_num = 2;
                }
            }

            // calculate damage
            for (int d = 0; d < damage_die_num; d++) {
                damage += roll(spell->damage_die_type);
            }

            // half for saves
            if (saved) {
                if (spell->half_on_save == 1) {
                    // deal half damage on a save
                    damage = damage / 2;
                } else if (spell->level == 0 && strcmp(attacker->subclass, "evocation") == 0) {
                    damage = damage / 2;
                } else {
                    damage = 0;
                }

                if (strcmp(enemy->class, "rogue") == 0 && enemy->level > 6 && strcmp(spell->save_ability, "dexterity") == 0) {
                    // rogues above level 6 take no damage from saved dex attacks
                    damage = 0;
                }
            }

            // handle resistance/immunity
            if (list_contains(enemy->immunities, spell->damage_type)) {
                damage = 0;
            } else if (list_contains(enemy->resistances, spell->damage_type)) {
                damage = damage / 2;
            }

            // being near an oath of ancients paladin
            for (int i = 0; i < count; i++) {
                if (combatants[i] == NULL) {
                    continue;
                }
                if (combatants[i]->team != defender->team) {
                    continue;
                }
                if (combatants[i]->hp < 1) {
                    continue;
                }
                if (!(strcmp(combatants[i]->class, "paladin") == 0 && strcmp(combatants[i]->subclass, "ancients") == 0 && combatants[i]->level > 6)) {
                    continue;
                }
                if (get_distance(defender, combatants[i]) <= 10) {
                    damage /= 2;
                }
            }

            // set concentration
            if (spell->concentration > 0) {
                if (attacker->concentrating && strcmp(attacker->concentrating_on, spell->name) != 0) {
                    end_concentration(attacker, combatants, count);
                }
                attacker->concentrating = true;
                attacker->concentration_turns_remaining = spell->concentration;
                safe_copy(attacker->concentrating_on, sizeof(attacker->concentrating_on), spell->name);
            }

            // spell effect
            if ((strcmp(spell->name, "vitriolic sphere") == 0) && !saved) {
                enemy->vitriolic_sphere_saved = false;
            }

            // do hold person logic
            if (strcmp(spell->name, "hold person") == 0 && !saved) {
                defender->paralyzed = true;
            }

            // do ray of enfeeblement logic
            if (strcmp(spell->name, "ray of enfeeblement") == 0 && !saved) {
                defender->enfeebled = true;
            }

            if (damage > 0) {
                enemy->hp -= damage;
                attacker->damage_dealt += damage;
                check_reaction_damaged(attacker, enemy, count, combatants);
            }

            // do concentration checks for defenders
            concentration_check(enemy, count, combatants, damage);

            if (damage > 0) {
                attacker->num_spell_hits++;
            }

            if (verbose_mode && i == 0) {
                printf("for %d %s damage", damage, spell->damage_type);
            } else if (verbose_mode && i != 0) {
                printf("        %s casts %s at %s for %d %s damage", attacker->name, spell->name, enemy->name, damage, spell->damage_type);
            }

            if (verbose_mode && i != adjacent_count - 1) {
                printf("\n");
            }
        }
        
    }
    if (verbose_mode) {
        printf("\n");
    }
    
}

void cast_healing_spell(struct CharacterSheet *attacker, struct CharacterSheet *lowest_ally, const struct Spell *spell, int count, 
    struct CharacterSheet **combatants) {
    if (lowest_ally == NULL) {
        return;
    }

    if (lowest_ally->hp >= lowest_ally->max_hp) {
        return;
    }
    
    // leveled spells need a slot at their level
    if (spell->level > 0 && attacker->spell_slots[spell->level] <= 0) {
        if (verbose_mode) {
            printf("        %s has no level %d spell slots for %s\n", attacker->name, spell->level, spell->name);
        }
        return;
    }

    // calculate distance and available spells
    int dist = get_distance(attacker, lowest_ally);
    int effective_range = spell->range;
    if (spell->range == -1) {
        effective_range = DEFAULT_MELEE_RANGE;
    } else if (effective_range == 0) {
        effective_range = DEFAULT_MAP_SIZE;
    }

    if (dist > effective_range) {
        if (verbose_mode) {
            printf("        %s is out of range of a healing spell (%d ft > %d ft)\n", attacker->name, dist, effective_range);
        }
        return;
    }

    // remove a spell slot
    if (spell->level > 0) {
        attacker->spell_slots[spell->level]--;
    }

    if (verbose_mode) {
        printf("        %s casts %s at %s\n", attacker->name, spell->name, lowest_ally->name);
    }

    // set a baseline for hp
    int before = lowest_ally->hp;

    // do lay on hands for paladins
    if (strcmp(attacker->class, "paladin") == 0 && strcmp(spell->name, "lay on hands") == 0) {
        // lay on hands heals allies up to full, or as close as possible
        int healing_goal = lowest_ally->max_hp - lowest_ally->hp;
        int healing = 0;
        if (attacker->lay_on_hands >= healing_goal) {
            healing = healing_goal;
        } else {
            healing = attacker->lay_on_hands;
        }
        lowest_ally->hp += healing;
        attacker->lay_on_hands -= healing;

        // prevent healing overflow
        if (lowest_ally->hp > lowest_ally->max_hp) {
            lowest_ally->hp = lowest_ally->max_hp;
        }
        attacker->healing_done += lowest_ally->hp - before;
        return;
    }

    // do mass healing word (for now, hardcoded and simple)
    if (strcmp(spell->name, "mass healing word") == 0) {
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
            if (get_distance(combatants[i], attacker) > spell->range) {
                continue;
            }
            for (int i = 0; i < spell->healing_die_num; i++) {
                int die_type = spell->healing_die_type;
                lowest_ally->hp += roll(die_type);
            }

            lowest_ally->hp += spell->healing_bonus;
            // prevent healing overflow
            if (lowest_ally->hp > lowest_ally->max_hp) {
                lowest_ally->hp = lowest_ally->max_hp;
            }

            // subtract overhealing
            attacker->healing_done += lowest_ally->hp - before;
            return;
        }
    }

    // heal the ally for the amount
    for (int i = 0; i < spell->healing_die_num; i++) {
        int die_type = spell->healing_die_type;
        lowest_ally->hp += roll(die_type);
    }

    lowest_ally->hp += spell->healing_bonus;
    // prevent healing overflow
    if (lowest_ally->hp > lowest_ally->max_hp) {
        lowest_ally->hp = lowest_ally->max_hp;
    }

    // subtract overhealing
    attacker->healing_done += lowest_ally->hp - before;

    // set concentration
    if (spell->concentration > 0) {
        attacker->concentrating = true;
        attacker->concentration_turns_remaining = spell->concentration;
        strcpy(attacker->concentrating_on, spell->name);
    }
}

void cast_buff_spell(struct CharacterSheet *attacker, struct CharacterSheet *lowest_ally, const struct Spell *spell, int count, 
    struct CharacterSheet **combatants) {
    if (lowest_ally == NULL) {
        return;
    }
    
    // leveled spells need a slot at their level
    if (spell->level > 0 && attacker->spell_slots[spell->level] <= 0) {
        if (verbose_mode) {
            printf("        %s has no level %d spell slots for %s\n", attacker->name, spell->level, spell->name);
        }
        return;
    }

    // remove a spell slot
    if (spell->level > 0) {
        attacker->spell_slots[spell->level]--;
    }

    if (strcmp(spell->name, "bless") == 0) {
        // do special rules for group buffs (for now, bless)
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

            int dist = get_distance(attacker, combatants[i]);
            int effective_range = spell->range;

            if (dist > effective_range) {
                if (verbose_mode) {
                    printf("        %s is out of range of a buff spell (%d ft > %d ft)\n", attacker->name, dist, effective_range);
                }
                continue;
            }

            // check if the target is being re-buffed
            bool refreshed = false;
            for (int b = 0; b < combatants[i]->buff_count; b++) {
                if (strcmp(combatants[i]->active_buffs[b], spell->name) == 0) {
                    // refresh duration 
                    combatants[i]->active_buff_turns[b] = spell->spell_duration;
                    refreshed = true;
                    break;
                }
            }

            // skip buff application if duration of a spell is being refreshed
            if (refreshed) {
                continue;
            }

            // apply the buff to the target
            if (combatants[i]->buff_count < MAX_ACTIVE_BUFFS) {
                int slot = combatants[i]->buff_count;
                safe_copy(combatants[i]->active_buffs[slot], MAX_NAME_LEN, spell->name);
                combatants[i]->active_buff_turns[slot] = spell->spell_duration;
                combatants[i]->buff_count++;
                attacker->buffs_cast++;
            }

            if (verbose_mode) {
                printf("        %s casts %s at %s\n", attacker->name, spell->name, lowest_ally->name);
            }
        }
    } else {
        // otherwise it's a single target buff
        int dist = get_distance(attacker, lowest_ally);
        int effective_range = spell->range;
        if (spell->range == -1) {
            effective_range = DEFAULT_MELEE_RANGE;
        } else if (effective_range == 0) {
            effective_range = DEFAULT_MAP_SIZE;
        }

        if (dist > effective_range) {
            if (verbose_mode) {
                printf("        %s is out of range of a buff spell (%d ft > %d ft)\n", attacker->name, dist, effective_range);
            }
            return;
        }

        // check if the target is being re-buffed
        for (int i = 0; i < lowest_ally->buff_count; i++) {
            if (strcmp(lowest_ally->active_buffs[i], spell->name) == 0) {
                // refresh duration 
                lowest_ally->active_buff_turns[i] = spell->spell_duration;
                return;
            }
        }

        // apply the buff to the target
        if (lowest_ally->buff_count < MAX_ACTIVE_BUFFS) {
            int slot = lowest_ally->buff_count;
            safe_copy(lowest_ally->active_buffs[slot], MAX_NAME_LEN, spell->name);
            lowest_ally->active_buff_turns[slot] = spell->spell_duration;
            lowest_ally->buff_count++;
            attacker->buffs_cast++;
        }

        if (verbose_mode) {
            printf("        %s casts %s at %s\n", attacker->name, spell->name, lowest_ally->name);
        }
    }

    // set concentration
    if (spell->concentration > 0) {
        if (attacker->concentrating && strcmp(attacker->concentrating_on, spell->name) != 0) {
            end_concentration(attacker, combatants, count);
        }
        attacker->concentrating = true;
        attacker->concentration_turns_remaining = spell->concentration;
        safe_copy(attacker->concentrating_on, sizeof(attacker->concentrating_on), spell->name);
    }
}

void concentration_check(struct CharacterSheet *defender, int count, struct CharacterSheet **combatants, int damage) {
    // do concentration checks
    int concentration_goal = 10;
    int half_damage = damage / 2;
    if (half_damage > 10) {
        concentration_goal = half_damage;
    }
    if (defender->concentrating) {
        int d20 = roll(20);
        // eldritch mind feat (change to be more picky later) gives advantage on concentration checks
        if (strcmp(defender->class, "warlock") == 0) {
            int extra = roll(20);
            if (extra > d20) {
                d20 = extra;
            }
        }
        if (concentration_goal > d20 + ability_modifier(defender->constitution)) {
            end_concentration(defender, combatants, count);
        }
    }
}

void end_concentration(struct CharacterSheet *caster, struct CharacterSheet **combatants, int count) {
    if (!caster->concentrating) {
        return;
    }
    const char *conc_name = caster->concentrating_on;

    // remove the buff from the caster's team
    for (int i = 0; i < count; i++) {
        if (combatants[i] == NULL) {
            continue;
        }
        if (combatants[i]->team != caster->team) {
            continue;
        }
        if (combatants[i]->hp < 1) {
            continue;
        }
        if (combatants[i]->buff_count < 1) {
            continue;
        }
        for (int b = 0; b < combatants[i]->buff_count; b++) {
            if (strcmp(combatants[i]->active_buffs[b], conc_name) == 0) {
                for (int k = b; k < combatants[i]->buff_count - 1; k++) {
                    safe_copy(combatants[i]->active_buffs[k], MAX_NAME_LEN, combatants[i]->active_buffs[k + 1]);
                    combatants[i]->active_buff_turns[k] = combatants[i]->active_buff_turns[k + 1];
                }
                combatants[i]->buff_count--;
                break;
            }
        }
    }

    // clear the debuffs from the enemy team
    for (int i = 0; i < count; i++) {
        if (combatants[i] == NULL) {
            continue;
        }
        if (combatants[i]->team == caster->team) {
            continue;
        }
        if (combatants[i]->hp < 1) {
            continue;
        }
        if (strcmp(conc_name, "ray of enfeeblement") == 0) {
            combatants[i]->enfeebled = false;
        }
        else if (strcmp(conc_name, "hold person") == 0) {
            combatants[i]->paralyzed = false;
        }
        else if (strcmp(conc_name, "compelled duel") == 0) {
            combatants[i]->compelled_to_duel = false;
        }
    }

    caster->concentrating = false;
    caster->concentration_turns_remaining = 0;
    safe_copy(caster->concentrating_on, sizeof(caster->concentrating_on), "none");
}

int spell_id_of(const char *name) {
    for (int i = 0; i < spell_count; i++)
        if (strcmp(spell_table[i].name, name) == 0) {
            return i;
        }
    return -1;
}

void get_valid_spell_ids(const struct CharacterSheet *attacker, const struct CharacterSheet *defender, int spell_type, int casting_time, int *valid_ids, int *num_valid) {
    *num_valid = 0;
    int total = count_list_items(attacker->spells);
    for (int i = 0; i < total; i++) {
        if (*num_valid >= MAX_SPELLS) {
            break;
        }

        char name[MAX_NAME_LEN];
        get_list_item(attacker->spells, i, name, sizeof(name));
        struct Spell sp;
        if (!find_spell(name, &sp)) {
            continue;
        }
        if (sp.type != spell_type) {
            continue;
        }
        if (sp.casting_time != casting_time) {
            continue;
        }
        if (sp.level > 0 && attacker->spell_slots[sp.level] <= 0) {
            continue;
        }

        // range checks, excluse out of range spells
        int effective_range = sp.range;
        if (sp.range == -1) {
            effective_range = DEFAULT_MELEE_RANGE;
        } else if (effective_range == 0) {
            effective_range = DEFAULT_MAP_SIZE;
        }
        int dist = get_distance(attacker, defender);
        if (dist > effective_range) {
            continue;
        }

        int id = spell_id_of(name);
        if (id < 0) {
            continue;
        }
        valid_ids[(*num_valid)++] = id;
    }
}

int load_spells(const char *path, int (*reader)(FILE *, struct Spell *)) {
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        printf("Error opening %s\n", path);
        return 0;
    }

    while (spell_count < MAX_SPELLS &&
           reader(file, &spell_table[spell_count])) {
        spell_count++;
    }

    fclose(file);
    return 1;
}

int load_all_spells(void) {
    spell_count = 0;
    if (!load_spells("spells_attack.txt", read_attack_spell)) {
        return 0;
    }
    if (!load_spells("spells_buffs.txt", read_buff_spell)) {
        return 0;
    }
    if (!load_spells("spells_healing.txt", read_healing_spell)) {
        return 0;
    }
    return 1;
}

char *trim(char *s) {
    while (*s == ' ' || *s == '\t') {
        s++;
    }
    char *end = s + strlen(s);
    while (end > s && (end[-1] == ' ' || end[-1] == '\t')) {
        end--;
    }
    *end = '\0';
    return s;
}

int read_spell(FILE *file, struct Spell *spell, const char **recognized) {
    // sensible defaults
    memset(spell, 0, sizeof(*spell));
    safe_copy(spell->shape, sizeof(spell->shape), "none");
    safe_copy(spell->save_ability, sizeof(spell->save_ability), "none");
    safe_copy(spell->damage_type, sizeof(spell->damage_type), "none");
    safe_copy(spell->name, sizeof(spell->name), "");

    char line[READ_BUFFER_SIZE];
    int fields_seen = 0;

    while (read_line(file, line, sizeof(line))) {
        if (line[0] == '\0') {
            // blank line: end of spell if we've seen fields
            if (fields_seen > 0) {
                break;
            }
            continue;   // skip leading blanks
        }

        char *eq = strchr(line, '=');
        if (eq == NULL) {
            continue;   // comment or junk line
        }
        *eq = '\0';
        char *key = trim(line);
        char *val = trim(eq + 1);

        if (recognized != NULL) {
            int known = 0;
            for (int i = 0; recognized[i] != NULL; i++) {
                if (strcmp(key, recognized[i]) == 0) {
                    known = 1;
                    break;
                }
            }
            if (!known) {
                printf("Warning: unknown spell key '%s' (ignored)\n", key);
                continue;
            }
        }

        if (strcmp(key, "name") == 0) {
            safe_copy(spell->name, sizeof(spell->name), val);
        } else if (strcmp(key, "type") == 0) {
            spell->type = atoi(val);
        } else if (strcmp(key, "level") == 0) {
            spell->level = atoi(val);
        } else if (strcmp(key, "casting_time") == 0) {
            spell->casting_time = atoi(val);
        } else if (strcmp(key, "range") == 0) {
            spell->range = atoi(val);
        } else if (strcmp(key, "num_attacks") == 0) {
            spell->num_attacks = atoi(val);
        } else if (strcmp(key, "damage_die_num") == 0) {
            spell->damage_die_num = atoi(val);
        } else if (strcmp(key, "damage_die_type") == 0) {
            spell->damage_die_type = atoi(val);
        } else if (strcmp(key, "damage_type") == 0) {
            safe_copy(spell->damage_type, sizeof(spell->damage_type), val);
        } else if (strcmp(key, "requires_attack_roll") == 0) {
            spell->requires_attack_roll = atoi(val);
        } else if (strcmp(key, "save_ability") == 0) {
            safe_copy(spell->save_ability, sizeof(spell->save_ability), val);
        } else if (strcmp(key, "half_on_save") == 0) {
            spell->half_on_save = atoi(val);
        } else if (strcmp(key, "healing_die_num") == 0) {
            spell->healing_die_num = atoi(val);
        } else if (strcmp(key, "healing_die_type") == 0) {
            spell->healing_die_type = atoi(val);
        } else if (strcmp(key, "healing_bonus") == 0) {
            spell->healing_bonus = atoi(val);
        } else if (strcmp(key, "buff_stat") == 0) {
            if (spell->buff_stat_count < MAX_BUFF_STATS) {
                int i = spell->buff_stat_count;
                safe_copy(spell->buff_stats[i], MAX_NAME_LEN, val);
                spell->buff_stat_count++;
            }
        } else if (strcmp(key, "buff_amount") == 0) {
            int i = spell->buff_stat_count - 1;
            if (i >= 0) {
                spell->buff_amounts[i] = atoi(val);
            }
        } else if (strcmp(key, "spell_duration") == 0) {
            spell->spell_duration = atoi(val);
        } else if (strcmp(key, "damage_radius") == 0) {
            spell->damage_radius = atoi(val);
        } else if (strcmp(key, "shape") == 0) {
            safe_copy(spell->shape, sizeof(spell->shape), val);
        } else if (strcmp(key, "concentration") == 0) {
            spell->concentration = atoi(val);
        } else if (strcmp(key, "reaction_trigger") == 0) {
            spell->reaction_trigger = atoi(val);
        }
        fields_seen++;
    }

    return fields_seen > 0;
}

static const char *ATTACK_SPELL_KEYS[] = {
    "name", "type", "level", "casting_time", "range", "num_attacks",
    "damage_die_num", "damage_die_type", "damage_type", "requires_attack_roll",
    "save_ability", "half_on_save", "spell_duration", "damage_radius", "shape",
    "concentration", "reaction_trigger", NULL
};

static const char *BUFF_SPELL_KEYS[] = {
    "name", "type", "level", "casting_time", "range",
    "buff_stat", "buff_amount", "spell_duration", "concentration",
    "reaction_trigger", NULL
};

static const char *HEALING_SPELL_KEYS[] = {
    "name", "type", "level", "casting_time", "range",
    "healing_die_num", "healing_die_type", "healing_bonus",
    "spell_duration", "concentration", "reaction_trigger", NULL
};

int read_attack_spell(FILE *file, struct Spell *spell) {
    return read_spell(file, spell, ATTACK_SPELL_KEYS);
}

int read_buff_spell(FILE *file, struct Spell *spell) {
    return read_spell(file, spell, BUFF_SPELL_KEYS);
}

int read_healing_spell(FILE *file, struct Spell *spell) {
    return read_spell(file, spell, HEALING_SPELL_KEYS);
}