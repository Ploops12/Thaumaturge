#pragma once

#include "thaumaturge/character.hpp"
#include <json/json.h>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace thaumaturge {
inline constexpr long long EncumbranceSubunitsPerEp = 840;

// Configure before calling any catalog-backed rules API. The initial setting
// is the build's data directory; changing it after catalog access is rejected.
void setRuleDataDirectory(const std::string& directory);
std::string ruleDataDirectory();

struct SkillDefinition {
    std::string id;
    Attribute attribute;
    bool specializationRequired{false};
    std::vector<std::string> specializations;
    SkillDefinition(std::string skillId, Attribute parent, bool requiresSpecialization = false,
                    std::vector<std::string> validSpecializations = {})
        : id(std::move(skillId)), attribute(parent), specializationRequired(requiresSpecialization),
          specializations(std::move(validSpecializations)) {}
};
enum class SkillRollContext { General, TrackingCreature };
enum class MountRidingCategory { MediumNatural, Exotic };
struct SkillRollBonusDefinition {
    std::string id;
    std::string targetSkill;
    std::vector<std::string> sourceSkills;
    std::string sourceSpecializationMode;
    int bonusPerThreshold{1};
    int sourcePointsPerThreshold{5};
    int sourcePage{0};
    std::string relationship;
    std::string rulebookWording;
    std::optional<SkillRollContext> applicabilityContext;
};
struct SkillRollBonusComponent {
    std::string ruleId;
    std::string targetSkill;
    std::string sourceSkill;
    std::string sourceSpecialization;
    int bonus{0};
    int sourcePage{0};
};
struct LanguageChoice {
    std::string label;
    std::vector<std::string> options;
    int count{0};
};
struct LanguageChoiceDependency {
    std::string dependentChoice;
    std::string prerequisiteChoice;
    int sourcePage{0};
    std::map<std::string, std::vector<std::string>> allowedOptionsByPrerequisite;
};
struct LanguageDefinition {
    std::string id;
    std::string name;
    bool earthly{true};
    bool written{true};
    bool speakable{true};
    std::string rule;
};
struct TraitDefinition {
    std::string id;
    std::string name;
    std::string summary;
    bool requiresVariant{};
    bool repeatable{false};
    int sourcePage{0};
    Json::Value rules{Json::objectValue};
};
struct EquipmentDefinition {
    std::string id;
    std::string name;
    int resources;
    int encumbrance;
    std::string category;
    int durability{0};
    int enduranceBonus{0};
    int minorWoundResistance{0};
    std::string rule;
    std::string raceRestriction;
    std::string classRestriction;
    bool automaticClassGrant{false};
    bool basic{false};
    std::string armorWeight;
    bool livingMetalEligible{false};
    bool adamantineEligible{false};
    int containerCapacityEp{0};
    int containerSlots{0};
    int containerMaxItemEp{0};
    std::string contentsWeightMode{"normal"};
    std::vector<std::string> allowedContents;
    bool requiresMount{false};
    std::vector<std::string> armorCoverage;
    Json::Value weaponRules{Json::objectValue};
    Json::Value ammunitionRules{Json::objectValue};
    Json::Value specialRules{Json::objectValue};
    Json::Value shieldRules{Json::objectValue};
    Json::Value useRules{Json::objectValue};
    Json::Value containerRules{Json::objectValue};
};
struct RacialBonus {
    std::string skill;
    std::string specialization;
    int points;
};
struct RaceDefinition {
    std::string id;
    std::string name;
    std::array<int, 6> attributes;
    std::vector<std::string> languages;
    std::vector<std::string> understoodLanguages;
    std::vector<std::string> speakableLanguages;
    int sourcePage{0};
    int speechRestrictionSourcePage{0};
    std::vector<LanguageChoice> languageChoices;
    std::vector<LanguageChoiceDependency> languageChoiceDependencies;
    bool literate{true};
    bool noUri{false};
    int uriThresholdModifier{0};
    int painTolerance{0};
    int encumbranceBonus{0};
    std::vector<std::string> uncappedSkills;
    std::vector<RacialBonus> bonuses;
    std::vector<RacialFeature> features;
};
struct ClassDefinition {
    std::map<std::string,std::array<std::vector<std::string>,2>> progression;
    std::string id;
    std::string coreAbility;
    std::vector<std::string> startingAbilities;
    std::vector<std::string> tenets;
    std::map<std::string, std::vector<std::string>> tierOneAbilities;
    std::map<std::string, std::map<std::string, int>> tierOneSourcePages;
};
struct ThaumaturgySchool {
    std::string id;
    std::vector<std::string> aspects;
};
struct ThaumaturgyMechanism {
    std::string id;
    int baseUriCost{0};
    int sourcePage{144};
};
struct ThaumaturgyEffect {
    std::string id;
    std::string name;
    int sourcePage{140};
    bool cantripAllowed{true};
    int minimumUriCost{-1};
    std::string costSummary;
    Json::Value structuredRules{Json::objectValue};
};
struct SourceDefinition {
    std::string id;
    std::string name;
    std::string aspect;
    int talentsPerEp{1};
};
struct PotionDefinition {
    std::string id;
    std::string name;
    std::string delivery;
    std::string effect;
};
using StartingEnchantmentSelection = ItemEnchantment;

