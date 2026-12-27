#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "types.h"
#include "util.h"

int sneak_attack(struct CharacterSheet *attacker, struct CharacterSheet *defender, struct CharacterSheet **combatants, int count, bool has_advantage) {
    int damage = 0;
    bool ally_nearby = false;

    // if the rogue does not have advantage, check for an ally nearby (later add a check for swashbuckler)
    // this change is just to be a small optimization
    if (!has_advantage) {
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
            if (get_distance(combatants[i], defender) <= 5) {
                ally_nearby = true;
                break;
            }
        }
    }
    
    if (has_advantage || ally_nearby) {
        // deal rogue damage, which is ceiling(level / 2)
        int level = attacker->level;
        int divisor = 2;
        int num_sneak_attacks = (level + divisor - 1) / divisor;
        
        // take no damage if immune
        // weird style is for a small optimization
        if (list_contains(defender->immunities, "piercing")) {
            damage = 0;
        } else if (list_contains(defender->resistances, "piercing")) {
            for (int i = 0; i < num_sneak_attacks; i++) {
                damage += (roll(6) / 2);
            }
        } else {
            for (int i = 0; i < num_sneak_attacks; i++) {
                damage += roll(6);
            }
        }
        attacker->sneak_attacked_this_turn = true;
        if (verbose_mode) {
            printf("     %s's attack hit %s for %d piercing damage\n", attacker->name, defender->name, damage);
        }
    }
    return damage;
}

int uncanny_dodge(struct CharacterSheet *defender, int damage) {
    damage = damage / 2;
    defender->has_reaction = false;
    return damage;
}

int radiant_strike(struct CharacterSheet *defender) {
    int damage = 0;
    if (list_contains(defender->immunities, "radiant")) {
        damage += 0;
    } else if (list_contains(defender->resistances, "radiant")) {
        damage += roll(8) / 2;
    } else {
        damage += roll(8);
    }

    return damage;
}