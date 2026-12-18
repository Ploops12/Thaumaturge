#include "thaumaturge/session.hpp"
#include "thaumaturge/serialization.hpp"
#include "thaumaturge/creation.hpp"
#include <algorithm>
#include <json/writer.h>
#include <limits>
#include <set>
#include <stdexcept>
#include <tuple>
#include <vector>

namespace thaumaturge {
namespace {
int classTierOneSourcePage(const std::string& classId, const std::string& tenet, const std::string& ability) {
    const auto definition=std::find_if(classDetails().begin(),classDetails().end(),
        [&](const auto& candidate){return candidate.id==classId;});
    if (definition==classDetails().end()) throw std::logic_error("Missing class definition for tier-one source page");
    const auto tenetPages=definition->tierOneSourcePages.find(tenet);
    if (tenetPages==definition->tierOneSourcePages.end()) throw std::logic_error("Missing tenet source pages for " + tenet);
    const auto page=tenetPages->second.find(ability);
    if (page==tenetPages->second.end()) throw std::logic_error("Missing source page for tier-one ability " + ability);
    return page->second;
}

}

Json::Value toJson(const Character& c) {
    Json::Value root;
    root["schema_version"] = 54;
    root["size_class"] = casterSize(c);
    auto& uriAccounting=root["rules_reference"]["uri_accounting"];
    uriAccounting["source_pages"].append(11);
    uriAccounting["source_pages"].append(134);
    uriAccounting["uri_does_not_run_out_before_exhaustion"] = true;
    uriAccounting["spending_consequence_is_fatigue_per_threshold"] = true;
    uriAccounting["spent_uri_remainder_field"] = "uri_spent_toward_fatigue";
    uriAccounting["fatigue_field"] = "fatigue";
    uriAccounting["starting_uri_balance_specified_by_rules"] = false;
    uriAccounting["maximum_uri_pool_specified_by_rules"] = false;
    uriAccounting["starting_uri_spent"] = 0;
    uriAccounting["serialized_uri_integer_is_used_for_creation_legality"] = true;
    root["identity"]["name"] = c.name;
    auto& identityContext=root["identity"]["sex_gender_context"];
    identityContext["value"]=c.sexGenderContext;
    identityContext["source_pages"].append(19);
    identityContext["source_pages"].append(32);
    identityContext["source_pages"].append(99);
    identityContext["referenced_rule_contexts"]=Json::arrayValue;
    if (c.race=="ankosu") {
        Json::Value rule;
        rule["effect_id"]="ankosu_repressed";
        rule["target_relation"]="other_gender";
        rule["scope"]="social_skill_checks_interacting_with_the_other_gender";
        rule["source_page"]=32;
        identityContext["referenced_rule_contexts"].append(std::move(rule));
    }
    for (const auto& trait : c.traits) {
        if (trait.id!="attractive" && trait.id!="ugly") continue;
        Json::Value rule;
        rule["effect_id"]=trait.id;
        rule["target_relation"]="opposite_sex";
        rule["scope"]=trait.id=="attractive"?"preferential_treatment_emphasized":"worse_treatment_emphasized";
        rule["source_page"]=99;
        identityContext["referenced_rule_contexts"].append(std::move(rule));
    }
    identityContext["opposite_pairs"] = "female_male_only";
    root["identity"]["race"] = c.race;
    root["identity"]["class"] = c.characterClass;
    root["identity"]["level"] = c.level;
    root["identity"]["experience"] = c.experience;
    root["thaumaturgy"]["uri_cost_model"]["stored_cost_semantics"] = "exact_component_sum";
    root["thaumaturgy"]["uri_cost_model"]["fixed_mechanism_costs_catalogued"] = true;
    root["thaumaturgy"]["uri_cost_model"]["rule_source_pages"].append(132);
    root["thaumaturgy"]["uri_cost_model"]["rule_source_pages"].append(133);
    root["thaumaturgy"]["uri_cost_model"]["rule_source_pages"].append(134);
    root["thaumaturgy"]["uri_cost_model"]["rule_source_pages"].append(135);
    root["thaumaturgy"]["uri_cost_model"]["rule_source_pages"].append(143);
    root["thaumaturgy"]["uri_cost_model"]["rule_source_pages"].append(144);
    root["thaumaturgy"]["uri_cost_model"]["rule_source_pages"].append(145);
    root["thaumaturgy"]["uri_cost_model"]["rule_source_pages"].append(146);
    root["thaumaturgy"]["uri_cost_model"]["source_empowerment_is_runtime_choice"] = true;
    auto& recitationRules=root["thaumaturgy"]["recitation_rules"];
    recitationRules["source_pages"].append(133);
    recitationRules["source_pages"].append(134);
    recitationRules["time_sensitive"]["check_attribute"]="intelligence";
    recitationRules["time_sensitive"]["check_target_addend_to_final_uri_cost"]=10;
    recitationRules["time_sensitive"]["success_adds_final_uri_cost_to_spent_uri"]=true;
    recitationRules["time_sensitive"]["critical_success_spent_uri_cost"]=0;
    recitationRules["time_sensitive"]["failure_fizzles"]=true;
    recitationRules["time_sensitive"]["failure_spent_uri_cost"]=0;
    recitationRules["not_time_sensitive"]["intelligence_check_required"]=false;
    recitationRules["not_time_sensitive"]["recitation_automatically_succeeds"]=true;
    recitationRules["not_time_sensitive"]["successful_recitation_adds_final_uri_cost_to_spent_uri"]=true;
    recitationRules["hostile_specific_target"]["requires_mechanism_hit_roll"]=true;
    recitationRules["hostile_specific_target"]["hit_skill_comes_from_psalm_mechanism"]=true;
    recitationRules["volume"]["may_whisper"]=true;
    recitationRules["volume"]["must_produce_some_sound"]=true;
    auto& memorizationRules=root["thaumaturgy"]["memorization_rules"];
    memorizationRules["source_pages"].append(132);
    memorizationRules["source_pages"].append(133);
    memorizationRules["ordinary_prepared_psalm_limit_between_short_rests"]=5;
    memorizationRules["memorization_occurs_after_short_rest"]=true;
    memorizationRules["memorized_psalms_are_required_when_time_sensitive"]=true;
    memorizationRules["scalable_properties_may_be_adjusted_when_used"]=true;
    memorizationRules["adjusted_cost_is_recalculated_at_use"]=true;
    memorizationRules["final_uri_cost_must_not_exceed_lowest_relevant_school_skill"]=true;
    memorizationRules["literacy_required_unless_specific_exception"]=true;
    memorizationRules["cantrips_count_against_ordinary_memorized_limit"]=false;
    memorizationRules["nymph_nature_incarnate"]["literacy_exception_source_page"]=47;
    memorizationRules["nymph_nature_incarnate"]["nature_psalm_free_use_maximum_uri_cost"]=3;
    memorizationRules["nymph_nature_incarnate"]["higher_cost_still_uses_relevant_skill_ceiling"]=true;
    memorizationRules["nymph_nature_incarnate"]["other_schools_are_exempt"]=false;
    memorizationRules["wood_elf_stewards_of_nature"]["source_page"]=24;
    memorizationRules["wood_elf_stewards_of_nature"]["nature_memorization_does_not_require_literacy"]=true;
    memorizationRules["wood_elf_stewards_of_nature"]["writing_literacy_requirement_is_not_waived"]=true;
    memorizationRules["source_page_for_limit_and_timing"]=132;
    memorizationRules["source_page_for_cantrip_exclusion"]=133;
    memorizationRules["player_character_literate"]=c.literate;
    memorizationRules["creation_does_not_assume_a_short_rest_has_occurred"]=true;
    memorizationRules["ordinary_memorized_psalms_available_at_character_creation"]=false;
    memorizationRules["ordinary_memorized_psalms_creation_exclusion_source_pages"].append(12);
    memorizationRules["ordinary_memorized_psalms_creation_exclusion_source_pages"].append(132);
    memorizationRules["scion_inborn_power_starting_psalms_are_separate"]=true;
    auto& literacyRules=root["thaumaturgy"]["literacy_rules"];
    literacyRules["general_rule_source_page"]=132;
    literacyRules["character_is_literate"]=c.literate;
    literacyRules["nymph_nature_exception"]=c.race=="nymph";
    literacyRules["nymph_nature_exception_source_page"]=47;
    literacyRules["wood_elf_nature_memorization_exception"]=c.race=="wood_elf";
    literacyRules["wood_elf_nature_memorization_exception_source_page"]=24;
    for (const auto& school : thaumaturgySchools()) {
        auto& entry=literacyRules["by_school"][school.id];
        entry["can_write_psalms"]=canWritePsalmInSchool(c,school.id);
        entry["can_memorize_psalms"]=canMemorizePsalmInSchool(c,school.id);
    }
    auto& costRules=root["thaumaturgy"]["component_cost_rules"];
    costRules["multiple_aspects"]["additional_uri_per_aspect_after_first"]=1;
    costRules["multiple_aspects"]["alternative_source_talents_per_aspect_after_first"]=1;
    costRules["multiple_aspects"]["source_may_match_any_incorporated_aspect"]=true;
    costRules["multiple_aspects"]["maximum_cost_skill_uses_lowest_relevant_school_skill"]=true;
    costRules["multiple_aspects"]["source_page"]=146;
    costRules["invocation"]=invocationRules();
    costRules["source_empowerment"]["may_replace_optional_or_increased_component_uri_cost"]=true;
    costRules["source_empowerment"]["may_not_negate_baseline_uri_cost"]=true;
    costRules["source_empowerment"]["waives_recitation_intelligence_check"]=true;
    costRules["source_empowerment"]["guarantees_recitation_will_checks"]=true;
    costRules["source_empowerment"]["requires_matching_psalm_aspect"]=true;
    costRules["source_empowerment"]["source_page"]=135;
    costRules["multiple_mechanisms"]["source_talents_to_waive_each_mechanism_after_one"]=1;
    costRules["multiple_mechanisms"]["source_page"]=146;
    costRules["multiple_mechanisms"]["supported_combinations"].append("series");
    costRules["multiple_mechanisms"]["starting_enchantment_requires_enchantment_then_activation_mechanism"]=true;
    costRules["multiple_mechanisms"]["starting_enchantment_requirement_source_page"]=144;
    costRules["repeated_effects"]["source_talents_to_waive_each_repeated_instance_after_first"]=1;
    costRules["repeated_effects"]["waiver_is_optional_at_use"]=true;
    costRules["repeated_effects"]["first_instance_uri_cost_cannot_be_waived_by_this_rule"]=true;
    costRules["repeated_effects"]["source_talent_is_consumed_at_use_not_character_creation"]=true;
    costRules["repeated_effects"]["source_page"]=146;
    costRules["effect_combination"]["order"]="stage_then_sequence";
    costRules["effect_combination"]["when_one_effect_acts_on_another_duration_rule"]="longer_duration_applies_to_both";
    costRules["effect_combination"]["source_page"]=146;
    root["rules_reference"]["weapon_tag_rules"] = weaponTagRules();
    for (const auto& mechanism : thaumaturgyMechanisms()) {
        Json::Value entry;
        entry["base_uri_cost"] = mechanism.baseUriCost;
        entry["source_page"] = mechanism.sourcePage;
        root["rules_reference"]["thaumaturgy_mechanisms"][mechanism.id] = entry;
    }
    root["rules_reference"]["thaumaturgy_mechanisms"]["rune"]["requires_predetermined_activation_condition"]=true;
    root["rules_reference"]["thaumaturgy_mechanisms"]["rune"]["disappears_after_triggering"]=true;
    for (const auto& effect : thaumaturgyEffects()) {
        Json::Value entry;
        entry["name"]=effect.name; entry["source_page"]=effect.sourcePage;
        entry["cantrip_allowed"]=effect.cantripAllowed; entry["cost_summary"]=effect.costSummary;
        entry["minimum_uri_cost"]=effect.minimumUriCost>=0?Json::Value(effect.minimumUriCost):Json::Value();
        entry["structured_rules"]=effect.structuredRules;
        root["rules_reference"]["thaumaturgy_effects"][effect.id]=entry;
    }
    for (const auto& item : equipmentDefinitions())
        if (!item.ammunitionRules.empty()) root["rules_reference"]["ammunition_definitions"][item.id]=item.ammunitionRules;
    root["class_features"]["core_ability"] = c.coreAbility;
    if (c.characterClass=="warrior") {
        auto& effects=root["class_features"]["ability_effects"];
        effects["stalwart_defense"]["cannot_be_assassinated"]=true;
        effects["stalwart_defense"]["surrounding_enemies_gain_no_advantage"]=true;
        effects["stalwart_defense"]["remains_on_guard_after_three_reactions_when_surrounded"]=true;
        effects["combat_training"]["bonus_skill_ranks_per_grant"]["fighting"]=2;
        effects["combat_training"]["bonus_skill_ranks_per_grant"]["aim"]=2;
        for (const int level : {1,5,10,15})
            effects["combat_training"]["grant_levels"].append(level);
        effects["strong_back"]["encumbrance_limit_bonus"]=3;
        effects["weapon_master"]["can_draw_sheathe_switch_without_off_guard"]=true;
        effects["weapon_master"]["requires_handling_or_wielding_weapons"]=true;
        if (c.race=="nymph") {
            effects["weapon_master"]["nymph_use_context"]="Nymphs ordinarily wield no weapons (Rules.pdf p. 46); touching worked weapons can cause Purity of Nature wounds (p. 47). This is a use limitation and hazard, not a character-creation ban.";
            effects["weapon_master"]["nymph_contact_hazard_source_pages"].append(46);
            effects["weapon_master"]["nymph_contact_hazard_source_pages"].append(47);
        }
        const auto selected=std::find_if(c.classAbilitySelections.begin(),c.classAbilitySelections.end(),
            [](const auto& entry){return entry.tier==1;});
        if (selected!=c.classAbilitySelections.end()) {
            auto& tierOne=effects["tier_one"][selected->name];
            tierOne["rank"]=selected->points;
            tierOne["source_page"]=classTierOneSourcePage(c.characterClass,selected->tenet,selected->name);
            if (selected->name=="Honed Edge") {
                tierOne["trigger"]="successful_attack"; tierOne["natural_fighting_threshold"]=18-selected->points;
                tierOne["inflicts_bleeding"]=true;
            } else if (selected->name=="Pommel Strike") {
                tierOne["trigger"]="counterattack"; tierOne["deals_damage"]=false; tierOne["dazes_target"]=true;
                tierOne["maximum_target_size_classes_larger"]=1;
                tierOne["requires_weapon_with_pommel"]=true;
            } else if (selected->name=="Grounded") {
                tierOne["trigger"]="blocking_with_shield"; tierOne["shock_effect_damage_taken"]=0;
                tierOne["requires_shield"]=true;
            } else if (selected->name=="Deflect") {
                tierOne["trigger"]="blocking_with_shield"; tierOne["natural_roll_threshold"]=18-selected->points;
                tierOne["immediate_riposte"]=true; tierOne["riposte_attack_check_advantage"]=true;
                tierOne["requires_shield"]=true;
                tierOne["riposte_skills"].append("fighting"); tierOne["riposte_skills"].append("aim");
            } else if (selected->name=="Conditioning") {
                tierOne["worn_armor_encumbrance_multiplier_numerator"]=1;
                tierOne["worn_armor_encumbrance_multiplier_denominator"]=2;
                tierOne["requires_worn_armor"]=true;
                tierOne["rounding"]="up";
            } else if (selected->name=="Unbreakable") {
                tierOne["maximum_rank"]=3; tierOne["requires_armorer_tools"]=true;
                tierOne["requires_armor_to_reinforce"]=true;
                tierOne["preparation_minutes"]=60; tierOne["special_durability_added"]=selected->points;
                tierOne["prevents_damage_including_major_wounds"]=true;
                tierOne["total_durability_cannot_exceed_normal_durability"]=true;
                tierOne["special_durability_consumed_first"]=true;
            } else if (selected->name=="Fearless") {
                tierOne["flees_when_terrified"]=false;
            } else if (selected->name=="Sturdy") {
                tierOne["pain_tolerance_bonus"]=selected->points;
            } else if (selected->name=="Taunt") {
                tierOne["trigger"]="attacker_targets_a_creature_engaged_with_you";
                tierOne["attacker_hit_roll_advantage"]=true; tierOne["attacker_damage_roll_advantage"]=true;
            } else if (selected->name=="Legionnaire") {
                tierOne["ally_radius_feet"]=5; tierOne["bonus_per_rank"]=selected->points;
                tierOne["applies_to"].append("warrior"); tierOne["applies_to"].append("allies");
                tierOne["bonuses"].append("endurance"); tierOne["bonuses"].append("fighting"); tierOne["bonuses"].append("aim");
            }
            if (c.race=="nymph" && (tierOne.isMember("requires_weapon_with_pommel") || tierOne.isMember("requires_shield") || tierOne.isMember("requires_worn_armor") || tierOne.isMember("requires_armor_to_reinforce"))) {
                tierOne["nymph_use_context"]="The selected effect requires contact with or use of worked equipment; Nymphs ordinarily do not wield weapons or wear clothes (Rules.pdf p. 46), and worked armor/weapons cause Purity of Nature wounds on contact (p. 47). Selection remains legal; this is a use prerequisite/hazard.";
                tierOne["nymph_source_pages"].append(46); tierOne["nymph_source_pages"].append(47);
            }
        }
    }
    if (c.characterClass=="assassin") {
        auto& effects=root["class_features"]["ability_effects"];
        effects["assassinate"]["trigger"]= "melee_attack_on_unaware_target";
        effects["assassinate"]["attack_roll"]= "automatic_success";
        effects["assassinate"]["damage_roll"]= "automatic_success";
        effects["assassinate"]["may_kill_silently_if_attack_would_kill"]=true;
        effects["assassins_art"]["bonus_skill_ranks_per_grant"]["stealth"]=2;
        effects["assassins_art"]["bonus_skill_ranks_per_grant"]["dexterity"]=2;
        for (const int level : {1,5,10,15})
            effects["assassins_art"]["grant_levels"].append(level);
        effects["light_footed"]["skill"]="stealth";
        effects["light_footed"]["minimum_roll_for_silent_movement"]=15;
        effects["light_footed"]["silence_is_complete"]=true;
        effects["light_footed"]["works_when_check_has_disadvantage"]=false;
        effects["fast_reflexes"]["notices_stealth_attack"]=true;
        effects["fast_reflexes"]["notice_timing"]="last_instant";
        effects["fast_reflexes"]["reaction_roll_disadvantage"]=true;
        const auto selected=std::find_if(c.classAbilitySelections.begin(),c.classAbilitySelections.end(),
            [](const auto& entry){return entry.tier==1;});
        if (selected!=c.classAbilitySelections.end()) {
            auto& tierOne=effects["tier_one"][selected->name];
            tierOne["rank"]=selected->points;
            tierOne["source_page"]=classTierOneSourcePage(c.characterClass,selected->tenet,selected->name);
            if (selected->name=="Night Stalker") {
                tierOne["normal_vision_under_moonlight"]=true;
                tierOne["normal_vision_in_smoke_and_fog"]=true;
            } else if (selected->name=="Must Have Been the Wind") {
                tierOne["line_of_sight_crossing_feet_per_rank"]=10;
                tierOne["can_cross_without_being_seen"]=true;
                tierOne["perception_value_is_irrelevant"]=true;
            } else if (selected->name=="Smoke Bombs") {
                tierOne["preparation_minutes"]=20; tierOne["tools_required"]="alchemists_tools";
                tierOne["reagents_ep"]=1; tierOne["bombs_created"]=2;
                tierOne["smoke_radius_feet"]=15; tierOne["smoke_duration_seconds"]=20;
            } else if (selected->name=="Ambush") {
                tierOne["advantaged_fighting_rolls"]=selected->points;
                tierOne["benefit_duration_seconds"]=10;
                tierOne["trigger"]="reveal_from_hiding_to_unaware_enemies";
            } else if (selected->name=="Fast-Release") {
                tierOne["draught_effect_timing"]="immediately_after_application";
            } else if (selected->name=="Antivenom") {
                tierOne["tools_required"]="alchemists_tools";
                tierOne["cures_poison_in_self_or_other"]=true;
                tierOne["craft_alchemy_target_at_rank_one"]=20;
                tierOne["target_reduction_per_additional_rank"]=5;
                tierOne["derived_check_target"]=20-5*(selected->points-1);
            } else if (selected->name=="Explosive Charge") {
                tierOne["preparation_minutes"]=30; tierOne["tools_required"]="alchemists_tools";
                tierOne["reagents_ep"]=1; tierOne["charge_weight_ep"]=2;
                tierOne["detonation_methods"].append("fuse");
                tierOne["detonation_methods"].append("trigger");
                tierOne["detonation_methods"].append("direct_ignition");
                tierOne["blast_radius_feet"]=10; tierOne["endurance_damage_value"]=25;
            } else if (selected->name=="Trap Awareness") {
                tierOne["check"]="speed_to_avoid_triggered_trap";
                tierOne["perception_fraction_numerator"]=selected->points;
                tierOne["perception_fraction_denominator"]=3;
                tierOne["perception_attribute"]="focus";
                tierOne["perception_attribute_value"]=c.attributes[static_cast<std::size_t>(Attribute::Focus)];
                tierOne["speed_roll_bonus"]=(selected->points*c.attributes[static_cast<std::size_t>(Attribute::Focus)])/3;
                tierOne["rounding"]="down";
            } else if (selected->name=="Serrated Blades") {
                tierOne["major_wounds_inflicted_cause_severe_bleeding"]=true;
            } else if (selected->name=="Slippery") {
                tierOne["bonus_per_rank_per_threat_targeting_when_surrounded"]=selected->points;
            }
            if (c.race=="nymph" && (tierOne.isMember("tools_required") || selected->name=="Poisoned Weapons" || selected->name=="Dancing Blades")) {
                tierOne["nymph_use_context"]="This selected Assassin effect requires tools or weapon use. Nymphs ordinarily do not wield weapons (Rules.pdf p. 46); contact with worked weapons causes Purity of Nature wounds (p. 47). Selection remains legal.";
                tierOne["nymph_source_pages"].append(46); tierOne["nymph_source_pages"].append(47);
            }
        }
    }
    if (c.characterClass=="berserker") {
        auto& effect=root["class_features"]["ability_effects"]["berserk"];
        effect["duration_minutes"]=30;
        effect["requires_creation_choice"]= "two_distinct_empowered_attributes";
        effect["will_value_added_to_each_empowered_attribute"]=true;
        effect["will_is_doubled_if_empowered"]=true;
        effect["source_page"]=70;
        effect["ending_below_pain_threshold"]["pain_threshold"]=10;
        effect["ending_below_pain_threshold"]["fatigue_formula"]="10 - current_pain";
        effect["ending_below_pain_threshold"]["source_page"]=70;
        effect["ending_below_pain_threshold"]["fatigue_equals_remaining_pain_threshold"]=true;
        effect["ending_below_pain_threshold"]["incapacitated"]=true;
        effect["ending_below_pain_threshold"]["loses_consciousness"]=true;
        effect["reuse_before_short_rest"]["causes_permanent_wound"]=true;
        auto& effects=root["class_features"]["ability_effects"];
        for (const auto& category : {"demons","dragon_kin","thaumar"}) {
            Json::Value bonus; bonus["category"]=category; bonus["bonus_ranks"]=10;
            effects["monster_hunter"]["creature_study_bonuses"].append(bonus);
        }
        effects["tenacity"]["failed_death_saves_before_death"]=2;
        effects["undaunted"]["unaffected_by_conditions"].append("terror");
        effects["undaunted"]["unaffected_by_conditions"].append("distraction");
        effects["undaunted"]["unaffected_by_conditions"].append("confusion");
        effects["undaunted"]["unaffected_by_conditions"].append("panic");
        const auto selected=std::find_if(c.classAbilitySelections.begin(),c.classAbilitySelections.end(),
            [](const auto& entry){return entry.tier==1;});
        if (selected!=c.classAbilitySelections.end()) {
            auto& tierOne=effects["tier_one"][selected->name];
            tierOne["rank"]=selected->points;
            tierOne["source_page"]=classTierOneSourcePage(c.characterClass,selected->tenet,selected->name);
            if (selected->name=="Prepared Strike") {
                tierOne["requires_two_handed_weapon"]=true;
                tierOne["fighting_check_disadvantage"]=true; tierOne["damage_check_advantage"]=true;
                tierOne["additional_armor_durability_damage"]=1;
            } else if (selected->name=="Cleave") {
                tierOne["requires_two_handed_weapon"]=true;
                tierOne["additional_targets_not_berserking"]=1;
                tierOne["additional_targets_while_berserking"]=selected->points;
            } else if (selected->name=="Will to Live") {
                tierOne["death_save_attribute"]="will";
            } else if (selected->name=="Quiet Resolve") {
                tierOne["attribute_value_added_to_any_check"]="will";
                tierOne["uses_per_short_rest"]=selected->points;
            } else if (selected->name=="Fast Metabolism") {
                tierOne["draught_effect_time_after_consumption_seconds"]=30;
            } else if (selected->name=="Resilience") {
                tierOne["additional_draughts_consumed_without_illness"]=selected->points;
            } else if (selected->name=="Whirlwind Howl") {
                const auto aspect=c.classChoices.find("whirlwind_howl_aspect");
                if (aspect!=c.classChoices.end() && !aspect->second.empty()) tierOne["elemental_aspect"]=aspect->second.front();
                tierOne["trigger"]="entering_berserk"; tierOne["explosion_radius_feet"]=30;
                tierOne["damage_based_on_attribute"]="will"; tierOne["damage_resolution"]="as_a_psalm";
            } else if (selected->name=="Searing Anger") {
                tierOne["cantrip_count"]=static_cast<Json::UInt>(c.berserkCantrips.size());
                tierOne["activation_mode"] = "nonverbal_manifestation";
                tierOne["requires_psalm_recitation"] = false;
                tierOne["maximum_base_uri_cost"]=4; tierOne["usable_only_while_berserking"]=true;
                tierOne["consumes_uri"]=false; tierOne["requires_intelligence_check"]=false;
                tierOne["requires_thaumetic_study_ranks"]=false; tierOne["changeable_only_when_leveling_up"]=true;
            } else if (selected->name=="Multitasker") {
                tierOne["thrown_items"].append("daggers"); tierOne["thrown_items"].append("javelins");
                tierOne["thrown_items"].append("non_weapon_items"); tierOne["functions_as_dual_wielded_with_equipped_weapon"]=true;
            } else if (selected->name=="Go for the Eyes") {
                tierOne["damage_bonus_vs_precision_targets_with_ranged_weapons"]=selected->points;
            }
        }
    }
    if (c.characterClass=="monk") {
        auto& effects=root["class_features"]["ability_effects"];
        auto& access=root["class_features"]["resource_access"];
        access["resource"]="ki";
        access["usable"]=c.race!="high_elf" && c.race!="golem" && c.race!="atlantean";
        access["source_page"]=84;
        access["core_ability_source_page"]=85;
        if (!access["usable"].asBool()) {
            access["restriction_id"]="no_living_body_for_ki";
            access["restricted_features"].append("ki_core_ability");
            access["restricted_features"].append("ki_based_abilities");
            access["non_ki_starting_abilities"].append("Meditate");
            access["non_ki_starting_abilities"].append("Brass Knuckles");
            access["non_ki_starting_abilities"].append("Mighty Leap");
        }
        effects["ki"]["defensive_stance_is_reaction"]=true;
        effects["ki"]["usable"]=access["usable"];
        effects["ki"]["source_page"]=85;
        if (!access["usable"].asBool()) {
            effects["ki"]["blocked_by_racial_resource_access"]=true;
            effects["ki"]["restriction_id"]=access["restriction_id"];
            effects["ki"]["restriction_source_page"]=84;
        }
        effects["ki"]["requires_ki"]=true;
        effects["ki"]["defensive_stance_prevents_physical_damage"]=true;
        effects["ki"]["defensive_stance_prevents_status_effects"]=true;
        effects["ki"]["defensive_stance_cost_minor_fatigue"]=1;
        effects["ki"]["ignore_pain_effect_on_roll"]=true;
        effects["ki"]["ignore_pain_cost_minor_fatigue"]=1;
        effects["meditate"]["fatigue_recovered_per_interval"]=1;
        effects["meditate"]["interval_minutes"]=10;
        effects["brass_knuckles"]["unarmed_attacks_damage_armor"]=true;
        effects["brass_knuckles"]["can_parry_weapon_attacks_while_unarmed"]=true;
        effects["mighty_leap"]["jump_height_feet"]=30;
        effects["mighty_leap"]["horizontal_jump_distance_feet"]=60;
        const auto selected=std::find_if(c.classAbilitySelections.begin(),c.classAbilitySelections.end(),
            [](const auto& entry){return entry.tier==1;});
        if (selected!=c.classAbilitySelections.end()) {
            auto& tierOne=effects["tier_one"][selected->name];
            tierOne["rank"]=selected->points;
            tierOne["source_page"]=classTierOneSourcePage(c.characterClass,selected->tenet,selected->name);
            tierOne["requires_ki"]=false;
            tierOne["usable"]=true;
            if (selected->name=="Misdirection") {
                tierOne["on_counterattack_can_redirect_attack_to_another_target"]=true;
            } else if (selected->name=="Windfist") {
                tierOne["additional_unarmed_attacks_after_success"]=selected->points;
                tierOne["maximum_rank"]=3; tierOne["requires_unarmored"]=true;
                tierOne["requires_both_hands_empty"]=true;
            } else if (selected->name=="Metabolic Control") {
                tierOne["rations_days_per_week"]=1; tierOne["can_hold_breath_hours"]=4;
            } else if (selected->name=="Second Wind") {
                tierOne["maximum_rank"]=3; tierOne["uses_per_day"]=1;
                tierOne["fatigue_recovered_per_use"]=selected->points;
            } else if (selected->name=="Spirit Wave") {
                tierOne["requires_ki"]=true;
                tierOne["object_manipulation_range_feet"]=50;
                tierOne["object_manipulation_max_weight_pounds"]=10;
                tierOne["force_blast_range_feet"]=20; tierOne["force_blast_cost_minor_fatigue"]=1;
                tierOne["force_blast_force_pounds_formula"]="Will roll * 20";
            } else if (selected->name=="Expanded Awareness") {
                tierOne["requires_ki"]=true;
                tierOne["maximum_rank"]=3; tierOne["sensing_radius_feet_per_rank"]=10;
                tierOne["sensing_radius_feet"]=10*selected->points;
                tierOne["senses_in_all_directions"]=true;
            } else if (selected->name=="Drunken Fist") {
                tierOne["while_drunk_attribute_bonuses"]["strength"]=1;
                tierOne["while_drunk_attribute_bonuses"]["endurance"]=1;
                tierOne["while_drunk_attribute_bonuses"]["will"]=1;
            } else if (selected->name=="Dull Pain") {
                tierOne["maximum_rank"]=3; tierOne["while_drunk_pain_tolerance_bonus"]=selected->points;
            } else if (selected->name=="Enlightenment") {
                tierOne["while_meditating_can_project_psyche_to"].append("astral_sphere");
                tierOne["while_meditating_can_project_psyche_to"].append("pandemonium");
            } else if (selected->name=="Imposing Rage") {
                tierOne["requires_ki"]=true;
                tierOne["maximum_rank"]=3; tierOne["radius_feet"]=50;
                tierOne["bravado_target_formula"]="5 + 5 * rank";
                tierOne["bravado_target"]=5+5*selected->points;
                tierOne["failure_condition"]="terrified_of_monk_for_one_hour";
                tierOne["user_suffers_minor_fatigue"]=true;
            }
            if (tierOne["requires_ki"].asBool()) {
                tierOne["usable"]=access["usable"];
                if (!access["usable"].asBool()) {
                    tierOne["blocked_by_racial_resource_access"]=true;
                    tierOne["restriction_id"]=access["restriction_id"];
                    tierOne["restriction_source_page"]=84;
                }
            }
            if (c.race=="high_elf" &&
                (selected->name=="Misdirection" || selected->name=="Windfist")) {
                auto& interaction=root["class_features"]["race_interactions"]["high_elf_monk"];
                interaction["class_selection_prohibited_by_rules"]=false;
                interaction["selected_tier_one_ability"]=selected->name;
                interaction["selected_ability_source_page"]=86;
                interaction["selected_ability_requires_physical_interaction"]=true;
                interaction["selected_ability_is_ki_dependent"]=false;
                interaction["physical_sphere_direct_interaction_available"]=false;
                interaction["selected_ability_usable_in_physical_sphere"]=false;
                interaction["metaphysical_projection_removes_ethereal_form_in_other_spheres"]=true;
                interaction["current_sphere_and_target_context_selected_in_creation"]=false;
                interaction["other_sphere_or_projection_use_status"] = "requires_target_in_same_nonphysical_sphere";
                interaction["source_pages"].append(21);
                interaction["source_pages"].append(86);
            }
        }
    }
    if (c.characterClass=="ranger") {
        auto& effects=root["class_features"]["ability_effects"];
        const int recitationRestrictionPage=c.race=="pale_elf"?19:34;
        const std::string recitationRestrictionId=c.race=="pale_elf"?"severed_connection":"robotic";
        root["thaumaturgy"]["ranger_nature_cantrip_rules"]["selected_from_memorized_nature_psalms"]=true;
        root["thaumaturgy"]["ranger_nature_cantrip_rules"]["requires_psalm_recitation"]=true;
        root["thaumaturgy"]["ranger_nature_cantrip_rules"]["can_be_recited"]=c.canUseUri;
        root["thaumaturgy"]["ranger_nature_cantrip_rules"]["blocked_by_racial_rule"]=!c.canUseUri;
        root["thaumaturgy"]["ranger_nature_cantrip_rules"]["rule_source_pages"].append(77);
        root["thaumaturgy"]["ranger_nature_cantrip_rules"]["rule_source_pages"].append(132);
        if (!c.canUseUri) {
            root["thaumaturgy"]["ranger_nature_cantrip_rules"]["restriction_id"]=recitationRestrictionId;
            root["thaumaturgy"]["ranger_nature_cantrip_rules"]["restriction_source_page"]=recitationRestrictionPage;
        }
        const auto selected=std::find_if(c.classAbilitySelections.begin(),c.classAbilitySelections.end(),
            [](const auto& entry){return entry.tier==1;});
        if (selected!=c.classAbilitySelections.end()) {
            auto& tierOne=effects["tier_one"][selected->name];
            tierOne["rank"]=selected->points;
            tierOne["source_page"]=classTierOneSourcePage(c.characterClass,selected->tenet,selected->name);
            if (selected->name=="Specialty Arrows") {
                tierOne["preparation_hours"]=2; tierOne["heads_or_rounds_created"]=5;
                tierOne["tools_required"]="fletchers_tools";
                tierOne["available_types"].append("piercing"); tierOne["available_types"].append("serrated"); tierOne["available_types"].append("noisemaker");
                tierOne["piercing_ignores_armor"]=true; tierOne["serrated_causes_bleeding"]=true;
                tierOne["noisemaker_fires_silently"]=true; tierOne["noisemaker_impact_draws_attention"]=true;
            } else if (selected->name=="Keen Sight") {
                tierOne["maximum_rank"]=3; tierOne["attack_range_bonus_feet"]=10*selected->points;
                tierOne["low_light_normal_vision_range_feet"]=10*selected->points;
                tierOne["affects_weapon_types"].append("bow"); tierOne["affects_weapon_types"].append("thrown"); tierOne["affects_weapon_types"].append("firearm");
            } else if (selected->name=="Smelling Salts") {
                tierOne["applies_to"]= "inhalant_created_by_ranger"; tierOne["fully_inhaled_unconscious_target_revived"]=true;
                tierOne["fatigue_recovered"]=1;
            } else if (selected->name=="Forager") {
                tierOne["maximum_rank"]=3; tierOne["additional_material_ep_per_survival_search_hour"]=selected->points;
            } else if (selected->name=="Wildspeech") {
                tierOne["communicates_with_animals_in_chosen_biomes"]=true;
            } else if (selected->name=="Heightened Bond") {
                tierOne["maximum_rank"]=3; tierOne["companion_will_bonus_against_control"]=2*selected->points;
                tierOne["applies_to_owned_animal_companions"]=true;
                for (const auto& companion : c.companions) {
                    if (companion.source=="wood_elf_animal_bond" || companion.source=="ranger_wildling")
                        tierOne["affected_companion_sources"].append(companion.source);
                }
            } else if (selected->name=="Zoology") {
                tierOne["can_summon_beast_avatars_from_chosen_biomes"]=true;
                tierOne["summoning_requires_will_check"]=false; tierOne["summoning_requires_search_for_target"]=false;
            } else if (selected->name=="Nature Bond") {
                tierOne["nature_cantrip_count"]=static_cast<Json::UInt>(c.rangerCantrips.size());
                tierOne["maximum_base_uri_cost"]=2;
            } else if (selected->name=="Reconnaissance") {
                tierOne["applies_in_chosen_biome"]=true; tierOne["no_disadvantage_running_while_hidden_speed_checks"]=true;
                tierOne["trackable_only_by_supernatural_means"]=true;
            } else if (selected->name=="Wild Senses") {
                tierOne["maximum_rank"]=3; tierOne["duration_seconds"]=30; tierOne["detection_radius_feet"]=200;
                tierOne["ignores_unseen_target_attack_penalty"]=true; tierOne["requires_sound_or_noticeable_smell"]=true;
                tierOne["exact_location_range_feet"]=30; tierOne["distance_estimation_error_feet"]=10;
                tierOne["uses_per_day"]=selected->points;
            }
            if (c.race=="nymph" && (tierOne.isMember("tools_required") || tierOne.isMember("affects_weapon_types"))) {
                tierOne["nymph_use_context"]="This selected Ranger effect requires tools or weapon use. Nymphs ordinarily do not wield weapons (Rules.pdf p. 46); contact with worked weapons causes Purity of Nature wounds (p. 47). Selection remains legal.";
                tierOne["nymph_source_pages"].append(46); tierOne["nymph_source_pages"].append(47);
            }
            if (c.race=="high_elf" && selected->name=="Specialty Arrows") {
                auto& interaction=root["class_features"]["race_interactions"]["high_elf_ranger"];
                interaction["class_and_ability_selection_prohibited_by_rules"]=false;
                interaction["selected_tier_one_ability"]=selected->name;
                interaction["selected_ability_source_page"]=75;
                interaction["selected_ability_physical_prerequisites"].append("fletchers_tools");
                interaction["physical_sphere_direct_interaction_available"]=false;
                interaction["projection_form_has_equipment"]=false;
                interaction["projection_form_source_page"]=142;
                interaction["starting_loadout_accompanies_projection"]=false;
                interaction["selected_ability_usable_in_physical_sphere"]=false;
                interaction["selected_ability_usable_after_projection_with_starting_loadout"]=false;
                interaction["later_acquisition_and_use_status"]="not_determined_by_level_1_starting_rules";
                interaction["source_pages"].append(21);
                interaction["source_pages"].append(75);
                interaction["source_pages"].append(142);
            }
        }
    }
    if (!c.favoritePrey.empty()) root["class_features"]["favorite_prey"] = c.favoritePrey;
    if (!c.thaumaturgyAspect.empty()) root["thaumaturgy"]["inborn_aspect"] = c.thaumaturgyAspect;
    if (c.characterClass=="scion") {
        auto& access=root["class_features"]["resource_access"];
        access["resource"]="inborn_power";
        access["usable"]=true;
        access["requires_uri_access"]=false;
        access["source_page"]=95;
        root["thaumaturgy"]["inborn_power"]["usable"] = true;
        root["thaumaturgy"]["inborn_power"]["memorized_psalm_limit"] = 5;
        root["thaumaturgy"]["inborn_power"]["maximum_base_uri_cost"] = 3;
        root["thaumaturgy"]["inborn_power"]["maximum_base_uri_cost_without_extension"] = 3;
        root["thaumaturgy"]["inborn_power"]["can_exceed_base_uri_cost_limit"] = true;
        root["thaumaturgy"]["inborn_power"]["extension_uri_per_source_talent"] = 3;
        root["thaumaturgy"]["inborn_power"]["extension_uri_per_minor_fatigue"] = 3;
        root["thaumaturgy"]["inborn_power"]["extension_payment_timing"] = "when_using_psalm";
        root["thaumaturgy"]["inborn_power"]["source_talent_aspect_must_match_psalm"] = true;
        root["thaumaturgy"]["inborn_power"]["payment_is_creation_choice"] = false;
        root["thaumaturgy"]["inborn_power"]["extension_rule_source_page"] = 95;
        root["thaumaturgy"]["inborn_power"]["source_aspect_rule_source_page"] = 135;
        root["thaumaturgy"]["inborn_power"]["consumes_uri"] = false;
        root["thaumaturgy"]["inborn_power"]["requires_uri_access"] = false;
        root["thaumaturgy"]["inborn_power"]["only_currently_memorized_psalms_can_be_used"] = true;
        root["thaumaturgy"]["inborn_power"]["memorized_psalms_change_only_on_level_up"] = true;
        root["thaumaturgy"]["inborn_power"]["limited_duration_psalms_can_be_maintained_indefinitely"] = true;
        root["thaumaturgy"]["inborn_power"]["limited_duration_psalms_require_concentration"] = true;
        root["thaumaturgy"]["inborn_power"]["other_duration_based_psalms_blocked_while_concentrating"] = true;
        root["thaumaturgy"]["inborn_power"]["memorization_and_duration_rule_source_page"] = 95;
        root["thaumaturgy"]["inborn_power"]["verbal_recitation_required"] = false;
        root["thaumaturgy"]["inborn_power"]["activation_method"] = "focused_manifestation";
        root["thaumaturgy"]["inborn_power"]["activation_time_matches_normal_psalm_recitation"] = true;
        root["thaumaturgy"]["inborn_power"]["requires_intelligence_check"] = false;
        root["thaumaturgy"]["inborn_power"]["requires_thaumetic_study_ranks"] = false;
        const auto expandedMind=std::find_if(c.classAbilitySelections.begin(),c.classAbilitySelections.end(),
            [](const auto& entry){return entry.name=="Expanded Mind";});
        if (expandedMind!=c.classAbilitySelections.end()) {
            root["thaumaturgy"]["inborn_power"]["additional_memorized_psalm_slots"]=expandedMind->points;
            root["thaumaturgy"]["inborn_power"]["memorized_psalm_limit"]=5+expandedMind->points;
        }
    }
    if (c.characterClass=="magus") {
        auto& access=root["class_features"]["resource_access"];
        access["resource"]="uri";
        access["usable"]=c.canUseUri;
        if (!c.canUseUri) {
            access["source_page"]=c.race=="pale_elf"?19:34;
            access["restriction_id"]=c.race=="pale_elf"?"severed_connection":"robotic";
            access["restricted_features"].append("magus_psalm_recitation");
        }
        root["thaumaturgy"]["cantrip_rules"]["can_be_recited"] = c.canUseUri;
        root["thaumaturgy"]["cantrip_rules"]["requires_psalm_recitation"] = true;
        root["thaumaturgy"]["cantrip_rules"]["recitation_rule_source_pages"].append(65);
        root["thaumaturgy"]["cantrip_rules"]["recitation_rule_source_pages"].append(132);
        root["thaumaturgy"]["cantrip_rules"]["blocked_by_racial_rule"] = !c.canUseUri;
        if (!c.canUseUri) {
            root["thaumaturgy"]["cantrip_rules"]["restriction_id"]=c.race=="pale_elf"?"severed_connection":"robotic";
            root["thaumaturgy"]["cantrip_rules"]["restriction_source_page"]=c.race=="pale_elf"?19:34;
        }
        root["thaumaturgy"]["cantrip_rules"]["limit"] = 3;
        root["thaumaturgy"]["cantrip_rules"]["maximum_base_uri_cost"] = 2;
        root["thaumaturgy"]["cantrip_rules"]["consumes_uri"] = false;
        root["thaumaturgy"]["cantrip_rules"]["requires_intelligence_check"] = false;
        root["thaumaturgy"]["cantrip_rules"]["counts_against_memorized_limit"] = false;
    }
    auto& magic = root["thaumaturgy"];
    for (auto& p : c.cantrips)
        magic["cantrips"].append(psalmJson(c, p));
    for (auto& p : c.berserkCantrips)
        magic["berserk_cantrips"].append(psalmJson(c, p));
    for (auto& p : c.rangerCantrips)
        magic["ranger_cantrips"].append(psalmJson(c, p));
    for (auto& p : c.memorizedPsalms)
        magic["memorized_psalms"].append(psalmJson(c, p));
    if (c.soulboundSwordPsalm)
        magic["soulbound_sword_psalm"] = psalmJson(c, *c.soulboundSwordPsalm);
    if (c.race == "atlantean" && c.racialChoices.contains("specialized_function"))
        root["racial_effects"]["specialized"]["function_rules"] =
            gameCatalog()["presets"]["specialized"][c.racialChoices.at("specialized_function")];
    const auto racialFeatureRaceDefinition=std::find_if(raceDefinitions().begin(),raceDefinitions().end(),[&](const auto& definition){return definition.id==c.race;});
    for (const auto& feature : c.racialFeatures) {
        Json::Value item;
        item["id"] = feature.id;
        item["name"] = feature.name;
        item["rule"] = feature.rule;
        if (racialFeatureRaceDefinition!=raceDefinitions().end()) item["source_page"] = racialFeatureRaceDefinition->sourcePage;
        root["racial_features"].append(item);
    }
    if (c.race=="sarophu") {
        root["racial_effects"]["hover"]["available"] = true;
        root["racial_effects"]["hover"]["can_hover"] = true;
        root["racial_effects"]["hover"]["maximum_height_feet"] = 50;
        root["racial_effects"]["hover"]["wing_count"] = 4;
        root["racial_effects"]["hover"]["source_page"] = 45;
        root["racial_effects"]["additional_arm_pairs"] = 1;
        root["racial_effects"]["additional_arm_pairs_source_page"] = 45;
        root["racial_effects"]["insectoid_limbs"]["additional_arm_pairs"] = 1;
        root["racial_effects"]["insectoid_limbs"]["location"] = "below_normal_arms";
        root["racial_effects"]["insectoid_limbs"]["source_page"] = 45;
        const auto entourage=c.racialChoices.find("cordyceps_entourage");
        root["racial_effects"]["cordyceps"]["starting_entourage_choice"] = entourage==c.racialChoices.end()?"":entourage->second;
        root["racial_effects"]["cordyceps"]["starting_entourage_source_page"] = 45;
        root["racial_effects"]["cordyceps"]["source_page"] = 45;
        root["racial_effects"]["cordyceps"]["uses_companion_power_instead_of_dr"] = true;
        root["racial_effects"]["cordyceps"]["companion_power_rules_source_page"] = 190;
        root["racial_effects"]["cordyceps"]["can_control_target"] = "insectoid_life";
        root["racial_effects"]["cordyceps"]["control_check"] = "opposed_will";
    }
    if (c.race=="human") {
        root["racial_effects"]["determination"]["source_page"] = 16;
        root["racial_effects"]["determination"]["trigger"] = "attribute_check";
        root["racial_effects"]["determination"]["fatigue_cost"] = 1;
        root["racial_effects"]["determination"]["fatigue_cost_type"] = "minor";
        root["racial_effects"]["determination"]["grants_advantage"] = true;
        root["racial_effects"]["blood_of_the_nephilim"]["source_page"] = 16;
        root["racial_effects"]["blood_of_the_nephilim"]["additional_uri_before_fatigue"] = 1;
    }
    if (c.race=="wood_elf") {
        root["racial_effects"]["animal_bond"]["communicates_with_species"] = c.racialChoices.contains("animal_bond_species") ? c.racialChoices.at("animal_bond_species") : "";
        root["racial_effects"]["animal_bond"]["source_page"] = 24;
        root["racial_effects"]["stewards_of_nature"]["source_page"] = 24;
        root["racial_effects"]["stewards_of_nature"]["may_summon_spirits_of_any_beast"] = true;
        root["racial_effects"]["stewards_of_nature"]["psalm_school"] = "nature";
        root["racial_effects"]["stewards_of_nature"]["nature_psalm_memorization_requires_literacy"] = false;
        root["racial_effects"]["stewards_of_nature"]["nature_psalm_writing_literacy_requirement_waived"] = false;
        root["racial_effects"]["nature_thaumaturgy"]["may_memorize_without_literacy"] = true;
        root["racial_effects"]["nature_thaumaturgy"]["may_recite_without_literacy"] = true;
        root["racial_effects"]["nature_thaumaturgy"]["may_summon_beast_spirits"] = true;
        root["racial_effects"]["nature_thaumaturgy"]["source_page"] = 24;
        root["racial_effects"]["nature_thaumaturgy"]["school"] = "nature";
        root["racial_effects"]["nature_thaumaturgy"]["literacy_exemption_scope"] = "memorizing_and_reciting_nature_psalms";
        root["racial_effects"]["sylvan"]["source_page"] = 24;
        Json::Value skillBonuses(Json::arrayValue);
        if (const auto race=std::find_if(raceDefinitions().begin(),raceDefinitions().end(),[](const auto& definition){return definition.id=="wood_elf";}); race!=raceDefinitions().end()) {
            for (const auto& bonus : race->bonuses) {
                Json::Value grant;
                grant["skill"] = bonus.skill;
                grant["specialization"] = bonus.specialization.empty()?Json::Value():Json::Value(bonus.specialization);
                grant["bonus_ranks"] = bonus.points;
                if (bonus.skill=="thaumetic_study" && bonus.specialization=="nature") {
                    root["racial_effects"]["stewards_of_nature"]["bonus_skill"] = bonus.skill;
                    root["racial_effects"]["stewards_of_nature"]["bonus_specialization"] = bonus.specialization;
                    root["racial_effects"]["stewards_of_nature"]["bonus_ranks"] = bonus.points;
                } else if (bonus.skill=="survival" || (bonus.skill=="creature_study" && bonus.specialization=="beasts")) {
                    skillBonuses.append(std::move(grant));
                }
            }
        }
        root["racial_effects"]["sylvan"]["bonus_skill_ranks"] = std::move(skillBonuses);
    }
    if (c.race=="pale_elf") {
        root["racial_effects"]["immortal_body"]["source_page"] = 19;
        root["racial_effects"]["severed_connection"]["source_page"] = 19;
        root["racial_effects"]["photosynthetic"]["source_page"] = 19;
        root["racial_effects"]["thick_carapace"]["source_page"] = 19;
        root["racial_effects"]["immortal_body"]["major_wounds_recover_after_short_rest"] = true;
        root["racial_effects"]["immortal_body"]["minor_wounds_recover_after_damage_free_minutes"] = 5;
        root["racial_effects"]["severed_connection"]["can_recite_psalms"] = false;
        root["racial_effects"]["severed_connection"]["can_spend_uri"] = false;
        root["racial_effects"]["photosynthetic"]["fatigue_recovered_per_hour_in_sunlight"] = 1;
        root["racial_effects"]["photosynthetic"]["fatigue_gained_per_hour_without_sunlight"] = 1;
        root["racial_effects"]["photosynthetic"]["immortal_body_lost_after_minutes_without_sunlight"] = 120;
        root["racial_effects"]["photosynthetic"]["unconscious_after_minutes_without_sunlight"] = 360;
        root["racial_effects"]["photosynthetic"]["sunlight_minutes_to_recover_consciousness"] = 30;
        root["racial_effects"]["photosynthetic"]["accelerated_fatigue_recovery_interval_minutes_after_awakening"] = 20;
        root["racial_effects"]["photosynthetic"]["accelerated_fatigue_recovery_duration_minutes_after_awakening"] = 120;
        root["racial_effects"]["thick_carapace"]["pain_tolerance"] = c.painTolerance;
    }
    if (c.race=="high_elf") {
        root["racial_effects"]["ethereal_form"]["source_page"] = 21;
        root["racial_effects"]["thaumetic_mastery"]["source_page"] = 21;
        root["racial_effects"]["untethered"]["source_page"] = 21;
        root["racial_effects"]["metaphysical"]["source_page"] = 21;
        root["racial_effects"]["ethereal_form"]["has_physical_body"] = false;
        root["racial_effects"]["ethereal_form"]["may_directly_interact_with_physical_world"] = false;
        root["racial_effects"]["ethereal_form"]["may_target_others_with_contact_psalms"] = false;
        root["racial_effects"]["ethereal_form"]["immune_to_damage_type"] = "physical";
        root["racial_effects"]["thaumetic_mastery"]["additional_uri_before_fatigue"] = 2;
        root["racial_effects"]["thaumetic_mastery"]["bonus_skill"] = "thaumetic_study";
        root["racial_effects"]["thaumetic_mastery"]["bonus_skill_points"] = 10;
        const auto specialization=c.racialChoices.find("thaumetic_study_bonus_school");
        root["racial_effects"]["thaumetic_mastery"]["bonus_skill_specialization"] =
            specialization==c.racialChoices.end()?"":specialization->second;
        root["racial_effects"]["untethered"]["vulnerable_to_uri_absorption"] = true;
        root["racial_effects"]["untethered"]["vulnerable_to_similar_metaphysical_forces"] = true;
        root["racial_effects"]["metaphysical"]["trigger"] = "projection_psalm";
        root["racial_effects"]["metaphysical"]["moves_entirely_to_another_sphere"] = true;
        root["racial_effects"]["metaphysical"]["remains_until_projection_returns_to_physical_sphere"] = true;
        root["racial_effects"]["metaphysical"]["nonphysical_spheres_remove_traits"].append("ethereal_form");
        root["racial_effects"]["metaphysical"]["nonphysical_spheres_remove_traits"].append("untethered");
        root["racial_effects"]["metaphysical"]["nonphysical_appearance"] = "former_pale_elf_form";
    }
    if (c.race=="high_elf" && c.characterClass=="assassin") {
        auto& interaction=root["class_features"]["race_interactions"]["high_elf_assassin"];
        interaction["assassinate_requires_melee_attack"]=true;
        interaction["physical_sphere_direct_interaction_available"]=false;
        interaction["assassinate_usable_while_in_physical_sphere"]=false;
        interaction["metaphysical_projection_removes_ethereal_form_in_other_spheres"]=true;
        interaction["assassinate_may_be_usable_when_physical_interaction_is_available"]=true;
        interaction["current_scene_sphere_required_to_determine_usability"]=true;
        interaction["class_and_ability_selection_prohibited_by_rules"]=false;
        interaction["projection_form_has_equipment"]=false;
        interaction["projection_form_source_page"]=142;
        interaction["starting_loadout_accompanies_projection"]=false;
        interaction["source_pages"].append(21);
        interaction["source_pages"].append(59);
        interaction["source_pages"].append(60);
        const auto selected=std::find_if(c.classAbilitySelections.begin(),c.classAbilitySelections.end(),
            [](const auto& entry){return entry.tier==1;});
        if (selected!=c.classAbilitySelections.end()) {
            interaction["selected_tier_one_ability"]=selected->name;
            interaction["selected_ability_source_page"]=classTierOneSourcePage(c.characterClass,selected->tenet,selected->name);
            const auto& effect=root["class_features"]["ability_effects"]["tier_one"][selected->name];
            interaction["selected_ability_physical_prerequisites"]=Json::arrayValue;
            auto& prerequisites=interaction["selected_ability_physical_prerequisites"];
            if (effect.isMember("tools_required")) prerequisites.append(effect["tools_required"]);
            if (effect.isMember("reagents_ep")) prerequisites.append("reagents");
            const bool itemDependent=!prerequisites.empty();
            interaction["selected_ability_requires_physical_prerequisites"]=itemDependent;
            interaction["selected_ability_usable_in_physical_sphere"]=itemDependent?Json::Value(false):Json::Value();
            interaction["selected_ability_usable_after_projection_with_starting_loadout"]=itemDependent?Json::Value(false):Json::Value();
            interaction["selected_ability_may_be_usable_after_projection_if_prerequisites_are_acquired"]=itemDependent;
            interaction["selected_ability_prerequisites_available_in_projection_form"]=false;
            if (itemDependent) interaction["source_pages"].append(classTierOneSourcePage(c.characterClass,selected->tenet,selected->name));
        }
    }
    if (c.race=="high_elf" && c.characterClass=="warrior") {
        auto& interaction=root["class_features"]["race_interactions"]["high_elf_warrior"];
        interaction["class_selection_prohibited_by_rules"]=false;
        interaction["weapon_master_requires_physical_weapon_handling"]=true;
        interaction["physical_sphere_direct_interaction_available"]=false;
        interaction["metaphysical_projection_removes_ethereal_form_in_other_spheres"]=true;
        interaction["projection_form_has_equipment"]=false;
        interaction["projection_form_source_page"]=142;
        interaction["starting_loadout_accompanies_projection"]=false;
        interaction["current_scene_sphere_required_to_determine_usability"]=true;
        interaction["source_pages"].append(21);
        interaction["source_pages"].append(55);
        const auto selected=std::find_if(c.classAbilitySelections.begin(),c.classAbilitySelections.end(),
            [](const auto& entry){return entry.tier==1;});
        if (selected!=c.classAbilitySelections.end()) {
            interaction["selected_tier_one_ability"]=selected->name;
            interaction["selected_ability_source_page"]=classTierOneSourcePage(c.characterClass,selected->tenet,selected->name);
            auto& prerequisites=interaction["selected_ability_physical_prerequisites"];
            if (selected->name=="Pommel Strike") prerequisites.append("weapon_with_pommel");
            else if (selected->name=="Grounded" || selected->name=="Deflect") prerequisites.append("shield");
            else if (selected->name=="Conditioning") prerequisites.append("worn_armor");
            else if (selected->name=="Unbreakable") {
                prerequisites.append("armorer_tools");
                prerequisites.append("armor_to_reinforce");
            }
            const bool itemDependent=!prerequisites.empty();
            interaction["selected_ability_requires_physical_equipment"]=itemDependent;
            interaction["selected_ability_usable_in_physical_sphere"]=itemDependent?Json::Value(false):Json::Value();
            interaction["selected_ability_usable_after_projection_with_starting_loadout"]=itemDependent?Json::Value(false):Json::Value(Json::nullValue);
            interaction["selected_ability_may_be_usable_after_projection_if_prerequisites_are_acquired"] = itemDependent;
            interaction["selected_ability_prerequisite_equipment_in_projection_form"] = false;
            interaction["selected_ability_usable_in_another_sphere_with_starting_loadout"] = itemDependent?Json::Value(false):Json::Value(Json::nullValue);
            interaction["later_acquisition_of_prerequisite_equipment_status"] = itemDependent ? "not_a_starting_character_creation_rule" : "not_applicable";
            interaction["source_pages"].append(142);
            if (itemDependent) interaction["source_pages"].append(classTierOneSourcePage(c.characterClass,selected->tenet,selected->name));
        }
    }
    if (c.race=="ankosu") {
        root["racial_effects"]["repressed"]["social_skill_disadvantage_target"] = "opposite_sex";
        root["racial_effects"]["repressed"]["check_category"] = "social_skill_checks";
        root["racial_effects"]["repressed"]["source_page"] = 32;
        root["racial_effects"]["scavengers"]["source_page"] = 32;
        root["racial_effects"]["nocturnal"]["source_page"] = 32;
        root["racial_effects"]["crushing_jaws"]["source_page"] = 32;
        root["racial_effects"]["scavengers"]["skill"] = "repair";
        root["racial_effects"]["scavengers"]["advantage_when"] = "creating_equipment_from_available_materials";
        root["racial_effects"]["nocturnal"]["normal_vision_except_in_complete_darkness"] = true;
        root["racial_effects"]["nocturnal"]["required_sleep_hours_per_day"] = 2;
        root["racial_effects"]["crushing_jaws"]["available_while_grappling"] = true;
        root["racial_effects"]["crushing_jaws"]["damage_attribute"] = "strength";
        root["racial_effects"]["crushing_jaws"]["damage_flat_bonus"] = 7;
        root["racial_effects"]["crushing_jaws"]["damage_type"] = "edged";
        root["racial_effects"]["crushing_jaws"]["ignores_armor"] = true;
        root["racial_effects"]["crushing_jaws"]["additional_armor_durability_damage"] = 2;
        root["racial_effects"]["crushing_jaws"]["also_damages_flesh_under_armor"] = true;
    }
    if (c.race=="atlantean") {
        const auto skillChoice=c.racialChoices.find("specialized_skill_bonus");
        const auto function=c.racialChoices.find("specialized_function");
        root["racial_effects"]["specialized"]["source_page"] = 34;
        root["racial_effects"]["specialized"]["skill_choice"] = skillChoice==c.racialChoices.end()?"":skillChoice->second;
        root["racial_effects"]["specialized"]["bonus_ranks"] = 2;
        root["racial_effects"]["specialized"]["function_and_limits"] = function==c.racialChoices.end()?"":function->second;
        root["racial_effects"]["robotic"]["source_page"] = 34;
        root["racial_effects"]["robotic"]["has_uri"] = false;
        root["racial_effects"]["robotic"]["has_spirit"] = false;
        root["racial_effects"]["robotic"]["has_soul"] = false;
        root["racial_effects"]["robotic"]["can_use_thaumaturgy"] = false;
        root["racial_effects"]["robotic"]["can_use_ki"] = false;
        root["racial_effects"]["robotic"]["can_resist_thaumetic_effects_using_will"] = false;
        root["racial_effects"]["robotic"]["immune_to_damage_type"] = "metaphysical";
        root["racial_effects"]["sufficiently_advanced"]["source_page"] = 34;
        root["racial_effects"]["sufficiently_advanced"]["atlantean_equipment_integrated_into_body"] = true;
        root["racial_effects"]["sufficiently_advanced"]["atlantean_equipment_powered_by"] = "internal_reactor";
    }
    if (c.race=="horuhai") {
        root["racial_effects"]["flight"]["can_fly"] = true;
        root["racial_effects"]["flight"]["source_page"] = 36;
        root["racial_effects"]["flight"]["uri_cost_per_minute_in_darkness_or_shade"] = 1;
        root["racial_effects"]["flight"]["direct_sunlight_offsets_flight_uri_cost"] = true;
        root["racial_effects"]["flight"]["hands_usable_while_airborne"] = false;
        root["racial_effects"]["zygodactyl"]["may_wield_with_feet_while_flying"] = true;
        root["racial_effects"]["zygodactyl"]["fighting_penalty"] = -2;
        root["racial_effects"]["zygodactyl"]["aim_penalty"] = -2;
        root["racial_effects"]["zygodactyl"]["damage_penalty"] = -2;
        root["racial_effects"]["zygodactyl"]["penalty_applies_only_when_wielding_with_feet_while_flying"] = true;
        root["racial_effects"]["zygodactyl"]["penalty_scope"] = "weapon_wielded_with_feet_during_flight";
        root["racial_effects"]["zygodactyl"]["source_page"] = 36;
        root["racial_effects"]["wadjet"]["source_page"] = 36;
        root["racial_effects"]["wadjet"]["uri_regenerated_per_interval_in_direct_sunlight"] = 1;
        root["racial_effects"]["wadjet"]["regeneration_interval_minutes"] = 10;
        root["racial_effects"]["wadjet"]["reduces_uri_spent_toward_fatigue_until_next_fatigue"] = true;
        root["racial_effects"]["wadjet"]["light_aspect_psalm_recitation_intelligence_bonus"] = 2;
        root["racial_effects"]["eye_of_horus"]["source_page"] = 36;
        root["racial_effects"]["eye_of_horus"]["advantage_on_will_to_resist"] = "thaumaturgy";
    }
    if (c.race=="sekhemi") {
        root["racial_effects"]["reflective_iris"]["source_page"] = 38;
        root["racial_effects"]["reflective_iris"]["normal_vision_in_low_light"] = true;
        root["racial_effects"]["bloodthirsty"]["source_page"] = 38;
        root["racial_effects"]["bloodthirsty"]["trigger"] = "a_non_sekhem_witnesses_the_sekhemi_killing";
        root["racial_effects"]["bloodthirsty"]["resistance_check"] = "bravado";
        root["racial_effects"]["bloodthirsty"]["resistance_check_target"] = 15;
        root["racial_effects"]["bloodthirsty"]["failure_condition"] = "terrified";
        root["racial_effects"]["bloodthirsty"]["failure_condition_duration_seconds"] = 10;
        root["racial_effects"]["untamed"]["source_page"] = 38;
        root["racial_effects"]["untamed"]["condition"] = "wearing_no_armor";
        root["racial_effects"]["untamed"]["attribute_bonuses"]["focus"] = 2;
        root["racial_effects"]["untamed"]["attribute_bonuses"]["speed"] = 2;
        root["racial_effects"]["savage"]["source_page"] = 38;
        auto& weapons=root["racial_effects"]["savage"]["natural_weapons"];
        weapons[0]["id"]="claws";
        weapons[0]["damage_attribute"]="strength";
        weapons[0]["damage_flat_bonus"]=2;
        weapons[0]["damage_type"]="edged";
        weapons[0]["bleeding_on_natural_fighting_roll_at_least"]=15;
        weapons[1]["id"]="bite";
        weapons[1]["available_while_grappling"]=true;
        weapons[1]["damage_attribute"]="strength";
        weapons[1]["damage_flat_bonus"]=4;
        weapons[1]["damage_type"]="edged";
        weapons[1]["severe_bleeding_on_successful_damage_roll"]=true;
    }
    if (c.race=="orc") {
        if (c.racialChoices.contains("guardian_spirit"))
            root["racial_effects"]["guardian_spirit"] =
                gameCatalog()["profiles"][c.racialChoices.at("guardian_spirit")];
        root["racial_effects"]["capacitance"]["solar_energy_capacity"] = 10;
        root["racial_effects"]["capacitance"]["source_page"] = 41;
        root["racial_effects"]["capacitance"]["solar_energy_gained_per_sunlit_hour"] = 1;
        root["racial_effects"]["capacitance"]["roll_bonus_energy_cost"] = 5;
        root["racial_effects"]["capacitance"]["roll_bonus_per_energy_cost"] = 1;
        for (const auto& attribute : {"focus","strength","speed"})
            root["racial_effects"]["capacitance"]["supported_roll_attributes"].append(attribute);
        root["racial_effects"]["capacitance"]["fatigue_recovery_energy_cost"] = 5;
        root["racial_effects"]["capacitance"]["light_damage_energy_cost"] = 1;
        root["racial_effects"]["capacitance"]["electric_damage_energy_cost"] = 1;
        root["racial_effects"]["capacitance"]["unsupported_surface_energy_cost"] = 1;
        root["racial_effects"]["capacitance"]["unsupported_surface_duration_minutes"] = 10;
        root["racial_effects"]["capacitance"]["surface_clinging_energy_cost"] = 1;
        root["racial_effects"]["capacitance"]["object_strengthening_energy_cost"] = 1;
        root["racial_effects"]["capacitance"]["liquid_erupt_energy_cost"] = 1;
        root["racial_effects"]["capacitance"]["maximum_liquid_erupt_volume_cubic_feet"] = 1;
    }
    if (c.race=="drakari") {
        const auto aspect=c.racialChoices.find("heartfire_aspect");
        root["racial_effects"]["heartfire"]["source_page"] = 30;
        root["racial_effects"]["dragon_bones"]["source_page"] = 30;
        if (aspect!=c.racialChoices.end()) root["racial_effects"]["heartfire"]["elemental_aspect"]=aspect->second;
        root["racial_effects"]["heartfire"]["free_effect_uri_equivalent_limit"]=2;
        root["racial_effects"]["heartfire"]["unlimited_duration"]=true;
        root["racial_effects"]["heartfire"]["maximum_concurrent_applications"]=1;
        root["racial_effects"]["heartfire"]["minor_fatigue_per_two_uri_over_limit"]=1;
        root["racial_effects"]["heartfire"]["requires_psalm"]=false;
        root["racial_effects"]["heartfire"]["determined_by"]="draconic_parentage";
        root["racial_effects"]["heartfire"]["uri_spent"]=0;
        root["racial_effects"]["extinguished"]["active_at_creation"]=false;
        root["racial_effects"]["dragon_bones"]["first_major_wound_treated_as_minor"]=true;
        root["racial_effects"]["pariah"]["charisma_disadvantage_with_other_races"]=true;
        root["racial_effects"]["pariah"]["frequently_accosted_by_others"]=true;
        root["racial_effects"]["pariah"]["accosting_frequency"] = "first_settlement_entry_per_day";
        root["racial_effects"]["pariah"]["geographic_scope"]="anywhere_they_go";
        root["racial_effects"]["pariah"]["accosting_event"] = "hostile_greeting";
        root["racial_effects"]["pariah"]["source_page"]=30;
        root["racial_effects"]["extinguished"]["loses_effects"].append("heartfire");
        root["racial_effects"]["extinguished"]["source_page"] = 30;
        root["racial_effects"]["extinguished"]["loses_effects"].append("dragon_bones");
        root["racial_effects"]["extinguished"]["attribute_modifiers"]["endurance"]=-5;
        root["racial_effects"]["extinguished"]["attribute_modifiers"]["strength"]=-5;
        root["racial_effects"]["extinguished"]["death_within_days"]=5;
        root["racial_effects"]["extinguished"]["heartfire_can_be_stolen_by"].append("drain_psalm");
        root["racial_effects"]["extinguished"]["heartfire_can_be_stolen_by"].append("similar_effect");
        root["racial_effects"]["extinguished"]["heartfire_can_be_destroyed_by"]="metaphysical_damage";
    }
    if (c.race=="dwarf") {
        root["racial_effects"]["vision"]["source_page"]=26;
        root["racial_effects"]["vision"]["mode"]="infrared_heat_signature";
        root["racial_effects"]["vision"]["heat_sources_visible_in_darkness"]=true;
        root["racial_effects"]["vision"]["heat_producing_objects_and_creatures_perceived_regardless_of_light"] = true;
        root["racial_effects"]["vision"]["living_creature_silhouettes_perceived_regardless_of_light"] = true;
        root["racial_effects"]["vision"]["no_darkness_penalty_to_detect_or_attack_heat_sources"] = true;
        root["racial_effects"]["vision"]["darkness_penalty_actions_for_other_targets"].append("detect");
        root["racial_effects"]["vision"]["darkness_penalty_actions_for_other_targets"].append("attack");
        root["racial_effects"]["vision"]["other_targets_with_darkness_penalties"].append("inanimate_objects");
        root["racial_effects"]["vision"]["other_targets_with_darkness_penalties"].append("non_living_creatures");
        root["racial_effects"]["vision"]["other_targets_with_darkness_penalties"].append("cold_blooded_creatures");
        root["racial_effects"]["vision"]["silhouette_detail"]="living_creatures_and_heat_sources";
        root["racial_effects"]["vision"]["ordinary_penalties_remain_for_non_heat_sources"] = true;
        root["racial_effects"]["vision"]["ordinary_penalties_remain_for_nonliving_and_cold_blooded_targets"] = true;
        root["racial_effects"]["stone_skin"]["source_page"]=26;
        root["racial_effects"]["stone_skin"]["pain_tolerance"] = c.painTolerance;
        root["racial_effects"]["fire_and_steel"]["source_page"]=26;
        root["racial_effects"]["fire_and_steel"]["may_purchase_dwarven_starting_equipment"] = true;
        root["racial_effects"]["mortal_blood"]["source_page"]=26;
        root["racial_effects"]["mortal_blood"]["uri_threshold_modifier"] = c.uriThresholdModifier;
    }
    if (c.race=="golem") {
        root["racial_effects"]["imperfect_ritual"]["source_page"] = 28;
        root["racial_effects"]["imperfect_ritual"]["mind_rune_has_limited_capacity"] = true;
        root["racial_effects"]["imperfect_ritual"]["amnesia_condition"] = "mortal_transformed_into_golem";
        root["racial_effects"]["imperfect_ritual"]["amnesia_frequency"] = "often";
        root["racial_effects"]["imperfect_ritual"]["amnesia_extent"] = "extensive";
        root["racial_effects"]["imperfect_ritual"]["amnesia_permanence"] = "permanent";
        root["racial_effects"]["imperfect_ritual"]["applies_to_all_golems"] = false;
        root["racial_effects"]["knowledge_skill_penalty"]=-3;
        root["racial_effects"]["knowledge_skill_penalty_applies_to_specializations"]=true;
        root["racial_effects"]["knowledge_skill_penalty_applies_to"]="all Knowledge skills, including class-granted Knowledge: Celestial";
        root["racial_effects"]["knowledge_skill_penalty_source_pages"].append(28);
        root["racial_effects"]["knowledge_skill_penalty_source_pages"].append(79);
        root["racial_effects"]["knowledge_skill_penalty_source_pages"].append(103);
        root["racial_effects"]["stone_body"]["source_page"] = 28;
        for (const auto& status : {"burning","bleeding","severe_bleeding","shock","daze","paralysis"})
            root["racial_effects"]["stone_body"]["immunities"].append(status);
        root["racial_effects"]["stone_body"]["does_not_breathe"]=true;
        root["racial_effects"]["stone_body"]["resists_damage_type"]="edged";
        root["racial_effects"]["stone_body"]["damage_resolution"]="attacker_rolls_with_disadvantage";
        root["racial_effects"]["stone_body"]["natural_healing"]=false;
        root["racial_effects"]["stone_body"]["healing_skill_effective"]=false;
        root["racial_effects"]["stone_body"]["healing_psalm_effective"]=false;
        for (const auto& method : {"relevant_craft","transmutation_of_constituent_material","repair"})
            root["racial_effects"]["stone_body"]["repair_methods"].append(method);
        root["racial_effects"]["stone_body"]["repair_requires_materials"]=true;
        root["racial_effects"]["spellbound"]["source_page"] = 28;
        root["racial_effects"]["spellbound"]["forehead_glyph_required_for_life"]=true;
        root["racial_effects"]["spellbound"]["cannot_be_killed_while_glyph_intact"]=true;
        root["racial_effects"]["spellbound"]["glyph_destruction_causes_instant_death"]=true;
        root["racial_effects"]["spellbound"]["major_wound_can_destroy_glyph"]=true;
        root["racial_effects"]["spellbound"]["death_saves"]=false;
        root["racial_effects"]["spellbound"]["can_bleed_out"]=false;
        root["racial_effects"]["heavy"]["large_check_categories"].append("endurance");
        root["racial_effects"]["heavy"]["large_check_categories"].append("grappling");
        root["racial_effects"]["heavy"]["large_check_categories"].append("bravado");
        root["racial_effects"]["heavy"]["medium_check_categories"].append("fighting");
        root["racial_effects"]["heavy"]["medium_check_categories"].append("aim");
        root["racial_effects"]["heavy"]["medium_check_categories"].append("perception");
        root["racial_effects"]["heavy"]["source_page"] = 28;
        root["racial_effects"]["heavy"]["weighs_as_large_creature"] = true;
        root["racial_effects"]["heavy"]["weight_equivalence"] = "large_creature";
    }
    if (c.race=="imago") {
        root["racial_effects"]["natural_weapons"][0]["source_page"]=43;
        root["racial_effects"]["natural_weapons"][0]["id"]="venomous_spurs";
        root["racial_effects"]["natural_weapons"][0]["base_weapon_id"]="dagger";
        const auto dagger=std::find_if(equipmentDefinitions().begin(),equipmentDefinitions().end(),[](const auto& definition){return definition.id=="dagger";});
        if (dagger!=equipmentDefinitions().end())
            root["racial_effects"]["natural_weapons"][0]["base_weapon_rules"]=dagger->weaponRules;
        root["racial_effects"]["natural_weapons"][0]["damage_type"]="poison";
        root["racial_effects"]["natural_weapons"][0]["venom_physical_skill_disadvantage_seconds"]=600;
        root["racial_effects"]["undying"]["source_page"]=43;
        root["racial_effects"]["undying"]["survives_without_head"]=true;
        root["racial_effects"]["undying"]["immune_to_bleeding"]=true;
        root["racial_effects"]["undying"]["immune_to_severe_bleeding"]=true;
    }
    if (c.race=="nymph") {
        root["racial_effects"]["equipment_interaction"]["ordinary_clothing_worn"]=false;
        root["racial_effects"]["equipment_interaction"]["ordinary_weapons_wielded"]=false;
        root["racial_effects"]["equipment_interaction"]["source_page"]=46;
        root["racial_effects"]["equipment_interaction"]["weapon_and_armor_contact_hazard_effect_id"]="purity_of_nature";
        root["racial_effects"]["equipment_interaction"]["contact_hazard_source_page"]=47;
        root["racial_effects"]["equipment_interaction"]["weapon_or_armor_purchase_banned_by_racial_rule"]=false;
        root["racial_effects"]["youthful_beauty"]["bonus_charisma_ranks"]=5;
        root["racial_effects"]["youthful_beauty"]["source_page"]=47;
        root["racial_effects"]["youthful_beauty"]["charisma_rank_cap"]=Json::Value();
        root["racial_effects"]["purity_of_nature"]["contact_damage_type"]="minor_wound";
        root["racial_effects"]["purity_of_nature"]["source_page"]=47;
        root["racial_effects"]["purity_of_nature"]["damage_interval_seconds"]=10;
        root["racial_effects"]["purity_of_nature"]["applies_to_tool_worked_materials"]=true;
        root["racial_effects"]["purity_of_nature"]["explicitly_includes"][0]="armor";
        root["racial_effects"]["purity_of_nature"]["explicitly_includes"][1]="weapons";
        root["racial_effects"]["nature_incarnate"]["aspect"]="nature";
        root["racial_effects"]["nature_incarnate"]["source_page"]=47;
        root["racial_effects"]["nature_incarnate"]["maximum_base_uri_cost"]=3;
        root["racial_effects"]["nature_incarnate"]["requires_memorization"]=false;
        root["racial_effects"]["nature_incarnate"]["uri_cost"]=0;
        root["racial_effects"]["nature_incarnate"]["requires_intelligence_check"]=false;
        root["racial_effects"]["nature_incarnate"]["maximum_concurrent_psalms"]=1;
        root["racial_effects"]["nature_incarnate"]["duration"]="indefinite";
        root["racial_effects"]["nature_incarnate"]["creation_and_memorization_require_literacy"]=false;
        const bool hasAttractive=std::any_of(c.traits.begin(),c.traits.end(),[](const auto& trait){return trait.id=="attractive";});
        const bool hasUgly=std::any_of(c.traits.begin(),c.traits.end(),[](const auto& trait){return trait.id=="ugly";});
        if (hasAttractive) {
            auto& interaction=root["trait_race_interactions"]["nymph_youthful_beauty_with_attractive"];
            interaction["race_feature_id"]="youthful_beauty";
            interaction["trait_id"]="attractive";
            interaction["status"]="overlapping_nonnumeric_social_traits";
            interaction["nymph_beauty_is_in_the_eyes_of_all"] = true;
            interaction["attractive_trait_emphasis_includes_opposite_sex"] = true;
            interaction["attractive_trait_has_numeric_modifier"] = false;
            interaction["stacked_numeric_social_modifier_specified"] = false;
            interaction["trait_selection_remains_legal"] = true;
            interaction["source_pages"].append(47);
            interaction["source_pages"].append(99);
        }
        if (hasUgly) {
            auto& interaction=root["trait_race_interactions"]["nymph_youthful_beauty_with_ugly"];
            interaction["race_feature_id"]="youthful_beauty";
            interaction["trait_id"]="ugly";
            interaction["nymph_beauty_is_in_the_eyes_of_all"] = true;
            interaction["ugly_trait_claims_worse_treatment_due_to_appearance"] = true;
            interaction["appearance_precedence"] = "trait_overrides_racial_appearance";
            interaction["trait_selection_remains_legal"] = true;
            interaction["racial_trait_restriction_specified"] = false;
            interaction["source_pages"].append(47);
            interaction["source_pages"].append(101);
        }
    }
    if (c.race=="gorgon") {
        root["racial_effects"]["petrifying_gaze"]["source_page"] = 50;
        root["racial_effects"]["petrifying_gaze"]["requires_eye_contact"] = true;
        root["racial_effects"]["petrifying_gaze"]["actual_effect"] = "daze";
        root["racial_effects"]["petrifying_gaze"]["actually_petrifies"] = false;
        root["racial_effects"]["petrifying_gaze"]["daze_check_before_next_action"] = "d20";
        root["racial_effects"]["petrifying_gaze"]["daze_recovery_minimum"] = 12;
        root["racial_effects"]["petrifying_gaze"]["daze_failure"] = "lose_action_and_retry_next_action";
        root["racial_effects"]["petrifying_gaze"]["daze_source_page"] = 119;
        root["racial_effects"]["petrifying_gaze"]["may_force_eye_contact_with_unwilling_target"] = true;
        root["racial_effects"]["petrifying_gaze"]["unwilling_target_check"] = "opposed_focus";
        root["racial_effects"]["petrifying_gaze"]["unwilling_target_opposed_check_attribute"] = "focus";
        root["racial_effects"]["petrifying_gaze"]["unwilling_target_opposed_check_participants"] = Json::arrayValue;
        root["racial_effects"]["petrifying_gaze"]["unwilling_target_opposed_check_participants"].append("gorgon");
        root["racial_effects"]["petrifying_gaze"]["unwilling_target_opposed_check_participants"].append("target");
        root["racial_effects"]["petrifying_gaze"]["enables_followup_paralyzing_bite"] = true;
        root["racial_effects"]["serpentine_body"]["advantage_on_grappling"] = true;
        root["racial_effects"]["serpentine_body"]["source_page"] = 50;
        root["racial_effects"]["serpentine_body"]["lower_body_armor_durability"] = 1;
        root["racial_effects"]["serpentine_body"]["armor_region"] = "lower_body_past_pelvis";
        root["racial_effects"]["serpentine_body"]["armor_durability_recovers_after_short_rest"] = true;
        root["racial_effects"]["serpentine_body"]["lower_body_past_pelvis_contains_vital_organs"] = false;
        root["racial_effects"]["serpentine_body"]["armor_endurance_bonus"] = 0;
        root["racial_effects"]["serpentine_body"]["armor_minor_wound_resistance"] = 0;
        root["racial_effects"]["venomous_fangs"]["available_while_grappling"] = true;
        root["racial_effects"]["venomous_fangs"]["source_page"] = 50;
        root["racial_effects"]["venomous_fangs"]["effect"] = "paralyze";
        root["racial_effects"]["venomous_fangs"]["effect_is_instant"] = true;
        root["racial_effects"]["venomous_fangs"]["duration_minutes"] = 1;
        root["racial_effects"]["venomous_fangs"]["uses_per_short_rest"] = 2;
        root["racial_effects"]["venomous_fangs"]["uses_replenished_after_short_rest"] = true;
    }
    if (c.race=="maricora") {
        root["racial_effects"]["aquatic"]["source_page"] = 53;
        root["racial_effects"]["aquatic"]["can_breathe_underwater"] = true;
        root["racial_effects"]["aquatic"]["survives_at_any_depth"] = true;
        root["racial_effects"]["aquatic"]["advantage_on_speed_checks_in_water"] = true;
        root["racial_effects"]["aquatic"]["automatic_swimming_success_difficulty_at_most"] = 20;
        root["racial_effects"]["bioluminescence"]["source_page"] = 53;
        root["racial_effects"]["bioluminescence"]["maximum_illumination_radius_feet"] = 30;
        root["racial_effects"]["bioluminescence"]["illumination_control_status"] = "always_on";
        root["racial_effects"]["bioluminescence"]["stealth_disadvantage_on_checks_to_avoid_being_seen"] = true;
        root["racial_effects"]["bioluminescence"]["stealth_disadvantage_source_page"] = 53;
        root["racial_effects"]["bioluminescence"]["forehead_cell_blinds_targets_in_line_of_sight"] = true;
        root["racial_effects"]["bioluminescence"]["forehead_blinding_uses_per_short_rest"] = 3;
        root["racial_effects"]["bioluminescence"]["forehead_blinding_duration_turns"] = 1;
        root["racial_effects"]["bioluminescence"]["illumination_radius_feet"] = 30;
        root["racial_effects"]["sonar"]["source_page"] = 53;
        root["racial_effects"]["sonar"]["coverage_degrees"] = 360;
        root["racial_effects"]["sonar"]["requires_light"] = false;
        root["racial_effects"]["sonar"]["perceives_around_walls_and_objects"] = true;
        root["racial_effects"]["sonar"]["range_feet_in_water"] = 100;
        root["racial_effects"]["sonar"]["range_feet_on_land"] = 15;
    }
    if (!c.wildernessBiome.empty()) root["class_features"]["wildling_biome"] = c.wildernessBiome;
    if (c.characterClass=="ranger") {
        auto& effects=root["class_features"]["ability_effects"];
        effects["wildling"]["selected_biome_pair"]=c.wildernessBiome;
        const auto wildling=std::find_if(c.companions.begin(),c.companions.end(),[](const auto& companion){return companion.source=="ranger_wildling";});
        if (wildling!=c.companions.end()) {
            effects["wildling"]["starting_beast_habitat_biome"]=wildling->habitatBiome.empty()?Json::Value(Json::nullValue):Json::Value(wildling->habitatBiome);
            effects["wildling"]["starting_beast_habitat_source_page"]=75;
        }
        for (const auto& skill : {"climbing","perception","stealth","creature_study","insight","academia","survival"})
            effects["wildling"]["advantage_on_skills_in_biome"].append(skill);
        for (const int level : {5,10,15}) effects["wildling"]["additional_biome_choice_levels"].append(level);
        effects["wildling"]["additional_biome_choice_grants_companion"]=false;
        effects["explorer"]["bonus_skill_ranks_per_grant"]["climbing"]=2;
        effects["explorer"]["bonus_skill_ranks_per_grant"]["swimming"]=2;
        effects["explorer"]["bonus_skill_ranks_per_grant"]["animal_handling"]=2;
        effects["explorer"]["bonus_skill_ranks_per_grant"]["survival"]=2;
        for (const int level : {1,5,10,15}) effects["explorer"]["grant_levels"].append(level);
        effects["favorite_prey"]["selected_creature_category"]=c.favoritePrey;
        effects["favorite_prey"]["attack_skill_bonuses"]["fighting"]=2;
        effects["favorite_prey"]["attack_skill_bonuses"]["aim"]=2;
        effects["favorite_prey"]["damage_bonus"]=2;
        effects["favorite_prey"]["source_page"]=75;
        effects["favorite_prey"]["also_applies_when_creature_study_total_at_least"]=10;
        effects["favorite_prey"]["creature_study_qualified_categories"]=Json::arrayValue;
        std::set<std::string> studyQualifiedPreyCategories;
        for (const auto& skill : c.skills) {
            if (skill.id=="creature_study" && !skill.specialization.empty() && totalSkillValue(c,skill)>=10)
                studyQualifiedPreyCategories.insert(skill.specialization);
        }
        for (const auto& category : studyQualifiedPreyCategories)
            effects["favorite_prey"]["creature_study_qualified_categories"].append(category);
        effects["favorite_prey"]["currently_affected_creature_categories"]=Json::arrayValue;
        std::set<std::string> affectedPreyCategories=studyQualifiedPreyCategories;
        if (!c.favoritePrey.empty()) affectedPreyCategories.insert(c.favoritePrey);
        for (const auto& category : affectedPreyCategories)
            effects["favorite_prey"]["currently_affected_creature_categories"].append(category);
        effects["animal_knowledge"]["creature_study_specialization"]="beasts";
        effects["animal_knowledge"]["bonus_ranks"]=6;
    }
    if (c.characterClass=="prophet") {
        auto& effects=root["class_features"]["ability_effects"];
        effects["anointed"]["commandment_count_min"]=3;
        effects["anointed"]["commandment_count_max"]=5;
        effects["anointed"]["favor_gained_when_progressing_commandment"]=true;
        effects["anointed"]["prayer"]["favor_cost"]=1;
        effects["anointed"]["prayer"]["consumes_uri"]=false;
        effects["anointed"]["prayer"]["requires_intelligence_check"]=false;
        effects["anointed"]["prayer"]["may_use_unmemorized_or_unwritten_psalm"]=true;
        effects["anointed"]["prayer"]["may_be_used_without_thaumaturgy_access"]=true;
        effects["anointed"]["prayer"]["requires_psalm_recitation"]=true;
        effects["anointed"]["prayer"]["racial_recitation_interaction_status"]=
            c.race=="pale_elf" ? "explicit_anointed_prayer_exception" : "no_conflicting_racial_recitation_rule_recorded";
        if (c.race=="pale_elf") {
            effects["anointed"]["prayer"]["severed_connection_interaction_source_pages"].append(19);
            effects["anointed"]["prayer"]["severed_connection_interaction_source_pages"].append(80);
            effects["anointed"]["prayer"]["severed_connection_interaction"]=
                "Pale Elf Severed Connection forbids ordinary psalm recitation and Uri expenditure. Anointed expressly permits characters who cannot normally use Thaumaturgy to recite psalms as prayers, so this prayer-only path is an exception; ordinary recitation and Uri expenditure remain prohibited.";
            effects["anointed"]["prayer"]["prayer_recitation_overrides_normal_racial_recitation_prohibition"]=true;
            effects["anointed"]["prayer"]["ordinary_psalm_recitation_remains_prohibited"]=true;
            effects["anointed"]["prayer"]["ordinary_uri_expenditure_remains_prohibited"]=true;
        }
        effects["anointed"]["prayer"]["source_empowerment_allowed"]=false;
        effects["anointed"]["prayer"]["highest_thaumetic_study_bonus_any_school"]=3;
        effects["anointed"]["prayer"]["unrighteous_prayers_answered"]=false;
        effects["anointed"]["forsaking_duty_disables_favor_abilities"]=true;
        effects["acolyte"]["knowledge_celestial_bonus_per_grant"]=3;
        for (const int level : {1,5,10,15}) effects["acolyte"]["grant_levels"].append(level);
        effects["divine_presence"]["affected_creature_categories"].append("spirits");
        effects["divine_presence"]["affected_creature_categories"].append("horrors");
        effects["divine_presence"]["affected_creature_categories"].append("demons");
        effects["divine_presence"]["affected_creature_categories"].append("accursed");
        effects["divine_presence"]["bravado_check_target"]=20;
        effects["divine_presence"]["failure_condition"]="terrified";
        effects["divine_presence"]["trigger"]="upon_seeing_prophet";
        effects["lucky_star"]["starting_favor_bonus"]=1;
        effects["favor"]["session_start_baseline"]=2;
        effects["favor"]["prophet_session_start_total"]=3;
        const auto selected=std::find_if(c.classAbilitySelections.begin(),c.classAbilitySelections.end(),
            [](const auto& entry){return entry.tier==1;});
        if (selected!=c.classAbilitySelections.end()) {
            auto& tierOne=effects["tier_one"][selected->name];
            tierOne["rank"]=selected->points;
            tierOne["source_page"]=classTierOneSourcePage(c.characterClass,selected->tenet,selected->name);
            if (selected->name=="Blessed") {
                tierOne["simultaneous_blessings_per_target"]=2;
            } else if (selected->name=="Anesthetic") {
                tierOne["maximum_rank"]=3; tierOne["healing_psalm_adds_pain_tolerance"]=selected->points;
                tierOne["bonus_duration_minutes"]=10;
            } else if (selected->name=="Stigmata") {
                tierOne["wounds_inflicted_by_prophet_healable_by_thaumaturgy"]=false;
            } else if (selected->name=="Wrath of God") {
                tierOne["maximum_rank"]=3; tierOne["additional_damage_instances_per_damage_prayer"]=selected->points;
            } else if (selected->name=="Prophetic Visions") {
                tierOne["trigger"]="taking_a_short_rest"; tierOne["favor_cost"]=1;
                tierOne["result"]="cryptic_dream_representing_soon_to_pass_events";
            } else if (selected->name=="Foresight") {
                tierOne["maximum_rank"]=3; tierOne["applies_to"]="divination_prayers";
                tierOne["spatial_and_temporal_range_multiplier"]=selected->points;
            } else if (selected->name=="Ritual Cleansing") {
                tierOne["preparation_hours"]=1; tierOne["natural_body_of_water_required"]=true;
                tierOne["maximum_targets_including_self"]=5; tierOne["removes_negative_effects_except"].append("fatigue");
                tierOne["removes_negative_effects_except"].append("physical_damage");
            } else if (selected->name=="Sacrifice") {
                tierOne["maximum_rank"]=3; tierOne["source_talents_from_small_animal"]=selected->points;
                tierOne["additional_talents_per_size_class_larger"]=selected->points;
                tierOne["accepted_animals"].append("livestock"); tierOne["accepted_animals"].append("game");
                tierOne["source_aspects"]="any"; tierOne["consumed_on_next_prayer"]=true;
            } else if (selected->name=="Pierce the Veil") {
                for (const auto& category : {"demons","spirits","horrors","accursed"}) tierOne["automatically_recognizes"].append(category);
                tierOne["advantage_on_insight_for_motives_and_intentions"]=true;
            } else if (selected->name=="Font of Divinity") {
                tierOne["maximum_rank"]=3; tierOne["favor_substitutes_for_source"]=true;
                tierOne["source_talents_per_favor"]=selected->points; tierOne["applies_to_source_aspects"]="any";
            }
        }
    }
    if (c.characterClass=="nomad") {
        auto& effects=root["class_features"]["ability_effects"];
        effects["wanderlust"]["knowledge_roll"]["die"]="d20";
        effects["wanderlust"]["knowledge_roll"]["level_modifier"]="floor(level/2)";
        effects["wanderlust"]["knowledge_roll"]["result_at_most_15"]="no_knowledge";
        effects["wanderlust"]["knowledge_roll"]["result_16_to_20"]="brief_anecdote_story_or_folklore";
        effects["wanderlust"]["knowledge_roll"]["result_at_least_21"]="specific_details_and_pertinent_information";
        effects["varied_experience"]["skills_per_grant"]=3;
        effects["varied_experience"]["bonus_ranks_per_skill_per_grant"]=2;
        for (const int level : {1,5,10,15}) effects["varied_experience"]["grant_levels"].append(level);
        effects["well_traveled"]["additional_starting_languages"]=1;
        if (!c.classLanguages.empty()) {
            const auto& language=c.classLanguages.front();
            effects["well_traveled"]["selected_language"]=language;
            const auto definition=std::find_if(languageDefinitions().begin(),languageDefinitions().end(),[&](const auto& item){return item.name==language;});
            const auto race=std::find_if(raceDefinitions().begin(),raceDefinitions().end(),[&](const auto& item){return item.id==c.race;});
            const bool raceAllowsSpeech=race==raceDefinitions().end() || race->speakableLanguages.empty() ||
                std::find(race->speakableLanguages.begin(),race->speakableLanguages.end(),language)!=race->speakableLanguages.end();
            const bool canSpeak=definition!=languageDefinitions().end() && definition->speakable && raceAllowsSpeech;
            effects["well_traveled"]["selected_language_can_be_spoken"]=canSpeak;
            effects["well_traveled"]["selected_language_mode"]=canSpeak ? "spoken" :
                (definition!=languageDefinitions().end() && !definition->speakable
                    ? "understood_only_nonverbal_language" : "understood_only_due_to_racial_speech_limit");
        }
        effects["self_sufficient"]["ignores_untrained_skill_disadvantage"]=true;
        const auto selected=std::find_if(c.classAbilitySelections.begin(),c.classAbilitySelections.end(),
            [](const auto& entry){return entry.tier==1;});
        if (selected!=c.classAbilitySelections.end()) {
            auto& tierOne=effects["tier_one"][selected->name];
            tierOne["rank"]=selected->points;
            tierOne["source_page"]=classTierOneSourcePage(c.characterClass,selected->tenet,selected->name);
            if (selected->name=="Seen it All Before") {
                tierOne["trigger"]="entering_a_new_locale"; tierOne["requires_successful_wanderlust_check"]=true;
                tierOne["reveals_layout_and_significant_landmarks"]=true; tierOne["navigation_check_required_after_success"]=false;
            } else if (selected->name=="Cultural Immersion") {
                tierOne["maximum_rank"]=3; tierOne["roughly_speak_contacted_languages"]=selected->points;
                const auto language=c.classChoices.find("cultural_immersion_language");
                if (language!=c.classChoices.end() && !language->second.empty()) {
                    const auto& selectedLanguage=language->second.front();
                    tierOne["selected_language"]=selectedLanguage;
                    tierOne["selected_language_mode"]="roughly_spoken";
                    const auto race=std::find_if(raceDefinitions().begin(),raceDefinitions().end(),[&](const auto& item){return item.id==c.race;});
                    const bool canSpeak=race==raceDefinitions().end() || race->speakableLanguages.empty() ||
                        std::find(race->speakableLanguages.begin(),race->speakableLanguages.end(),selectedLanguage)!=race->speakableLanguages.end();
                    const bool alreadySpeaks=std::find(c.languages.begin(),c.languages.end(),selectedLanguage)!=c.languages.end();
                    tierOne["selected_language_can_be_spoken"]=canSpeak;
                    tierOne["selected_language_already_spoken_fluently"]=alreadySpeaks;
                    tierOne["usable"]=canSpeak && !alreadySpeaks;
                }
            } else if (selected->name=="Old Foe") {
                tierOne["trigger"]="encounter_new_foe"; tierOne["wanderlust_threshold"]=21-selected->points;
                tierOne["advantage"].append("fighting"); tierOne["advantage"].append("aim");
            } else if (selected->name=="Nine Tails") {
                tierOne["weapon"]="whip"; tierOne["natural_attack_roll_bleed_threshold"]=15;
                tierOne["critical_hit_causes_severe_bleeding"]=true;
            } else if (selected->name=="Curio Collector") {
                tierOne["applies_to"].append("enchanted_items"); tierOne["applies_to"].append("thaumetic_artifices");
                tierOne["requires_successful_wanderlust_check_for_prior_knowledge"]=true;
                tierOne["success_bypasses_study_or_instruction_for_use"]=true;
            } else if (selected->name=="Armchair Polymath") {
                tierOne["maximum_rank"]=3; tierOne["wanderlust_check_bonus_to_relevant_thaumetic_study"]=selected->points;
                tierOne["bonus_doubled_on_result_at_least"]=20;
            } else if (selected->name=="Burglar") {
                tierOne["advantage_on_climbing_man_made_structures"]=true;
            } else if (selected->name=="Blending In") {
                tierOne["maximum_rank"]=3; tierOne["hiding_check_target"]=16-selected->points;
                tierOne["check_options"].append("disguise"); tierOne["check_options"].append("stealth");
                tierOne["can_hide_in_large_group_from_current_observer"]=true;
            } else if (selected->name=="Efficient Packer") {
                tierOne["packing_time_minutes"]=30; tierOne["maximum_items"]=10;
                tierOne["maximum_individual_item_weight_ep"]=3; tierOne["total_group_encumbrance_multiplier_numerator"]=1;
                tierOne["total_group_encumbrance_multiplier_denominator"]=2; tierOne["rounding"]="down";
                tierOne["items_unusable_until_unpacked_minutes"]=10;
                tierOne["requires_pack_or_bag"]=true;
            } else if (selected->name=="Swift Rider") {
                tierOne["maximum_rank"]=3; tierOne["additional_party_travel_half_days_per_day"]=selected->points;
                tierOne["requires_animal_mount_and_long_distance_travel"]=true;
            }
        }
    }
    if (c.characterClass=="magus") {
        auto& effects=root["class_features"]["ability_effects"];
        effects["grimoire"]["inventory_item_id"]="magus_grimoire";
        effects["grimoire"]["mandatory_owned_quantity"]=1;
        effects["grimoire"]["ownership_required"]=true;
        effects["grimoire"]["weight_source_page"]=66;
        effects["grimoire"]["weight_is_included_in_inventory_encumbrance"]=true;
        effects["grimoire"]["weight_ep"]=1;
        effects["grimoire"]["must_be_held_open_to_recite_directly"]=true;
        effects["grimoire"]["requires_physical_interaction_to_hold_open"]=true;
        effects["grimoire"]["physical_interaction_requirement_source_page"]=66;
        effects["grimoire"]["requires_literacy_to_read"]=true;
        effects["grimoire"]["reading_available_to_character"]=c.literate;
        effects["grimoire"]["direct_recitation_literacy_requirement_status"]="requires_literacy_to_read_grimoire";
        effects["grimoire"]["direct_recitation_literacy_requirement_source_pages"].append(66);
        effects["grimoire"]["direct_recitation_literacy_requirement_source_pages"].append(99);
        effects["grimoire"]["direct_recitation_literacy_requirement_source_pages"].append(132);
        effects["grimoire"]["direct_recitation_available_to_illiterate_user"]=false;
        effects["grimoire"]["ordinary_racial_recitation_permitted"]=c.canUseUri;
        effects["grimoire"]["direct_recitation_permitted_if_literate_and_accessible"]=c.canUseUri;
        effects["grimoire"]["direct_recitation_availability_without_sphere_state"]=
            !c.canUseUri ? Json::Value(false) :
            c.race=="high_elf" ? Json::Value(false) : !c.literate ? Json::Value(false) : Json::Value(true);
        if (!c.canUseUri)
            effects["grimoire"]["racial_recitation_restriction_source_page"]=c.race=="pale_elf"?19:34;
        effects["grimoire"]["direct_recitation_bypasses_memorization"]=true;
        effects["grimoire"]["without_access_rely_on_memorized_psalms"]=true;
        effects["grimoire"]["memorized_fallback_by_school"]=Json::objectValue;
        effects["grimoire"]["memorized_fallback_recitation_permitted_by_school"]=Json::objectValue;
        for (const auto& school : thaumaturgySchools())
        {
            const bool mayMemorize=canMemorizePsalmInSchool(c,school.id);
            effects["grimoire"]["memorized_fallback_by_school"][school.id]=mayMemorize;
            effects["grimoire"]["memorized_fallback_recitation_permitted_by_school"][school.id]=mayMemorize && c.canUseUri;
        }
        if (c.race=="high_elf") {
            auto& access=effects["grimoire"]["high_elf_access"];
            access["physical_sphere_direct_interaction_available"]=false;
            access["grimoire_access_while_in_physical_sphere"]=false;
            access["projection_form_has_equipment"]=false;
            access["projection_form_source_page"]=142;
            access["grimoire_access_after_projection_to_nonphysical_sphere"]=false;
            access["direct_grimoire_access_available_in_any_documented_sphere"]=false;
            access["memorized_psalms_remain_separate_fallback"]=true;
            access["projection_feature_id"]="metaphysical";
            access["ethereal_form_feature_id"]="ethereal_form";
            access["source_pages"].append(21);
            access["source_pages"].append(66);
            access["source_pages"].append(142);
        }
        effects["streamlined_calculations"]["cantrip_count"]=3;
        effects["streamlined_calculations"]["maximum_base_uri_cost"]=2;
        effects["prodigy"]["selected_thaumetic_study_specialization"]=c.classChoices.contains("prodigy_specialization") ? c.classChoices.at("prodigy_specialization").front() : "";
        effects["prodigy"]["bonus_ranks_per_grant"]=3;
        for (const int level : {1,5,10,15}) effects["prodigy"]["grant_levels"].append(level);
        effects["careful_study"]["copied_scroll_psalm_can_exceed_school_skill"]=true;
        effects["careful_study"]["over_skill_psalm_modification_allowed"]=false;
        effects["careful_study"]["over_skill_psalm_source_scaling_allowed"]=false;
        const auto selected=std::find_if(c.classAbilitySelections.begin(),c.classAbilitySelections.end(),
            [](const auto& entry){return entry.tier==1;});
        if (selected!=c.classAbilitySelections.end()) {
            auto& tierOne=effects["tier_one"][selected->name];
            tierOne["rank"]=selected->points;
            tierOne["source_page"]=classTierOneSourcePage(c.characterClass,selected->tenet,selected->name);
            if (selected->name=="Linguist") {
                tierOne["additional_understood_languages"]=3;
                tierOne["additional_languages_readable"]=true;
                tierOne["additional_languages_speakable_only_slowly"]=true;
                tierOne["grants_reading_ability"]=true;
                tierOne["grants_writing_ability"]=false;
                tierOne["changes_general_literacy"]=false;
                tierOne["can_decipher_other_earthly_languages_with_ample_time"]=true;
                const auto languages=c.classChoices.find("linguist_languages");
                if (languages!=c.classChoices.end()) {
                    for (const auto& language : languages->second) {
                        tierOne["selected_languages"].append(language);
                        tierOne["selected_languages_understood"].append(language);
                        tierOne["selected_languages_readable"].append(language);
                    }
                }
            } else if (selected->name=="Cheat Sheet") {
                tierOne["requires_access_to_grimoire"]=true;
                tierOne["uri_spent_before_fatigue_bonus"]=selected->points;
            } else if (selected->name=="Alchemist's Art") {
                tierOne["transmutagenic_potion_effects_on_inanimate_objects_permanent"]=true;
            } else if (selected->name=="Healing Potion") {
                tierOne["beneficial_draught_minor_wounds_healed"]=selected->points;
                tierOne["heals_fatigue_before_physical_wounds"]=true;
            } else if (selected->name=="Remote Trigger") {
                tierOne["channel_psalms_remotely_through_items_you_enchanted"]=true;
                tierOne["consumes_enchantment_charge"]=true;
            } else if (selected->name=="Master Enchanter") {
                tierOne["additional_enchantment_charges_per_item"]=selected->points;
            } else if (selected->name=="Scribe") {
                tierOne["rune_writing_uri_cost"]=0;
                tierOne["uri_consumed_when_rune_triggered"]=true;
                tierOne["can_dispel_own_runes_at_will"]=true;
            } else if (selected->name=="Efficient Runes") {
                tierOne["additional_triggers_before_disappearing"]=selected->points;
                tierOne["uri_consumed_only_on_first_trigger"]=true;
            } else if (selected->name=="Terrifying Visage") {
                tierOne["bravado_check_disadvantage_to_resist_illusion_terror"]=true;
            } else if (selected->name=="Flash Mob") {
                tierOne["additional_illusion_copies"]=selected->points;
                tierOne["copy_radius_feet"]=50;
                tierOne["additional_uri_cost"]=0;
            }
        }
    }
    if (c.characterClass=="scion") {
        auto& effects=root["class_features"]["ability_effects"];
        effects["self_same"]["associated_aspect"]=c.thaumaturgyAspect;
        effects["self_same"]["resists_damage_from_same_aspect_psalms"]=true;
        effects["self_same"]["same_damage_type_resistance_combines_to_immunity"]=true;
        effects["self_same"]["advantage_on_will_rolls_against_same_aspect_psalms"]=true;
        effects["enchanted_form"]["does_not_age"]=true;
        effects["enchanted_form"]["immune_to_disease"]=true;
        const auto selected=std::find_if(c.classAbilitySelections.begin(),c.classAbilitySelections.end(),
            [](const auto& entry){return entry.tier==1;});
        if (selected!=c.classAbilitySelections.end()) {
            auto& tierOne=effects["tier_one"][selected->name];
            tierOne["rank"]=selected->points;
            tierOne["source_page"]=classTierOneSourcePage(c.characterClass,selected->tenet,selected->name);
            if (selected->name=="Soulbound Sword") {
                tierOne["additional_psalm_required"]=true; tierOne["psalm_must_conjure_or_bless_item"]=true;
                tierOne["instant_recitation"]=true; tierOne["requires_concentration"]=false;
                tierOne["verbal_recitation_required"]=false; tierOne["activation_mode"]="scion_nonverbal_focused_manifestation";
                tierOne["activation_rule_source_page"]=95;
            } else if (selected->name=="Supernatural Armor") {
                tierOne["maximum_rank"]=3; tierOne["requires_active_cloak_psalm"]=true;
                tierOne["skin_armor_durability"]=selected->points; tierOne["restores_after_short_rest"]=true;
                tierOne["cannot_restore_before_short_rest"]=true;
            } else if (selected->name=="Multiphasic Casting") {
                tierOne["ignores_least_expensive_mechanism_uri_cost"]=true;
                tierOne["requires_more_than_one_mechanism"]=true;
                tierOne["applies_to_all_psalms_with_multiple_mechanisms"]=true;
                tierOne["discounts_least_expensive_mechanism_in_persisted_sequence"]=true;
                tierOne["source_pages"].append(96);
                tierOne["source_pages"].append(144);
            } else if (selected->name=="Reach") {
                tierOne["maximum_rank"]=3; tierOne["additional_scalable_range_or_size_increments"]=selected->points;
                tierOne["additional_uri_cost"]=0;
            } else if (selected->name=="Inoculation") {
                tierOne["while_own_psalm_active_immune_to_same_aspect_psalm_damage_and_effects"]=true;
            } else if (selected->name=="Inner Power") {
                tierOne["maximum_rank"]=3; tierOne["source_talents_generated_per_short_rest"]=selected->points;
                tierOne["source_aspect"]=c.thaumaturgyAspect;
            } else if (selected->name=="Multifaceted") {
                tierOne["damage_psalm_can_add_damage_type_from_another_aspect_in_same_school"]=true;
            } else if (selected->name=="Expanded Mind") {
                tierOne["maximum_rank"]=3; tierOne["additional_memorized_psalms"]=selected->points;
            } else if (selected->name=="High-Impact") {
                tierOne["applies_to_mechanisms"].append("projectile"); tierOne["applies_to_mechanisms"].append("contact");
                tierOne["can_push_targets_same_size_or_smaller"]=true; tierOne["forced_movement_feet"]=10;
            } else if (selected->name=="Fuel Efficiency") {
                tierOne["maximum_rank"]=3; tierOne["additional_source_talents_per_ep_absorbed"]=selected->points;
            }
        }
    }
    if (!c.favoritePrey.empty()) {
        root["class_features"]["favorite_prey_effect"]["fighting_bonus"] = 2;
        root["class_features"]["favorite_prey_effect"]["aim_bonus"] = 2;
        root["class_features"]["favorite_prey_effect"]["damage_bonus"] = 2;
        root["class_features"]["favorite_prey_effect"]["also_applies_to_creature_study_total_at_least"] = 10;
    }
    if (!c.wildernessBiome.empty()) {
        for (const auto& skill : {"climbing","perception","stealth","creature_study","insight","academia","survival"})
            root["class_features"]["wildling_skill_advantage"].append(skill);
    }
    if (c.characterClass=="nomad") root["class_features"]["ignore_untrained_skill_disadvantage"] = true;
    if (c.characterClass=="prophet") root["class_features"]["anointed_highest_school_bonus"] = 3;
    for (const auto& commandment : c.commandments) root["class_features"]["commandments"].append(commandment);
    for (auto& id : c.commandments)
        root["class_features"]["favor_triggers"][id] = gameCatalog()["presets"]["commandments"][id];
    for (const auto& language : c.classLanguages) root["class_features"]["additional_languages"].append(language);
    for (const auto& [choice,values] : c.classChoices)
        for (const auto& value : values) root["class_features"]["choices"][choice].append(value);
    for (const auto& companion : c.companions) {
        Json::Value item; item["species"]=companion.species; item["name"]=companion.name;
        item["source"]=companion.source; item["biome"]=companion.biome;
        if (companion.source=="ranger_wildling") {
            item["habitat_biome"]=companion.habitatBiome;
            item["habitat_biome_source_page"]=75;
        }
        item["quantity"]=companion.quantity;
        item["profile"] = companion.profile;
        item["stat_block"] = gameCatalog()["profiles"][companion.profile];
        root["companions"].append(item);
    }
    if (c.mount) {
        root["mount"]["name"]=c.mount->name;
        root["mount"]["profile"] = c.mount->profile;
        root["mount"]["stat_block"] = gameCatalog()["profiles"][c.mount->profile];
    }
    for (const auto& ability : c.classAbilitySelections) {
        Json::Value item; item["name"]=ability.name; item["tenet"]=ability.tenet;
        item["tier"]=ability.tier; item["points"]=ability.points;
        root["class_features"]["purchased_abilities"].append(item);
    }
    static const char* names[] = {"focus", "endurance", "intelligence", "speed", "will", "strength"};
    for (Json::ArrayIndex i = 0; i < 6; ++i) {
        root["attributes"][names[i]]["base"] = c.attributes[i];
        root["attributes"][names[i]]["total"] = c.attributes[i];
    }
    for (const auto& language : c.languages) root["languages"].append(language);
    for (const auto& language : c.understoodLanguages) root["understood_languages"].append(language);
    const auto raceDefinition=std::find_if(raceDefinitions().begin(),raceDefinitions().end(),[&](const auto& race){return race.id==c.race;});
    if (raceDefinition!=raceDefinitions().end() && !raceDefinition->speakableLanguages.empty()) {
        for (const auto& language : raceDefinition->speakableLanguages)
            root["language_rules"]["can_speak_only"].append(language);
        root["language_rules"]["speech_restriction_source_page"]=raceDefinition->speechRestrictionSourcePage;
    }
    if (raceDefinition!=raceDefinitions().end()) for (const auto& dependency : raceDefinition->languageChoiceDependencies) {
        Json::Value rule;
        rule["dependent_choice"]=dependency.dependentChoice;
        rule["prerequisite_choice"]=dependency.prerequisiteChoice;
        rule["source_page"]=dependency.sourcePage;
        for (const auto& [prerequisite,options] : dependency.allowedOptionsByPrerequisite)
            for (const auto& option : options) rule["allowed_options_by_prerequisite"][prerequisite].append(option);
        root["language_rules"]["choice_dependencies"].append(rule);
    }
    root["literate"] = c.literate;
    root["can_use_uri"] = c.canUseUri;
    for (const auto& [key,value] : c.racialChoices) root["racial_choices"][key]=value;
    auto& traitRules=root["trait_rules"];
    traitRules["source_page"]=98;
    traitRules["selection_minimum"]=3;
    traitRules["selection_maximum"]=5;
    traitRules["automatic_roleplay_favor"] = 0;
    traitRules["roleplaying_guidance_is_not_a_creation_legality_rule"]=true;
    for (const auto& definition : traitDefinitions())
        if (definition.repeatable) traitRules["repeatable_trait_ids"].append(definition.id);
    for (const auto& trait : c.traits) {
        Json::Value item; item["id"] = trait.id;
        for (const auto& [key, value] : trait.details) item["details"][key] = value;
        if (trait.details.contains("variant"))
            item["variant_rules"] = gameCatalog()["presets"][trait.id][trait.details.at("variant")];
        const auto traitDefinition=std::find_if(traitDefinitions().begin(),traitDefinitions().end(),
            [&](const auto& definition){return definition.id==trait.id;});
        if (traitDefinition!=traitDefinitions().end()) {
            item["source_page"]=traitDefinition->sourcePage;
            item["rules"]=traitDefinition->rules;
        }
        // Stable effect identifiers let the future game resolve rules without
        // parsing descriptive catalog prose.
        if (trait.id=="attractive") item["effects"].append("social_attention_and_preferential_treatment");
        else if (trait.id == "ally")
            item["effects"].append("preset_influential_or_capable_ally");
        else if (trait.id=="legendary") item["effects"].append("identity_known_widely");
        else if (trait.id=="literate") item["effects"].append("can_read_and_write");
        else if (trait.id=="noble") { item["effects"].append("recognized_by_rulers_and_economic_elites"); item["effects"].append("starting_resources_plus_500"); }
        else if (trait.id=="blind") item["effects"].append("sight_dependent_checks_disadvantage");
        else if (trait.id=="cowardly") { item["effects"].append("bravado_checks_disadvantage"); item["effects"].append("panic_and_flee_when_terrified"); }
        else if (trait.id=="illiterate") item["effects"].append("cannot_read_or_write_including_psalm_notation");
        else if (trait.id == "insane")
            item["effects"].append("preset_persistent_madness_manifestation");
        else if (trait.id=="missing_limb") item["effects"].append("missing_major_appendage");
        else if (trait.id == "nemesis")
            item["effects"].append("preset_mortal_enemy_seeks_character_death");
        else if (trait.id=="obsessed") item["effects"].append("pursues_fixation_without_regard_for_safety");
        else if (trait.id=="phobia") item["effects"].append("bravado_check_near_fear_unless_unaware");
        else if (trait.id=="quirk") item["effects"].append("must_perform_habit_under_defined_conditions");
        else if (trait.id=="ugly") item["effects"].append("social_treatment_disadvantage_due_to_appearance");
        else if (trait.id=="vengeful") item["effects"].append("rage_and_pursuit_of_perceived_injustice");
        else if (trait.id=="vow") item["effects"].append("metaphysical_consequences_if_vow_broken");
        root["traits"].append(item);
    }
    const bool hasBlindTrait=std::any_of(c.traits.begin(),c.traits.end(),[](const auto& trait){return trait.id=="blind";});
    if (c.race=="maricora" && hasBlindTrait) {
        auto& interaction=root["trait_race_interactions"]["blind_with_maricora_sonar"];
        interaction["trait_id"]="blind";
        interaction["racial_feature_id"]="sonar";
        interaction["status"]="bounded_sensory_interaction";
        interaction["sonar_operates_without_visual_sight"] = true;
        interaction["sonar_grants_ordinary_vision"] = false;
        interaction["spatial_perception_without_light"] = true;
        interaction["perceives_around_walls_and_objects"] = true;
        interaction["coverage_degrees"] = 360;
        interaction["range_feet_in_water"] = 100;
        interaction["range_feet_on_land"] = 15;
        interaction["blind_disadvantage_applies_to_visual_detail"] = true;
        interaction["blind_disadvantage_applies_beyond_sonar_range"] = true;
        interaction["sonar_suppresses_sight_disadvantage_for_spatial_perception_within_range"] = true;
        interaction["forehead_blinding_requires_target_in_line_of_sight"] = true;
        interaction["blind_user_targeting"] = "sight_disadvantage";
        interaction["source_pages"].append(53);
        interaction["source_pages"].append(99);
        interaction["blind_condition_source_page"] = 191;
        interaction["sonar_avoids_sight_penalty_within_range"] = true;
    }
    if (c.race=="dwarf" && hasBlindTrait) {
        auto& interaction=root["trait_race_interactions"]["blind_with_dwarf_infra_vision"];
        interaction["trait_id"]="blind";
        interaction["racial_feature_id"]="infra_vision";
        interaction["infra_vision_mode"]="infrared_heat_signature";
        interaction["heat_sources_visible_in_darkness"] = true;
        interaction["living_creature_silhouettes_visible_regardless_of_light"] = true;
        interaction["no_darkness_penalty_for_heat_source_detection_or_attacks"] = true;
        interaction["blind_trait_sight_dependent_rolls_disadvantage"] = true;
        interaction["infra_vision_overrides_blind"] = false;
        interaction["non_heat_sources_remain_subject_to_darkness_penalties"] = true;
        interaction["source_pages"].append(26);
        interaction["source_pages"].append(99);
    }
    if (c.race=="sekhemi" && hasBlindTrait) {
        auto& interaction=root["trait_race_interactions"]["blind_with_sekhemi_reflective_iris"];
        interaction["trait_id"]="blind";
        interaction["racial_feature_id"]="reflective_iris";
        interaction["status"]="both_rules_preserved_no_override_stated";
        interaction["normal_vision_in_low_light_from_racial_feature"]=true;
        interaction["blind_disadvantage_on_sight_dependent_rolls"]=true;
        interaction["does_reflective_iris_override_blind_trait_disadvantage"] = false;
        interaction["source_pages"].append(38);
        interaction["source_pages"].append(99);
    }
    if (c.race=="gorgon" && hasBlindTrait) {
        auto& interaction=root["trait_race_interactions"]["blind_with_gorgon_petrifying_gaze"];
        interaction["trait_id"]="blind";
        interaction["racial_feature_id"]="petrifying_gaze";

        interaction["gaze_dazes_creatures_who_look_into_gorgon_eyes"]=true;
        interaction["gorgon_can_attempt_opposed_focus_check_to_make_eye_contact"]=true;
        interaction["blind_trait_disadvantage_applies_to_rolls_involving_sight"]=true;
        interaction["does_blindness_prevent_or_change_gaze_targeting"] = false;
        interaction["trait_selection_remains_legal"]=true;
        interaction["source_pages"].append(50);
        interaction["source_pages"].append(99);
        interaction["eye_contact_allowed"] = true;
    }
    const bool hasCowardly=std::any_of(c.traits.begin(),c.traits.end(),[](const auto& trait){return trait.id=="cowardly";});
    if (hasCowardly && c.race=="human") {
        auto& interaction=root["trait_race_interactions"]["cowardly_with_human_determination"];
        interaction["trait_id"]="cowardly";
        interaction["racial_feature_id"]="determination";
        interaction["cowardly_disadvantage_on_bravado_checks"]=true;
        interaction["determination_grants_advantage_on_attribute_checks_for_minor_fatigue"]=true;
        interaction["will_associated_skill_ids"].append("bravado");
        interaction["advantage_and_disadvantage_cancel_if_both_apply_to_same_check"]=true;
        interaction["can_determination_be_activated_on_a_bravado_skill_check"] = false;
        interaction["cowardly_panic_and_flee_consequence_remains"]=true;
        interaction["source_pages"].append(99);
        interaction["source_pages"].append(15);
        interaction["advantage_cancellation_source_page"]=8;
        interaction["will_associated_skills_source_pages"].append(9);
        interaction["will_associated_skills_source_pages"].append(103);
    }
    const bool hasWarriorFearless=c.characterClass=="warrior" && std::any_of(c.classAbilitySelections.begin(),c.classAbilitySelections.end(),
        [](const auto& selection){return selection.tier==1 && selection.name=="Fearless";});
    if (hasCowardly && hasWarriorFearless) {
        auto& interaction=root["trait_class_interactions"]["cowardly_with_warrior_fearless"];
        interaction["trait_id"]="cowardly";
        interaction["ability_id"]="Fearless";
        interaction["cowardly_bravado_disadvantage_remains"]=true;
        interaction["cowardly_flee_when_terrified_is_overridden"]=true;
        interaction["fear_or_panic_immunity_granted"]=false;
        interaction["semantics"]="Fearless prevents fleeing when terrified; it does not remove Cowardly's Bravado disadvantage or grant general immunity to fear or panic.";
        interaction["source_pages"].append(99);
        interaction["source_pages"].append(58);
    }
    if (hasCowardly && c.characterClass=="berserker") {
        auto& interaction=root["trait_class_interactions"]["cowardly_with_berserker_undaunted"];
        interaction["trait_id"]="cowardly";
        interaction["ability_id"]="Undaunted";
        interaction["cowardly_bravado_disadvantage_remains"]=true;
        interaction["cowardly_flee_when_terrified_is_overridden"]=true;
        interaction["terror_and_panic_immunity_granted_by_class"]=true;
        interaction["semantics"]="Undaunted makes the Berserker unaffected by terror and panic, overriding Cowardly's fleeing consequence; the separate Bravado-check disadvantage remains.";
        interaction["source_pages"].append(99);
        interaction["source_pages"].append(70);
    }
    const bool hasPhobia=std::any_of(c.traits.begin(),c.traits.end(),[](const auto& trait){return trait.id=="phobia";});
    if (hasPhobia && hasWarriorFearless) {
        auto& interaction=root["trait_class_interactions"]["phobia_with_warrior_fearless"];
        interaction["trait_id"]="phobia";
        interaction["ability_id"]="Fearless";
        interaction["phobia_bravado_check_when_near_trigger_remains_required"]=true;
        interaction["fearless_prevents_fleeing_when_terrified"]=true;
        interaction["failed_check"] = "terrified_without_flight";

        interaction["source_pages"].append(100);
        interaction["source_pages"].append(58);
    }
    if (hasPhobia && c.characterClass=="berserker") {
        auto& interaction=root["trait_class_interactions"]["phobia_with_berserker_undaunted"];
        interaction["trait_id"]="phobia";
        interaction["class_feature_id"]="Undaunted";
        interaction["phobia_bravado_check_when_near_trigger_remains_required"]=true;
        interaction["berserker_unaffected_by_terror_distraction_confusion_and_panic"]=true;
        interaction["failed_check"] = "terror_blocked_by_undaunted";

        interaction["source_pages"].append(100);
        interaction["source_pages"].append(70);
    }
    const auto keenSightSelection=std::find_if(c.classAbilitySelections.begin(),c.classAbilitySelections.end(),
        [](const auto& selection){return selection.tier==1 && selection.name=="Keen Sight";});
    if (hasBlindTrait && c.characterClass=="ranger" && keenSightSelection!=c.classAbilitySelections.end()) {
        auto& interaction=root["trait_class_interactions"]["blind_with_ranger_keen_sight"];
        interaction["trait_id"]="blind";
        interaction["ability_id"]="Keen Sight";
        interaction["status"]="bounded_sensory_interaction";
        interaction["ability_rank"]=keenSightSelection->points;
        interaction["keen_sight_attack_range_bonus_feet"]=10*keenSightSelection->points;
        interaction["keen_sight_low_light_vision_range_feet"]=10*keenSightSelection->points;
        interaction["keen_sight_low_light_vision_restores_blindness"]=false;
        interaction["blind_disadvantage_remains_on_rolls_relying_on_vision"]=true;
        interaction["keen_sight_range_bonus_remains_defined"]=true;

        interaction["source_pages"].append(75);
        interaction["source_pages"].append(99);
    }
    for (const auto& skill : c.skills) {
        Json::Value item; item["id"] = skill.id; item["attribute"] = toString(skill.attribute);
        item["ranks"] = skill.ranks; item["bonus"] = skill.bonus;
        item["total"] = totalSkillValue(c,skill);
        item["trained"] = totalSkillValue(c,skill) > 0;
        if (!skill.specialization.empty()) item["specialization"] = skill.specialization;
        root["skills"].append(item);
    }
    auto& animalHandlingRules=root["rules_reference"]["animal_companion_control"];
    animalHandlingRules["source_page"]=107;
    animalHandlingRules["only_trained_animals_follow_commands"]=true;
    animalHandlingRules["starting_animal_companion_training_status"] = "trained";

    animalHandlingRules["first_controlled_trained_animal_requires_additional_points"]=0;
    animalHandlingRules["animal_handling_points_per_additional_companion"]=5;
    animalHandlingRules["domesticated_animal_training_minimum"]=5;
    animalHandlingRules["wild_animal_or_monster_taming_minimum"]=10;
    animalHandlingRules["animal_handling_roll_bonus_per_5_relevant_creature_study_points"]=1;
    animalHandlingRules["creature_study_roll_bonus_counts_toward_companion_control_threshold"]=false;
    int animalCompanions=0;
    for (const auto& companion : c.companions) {
        if (companion.source=="wood_elf_animal_bond" || companion.source=="ranger_wildling") {
            animalCompanions+=std::max(0,companion.quantity);
            animalHandlingRules["animal_companion_sources"].append(companion.source);
        }
    }
    animalHandlingRules["animal_companion_count"]=animalCompanions;
    animalHandlingRules["minimum_animal_handling_total_for_control"]=animalCompanionControlMinimum(c);
    const auto animalHandlingSkill=std::find_if(c.skills.begin(),c.skills.end(),[](const auto& skill){
        return skill.id=="animal_handling" && skill.specialization.empty();
    });
    const int animalHandlingTotal=animalHandlingSkill==c.skills.end()?0:totalSkillValue(c,*animalHandlingSkill);
    animalHandlingRules["animal_handling_total"]=animalHandlingTotal;
    animalHandlingRules["control_threshold_met"]=animalHandlingTotal>=animalCompanionControlMinimum(c);
    animalHandlingRules["command_control_failure_consequence"]="uncontrolled_companions_remain_friendly_but_ignore_commands_and_behave_unpredictably";
    auto& creatureStudyRules=root["rules_reference"]["creature_study_specializations"];
    creatureStudyRules["source_pages"].append(103);
    creatureStudyRules["source_pages"].append(108);
    creatureStudyRules["table_source_page"]=103;
    creatureStudyRules["explanatory_prose_source_page"]=108;
    for (const auto& specialization : skillDefinitions()) {
        if (specialization.id!="creature_study") continue;
        for (const auto& category : specialization.specializations)
            creatureStudyRules["skill_table_categories"].append(category);
        break;
    }
    for (const auto* category : {"accursed","beasts","demons","dragon_kin","horrors","spirits","thaumar"})
        creatureStudyRules["explanatory_prose_categories"].append(category);
    creatureStudyRules["source_lists_conflict"]=true;
    creatureStudyRules["conflicting_category"]="constructs";
    creatureStudyRules["creation_validation_policy"] = "accept_table_categories_including_constructs";
    auto& skillRollBonuses=root["rules_reference"]["skill_roll_bonuses"];
    std::set<int> skillBonusSourcePages;
    for (const auto& definition : skillRollBonusDefinitions()) {
        Json::Value rule;
        rule["id"]=definition.id;
        rule["target_skill"]=definition.targetSkill;
        for (const auto& source : definition.sourceSkills) rule["source_skills"].append(source);
        if (!definition.sourceSpecializationMode.empty())
            rule["source_specialization_mode"]=definition.sourceSpecializationMode;
        rule["bonus_points_per_source_threshold"]=definition.bonusPerThreshold;
        rule["source_skill_points_per_threshold"]=definition.sourcePointsPerThreshold;
        rule["source_page"]=definition.sourcePage;
        rule["source_relationship"]=definition.relationship;
        rule["rulebook_wording"]=definition.rulebookWording;
        if (definition.applicabilityContext==SkillRollContext::TrackingCreature)
            rule["applies_only_in_context"]="tracking_creature";
        skillRollBonuses["rules"].append(rule);
        skillBonusSourcePages.insert(definition.sourcePage);
    }
    for (const int page : skillBonusSourcePages) skillRollBonuses["source_pages"].append(page);
    skillRollBonuses["or_combination_semantics_resolved"] = true;
    auto& ridingMountRules=root["rules_reference"]["riding_mount_control"];
    ridingMountRules["source_page"]=106;
    ridingMountRules["thresholds"]["medium_sized_natural_creature"]["minimum_riding_total"]=minimumRidingTotalForConsistentControl(MountRidingCategory::MediumNatural);
    ridingMountRules["thresholds"]["medium_sized_natural_creature"]["outcome"]="control_with_consistency";
    ridingMountRules["thresholds"]["exotic_mount"]["minimum_riding_total"]=minimumRidingTotalForConsistentControl(MountRidingCategory::Exotic);
    ridingMountRules["thresholds"]["exotic_mount"]["outcome"]="control_with_consistency";
    ridingMountRules["below_threshold_means_control_impossible"]=false;
    ridingMountRules["thresholds_are_creation_legality_gates"]=false;
    const auto ridingSkill=std::find_if(c.skills.begin(),c.skills.end(),[](const auto& skill) {
        return skill.id=="riding"&&skill.specialization.empty();
    });
    const int ridingTotal=ridingSkill==c.skills.end()?0:totalSkillValue(c,*ridingSkill);
    ridingMountRules["character_riding_total"]=ridingTotal;
    ridingMountRules["medium_natural_consistent_control_threshold_met"]=ridingTotal>=minimumRidingTotalForConsistentControl(MountRidingCategory::MediumNatural);
    ridingMountRules["exotic_consistent_control_threshold_met"]=ridingTotal>=minimumRidingTotalForConsistentControl(MountRidingCategory::Exotic);
    if (c.mount) {
        ridingMountRules["character_mount"]["name"]=c.mount->name;
        ridingMountRules["character_mount"]["profile"] = c.mount->profile;
        ridingMountRules["character_mount"]["category"] = "natural_pack_animal";

    } else {
        ridingMountRules["character_mount"]["category"]=Json::nullValue;
        ridingMountRules["character_mount"]["category_status"]="no_mount_recorded";
    }
    ridingMountRules["source_does_not_make_threshold_a_saddle_bag_purchase_prerequisite"]=true;
    for (const auto& x : c.tenets) root["tenets"].append(x);
    for (const auto& x : c.abilities) root["abilities"].append(x);
    root["favor"] = c.favor; root["uri"] = c.uri;
    root["uri_threshold_modifier"] = c.uriThresholdModifier;
    root["uri_fatigue_threshold"]=static_cast<int>(fatigueInterval(c));
    root["uri_spent_toward_fatigue"] = c.uriSpentTowardFatigue;
    root["fatigue"] = c.fatigue;
    root["pain_tolerance"] = c.painTolerance;
    if (c.race == "orc")
        root["racial_resources"]["orc_solar_energy"] = c.solarEnergy;
    root["racial_resources"]["orc_solar_energy_capacity"] = 10;
    root["racial_resources"]["orc_solar_energy_gain_per_hour"] = 1;
    root["racial_resources"]["orc_solar_energy_starting_state_source_page"] = 41;
    root["racial_resources"]["orc_solar_energy_starting_amount_specified_by_rulebook"] = false;
    root["resources"] = c.resources;
    root["currency"]["silver"] = c.silver;
    for (const auto& [currencyId,balance] : c.otherCurrencies)
        root["currency"]["other"][currencyId] = balance;
    auto& currencyRules=root["rules_reference"]["currency_exchange"];
    currencyRules["source_pages"].append(129);
    currencyRules["source_pages"].append(181);
    currencyRules["silver_exchange_resource_points_per_piece"]=4;
    currencyRules["other_currency_exchange_rule"]="equivalent_exchange_rate_at_character_creation";
    currencyRules["generic_other_currency_balance_resource_points_per_unit_in_this_creator"]=4;
    currencyRules["generic_other_currency_rate_basis"]="Rules.pdf p. 129 equivalent-exchange-rate rule; not a claim about regional market value";
    currencyRules["regional_market_conversion_rates_provided_by_rulebook"]=false;
    currencyRules["currencies"]["gold"]["acceptance"]="accepted_in_virtually_every_culture";
    currencyRules["currencies"]["gold"]["value_basis"]="weight_and_purity_not_issuer_or_face";
    currencyRules["currencies"]["gold"]["source_page"]=181;
    currencyRules["currencies"]["silver"]["relative_value_same_measurement"]="approximately_one_tenth_of_gold";
    currencyRules["currencies"]["silver"]["source_page"]=181;
    currencyRules["currencies"]["karkorum"]["issuer_or_region"]="dwarven_society";
    currencyRules["currencies"]["karkorum"]["adamantine_exchange_available_at_creation"] = false;
    currencyRules["currencies"]["karkorum"]["near_duru_kahl_market_value"]="above_gold_and_silver";
    currencyRules["currencies"]["karkorum"]["far_from_dwarven_culture_market_value"]="no_more_than_copper";
    currencyRules["currencies"]["karkorum"]["source_page"]=181;
    currencyRules["currencies"]["eayu"]["issuer_or_region"]="pale_elf_homeland_iiolo";
    currencyRules["currencies"]["eayu"]["fiat_value_basis"]="bead_colors_indicate_equivalence_to_a_given_metal_amount";
    currencyRules["currencies"]["eayu"]["outside_iiolo_and_vicinity_market_value"]="little_to_no_value";
    currencyRules["currencies"]["eayu"]["source_page"]=181;
    currencyRules["currency_source_text_supplies_universal_resource_conversion_for_named_setting_currencies"]=false;
    root["encumbrance_bonus"] = c.encumbranceBonus;
    root["total_encumbrance"] = c.totalEncumbrance;
    Json::Value exactTotalLoad;
    exactTotalLoad["numerator"]=Json::Int64(calculateExactEncumbranceSubunits(c));
    exactTotalLoad["denominator"]=Json::Int64(EncumbranceSubunitsPerEp);
    exactTotalLoad["unit"]="EP";
    root["total_encumbrance_exact"]=std::move(exactTotalLoad);
    root["total_encumbrance_integer_summary_rounding"]="ceiling";
    const auto carryingRace=std::find_if(raceDefinitions().begin(),raceDefinitions().end(),[&](const auto& definition){return definition.id==c.race;});
    const int strengthContribution=c.attributes[static_cast<std::size_t>(Attribute::Strength)];
    const int racialCarryBonus=carryingRace==raceDefinitions().end()?0:carryingRace->encumbranceBonus;
    const int classCarryBonus=c.characterClass=="warrior"?3:0;
    const int noPenaltyCarryLimit=carryLimit(c);
    const auto exactLoad=calculateExactEncumbranceSubunits(c);
    const auto carryLimitSubunits=static_cast<Json::Int64>(noPenaltyCarryLimit)*EncumbranceSubunitsPerEp;
    auto& carryRules=root["equipment_effects"]["carrying_capacity"];
    carryRules["source_page"]=121;
    carryRules["base_allowance_ep"]=5;
    carryRules["strength_contribution_ep"]=strengthContribution;
    carryRules["racial_bonus_ep"]=racialCarryBonus;
    if (racialCarryBonus>0 && carryingRace!=raceDefinitions().end()) carryRules["racial_bonus_source_page"]=carryingRace->sourcePage;
    carryRules["class_bonus_ep"]=classCarryBonus;
    if (classCarryBonus>0) carryRules["class_bonus_source_page"]=56;
    carryRules["no_penalty_limit_ep"]=noPenaltyCarryLimit;
    carryRules["current_load_exceeds_no_penalty_limit"]=exactLoad>carryLimitSubunits;
    carryRules["physical_skill_rolls_disadvantaged_by_overload"]=exactLoad>carryLimitSubunits;
    carryRules["overload_is_creation_legality_violation"]=false;
    Json::Value remainingCapacity;
    remainingCapacity["numerator"]=static_cast<Json::Int64>(carryLimitSubunits-static_cast<Json::Int64>(exactLoad));
    remainingCapacity["denominator"]=static_cast<Json::Int64>(EncumbranceSubunitsPerEp);
    remainingCapacity["unit"]="EP";
    carryRules["remaining_capacity_exact"]=std::move(remainingCapacity);
    Json::Value overLimitAmount;
    overLimitAmount["numerator"]=static_cast<Json::Int64>(std::max<Json::Int64>(0,static_cast<Json::Int64>(exactLoad)-carryLimitSubunits));
    overLimitAmount["denominator"]=static_cast<Json::Int64>(EncumbranceSubunitsPerEp);
    overLimitAmount["unit"]="EP";
    carryRules["over_limit_amount_exact"]=std::move(overLimitAmount);
    carryRules["overload_consequence"]="disadvantage_on_all_physical_skills";
    carryRules["overload_consequence_source_page"]=121;
    long long armorEncumbrance=0;
    long long unmodifiedWornArmorEncumbrance=0;
    long long unwornCarriedArmorEncumbrance=0;
    bool hasWornArmor=false;
    const bool conditioning=c.characterClass=="warrior" && std::any_of(c.classAbilitySelections.begin(),c.classAbilitySelections.end(),
        [](const auto& entry){return entry.name=="Conditioning";});
    struct EffectiveArmorCandidate {
        std::string itemId;
        int durability;
        int enduranceBonus;
        int minorWoundResistance;
        std::string material;
        std::string source{"starting_equipment"};
        int sourcePage{0};
    };
    struct EffectiveArmor { int durability{-1}; std::vector<EffectiveArmorCandidate> candidates; };
    std::map<std::string,EffectiveArmor> effectiveArmor;
    for (const auto& x : c.inventory) {
        Json::Value item; item["id"]=x.id; item["quantity"]=x.quantity;
        item["resources_each"]=x.resourcesEach; item["encumbrance_each"]=x.encumbranceEach;
        item["durability"]=x.durability; item["endurance_bonus"]=x.enduranceBonus;
        item["minor_wound_resistance"]=x.minorWoundResistance;
        item["material"]=x.material;
        item["storage"]=x.storage;
        item["worn_quantity"]=x.wornQuantity;
        const auto itemDefinition=std::find_if(equipmentDefinitions().begin(),equipmentDefinitions().end(),[&](const auto& entry){return entry.id==x.id;});
        if (x.id=="mundane_source") {
            const auto source=std::find_if(sourceDefinitions().begin(),sourceDefinitions().end(),[&](const auto& entry){return entry.id==x.sourceMaterial;});
            if (source!=sourceDefinitions().end()) {
                item["exact_encumbrance_per_unit"]["numerator"]=x.sourceTalents;
                item["exact_encumbrance_per_unit"]["denominator"]=source->talentsPerEp;
                item["exact_encumbrance_per_unit"]["unit"]="EP";
                item["encumbrance_each_is_ceiling_summary"]=true;
            }
        } else {
            item["exact_encumbrance_per_unit"]["numerator"]=x.encumbranceEach;
            item["exact_encumbrance_per_unit"]["denominator"]=1;
            item["exact_encumbrance_per_unit"]["unit"]="EP";
        }
        if (itemDefinition!=equipmentDefinitions().end() && itemDefinition->category=="weapon" && !itemDefinition->weaponRules.empty())
            item["weapon_rules"]=itemDefinition->weaponRules;
        if (itemDefinition!=equipmentDefinitions().end() && itemDefinition->category=="shield" && !itemDefinition->shieldRules.empty())
            item["shield_rules"]=itemDefinition->shieldRules;
        if (itemDefinition!=equipmentDefinitions().end() && !itemDefinition->useRules.empty())
            item["use_rules"]=itemDefinition->useRules;
        if (itemDefinition!=equipmentDefinitions().end() && itemDefinition->category=="container" && !itemDefinition->containerRules.empty())
            item["container_rules"]=itemDefinition->containerRules;
        if (itemDefinition!=equipmentDefinitions().end() && !itemDefinition->specialRules.empty())
            item["special_rules"]=itemDefinition->specialRules;
        if (c.race=="high_elf" && itemDefinition!=equipmentDefinitions().end() && itemDefinition->category=="armor") {
            item["racial_availability"]["wearability_status"]="scene_and_item_location_dependent";
            item["racial_availability"]["restriction_id"]="ethereal_form";
            item["racial_availability"]["restriction_source_pages"].append(21);
            item["racial_availability"]["restriction_source_pages"].append(125);
            item["racial_availability"]["wearable_in_physical_sphere"]=false;
            item["racial_availability"]["physical_interaction_available_in_spheres_other_than_physical"]=true;
            item["racial_availability"]["wearable_in_spheres_other_than_physical"]="depends_on_item_presence_in_that_sphere";
            item["racial_availability"]["projection_form_has_equipment"]=false;
            item["racial_availability"]["projection_form_source_page"]=142;
            item["racial_availability"]["starting_inventory_accompanies_projection"]=false;
            item["racial_availability"]["item_location_required_to_resolve_wearability"]=true;
            item["racial_availability"]["current_sphere_required_to_resolve"]=true;
            item["racial_availability"]["current_sphere_persisted_by_character_creation"]=false;
            item["racial_availability"]["reason"] =
                "Ethereal Form prevents direct physical-world interaction; Metaphysical removes Ethereal Form in other spheres. Starting equipment stays behind during projection. Armor benefits apply to worn pieces.";
        }
        if (c.race=="atlantean" && itemDefinition!=equipmentDefinitions().end() && itemDefinition->raceRestriction=="atlantean") {
            item["installation"]["integrated_into_body"]=true;
            item["installation"]["power_source"]="internal_reactor";
        }
        if (x.material=="living_metal" && itemDefinition!=equipmentDefinitions().end()) {
            if (itemDefinition->category=="weapon") {
                item["material_effects"]["living_metal"]["damage_bonus"]=2;
                item["material_effects"]["living_metal"]["maintains_peak_condition"]=true;
            } else if (itemDefinition->category=="armor") {
                item["material_effects"]["living_metal"]["durability_recovers_on_short_rest"]=true;
            }
        } else if (x.material=="adamantine") {
            item["material_effects"]["adamantine"]["immune_to_attack_properties"].append("ignore_armor");
            item["material_effects"]["adamantine"]["immune_to_attack_properties"].append("destroy_additional_armor_durability");
            item["material_effects"]["adamantine"]["immune_to_attack_properties"].append("destroy_weapon");
        }
        if (x.id=="mundane_source") {
            item["source_material"]=x.sourceMaterial;
            item["source_aspect"]=x.sourceAspect;
            item["source_talents"]=x.sourceTalents;
        }
        if (x.id=="potion") {
            item["potion_type"]=x.potionType;
            const auto potion=std::find_if(potionDefinitions().begin(),potionDefinitions().end(),[&](const auto& definition){return definition.id==x.potionType;});
            if (potion!=potionDefinitions().end()) {
                item["potion_name"]=potion->name;
                item["potion_delivery"]=potion->delivery;
                item["potion_effect"]=potion->effect;
            }
        }
        for (auto& p : x.writtenPsalms)
            item["written_psalms"].append(psalmJson(c, p));
        for (auto& e : x.enchantments) {
            Json::Value entry;
            entry["psalm"] = psalmJson(c, e);
            entry["school"] = e.school;
            entry["creator_will"] = e.creatorWill;
            entry["charges"] = e.charges;
            entry["charge_storage_uri"] = e.charges;
            entry["purchase_cost"] = e.purchaseCost;
            entry["rechargeable"] = x.id != "scroll" && x.id != "enchanted_scroll";
            item["enchantments"].append(entry);
        }
        root["inventory"].append(item);
        const auto definition=itemDefinition;
        // Only the explicitly worn portion of armor contributes protection or
        // the armor movement penalty. Unworn pieces remain carried cargo.
        if (definition!=equipmentDefinitions().end() && definition->category=="armor") {
            const int wornQuantity=x.storage=="person"?x.wornQuantity:0;
            unwornCarriedArmorEncumbrance+=static_cast<long long>(x.quantity-wornQuantity)*x.encumbranceEach;
            if (wornQuantity>0) {
                hasWornArmor=true;
                unmodifiedWornArmorEncumbrance+=static_cast<long long>(wornQuantity)*x.encumbranceEach;
                const int carriedEach=conditioning?(x.encumbranceEach+1)/2:x.encumbranceEach;
                armorEncumbrance+=static_cast<long long>(wornQuantity)*carriedEach;
            }
            if (wornQuantity>0) for (const auto& bodyPart : definition->armorCoverage) {
                auto& current=effectiveArmor[bodyPart];
                if (definition->durability>current.durability) {
                    current.durability=definition->durability;
                    current.candidates.clear();
                }
                if (definition->durability==current.durability)
                    current.candidates.push_back({x.id,definition->durability,definition->enduranceBonus,definition->minorWoundResistance,x.material});
            }
        }
    }
    if (c.race=="gorgon") {
        auto& naturalArmor=effectiveArmor["lower_body"];
        if (naturalArmor.durability<1) {
            naturalArmor.durability=1;
            naturalArmor.candidates.clear();
        }
        if (naturalArmor.durability==1)
            naturalArmor.candidates.push_back(
                {"gorgon_serpentine_body_scales", 1, 0, 0, "natural", "racial_feature", 50});
    }
    root["equipment_effects"]["pack_speed_disadvantage"] = std::any_of(c.inventory.begin(),c.inventory.end(),[](const auto& item){return item.id=="pack"&&item.quantity>0;});
    root["equipment_effects"]["armor_encumbrance"] = static_cast<Json::Int64>(armorEncumbrance);
    root["equipment_effects"]["armor_encumbrance_after_abilities"] = static_cast<Json::Int64>(armorEncumbrance);
    root["equipment_effects"]["worn_armor_unmodified_encumbrance"] = static_cast<Json::Int64>(unmodifiedWornArmorEncumbrance);
    root["equipment_effects"]["unworn_armor_nominal_encumbrance"] = static_cast<Json::Int64>(unwornCarriedArmorEncumbrance);
    root["equipment_effects"]["conditioning_reduces_worn_armor_encumbrance"] = conditioning;
    root["equipment_effects"]["armor_speed_disadvantage_threshold_ep"] = 10;
    root["equipment_effects"]["armor_speed_disadvantage_source_page"] = 121;
    root["equipment_effects"]["conditioning_encumbrance_source_page"] = 57;
    root["equipment_effects"]["worn_armor_state_source_page"] = 125;
    root["equipment_effects"]["armor_protection_requires_worn_state"] = true;
    if (c.race=="high_elf") {
        root["equipment_effects"]["high_elf_worn_armor_availability"]["status"]="scene_and_item_location_dependent";
        root["equipment_effects"]["high_elf_worn_armor_availability"]["wearable_in_physical_sphere"]=false;
        root["equipment_effects"]["high_elf_worn_armor_availability"]["physical_interaction_available_in_spheres_other_than_physical"]=true;
        root["equipment_effects"]["high_elf_worn_armor_availability"]["wearable_in_spheres_other_than_physical"]="depends_on_item_presence_in_that_sphere";
        root["equipment_effects"]["high_elf_worn_armor_availability"]["projection_form_has_equipment"]=false;
        root["equipment_effects"]["high_elf_worn_armor_availability"]["projection_form_source_page"]=142;
        root["equipment_effects"]["high_elf_worn_armor_availability"]["starting_inventory_accompanies_projection"]=false;
        root["equipment_effects"]["high_elf_worn_armor_availability"]["item_location_required_to_resolve_wearability"]=true;
        root["equipment_effects"]["high_elf_worn_armor_availability"]["current_sphere_required_to_resolve"]=true;
        root["equipment_effects"]["high_elf_worn_armor_availability"]["current_sphere_persisted_by_character_creation"]=false;
        root["equipment_effects"]["high_elf_worn_armor_availability"]["source_pages"].append(21);
        root["equipment_effects"]["high_elf_worn_armor_availability"]["source_pages"].append(125);
        root["equipment_effects"]["high_elf_worn_armor_availability"]["effect"]="Armor protection, worn-armor encumbrance, and armor speed penalties apply only when the High Elf can physically interact with armor present in that sphere. Projection form has no equipment; the starting inventory does not accompany it.";
    }
    root["equipment_effects"]["armor_speed_threshold_basis"] = "post_ability_worn_armor_encumbrance_points";
    root["equipment_effects"]["armor_speed_disadvantage"] = armorEncumbrance>=10;
    root["equipment_effects"]["armor_overlap_rule"]="only_the_highest_durability_piece_applies";
    root["equipment_effects"]["equal_durability_overlap_resolution"] = "first_by_source_id_material";
    for (auto& [bodyPart,armor] : effectiveArmor) {
        std::sort(armor.candidates.begin(),armor.candidates.end(),[](const auto& left,const auto& right) {
            return std::tie(left.source,left.itemId,left.material,left.enduranceBonus,left.minorWoundResistance) <
                   std::tie(right.source,right.itemId,right.material,right.enduranceBonus,right.minorWoundResistance);
        });
        Json::Value item; item["durability"]=armor.durability;
        Json::Value candidates(Json::arrayValue);
        for (const auto& candidate : armor.candidates) {
            Json::Value choice; choice["item_id"]=candidate.itemId; choice["material"]=candidate.material;
            choice["durability"]=candidate.durability;
            choice["endurance_bonus"] = candidate.enduranceBonus;
            choice["endurance_bonus_specified"] = true;
            choice["minor_wound_resistance"] = candidate.minorWoundResistance;
            choice["minor_wound_resistance_specified"] = true;
            choice["source"]=candidate.source;
            if (candidate.sourcePage>0) choice["source_page"]=candidate.sourcePage;
            candidates.append(std::move(choice));
        }
        item["highest_durability_candidates"]=candidates;
        if (!armor.candidates.empty()) {
            const auto& selected=armor.candidates.front();
            item["item_id"]=selected.itemId;
            item["endurance_bonus"] = selected.enduranceBonus;
            item["endurance_bonus_specified"] = true;
            item["minor_wound_resistance"] = selected.minorWoundResistance;
            item["minor_wound_resistance_specified"] = true;
            item["material"]=selected.material;
            item["source"]=selected.source;
            if (selected.sourcePage>0) item["source_page"]=selected.sourcePage;
        }
        root["equipment_effects"]["effective_armor"][bodyPart]=item;
    }
    if (c.race=="sekhemi") {
        auto& untamed=root["racial_effects"]["untamed"];
        untamed["source_page"]=38;
        untamed["worn_armor_state_source_page"]=125;
        untamed["worn_armor_state_basis"]="explicit_inventory_worn_quantity";
        untamed["condition_met"]=!hasWornArmor;
        untamed["active"]=!hasWornArmor;
        untamed["applied_attribute_bonuses"]["focus"]=hasWornArmor?0:2;
        untamed["applied_attribute_bonuses"]["speed"]=hasWornArmor?0:2;
        untamed["inactive_reason"]=hasWornArmor?"armor_is_worn":"";
        root["attributes"]["focus"]["total"]=c.attributes[0]+(hasWornArmor?0:2);
        root["attributes"]["speed"]["total"]=c.attributes[3]+(hasWornArmor?0:2);
    }
    if(c.characterClass=="scion"){
        auto& battery=root["class_features"]["thaumetic_battery"];
        battery["source_page"]=95;
        battery["absorb_aspect"]=c.thaumaturgyAspect;
        battery["consumes_source"]=true;
        battery["stored_talents"]=0;
    }
    auto designs=designJson(c);
    if(!designs.empty())root["designs"]=designs;
    return root;
}

Character fromJson(const Json::Value& root) {
    const int schemaVersion=root.isObject()&&root["schema_version"].isInt()?root["schema_version"].asInt():0;
    if (schemaVersion != 54)
        throw std::invalid_argument("Expected character schema 54; older characters require recreation.");
    Character c;
    c.name = root["identity"]["name"].asString();
    c.sexGenderContext = root["identity"]["sex_gender_context"]["value"].asString();
    c.race = root["identity"]["race"].asString();
    c.characterClass = root["identity"]["class"].asString();
    c.level = root["identity"]["level"].asInt();
    c.experience = root["identity"]["experience"].asInt();
    static const char* names[] = {"focus", "endurance", "intelligence", "speed", "will", "strength"};
    for (Json::ArrayIndex i=0; i<6; ++i) c.attributes[i] = root["attributes"][names[i]]["base"].asInt();
    c.literate = root.get("literate", true).asBool();
    c.canUseUri=root.get("can_use_uri",true).asBool();
    for (const auto& key : root["racial_choices"].getMemberNames()) c.racialChoices[key]=root["racial_choices"][key].asString();
    for (const auto& item : root["racial_features"])
        c.racialFeatures.push_back({item["id"].asString(),item["name"].asString(),item["rule"].asString()});
    c.favor = root.get("favor", 0).asInt(); c.uri = root.get("uri", 0).asInt();
    const auto raceDefinition=std::find_if(raceDefinitions().begin(),raceDefinitions().end(),[&](const auto& race){return race.id==c.race;});
    const int defaultUriModifier=raceDefinition==raceDefinitions().end()?0:raceDefinition->uriThresholdModifier;
    const int defaultPainTolerance=raceDefinition==raceDefinitions().end()?0:raceDefinition->painTolerance;
    c.uriThresholdModifier = root.get("uri_threshold_modifier",root.get("uri_threshold_bonus",defaultUriModifier)).asInt();
    c.uriSpentTowardFatigue = root.get("uri_spent_toward_fatigue",0).asInt();
    c.fatigue = root.get("fatigue",0).asInt();
    c.painTolerance = root.get("pain_tolerance",defaultPainTolerance).asInt();
    c.knowledgeSkillPenalty=root.get("knowledge_skill_penalty",c.race=="golem"?-3:0).asInt();
    c.solarEnergy = root["racial_resources"]["orc_solar_energy"].asInt();
    c.resources = root.get("resources", 500).asInt();
    if (root.isMember("currency") && !root["currency"].isObject())
        throw std::invalid_argument("Invalid currency record: expected an object");
    c.silver = root["currency"].get("silver",0).asInt();
    if (root["currency"].isMember("other") && !root["currency"]["other"].isObject())
        throw std::invalid_argument("Invalid other currency balances: expected an object");
    for (const auto& currencyId : root["currency"]["other"].getMemberNames()) {
        if (!root["currency"]["other"][currencyId].isInt())
            throw std::invalid_argument("Invalid other currency balance: expected an integer");
        c.otherCurrencies[currencyId]=root["currency"]["other"][currencyId].asInt();
    }
    c.encumbranceBonus = root.get("encumbrance_bonus",0).asInt();
    c.totalEncumbrance = root.get("total_encumbrance",0).asInt();
    for (const auto& x : root["languages"]) c.languages.push_back(x.asString());
    for (const auto& x : root["understood_languages"]) c.understoodLanguages.push_back(x.asString());
    for (const auto& x : root["tenets"]) c.tenets.push_back(x.asString());
    for (const auto& x : root["abilities"]) c.abilities.push_back(x.asString());
    c.coreAbility = root["class_features"].get("core_ability", "").asString();
    c.favoritePrey=root["class_features"].get("favorite_prey","").asString();
    c.wildernessBiome=root["class_features"].get("wildling_biome","").asString();
    c.thaumaturgyAspect=root["thaumaturgy"].get("inborn_aspect","").asString();
    for (const auto& item : root["class_features"]["commandments"]) c.commandments.push_back(item.asString());
    for (const auto& item : root["class_features"]["additional_languages"]) c.classLanguages.push_back(item.asString());
    for (const auto& choice : root["class_features"]["choices"].getMemberNames())
        for (const auto& value : root["class_features"]["choices"][choice]) c.classChoices[choice].push_back(value.asString());
    for (const auto& item : root["class_features"]["purchased_abilities"])
        c.classAbilitySelections.push_back({item["name"].asString(),item["tenet"].asString(),item.get("tier",1).asInt(),item.get("points",1).asInt()});
    const auto& magic = root["thaumaturgy"];
    for (auto& p : magic["cantrips"])
        c.cantrips.push_back(readPsalm(c, p));
    for (auto& p : magic["berserk_cantrips"])
        c.berserkCantrips.push_back(readPsalm(c, p));
    for (auto& p : magic["ranger_cantrips"])
        c.rangerCantrips.push_back(readPsalm(c, p));
    for (auto& p : magic["memorized_psalms"])
        c.memorizedPsalms.push_back(readPsalm(c, p));
    if (magic.isMember("soulbound_sword_psalm"))
        c.soulboundSwordPsalm = readPsalm(c, magic["soulbound_sword_psalm"]);
    for (auto& x : root["companions"])
        c.companions.push_back(makeCompanion(x["profile"].asString(), x["source"].asString(), x["name"].asString(),
                                             x["biome"].asString(), x["habitat_biome"].asString()));
    if (root.isMember("mount"))
        c.mount = MountSelection{root["mount"]["name"].asString(), root["mount"]["profile"].asString()};
    for (auto& x : root["inventory"]) {
        const auto potionType = x.get("potion_type", "").asString();
        InventoryItem item;
        item.id = x["id"].asString();
        item.quantity = x["quantity"].asInt();
        item.resourcesEach = x["resources_each"].asInt();
        item.encumbranceEach = x["encumbrance_each"].asInt();
        item.durability = x.get("durability", 0).asInt();
        item.enduranceBonus = x.get("endurance_bonus", 0).asInt();
        item.minorWoundResistance = x.get("minor_wound_resistance", 0).asInt();
        item.material = x.get("material", "standard").asString();
        item.storage = x.get("storage", "person").asString();
        item.wornQuantity = x["worn_quantity"].asInt();
        item.potionType = potionType;
        item.sourceMaterial = x.get("source_material", "").asString();
        item.sourceAspect = x.get("source_aspect", "").asString();
        item.sourceTalents = x.get("source_talents", 0).asInt();
        for (auto& p : x["written_psalms"])
            item.writtenPsalms.push_back(readPsalm(c, p));
        for (auto& e : x["enchantments"]) {
            item.enchantments.push_back({readPsalm(c, e["psalm"]), e["school"].asString(), e["charges"].asInt(),
                                         e["purchase_cost"].asInt(), e["creator_will"].asInt()});
        }
        c.inventory.push_back(std::move(item));
    }
    const auto attributeFromString = [](const std::string& name) {
        if (name == "focus") return Attribute::Focus;
        if (name == "endurance") return Attribute::Endurance;
        if (name == "intelligence") return Attribute::Intelligence;
        if (name == "speed") return Attribute::Speed;
        if (name == "will") return Attribute::Will;
        if (name == "strength") return Attribute::Strength;
        throw std::invalid_argument("Unknown attribute in character JSON");
    };
    for (const auto& x : root["skills"]) {
        Skill skill;
        skill.id=x["id"].asString();
        skill.attribute=attributeFromString(x["attribute"].asString());
        skill.ranks=x["ranks"].asInt(); skill.bonus=x.get("bonus",0).asInt();
        skill.specialization=x.get("specialization","").asString();
        c.skills.push_back(std::move(skill));
    }
    for (const auto& x : root["traits"]) {
        TraitSelection trait; trait.id=x["id"].asString();
        for (const auto& key : x["details"].getMemberNames()) trait.details[key]=x["details"][key].asString();
        c.traits.push_back(std::move(trait));
    }
    if(root.isMember("designs"))c.designs=readDesigns(c,root["designs"]);
    // JSON integers have no signedness. Compare canonical encodings, not
    // JsonCpp's signed/unsigned internal representation after parsing.
    Json::StreamWriterBuilder writer;
    writer["indentation"] = "";
    if (Json::writeString(writer, toJson(c)) != Json::writeString(writer, root))
        throw std::invalid_argument("Character JSON contains missing, unknown or inconsistent fields.");
    return c;
}
Character fromJsonValidated(const Json::Value& root) {
    Character character=fromJson(root);
    long long purchased=0;
    for (const auto& skill : character.skills) purchased+=skill.ranks;
    if (purchased>std::numeric_limits<int>::max())
        throw std::invalid_argument("Character JSON has an unsupported purchased skill-point total");
    std::string error;
    if (!validateCharacterCreation(character,static_cast<int>(purchased),error))
        throw std::invalid_argument("Character JSON failed creation validation: "+error);
    return character;
}
std::string serialize(const Character& c) {
    Json::StreamWriterBuilder builder; builder["indentation"] = "  ";
    return Json::writeString(builder, toJson(c));
}
}
