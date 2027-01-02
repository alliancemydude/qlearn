#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "combat.h"
#include "util.h"
#include "weapon.h"
#include "spell.h"
#include "movement.h"
#include "class_features.h"

int attack_ability_modifier(const struct CharacterSheet *attacker, const struct Weapon *w) {
    if (list_contains(w->properties, "finesse")) {
        int str_mod = ability_modifier(attacker->strength);
        int dex_mod = ability_modifier(attacker->dexterity);
        return (dex_mod > str_mod) ? dex_mod : str_mod;
    }
    return ability_modifier(attacker->strength);
}

int deal_damage(struct CharacterSheet *attacker, struct CharacterSheet *defender, const struct Weapon *w, int d20, bool off_hand, int count, 
    struct CharacterSheet **combatants, bool has_advantage, bool has_disadvantage) {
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

    // great weapon fighting only applies to two-handed / versatile melee weapons
    bool is_two_handed = list_contains(w->properties, "two-handed") || w->versatile_die_num > 0;

    for (int i = 0; i < die_num; i++) {
        int roll_num = roll(die_type);
        if (is_two_handed && strcmp(attacker->fighting_style, "great weapon fighting") == 0) {
            if (roll_num < 3) {
                roll_num = 3;
            }
        }
        damage += roll_num;
    }

    // do sneak attack
    if (strcmp(attacker->class, "rogue") == 0 && !attacker->sneak_attacked_this_turn){
        damage += sneak_attack(attacker, defender, combatants, count, has_advantage, has_disadvantage);
    }

    // add radiant strikes for paladins
    if (strcmp(attacker->class, "paladin") == 0 && attacker->level > 10) {
        damage += radiant_strike(defender);
        
    }

    // deal buff damage
    int buff_dmg = get_buff_bonus(attacker, "weapon_damage");
    damage += buff_dmg;
    attacker->buff_bonus_damage += buff_dmg;
    if (buff_dmg > 0) {
        // consume the first weapon_damage buff
        for (int b = 0; b < attacker->buff_count; b++) {
            struct Spell sp;
            if (!find_spell(attacker->active_buffs[b], &sp)) {
                continue;
            }
            bool has_weapon_damage = false;
            for (int j = 0; j < sp.buff_stat_count; j++) {
                if (strcmp(sp.buff_stats[j], "weapon_damage") == 0) {
                    has_weapon_damage = true;
                    break;
                }
            }
            if (has_weapon_damage && sp.reaction_trigger == 1) {
                // remove this buff
                for (int k = b; k < attacker->buff_count - 1; k++) {
                    safe_copy(attacker->active_buffs[k], MAX_NAME_LEN, attacker->active_buffs[k + 1]);
                    attacker->active_buff_turns[k] = attacker->active_buff_turns[k + 1];
                }
                attacker->buff_count--;
                break;
            }
        }
    }

    // Nat 20, double die (until changed to house rule)
    if (d20 == 20 || (strcmp(attacker->subclass, "champion") == 0 && d20 == 19)) {
        for (int i = 0; i < die_num; i++) {
            damage += roll(die_type);
        }
    }

    // weapon damage bonus
    if (w->damage_bonus > 0) {
        damage += w->damage_bonus;
    }

    // Resistance and immunity
    if (list_contains(defender->immunities, w->damage_type)) {
        damage = 0;
    } else if (list_contains(defender->resistances, w->damage_type)) {
        damage = damage / 2;
    }

    // uncanny dodge for rogues
    if (strcmp(defender->class, "rogue") == 0 && defender->level > 4 && defender->has_reaction) {
        damage = uncanny_dodge(defender, damage);
    }

    // ray of enfeeblement check for strength-based weapons
    if (attacker->enfeebled && !list_contains(w->properties, "finesse")) {
        damage = damage / 2;
    }

    // prevent negatives
    if (damage < 0) {
        damage = 0;
    }

    // Take damage
    defender->hp -= damage;

    // note damage
    attacker->damage_dealt += damage;
    defender->damage_taken += damage;

    // do concentration checks
    concentration_check(defender, count, combatants, damage);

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

    // stop off-hand shield attacks if the user doesn't have shield master (add later)
    if (strcmp(w->name, "shield") == 0) {
        if (verbose_mode) {
            printf("        %s cannot attack with a shield\n", attacker->name);
        }
        return;
    }

    int dist = get_distance(attacker, defender);

    // handle opportunity attacks (range is ignored)
    if (defender->within_melee == true && get_distance(attacker, defender) > DEFAULT_MELEE_RANGE) {
        dist = DEFAULT_MELEE_RANGE;
    }

    // check if the attack is ranged
    bool has_disadvantage = false;
    bool is_ranged = (w->distance_range > 0) && (dist > w->melee_range);
    int effective_range = w->melee_range;
    if (is_ranged) {
        effective_range = w->distance_range;
        // if the attack still can't reach, try the max distance with disadvantage (generally 4x regular range)
        if (dist > effective_range) {
            effective_range = 4 * w->distance_range;
            has_disadvantage = true;
        }
    }

    if (dist > effective_range) {
        if (verbose_mode) {
            printf("        %s cannot make a weapon attack with %s (%d > %d)\n", attacker->name, w->name, dist, effective_range);
        }
        return;
    }

    // roll attack
    int attack_ability_mod = attack_ability_modifier(attacker, w);
    int d20 = roll(20);

    // break compelled duel if the caster attempts to attack another target
    // do this later
    /*
    if (list_contains(attacker->concentrating_on, "compelled duel") && !defender->compelled_to_duel) {
        
    }
    */
    
    // do advantage/disadvantage logic
    bool has_advantage = false;

    // if the defender is dodging, the attacker has disadvantage
    if (defender->dodging) {
        has_disadvantage = true;
    }

    // if the defender is prone, ranged attacks have disadvantage and melee attacks have advantage
    if (defender->prone) {
        if (is_ranged) {
            has_disadvantage = true;
        } else {
            has_advantage = true;
        }
    }

    if (defender->paralyzed) {
        has_advantage = true;
    }

    // if the attacker is prone, they have disadvantage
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

    // fix this later. for now, having dueling means you get the bonus
    int fighting_style_bonus = 0;
    if (strcmp(attacker->fighting_style, "dueling")) {
        fighting_style_bonus = 2;
    }

    // calculate the attack
    int attack_roll = d20 + attack_ability_mod + attacker->proficiency_bonus + get_buff_bonus(attacker, "weapon_attack") + attacker->bardic_inspiration + fighting_style_bonus;
    if (attacker->bardic_inspiration > 0) {
        attacker->bardic_inspiration = 0;
    }

    // count as an attack
    attacker->num_weapon_attacks++;

    // get defender AC
    int effective_ac = defender->ac + defender->ac_bonus + get_buff_bonus(defender, "ac");

    // miss
    if (attack_roll < effective_ac) {
        if (verbose_mode) {
            const char *off_hand_tag = "";
            if (off_hand) {
                off_hand_tag = " (off-hand)";
            }
            printf("        %s attacks %s with %s%s: %d vs AC %d - MISS\n", attacker->name, defender->name, w->name, off_hand_tag, attack_roll, defender->ac);
        }
        return;
    }

    // deal damage
    int damage = deal_damage(attacker, defender, w, d20, off_hand, count, combatants, has_advantage, has_disadvantage);

    if (verbose_mode) {
        const char *off_hand_tag = "";
        if (off_hand) {
            off_hand_tag = " (off-hand)";
        }
        printf("        %s hits %s with %s%s for %d damage total (rolled %d vs AC %d). %s HP: %d\n", attacker->name, defender->name, w->name, off_hand_tag,
            damage, attack_roll, defender->ac, defender->name, defender->hp);
    }

    // if this is a paladin, decide if they want to divine smite (must be a melee attack)
    if (strcmp(attacker->class, "paladin") == 0 && defender->hp > 0 && w->distance_range == 0) {
        divine_smite(attacker, defender);
    }

    attacker->num_weapon_hits++;
}

void attack(struct CharacterSheet *attacker, struct CharacterSheet *defender, int count, struct CharacterSheet **combatants) {
    // first check if there is a usable weapon slot
    struct Weapon w;
    int distance_apart = get_distance(attacker, defender);
    if (distance_apart > DEFAULT_MELEE_RANGE) {
        if (!get_weapon_slot(attacker->weapons, 2, &w)) {
            if (verbose_mode) {
                printf("        %s has no usable ranged weapon\n", attacker->name);
            }
            return;
        }
    } else {
        if (!get_weapon_slot(attacker->weapons, 0, &w)) {
            if (verbose_mode) {
                printf("        %s has no usable main-hand melee weapon\n", attacker->name);
            }
            return;
        }
    }
    attack_with_weapon(attacker, defender, &w, false, count, combatants);
}