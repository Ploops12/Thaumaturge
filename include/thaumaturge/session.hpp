#pragma once
#include "thaumaturge/creation.hpp"
#include <climits>

namespace thaumaturge {
using Options = std::vector<std::string>;
enum class Section { Race, Attributes, Class, Skills, Psalms, Equipment, Review };
struct CreationIssue {
    Section section;
    std::string reason;
    bool warning = false;
};
struct Choice {
    Section section;
    std::string key, label;
    Options options;
};
// User selections only. Derived grants, reserved ranks, balances and prices
// are evaluated against the current race/class rather than stacked on edits.
struct CreationPlan {
    Designs designs;
    std::string name, race, profession, identity;
    std::map<std::string, std::string> picks;
    std::array<int, 6> adjustments{};
    std::vector<TraitSelection> traits;
    std::map<std::string, int> ranks, coins;
    std::vector<PsalmDefinition> spells;
    std::optional<PsalmDefinition> bound;
    std::vector<InventoryItem> gear;
    std::string mount, mountName = "Briar", petName = "Ash", beastName = "Scout";
    int commandments = 3;
};
struct EquipmentPreview {
    long long load = 0, pockets = 0;
    int limit = 0;
    std::map<std::string, long long> contents;
    std::map<std::string, int> slots;
    std::string storageError;
    bool overloaded() const {
        return load > limit * EncumbranceSubunitsPerEp;
    }
};
struct CreationBuild {
    Character hero;
    std::vector<Choice> choices;
    std::vector<CreationIssue> issues;
    EquipmentPreview equipment;
    int spent = 0, spellCount = 0;
    bool ready() const;
    Section frontier() const;
};
struct CreationSession {
    CreationPlan plan;
    CreationBuild current;
    CreationSession();
    void commit(CreationPlan next);
    void undo();
    void redo();
    bool canUndo() const {
        return !past.empty();
    }
    bool canRedo() const {
        return !future.empty();
    }

  private:
    std::vector<CreationPlan> past, future;
};
// Clear illegal and inactive choices without making decisions for the player. Incomplete
// creations are editable; only ready() builds can be exported.
CreationBuild evaluate(CreationPlan& plan);
void applyRacialBonus(Character&, const std::string& key, int points);
void learnNomadLanguage(Character&, const std::string& language);
int minimumPsalmSkill(const Character&, const std::string& primary, const Options& additional,
                      const Options& invocation = {});
bool validateTraitChoices(const Character&, std::string& error);
int rankCap(const Character&, const SkillDefinition&);
void distributeRanks(CreationPlan&);
const Options& skillKeys();
std::string schoolOf(const std::string& aspect);
bool usesPocketCapacity(const EquipmentDefinition& item);
long long itemSubunits(const InventoryItem&);
int carryLimit(const Character&);
long long fatigueInterval(const Character&);
EquipmentPreview inspectEquipment(const Character&);
const EquipmentDefinition& equipmentById(const std::string&);
void autoPack(CreationPlan&);
enum class PsalmUse { Class, Bound, Written, Enchant, BuyScroll, Practice, Design, Artifice };
struct PsalmDraft {
    PsalmDefinition spell;
    PsalmUse use = PsalmUse::Class;
    int item = -1, index = -1, charges = 1;
};
struct PsalmPreview {
    PsalmDefinition spell;
    Json::Value breakdown;
    std::string error;
    int ceiling = INT_MAX;
    bool cantrip = false;
};
PsalmPreview previewPsalm(const CreationPlan&, const CreationBuild&, const PsalmDraft&,
                          CreationPlan* result = nullptr);
void suggestPsalms(CreationPlan&);
} // namespace thaumaturge
