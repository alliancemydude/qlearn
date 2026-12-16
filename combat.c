#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "combat.h"
#include "util.h"
#include "weapon.h"
#include "spell.h"

static const struct PotionInfo POTIONS[] = {
    {"potion of healing",          2,  2},
    {"potion of greater healing",  4,  4},
    {"potion of superior healing", 8,  8},
    {"potion of supreme healing", 10, 20},
    {NULL, 0, 0},
};

int attack_ability_modifier(const struct CharacterSheet *attacker, const struct Weapon *w) {
    if (list_contains(w->properties, "finesse")) {
        int str_mod = ability_modifier(attacker->strength);
        int dex_mod = ability_modifier(attacker->dexterity);
        return (dex_mod > str_mod) ? dex_mod : str_mod;
    }
    return ability_modifier(attacker->strength);
}

int deal_damage(struct CharacterSheet *attacker, struct CharacterSheet *defender, const struct Weapon *w, int d20, bool off_hand) {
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
    if (strcmp(attacker->class, "rogue") == 0 && !attacker->sneak_attacked_this_turn) {
        // take no damage if immune to piercing damage
        if (strcmp(defender->immunities, "piercing") == 0) {
            damage += 0;
        }

        // take damage
        for (int i = 0; i < num_sneak_attacks; i++) {
            // take half damage if resistant
            if (strcmp(defender->resistances, "piercing") == 0) {
                damage += (roll(6) / 2);
            } else {
                damage += roll(6);
            }
        }
        attacker->sneak_attacked_this_turn = true;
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
            // later add that spell effect on allies also disappears
        }
    }

    // check for reactions
    check_reaction_damaged(attacker, defender);

    return damage;
}

void check_reaction_damaged(struct CharacterSheet *attacker, struct CharacterSheet *defender) {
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
            cast_spell(defender, attacker, &spell);
            return;
        }
        }
    }
}

void attack_with_weapon(struct CharacterSheet *attacker, struct CharacterSheet *defender, const struct Weapon *w, bool off_hand) {
    // stop if the defender is dead
    if (defender->hp < 1) {
        return;
    }

    int dist = get_distance(attacker, defender);

    // check if the attack is ranged
    bool is_ranged = (w->distance_range > 0) && (dist > w->melee_range);

    int effective_range = w->melee_range;
    if (is_ranged) {
        effective_range = w->distance_range;
    }

    if (dist > effective_range) {
        if (verbose_mode) {
            printf("%s is out of range (%d ft > %d ft)\n", attacker->name, dist, effective_range);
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

    // miss
    if (attack_roll < defender->ac + defender->ac_bonus) {
    if (verbose_mode) {
        const char *off_hand_tag = "";
        if (off_hand) {
            off_hand_tag = " (off-hand)";
        }

        if (defender->ac_bonus > 0) {
            printf("%s attacks %s with %s%s: %d vs AC %d (+%d shield) - MISS\n", attacker->name, defender->name, w->name, off_hand_tag, attack_roll, defender->ac, defender->ac_bonus);
        } else {
            printf("%s attacks %s with %s%s: %d vs AC %d - MISS\n", attacker->name, defender->name, w->name, off_hand_tag, attack_roll, defender->ac);
        }
    }
    return;
}

    // deal damage
    int damage = deal_damage(attacker, defender, w, d20, off_hand);

    if (verbose_mode) {
        const char *off_hand_tag = "";
        if (off_hand) {
            off_hand_tag = " (off-hand)";
        }
        printf("%s hits %s with %s%s for %d %s damage (rolled %d vs AC %d). %s HP: %d\n", attacker->name, defender->name, w->name, off_hand_tag,
            damage, w->damage_type, attack_roll, defender->ac, defender->name, defender->hp);
    }
}

void attack(struct CharacterSheet *attacker, struct CharacterSheet *defender) {
    // first check if there is a usable weapon slot
    struct Weapon w;
    if (!get_weapon_slot(attacker->weapons, 0, &w)) {
        if (verbose_mode) {
            printf("%s has no usable weapon\n", attacker->name);
        }
        return;
    }
    attack_with_weapon(attacker, defender, &w, false);
}

void bonus_action(struct CharacterSheet *attacker, struct CharacterSheet *defender) {
    // Check if character has spells (not yet implemented)
    bool has_spells = false;

    // Check if the character has items
    bool has_items = attacker->amount_of_items > 0 && (list_contains(attacker->items, "potion of healing")
                                                   ||  list_contains(attacker->items, "potion of greater healing")
                                                   ||  list_contains(attacker->items, "potion of superior healing")
                                                   ||  list_contains(attacker->items, "potion of supreme healing"));

    // Check for offhand weapons
    char main_name[MAX_NAME_LEN];
    first_weapon(attacker->weapons, main_name, sizeof(main_name));
    char off_name[MAX_NAME_LEN];
    second_weapon(attacker->weapons, off_name, sizeof(off_name));
    bool has_offhand = false;
    bool main_usable = !(main_name[0] == '\0' || strcmp(main_name, "none") == 0);
    bool off_usable = !(off_name[0] == '\0' || strcmp(off_name, "none") == 0);
    if (main_usable && off_usable) {
        struct Weapon main_w;
        if (find_weapon(main_name, &main_w)) {
            bool needs_both_hands = list_contains(main_w.properties, "two-handed") || main_w.versatile_die_num > 0;
            if (!needs_both_hands) {
                has_offhand = true;
            }
        }
    }

    // Put valid actions in a list
    char valid[3];
    int num_valid = 0;
    if (has_spells) {
        valid[num_valid++] = 's';
    }
    if (has_offhand) {
        valid[num_valid++] = 'o';
    }
    if (has_items) {
        valid[num_valid++] = 'i';
    }

    if (num_valid == 0) {
        if (verbose_mode) {
            printf("%s has no valid bonus action\n", attacker->name);
        }
        return;
    }

    // Pick from what's allowed
    char action_to_take = valid[roll(num_valid) - 1];

    // If the action is not valid, stop
    if (action_to_take == 'n') {
        return;
    }

    if (debug_mode) {
        printf("Trying to take a bonus action\n");
    }
    if (action_to_take == 's') {
        // Cast a spell
        printf("How did you even get here\n");

    } else if (action_to_take == 'o') {
        struct Weapon off_w;
        if (!get_weapon_slot(attacker->weapons, 1, &off_w)) {
            if (verbose_mode) {
                printf("%s has no off-hand weapon\n", attacker->name);
            }
            return;
        }
        attack_with_weapon(attacker, defender, &off_w, true);

    } else if (action_to_take == 'i') {
        // Use items

        // For now, only health potions
        const struct PotionInfo *potion = NULL;
        for (int i = 0; POTIONS[i].name != NULL; i++) {
            if (list_contains(attacker->items, POTIONS[i].name)) {
                potion = &POTIONS[i];
                break;
            }
        }
        if (potion == NULL) {
            return;
        }

        int heal = potion->healing_bonus;
        for (int i = 0; i < potion->healing_die; i++) {
            heal += roll(4);
        }
        attacker->hp += heal;

        // prevent healing overflow
        if (attacker->hp > attacker->max_hp) {
            attacker->hp = attacker->max_hp;
        }

        // remove the item
        attacker->amount_of_items--;
    }
}