const Json::Value& gameCatalog();
const std::vector<std::string>& heartfireAspects();
std::vector<std::string> formulaOptions(const Formula&);
Json::Value formulaJson(const Formula&);
Json::Value brewQuote(const Formula&, const BrewOrder&);
std::string artificePsalmRestriction(const std::string& kind, const Json::Value& psalm, bool partial = false);
Json::Value artificeJson(const Character&, const Artifice&);
Json::Value designJson(const Character&);
Designs readDesigns(const Character&,const Json::Value&);
std::vector<std::string> presetOptions(const std::string& group);
std::vector<std::string> companionOptions(const std::string& source, const std::string& habitat = {});
CompanionSelection makeCompanion(const std::string& profile, const std::string& source, const std::string& name,
                                 const std::string& biome = {}, const std::string& habitat = {});
std::string casterSize(const Character&);
std::vector<std::string> effectOptions(const Character&, const PsalmDefinition&, bool cantrip = false);
// For a partial psalm with delivery selected, return legal additions and resulting total Uri.
std::map<std::string, int> availableEffectCosts(const Character&, const PsalmDefinition&, bool cantrip, int ceiling, std::optional<Carrier> stage = {});
PsalmEffect makeEffect(const std::string& id, std::optional<Carrier> carrier = {});
std::optional<Carrier> carrierOf(const PsalmEffect&);
void bindEffect(PsalmEffect&, Carrier);
std::vector<std::string> availableDeliveries(const Character&, const PsalmDefinition&, const std::string& id,
                                            bool cantrip, int replacing = -1);
// Per-use options never reduce the base cost for creation eligibility.
// Each available talent replaces one optional component, most expensive first.
struct PsalmPayment {
    int baseUri{}, uriAfterReductions{}, invocationTalents{}, optionalTalents{}, scionExtensionUnits{};
};
PsalmPayment psalmPayment(const Character&, const PsalmDefinition&, int availableMatchingTalents = 0);
int cantripStudyCeiling(const Character&, const PsalmDefinition&);
std::map<std::string, int> requiredCantripRanks(const Character&);
bool finalizePsalm(const Character&, PsalmDefinition&, bool cantrip, std::string& error);
bool validatePsalm(const Character&, const PsalmDefinition&, bool cantrip, std::string& error);
Json::Value psalmJson(const Character&, const PsalmDefinition&);
PsalmDefinition readPsalm(const Character&, const Json::Value&);
enum class OrcSolarEffect {
    StrengthRoll,
    FocusRoll,
    SpeedRoll,
    RecoverFatigue,
    LightDamage,
    ElectricDamage,
    StandOnUnsupportedSurface,
    ClingToSurface,
    StrengthenObject,
    EruptLiquid
};
struct OrcSolarEffectResult {
    int energySpent{0};
    int rollBonus{0};
    std::string damageType;
    int durationMinutes{0};
    int liquidVolumeCubicFeet{0};
};
const std::vector<RaceDefinition>& raceDefinitions();
const std::vector<LanguageDefinition>& languageDefinitions();
const std::vector<std::string>& linguistLanguageOptions();
const std::vector<ClassDefinition>& classDetails();
const std::vector<std::string>& classDefinitions();
const std::vector<SkillDefinition>& skillDefinitions();
const std::vector<SkillRollBonusDefinition>& skillRollBonusDefinitions();
bool isValidSkillSelection(const std::string& skillId, const std::string& specialization);
struct SkillGrant {
    std::string skill, specialization, source;
    int points;
};
std::vector<SkillGrant> startingSkillGrants(const Character&);
int totalSkillValue(const Character& character, const Skill& skill);
// Returns sourced roll-bonus components (not ranks). Negotiation and Investigation
// return alternatives marked unresolved rather than applying an invented stacking rule.
std::vector<SkillRollBonusComponent>
calculateSkillRollBonuses(const Character& character, const std::string& targetSkill,
                          const std::string& relevantCreatureStudyCategory = {},
                          SkillRollContext rollContext = SkillRollContext::General);
