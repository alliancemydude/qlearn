#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "combat.h"
#include "util.h"
#include "weapon.h"
#include "spell.h"
#include "movement.h"

int attack_ability_modifier(const struct CharacterSheet *attacker, const struct Weapon *w) {
    if (list_contains(w->properties, "finesse")) {
        int str_mod = ability_modifier(attacker->strength);
        int dex_mod = ability_modifier(attacker->dexterity);
        return (dex_mod > str_mod) ? dex_mod : str_mod;
    }
    return ability_modifier(attacker->strength);
}

int deal_damage(struct CharacterSheet *attacker, struct CharacterSheet *defender, const struct Weapon *w, int d20, bool off_hand, int count, struct CharacterSheet **combatants) {
    // Roll damage
    int damage = 0;
    if (!off_hand) {
        damage = attack_ability_modifier(attacker, w);
    }

    int die_num = w->damage_die_num;
    int die_type = w->damage_die_type;
    if (w->versatile_die_num > 0) {
        die_num = w->versatile_die_num;
        die_type = w->versatile_die_type;
    }

    for (int i = 0; i < die_num; i++) {
        damage += roll(die_type);
    }

    // deal rogue damage, which is ceiling(level / 2)
    int level = attacker->level;
    int divisor = 2;
    int num_sneak_attacks = (level + divisor - 1) / divisor;
    int sneak_attack_damage = 0;
    if (strcmp(attacker->class, "rogue") == 0 && !attacker->sneak_attacked_this_turn) {
        for (int i = 0; i < num_sneak_attacks; i++) {
            // take no damage if immune
            if (strcmp(defender->immunities, "piercing") == 0) {
                sneak_attack_damage += 0;
            } else if (strcmp(defender->resistances, "piercing") == 0) {
                // take half damage if resistant
                sneak_attack_damage += (roll(6) / 2);
            } else {
                sneak_attack_damage += roll(6);
            }
        }
        damage += sneak_attack_damage;
        attacker->sneak_attacked_this_turn = true;
        if (verbose_mode) {
            printf("     %s's attack hit %s for %d piercing damage\n", attacker->name, defender->name, sneak_attack_damage);
        }
    }

    // deal divine smite damage
    if (strcmp(attacker->class, "paladin") == 0 && ((attacker->spell_slots[1] > 0) || (attacker->spell_slots[2] > 0) || (attacker->spell_slots[3] > 0))) {
        int divine_smite_hits = 0;
        int divine_smite_damage = 0;

        // choose the highest spell slot to use
        if (attacker->spell_slots[3] > 0) {
            divine_smite_hits = 4;
            attacker->spell_slots[3]--;
        } else if (attacker->spell_slots[2]) {
            divine_smite_hits = 3;
            attacker->spell_slots[2]--;
        } else if (attacker->spell_slots[1]) {
            divine_smite_hits = 2;
            attacker->spell_slots[1]--;
        } else {
            divine_smite_hits = 0;
        }

        // take damage
        for (int i = 0; i < divine_smite_hits; i++) {
            if (strcmp(defender->immunities, "radiant") == 0) {
                divine_smite_damage += 0;
            } else if (strcmp(defender->resistances, "radiant") == 0) {
                divine_smite_damage += (roll(8) / 2);
            } else {
                divine_smite_damage += roll(8);
            }
        }

        if (verbose_mode) {
            printf("     %s's divine smite hit %s for %d radiant damage\n", attacker->name, defender->name, divine_smite_damage);
        }
        damage += divine_smite_damage;
    }

    // deal thunderous smite damage
    if (strcmp(attacker->concentrating_on, "thunderous smite") == 0) {
        int thunderous_smite_damage = 0;
        for (int i = 0; i < 2; i++) {
            if (strcmp(defender->immunities, "thunder") == 0) {
                thunderous_smite_damage += 0;
            }
            if (strcmp(defender->resistances, "thunder") == 0) {
                thunderous_smite_damage += (roll(6) / 2);
            } else {
                thunderous_smite_damage += roll(6);
            }
        }

        if (verbose_mode) {
            printf("     %s's thunderous smite hit %s for %d thunder damage\n", attacker->name, defender->name, thunderous_smite_damage);
        }
        damage += thunderous_smite_damage;
    }

    // Nat 20, double die (until changed to house rule)
    if (d20 == 20) {
        for (int i = 0; i < die_num; i++) {
            damage += roll(die_type);
        }
    }

    if (damage < 0) {
        damage = 0;
    }

    // Resistance and immunity
    if (list_contains(defender->immunities, w->damage_type)) {
        damage = 0;
    } else if (list_contains(defender->resistances, w->damage_type)) {
        damage = damage / 2;
    }

    // uncanny dodge for rogues
    if (strcmp(defender->class, "rogue") == 0 && defender->level > 4 && defender->has_reaction) {
        damage = damage / 2;
        defender->has_reaction = false;
    }

    // Take damage
    defender->hp -= damage;

    // do concentration checks
    int concentration_goal = 10;
    int half_damage = damage / 2;
    if (half_damage > 10) {
        concentration_goal = half_damage;
    }
    if (defender->concentrating) {
        if (concentration_goal > roll(20) + ability_modifier(defender->constitution)) {
            defender->concentrating = false;
            defender->concentration_turns_remaining = 0;
            strcpy(defender->concentrating_on, "none");
            // later add that spell effect on allies also disappears
            if (verbose_mode) {
                printf("Concentration on %s is broken!\n", defender->name);
            }
        }
    }

    // check for reactions
    check_reaction_damaged(attacker, defender, count, combatants);

    return damage;
}

