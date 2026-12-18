#ifdef NDEBUG
#undef NDEBUG
#endif
#include "thaumaturge/creation.hpp"
#include "thaumaturge/serialization.hpp"
#include <cassert>
#include <algorithm>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>

namespace {
thaumaturge::Character testCharacter(const std::string& name,const std::string& race,const std::string& characterClass) {
    auto character=thaumaturge::createCharacter(name,race,characterClass);
    character.sexGenderContext=thaumaturge::genderOptions(race).front();
    return character;
}
}

int main() {
    using namespace thaumaturge;
    assert(raceDefinitions().size()==17);
    const std::map<std::string,int> raceSourcePages{{"human",16},{"pale_elf",19},{"high_elf",21},{"wood_elf",24},{"dwarf",26},{"golem",28},{"drakari",30},{"ankosu",32},{"atlantean",34},{"horuhai",36},{"sekhemi",38},{"orc",41},{"imago",43},{"sarophu",45},{"nymph",47},{"gorgon",50},{"maricora",53}};
    for (const auto& race : raceDefinitions()) {
        assert(raceSourcePages.at(race.id)==race.sourcePage);
        const auto featureJson=toJson(testCharacter("Source page audit",race.id,"warrior"))["racial_features"];
        assert(featureJson.size()==race.features.size());
        for (const auto& feature : featureJson) assert(feature["source_page"].asInt()==race.sourcePage);
    }
    const auto enochianDefinition=std::find_if(languageDefinitions().begin(),languageDefinitions().end(),[](const auto& item){return item.id=="enochian";});
    assert(enochianDefinition!=languageDefinitions().end() && !enochianDefinition->earthly && !enochianDefinition->written && !enochianDefinition->speakable);
    // Independently transcribed from each printed "Starting Abilities" list.
    const std::vector<std::pair<std::string,std::vector<std::string>>> printedStartingAbilities{
        {"warrior",{"Combat Training","Strong Back","Weapon Master"}},       // p. 56
        {"assassin",{"Assassin's Art","Light-Footed","Fast Reflexes"}},      // p. 60
        {"magus",{"Streamlined Calculations","Prodigy","Careful Study"}},   // p. 65
        {"berserker",{"Monster Hunter","Tenacity","Undaunted"}},            // p. 70
        {"ranger",{"Explorer","Favorite Prey","Animal Knowledge"}},         // p. 74
        {"prophet",{"Acolyte","Divine Presence","Lucky Star"}},            // p. 80
        {"monk",{"Meditate","Brass Knuckles","Mighty Leap"}},               // p. 85
        {"nomad",{"Varied Experience","Well-Traveled","Self-Sufficient"}}, // p. 89
        {"scion",{"Self-Same","Enchanted Form","Thaumetic Battery"}}                              // p. 95
    };
    for (const auto& [classId,expected] : printedStartingAbilities) {
        const auto definition=std::find_if(classDetails().begin(),classDetails().end(),[&](const auto& item){return item.id==classId;});
        assert(definition!=classDetails().end() && definition->startingAbilities==expected);
        for (const auto& [tenet,abilities] : definition->tierOneAbilities) {
            (void)tenet;
            for (const auto& ability : abilities)
                assert(std::find(expected.begin(),expected.end(),ability)==expected.end());
        }
    }
    assert(thaumaturgyEffects().size()==14);
    const auto summonEffect=std::find_if(thaumaturgyEffects().begin(),thaumaturgyEffects().end(),[](const auto& effect){return effect.id=="summon";});
    assert(summonEffect!=thaumaturgyEffects().end() && !summonEffect->cantripAllowed && summonEffect->sourcePage==142);
    const auto effectCost=[](const std::string& id) {
        const auto effect=std::find_if(thaumaturgyEffects().begin(),thaumaturgyEffects().end(),[&](const auto& item){return item.id==id;});
        assert(effect!=thaumaturgyEffects().end());
        return effect->minimumUriCost;
    };
    const std::vector<std::pair<std::string,int>> effectMinimums{
        {"blessing",3},{"cloak",1},{"conjuration_illusion",1},{"control",1},{"cure",4},{"curse",2},
        {"damage",1},{"displacement",2},{"divination",1},{"drain",3},{"evocation",3},{"projection",1},{"transmutation",2}
    };
    for (const auto& [id,minimum] : effectMinimums) assert(effectCost(id)==minimum);
    assert(effectCost("summon")==-1);
    std::string classError,storageError;
    const auto damageDefinition=std::find_if(thaumaturgyEffects().begin(),thaumaturgyEffects().end(),[](const auto& effect){return effect.id=="damage";});
    assert(damageDefinition->structuredRules["base_uri_cost"].asInt()==1);
    assert(damageDefinition->structuredRules["additional_instance_uri_cost"].asInt()==2);
    assert(damageDefinition->structuredRules["extent_check_attribute"].asString()=="will");
    assert(damageDefinition->structuredRules["overpower_source_talents_per_use"].asInt()==1);
    const auto curseDefinition=std::find_if(thaumaturgyEffects().begin(),thaumaturgyEffects().end(),[](const auto& effect){return effect.id=="curse";});
    assert(curseDefinition->structuredRules["base_uri_cost"].asInt()==2);
    assert(curseDefinition->structuredRules["base_duration_minutes"].asInt()==5);
    assert(curseDefinition->structuredRules["additional_duration_increment_minutes"].asInt()==5);
    const auto cureDefinition=std::find_if(thaumaturgyEffects().begin(),thaumaturgyEffects().end(),[](const auto& effect){return effect.id=="cure";});
    assert(cureDefinition->structuredRules["base_uri_cost"].asInt()==4);
    assert(cureDefinition->structuredRules["additional_instance_uri_cost"].asInt()==2);
    const auto cloakDefinition=std::find_if(thaumaturgyEffects().begin(),thaumaturgyEffects().end(),[](const auto& effect){return effect.id=="cloak";});
    assert(cloakDefinition->sourcePage==140 && cloakDefinition->structuredRules["duration_may_end_early_when_removed"].asBool() &&
        cloakDefinition->structuredRules["early_termination_condition"].asString()=="cloak_is_removed");
    const auto drainDefinition=std::find_if(thaumaturgyEffects().begin(),thaumaturgyEffects().end(),[](const auto& effect){return effect.id=="drain";});
    assert(drainDefinition->sourcePage==142 && drainDefinition->minimumUriCost==3);
    assert(drainDefinition->structuredRules["base_uri_cost"].asInt()==3 &&
        drainDefinition->structuredRules["creature_target_opposed_will_check_required"].asBool() &&
        drainDefinition->structuredRules["creature_target_success_inflicts_minor_fatigue"].asBool() &&
        drainDefinition->structuredRules["creature_target_success_user_restoration_points"].asInt()==1 &&
        !drainDefinition->structuredRules["substantial_energy_threshold_specified"].asBool() &&
        !drainDefinition->structuredRules["creature_target_success_restoration_unit_specified"].asBool());
    const auto projectionDefinition=std::find_if(thaumaturgyEffects().begin(),thaumaturgyEffects().end(),[](const auto& effect){return effect.id=="projection";});
    assert(projectionDefinition->sourcePage==142 && projectionDefinition->minimumUriCost==1);
    assert(projectionDefinition->structuredRules["base_uri_cost"].asInt()==1 &&
        projectionDefinition->structuredRules["destination"].asString()=="another_sphere_of_creation" &&
        !projectionDefinition->structuredRules["projected_form"]["has_equipment"].asBool() &&
        projectionDefinition->structuredRules["while_projected"]["can_see"].asBool() &&
        projectionDefinition->structuredRules["while_projected"]["can_move_irrespective_of_gravity"].asBool() &&
        projectionDefinition->structuredRules["while_projected"]["can_use_thaumaturgy"].asBool() &&
        projectionDefinition->structuredRules["while_projected"]["immune_to_physical_damage"].asBool() &&
        projectionDefinition->structuredRules["on_projection_destroyed"]["coma_ends_after"].asString()=="completing_a_long_rest" &&
        projectionDefinition->structuredRules["physical_body_unconscious_for"].asString()=="duration_of_psalm" &&
        projectionDefinition->structuredRules["target_may_reenter_body_at_any_point"].asBool() &&
        projectionDefinition->structuredRules["conscious_unwilling_target_cannot_be_forced"].asBool() &&
        projectionDefinition->structuredRules["unwilling_target_exception"].asString()=="target_is_being_controlled_by_another_effect");
    const auto summonDefinition=std::find_if(thaumaturgyEffects().begin(),thaumaturgyEffects().end(),[](const auto& effect){return effect.id=="summon";});
    assert(summonDefinition->sourcePage==142 && !summonDefinition->cantripAllowed && summonDefinition->minimumUriCost==-1);
    const auto& summonRules=summonDefinition->structuredRules;
    assert(summonRules["target_location_required_before_recitation"].asBool() &&
        summonRules["typical_target_location_methods"][0].asString()=="projection" &&
        summonRules["typical_target_location_methods"][1].asString()=="divination" &&
        summonRules["standing_bond_circumstances_must_stand"].asBool() &&
        summonRules["opposed_check_attribute"].asString()=="will" &&
        summonRules["standing_bond_opposed_check_interaction"].asString()=="opposed_will_still_required" &&
        summonRules["summoned_duration"].asString()=="indefinite" &&
        !summonRules["under_reciter_control"].asBool() &&
        summonRules["may_return_to_sphere_of_origin_at_will"].asBool() &&
        summonUriCostForTargetHighestAttribute(1)==1 && summonUriCostForTargetHighestAttribute(2)==1 &&
        summonUriCostForTargetHighestAttribute(3)==2 && summonUriCostForTargetHighestAttribute(10)==5 &&
        summonUriCostForTargetHighestAttribute(0)==-1);
    const auto transmutationDefinition=std::find_if(thaumaturgyEffects().begin(),thaumaturgyEffects().end(),[](const auto& effect){return effect.id=="transmutation";});
    const auto& transmutationRules=transmutationDefinition->structuredRules;
    assert(transmutationDefinition->sourcePage==143 && transmutationDefinition->minimumUriCost==2 &&
        transmutationRules["reshapable_domains"].size()==3 &&
        transmutationRules["area_of_effect_sphere_diameter_equals_aoe_diameter"].asBool() &&
        transmutationRules["other_transformations_revert_to_original_form"].asBool() &&
        transmutationRules["matter_conversion_requires_both_types_within_aspect_purview"].asBool() &&
        !transmutationRules["may_change_object_mass"].asBool() &&
        !transmutationRules["may_affect_flesh_of_ensouled_creature"].asBool());
    for (const auto& raceId : {"human","golem","wood_elf","nymph"}) {
        const auto race=std::find_if(raceDefinitions().begin(),raceDefinitions().end(),[&](const auto& item){return item.id==raceId;});
        assert(race!=raceDefinitions().end());
        const auto unrestricted=std::find_if(race->languageChoices.begin(),race->languageChoices.end(),[](const auto& choice){return choice.options.size()==15;});
        assert(unrestricted!=race->languageChoices.end());
    }
    auto humanRareLanguages=testCharacter("Polyglot","human","warrior");
    humanRareLanguages.languages={"Scythian","Emegir","Common Egyptian"};
    std::string languageError;
    assert(validateRaceCreation(humanRareLanguages,languageError));
    const auto versionedCharacter=toJson(testCharacter("Version check","human","warrior"));
    assert(versionedCharacter["schema_version"].asInt()==54);
    assert(isValidSkillSelection("craft","smithing"));
    assert(!isValidSkillSelection("craft",""));
    assert(!isValidSkillSelection("fighting","precision"));
    assert(isValidSkillSelection("creature_study","constructs"));
    assert(!isValidSkillSelection("thaumetic_study","necromancy"));
    // The p. 103 table has 29 general rows. Knowledge: Celestial is explicitly
    // granted/named on p. 79 and remains a valid class skill despite its absence
    // from that general table.
    const std::map<std::string,Attribute> printedSkillAttributes{
        {"acrobatics",Attribute::Speed},{"aim",Attribute::Focus},{"climbing",Attribute::Strength},
        {"dexterity",Attribute::Focus},{"fighting",Attribute::Focus},{"grappling",Attribute::Strength},
        {"perception",Attribute::Focus},{"riding",Attribute::Speed},{"stealth",Attribute::Speed},
        {"swimming",Attribute::Speed},{"throwing",Attribute::Focus},{"animal_handling",Attribute::Will},
        {"bravado",Attribute::Will},{"charisma",Attribute::Will},{"deception",Attribute::Will},
        {"insight",Attribute::Focus},{"negotiation",Attribute::Intelligence},{"performance",Attribute::Focus},
        {"academia",Attribute::Intelligence},{"knowledge_celestial",Attribute::Intelligence},
        {"craft",Attribute::Intelligence},
        {"creature_study",Attribute::Intelligence},{"disguise",Attribute::Intelligence},
        {"healing",Attribute::Intelligence},{"investigation",Attribute::Focus},
        {"profession",Attribute::Intelligence},{"repair",Attribute::Intelligence},
        {"sailing",Attribute::Intelligence},{"survival",Attribute::Intelligence},
        {"thaumetic_study",Attribute::Intelligence}
    };
    assert(skillDefinitions().size()==printedSkillAttributes.size());
    for (const auto& skill : skillDefinitions()) {
        const auto expected=printedSkillAttributes.find(skill.id);
        assert(expected!=printedSkillAttributes.end() && skill.attribute==expected->second);
    }
    const std::vector<std::string> creatureStudyCategories{
        "beasts","thaumar","constructs","accursed","spirits","demons","dragon_kin","horrors"
    };
    const std::vector<std::string> thaumeticStudySchools{
        "elemental","celestial","arcane","chronomancy","psychomancy","nature","invocation"
    };
    for (const auto& skill : skillDefinitions()) {
        if (skill.id=="creature_study")
            assert(skill.specializationRequired && skill.specializations==creatureStudyCategories);
        else if (skill.id=="thaumetic_study")
            assert(skill.specializationRequired && skill.specializations==thaumeticStudySchools);
        else if (skill.id=="craft" || skill.id=="profession" || skill.id=="performance")
            assert(skill.specializationRequired && !skill.specializations.empty());
        else assert(!skill.specializationRequired && skill.specializations.empty());
    }
    auto creatureStudySourceNote=testCharacter("Creature Study Source Note","human","warrior");
    creatureStudySourceNote.skills.push_back({"creature_study",Attribute::Intelligence,1,0,"constructs"});
    const auto creatureStudySourceJson=toJson(creatureStudySourceNote);
    const auto& creatureStudySourceRules=creatureStudySourceJson["rules_reference"]["creature_study_specializations"];
    assert(creatureStudySourceRules["table_source_page"].asInt()==103);
    assert(creatureStudySourceRules["explanatory_prose_source_page"].asInt()==108);
    assert(creatureStudySourceRules["source_lists_conflict"].asBool());
    assert(creatureStudySourceRules["conflicting_category"].asString()=="constructs");
    assert(creatureStudySourceRules["creation_validation_policy"].asString()=="accept_table_categories_including_constructs");
    assert(creatureStudySourceRules["skill_table_categories"].size()==8);
    assert(creatureStudySourceRules["explanatory_prose_categories"].size()==7);
    assert(toJson(fromJson(creatureStudySourceJson))["rules_reference"]["creature_study_specializations"]["source_lists_conflict"].asBool());
    const auto& skillRollBonuses=creatureStudySourceJson["rules_reference"]["skill_roll_bonuses"];
    assert(skillRollBonuses["source_pages"].size()==4 && skillRollBonuses["rules"].size()==7);
    assert(skillRollBonuses["or_combination_semantics_resolved"].asBool());
    assert(skillRollBonuses["rules"][0]["target_skill"].asString()=="riding");
    assert(skillRollBonuses["rules"][0]["source_skills"].size()==1);
    assert(skillRollBonuses["rules"][0]["source_skills"][0].asString()=="animal_handling");
    assert(skillRollBonuses["rules"][0]["source_skill_points_per_threshold"].asInt()==5);
    assert(skillRollBonuses["rules"][4]["source_skills"].size()==2);
    assert(skillRollBonuses["rules"][4]["source_relationship"].asString()=="highest_source_only");
    assert(skillRollBonuses["rules"][6]["applies_only_in_context"].asString()=="tracking_creature");
    assert(skillRollBonuses["rules"][6]["rulebook_wording"].asString().find("When tracking a creature")!=std::string::npos);
    const auto reloadedSkillRollBonuses=toJson(fromJson(creatureStudySourceJson))["rules_reference"]["skill_roll_bonuses"];
    assert(reloadedSkillRollBonuses["rules"].size()==7 && reloadedSkillRollBonuses["rules"][6]["source_page"].asInt()==109);
    auto skillSynergyCharacter=testCharacter("Skill Synergies","human","warrior");
    skillSynergyCharacter.skills={
        {"animal_handling",Attribute::Will,4,0,{}}, {"creature_study",Attribute::Intelligence,9,0,"beasts"},
        {"creature_study",Attribute::Intelligence,10,0,"constructs"}, {"riding",Attribute::Speed,1,0,{}},
        {"insight",Attribute::Focus,5,0,{}}, {"charisma",Attribute::Will,10,0,{}},
        {"deception",Attribute::Will,15,0,{}}, {"perception",Attribute::Focus,9,0,{}},
        {"creature_study",Attribute::Intelligence,1,0,"spirits"}
    };
    const auto ridingBonusAtFour=calculateSkillRollBonuses(skillSynergyCharacter,"riding");
    assert(ridingBonusAtFour.size()==1 && ridingBonusAtFour[0].bonus==0);
    std::find_if(skillSynergyCharacter.skills.begin(),skillSynergyCharacter.skills.end(),[](const auto& skill){return skill.id=="animal_handling";})->ranks=5;
    const auto ridingBonusAtFive=calculateSkillRollBonuses(skillSynergyCharacter,"riding");
    assert(ridingBonusAtFive.size()==1 && ridingBonusAtFive[0].bonus==1 && ridingBonusAtFive[0].sourcePage==106);
    const auto animalBonusForBeasts=calculateSkillRollBonuses(skillSynergyCharacter,"animal_handling","beasts");
    const auto animalBonusForConstructs=calculateSkillRollBonuses(skillSynergyCharacter,"animal_handling","constructs");
    assert(animalBonusForBeasts.size()==1 && animalBonusForBeasts[0].bonus==1);
    assert(animalBonusForConstructs.size()==1 && animalBonusForConstructs[0].bonus==2);
    const auto animalBonusForDemons=calculateSkillRollBonuses(skillSynergyCharacter,"animal_handling","demons");
    assert(animalBonusForDemons.size()==1 && animalBonusForDemons[0].bonus==0);
    const auto charismaBonus=calculateSkillRollBonuses(skillSynergyCharacter,"charisma");
    const auto deceptionBonus=calculateSkillRollBonuses(skillSynergyCharacter,"deception");
    const auto survivalOutsideTracking=calculateSkillRollBonuses(skillSynergyCharacter,"survival","constructs");
    const auto survivalBonus=calculateSkillRollBonuses(skillSynergyCharacter,"survival","constructs",SkillRollContext::TrackingCreature);
    assert(charismaBonus.size()==1 && charismaBonus[0].bonus==1);
    assert(deceptionBonus.size()==1 && deceptionBonus[0].bonus==2);
    assert(survivalOutsideTracking.empty());
    assert(survivalBonus.size()==1 && survivalBonus[0].bonus==2 && survivalBonus[0].sourcePage==109);
    skillSynergyCharacter.knowledgeSkillPenalty=-3;
    const auto survivalBonusFromNegativeKnowledge=calculateSkillRollBonuses(skillSynergyCharacter,"survival","spirits",SkillRollContext::TrackingCreature);
    assert(survivalBonusFromNegativeKnowledge.size()==1 && survivalBonusFromNegativeKnowledge[0].bonus==0);
    skillSynergyCharacter.knowledgeSkillPenalty=0;
    assert(minimumRidingTotalForConsistentControl(MountRidingCategory::MediumNatural)==5);
    assert(minimumRidingTotalForConsistentControl(MountRidingCategory::Exotic)==10);
    auto ridingThresholds=testCharacter("Riding thresholds","human","warrior");
    ridingThresholds.skills.push_back({"riding",Attribute::Speed,4,0,{}});
    auto ridingRules=toJson(ridingThresholds)["rules_reference"]["riding_mount_control"];
    assert(ridingRules["source_page"].asInt()==106);
    assert(ridingRules["character_riding_total"].asInt()==4);
    assert(!ridingRules["medium_natural_consistent_control_threshold_met"].asBool());
    assert(!ridingRules["exotic_consistent_control_threshold_met"].asBool());
    ridingThresholds.skills.back().ranks=5;
    ridingRules=toJson(ridingThresholds)["rules_reference"]["riding_mount_control"];
    assert(ridingRules["medium_natural_consistent_control_threshold_met"].asBool());
    assert(!ridingRules["exotic_consistent_control_threshold_met"].asBool());
    ridingThresholds.skills.back().ranks=10;
    ridingRules=toJson(ridingThresholds)["rules_reference"]["riding_mount_control"];
    assert(ridingRules["exotic_consistent_control_threshold_met"].asBool());
    assert(!ridingRules["thresholds_are_creation_legality_gates"].asBool());
    const auto negotiationBonus=calculateSkillRollBonuses(skillSynergyCharacter,"negotiation");
    assert(negotiationBonus.size()==1 && negotiationBonus[0].bonus==3);
    const auto investigationBonus=calculateSkillRollBonuses(skillSynergyCharacter,"investigation");
    assert(investigationBonus.size()==1 && investigationBonus[0].bonus==1);
    // Rules.pdf pp. 69, 94 explicitly name these six race/class prohibitions.
    // Imago are only colloquially called undead (p. 42), not an undead race;
    // the source-based reading therefore permits an Imago Berserker.
    const std::set<std::pair<std::string,std::string>> prohibitedRaceClassPairs{
        {"high_elf","berserker"}, {"golem","berserker"},
        {"atlantean","berserker"}, {"sarophu","berserker"},
        {"atlantean","scion"}, {"golem","scion"}
    };
    assert(!isClassAllowed("high_elf","berserker"));
    assert(!isClassAllowed("golem","scion"));
    assert(isClassAllowed("human","berserker"));
    assert(isClassAllowed("imago","berserker"));
    int legalRaceClassPairs=0;
    for (const auto& race : raceDefinitions()) for (const auto& characterClass : classDefinitions()) {
        const bool prohibited=prohibitedRaceClassPairs.contains({race.id,characterClass});
        assert(isClassAllowed(race.id,characterClass)==!prohibited);
        legalRaceClassPairs+=isClassAllowed(race.id,characterClass)?1:0;
    }
    assert(legalRaceClassPairs==147);
    for (const auto& [race,characterClass] : prohibitedRaceClassPairs) {
        auto invalidPair=testCharacter("Prohibited Pair",race,characterClass);
        std::string eligibilityError;
        assert(!validateClassProgression(invalidPair,eligibilityError));
        assert(!eligibilityError.empty());
        bool rejectedReload=false;
        try { (void)fromJsonValidated(toJson(invalidPair)); }
        catch (const std::invalid_argument&) { rejectedReload=true; }
        assert(rejectedReload);
    }
    auto c = testCharacter("Test", "human", "warrior");
    assert(c.attributes[0] == 3 && c.attributes[4] == 5);
    assert(c.coreAbility == "Stalwart Defense");
    assert(c.abilities.size() == 3);
    const auto warriorJson=toJson(c);
    assert(!warriorJson["class_features"].isMember("warrior_background"));
    assert(warriorJson["schema_version"].asInt()==54);
    const auto warriorEffects=warriorJson["class_features"]["ability_effects"];
    assert(warriorEffects["stalwart_defense"]["cannot_be_assassinated"].asBool());
    assert(warriorEffects["stalwart_defense"]["surrounding_enemies_gain_no_advantage"].asBool());
    assert(warriorEffects["stalwart_defense"]["remains_on_guard_after_three_reactions_when_surrounded"].asBool());
    assert(warriorEffects["combat_training"]["bonus_skill_ranks_per_grant"]["fighting"].asInt()==2);
    assert(warriorEffects["combat_training"]["bonus_skill_ranks_per_grant"]["aim"].asInt()==2);
    assert(warriorEffects["combat_training"]["grant_levels"].size()==4);
    assert(warriorEffects["strong_back"]["encumbrance_limit_bonus"].asInt()==3);
    assert(warriorEffects["weapon_master"]["can_draw_sheathe_switch_without_off_guard"].asBool());
    const auto warriorWithAbility=[&](const std::string& ability,const std::string& tenet) {
        auto result=testCharacter("Tier One","human","warrior");
        result.tenets={tenet};
        assert(applyTierOneAbilitySelection(result,ability,tenet,1,classError));
        return result;
    };
    const auto pommel=toJson(warriorWithAbility("Pommel Strike","slayer"))["class_features"]["ability_effects"]["tier_one"]["Pommel Strike"];
    assert(pommel["trigger"].asString()=="counterattack" && !pommel["deals_damage"].asBool());
    assert(pommel["maximum_target_size_classes_larger"].asInt()==1);
    auto nymphSpecialtyArrows=testCharacter("Nymph Ranger","nymph","ranger");
    nymphSpecialtyArrows.tenets={"deadeye"};
    assert(applyTierOneAbilitySelection(nymphSpecialtyArrows,"Specialty Arrows","deadeye",1,classError));
    const auto arrowsJson=toJson(nymphSpecialtyArrows);
    assert(arrowsJson["class_features"]["ability_effects"]["tier_one"]["Specialty Arrows"]["tools_required"].asString()=="fletchers_tools");
    assert(arrowsJson["class_features"]["ability_effects"]["tier_one"]["Specialty Arrows"]["nymph_source_pages"].size()==2);
    const auto grounded=toJson(warriorWithAbility("Grounded","tower"))["class_features"]["ability_effects"]["tier_one"]["Grounded"];
    assert(grounded["shock_effect_damage_taken"].asInt()==0);
    const auto deflect=toJson(warriorWithAbility("Deflect","tower"))["class_features"]["ability_effects"]["tier_one"]["Deflect"];
    assert(deflect["natural_roll_threshold"].asInt()==17 && deflect["riposte_skills"].size()==2);
    auto conditioning=warriorWithAbility("Conditioning","mountain");
    InventoryItem cuirass; cuirass.id="plate_cuirass"; cuirass.encumbranceEach=4; cuirass.wornQuantity=1;
    conditioning.inventory.push_back(cuirass);
    std::string loadError, warriorError;
    assert(recalculateEquipmentEncumbrance(conditioning,loadError) && conditioning.totalEncumbrance==2);
    auto ordinaryArmor=testCharacter("Ordinary Armor","human","warrior");
    ordinaryArmor.inventory.push_back(cuirass);
    assert(recalculateEquipmentEncumbrance(ordinaryArmor,loadError) && ordinaryArmor.totalEncumbrance==4);
    const auto conditioningEffect=toJson(conditioning)["class_features"]["ability_effects"]["tier_one"]["Conditioning"];
    assert(conditioningEffect["worn_armor_encumbrance_multiplier_denominator"].asInt()==2);
    assert(conditioningEffect["rounding"].asString()=="up");
    auto mixedWornArmor=warriorWithAbility("Conditioning","mountain");
    InventoryItem cuirassStack; cuirassStack.id="plate_cuirass"; cuirassStack.quantity=2;
    cuirassStack.resourcesEach=30; cuirassStack.encumbranceEach=4; cuirassStack.durability=4;
    cuirassStack.enduranceBonus=5; cuirassStack.wornQuantity=1;
    mixedWornArmor.inventory.push_back(cuirassStack);
    assert(recalculateEquipmentEncumbrance(mixedWornArmor,loadError) && mixedWornArmor.totalEncumbrance==6);
    const auto mixedWornJson=toJson(mixedWornArmor);
    assert(mixedWornJson["inventory"][0]["worn_quantity"].asInt()==1);
    assert(mixedWornJson["equipment_effects"]["armor_encumbrance"].asInt()==2);
    assert(mixedWornJson["equipment_effects"]["effective_armor"]["torso"]["item_id"].asString()=="plate_cuirass");
    auto allUnwornArmor=mixedWornArmor;
    allUnwornArmor.inventory[0].wornQuantity=0;
    assert(recalculateEquipmentEncumbrance(allUnwornArmor,loadError) && allUnwornArmor.totalEncumbrance==8);
    const auto allUnwornJson=toJson(allUnwornArmor);
    assert(allUnwornJson["equipment_effects"]["armor_encumbrance"].asInt()==0);
    assert(!allUnwornJson["equipment_effects"]["effective_armor"].isMember("torso"));
    auto excessiveWornQuantity=allUnwornArmor;
    excessiveWornQuantity.inventory[0].wornQuantity=3;
    assert(!validateEquipmentStorage(excessiveWornQuantity,loadError));
    auto wornNonArmor=allUnwornArmor;
    wornNonArmor.inventory[0].id="sword";
    wornNonArmor.inventory[0].quantity=1;
    wornNonArmor.inventory[0].wornQuantity=1;
    assert(!validateEquipmentStorage(wornNonArmor,loadError));
    auto highElfArmor=testCharacter("Ethereal Armiger","high_elf","warrior");
    InventoryItem highElfCuirass;
    highElfCuirass.id="plate_cuirass"; highElfCuirass.resourcesEach=30; highElfCuirass.encumbranceEach=4;
    highElfCuirass.durability=4; highElfCuirass.enduranceBonus=5; highElfCuirass.quantity=1;
    highElfCuirass.wornQuantity=1;
    highElfArmor.inventory.push_back(highElfCuirass);
    const auto highElfWornJson=toJson(highElfArmor);
    const auto& highElfArmorAvailability=highElfWornJson["inventory"][0]["racial_availability"];
    assert(highElfArmorAvailability["wearability_status"].asString()=="scene_and_item_location_dependent");
    assert(highElfArmorAvailability["restriction_id"].asString()=="ethereal_form");
    assert(highElfArmorAvailability["restriction_source_pages"].size()==2 &&
        highElfArmorAvailability["restriction_source_pages"][0].asInt()==21 &&
        highElfArmorAvailability["restriction_source_pages"][1].asInt()==125);
    assert(!highElfArmorAvailability["wearable_in_physical_sphere"].asBool());
    assert(highElfArmorAvailability["physical_interaction_available_in_spheres_other_than_physical"].asBool());
    assert(highElfArmorAvailability["wearable_in_spheres_other_than_physical"].asString()=="depends_on_item_presence_in_that_sphere");
    assert(!highElfArmorAvailability["projection_form_has_equipment"].asBool());
    assert(highElfArmorAvailability["projection_form_source_page"].asInt()==142);
    assert(!highElfArmorAvailability["starting_inventory_accompanies_projection"].asBool());
    assert(highElfArmorAvailability["current_sphere_required_to_resolve"].asBool());
    assert(!highElfArmorAvailability["current_sphere_persisted_by_character_creation"].asBool());
    const auto& highElfArmorEffects=highElfWornJson["equipment_effects"]["high_elf_worn_armor_availability"];
    assert(highElfArmorEffects["status"].asString()=="scene_and_item_location_dependent");
    assert(!highElfArmorEffects["wearable_in_physical_sphere"].asBool() &&
        highElfArmorEffects["physical_interaction_available_in_spheres_other_than_physical"].asBool());
    assert(!highElfArmorEffects["projection_form_has_equipment"].asBool());
    assert(highElfArmorEffects["projection_form_source_page"].asInt()==142);
    assert(!highElfArmorEffects["starting_inventory_accompanies_projection"].asBool());
    assert(toJson(fromJson(highElfWornJson))["inventory"][0]["racial_availability"]==highElfArmorAvailability);
    assert(validateEquipmentStorage(highElfArmor,loadError));
    assert(validateEquipmentStorage(fromJson(highElfWornJson),loadError));
    const auto unbreakable=toJson(warriorWithAbility("Unbreakable","mountain"))["class_features"]["ability_effects"]["tier_one"]["Unbreakable"];
    assert(unbreakable["special_durability_added"].asInt()==1 && unbreakable["preparation_minutes"].asInt()==60);
    assert(unbreakable["special_durability_consumed_first"].asBool());
    const auto fearless=toJson(warriorWithAbility("Fearless","bulwark"))["class_features"]["ability_effects"]["tier_one"]["Fearless"];
    assert(!fearless["flees_when_terrified"].asBool());
    auto cowardlyFearless=warriorWithAbility("Fearless","bulwark");
    cowardlyFearless.traits.push_back({"cowardly",{}});
    const auto cowardlyFearlessJson=toJson(cowardlyFearless);
    const auto& cowardlyFearlessInteraction=cowardlyFearlessJson["trait_class_interactions"]["cowardly_with_warrior_fearless"];
    assert(cowardlyFearlessInteraction["cowardly_bravado_disadvantage_remains"].asBool());
    assert(cowardlyFearlessInteraction["cowardly_flee_when_terrified_is_overridden"].asBool());
    assert(!cowardlyFearlessInteraction["fear_or_panic_immunity_granted"].asBool());
    assert(cowardlyFearlessInteraction["source_pages"].size()==2 &&
        cowardlyFearlessInteraction["source_pages"][0].asInt()==99 &&
        cowardlyFearlessInteraction["source_pages"][1].asInt()==58);
    const auto cowardlyFearlessReload=toJson(fromJson(cowardlyFearlessJson));
    assert(cowardlyFearlessReload["trait_class_interactions"]["cowardly_with_warrior_fearless"]==cowardlyFearlessInteraction);
    auto cowardlyBerserker=testCharacter("Cowardly Hunter","human","berserker");
    cowardlyBerserker.traits.push_back({"cowardly",{}});
    const auto cowardlyBerserkerJson=toJson(cowardlyBerserker);
    const auto& cowardlyUndaunted=cowardlyBerserkerJson["trait_class_interactions"]["cowardly_with_berserker_undaunted"];
    assert(cowardlyUndaunted["cowardly_bravado_disadvantage_remains"].asBool());
    assert(cowardlyUndaunted["cowardly_flee_when_terrified_is_overridden"].asBool());
    assert(cowardlyUndaunted["terror_and_panic_immunity_granted_by_class"].asBool());
    assert(cowardlyUndaunted["source_pages"].size()==2 &&
        cowardlyUndaunted["source_pages"][0].asInt()==99 &&
        cowardlyUndaunted["source_pages"][1].asInt()==70);
    auto sturdy=warriorWithAbility("Sturdy","bulwark");
    sturdy.languages={"Alish","Cathui","Chiona"};
    assert(sturdy.painTolerance==1 && validateRaceCreation(sturdy,warriorError));
    auto alteredSturdy=sturdy; alteredSturdy.painTolerance=0;
    assert(!validateRaceCreation(alteredSturdy,warriorError));
    const auto sturdyEffect=toJson(sturdy)["class_features"]["ability_effects"]["tier_one"]["Sturdy"];
    assert(sturdyEffect["pain_tolerance_bonus"].asInt()==1);
    const auto taunt=toJson(warriorWithAbility("Taunt","commander"))["class_features"]["ability_effects"]["tier_one"]["Taunt"];
    assert(taunt["attacker_hit_roll_advantage"].asBool() && taunt["attacker_damage_roll_advantage"].asBool());
    const auto legionnaire=toJson(warriorWithAbility("Legionnaire","commander"))["class_features"]["ability_effects"]["tier_one"]["Legionnaire"];
    assert(legionnaire["ally_radius_feet"].asInt()==5 && legionnaire["bonus_per_rank"].asInt()==1);
    const auto assassinEffects=toJson(testCharacter("Shade","human","assassin"))["class_features"]["ability_effects"];
    assert(assassinEffects["assassinate"]["trigger"].asString()=="melee_attack_on_unaware_target");
    assert(assassinEffects["assassinate"]["attack_roll"].asString()=="automatic_success");
    assert(assassinEffects["assassinate"]["damage_roll"].asString()=="automatic_success");
    assert(assassinEffects["assassins_art"]["bonus_skill_ranks_per_grant"]["stealth"].asInt()==2);
    assert(assassinEffects["assassins_art"]["grant_levels"].size()==4);
    assert(assassinEffects["light_footed"]["minimum_roll_for_silent_movement"].asInt()==15);
    assert(!assassinEffects["light_footed"]["works_when_check_has_disadvantage"].asBool());
    assert(assassinEffects["fast_reflexes"]["notices_stealth_attack"].asBool());
    assert(assassinEffects["fast_reflexes"]["reaction_roll_disadvantage"].asBool());
    const auto assassinWithAbility=[&](const std::string& ability,const std::string& tenet,int rank=1) {
        auto result=testCharacter("Tier One Assassin","human","assassin");
        result.tenets={tenet};
        assert(applyTierOneAbilitySelection(result,ability,tenet,1,classError));
        result.classAbilitySelections.back().points=rank;
        return result;
    };
    const auto nightStalker=toJson(assassinWithAbility("Night Stalker","ghost"))["class_features"]["ability_effects"]["tier_one"]["Night Stalker"];
    assert(nightStalker["normal_vision_under_moonlight"].asBool() && nightStalker["normal_vision_in_smoke_and_fog"].asBool());
    const auto wind=toJson(assassinWithAbility("Must Have Been the Wind","ghost"))["class_features"]["ability_effects"]["tier_one"]["Must Have Been the Wind"];
    assert(wind["line_of_sight_crossing_feet_per_rank"].asInt()==10 && wind["perception_value_is_irrelevant"].asBool());
    const auto smokeBombs=toJson(assassinWithAbility("Smoke Bombs","wraith"))["class_features"]["ability_effects"]["tier_one"]["Smoke Bombs"];
    assert(smokeBombs["bombs_created"].asInt()==2 && smokeBombs["smoke_radius_feet"].asInt()==15);
    const auto ambush=toJson(assassinWithAbility("Ambush","wraith"))["class_features"]["ability_effects"]["tier_one"]["Ambush"];
    assert(ambush["advantaged_fighting_rolls"].asInt()==1 && ambush["benefit_duration_seconds"].asInt()==10);
    const auto fastRelease=toJson(assassinWithAbility("Fast-Release","viper"))["class_features"]["ability_effects"]["tier_one"]["Fast-Release"];
    assert(fastRelease["draught_effect_timing"].asString()=="immediately_after_application");
    const auto antivenom=toJson(assassinWithAbility("Antivenom","viper"))["class_features"]["ability_effects"]["tier_one"]["Antivenom"];
    assert(antivenom["derived_check_target"].asInt()==20 && antivenom["target_reduction_per_additional_rank"].asInt()==5);
    const auto charge=toJson(assassinWithAbility("Explosive Charge","spider"))["class_features"]["ability_effects"]["tier_one"]["Explosive Charge"];
    assert(charge["preparation_minutes"].asInt()==30 && charge["blast_radius_feet"].asInt()==10);
    assert(charge["endurance_damage_value"].asInt()==25 && charge["detonation_methods"].size()==3);
    const auto trapAwareness=toJson(assassinWithAbility("Trap Awareness","spider"))["class_features"]["ability_effects"]["tier_one"]["Trap Awareness"];
    assert(trapAwareness["perception_fraction_numerator"].asInt()==1 && trapAwareness["perception_fraction_denominator"].asInt()==3);
    assert(trapAwareness["perception_attribute"].asString()=="focus" && trapAwareness["perception_attribute_value"].asInt()==3);
    assert(trapAwareness["speed_roll_bonus"].asInt()==1 && trapAwareness["rounding"].asString()=="down");
    auto trapAwarenessFocusFour=assassinWithAbility("Trap Awareness","spider",1);
    trapAwarenessFocusFour.attributes[static_cast<std::size_t>(Attribute::Focus)]=4;
    auto trapAwarenessFocusFourJson=toJson(trapAwarenessFocusFour)["class_features"]["ability_effects"]["tier_one"]["Trap Awareness"];
    assert(trapAwarenessFocusFourJson["perception_attribute_value"].asInt()==4 && trapAwarenessFocusFourJson["speed_roll_bonus"].asInt()==1);
    auto trapAwarenessRankTwo=toJson(assassinWithAbility("Trap Awareness","spider",2))["class_features"]["ability_effects"]["tier_one"]["Trap Awareness"];
    auto trapAwarenessRankThree=toJson(assassinWithAbility("Trap Awareness","spider",3))["class_features"]["ability_effects"]["tier_one"]["Trap Awareness"];
    assert(trapAwarenessRankTwo["speed_roll_bonus"].asInt()==2 && trapAwarenessRankThree["speed_roll_bonus"].asInt()==3);
    const auto serrated=toJson(assassinWithAbility("Serrated Blades","falcon"))["class_features"]["ability_effects"]["tier_one"]["Serrated Blades"];
    assert(serrated["major_wounds_inflicted_cause_severe_bleeding"].asBool());
    const auto slippery=toJson(assassinWithAbility("Slippery","falcon"))["class_features"]["ability_effects"]["tier_one"]["Slippery"];
    assert(slippery["bonus_per_rank_per_threat_targeting_when_surrounded"].asInt()==1);
    const auto monkEffects=toJson(testCharacter("Stillwater","human","monk"))["class_features"]["ability_effects"];
    assert(monkEffects["ki"]["defensive_stance_is_reaction"].asBool());
    assert(monkEffects["ki"]["defensive_stance_prevents_physical_damage"].asBool());
    assert(monkEffects["ki"]["defensive_stance_prevents_status_effects"].asBool());
    assert(monkEffects["ki"]["defensive_stance_cost_minor_fatigue"].asInt()==1);
    assert(monkEffects["ki"]["ignore_pain_cost_minor_fatigue"].asInt()==1);
    assert(monkEffects["meditate"]["interval_minutes"].asInt()==10);
    assert(monkEffects["brass_knuckles"]["can_parry_weapon_attacks_while_unarmed"].asBool());
    assert(monkEffects["mighty_leap"]["jump_height_feet"].asInt()==30);
    assert(monkEffects["mighty_leap"]["horizontal_jump_distance_feet"].asInt()==60);
    auto monkWithAbility=[](const std::string& name,const std::string& tenet,int rank=1,const std::string& race="human") {
        auto character=testCharacter("Disciple",race,"monk");
        character.classAbilitySelections.push_back({name,tenet,1,rank});
        return character;
    };
    const auto misdirection=toJson(monkWithAbility("Misdirection","martial_artist"))["class_features"]["ability_effects"]["tier_one"]["Misdirection"];
    assert(misdirection["on_counterattack_can_redirect_attack_to_another_target"].asBool());
    assert(misdirection["source_page"].asInt()==86);
    assert(!misdirection["requires_ki"].asBool() && misdirection["usable"].asBool());
    const auto windfist=toJson(monkWithAbility("Windfist","martial_artist",3))["class_features"]["ability_effects"]["tier_one"]["Windfist"];
    assert(windfist["source_page"].asInt()==86);
    assert(windfist["additional_unarmed_attacks_after_success"].asInt()==3 && windfist["requires_both_hands_empty"].asBool());
    const auto metabolic=toJson(monkWithAbility("Metabolic Control","iron_body"))["class_features"]["ability_effects"]["tier_one"]["Metabolic Control"];
    assert(metabolic["source_page"].asInt()==86);
    assert(metabolic["rations_days_per_week"].asInt()==1 && metabolic["can_hold_breath_hours"].asInt()==4);
    const auto secondWind=toJson(monkWithAbility("Second Wind","iron_body",2))["class_features"]["ability_effects"]["tier_one"]["Second Wind"];
    assert(secondWind["source_page"].asInt()==86);
    assert(secondWind["uses_per_day"].asInt()==1 && secondWind["fatigue_recovered_per_use"].asInt()==2);
    const auto spiritWave=toJson(monkWithAbility("Spirit Wave","surging_will"))["class_features"]["ability_effects"]["tier_one"]["Spirit Wave"];
    assert(spiritWave["source_page"].asInt()==87);
    assert(spiritWave["object_manipulation_range_feet"].asInt()==50 && spiritWave["force_blast_force_pounds_formula"].asString()=="Will roll * 20");
    assert(spiritWave["requires_ki"].asBool());
    const auto awareness=toJson(monkWithAbility("Expanded Awareness","surging_will",3))["class_features"]["ability_effects"]["tier_one"]["Expanded Awareness"];
    assert(awareness["source_page"].asInt()==87);
    assert(awareness["sensing_radius_feet"].asInt()==30 && awareness["senses_in_all_directions"].asBool());
    const auto drunkenFist=toJson(monkWithAbility("Drunken Fist","brewmaster"))["class_features"]["ability_effects"]["tier_one"]["Drunken Fist"];
    assert(drunkenFist["source_page"].asInt()==88);
    assert(drunkenFist["while_drunk_attribute_bonuses"]["strength"].asInt()==1 && drunkenFist["while_drunk_attribute_bonuses"]["will"].asInt()==1);
    const auto dullPain=toJson(monkWithAbility("Dull Pain","brewmaster",2))["class_features"]["ability_effects"]["tier_one"]["Dull Pain"];
    assert(dullPain["source_page"].asInt()==88);
    assert(dullPain["while_drunk_pain_tolerance_bonus"].asInt()==2);
    const auto enlightenment=toJson(monkWithAbility("Enlightenment","third_eye"))["class_features"]["ability_effects"]["tier_one"]["Enlightenment"];
    assert(enlightenment["source_page"].asInt()==88);
    assert(enlightenment["while_meditating_can_project_psyche_to"].size()==2);
    const auto imposingRage=toJson(monkWithAbility("Imposing Rage","third_eye",3))["class_features"]["ability_effects"]["tier_one"]["Imposing Rage"];
    assert(imposingRage["source_page"].asInt()==88);
    assert(imposingRage["bravado_target"].asInt()==20 && imposingRage["user_suffers_minor_fatigue"].asBool());
    assert(imposingRage["requires_ki"].asBool());
    for (const auto& race : {"high_elf","golem","atlantean"}) {
        const auto restrictedMonk=testCharacter("Ki restricted",std::string(race),"monk");
        const auto monkJson=toJson(restrictedMonk);
        const auto& access=monkJson["class_features"]["resource_access"];
        assert(access["resource"].asString()=="ki");
        assert(!access["usable"].asBool());
        assert(access["source_page"].asInt()==84);
        assert(access["core_ability_source_page"].asInt()==85);
        assert(monkJson["class_features"]["ability_effects"]["ki"]["usable"].asBool()==false);
        assert(monkJson["class_features"]["ability_effects"]["ki"]["restriction_source_page"].asInt()==84);
        assert(access["restricted_features"].size()==2);
        assert(access["non_ki_starting_abilities"].size()==3);
        const auto monkReload=fromJson(monkJson);
        assert(toJson(monkReload)["class_features"]["resource_access"]==access);

        const auto unavailableSpiritWave=toJson(monkWithAbility("Spirit Wave","surging_will",1,race));
        const auto& spiritWaveEffect=unavailableSpiritWave["class_features"]["ability_effects"]["tier_one"]["Spirit Wave"];
        assert(spiritWaveEffect["requires_ki"].asBool());
        assert(!spiritWaveEffect["usable"].asBool());
        assert(spiritWaveEffect["blocked_by_racial_resource_access"].asBool());
        assert(spiritWaveEffect["restriction_source_page"].asInt()==84);
        const auto spiritWaveReload=toJson(fromJson(unavailableSpiritWave));
        assert(spiritWaveReload["class_features"]["ability_effects"]["tier_one"]["Spirit Wave"]==spiritWaveEffect);

        const auto availableMisdirection=toJson(monkWithAbility("Misdirection","martial_artist",1,race));
        const auto& misdirectionEffect=availableMisdirection["class_features"]["ability_effects"]["tier_one"]["Misdirection"];
        assert(!misdirectionEffect["requires_ki"].asBool() && misdirectionEffect["usable"].asBool());
        const auto misdirectionReload=toJson(fromJson(availableMisdirection));
        assert(misdirectionReload["class_features"]["ability_effects"]["tier_one"]["Misdirection"]==misdirectionEffect);
    }
    const auto humanMonkAccess=toJson(testCharacter("Ordinary monk","human","monk"))["class_features"]["resource_access"];
    assert(humanMonkAccess["usable"].asBool() && humanMonkAccess["resource"].asString()=="ki" && humanMonkAccess["source_page"].asInt()==84);
    for (const auto& [ability,tenet] : {std::pair<std::string,std::string>{"Misdirection","martial_artist"},{"Windfist","martial_artist"}}) {
        const auto highElfPhysicalMonk=toJson(monkWithAbility(ability,tenet,1,"high_elf"));
        const auto& effect=highElfPhysicalMonk["class_features"]["ability_effects"]["tier_one"][ability];
        const auto& interaction=highElfPhysicalMonk["class_features"]["race_interactions"]["high_elf_monk"];
        assert(effect["requires_ki"].asBool()==false && effect["usable"].asBool());
        assert(interaction["class_selection_prohibited_by_rules"].asBool()==false);
        assert(interaction["selected_tier_one_ability"].asString()==ability);
        assert(interaction["selected_ability_requires_physical_interaction"].asBool());
        assert(interaction["selected_ability_is_ki_dependent"].asBool()==false);
        assert(interaction["physical_sphere_direct_interaction_available"].asBool()==false);
        assert(interaction["selected_ability_usable_in_physical_sphere"].asBool()==false);
        assert(interaction["metaphysical_projection_removes_ethereal_form_in_other_spheres"].asBool());
        assert(interaction["other_sphere_or_projection_use_status"].asString()=="requires_target_in_same_nonphysical_sphere");
        assert(interaction["source_pages"].size()==2 && interaction["source_pages"][0].asInt()==21 && interaction["source_pages"][1].asInt()==86);
        assert(toJson(fromJson(highElfPhysicalMonk))["class_features"]["race_interactions"]["high_elf_monk"]==interaction);
    }
    const auto usableSpiritWave=toJson(monkWithAbility("Spirit Wave","surging_will"))["class_features"]["ability_effects"]["tier_one"]["Spirit Wave"];
    assert(usableSpiritWave["requires_ki"].asBool() && usableSpiritWave["usable"].asBool());
    for (const auto& race : {"pale_elf","atlantean"}) {
        const auto restrictedMagus=testCharacter("Uri restricted",race,"magus");
        const auto magusJson=toJson(restrictedMagus);
        const auto& access=magusJson["class_features"]["resource_access"];
        assert(access["resource"].asString()=="uri");
        assert(!access["usable"].asBool());
        assert(access["source_page"].asInt()==(std::string(race)=="pale_elf"?19:34));
        assert(access["restriction_id"].asString()==(std::string(race)=="pale_elf"?"severed_connection":"robotic"));
        assert(!magusJson["thaumaturgy"]["cantrip_rules"]["can_be_recited"].asBool());
        assert(magusJson["thaumaturgy"]["cantrip_rules"]["blocked_by_racial_rule"].asBool());
        assert(toJson(fromJson(magusJson))["class_features"]["resource_access"]==access);
    }
    assert(c.uri == 0 && c.uriThresholdModifier == 1);
    std::string raceError;
    auto humanUri=c;
    assert(recordUriExpenditure(humanUri,5,raceError));
    assert(humanUri.fatigue==0 && humanUri.uriSpentTowardFatigue==5);
    assert(recordUriExpenditure(humanUri,1,raceError));
    assert(humanUri.fatigue==1 && humanUri.uriSpentTowardFatigue==0);
    const auto uriRestored=fromJson(toJson(humanUri));
    assert(uriRestored.fatigue==1 && uriRestored.uriSpentTowardFatigue==0);
    auto highElfUri=testCharacter("Scholar","high_elf","magus");
    assert(recordUriExpenditure(highElfUri,14,raceError));
    assert(highElfUri.fatigue==2 && highElfUri.uriSpentTowardFatigue==0);
    auto dwarfUri=testCharacter("Delver","dwarf","warrior");
    assert(recordUriExpenditure(dwarfUri,3,raceError));
    assert(dwarfUri.fatigue==0 && dwarfUri.uriSpentTowardFatigue==3);
    assert(recordUriExpenditure(dwarfUri,1,raceError));
    assert(dwarfUri.fatigue==1 && dwarfUri.uriSpentTowardFatigue==0);
    auto atlanteanUri=testCharacter("Unit","atlantean","warrior");
    assert(!recordUriExpenditure(atlanteanUri,1,raceError));
    assert(atlanteanUri.fatigue==0 && atlanteanUri.uriSpentTowardFatigue==0);
    assert(!recordUriExpenditure(humanUri,0,raceError));
    std::string equipmentError;
    Character corePurchasedGear=testCharacter("Core purchaser","human","warrior");
    assert(purchaseStartingEquipment(corePurchasedGear,"sword",1,"standard",equipmentError));
    assert(corePurchasedGear.resources==475 && corePurchasedGear.inventory.size()==1);
    assert(corePurchasedGear.inventory.front().resourcesEach==25 && corePurchasedGear.inventory.front().encumbranceEach==2);
    assert(recalculateEquipmentEncumbrance(corePurchasedGear,equipmentError));
    assert(validateEquipmentAllocation(corePurchasedGear,equipmentError));
    const auto corePurchasedReload=fromJson(toJson(corePurchasedGear));
    assert(corePurchasedReload.inventory.front().id=="sword" && corePurchasedReload.resources==475);
    assert(validateEquipmentAllocation(corePurchasedReload,equipmentError));

    const auto unchangedAfterRejectedPurchase=[](const Character& before,const Character& after) {
        return before.resources==after.resources && before.inventory.size()==after.inventory.size();
    };
    Character rejectedPurchase=testCharacter("Core purchaser","human","warrior");
    const auto rejectedPurchaseBefore=rejectedPurchase;
    assert(!purchaseStartingEquipment(rejectedPurchase,"dwarven_flintlock_rifle",1,"standard",equipmentError));
    assert(unchangedAfterRejectedPurchase(rejectedPurchaseBefore,rejectedPurchase));
    assert(!purchaseStartingEquipment(rejectedPurchase,"sword",1,"adamantine",equipmentError));
    assert(unchangedAfterRejectedPurchase(rejectedPurchaseBefore,rejectedPurchase));
    assert(!purchaseStartingEquipment(rejectedPurchase,"maul",std::numeric_limits<int>::max(),"standard",equipmentError));
    assert(unchangedAfterRejectedPurchase(rejectedPurchaseBefore,rejectedPurchase));
    assert(!purchaseStartingEquipment(rejectedPurchase,"mundane_source",1,"standard",equipmentError));
    assert(unchangedAfterRejectedPurchase(rejectedPurchaseBefore,rejectedPurchase));

    Character livingMetalPurchase=testCharacter("Atlantean purchaser","atlantean","warrior");
    assert(purchaseStartingEquipment(livingMetalPurchase,"maul",1,"living_metal",equipmentError,EquipmentPhase::Adventure));
    assert(livingMetalPurchase.resources==400 && livingMetalPurchase.inventory.front().material=="living_metal");
    assert(recalculateEquipmentEncumbrance(livingMetalPurchase,equipmentError));
    assert(validateEquipmentAllocation(livingMetalPurchase,equipmentError,EquipmentPhase::Adventure));
    Character adamantinePurchase=testCharacter("Dwarven purchaser","dwarf","warrior");
    assert(purchaseStartingEquipment(adamantinePurchase,"sword",1,"adamantine",equipmentError,EquipmentPhase::Adventure));
    assert(adamantinePurchase.resources==425 && adamantinePurchase.inventory.front().material=="adamantine");
    assert(recalculateEquipmentEncumbrance(adamantinePurchase,equipmentError));
    assert(validateEquipmentAllocation(adamantinePurchase,equipmentError,EquipmentPhase::Adventure));

    Character sourcePurchase=testCharacter("Source purchaser","human","warrior");
    assert(!purchaseMundaneSource(sourcePurchase,"coal",5,equipmentError));
    assert(purchaseMundaneSource(sourcePurchase,"coal",5,equipmentError,EquipmentPhase::Adventure));
    assert(sourcePurchase.resources==425 && sourcePurchase.inventory.size()==1);
    assert(sourcePurchase.inventory.front().resourcesEach==75 && sourcePurchase.inventory.front().encumbranceEach==3);
    assert(sourcePurchase.inventory.front().sourceAspect=="fire" && sourcePurchase.inventory.front().sourceTalents==5);
    assert(recalculateEquipmentEncumbrance(sourcePurchase,equipmentError));
    assert(sourcePurchase.totalEncumbrance==3);
    assert(calculateExactEncumbranceSubunits(sourcePurchase)==2100);
    assert(!validateEquipmentAllocation(sourcePurchase,equipmentError));
    assert(validateEquipmentAllocation(sourcePurchase,equipmentError,EquipmentPhase::Adventure));
    const auto sourcePurchaseReload=fromJson(toJson(sourcePurchase));
    assert(sourcePurchaseReload.inventory.front().sourceTalents==5 && validateEquipmentAllocation(sourcePurchaseReload,equipmentError,EquipmentPhase::Adventure));
    const auto sourcePurchaseJson=toJson(sourcePurchaseReload);
    assert(sourcePurchaseJson["inventory"][0]["exact_encumbrance_per_unit"]["numerator"].asInt()==5);
    assert(sourcePurchaseJson["inventory"][0]["exact_encumbrance_per_unit"]["denominator"].asInt()==2);
    assert(sourcePurchaseJson["inventory"][0]["encumbrance_each_is_ceiling_summary"].asBool());
    assert(sourcePurchaseJson["total_encumbrance_exact"]["numerator"].asInt64()==2100);
    assert(sourcePurchaseJson["total_encumbrance_exact"]["denominator"].asInt()==EncumbranceSubunitsPerEp);
    Character exactPocketLoad=testCharacter("Fractional Source carrier","human","warrior");
    assert(purchaseMundaneSource(exactPocketLoad,"coal",3,equipmentError,EquipmentPhase::Adventure)); // 1.5 EP
    assert(purchaseMundaneSource(exactPocketLoad,"coal",1,equipmentError,EquipmentPhase::Adventure)); // 0.5 EP
    assert(purchaseStartingEquipment(exactPocketLoad,"fletchers_tools",1,"standard",equipmentError,EquipmentPhase::Adventure)); // 1 EP
    assert(recalculateEquipmentEncumbrance(exactPocketLoad,equipmentError));
    assert(calculateExactEncumbranceSubunits(exactPocketLoad)==3*EncumbranceSubunitsPerEp);
    assert(exactPocketLoad.totalEncumbrance==3);
    assert(validateEquipmentStorage(exactPocketLoad,equipmentError));
    const auto exactPocketReload=fromJson(toJson(exactPocketLoad));
    assert(calculateExactEncumbranceSubunits(exactPocketReload)==3*EncumbranceSubunitsPerEp);
    assert(validateEquipmentAllocation(exactPocketReload,equipmentError,EquipmentPhase::Adventure));
    assert(purchaseMundaneSource(exactPocketLoad,"coal",1,equipmentError,EquipmentPhase::Adventure)); // +0.5 EP is over the pocket boundary
    assert(!validateEquipmentStorage(exactPocketLoad,equipmentError));
    Character rejectedSourcePurchase=testCharacter("Source purchaser","human","warrior");
    const auto rejectedSourceBefore=rejectedSourcePurchase;
    assert(!purchaseMundaneSource(rejectedSourcePurchase,"not_a_source",1,equipmentError,EquipmentPhase::Adventure));
    assert(unchangedAfterRejectedPurchase(rejectedSourceBefore,rejectedSourcePurchase));
    assert(!purchaseMundaneSource(rejectedSourcePurchase,"coal",34,equipmentError,EquipmentPhase::Adventure));
    assert(unchangedAfterRejectedPurchase(rejectedSourceBefore,rejectedSourcePurchase));

    Character validGear=testCharacter("Carrier","human","warrior");
    const auto dagger=std::find_if(equipmentDefinitions().begin(),equipmentDefinitions().end(),[](const auto& item){return item.id=="dagger";});
    const auto maul=std::find_if(equipmentDefinitions().begin(),equipmentDefinitions().end(),[](const auto& item){return item.id=="maul";});
    assert(dagger!=equipmentDefinitions().end());
    assert(maul!=equipmentDefinitions().end());
    validGear.inventory.push_back({dagger->id,1,dagger->resources,dagger->encumbrance,dagger->durability,dagger->enduranceBonus,dagger->minorWoundResistance,"standard"});
    validGear.resources-=dagger->resources;
    validGear.totalEncumbrance=dagger->encumbrance;
    assert(validateEquipmentAllocation(validGear,equipmentError));
    validGear.totalEncumbrance++;
    assert(!validateEquipmentAllocation(validGear,equipmentError));
    Character overloadedGear=testCharacter("Carrier","human","warrior");
    const int overLimit=5+overloadedGear.attributes[static_cast<std::size_t>(Attribute::Strength)]+overloadedGear.encumbranceBonus+1;
    overloadedGear.inventory.push_back({dagger->id,overLimit,dagger->resources,dagger->encumbrance,dagger->durability,dagger->enduranceBonus,dagger->minorWoundResistance,"standard"});
    overloadedGear.resources-=overLimit*dagger->resources;
    overloadedGear.totalEncumbrance=overLimit*dagger->encumbrance;
    assert(validateEquipmentAllocation(overloadedGear,equipmentError));
    const auto overloadedJson=toJson(overloadedGear);
    const auto& carryRules=overloadedJson["equipment_effects"]["carrying_capacity"];
    assert(carryRules["no_penalty_limit_ep"].asInt()==overLimit-1);
    assert(carryRules["current_load_exceeds_no_penalty_limit"].asBool());
    assert(carryRules["physical_skill_rolls_disadvantaged_by_overload"].asBool());
    assert(!carryRules["overload_is_creation_legality_violation"].asBool());
    assert(carryRules["overload_consequence_source_page"].asInt()==121);
    assert(carryRules["over_limit_amount_exact"]["numerator"].asInt64()==EncumbranceSubunitsPerEp);
    auto rifle=std::find_if(equipmentDefinitions().begin(),equipmentDefinitions().end(),[](const auto& x){return x.id=="dwarven_flintlock_rifle";});
    Character illegalGear=testCharacter("Carrier","human","warrior");
    illegalGear.inventory.push_back({rifle->id,1,rifle->resources,rifle->encumbrance,rifle->durability,rifle->enduranceBonus,rifle->minorWoundResistance,"standard"});
    illegalGear.resources-=rifle->resources;
    illegalGear.totalEncumbrance=rifle->encumbrance;
    assert(!validateEquipmentAllocation(illegalGear,equipmentError));
    Character premiumGear=testCharacter("Machine","atlantean","warrior");
    premiumGear.inventory.push_back({maul->id,1,maul->resources*2,maul->encumbrance,maul->durability,maul->enduranceBonus,maul->minorWoundResistance,"living_metal"});
    premiumGear.resources-=maul->resources*2;
    premiumGear.totalEncumbrance=maul->encumbrance;
    assert(validateEquipmentAllocation(premiumGear,equipmentError,EquipmentPhase::Adventure));
    assert(toJson(premiumGear)["inventory"][0]["material_effects"]["living_metal"]["damage_bonus"].asInt()==2);
    Character livingArmor=testCharacter("Armored","atlantean","warrior");
    livingArmor.inventory.push_back({"plate_cuirass",1,60,4,4,5,0,"living_metal"});
    assert(toJson(livingArmor)["inventory"][0]["material_effects"]["living_metal"]["durability_recovers_on_short_rest"].asBool());
    Character adamantineGear=testCharacter("Adamantine","dwarf","warrior");
    adamantineGear.inventory.push_back({"sword",1,75,2,0,0,0,"adamantine"});
    assert(toJson(adamantineGear)["inventory"][0]["material_effects"]["adamantine"]["immune_to_attack_properties"].size()==3);
    const auto catalogItem=[&](const std::string& id,int quantity,const std::string& storage="person") {
        const auto definition=std::find_if(equipmentDefinitions().begin(),equipmentDefinitions().end(),[&](const auto& item){return item.id==id;});
        assert(definition!=equipmentDefinitions().end());
        InventoryItem owned{definition->id,quantity,definition->resources,definition->encumbrance,definition->durability,definition->enduranceBonus,definition->minorWoundResistance,"standard",storage};
        if (definition->category=="armor" && storage=="person") owned.wornQuantity=quantity;
        return owned;
    };
    Character tiedArmor=testCharacter("Tied armor","human","warrior");
    assert(purchaseStartingEquipment(tiedArmor,"plate_faulds",1,"standard",equipmentError));
    assert(purchaseStartingEquipment(tiedArmor,"lamellar_faulds",1,"standard",equipmentError));
    for (auto& armorItem : tiedArmor.inventory) armorItem.wornQuantity=armorItem.quantity;
    assert(recalculateEquipmentEncumbrance(tiedArmor,equipmentError));
    assert(validateEquipmentAllocation(tiedArmor,equipmentError));
    const auto tiedArmorJson=toJson(tiedArmor);
    const auto tiedWaist=tiedArmorJson["equipment_effects"]["effective_armor"]["waist"];
    assert(tiedWaist["item_id"].asString()=="lamellar_faulds");
    assert(tiedWaist["highest_durability_candidates"].size()==2);
    assert(tiedWaist["highest_durability_candidates"][0]["item_id"].asString()=="lamellar_faulds");
    assert(tiedWaist["highest_durability_candidates"][1]["item_id"].asString()=="plate_faulds");
    auto reversedTiedArmor=tiedArmor;
    std::reverse(reversedTiedArmor.inventory.begin(),reversedTiedArmor.inventory.end());
    const auto reversedTiedWaist=toJson(reversedTiedArmor)["equipment_effects"]["effective_armor"]["waist"];
    assert(reversedTiedWaist==tiedWaist);
    const auto tiedArmorReload=fromJson(tiedArmorJson);
    assert(validateEquipmentAllocation(tiedArmorReload,equipmentError));
    assert(toJson(tiedArmorReload)["equipment_effects"]["effective_armor"]["waist"]==tiedWaist);

    Character complete=testCharacter("Complete","human","warrior");
    complete.tenets={"slayer","tower","mountain"};
    complete.abilities.push_back("Pommel Strike");
    complete.classAbilitySelections.push_back({"Pommel Strike","slayer",1,1});
    complete.traits={{"attractive",{}},{"legendary",{}},{"noble",{}}};
    complete.languages={"Alish","Cathui","Chiona"};
    complete.resources=1000;
    const std::vector<std::pair<std::string,int>> purchasedSkills{{"fighting",3},{"aim",3},{"acrobatics",3},{"climbing",3},{"perception",3},{"animal_handling",3},{"negotiation",3},{"deception",1}};
    for (const auto& [id,ranks] : purchasedSkills) {
        const auto definition=std::find_if(skillDefinitions().begin(),skillDefinitions().end(),[&](const auto& skill){return skill.id==id;});
        auto skill=std::find_if(complete.skills.begin(),complete.skills.end(),[&](const auto& item){return item.id==id&&item.specialization.empty();});
        if (skill==complete.skills.end()) complete.skills.push_back({id,definition->attribute,ranks,0,{}});
        else skill->ranks=ranks;
    }
    std::string completeError;
    assert(validateCharacterCreation(complete,22,completeError));
    auto emptyCharacterName=complete;
    emptyCharacterName.name.clear();
    assert(!validateCharacterCreation(emptyCharacterName,22,completeError));
    auto whitespaceCharacterName=complete;
    whitespaceCharacterName.name=" \t\r\n";
    assert(!validateCharacterCreation(whitespaceCharacterName,22,completeError));
    auto whitespaceCharacterNameJson=toJson(complete);
    whitespaceCharacterNameJson["identity"]["name"]=" \t ";
    bool rejectedWhitespaceCharacterNameReload=false;
    try { (void)fromJsonValidated(whitespaceCharacterNameJson); }
    catch (const std::invalid_argument&) { rejectedWhitespaceCharacterNameReload=true; }
    assert(rejectedWhitespaceCharacterNameReload);
    auto whitespaceTraitDescriptionJson=toJson(complete);
    whitespaceTraitDescriptionJson["traits"][0]["id"]="ally";
    whitespaceTraitDescriptionJson["traits"][0]["details"]["description"]=" \t ";
    bool rejectedWhitespaceTraitReload=false;
    try { (void)fromJsonValidated(whitespaceTraitDescriptionJson); }
    catch (const std::invalid_argument&) { rejectedWhitespaceTraitReload=true; }
    assert(rejectedWhitespaceTraitReload);
    auto variantAttributes=complete;
    variantAttributes.attributes[static_cast<std::size_t>(Attribute::Focus)]+=2;
    variantAttributes.attributes[static_cast<std::size_t>(Attribute::Endurance)]-=2;
    assert(validateRaceCreation(variantAttributes,completeError));
    variantAttributes=complete;
    ++variantAttributes.attributes[static_cast<std::size_t>(Attribute::Focus)];
    ++variantAttributes.attributes[static_cast<std::size_t>(Attribute::Intelligence)];
    --variantAttributes.attributes[static_cast<std::size_t>(Attribute::Endurance)];
    --variantAttributes.attributes[static_cast<std::size_t>(Attribute::Speed)];
    assert(validateRaceCreation(variantAttributes,completeError));
    variantAttributes=complete;
    variantAttributes.attributes[static_cast<std::size_t>(Attribute::Focus)]+=3;
    variantAttributes.attributes[static_cast<std::size_t>(Attribute::Endurance)]-=3;
    assert(!validateRaceCreation(variantAttributes,completeError));
    variantAttributes=complete;
    variantAttributes.attributes[static_cast<std::size_t>(Attribute::Endurance)]=0;
    assert(!validateRaceCreation(variantAttributes,completeError));
    variantAttributes=complete;
    ++variantAttributes.attributes[static_cast<std::size_t>(Attribute::Focus)];
    assert(!validateRaceCreation(variantAttributes,completeError));
    const auto completeRoundTrip=fromJsonValidated(toJson(complete));
    assert(validateCharacterCreation(completeRoundTrip,22,completeError));
    auto completeWithPurchasedGear=completeRoundTrip;
    assert(purchaseStartingEquipment(completeWithPurchasedGear,"sword",1,"standard",completeError));
    assert(recalculateEquipmentEncumbrance(completeWithPurchasedGear,completeError));
    assert(validateCharacterCreation(completeWithPurchasedGear,22,completeError));
    const auto validPurchaseReload=fromJsonValidated(toJson(completeWithPurchasedGear));
    assert(validateCharacterCreation(validPurchaseReload,22,completeError));
    const auto validPurchaseJson=toJson(validPurchaseReload);

    auto forgedPurchaseJson=validPurchaseJson;
    forgedPurchaseJson["inventory"][0]["resources_each"]=1;
    bool rejectedForgedPurchasePrice=false;
    try { (void)fromJsonValidated(forgedPurchaseJson); }
    catch (const std::invalid_argument&) { rejectedForgedPurchasePrice=true; }
    assert(rejectedForgedPurchasePrice);
    forgedPurchaseJson=validPurchaseJson;
    forgedPurchaseJson["inventory"][0]["material"]="adamantine";
    bool rejectedWrongRaceMaterialReload=false;
    try { (void)fromJsonValidated(forgedPurchaseJson); }
    catch (const std::invalid_argument&) { rejectedWrongRaceMaterialReload=true; }
    assert(rejectedWrongRaceMaterialReload);
    forgedPurchaseJson=validPurchaseJson;
    forgedPurchaseJson["inventory"][0]["id"]="dwarven_flintlock_rifle";
    bool rejectedRestrictedRaceItemReload=false;
    try { (void)fromJsonValidated(forgedPurchaseJson); }
    catch (const std::invalid_argument&) { rejectedRestrictedRaceItemReload=true; }
    assert(rejectedRestrictedRaceItemReload);
    forgedPurchaseJson=validPurchaseJson;
    forgedPurchaseJson["inventory"][0]["encumbrance_each"]=0;
    bool rejectedForgedFixedEpReload=false;
    try { (void)fromJsonValidated(forgedPurchaseJson); }
    catch (const std::invalid_argument&) { rejectedForgedFixedEpReload=true; }
    assert(rejectedForgedFixedEpReload);
    forgedPurchaseJson=validPurchaseJson;
    forgedPurchaseJson["inventory"][0]["storage"]="pack";
    bool rejectedUnownedContainerReload=false;
    try { (void)fromJsonValidated(forgedPurchaseJson); }
    catch (const std::invalid_argument&) { rejectedUnownedContainerReload=true; }
    assert(rejectedUnownedContainerReload);

    auto pouchBoundaryComplete=completeRoundTrip;
    assert(purchaseStartingEquipment(pouchBoundaryComplete,"reagent_pouch",1,"standard",completeError));
    assert(purchaseStartingEquipment(pouchBoundaryComplete,"reagents",20,"standard",completeError));
    pouchBoundaryComplete.inventory.back().storage="reagent_pouch";
    assert(recalculateEquipmentEncumbrance(pouchBoundaryComplete,completeError));
    assert(validateCharacterCreation(pouchBoundaryComplete,22,completeError));
    const auto pouchBoundaryReload=fromJsonValidated(toJson(pouchBoundaryComplete));
    assert(validateCharacterCreation(pouchBoundaryReload,22,completeError));
    auto overCapacityPouchComplete=completeRoundTrip;
    assert(purchaseStartingEquipment(overCapacityPouchComplete,"reagent_pouch",1,"standard",completeError));
    assert(purchaseStartingEquipment(overCapacityPouchComplete,"reagents",21,"standard",completeError));
    overCapacityPouchComplete.inventory.back().storage="reagent_pouch";
    assert(!validateEquipmentStorage(overCapacityPouchComplete,completeError));
    overCapacityPouchComplete.totalEncumbrance=2;
    bool rejectedOverCapacityPouchReload=false;
    try { (void)fromJsonValidated(toJson(overCapacityPouchComplete)); }
    catch (const std::invalid_argument&) { rejectedOverCapacityPouchReload=true; }
    assert(rejectedOverCapacityPouchReload);

    auto loosePocketBoundary=completeRoundTrip;
    assert(purchaseStartingEquipment(loosePocketBoundary,"alchemists_tools",1,"standard",completeError));
    assert(purchaseStartingEquipment(loosePocketBoundary,"armorers_tools",1,"standard",completeError));
    assert(recalculateEquipmentEncumbrance(loosePocketBoundary,completeError));
    assert(validateCharacterCreation(loosePocketBoundary,22,completeError));
    assert(loosePocketBoundary.totalEncumbrance==3);
    const auto loosePocketReload=fromJsonValidated(toJson(loosePocketBoundary));
    assert(validateCharacterCreation(loosePocketReload,22,completeError));
    assert(loosePocketReload.totalEncumbrance==3);
    auto overfullLoosePockets=loosePocketBoundary;
    assert(purchaseStartingEquipment(overfullLoosePockets,"tinder_box",1,"standard",completeError));
    assert(!validateEquipmentStorage(overfullLoosePockets,completeError));

    auto armorSpeedBoundary=completeRoundTrip;
    for (const auto* itemId : {"plate_cuirass","mail_hauberk","plate_greaves"}) {
        assert(purchaseStartingEquipment(armorSpeedBoundary,itemId,1,"standard",completeError));
        armorSpeedBoundary.inventory.back().wornQuantity=1;
    }
    assert(recalculateEquipmentEncumbrance(armorSpeedBoundary,completeError));
    assert(armorSpeedBoundary.totalEncumbrance==9);
    assert(!toJson(armorSpeedBoundary)["equipment_effects"]["armor_speed_disadvantage"].asBool());
    assert(toJson(armorSpeedBoundary)["equipment_effects"]["worn_armor_unmodified_encumbrance"].asInt()==9);
    assert(toJson(armorSpeedBoundary)["equipment_effects"]["armor_speed_disadvantage_threshold_ep"].asInt()==10);
    assert(purchaseStartingEquipment(armorSpeedBoundary,"leather_hood",1,"standard",completeError));
    armorSpeedBoundary.inventory.back().wornQuantity=1;
    assert(recalculateEquipmentEncumbrance(armorSpeedBoundary,completeError));
    assert(armorSpeedBoundary.totalEncumbrance==10);
    assert(validateCharacterCreation(armorSpeedBoundary,22,completeError));
    const auto armorSpeedJson=toJson(armorSpeedBoundary);
    assert(armorSpeedJson["equipment_effects"]["armor_encumbrance"].asInt()==10);
    assert(armorSpeedJson["equipment_effects"]["armor_encumbrance_after_abilities"].asInt()==10);
    assert(armorSpeedJson["equipment_effects"]["worn_armor_unmodified_encumbrance"].asInt()==10);
    assert(!armorSpeedJson["equipment_effects"]["conditioning_reduces_worn_armor_encumbrance"].asBool());
    assert(armorSpeedJson["equipment_effects"]["armor_speed_threshold_basis"].asString()=="post_ability_worn_armor_encumbrance_points");
    assert(armorSpeedJson["equipment_effects"]["armor_speed_disadvantage"].asBool());
    const auto armorSpeedReload=fromJsonValidated(armorSpeedJson);
    assert(toJson(armorSpeedReload)["equipment_effects"]["armor_speed_disadvantage"].asBool());
    auto missingWornField=armorSpeedJson;
    missingWornField["inventory"][0].removeMember("worn_quantity");
    bool rejectedMissingWornField=false;
    try { (void)fromJson(missingWornField); }
    catch (const std::invalid_argument&) { rejectedMissingWornField=true; }
    assert(rejectedMissingWornField);
    auto forgedArmorLoad=armorSpeedJson;
    forgedArmorLoad["total_encumbrance"]=9;
    bool rejectedForgedArmorLoad=false;
    try { (void)fromJsonValidated(forgedArmorLoad); }
    catch (const std::invalid_argument&) { rejectedForgedArmorLoad=true; }
    assert(rejectedForgedArmorLoad);

    auto conditionedArmorSpeedBoundary=completeRoundTrip;
    conditionedArmorSpeedBoundary.abilities.erase(std::remove(conditionedArmorSpeedBoundary.abilities.begin(),conditionedArmorSpeedBoundary.abilities.end(),"Pommel Strike"),conditionedArmorSpeedBoundary.abilities.end());
    conditionedArmorSpeedBoundary.classAbilitySelections.clear();
    assert(applyTierOneAbilitySelection(conditionedArmorSpeedBoundary,"Conditioning","mountain",1,completeError));
    const std::vector<std::string> eighteenBaseArmorEp{
        "plate_cuirass","plate_greaves","plate_faulds","full_helm","open_helm",
        "metal_gauntlets","metal_pauldrons","scale_tunic"};
    for (const auto& itemId : eighteenBaseArmorEp) {
        assert(purchaseStartingEquipment(conditionedArmorSpeedBoundary,itemId,1,"standard",completeError));
        conditionedArmorSpeedBoundary.inventory.back().wornQuantity=1;
    }
    assert(recalculateEquipmentEncumbrance(conditionedArmorSpeedBoundary,completeError));
    assert(validateCharacterCreation(conditionedArmorSpeedBoundary,22,completeError));
    const auto conditionedBelowThreshold=toJson(conditionedArmorSpeedBoundary);
    assert(conditionedBelowThreshold["equipment_effects"]["worn_armor_unmodified_encumbrance"].asInt()==18);
    assert(conditionedBelowThreshold["equipment_effects"]["armor_encumbrance_after_abilities"].asInt()==9);
    assert(conditionedBelowThreshold["equipment_effects"]["conditioning_reduces_worn_armor_encumbrance"].asBool());
    assert(!conditionedBelowThreshold["equipment_effects"]["armor_speed_disadvantage"].asBool());
    assert(purchaseStartingEquipment(conditionedArmorSpeedBoundary,"lamellar_cuirass",1,"standard",completeError));
    conditionedArmorSpeedBoundary.inventory.back().wornQuantity=1;
    assert(recalculateEquipmentEncumbrance(conditionedArmorSpeedBoundary,completeError));
    assert(validateCharacterCreation(conditionedArmorSpeedBoundary,22,completeError));
    const auto conditionedAtThreshold=toJson(conditionedArmorSpeedBoundary);
    assert(conditionedAtThreshold["equipment_effects"]["worn_armor_unmodified_encumbrance"].asInt()==20);
    assert(conditionedAtThreshold["equipment_effects"]["armor_encumbrance_after_abilities"].asInt()==10);
    assert(conditionedAtThreshold["equipment_effects"]["armor_speed_disadvantage"].asBool());
    const auto conditionedArmorSpeedReload=fromJsonValidated(conditionedAtThreshold);
    assert(toJson(conditionedArmorSpeedReload)["equipment_effects"]["armor_speed_disadvantage"].asBool());

    auto overLimitComplete=completeRoundTrip;
    assert(purchaseStartingEquipment(overLimitComplete,"sword",1,"standard",completeError));
    const int carryLimit=5+overLimitComplete.attributes[static_cast<std::size_t>(Attribute::Strength)]+overLimitComplete.encumbranceBonus;
    const int daggerQuantity=carryLimit-2+1;
    assert(daggerQuantity>0);
    assert(purchaseStartingEquipment(overLimitComplete,"dagger",daggerQuantity,"standard",completeError));
    assert(recalculateEquipmentEncumbrance(overLimitComplete,completeError));
    assert(overLimitComplete.totalEncumbrance==carryLimit+1);
    assert(validateCharacterCreation(overLimitComplete,22,completeError));
    const auto overLimitCompleteJson=toJson(overLimitComplete);
    assert(overLimitCompleteJson["equipment_effects"]["carrying_capacity"]["physical_skill_rolls_disadvantaged_by_overload"].asBool());
    assert(fromJsonValidated(overLimitCompleteJson).totalEncumbrance==carryLimit+1);

    // Imago Insectoid Strength (+5 EP, p. 43) and Warrior Strong Back (+3 EP, p. 56)
    // both contribute to the same carrying limit; neither replaces the other.
    Character imagoWarrior=testCharacter("Imago Strongback","imago","warrior");
    imagoWarrior.tenets={"slayer","tower","mountain"};
    assert(applyTierOneAbilitySelection(imagoWarrior,"Pommel Strike","slayer",1,completeError));
    imagoWarrior.traits={{"attractive",{}},{"legendary",{}},{"noble",{}}};
    imagoWarrior.resources=1000;
    const std::vector<std::pair<std::string,int>> imagoWarriorPurchasedSkills{
        {"climbing",5},{"acrobatics",2},{"fighting",5},{"aim",5},
        {"animal_handling",2},{"deception",2},{"negotiation",1}};
    for (const auto& [id,ranks] : imagoWarriorPurchasedSkills) {
        const auto definition=std::find_if(skillDefinitions().begin(),skillDefinitions().end(),[&](const auto& skill){return skill.id==id;});
        auto skill=std::find_if(imagoWarrior.skills.begin(),imagoWarrior.skills.end(),[&](const auto& item){return item.id==id&&item.specialization.empty();});
        if (skill==imagoWarrior.skills.end()) imagoWarrior.skills.push_back({id,definition->attribute,ranks,0,{}});
        else skill->ranks=ranks;
    }
    assert(imagoWarrior.encumbranceBonus==8);
    const int imagoWarriorCarryLimit=5+imagoWarrior.attributes[static_cast<std::size_t>(Attribute::Strength)]+imagoWarrior.encumbranceBonus;
    assert(imagoWarriorCarryLimit==18);
    assert(purchaseStartingEquipment(imagoWarrior,"dagger",imagoWarriorCarryLimit,"standard",completeError));
    assert(recalculateEquipmentEncumbrance(imagoWarrior,completeError));
    assert(validateCharacterCreation(imagoWarrior,22,completeError));
    const auto imagoWarriorAtLimit=fromJsonValidated(toJson(imagoWarrior));
    assert(imagoWarriorAtLimit.encumbranceBonus==8 && imagoWarriorAtLimit.totalEncumbrance==imagoWarriorCarryLimit);
    assert(purchaseStartingEquipment(imagoWarrior,"dagger",1,"standard",completeError));
    assert(recalculateEquipmentEncumbrance(imagoWarrior,completeError));
    assert(imagoWarrior.totalEncumbrance==imagoWarriorCarryLimit+1);
    assert(validateCharacterCreation(imagoWarrior,22,completeError));
    const auto imagoOverLimitJson=toJson(imagoWarrior);
    const auto& imagoCarry=imagoOverLimitJson["equipment_effects"]["carrying_capacity"];
    assert(imagoCarry["racial_bonus_ep"].asInt()==5 && imagoCarry["racial_bonus_source_page"].asInt()==43);
    assert(imagoCarry["class_bonus_ep"].asInt()==3 && imagoCarry["no_penalty_limit_ep"].asInt()==18);
    assert(imagoCarry["physical_skill_rolls_disadvantaged_by_overload"].asBool());
    assert(imagoCarry["over_limit_amount_exact"]["numerator"].asInt64()==EncumbranceSubunitsPerEp);
    assert(fromJsonValidated(imagoOverLimitJson).totalEncumbrance==imagoWarriorCarryLimit+1);

    auto nobleWithoutGrant=completeRoundTrip;
    auto nobleTrait=std::find_if(nobleWithoutGrant.traits.begin(),nobleWithoutGrant.traits.end(),[](const auto& trait){return trait.id=="noble";});
    assert(nobleTrait!=nobleWithoutGrant.traits.end());
    nobleTrait->id="vengeful";
    assert(!validateCharacterCreation(nobleWithoutGrant,22,completeError));
    bool rejectedNobleGrantReload=false;
    try { (void)fromJsonValidated(toJson(nobleWithoutGrant)); }
    catch (const std::invalid_argument&) { rejectedNobleGrantReload=true; }
    assert(rejectedNobleGrantReload);
    auto nobleMissingFunds=completeRoundTrip;
    nobleMissingFunds.resources-=500;
    assert(!validateCharacterCreation(nobleMissingFunds,22,completeError));
    bool rejectedMissingNobleFundsReload=false;
    try { (void)fromJsonValidated(toJson(nobleMissingFunds)); }
    catch (const std::invalid_argument&) { rejectedMissingNobleFundsReload=true; }
    assert(rejectedMissingNobleFundsReload);
    auto inflatedBonus=completeRoundTrip;
    auto inflatedFighting=std::find_if(inflatedBonus.skills.begin(),inflatedBonus.skills.end(),[](const auto& skill){return skill.id=="fighting";});
    assert(inflatedFighting!=inflatedBonus.skills.end());
    ++inflatedFighting->bonus;
    assert(!validateCharacterCreation(inflatedBonus,22,completeError));
    bool rejectedInflatedBonusReload=false;
    try { (void)fromJsonValidated(toJson(inflatedBonus)); }
    catch (const std::invalid_argument&) { rejectedInflatedBonusReload=true; }
    assert(rejectedInflatedBonusReload);
    auto missingBonus=completeRoundTrip;
    auto missingFighting=std::find_if(missingBonus.skills.begin(),missingBonus.skills.end(),[](const auto& skill){return skill.id=="fighting";});
    assert(missingFighting!=missingBonus.skills.end());
    --missingFighting->bonus;
    assert(!validateCharacterCreation(missingBonus,22,completeError));
    const auto stackedRangerBonuses=testCharacter("Stacked grants","wood_elf","ranger");
    const auto survivalGrant=std::find_if(stackedRangerBonuses.skills.begin(),stackedRangerBonuses.skills.end(),[](const auto& skill){return skill.id=="survival";});
    const auto beastStudyGrant=std::find_if(stackedRangerBonuses.skills.begin(),stackedRangerBonuses.skills.end(),[](const auto& skill){return skill.id=="creature_study"&&skill.specialization=="beasts";});
    assert(survivalGrant!=stackedRangerBonuses.skills.end() && survivalGrant->bonus==4);
    assert(beastStudyGrant!=stackedRangerBonuses.skills.end() && beastStudyGrant->bonus==11);
    auto stackedWoodElfMagus=testCharacter("Nature Scholar","wood_elf","magus");
    assert(applyClassCreationChoice(stackedWoodElfMagus,"prodigy_specialization","nature",completeError));
    const auto natureStudyGrant=std::find_if(stackedWoodElfMagus.skills.begin(),stackedWoodElfMagus.skills.end(),[](const auto& skill){return skill.id=="thaumetic_study"&&skill.specialization=="nature";});
    assert(natureStudyGrant!=stackedWoodElfMagus.skills.end() && natureStudyGrant->ranks==0 && natureStudyGrant->bonus==6);
    assert(!applyClassCreationChoice(stackedWoodElfMagus,"prodigy_specialization","necromancy",completeError));
    auto validatedHighElfMonk=testCharacter("Ki-limited disciple","high_elf","monk");
    validatedHighElfMonk.tenets={"martial_artist","iron_body","surging_will"};
    validatedHighElfMonk.traits=complete.traits;
    validatedHighElfMonk.resources=complete.resources;
    validatedHighElfMonk.languages={"Chiona"};
    validatedHighElfMonk.racialChoices["thaumetic_study_bonus_school"]="elemental";
    validatedHighElfMonk.skills={
        {"academia",Attribute::Intelligence,9,0,{}},
        {"negotiation",Attribute::Intelligence,9,0,{}},
        {"healing",Attribute::Intelligence,4,0,{}},
        {"thaumetic_study",Attribute::Intelligence,0,10,"elemental"}
    };
    assert(applyTierOneAbilitySelection(validatedHighElfMonk,"Spirit Wave","surging_will",1,completeError));
    if (!validateCharacterCreation(validatedHighElfMonk,22,completeError)) throw std::runtime_error(completeError);
    const auto validatedHighElfMonkReload=fromJsonValidated(toJson(validatedHighElfMonk));
    const auto validatedHighElfSpiritWave=toJson(validatedHighElfMonkReload)["class_features"]["ability_effects"]["tier_one"]["Spirit Wave"];
    assert(validatedHighElfSpiritWave["requires_ki"].asBool() && !validatedHighElfSpiritWave["usable"].asBool());
}