int minimumRidingTotalForConsistentControl(MountRidingCategory category);
const std::vector<TraitDefinition>& traitDefinitions();
const std::vector<EquipmentDefinition>& equipmentDefinitions();
const Json::Value& weaponTagRules();
const std::vector<ThaumaturgySchool>& thaumaturgySchools();
// Rules.pdf pp. 138–139: source-backed Invocation constraints and costs.
const Json::Value& invocationRules();
const std::vector<ThaumaturgyMechanism>& thaumaturgyMechanisms();
const std::vector<ThaumaturgyEffect>& thaumaturgyEffects();
// Rules.pdf p. 142: target-dependent Summon Uri cost, rounded up; returns -1 for nonpositive input.
int summonUriCostForTargetHighestAttribute(int targetHighestAttribute);
const std::vector<std::string>& thaumaturgyAspects();
// Rules.pdf pp. 46, 132: Nymphs may write Nature psalms without literacy.
bool canWritePsalmInSchool(const Character& character, const std::string& school);
// Rules.pdf pp. 47, 132: the same Nymph/Nature exception applies to memorizing psalms.
bool canMemorizePsalmInSchool(const Character& character, const std::string& school);
// Rules.pdf pp. 132–133: validate the character's ordinary prepared-psalm list.
// Scion Inborn Power uses its separate class-specific memorized-psalm rules.
bool validateOrdinaryMemorizedPsalms(const Character& character, std::string& error);
bool applyStartingScrollPsalm(const Character& character, InventoryItem& scroll, MemorizedPsalm psalm,
                              std::string& error);
const std::vector<SourceDefinition>& sourceDefinitions();
const std::vector<PotionDefinition>& potionDefinitions();
bool isClassAllowed(const std::string& race, const std::string& characterClass);
bool validateSkillAllocation(const Character& character, int spent, std::string& error);
bool validateTraits(const Character& character, std::string& error);
enum class EquipmentPhase { Creation, Adventure };
bool canBuyAtCreation(const Character&, const EquipmentDefinition&);
bool validateEquipmentAllocation(const Character& character, std::string& error, EquipmentPhase phase = EquipmentPhase::Creation);
int animalCompanionControlMinimum(const Character& character);
// Reports whether the current Animal Handling total meets the p. 107 command
// capacity; this is behavioral state, not a character-creation legality gate.
bool validateAnimalCompanionControl(const Character& character, std::string& error);
bool purchaseStartingEquipment(Character& character, const std::string& equipmentId, int quantity,
                               const std::string& material, std::string& error, EquipmentPhase phase = EquipmentPhase::Creation);
// Rules.pdf pp. 130, 132: purchase a Source stack at 15 resources per talent.
bool purchaseMundaneSource(Character& character, const std::string& sourceId, int talentCount, std::string& error, EquipmentPhase phase = EquipmentPhase::Creation);
bool applyStartingEnchantment(Character& character, InventoryItem& target,
                              const StartingEnchantmentSelection& selection, std::string& error, EquipmentPhase phase = EquipmentPhase::Creation);
bool validateEquipmentStorage(const Character& character, std::string& error);
bool recalculateEquipmentEncumbrance(Character& character, std::string& error);
// Exact carried-load numerator in EncumbranceSubunitsPerEp units (the common denominator of
// the p. 165 Source talents-per-EP catalog); assumes valid inventory references.
long long calculateExactEncumbranceSubunits(const Character& character);
int selectedClassAbilityPoints(const Character& character, const std::string& ability);
bool validateRaceCreation(const Character& character, std::string& error);
bool validateClassProgression(const Character& character, std::string& error);
bool validateCharacterCreation(const Character& character, int skillPointsSpent, std::string& error);
bool applyTierOneAbilitySelection(Character& character, const std::string& ability, const std::string& tenet,
                                  int points, std::string& error);
bool applyClassCreationChoice(Character& character, const std::string& choice, const std::string& value,
                              std::string& error);
bool applySoulboundSwordPsalm(Character& character, MemorizedPsalm psalm, const std::string& targetItem,
                              std::string& error);
bool applyBerserkerCantrip(Character& character, MemorizedPsalm cantrip, std::string& error);
bool applyRangerCantrip(Character& character, MemorizedPsalm cantrip, std::string& error);
bool recordUriExpenditure(Character& character, int amount, std::string& error);
bool exchangeResourcesForCurrency(Character& character, const std::string& currencyId, int resourcePoints,
                                  std::string& error);
bool absorbOrcSolarEnergy(Character& character, int hours, bool exposedToSunlight, std::string& error);
bool useOrcSolarEnergy(Character& character, OrcSolarEffect effect, OrcSolarEffectResult& result, std::string& error);
std::vector<std::string> purposeOptions(const std::string& skill);
std::vector<std::string> genderOptions(const std::string& race);
Character createCharacter(const std::string& name, const std::string& race, const std::string& characterClass);

} // namespace thaumaturge