void check_reaction_damaged(struct CharacterSheet *attacker, struct CharacterSheet *defender, int count, struct CharacterSheet **combatants) {
    if (!defender->has_reaction) {
        return;
    }
    if (defender->hp < 1) {
        return;
    }
    
    // Find a reaction spell with trigger "damaged"
    for (int i = 0; i < count_list_items(defender->spells); i++) {
        char spell_name[MAX_NAME_LEN];
        get_list_item(defender->spells, i, spell_name, sizeof(spell_name));
        struct Spell spell;
        if (find_spell(spell_name, &spell)) {
            if (spell.reaction_trigger == 2) {
            // try the next reaction spell
            if (spell.level > 0 && defender->spell_slots[spell.level] <= 0) {
                continue;
            }
            defender->has_reaction = false;
            cast_attack_spell(defender, attacker, &spell, count, combatants);
            return;
        }
        }
    }
}

void attack_with_weapon(struct CharacterSheet *attacker, struct CharacterSheet *defender, const struct Weapon *w, bool off_hand, int count, struct CharacterSheet **combatants) {
    if (verbose_mode) {
        if (strcmp(attacker->name, defender->name) == 0) {
            printf("WARNING: WEAPON ATTACK AT SELF\n");
        }
    }

    // stop if the defender is dead
    if (defender->hp < 1) {
        return;
    }

    int dist = get_distance(attacker, defender);

    // handle opportunity attacks (range is ignored)
    if (defender->within_melee == true && get_distance(attacker, defender) > DEFAULT_MELEE_RANGE) {
        dist = DEFAULT_MELEE_RANGE;
    }

    // check if the attack is ranged
    bool is_ranged = (w->distance_range > 0) && (dist > w->melee_range);

    int effective_range = w->melee_range;
    if (is_ranged) {
        effective_range = w->distance_range;
    }

    if (dist > effective_range) {
        if (verbose_mode) {
            printf("ACTION: %s cannot make a weapon attack (out of range)\n", attacker->name);
        }
        return;
    }

    // roll attack
    int attack_ability_mod = attack_ability_modifier(attacker, w);
    int d20 = roll(20);

    // do advantage/disadvantage logic
    bool has_advantage = false;
    bool has_disadvantage = false;

    if (defender->dodging) {
        has_disadvantage = true;
    }

    if (defender->prone) {
        if (is_ranged) {
            has_disadvantage = true;
        } else {
            has_advantage = true;
        }
    }

    if (attacker->prone) {
        has_disadvantage = true;
    }

    if (has_advantage && has_disadvantage) {
        // cancel out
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

    // calculate the attack
    int attack_roll = d20 + attack_ability_mod + attacker->proficiency_bonus;

    // count as an attack
    attacker->num_weapon_attacks++;

    // miss
    if (attack_roll < defender->ac + defender->ac_bonus) {
        if (verbose_mode) {
            const char *off_hand_tag = "";
            if (off_hand) {
                off_hand_tag = " (off-hand)";
            }
            printf("ACTION: %s attacks %s with %s%s: %d vs AC %d - MISS\n", attacker->name, defender->name, w->name, off_hand_tag, attack_roll, defender->ac);
        }
        return;
    }

    // deal damage
    int damage = deal_damage(attacker, defender, w, d20, off_hand, count, combatants);

    if (verbose_mode) {
        const char *off_hand_tag = "";
        if (off_hand) {
            off_hand_tag = " (off-hand)";
        }
        printf("ACTION: %s hits %s with %s%s for %d damage total (rolled %d vs AC %d). %s HP: %d\n", attacker->name, defender->name, w->name, off_hand_tag,
            damage, attack_roll, defender->ac, defender->name, defender->hp);
    }
    attacker->num_weapon_hits++;
}

void attack(struct CharacterSheet *attacker, struct CharacterSheet *defender, int count, struct CharacterSheet **combatants) {
    // first check if there is a usable weapon slot
    struct Weapon w;
    if (!get_weapon_slot(attacker->weapons, 0, &w)) {
        if (verbose_mode) {
            printf("%s has no usable weapon\n", attacker->name);
        }
        return;
    }
    attack_with_weapon(attacker, defender, &w, false, count, combatants);
}