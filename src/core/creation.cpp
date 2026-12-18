#include "thaumaturge/session.hpp"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <filesystem>
#include <json/json.h>
#include <limits>
#include <mutex>
#include <numeric>
#include <set>
#include <stdexcept>

namespace thaumaturge {
namespace {
std::mutex ruleDataMutex;
std::filesystem::path configuredRuleDataDirectory=THAUMATURGE_DEFAULT_DATA_DIR;
bool ruleDataAccessStarted=false;

std::filesystem::path ruleDataFilePath(const std::string& filename) {
    std::lock_guard<std::mutex> lock(ruleDataMutex);
    ruleDataAccessStarted=true;
    return configuredRuleDataDirectory/filename;
}

bool validCurrencyId(const std::string& id) {
    return id == "silver" || id == "gold" || id == "karkorum" || id == "eayu";
}

bool hasNonWhitespaceCharacter(const std::string& value) {
    return std::any_of(value.begin(),value.end(),[](unsigned char ch) {
        return !std::isspace(ch);
    });
}

std::vector<std::string> wildlingBiomeMembers(const std::string& pair) {
    static const std::map<std::string,std::vector<std::string>> members{
        {"forest & jungle",{"forest","jungle"}},
        {"desert & grasslands",{"desert","grasslands"}},
        {"marine & coastal",{"marine","coastal"}},
        {"arctic & tundra",{"arctic","tundra"}},
        {"swamp & marsh",{"swamp","marsh"}},
        {"mountains & caves",{"mountains","caves"}}
    };
    const auto found=members.find(pair);
    return found==members.end()?std::vector<std::string>{}:found->second;
}

bool resolvePsalmSchools(const std::string& primaryAspect, const std::vector<std::string>& additionalAspects,
                         std::vector<const ThaumaturgySchool*>& schools, std::string& error) {
    schools.clear();
    std::set<std::string> seen;
    std::vector<std::string> aspects{primaryAspect};
    aspects.insert(aspects.end(),additionalAspects.begin(),additionalAspects.end());
    if (primaryAspect.empty()) { error="A psalm requires at least one aspect."; return false; }
    for (const auto& aspect : aspects) {
        if (aspect.empty() || !seen.insert(aspect).second) {
            error="Psalm aspects must be non-empty and unique."; return false;
        }
        const auto school=std::find_if(thaumaturgySchools().begin(),thaumaturgySchools().end(),[&](const auto& item) {
            return std::find(item.aspects.begin(),item.aspects.end(),aspect)!=item.aspects.end();
        });
        if (school==thaumaturgySchools().end()) { error="A psalm aspect is not present in the Thaumaturgy catalog: "+aspect; return false; }
        if (std::find(schools.begin(),schools.end(),&*school)==schools.end()) schools.push_back(&*school);
    }
    return true;
}

bool validateInvocationAspectSelection(const std::string& primaryAspect,
                                      const std::vector<std::string>& additionalAspects,
                                      const std::vector<std::string>& invocationAspects,
                                      std::string& error) {
    std::set<std::string> selected{primaryAspect};
    selected.insert(additionalAspects.begin(),additionalAspects.end());
    std::set<std::string> invoked;
    for (const auto& aspect : invocationAspects) {
        if (aspect.empty() || !selected.contains(aspect) || !invoked.insert(aspect).second) {
            error="Invocation aspects must be unique selections among this psalm's aspects (Rules.pdf pp. 138–139).";
            return false;
        }
    }
    return true;
}

const Skill* thaumeStudySkill(const Character& character, const std::string& specialization) {
    const auto skill=std::find_if(character.skills.begin(),character.skills.end(),[&](const auto& item) {
        return item.id=="thaumetic_study" && item.specialization==specialization;
    });
    return skill==character.skills.end()?nullptr:&*skill;
}

std::vector<const Skill*> relevantPsalmStudySkills(const Character& character,
                                                    const std::string& primaryAspect,
                                                    const std::vector<std::string>& additionalAspects,
                                                    const std::vector<std::string>& invocationAspects) {
    std::vector<std::string> aspects{primaryAspect};
    aspects.insert(aspects.end(),additionalAspects.begin(),additionalAspects.end());
    std::map<std::string,std::vector<std::string>> schoolAspects;
    for (const auto& aspect : aspects) {
        const auto school=std::find_if(thaumaturgySchools().begin(),thaumaturgySchools().end(),[&](const auto& item) {
            return std::find(item.aspects.begin(),item.aspects.end(),aspect)!=item.aspects.end();
        });
        if (school!=thaumaturgySchools().end()) schoolAspects[school->id].push_back(aspect);
    }
    std::vector<const Skill*> result;
    for (const auto& [school,schoolUsedAspects] : schoolAspects) {
        const bool allViaInvocation=std::all_of(schoolUsedAspects.begin(),schoolUsedAspects.end(),[&](const auto& aspect) {
            return std::find(invocationAspects.begin(),invocationAspects.end(),aspect)!=invocationAspects.end();
        });
        if (!allViaInvocation) {
            result.push_back(thaumeStudySkill(character,school));
        }
    }
    if (!invocationAspects.empty())
        result.push_back(thaumeStudySkill(character,"invocation"));
    return result;
}

bool validatePsalmSchoolAccess(const Character& character, const std::vector<const ThaumaturgySchool*>& schools,
                               const std::string& primaryAspect, const std::vector<std::string>& additionalAspects,
                               const std::vector<std::string>& invocationAspects, bool forWriting,
                               bool enforceUseSkillCostCeiling, int uriCost, std::string& error) {
    for (const auto* school : schools)
        if (forWriting && !canWritePsalmInSchool(character,school->id)) {
            error="Writing this psalm requires literacy for every aspect school; the Nymph exception applies only to Nature aspects.";
            return false;
        }
    if (forWriting) {
        for (const auto* school : schools) {
            const auto* directSchoolSkill=thaumeStudySkill(character,school->id);
            if (!directSchoolSkill || directSchoolSkill->ranks<1) {
                error="Writing or enchanting a psalm requires at least one invested rank in each aspect's own Thaumetic Study school (Rules.pdf p. 132); Invocation only permits use of other-school aspects (p. 139).";
                return false;
            }
        }
    }
    const auto relevantSkills=relevantPsalmStudySkills(character,primaryAspect,additionalAspects,invocationAspects);
    if (invocationAspects.size()>0) {
        const auto* invocation=thaumeStudySkill(character,"invocation");
        if (!invocation || invocation->ranks<1) {
            error="An Invocation psalm requires at least one invested Thaumetic Study: Invocation rank (Rules.pdf pp. 132, 138–139).";
            return false;
        }
    }
    for (const auto* skill : relevantSkills) {
        if (!skill || skill->ranks<1) {
            error="Writing or enchanting this psalm requires one invested Thaumetic Study rank in each directly studied school or Invocation (Rules.pdf pp. 132, 138–139).";
            return false;
        }
        if (enforceUseSkillCostCeiling && totalSkillValue(character,*skill)<uriCost) {
            error="A psalm's final Uri cost cannot exceed the lowest applicable Thaumetic Study skill, including Invocation when selected.";
            return false;
        }
    }
    return true;
}

// Writing requires an invested rank in each aspect's own school and literacy,
// but p. 132's cost ceiling
// is phrased for the psalm's user. A written scroll may be used without the
// relevant skill (p. 169), so do not apply the writer's skill total as a cost
// ceiling to the recorded psalm.
bool validatePsalmWritingAccess(const Character& character,
                                const std::vector<const ThaumaturgySchool*>& schools,
                                const std::string& primaryAspect,
                                const std::vector<std::string>& additionalAspects,
                                const std::vector<std::string>& invocationAspects,
                                std::string& error) {
    for (const auto* school : schools) {
        if (!canWritePsalmInSchool(character,school->id)) {
            error="Writing this psalm requires literacy for every aspect school; the Nymph exception applies only when all aspects are in Nature.";
            return false;
        }
        const auto* directSchoolSkill=thaumeStudySkill(character,school->id);
        if (!directSchoolSkill || directSchoolSkill->ranks<1) {
            error="Writing a psalm requires at least one invested rank in each aspect's own Thaumetic Study school (Rules.pdf p. 132); Invocation only permits use of other-school aspects (p. 139).";
            return false;
        }
    }
    const auto relevantSkills=relevantPsalmStudySkills(character,primaryAspect,additionalAspects,invocationAspects);
    if (!invocationAspects.empty()) {
        const auto* invocation=thaumeStudySkill(character,"invocation");
        if (!invocation || invocation->ranks<1) {
            error="Writing an Invocation psalm requires an invested Thaumetic Study: Invocation rank (Rules.pdf pp. 132, 138–139).";
            return false;
        }
    }
    for (const auto* skill : relevantSkills)
        if (!skill || skill->ranks<1) {
            error="Writing a psalm requires at least one invested rank in its direct school or Thaumetic Study: Invocation (Rules.pdf pp. 132, 138–139).";
            return false;
        }
    return true;
}

bool validatePsalmUseSkillCost(const Character& character, const std::vector<const ThaumaturgySchool*>& schools,
                               const std::string& primaryAspect, const std::vector<std::string>& additionalAspects,
                               const std::vector<std::string>& invocationAspects, int uriCost, std::string& error) {
    const bool nymphNatureOnly=character.race=="nymph" && schools.size()==1 && schools.front()->id=="nature" && uriCost<=3;
    if (!invocationAspects.empty()) {
        const auto* invocation=thaumeStudySkill(character,"invocation");
        if (!invocation || invocation->ranks<1) {
            error="An Invocation psalm requires an invested Thaumetic Study: Invocation rank (Rules.pdf pp. 132, 138–139).";
            return false;
        }
    }
    const auto relevantSkills=relevantPsalmStudySkills(character,primaryAspect,additionalAspects,invocationAspects);
    for (const auto* skill : relevantSkills) {
        if (nymphNatureOnly && invocationAspects.empty()) continue;
        if (!skill) {
            error="A psalm's Uri cost exceeds a missing relevant Thaumetic Study skill (Rules.pdf pp. 132, 146).";
            return false;
        }
        const int total=totalSkillValue(character,*skill);
        if (uriCost>total) {
            error="A psalm's Uri cost cannot exceed the user's total Thaumetic Study skill in every relevant school, including Invocation when selected (Rules.pdf pp. 132, 138–139, 146).";
            return false;
        }
    }
    return true;
}

bool validatePsalmMemorizationAccess(const Character& character,
                                     const std::vector<const ThaumaturgySchool*>& schools,
                                     std::string& error) {
    for (const auto* school : schools) {
        if (!canMemorizePsalmInSchool(character,school->id)) {
            error="Memorizing this psalm requires literacy in every aspect school, except Nature psalms for Wood Elves (Rules.pdf p. 24) and Nymphs (p. 47).";
            return false;
        }
    }
    return true;
}

long long enchantmentSurcharge(const InventoryItem& item) {
    long long result=0;
    for (const auto& enchantment : item.enchantments)
        result += enchantment.purchaseCost;
    return result;
}

std::vector<RacialBonus> classSkillBonuses(const std::string& characterClass) {
    if (characterClass=="warrior") return {{"fighting","",2},{"aim","",2}};
    if (characterClass=="assassin") return {{"stealth","",2},{"dexterity","",2}};
    if (characterClass=="ranger") return {{"climbing","",2},{"swimming","",2},{"animal_handling","",2},{"survival","",2},{"creature_study","beasts",6}};
    if (characterClass=="prophet") return {{"knowledge_celestial","",3}};
    if (characterClass=="berserker") return {{"creature_study","demons",10},{"creature_study","dragon_kin",10},{"creature_study","thaumar",10}};
    return {};
}

using SkillBonusKey=std::pair<std::string,std::string>;

} // namespace

const std::vector<std::string>& heartfireAspects() {
    for (const auto& school : thaumaturgySchools())
        if (school.id == "elemental")
            return school.aspects;
    throw std::logic_error("Missing Elemental school.");
}

std::vector<SkillGrant> startingSkillGrants(const Character& character) {
    std::vector<SkillGrant> grants;
    const auto race=std::find_if(raceDefinitions().begin(),raceDefinitions().end(),[&](const auto& item){return item.id==character.race;});
    if (race!=raceDefinitions().end()) {
        for (const auto& bonus : race->bonuses) {
            std::string skill=bonus.skill;
            std::string specialization=bonus.specialization;
            if (skill=="choose") {
                const auto choice=character.racialChoices.find("specialized_skill_bonus");
                if (choice==character.racialChoices.end()) continue; // The race validator reports the missing choice.
                skill=choice->second;
                if (const auto dot=skill.find('.');dot!=std::string::npos) {
                    specialization=skill.substr(dot+1);
                    skill.resize(dot);
                }
            } else if (specialization=="choose") {
                const auto choice=character.racialChoices.find("thaumetic_study_bonus_school");
                if (choice==character.racialChoices.end()) continue;
                specialization=choice->second;
            }
            grants.push_back({skill,specialization,character.race,bonus.points});
        }
    }
    for (const auto& bonus : classSkillBonuses(character.characterClass))
        grants.push_back({bonus.skill,bonus.specialization,character.characterClass,bonus.points});

    if (character.characterClass=="magus") {
        const auto choices=character.classChoices.find("prodigy_specialization");
        if (choices!=character.classChoices.end())
            for (const auto& school : choices->second) grants.push_back({"thaumetic_study",school,"prodigy",3});
    }
    if (character.characterClass=="nomad") {
        const auto choices=character.classChoices.find("varied_experience");
        if (choices!=character.classChoices.end()) for (const auto& value : choices->second) {
            std::string skill=value, specialization;
            if (const auto dot=skill.find('.');dot!=std::string::npos) {
                specialization=skill.substr(dot+1);
                skill.resize(dot);
            }
            grants.push_back({skill,specialization,"varied_experience",2});
        }
    }
    return grants;
}

namespace {
bool validateStartingSkillBonuses(const Character& character, std::string& error) {
    std::map<SkillBonusKey,int> expected;
    for(const auto& g:startingSkillGrants(character))expected[{g.skill,g.specialization}]+=g.points;
    for (const auto& skill : character.skills) {
        const auto found=expected.find({skill.id,skill.specialization});
        const int expectedPoints=found==expected.end()?0:found->second;
        if (skill.bonus!=expectedPoints) {
            error="Bonus ranks for "+skill.id+(skill.specialization.empty()?"":"."+skill.specialization)+
                " do not match the selected race, class, and level-1 choices.";
            return false;
        }
    }
    for (const auto& [key,points] : expected) {
        const auto skill=std::find_if(character.skills.begin(),character.skills.end(),[&](const auto& item){return item.id==key.first&&item.specialization==key.second;});
        if (points>0 && skill==character.skills.end()) {
            error="A starting bonus-rank grant is missing for "+key.first+(key.second.empty()?"":"."+key.second)+".";
            return false;
        }
    }
    return true;
}
}

void setRuleDataDirectory(const std::string& directory) {
    if (directory.empty()) throw std::invalid_argument("Rule data directory cannot be empty.");
    std::lock_guard<std::mutex> lock(ruleDataMutex);
    if (ruleDataAccessStarted)
        throw std::logic_error("Rule data directory must be configured before any catalog-backed rules API is used.");
    configuredRuleDataDirectory=std::filesystem::absolute(directory).lexically_normal();
}

std::string ruleDataDirectory() {
    std::lock_guard<std::mutex> lock(ruleDataMutex);
    return configuredRuleDataDirectory.string();
}

const std::vector<RaceDefinition>& raceDefinitions() {
    static const std::vector<RaceDefinition> races = [] {
        const auto path=ruleDataFilePath("races.json");
        std::ifstream input(path);
        if (!input) throw std::runtime_error("Cannot open race data: "+path.string());
        Json::Value root;
        input >> root;
        std::vector<RaceDefinition> loaded;
        for (const auto& item : root["races"]) {
            if (!item["id"].isString() || !item["name"].isString() || !item["attributes"].isArray() || item["attributes"].size()!=6)
                throw std::runtime_error("Invalid race entry in races.json");
            RaceDefinition race;
            race.id=item["id"].asString(); race.name=item["name"].asString();
            race.sourcePage=item.get("source_page",0).asInt();
            if (race.sourcePage<14 || race.sourcePage>53)
                throw std::runtime_error("Race entry requires its printed source page (14–53): " + race.id);
            for (Json::ArrayIndex i=0;i<6;++i) race.attributes[i]=item["attributes"][i].asInt();
            race.literate=item.get("literate",true).asBool();
            race.noUri=item["special_rules"].get("no_uri",false).asBool();
            race.uriThresholdModifier=item["special_rules"].get("uri_threshold_modifier",item["special_rules"].get("extra_uri_before_fatigue",0)).asInt();
            race.painTolerance=item["special_rules"].get("pain_tolerance",0).asInt();
            race.encumbranceBonus=item["special_rules"].get("additional_encumbrance",0).asInt();
            for (const auto& skill : item["special_rules"]["uncapped_skill_ranks"])
                if (skill.isString()) race.uncappedSkills.push_back(skill.asString());
            for (const auto& language : item["languages"]["known"]) race.languages.push_back(language.asString());
            for (const auto& language : item["languages"]["understood"]) race.understoodLanguages.push_back(language.asString());
            for (const auto& language : item["languages"]["speakable_only"]) race.speakableLanguages.push_back(language.asString());
            race.speechRestrictionSourcePage=item["languages"].get("speech_restriction_source_page",0).asInt();
            if (!race.speakableLanguages.empty() && race.speechRestrictionSourcePage<=0)
                throw std::runtime_error("Race language restrictions require a source page for " + race.id);
            for (const auto& choice : item["languages"]["choices"]) {
                LanguageChoice group{choice.get("label","Language").asString(),{},choice.get("count",0).asInt()};
                for (const auto& option : choice["options"]) group.options.push_back(option.asString());
                for (const auto& option : group.options) {
                    const auto language=std::find_if(languageDefinitions().begin(),languageDefinitions().end(),[&](const auto& definition){return definition.name==option;});
                    if (language==languageDefinitions().end() || !language->earthly)
                        throw std::runtime_error("Race language choice must reference a catalogued Earthly language: " + race.id + "/" + option);
                }
                race.languageChoices.push_back(std::move(group));
            }
            for (const auto& dependency : item["languages"]["choice_dependencies"]) {
                LanguageChoiceDependency parsed;
                parsed.dependentChoice=dependency["dependent_choice"].asString();
                parsed.prerequisiteChoice=dependency["prerequisite_choice"].asString();
                parsed.sourcePage=dependency["source_page"].asInt();
                for (const auto& prerequisite : dependency["allowed_options_by_prerequisite"].getMemberNames())
                    for (const auto& option : dependency["allowed_options_by_prerequisite"][prerequisite])
                        parsed.allowedOptionsByPrerequisite[prerequisite].push_back(option.asString());
                const auto dependent=std::find_if(race.languageChoices.begin(),race.languageChoices.end(),[&](const auto& group){return group.label==parsed.dependentChoice;});
                const auto prerequisite=std::find_if(race.languageChoices.begin(),race.languageChoices.end(),[&](const auto& group){return group.label==parsed.prerequisiteChoice;});
                if (parsed.sourcePage<=0 || dependent==race.languageChoices.end() || prerequisite==race.languageChoices.end() || prerequisite>=dependent || dependent->count!=1 || prerequisite->count!=1 ||
                    parsed.allowedOptionsByPrerequisite.empty())
                    throw std::runtime_error("Invalid race language-choice dependency for " + race.id);
                for (const auto& [value,options] : parsed.allowedOptionsByPrerequisite) {
                    if (std::find(prerequisite->options.begin(),prerequisite->options.end(),value)==prerequisite->options.end() || options.empty() ||
                        std::any_of(options.begin(),options.end(),[&](const auto& option){return std::find(dependent->options.begin(),dependent->options.end(),option)==dependent->options.end();}))
                        throw std::runtime_error("Race language-choice dependency references an invalid option for " + race.id);
                }
                race.languageChoiceDependencies.push_back(std::move(parsed));
            }
            for (const auto& bonus : item["skill_bonuses"]) {
                race.bonuses.push_back({bonus["skill"].asString(),bonus.get("specialization","").asString(),bonus["points"].asInt()});
            }
            for (const auto& feature : item["racial_features"]) {
                if (!feature["id"].isString() || !feature["name"].isString() || !feature["rule"].isString())
                    throw std::runtime_error("Invalid racial feature in races.json for " + race.id);
                race.features.push_back({feature["id"].asString(),feature["name"].asString(),feature["rule"].asString()});
            }
            loaded.push_back(std::move(race));
        }
        return loaded;
    }();
    return races;
}

const std::vector<LanguageDefinition>& languageDefinitions() {
    static const std::vector<LanguageDefinition> definitions=[] {
        const auto path=ruleDataFilePath("languages.json");
        std::ifstream input(path);
        if (!input) throw std::runtime_error("Cannot open language data: "+path.string());
        Json::Value root; input >> root;
        std::vector<LanguageDefinition> loaded;
        std::set<std::string> ids, names;
        for (const auto& item : root["languages"]) {
            if (!item["id"].isString() || !item["name"].isString() || !item["earthly"].isBool() ||
                !item["written"].isBool() || !item["rule"].isString())
                throw std::runtime_error("Invalid language entry in languages.json");
            LanguageDefinition language{item["id"].asString(),item["name"].asString(),item["earthly"].asBool(),item["written"].asBool(),
                item.get("speakable",true).asBool(),item["rule"].asString()};
            if (!item.get("speakable",Json::Value(true)).isBool())
                throw std::runtime_error("Invalid language speaking capability in languages.json");
            if (language.id.empty() || language.name.empty() || language.rule.empty() ||
                !ids.insert(language.id).second || !names.insert(language.name).second)
                throw std::runtime_error("Empty or duplicate language definition");
            loaded.push_back(std::move(language));
        }
        if (loaded.empty()) throw std::runtime_error("Language catalog cannot be empty");
        return loaded;
    }();
    return definitions;
}

const std::vector<std::string>& linguistLanguageOptions() {
    static const std::vector<std::string> options=[] {
        std::vector<std::string> loaded;
        for (const auto& language : languageDefinitions())
            if (language.earthly && language.written) loaded.push_back(language.name);
        return loaded;
    }();
    return options;
}

const std::vector<std::string>& classDefinitions() {
    static const std::vector<std::string> classes=[] {
        const auto path=ruleDataFilePath("classes.json");
        std::ifstream input(path);
        if (!input) throw std::runtime_error("Cannot open class data: "+path.string());
        Json::Value root; input >> root;
        std::vector<std::string> ids;
        for (const auto& item : root["classes"]) ids.push_back(item["id"].asString());
        return ids;
    }();
    return classes;
}
const std::vector<ClassDefinition>& classDetails() {
    static const std::vector<ClassDefinition> classes=[] {
        const auto path=ruleDataFilePath("classes.json");
        std::ifstream input(path);
        if (!input) throw std::runtime_error("Cannot open class data: "+path.string());
        Json::Value root; input >> root;
        std::vector<ClassDefinition> definitions;
        for (const auto& item : root["classes"]) {
            if (!item["id"].isString() || !item["core_ability"].isString() || !item["starting_abilities"].isArray() ||
                item["starting_abilities"].size()!=3)
                throw std::runtime_error("Invalid class entry in classes.json");
            ClassDefinition def{{},item["id"].asString(),item["core_ability"].asString(),{}, {}, {}, {}};
            std::set<std::string> distinctStarting;
            for (const auto& ability : item["starting_abilities"]) {
                if (!ability.isString() || ability.asString().empty() || ability.asString()==def.coreAbility ||
                    !distinctStarting.insert(ability.asString()).second)
                    throw std::runtime_error("Invalid class starting ability in classes.json");
                def.startingAbilities.push_back(ability.asString());
            }
            for (const auto& tenet : item["tenets"]) {
                const auto id=tenet["id"].asString(); def.tenets.push_back(id);
                for (const auto& ability : tenet["tier1"]) {
                    if (!ability.isString() || ability.asString().empty() || distinctStarting.contains(ability.asString()))
                        throw std::runtime_error("Invalid or duplicated class ability in classes.json");
                    def.tierOneAbilities[id].push_back(ability.asString());
                }
                for (int tier=0;tier<2;tier++) {
                    for (auto& ability : tenet["later"][tier]) def.progression[id][tier].push_back(ability.asString());
                    if (def.progression[id][tier].size()!=size_t(2-tier)) throw std::runtime_error("Incomplete tenet path: "+id);
                }
                const auto& sourcePages=tenet["tier1_source_pages"];
                if (!sourcePages.isObject() || sourcePages.getMemberNames().size()!=def.tierOneAbilities[id].size())
                    throw std::runtime_error("Class tier-one abilities require one printed source page each in classes.json");
                for (const auto& ability : def.tierOneAbilities[id]) {
                    if (!sourcePages.isMember(ability) || !sourcePages[ability].isInt() || sourcePages[ability].asInt()<54 || sourcePages[ability].asInt()>97)
                        throw std::runtime_error("Invalid class tier-one ability source page in classes.json: " + ability);
                    def.tierOneSourcePages[id][ability]=sourcePages[ability].asInt();
                }
            }
            definitions.push_back(std::move(def));
        }
        return definitions;
    }();
    return classes;
}
const std::vector<SkillDefinition>& skillDefinitions() {
    static const std::vector<SkillDefinition> definitions{
        {"acrobatics", Attribute::Speed},
        {"aim", Attribute::Focus},
        {"climbing", Attribute::Strength},
        {"dexterity", Attribute::Focus},
        {"fighting", Attribute::Focus},
        {"grappling", Attribute::Strength},
        {"perception", Attribute::Focus},
        {"riding", Attribute::Speed},
        {"stealth", Attribute::Speed},
        {"swimming", Attribute::Speed},
        {"throwing", Attribute::Focus},
        {"animal_handling", Attribute::Will},
        {"bravado", Attribute::Will},
        {"charisma", Attribute::Will},
        {"deception", Attribute::Will},
        {"insight", Attribute::Focus},
        {"negotiation", Attribute::Intelligence},
        {"performance", Attribute::Focus, true, {"acting", "dancing", "music", "juggling", "oratory", "comedy"}},
        {"academia", Attribute::Intelligence},
        {"knowledge_celestial", Attribute::Intelligence},
        {"craft",
         Attribute::Intelligence,
         true,
         {"alchemy", "smithing", "tailoring", "fletching", "brewing", "artifice"}},
        {"creature_study",
         Attribute::Intelligence,
         true,
         {"beasts", "thaumar", "constructs", "accursed", "spirits", "demons", "dragon_kin", "horrors"}},
        {"disguise", Attribute::Intelligence},
        {"healing", Attribute::Intelligence},
        {"investigation", Attribute::Focus},
        {"profession", Attribute::Intelligence, true, {"mining", "mercantile", "farming"}},
        {"repair", Attribute::Intelligence},
        {"sailing", Attribute::Intelligence},
        {"survival", Attribute::Intelligence},
        {"thaumetic_study",
         Attribute::Intelligence,
         true,
         {"elemental", "celestial", "arcane", "chronomancy", "psychomancy", "nature", "invocation"}}};
    return definitions;
}

const std::vector<SkillRollBonusDefinition>& skillRollBonusDefinitions() {
    static const std::vector<SkillRollBonusDefinition> definitions{
        {"riding_from_animal_handling",
         "riding",
         {"animal_handling"},
         "",
         1,
         5,
         106,
         "all_points_in_source_skill",
         "Add a point to Riding rolls for every 5 points in Animal Handling.",
         std::nullopt},
        {"animal_handling_from_creature_study",
         "animal_handling",
         {"creature_study"},
         "matching_creature_category",
         1,
         5,
         107,
         "matching_creature_category",
         "Add a point to Animal Handling rolls for every 5 points in a relevant Creature Study skill.",
         std::nullopt},
        {"charisma_from_insight",
         "charisma",
         {"insight"},
         "",
         1,
         5,
         107,
         "all_points_in_source_skill",
         "Add a point to Charisma rolls for every 5 points in Insight.",
         std::nullopt},
        {"deception_from_charisma",
         "deception",
         {"charisma"},
         "",
         1,
         5,
         107,
         "all_points_in_source_skill",
         "Add a point to Deception rolls for every 5 points in Charisma.",
         std::nullopt},
        {"negotiation_from_charisma_or_deception",
         "negotiation",
         {"charisma", "deception"},
         "",
         1,
         5,
         107,
         "highest_source_only",
         "Add a point to Negotiation rolls for every 5 points in Charisma or Deception.",
         std::nullopt},
        {"investigation_from_perception_or_insight",
         "investigation",
         {"perception", "insight"},
         "",
         1,
         5,
         108,
         "highest_source_only",
         "Add a point to Investigation rolls for every 5 points in Perception or Insight.",
         std::nullopt},
        {"survival_from_creature_study",
         "survival",
         {"creature_study"},
         "matching_creature_category",
         1,
         5,
         109,
         "matching_creature_category",
         "When tracking a creature, add a point to Survival rolls for every 5 points in a relevant Creature Study skill.",
         SkillRollContext::TrackingCreature}};
    return definitions;
}

bool isValidSkillSelection(const std::string& id, const std::string& specialization) {
    const auto definition=std::find_if(skillDefinitions().begin(),skillDefinitions().end(),[&](const auto& skill){return skill.id==id;});
    if (definition==skillDefinitions().end()) return false;
    if (definition->specializationRequired != !specialization.empty()) return false;
    if (!definition->specializations.empty() && std::find(definition->specializations.begin(),definition->specializations.end(),specialization)==definition->specializations.end()) return false;
    return true;
}

int totalSkillValue(const Character& character, const Skill& skill) {
    static const std::set<std::string> knowledgeSkills{
        "academia","knowledge_celestial","craft","creature_study","disguise","healing","investigation",
        "profession","repair","sailing","survival","thaumetic_study"
    };
    return skill.ranks+skill.bonus+(knowledgeSkills.contains(skill.id)?character.knowledgeSkillPenalty:0);
}

std::vector<SkillRollBonusComponent> calculateSkillRollBonuses(
    const Character& character, const std::string& targetSkill,
    const std::string& relevantCreatureStudyCategory, SkillRollContext rollContext) {
    std::vector<SkillRollBonusComponent> result;
    for (const auto& definition : skillRollBonusDefinitions()) {
        if (definition.targetSkill!=targetSkill) continue;
        if (definition.applicabilityContext && *definition.applicabilityContext!=rollContext) continue;
        for (const auto& sourceId : definition.sourceSkills) {
            if (definition.sourceSpecializationMode=="matching_creature_category" &&
                !relevantCreatureStudyCategory.empty() && sourceId=="creature_study") {
                if (!isValidSkillSelection(sourceId,relevantCreatureStudyCategory)) continue;
                const auto source=std::find_if(character.skills.begin(),character.skills.end(),[&](const auto& skill) {
                    return skill.id==sourceId && skill.specialization==relevantCreatureStudyCategory;
                });
                // An untrained/negative skill total cannot create a positive roll bonus.
                const int points=source==character.skills.end()?0:std::max(0,totalSkillValue(character,*source));
                result.push_back({definition.id, targetSkill, sourceId, relevantCreatureStudyCategory,
                                  points / definition.sourcePointsPerThreshold * definition.bonusPerThreshold,
                                  definition.sourcePage});
                continue;
            }
            if (definition.sourceSpecializationMode=="matching_creature_category" &&
                sourceId=="creature_study" && relevantCreatureStudyCategory.empty()) {
                bool found=false;
                for (const auto& source : character.skills) {
                    if (source.id!=sourceId || source.specialization.empty()) continue;
                    found=true;
                    const int points=std::max(0,totalSkillValue(character,source));
                    result.push_back({definition.id, targetSkill, sourceId, source.specialization,
                                      points / definition.sourcePointsPerThreshold * definition.bonusPerThreshold,
                                      definition.sourcePage});
                }
                if (!found)
                    result.push_back({definition.id, targetSkill, sourceId, "", 0, definition.sourcePage});
                continue;
            }
            const auto source=std::find_if(character.skills.begin(),character.skills.end(),[&](const auto& skill) {
                return skill.id==sourceId && skill.specialization.empty();
            });
            const int points=source==character.skills.end()?0:std::max(0,totalSkillValue(character,*source));
            result.push_back({definition.id, targetSkill, sourceId, "",
                              points / definition.sourcePointsPerThreshold * definition.bonusPerThreshold,
                              definition.sourcePage});
        }
    }
    if ((targetSkill == "negotiation" || targetSkill == "investigation") && !result.empty()) {
        return {*std::max_element(result.begin(), result.end(),
                                  [](const auto& a, const auto& b) { return a.bonus < b.bonus; })};
    }
    return result;
}

int minimumRidingTotalForConsistentControl(MountRidingCategory category) {
    switch (category) {
        case MountRidingCategory::MediumNatural: return 5;
        case MountRidingCategory::Exotic: return 10;
    }
    throw std::invalid_argument("Unknown Riding mount category");
}

const std::vector<TraitDefinition>& traitDefinitions() {
    static const std::vector<TraitDefinition> definitions=[] {
        const auto path=ruleDataFilePath("traits.json");
        std::ifstream input(path);
        if (!input) throw std::runtime_error("Cannot open trait data: "+path.string());
        Json::Value root; input >> root;
        std::vector<TraitDefinition> loaded;
        for (const auto& item : root["traits"]) {
            if (!item["id"].isString() || !item["name"].isString() || !item["summary"].isString() ||
                !item["source_page"].isInt() || item["source_page"].asInt()<99 || item["source_page"].asInt()>101 ||
                !item["rules"].isObject() || item["rules"].empty())
                throw std::runtime_error("Invalid trait entry in traits.json");
            loaded.push_back({item["id"].asString(), item["name"].asString(), item["summary"].asString(),
                              item.get("requires_variant", false).asBool(), item.get("repeatable", false).asBool(),
                              item["source_page"].asInt(), item["rules"]});
        }
        return loaded;
    }();
    return definitions;
}

const std::vector<EquipmentDefinition>& equipmentDefinitions() {
    static const std::vector<EquipmentDefinition> items=[] {
        const auto path=ruleDataFilePath("equipment.json");
        std::ifstream input(path);
        if (!input) throw std::runtime_error("Cannot open equipment data: "+path.string());
        Json::Value root; input >> root;
        std::vector<EquipmentDefinition> definitions;
        for (const auto& item : root["items"]) {
            if (!item["id"].isString() || !item["name"].isString() || !item["resources"].isInt() || !item["encumbrance"].isInt())
                throw std::runtime_error("Invalid equipment entry");
            EquipmentDefinition def{};
            def.id=item["id"].asString(); def.name=item["name"].asString(); def.resources=item["resources"].asInt(); def.encumbrance=item["encumbrance"].asInt();
            def.category=item.get("category","").asString(); def.durability=item.get("durability",0).asInt(); def.enduranceBonus=item.get("endurance_bonus",0).asInt();
            if ((def.category=="weapon" || def.category=="armor") && def.encumbrance<1)
                throw std::runtime_error("Weapons and armor must satisfy the rulebook minimum of 1 EP: "+def.id);
            def.minorWoundResistance=item.get("minor_wound_resistance",0).asInt(); def.rule=item.get("rule","").asString();
            def.raceRestriction=item.get("race_restriction","").asString(); def.armorWeight=item.get("armor_weight","").asString();
            def.classRestriction=item.get("class_restriction","").asString();
            def.basic=item.get("basic",false).asBool();
            def.automaticClassGrant=item.get("automatic_class_grant",false).asBool();
            if (def.automaticClassGrant && (def.classRestriction.empty() || def.resources!=0 || def.category!="gear"))
                throw std::runtime_error("Automatic class equipment must have a class restriction, zero cost, and gear category: "+def.id);
            def.livingMetalEligible=item.get("living_metal_eligible",false).asBool(); def.adamantineEligible=item.get("adamantine_eligible",false).asBool();
            def.containerCapacityEp=item.get("container_capacity_ep",0).asInt();
            def.containerSlots=item.get("container_slots",0).asInt();
            def.containerMaxItemEp=item.get("container_max_item_ep",0).asInt();
            def.contentsWeightMode=item.get("contents_weight_mode","normal").asString();
            def.requiresMount=item.get("requires_mount",false).asBool();
            for (const auto& allowed : item["allowed_contents"]) def.allowedContents.push_back(allowed.asString());
            for (const auto& bodyPart : item["armor_coverage"]) def.armorCoverage.push_back(bodyPart.asString());
            if (item["weapon_rules"].isObject()) def.weaponRules=item["weapon_rules"];
            if (item["ammunition_rules"].isObject()) def.ammunitionRules=item["ammunition_rules"];
            if (item["special_rules"].isObject()) def.specialRules=item["special_rules"];
            if (item["shield_rules"].isObject()) def.shieldRules=item["shield_rules"];
            if (item["use_rules"].isObject()) def.useRules=item["use_rules"];
            if (item["container_rules"].isObject()) def.containerRules=item["container_rules"];
            if (def.category=="armor" && def.armorCoverage.empty()) throw std::runtime_error("Armor lacks body coverage data: "+def.id);
            if (def.category=="shield" && (!def.shieldRules["source_page"].isInt() ||
                def.shieldRules["source_page"].asInt()<=0 || def.shieldRules["blocking_skill"].asString()!="fighting" ||
                !def.shieldRules["blocking_rolls_have_advantage"].isBool() ||
                !def.shieldRules["counterattack_while_using"].isBool()))
                throw std::runtime_error("Invalid structured shield rules: "+def.id);
            if (def.category!="shield" && item.isMember("shield_rules"))
                throw std::runtime_error("Shield rules attached to non-shield equipment: "+def.id);
            if (item.isMember("use_rules") && (!def.useRules.isObject() || !def.useRules["source_page"].isInt() || def.useRules["source_page"].asInt()<=0))
                throw std::runtime_error("Invalid structured equipment use rules: "+def.id);
            if (def.category=="container") {
                const auto& rules=def.containerRules;
                if (!rules.isObject() || !rules["source_page"].isInt() || rules["source_page"].asInt()<=0 ||
                    !rules["contents_weight_mode"].isString() || rules["contents_weight_mode"].asString()!=def.contentsWeightMode ||
                    rules.get("capacity_ep",0).asInt()!=def.containerCapacityEp ||
                    rules.get("maximum_item_count",0).asInt()!=def.containerSlots ||
                    rules.get("maximum_item_ep",0).asInt()!=def.containerMaxItemEp ||
                    rules.get("requires_mounted_beast_of_burden",false).asBool()!=def.requiresMount)
                    throw std::runtime_error("Structured container rules disagree with enforced capacity data: "+def.id);
                if (rules.isMember("allowed_contents")) {
                    if (!rules["allowed_contents"].isArray() || rules["allowed_contents"].size()!=def.allowedContents.size())
                        throw std::runtime_error("Structured container allowed contents are invalid: "+def.id);
                    for (Json::ArrayIndex index=0;index<rules["allowed_contents"].size();++index)
                        if (!rules["allowed_contents"][index].isString() || rules["allowed_contents"][index].asString()!=def.allowedContents[index])
                            throw std::runtime_error("Structured container allowed contents disagree with enforced data: "+def.id);
                } else if (!def.allowedContents.empty()) throw std::runtime_error("Container rules omit enforced allowed contents: "+def.id);
            } else if (item.isMember("container_rules"))
                throw std::runtime_error("Container rules attached to non-container equipment: "+def.id);
            if (def.category=="weapon" && item.isMember("weapon_rules")) {
                const auto& rules=def.weaponRules;
                const bool validHands = (rules["hands"].isArray() && !rules["hands"].empty());
                if (!validHands || !rules["damage"].isString() ||
                    !rules["damage_type"].isString() || !rules["tags"].isArray())
                    throw std::runtime_error("Invalid structured weapon rules: "+def.id);
                for (const auto& handCount : rules["hands"])
                    if (!handCount.isInt() || handCount.asInt() < (def.id == "atlantean_railgun" ? 0 : 1) ||
                        handCount.asInt() > 2)
                        throw std::runtime_error("Invalid weapon hand count: "+def.id);
                if (rules.isMember("range_feet") && (!rules["range_feet"].isInt() || rules["range_feet"].asInt()<=0))
                    throw std::runtime_error("Invalid weapon range: "+def.id);
                const bool hasAmmunition=rules.isMember("ammunition_id") || rules.isMember("ammunition_source") || rules.isMember("ammunition_requirement");
                if (rules.isMember("range_feet") != hasAmmunition)
                    throw std::runtime_error("Ranged weapon must define range and an ammunition source/requirement: "+def.id);
                if (rules.isMember("ammunition_requirement") && !rules["ammunition_requirement"].isString())
                    throw std::runtime_error("Invalid ammunition requirement: " + def.id);
                for (const auto& tag : rules["tags"])
                    if (!tag.isString()) throw std::runtime_error("Invalid weapon tag: "+def.id);
            }
            if (def.category=="ammunition" && item.isMember("ammunition_rules")) {
                const auto& rules=def.ammunitionRules;
                if (!rules["types"].isArray() || rules["types"].empty() || !rules["projectiles_per_unit"].isInt() ||
                    rules["projectiles_per_unit"].asInt()<=0 || !rules["damage_type"].isString() ||
                    !rules["individual_projectile_encumbrance"].isInt())
                    throw std::runtime_error("Invalid structured ammunition rules: "+def.id);
                for (const auto& type : rules["types"])
                    if (!type.isString()) throw std::runtime_error("Invalid ammunition type: "+def.id);
            }
            if (item.isMember("special_rules") && (!def.specialRules.isObject() || !def.specialRules["source_page"].isInt()))
                throw std::runtime_error("Invalid structured special-equipment rules: "+def.id);
            definitions.push_back(std::move(def));
        }
        for (const auto& weapon : definitions) {
            if (weapon.category!="weapon" || !weapon.weaponRules.isMember("ammunition_id")) continue;
            const auto ammunition=std::find_if(definitions.begin(),definitions.end(),[&](const auto& item){return item.id==weapon.weaponRules["ammunition_id"].asString();});
            if (ammunition==definitions.end() || ammunition->category!="ammunition" || ammunition->ammunitionRules.empty())
                throw std::runtime_error("Weapon references missing structured ammunition rules: "+weapon.id);
        }
        return definitions;
    }();
    return items;
}

const Json::Value& weaponTagRules() {
    static const Json::Value rules=[] {
        const auto path=ruleDataFilePath("equipment.json");
        std::ifstream input(path);
        if (!input) throw std::runtime_error("Cannot open equipment data: "+path.string());
        Json::Value root; input>>root;
        const auto value=root["weapon_tag_rules"];
        static const std::vector<std::string> required{"crush","cleave","reach","thrust","dual_wield","thrown","ranged","blunt","edged","special"};
        if (!value.isObject() || !value["source_page"].isInt()) throw std::runtime_error("Missing structured weapon tag rules");
        for (const auto& tag : required)
            if (!value[tag].isObject()) throw std::runtime_error("Missing weapon tag rule: "+tag);
        return value;
    }();
    return rules;
}

const std::vector<ThaumaturgySchool>& thaumaturgySchools() {
    static const std::vector<ThaumaturgySchool> schools=[] {
        const auto path=ruleDataFilePath("thaumaturgy.json");
        std::ifstream input(path);
        if (!input) throw std::runtime_error("Cannot open Thaumaturgy data: "+path.string());
        Json::Value root; input>>root;
        std::vector<ThaumaturgySchool> loaded;
        std::set<std::string> schoolIds, aspectIds;
        for (const auto& item : root["schools"]) {
            if (!item["id"].isString() || !item["aspects"].isArray()) throw std::runtime_error("Invalid Thaumaturgy school definition");
            ThaumaturgySchool school{item["id"].asString(),{}};
            if (!schoolIds.insert(school.id).second) throw std::runtime_error("Duplicate Thaumaturgy school: "+school.id);
            for (const auto& aspect : item["aspects"]) {
                if (!aspect.isString() || !aspectIds.insert(aspect.asString()).second) throw std::runtime_error("Invalid or duplicate Thaumaturgy aspect");
                school.aspects.push_back(aspect.asString());
            }
            loaded.push_back(std::move(school));
        }
        return loaded;
    }();
    return schools;
}

const Json::Value& invocationRules() {
    static const Json::Value rules=[] {
        const auto path=ruleDataFilePath("thaumaturgy.json");
        std::ifstream input(path);
        if (!input) throw std::runtime_error("Cannot open Thaumaturgy data: "+path.string());
        Json::Value root; input>>root;
        const auto value=root["invocation_rules"];
        if (!value.isObject() || !value["source_pages"].isArray() || value["source_pages"].size()!=2 ||
            !value["source_pages"][0].isInt() || value["source_pages"][0].asInt()!=138 ||
            !value["source_pages"][1].isInt() || value["source_pages"][1].asInt()!=139 ||
            !value["has_own_aspects"].isBool() || value["has_own_aspects"].asBool() ||
            !value["uses_aspects_from_other_schools"].isBool() || !value["uses_aspects_from_other_schools"].asBool() ||
            !value["bridges_gaps_in_school_knowledge"].isBool() || !value["bridges_gaps_in_school_knowledge"].asBool() ||
            !value["source_talents_required_per_invocation_aspect"].isInt() || value["source_talents_required_per_invocation_aspect"].asInt()!=1 ||
            !value["initial_source_is_additional_to_uri_cost"].isBool() || !value["initial_source_is_additional_to_uri_cost"].asBool() ||
            !value["initial_source_is_additional_to_other_empowerment_source"].isBool() || !value["initial_source_is_additional_to_other_empowerment_source"].asBool() ||
            !value["initial_source_waives_intelligence_check"].isBool() || value["initial_source_waives_intelligence_check"].asBool() ||
            !value["initial_source_consumed_when_psalm_is_used"].isBool() || !value["initial_source_consumed_when_psalm_is_used"].asBool())
            throw std::runtime_error("Invocation rule data must preserve Rules.pdf pp. 138–139");
        return value;
    }();
    return rules;
}

const std::vector<ThaumaturgyMechanism>& thaumaturgyMechanisms() {
    static const std::vector<ThaumaturgyMechanism> mechanisms=[] {
        const auto path=ruleDataFilePath("thaumaturgy.json");
        std::ifstream input(path);
        if (!input) throw std::runtime_error("Cannot open Thaumaturgy data: "+path.string());
        Json::Value root; input>>root;
        std::vector<ThaumaturgyMechanism> loaded;
        std::set<std::string> ids;
        for (const auto& item : root["mechanisms"]) {
            if (!item["id"].isString() || !item["base_uri_cost"].isInt() || !item["source_page"].isInt())
                throw std::runtime_error("Invalid Thaumaturgy mechanism definition");
            ThaumaturgyMechanism mechanism{item["id"].asString(),item["base_uri_cost"].asInt(),item["source_page"].asInt()};
            if (mechanism.id.empty() || mechanism.baseUriCost<0 || mechanism.sourcePage<=0 || !ids.insert(mechanism.id).second)
                throw std::runtime_error("Invalid or duplicate Thaumaturgy mechanism: "+mechanism.id);
            loaded.push_back(std::move(mechanism));
        }
        static const std::set<std::string> expected{"contact","projectile","area_of_effect","rune","sigil"};
        if (ids!=expected) throw std::runtime_error("Thaumaturgy mechanism catalog must define all five core mechanisms");
        return loaded;
    }();
    return mechanisms;
}

const std::vector<ThaumaturgyEffect>& thaumaturgyEffects() {
    static const std::vector<ThaumaturgyEffect> effects=[] {
        const auto path=ruleDataFilePath("thaumaturgy.json");
        std::ifstream input(path);
        if (!input) throw std::runtime_error("Cannot open Thaumaturgy data: "+path.string());
        Json::Value root; input>>root;
        std::vector<ThaumaturgyEffect> loaded;
        std::set<std::string> ids;
        for (const auto& item : root["effects"]) {
            if (!item["id"].isString() || !item["name"].isString() || !item["source_page"].isInt() ||
                !item["cantrip_allowed"].isBool() || !item.isMember("minimum_uri_cost") ||
                (!item["minimum_uri_cost"].isNull() && !item["minimum_uri_cost"].isInt()) ||
                !item["cost_summary"].isString() ||
                (item.isMember("structured_rules") && !item["structured_rules"].isObject()))
                throw std::runtime_error("Invalid Thaumaturgy effect definition");
            const int minimumUriCost=item["minimum_uri_cost"].isInt()?item["minimum_uri_cost"].asInt():-1;
            ThaumaturgyEffect effect{item["id"].asString(),item["name"].asString(),item["source_page"].asInt(),
                item["cantrip_allowed"].asBool(),minimumUriCost,item["cost_summary"].asString(),
                item.get("structured_rules",Json::Value(Json::objectValue))};
            if (effect.id.empty() || effect.name.empty() || effect.sourcePage<=0 || effect.costSummary.empty() ||
                effect.minimumUriCost < -1 ||
                !ids.insert(effect.id).second)
                throw std::runtime_error("Invalid or duplicate Thaumaturgy effect: "+effect.id);
            if (effect.id=="damage" &&
                (!effect.structuredRules["base_uri_cost"].isInt() || effect.structuredRules["base_uri_cost"].asInt()!=effect.minimumUriCost ||
                 !effect.structuredRules["additional_instance_uri_cost"].isInt() || effect.structuredRules["additional_instance_uri_cost"].asInt()<0 ||
                 !effect.structuredRules["minimum_additional_instances"].isInt() || effect.structuredRules["minimum_additional_instances"].asInt()!=0 ||
                 !effect.structuredRules["extent_check_attribute"].isString() || effect.structuredRules["extent_check_attribute"].asString()!="will" ||
                 !effect.structuredRules["overpower_tag_available"].isBool() || !effect.structuredRules["overpower_tag_available"].asBool() ||
                 !effect.structuredRules["overpower_source_talents_per_use"].isInt() || effect.structuredRules["overpower_source_talents_per_use"].asInt()!=1))
                throw std::runtime_error("Damage effect rule data must preserve the printed p. 141 cost and runtime parameters");
            if (effect.id=="cure" &&
                (!effect.structuredRules["base_uri_cost"].isInt() || effect.structuredRules["base_uri_cost"].asInt()!=effect.minimumUriCost ||
                 !effect.structuredRules["additional_instance_uri_cost"].isInt() || effect.structuredRules["additional_instance_uri_cost"].asInt()!=2 ||
                 !effect.structuredRules["minimum_additional_instances"].isInt() || effect.structuredRules["minimum_additional_instances"].asInt()!=0 ||
                 !effect.structuredRules["source_page"].isInt() || effect.structuredRules["source_page"].asInt()!=141))
                throw std::runtime_error("Cure effect rule data must preserve the printed p. 141 cost and additional-instance increment");
            if (effect.id=="curse" &&
                (!effect.structuredRules["base_uri_cost"].isInt() || effect.structuredRules["base_uri_cost"].asInt()!=effect.minimumUriCost ||
                 !effect.structuredRules["base_duration_minutes"].isInt() || effect.structuredRules["base_duration_minutes"].asInt()!=5 ||
                 !effect.structuredRules["additional_duration_increment_minutes"].isInt() || effect.structuredRules["additional_duration_increment_minutes"].asInt()!=5 ||
                 !effect.structuredRules["additional_increment_uri_cost"].isInt() || effect.structuredRules["additional_increment_uri_cost"].asInt()!=1 ||
                 !effect.structuredRules["source_page"].isInt() || effect.structuredRules["source_page"].asInt()!=141))
                throw std::runtime_error("Curse effect rule data must preserve the printed p. 141 duration and cost increments");
            if (effect.id=="cloak" &&
                (effect.sourcePage!=140 || effect.minimumUriCost!=1 ||
                 !effect.structuredRules["base_duration_minutes"].isInt() || effect.structuredRules["base_duration_minutes"].asInt()!=30 ||
                 !effect.structuredRules["duration_may_end_early_when_removed"].isBool() || !effect.structuredRules["duration_may_end_early_when_removed"].asBool() ||
                 !effect.structuredRules["early_termination_condition"].isString() || effect.structuredRules["early_termination_condition"].asString()!="cloak_is_removed" ||
                 !effect.structuredRules["additional_duration_increment_minutes"].isInt() || effect.structuredRules["additional_duration_increment_minutes"].asInt()!=30 ||
                 !effect.structuredRules["additional_increment_uri_cost"].isInt() || effect.structuredRules["additional_increment_uri_cost"].asInt()!=1 ||
                 !effect.structuredRules["source_page"].isInt() || effect.structuredRules["source_page"].asInt()!=140))
                throw std::runtime_error("Cloak effect rule data must preserve the printed p. 140 duration, early-removal endpoint, and cost increments");
            if (effect.id=="drain") {
                const auto& rules=effect.structuredRules;
                const auto& sources=rules["energy_or_vitality_sources"];
                const auto& destinations=rules["transfer_destinations"];
                if (effect.sourcePage!=142 || effect.minimumUriCost!=3 ||
                    !rules["base_uri_cost"].isInt() || rules["base_uri_cost"].asInt()!=3 ||
                    !sources.isArray() || sources.size()!=2 || sources[0].asString()!="energy" || sources[1].asString()!="vitality" ||
                    !destinations.isArray() || destinations.size()!=2 || destinations[0].asString()!="user" || destinations[1].asString()!="another_receptacle" ||
                    !rules["substantial_energy_drain_user_recovers_minor_fatigue"].isBool() || !rules["substantial_energy_drain_user_recovers_minor_fatigue"].asBool() ||
                    !rules["substantial_energy_threshold_specified"].isBool() || rules["substantial_energy_threshold_specified"].asBool() ||
                    !rules["creature_target_opposed_will_check_required"].isBool() || !rules["creature_target_opposed_will_check_required"].asBool() ||
                    !rules["creature_target_success_inflicts_minor_fatigue"].isBool() || !rules["creature_target_success_inflicts_minor_fatigue"].asBool() ||
                    !rules["creature_target_success_user_restoration_points"].isInt() || rules["creature_target_success_user_restoration_points"].asInt()!=1 ||
                    !rules["creature_target_success_restoration_unit_specified"].isBool() || rules["creature_target_success_restoration_unit_specified"].asBool() ||
                    !rules["source_page"].isInt() || rules["source_page"].asInt()!=142)
                    throw std::runtime_error("Drain rule data must preserve the printed p. 142 cost and conditional outcomes without inventing unspecified quantities");
            }
            if (effect.id=="evocation") {
                const auto& rules=effect.structuredRules;
                const auto& sizes=rules["size_classes"];
                static const std::array<const char*,5> expectedSizes{"miniscule","tiny","small","medium","large"};
                bool sizeSequenceValid=sizes.isArray() && sizes.size()==expectedSizes.size();
                if (sizeSequenceValid) for (Json::ArrayIndex i=0;i<sizes.size();++i)
                    sizeSequenceValid=sizeSequenceValid && sizes[i].isString() && sizes[i].asString()==expectedSizes[i];
                if (effect.sourcePage!=142 || effect.minimumUriCost!=3 ||
                    !rules["base_uri_cost"].isInt() || rules["base_uri_cost"].asInt()!=3 ||
                    !rules["base_action_count"].isInt() || rules["base_action_count"].asInt()!=1 ||
                    !rules["additional_action_uri_cost"].isInt() || rules["additional_action_uri_cost"].asInt()!=1 ||
                    !rules["minimum_additional_actions"].isInt() || rules["minimum_additional_actions"].asInt()!=0 ||
                    !rules["maximum_construct_size"].isString() || rules["maximum_construct_size"].asString()!="large" || !sizeSequenceValid ||
                    !rules["construct_performs_action_immediately"].isBool() || !rules["construct_performs_action_immediately"].asBool() ||
                    !rules["construct_dissolves_after_actions"].isBool() || !rules["construct_dissolves_after_actions"].asBool() ||
                    !rules["dynamic_constructs_permitted"].isBool() || !rules["dynamic_constructs_permitted"].asBool() ||
                    !rules["checks_use_reciter_will_instead_of_relevant_skill_or_attribute"].isBool() || !rules["checks_use_reciter_will_instead_of_relevant_skill_or_attribute"].asBool() ||
                    !rules["source_page"].isInt() || rules["source_page"].asInt()!=142)
                    throw std::runtime_error("Evocation rule data must preserve the printed p. 142 size, action, cost, and Will-check rules");
            }
            if (effect.id=="projection") {
                const auto& rules=effect.structuredRules;
                const auto& form=rules["projected_form"];
                const auto& abilities=rules["while_projected"];
                const auto& destruction=rules["on_projection_destroyed"];
                if (effect.sourcePage!=142 || effect.minimumUriCost!=1 ||
                    !rules["base_uri_cost"].isInt() || rules["base_uri_cost"].asInt()!=1 ||
                    !rules["destination"].isString() || rules["destination"].asString()!="another_sphere_of_creation" ||
                    !form.isObject() || !form["appearance"].isString() || form["appearance"].asString()!="floating_translucent_roughly_human_shaped_spirit" ||
                    !form["has_equipment"].isBool() || form["has_equipment"].asBool() ||
                    !abilities.isObject() || !abilities["can_see"].isBool() || !abilities["can_see"].asBool() ||
                    !abilities["can_move_irrespective_of_gravity"].isBool() || !abilities["can_move_irrespective_of_gravity"].asBool() ||
                    !abilities["can_use_thaumaturgy"].isBool() || !abilities["can_use_thaumaturgy"].asBool() ||
                    !abilities["immune_to_physical_damage"].isBool() || !abilities["immune_to_physical_damage"].asBool() ||
                    !destruction.isObject() || !destruction["user_becomes_comatose"].isBool() || !destruction["user_becomes_comatose"].asBool() ||
                    !destruction["coma_ends_after"].isString() || destruction["coma_ends_after"].asString()!="completing_a_long_rest" ||
                    !rules["physical_body_unconscious_for"].isString() || rules["physical_body_unconscious_for"].asString()!="duration_of_psalm" ||
                    !rules["target_may_reenter_body_at_any_point"].isBool() || !rules["target_may_reenter_body_at_any_point"].asBool() ||
                    !rules["conscious_unwilling_target_cannot_be_forced"].isBool() || !rules["conscious_unwilling_target_cannot_be_forced"].asBool() ||
                    !rules["unwilling_target_exception"].isString() || rules["unwilling_target_exception"].asString()!="target_is_being_controlled_by_another_effect" ||
                    !rules["source_page"].isInt() || rules["source_page"].asInt()!=142)
                    throw std::runtime_error("Projection rule data must preserve the printed p. 142 cost, permissions, body state, and consequences");
            }
            if (effect.id=="conjuration_illusion") {
                const auto& rules=effect.structuredRules;
                const auto& objects=rules["object_size_uri_cost"];
                const auto& illusions=rules["illusion_size_uri_cost"];
                const bool objectCosts=objects.isObject() && objects.size()==6 &&
                    objects["miniscule"].isInt() && objects["miniscule"].asInt()==1 &&
                    objects["tiny"].isInt() && objects["tiny"].asInt()==1 &&
                    objects["small"].isInt() && objects["small"].asInt()==1 &&
                    objects["medium"].isInt() && objects["medium"].asInt()==3 &&
                    objects["large"].isInt() && objects["large"].asInt()==3 &&
                    objects["huge"].isInt() && objects["huge"].asInt()==4;
                const bool illusionCosts=illusions.isObject() && illusions.size()==7 &&
                    illusions["miniscule"].isInt() && illusions["miniscule"].asInt()==1 &&
                    illusions["tiny"].isInt() && illusions["tiny"].asInt()==1 &&
                    illusions["small"].isInt() && illusions["small"].asInt()==1 &&
                    illusions["medium"].isInt() && illusions["medium"].asInt()==1 &&
                    illusions["large"].isInt() && illusions["large"].asInt()==1 &&
                    illusions["huge"].isInt() && illusions["huge"].asInt()==3 &&
                    illusions["colossal"].isInt() && illusions["colossal"].asInt()==3;
                if (!objectCosts || !illusionCosts || !rules["area_uri_cost"].isInt() || rules["area_uri_cost"].asInt()!=2 ||
                    !rules["area_target_mode"].isString() || rules["area_target_mode"].asString()!="area" ||
                    !rules["area_requires_mechanism"].isString() || rules["area_requires_mechanism"].asString()!="area_of_effect" ||
                    !rules["base_duration_hours"].isInt() || rules["base_duration_hours"].asInt()!=1 ||
                    !rules["additional_duration_increment_hours"].isInt() || rules["additional_duration_increment_hours"].asInt()!=1 ||
                    !rules["additional_increment_uri_cost"].isInt() || rules["additional_increment_uri_cost"].asInt()!=1 ||
                    !rules["maximum_object_size"].isString() || rules["maximum_object_size"].asString()!="huge" ||
                    !rules["source_page"].isInt() || rules["source_page"].asInt()!=140 ||
                    effect.minimumUriCost!=1)
                    throw std::runtime_error("Conjuration/Illusion rule data must preserve the printed p. 140 size, area, duration, and mortality limits");
            }
            if (effect.id=="control") {
                const auto& rules=effect.structuredRules;
                const auto& costs=rules["target_type_uri_cost"];
                const auto& targetSizes=rules["target_size_classes"];
                const auto& controllerSizes=rules["controller_size_classes"];
                const std::vector<std::string> expectedTargetSizes{"miniscule","tiny","small","medium","large","huge","colossal"};
                const std::vector<std::string> expectedControllerSizes{"miniscule","tiny","small","medium","large","huge","colossal"};
                bool targetSizesValid=targetSizes.isArray() && targetSizes.size()==expectedTargetSizes.size();
                bool controllerSizesValid=controllerSizes.isArray() && controllerSizes.size()==expectedControllerSizes.size();
                if (targetSizesValid) for (Json::ArrayIndex i=0;i<targetSizes.size();++i)
                    targetSizesValid=targetSizesValid && targetSizes[i].isString() && targetSizes[i].asString()==expectedTargetSizes[i];
                if (controllerSizesValid) for (Json::ArrayIndex i=0;i<controllerSizes.size();++i)
                    controllerSizesValid=controllerSizesValid && controllerSizes[i].isString() && controllerSizes[i].asString()==expectedControllerSizes[i];
                if (!costs.isObject() || costs.size() != 5 || !costs["inanimate_object_smaller_than_user"].isInt() ||
                    costs["inanimate_object_smaller_than_user"].asInt() != 1 ||
                    !costs["inanimate_object_same_or_larger"].isInt() ||
                    costs["inanimate_object_same_or_larger"].asInt() != 3 || !costs["spirit"].isInt() ||
                    costs["spirit"].asInt() != 2 || !costs["nonliving_creature"].isInt() ||
                    costs["nonliving_creature"].asInt() != 2 || !costs["living_creature"].isInt() ||
                    costs["living_creature"].asInt() != 4 || !targetSizesValid || !controllerSizesValid ||
                    effect.minimumUriCost != 1 || !rules["inanimate_base_duration_minutes"].isInt() ||
                    rules["inanimate_base_duration_minutes"].asInt() != 60 ||
                    !rules["creature_base_duration_minutes"].isInt() ||
                    rules["creature_base_duration_minutes"].asInt() != 10 ||
                    !rules["maximum_mortal_target_size"].isString() ||
                    rules["maximum_mortal_target_size"].asString() != "huge" ||
                    !rules["non_mortal_race_target_size_cap"].isString() ||
                    rules["non_mortal_race_target_size_cap"].asString() != "colossal" ||
                    !rules["explicitly_non_mortal_races"].isArray() ||
                    rules["explicitly_non_mortal_races"].size() != 2 ||
                    rules["explicitly_non_mortal_races"][0].asString() != "pale_elf" ||
                    rules["explicitly_non_mortal_races"][1].asString() != "high_elf" ||
                    !rules["explicitly_non_mortal_race_source_pages"].isArray() ||
                    rules["explicitly_non_mortal_race_source_pages"].size() != 2 ||
                    rules["explicitly_non_mortal_race_source_pages"][0].asInt() != 17 ||
                    rules["explicitly_non_mortal_race_source_pages"][1].asInt() != 20 ||
                    !rules["controller_size_is_player_character_creation_choice"].isBool() ||
                    rules["controller_size_is_player_character_creation_choice"].asBool() ||
                    !rules["controller_size_assignment"].isString() ||
                    !rules["living_target_will_opposition_text"].isString() ||
                    !rules["living_target_will_threshold_interpretation"].isString() ||
                    !rules["inanimate_levitation_minimum_classes_smaller_than_controller"].isInt() ||
                    rules["inanimate_levitation_minimum_classes_smaller_than_controller"].asInt() != 2 ||
                    !rules["inanimate_levitation_range_feet"].isInt() ||
                    rules["inanimate_levitation_range_feet"].asInt() != 40 ||
                    !rules["larger_object_levitation_requires_will_check"].isBool() ||
                    !rules["larger_object_levitation_requires_will_check"].asBool() ||
                    !rules["larger_object_will_check_scaling"].isString() ||
                    !rules["forced_actions_require_opposed_will"].isBool() ||
                    !rules["forced_actions_require_opposed_will"].asBool() ||
                    !rules["target_may_act_freely_when_control_not_actively_exerted"].isBool() ||
                    !rules["target_may_act_freely_when_control_not_actively_exerted"].asBool() ||
                    !rules["target_scope"].isString() ||
                    rules["target_scope"].asString() != "entire_object_not_portions")
                    throw std::runtime_error("Control rule data must preserve the printed pp. 140–141 costs, durations, target cap, and operation constraints");
            }
            if (effect.id=="divination") {
                const auto& rules=effect.structuredRules;
                if (!rules["normal_base_uri_cost"].isInt() || rules["normal_base_uri_cost"].asInt()!=1 ||
                    !rules["base_past_hours"].isInt() || rules["base_past_hours"].asInt()!=3 ||
                    !rules["base_future_minutes"].isInt() || rules["base_future_minutes"].asInt()!=30 ||
                    !rules["base_distance_miles"].isInt() || rules["base_distance_miles"].asInt()!=1 ||
                    !rules["additional_past_hour_uri_cost"].isInt() || rules["additional_past_hour_uri_cost"].asInt()!=1 ||
                    !rules["additional_future_half_hour_uri_cost"].isInt() || rules["additional_future_half_hour_uri_cost"].asInt()!=1 ||
                    !rules["additional_distance_mile_uri_cost"].isInt() || rules["additional_distance_mile_uri_cost"].asInt()!=1 ||
                    !rules["area_search_mode"].isString() || rules["area_search_mode"].asString()!="area_search" ||
                    !rules["area_search_uri_cost"].isInt() || rules["area_search_uri_cost"].asInt()!=0 ||
                    !rules["area_search_requires_mechanism"].isString() || rules["area_search_requires_mechanism"].asString()!="area_of_effect" ||
                    !rules["area_base_duration_minutes"].isInt() || rules["area_base_duration_minutes"].asInt()!=10 ||
                    !rules["area_duration_increment_minutes"].isInt() || rules["area_duration_increment_minutes"].asInt()!=10 ||
                    !rules["area_duration_increment_uri_cost"].isInt() || rules["area_duration_increment_uri_cost"].asInt()!=1 ||
                    !rules["outside_normal_range_result"].isString() || rules["outside_normal_range_result"].asString()!="direction_only_no_exact_location" ||
                    !rules["source_page"].isInt() || rules["source_page"].asInt()!=141 || effect.minimumUriCost!=1)
                    throw std::runtime_error("Divination rule data must preserve the printed p. 141 ranges, AoE alternative, duration, and direction-only limit");
            }
            if (effect.id=="displacement") {
                const auto& rules=effect.structuredRules;
                const auto& modes=rules["modes"];
                const auto& sizes=rules["size_classes"];
                if (!modes.isArray() || modes.size()!=2 || modes[0].asString()!="target_displacement" ||
                    modes[1].asString()!="sigil_self_displacement" || !sizes.isArray() || sizes.size()!=7 ||
                    !rules["maximum_target_size_classes_larger_than_user"].isInt() || rules["maximum_target_size_classes_larger_than_user"].asInt()!=1 ||
                    !rules["base_target_range_feet"].isInt() || rules["base_target_range_feet"].asInt()!=15 ||
                    !rules["target_base_uri_cost"].isInt() || rules["target_base_uri_cost"].asInt()!=2 ||
                    !rules["target_range_increment_feet"].isInt() || rules["target_range_increment_feet"].asInt()!=15 ||
                    !rules["target_range_increment_uri_cost"].isInt() || rules["target_range_increment_uri_cost"].asInt()!=1 ||
                    !rules["sigil_self_displacement_base_uri_cost"].isInt() || rules["sigil_self_displacement_base_uri_cost"].asInt()!=3 ||
                    !rules["sigil_required_mechanism"].isString() || rules["sigil_required_mechanism"].asString()!="sigil" ||
                    !rules["sigil_range_source"].isString() || rules["sigil_range_source"].asString()!="mechanism_maximum_range" ||
                    !rules["sigil_delay_rounds"].isInt() || rules["sigil_delay_rounds"].asInt()!=0 ||
                    !rules["sigil_requires_aspect_scope_target"].isBool() || !rules["sigil_requires_aspect_scope_target"].asBool() ||
                    !rules["sigil_user_must_be_on_within_or_adjacent_to_same_manner_entity"].isBool() ||
                    !rules["sigil_user_must_be_on_within_or_adjacent_to_same_manner_entity"].asBool() ||
                    !rules["source_page"].isInt() || rules["source_page"].asInt()!=141 || effect.minimumUriCost!=2)
                    throw std::runtime_error("Displacement rule data must preserve the printed p. 141 targeting, range, cost, and Sigil conditions");
                static const std::array<const char*,7> expectedSizes{"miniscule","tiny","small","medium","large","huge","colossal"};
                for (Json::ArrayIndex i=0;i<sizes.size();++i)
                    if (!sizes[i].isString() || sizes[i].asString()!=expectedSizes[i])
                        throw std::runtime_error("Displacement size classes must use the canonical size order");
            }
            loaded.push_back(std::move(effect));
        }
        static const std::set<std::string> expected{
            "blessing", "cloak",        "conjuration_illusion", "control", "cure",      "curse",
            "damage",   "displacement", "divination",           "drain",   "evocation", "projection",
            "summon",   "transmutation"};
        if (ids != expected)
            throw std::runtime_error("Thaumaturgy effect catalog must define all core effects");
        const auto summon=std::find_if(loaded.begin(),loaded.end(),[](const auto& item){return item.id=="summon";});
        if (summon==loaded.end() || summon->cantripAllowed)
            throw std::runtime_error("Summon effect must be marked unavailable to cantrips");
        if (summon->sourcePage!=142 || summon->minimumUriCost!=-1) // Target attribute makes its price variable, not a fixed floor.
            throw std::runtime_error("Summon must retain its p. 142 target-dependent cost rather than a fixed Uri minimum");
        {
            const auto& rules=summon->structuredRules;
            const auto& methods=rules["typical_target_location_methods"];
            const auto& formula=rules["uri_cost_formula"];
            if (!rules["target_location_required_before_recitation"].isBool() ||
                !rules["target_location_required_before_recitation"].asBool() || !methods.isArray() ||
                methods.size() != 2 || !methods[0].isString() || methods[0].asString() != "projection" ||
                !methods[1].isString() || methods[1].asString() != "divination" ||
                !rules["other_target_location_methods_not_excluded"].isBool() ||
                !rules["other_target_location_methods_not_excluded"].asBool() ||
                !rules["standing_bond_target_location_exception"].isString() ||
                rules["standing_bond_target_location_exception"].asString() !=
                    "preexisting_relationship_pact_or_other_bond_with_specific_entity" ||
                !rules["standing_bond_circumstances_must_stand"].isBool() ||
                !rules["standing_bond_circumstances_must_stand"].asBool() ||
                !rules["opposed_check_required_after_target_located"].isBool() ||
                !rules["opposed_check_required_after_target_located"].asBool() ||
                !rules["opposed_check_attribute"].isString() || rules["opposed_check_attribute"].asString() != "will" ||
                !rules["creature_instinctively_resists_unnatural_summoning"].isBool() ||
                !rules["creature_instinctively_resists_unnatural_summoning"].asBool() ||
                !rules["standing_bond_opposed_check_interaction"].isString() ||
                rules["standing_bond_opposed_check_interaction"].asString() != "opposed_will_still_required" ||
                !rules["summoned_duration"].isString() || rules["summoned_duration"].asString() != "indefinite" ||
                !rules["under_reciter_control"].isBool() || rules["under_reciter_control"].asBool() ||
                !rules["may_return_to_sphere_of_origin_at_will"].isBool() ||
                !rules["may_return_to_sphere_of_origin_at_will"].asBool() || !formula.isObject() ||
                !formula["attribute"].isString() || formula["attribute"].asString() != "target_highest_attribute" ||
                !formula["numerator"].isInt() || formula["numerator"].asInt() != 1 || !formula["denominator"].isInt() ||
                formula["denominator"].asInt() != 2 || !formula["rounding"].isString() ||
                formula["rounding"].asString() != "up" || !formula["cost_is_target_dependent"].isBool() ||
                !formula["cost_is_target_dependent"].asBool() ||
                !formula["fixed_cost_at_character_creation"].isBool() ||
                !formula["fixed_cost_at_character_creation"].asBool() || !rules["source_page"].isInt() ||
                rules["source_page"].asInt() != 142)
                throw std::runtime_error("Summon rule data must preserve the printed p. 142 location, Will, outcome, and variable-cost rules without inventing a fixed price");
        }
        const auto transmutation=std::find_if(loaded.begin(),loaded.end(),[](const auto& item){return item.id=="transmutation";});
        if (transmutation==loaded.end() || transmutation->sourcePage!=143 || transmutation->minimumUriCost!=2)
            throw std::runtime_error("Transmutation must preserve its p. 143 source and 2-Uri minimum");
        {
            const auto& rules=transmutation->structuredRules;
            const auto& sizes=rules["target_size_classes"];
            const auto& domains=rules["reshapable_domains"];
            const auto& costs=rules["size_class_target_uri_cost"];
            const auto& permanent=rules["permanent_transformation_types"];
            static const std::array<const char*,6> expectedSizes{"miniscule","tiny","small","medium","large","huge"};
            bool sizeSequenceValid=sizes.isArray() && sizes.size()==expectedSizes.size();
            if (sizeSequenceValid) for (Json::ArrayIndex i=0;i<sizes.size();++i)
                sizeSequenceValid=sizeSequenceValid && sizes[i].isString() && sizes[i].asString()==expectedSizes[i];
            if (!sizeSequenceValid || !domains.isArray() || domains.size() != 3 || !domains[0].isString() ||
                domains[0].asString() != "matter" || !domains[1].isString() || domains[1].asString() != "energy" ||
                !domains[2].isString() || domains[2].asString() != "concepts" ||
                !rules["matter_type_conversion_permitted"].isBool() ||
                !rules["matter_type_conversion_permitted"].asBool() || !rules["base_uri_cost"].isInt() ||
                rules["base_uri_cost"].asInt() != 2 || !rules["maximum_mortal_target_size"].isString() ||
                rules["maximum_mortal_target_size"].asString() != "huge" || !costs.isObject() ||
                !costs["up_to_medium"].isInt() || costs["up_to_medium"].asInt() != 2 ||
                !costs["large_or_huge"].isInt() || costs["large_or_huge"].asInt() != 4 ||
                !rules["size_class_cost_threshold"].isString() ||
                rules["size_class_cost_threshold"].asString() != "medium" ||
                !rules["area_of_effect_sphere_mode"].isString() ||
                rules["area_of_effect_sphere_mode"].asString() != "area_of_effect_sphere" ||
                !rules["area_of_effect_sphere_requires_mechanism"].isString() ||
                rules["area_of_effect_sphere_requires_mechanism"].asString() != "area_of_effect" ||
                !rules["area_of_effect_sphere_uri_cost"].isInt() ||
                rules["area_of_effect_sphere_uri_cost"].asInt() != 2 ||
                !rules["area_of_effect_sphere_diameter_equals_aoe_diameter"].isBool() ||
                !rules["area_of_effect_sphere_diameter_equals_aoe_diameter"].asBool() || !permanent.isArray() ||
                permanent.size() != 2 || !permanent[0].isString() || permanent[0].asString() != "solid_shape_change" ||
                !permanent[1].isString() || permanent[1].asString() != "matter_type_conversion" ||
                !rules["other_transformations_revert_to_original_form"].isBool() ||
                !rules["other_transformations_revert_to_original_form"].asBool() ||
                !rules["other_base_duration_minutes"].isInt() || rules["other_base_duration_minutes"].asInt() != 30 ||
                !rules["additional_duration_increment_minutes"].isInt() ||
                rules["additional_duration_increment_minutes"].asInt() != 30 ||
                !rules["additional_duration_increment_uri_cost"].isInt() ||
                rules["additional_duration_increment_uri_cost"].asInt() != 1 ||
                !rules["matter_conversion_requires_both_types_within_aspect_purview"].isBool() ||
                !rules["matter_conversion_requires_both_types_within_aspect_purview"].asBool() ||
                !rules["aspect_purview_validation"].isString() ||
                rules["aspect_purview_validation"].asString() != "catalog" ||
                !rules["may_change_object_mass"].isBool() || rules["may_change_object_mass"].asBool() ||
                !rules["may_affect_flesh_of_ensouled_creature"].isBool() ||
                rules["may_affect_flesh_of_ensouled_creature"].asBool() ||
                !rules["ensouled_flesh_exception"].isString() ||
                rules["ensouled_flesh_exception"].asString() !=
                    "reverse_or_prevent_other_transmutation_psalm_or_potion" ||
                !rules["ensouled_flesh_mode_source_page"].isInt() ||
                rules["ensouled_flesh_mode_source_page"].asInt() != 143 || !rules["ensouled_flesh_modes"].isArray() ||
                rules["ensouled_flesh_modes"].size() != 2 || !rules["ensouled_flesh_modes"][0]["id"].isString() ||
                rules["ensouled_flesh_modes"][0]["id"].asString() != "does_not_affect_ensouled_flesh" ||
                !rules["ensouled_flesh_modes"][1]["id"].isString() ||
                rules["ensouled_flesh_modes"][1]["id"].asString() != "reverses_or_prevents_other_transmutation" ||
                !rules["source_page"].isInt() || rules["source_page"].asInt() != 143 ||
                !rules["mechanism_source_page"].isInt() || rules["mechanism_source_page"].asInt() != 144)
                throw std::runtime_error("Transmutation rules must preserve the printed p. 143 costs, duration, size, and restrictions");
        }
        return loaded;
    }();
    return effects;
}

int summonUriCostForTargetHighestAttribute(int targetHighestAttribute) {
    if (targetHighestAttribute<=0) return -1;
    return targetHighestAttribute/2 + targetHighestAttribute%2;
}

const std::vector<std::string>& thaumaturgyAspects() {
    static const std::vector<std::string> aspects=[] {
        std::vector<std::string> result;
        for (const auto& school : thaumaturgySchools())
            result.insert(result.end(),school.aspects.begin(),school.aspects.end());
        return result;
    }();
    return aspects;
}

bool canWritePsalmInSchool(const Character& character, const std::string& school) {
    return character.literate || (character.race=="nymph" && school=="nature");
}

bool canMemorizePsalmInSchool(const Character& character, const std::string& school) {
    return character.literate || (school=="nature" && (character.race=="nymph" || character.race=="wood_elf"));
}

namespace {
std::set<std::string> studyChannels(const Character& c, const PsalmDefinition& psalm) {
    auto aspects = psalm.additionalAspects;
    aspects.push_back(psalm.aspect);
    std::set<std::string> result;
    for (auto& a : aspects) {
        if (std::find(psalm.invocationAspects.begin(), psalm.invocationAspects.end(), a) !=
            psalm.invocationAspects.end()) {
            result.insert("invocation");
            continue;
        }
        for (auto& school : thaumaturgySchools()) {
            if (std::find(school.aspects.begin(), school.aspects.end(), a) != school.aspects.end())
                result.insert(school.id);
        }
    }
    if (c.race == "nymph" && result == std::set<std::string>{"nature"})
        result.clear();
    return result;
}
} // namespace
int cantripStudyCeiling(const Character& c, const PsalmDefinition& psalm) {
    int limit = 2;
    for (auto& id : studyChannels(c, psalm)) {
        auto skill = thaumeStudySkill(c, id);
        limit = std::min(limit, c.attributes[2] + (skill ? skill->bonus : 0) + c.knowledgeSkillPenalty);
    }
    return limit;
}
std::map<std::string, int> requiredCantripRanks(const Character& c) {
    std::map<std::string, int> required;
    for (auto& p : c.characterClass == "ranger" ? c.rangerCantrips : c.cantrips) {
        for (auto& channel : studyChannels(c, p)) {
            auto skill = thaumeStudySkill(c, channel);
            int needed = p.uriCost - c.knowledgeSkillPenalty - (skill ? skill->bonus : 0);
            required[channel] = std::max({required[channel], needed, channel == "invocation" ? 1 : 0});
        }
    }
    return required;
}

bool validateOrdinaryMemorizedPsalms(const Character& character, std::string& error) {
    error.clear();
    if (character.characterClass=="scion") {
        error="Scion Inborn Power psalms use the class-specific memorization rules (Rules.pdf p. 95).";
        return false;
    }
    if (character.memorizedPsalms.size()>5) {
        error="Ordinary memorization is limited to five psalms between short rests (Rules.pdf p. 132).";
        return false;
    }
    std::set<std::string> names;
    for (const auto& psalm : character.memorizedPsalms) {
        if (psalm.name.empty() || psalm.effect.empty() || psalm.uriCost < 0 || !psalm.targetItem.empty() ||
            !names.insert(psalm.signature).second) {
            error =
                "Ordinary memorized psalms need distinct component selections, a effect, a nonnegative cost, and no item-only target.";
            return false;
        }
        std::vector<const ThaumaturgySchool*> schools;
        if (!resolvePsalmSchools(psalm.aspect, psalm.additionalAspects, schools, error) ||
            !validatePsalmMemorizationAccess(character, schools, error) ||
            !validateInvocationAspectSelection(psalm.aspect, psalm.additionalAspects, psalm.invocationAspects, error) ||
            !validatePsalmUseSkillCost(character, schools, psalm.aspect, psalm.additionalAspects,
                                       psalm.invocationAspects, psalm.uriCost, error) ||
            !validatePsalm(character, psalm, false, error))
            return false;
    }
    return true;
}

bool applyStartingScrollPsalm(const Character& character, InventoryItem& scroll,
                              MemorizedPsalm psalm, std::string& error) {
    error.clear();
    if (scroll.id!="scroll" && scroll.id!="enchanted_scroll") {
        error="Written psalms can only be recorded on a parchment scroll."; return false;
    }
    std::vector<const ThaumaturgySchool*> schools;
    if (!resolvePsalmSchools(psalm.aspect, psalm.additionalAspects, schools, error) ||
        !validateInvocationAspectSelection(psalm.aspect, psalm.additionalAspects, psalm.invocationAspects, error) ||
        !validatePsalmWritingAccess(character, schools, psalm.aspect, psalm.additionalAspects, psalm.invocationAspects,
                                    error) ||
        !validatePsalm(character, psalm, false, error))
        return false;
    if (!psalm.targetItem.empty() || psalm.name.empty() || psalm.effect.empty() || psalm.uriCost < 0) {
        error="Writing a scroll psalm requires a name, effect, and nonnegative final Uri cost."; return false;
    }
    if (std::any_of(scroll.writtenPsalms.begin(), scroll.writtenPsalms.end(),
                    [&](const auto& existing) { return existing.signature == psalm.signature; })) {
        error = "A scroll cannot contain duplicate psalms.";
        return false;
    }
    scroll.writtenPsalms.push_back(std::move(psalm));
    return true;
}

const std::vector<SourceDefinition>& sourceDefinitions() {
    static const std::vector<SourceDefinition> definitions=[] {
        const auto path=ruleDataFilePath("thaumaturgy.json");
        std::ifstream input(path);
        if (!input) throw std::runtime_error("Cannot open Thaumaturgy data: "+path.string());
        Json::Value root; input>>root;
        const auto aspects=thaumaturgyAspects();
        std::set<std::string> ids;
        std::vector<SourceDefinition> loaded;
        for (const auto& item : root["sources"]) {
            if (!item["id"].isString() || !item["name"].isString() || !item["aspect"].isString() || !item["talents_per_ep"].isInt())
                throw std::runtime_error("Invalid Source definition in thaumaturgy.json");
            SourceDefinition source{item["id"].asString(),item["name"].asString(),item["aspect"].asString(),item["talents_per_ep"].asInt()};
            if (source.id.empty() || source.name.empty() || source.talentsPerEp<=0 ||
                EncumbranceSubunitsPerEp%source.talentsPerEp!=0 ||
                !ids.insert(source.id).second || std::find(aspects.begin(),aspects.end(),source.aspect)==aspects.end())
                throw std::runtime_error("Invalid or duplicate Source definition: "+source.id);
            loaded.push_back(std::move(source));
        }
        if (loaded.empty()) throw std::runtime_error("No Source definitions are configured");
        return loaded;
    }();
    return definitions;
}

const std::vector<PotionDefinition>& potionDefinitions() {
    static const std::vector<PotionDefinition> definitions=[] {
        const auto path=ruleDataFilePath("potions.json");
        std::ifstream input(path);
        if (!input) throw std::runtime_error("Cannot open potion data: "+path.string());
        Json::Value root; input>>root;
        std::vector<PotionDefinition> loaded;
        std::set<std::string> ids;
        for (const auto& item : root["potions"]) {
            if (!item["id"].isString() || !item["name"].isString() || !item["delivery"].isString() || !item["effect"].isString())
                throw std::runtime_error("Invalid potion definition in potions.json");
            PotionDefinition potion{item["id"].asString(),item["name"].asString(),item["delivery"].asString(),item["effect"].asString()};
            if (potion.id.empty() || potion.name.empty() || potion.delivery.empty() || potion.effect.empty() || !ids.insert(potion.id).second)
                throw std::runtime_error("Invalid or duplicate potion definition: "+potion.id);
            loaded.push_back(std::move(potion));
        }
        if (loaded.size()!=25) throw std::runtime_error("Expected all 25 prepared potion definitions from Rules.pdf pp. 166-169");
        return loaded;
    }();
    return definitions;
}

bool isClassAllowed(const std::string& race, const std::string& characterClass) {
    if (std::none_of(raceDefinitions().begin(), raceDefinitions().end(), [&](const auto& r) { return r.id == race; }) ||
        std::find(classDefinitions().begin(), classDefinitions().end(), characterClass) == classDefinitions().end())
        return false;
    if (characterClass == "berserker")
        return race != "high_elf" && race != "golem" && race != "atlantean" && race != "sarophu";
    if (characterClass == "scion")
        return race != "atlantean" && race != "golem";
    return true;
}

int selectedClassAbilityPoints(const Character& c, const std::string& ability) {
    const auto selected=std::find_if(c.classAbilitySelections.begin(),c.classAbilitySelections.end(),
        [&](const auto& entry){return entry.name==ability;});
    return selected==c.classAbilitySelections.end()?0:selected->points;
}

namespace {
long long uriFatigueThreshold(const Character& c) {
    return 5LL+c.uriThresholdModifier+selectedClassAbilityPoints(c,"Cheat Sheet");
}

int carriedEncumbranceEach(const Character& c, const InventoryItem& owned, const EquipmentDefinition& definition) {
    if (c.characterClass=="warrior" && selectedClassAbilityPoints(c,"Conditioning")>0 &&
        definition.category=="armor")
        return (owned.encumbranceEach+1)/2;
    return owned.encumbranceEach;
}
} // namespace

bool validateRaceCreation(const Character& c, std::string& error) {
    const auto race=std::find_if(raceDefinitions().begin(),raceDefinitions().end(),[&](const auto& d){return d.id==c.race;});
    if (race==raceDefinitions().end()) { error="Unknown character race."; return false; }
    if (c.racialFeatures.size()!=race->features.size()) { error="Character racial feature records do not match the selected race catalog."; return false; }
    for (std::size_t i=0;i<race->features.size();++i) {
        const auto& expected=race->features[i];
        const auto& actual=c.racialFeatures[i];
        if (actual.id!=expected.id || actual.name!=expected.name || actual.rule!=expected.rule) {
            error="Character racial feature record was altered or reordered: "+expected.id; return false;
        }
    }
    const std::map<std::string, std::set<std::string>> racialChoiceKeys{
        {"wood_elf", {"animal_bond_species"}},
        {"drakari", {"heartfire_aspect"}},
        {"high_elf", {"thaumetic_study_bonus_school"}},
        {"atlantean", {"specialized_function", "specialized_skill_bonus"}},
        {"orc", {"guardian_spirit"}},
        {"sarophu", {"cordyceps_entourage"}}};
    const auto expectedChoices=racialChoiceKeys.find(c.race);
    for (const auto& [key,value] : c.racialChoices) {
        if (value.empty() || expectedChoices==racialChoiceKeys.end() || !expectedChoices->second.contains(key)) {
            error="Character contains an unknown, empty, or race-inapplicable racial choice: "+key; return false;
        }
    }
    int total=0, positiveShift=0, negativeShift=0;
    for (std::size_t i=0;i<c.attributes.size();++i) {
        const int value=c.attributes[i];
        if (value<1 || value>15) { error="Player character attributes must remain between 1 and 15."; return false; }
        total+=value;
        const int delta=value-race->attributes[i];
        if (delta>0) positiveShift+=delta; else negativeShift-=delta;
    }
    const int baseTotal=std::accumulate(race->attributes.begin(),race->attributes.end(),0);
    if (total!=baseTotal || positiveShift!=negativeShift || positiveShift>2) {
        error="Race attributes may only be changed by reallocating up to two points from the racial array."; return false;
    }
    if (c.canUseUri==race->noUri) { error="Uri use does not match the selected race."; return false; }
    const int expectedPainTolerance=race->painTolerance+selectedClassAbilityPoints(c,"Sturdy");
    if (c.uriThresholdModifier!=race->uriThresholdModifier || c.painTolerance!=expectedPainTolerance) {
        error="Race/class pain tolerance or Uri fatigue threshold does not match the selected character."; return false;
    }
    if (c.knowledgeSkillPenalty!=(c.race=="golem"?-3:0)) { error="Knowledge skill penalty does not match the selected race."; return false; }
    const int expectedEncumbranceBonus=race->encumbranceBonus+(c.characterClass=="warrior"?3:0);
    if (c.encumbranceBonus!=expectedEncumbranceBonus) { error="Race/class encumbrance bonus does not match the selected character."; return false; }
    std::set<std::string> spoken(c.languages.begin(),c.languages.end());
    if (spoken.size()!=c.languages.size()) { error="Spoken language selections cannot contain duplicates."; return false; }
    if (!race->speakableLanguages.empty())
        for (const auto& language : spoken)
            if (std::find(race->speakableLanguages.begin(),race->speakableLanguages.end(),language)==race->speakableLanguages.end()) {
                error="The selected race can only speak its catalogued language(s); other languages may only be understood."; return false;
            }
    std::set<std::string> fixed(race->languages.begin(),race->languages.end());
    for (const auto& language : fixed) if (!spoken.contains(language)) { error="A language granted by the selected race is missing."; return false; }
    for (const auto& language : fixed) spoken.erase(language);
    std::set<std::string> selectedByRace;
    std::map<std::string,std::string> selectedByLanguageChoice;
    for (const auto& group : race->languageChoices) {
        auto allowedOptions=group.options;
        for (const auto& dependency : race->languageChoiceDependencies) {
            if (dependency.dependentChoice!=group.label) continue;
            const auto prerequisite=selectedByLanguageChoice.find(dependency.prerequisiteChoice);
            if (prerequisite==selectedByLanguageChoice.end()) { error="A dependent racial language choice has no selected prerequisite."; return false; }
            const auto allowed=dependency.allowedOptionsByPrerequisite.find(prerequisite->second);
            if (allowed==dependency.allowedOptionsByPrerequisite.end()) { error="The prerequisite racial language choice has no corresponding regional language."; return false; }
            allowedOptions.erase(std::remove_if(allowedOptions.begin(),allowedOptions.end(),[&](const auto& option){
                return std::find(allowed->second.begin(),allowed->second.end(),option)==allowed->second.end();
            }),allowedOptions.end());
        }
        for (int n=0;n<group.count;++n) {
            const auto selected=std::find_if(spoken.begin(),spoken.end(),[&](const auto& language){
                return std::find(allowedOptions.begin(),allowedOptions.end(),language)!=allowedOptions.end()&&!selectedByRace.contains(language);
            });
            if (selected==spoken.end()) { error="Race language choices are missing, outside their catalogued options, or inconsistent with the selected regional language pair."; return false; }
            selectedByRace.insert(*selected);
            selectedByLanguageChoice[group.label]=*selected;
        }
    }
    std::set<std::string> understood(c.understoodLanguages.begin(),c.understoodLanguages.end());
    if (understood.size()!=c.understoodLanguages.size()) { error="Understood language selections cannot contain duplicates."; return false; }
    std::set<std::string> classLanguageSelections;
    for (const auto& language : c.classLanguages) {
        if (language.empty() || !classLanguageSelections.insert(language).second || selectedByRace.contains(language) ||
            std::find(race->understoodLanguages.begin(),race->understoodLanguages.end(),language)!=race->understoodLanguages.end()) {
            error="Class-granted language is empty, duplicated, or already granted as understood by the selected race."; return false;
        }
        const auto languageDefinition=std::find_if(languageDefinitions().begin(),languageDefinitions().end(),[&](const auto& item){return item.name==language;});
        if (languageDefinition==languageDefinitions().end()) { error="A class-granted language must exist in the language catalog."; return false; }
        const bool raceAllowsSpeech=race->speakableLanguages.empty() ||
            std::find(race->speakableLanguages.begin(),race->speakableLanguages.end(),language)!=race->speakableLanguages.end();
        const bool shouldBeSpoken=languageDefinition->speakable && raceAllowsSpeech;
        if (spoken.contains(language)!=shouldBeSpoken || understood.contains(language)==shouldBeSpoken) {
            error=shouldBeSpoken ? "A speakable class-granted language must be stored as spoken only." :
                "A nonverbal or race-unspeakable class-granted language must be stored as understood only.";
            return false;
        }
        if (shouldBeSpoken) selectedByRace.insert(language);
    }
    if (selectedByRace.size()!=spoken.size()) { error="Character has a spoken language not granted by race or class creation."; return false; }
    std::set<std::string> expectedUnderstood(race->understoodLanguages.begin(),race->understoodLanguages.end());
    for (const auto& language : c.classLanguages)
        if (!spoken.contains(language)) expectedUnderstood.insert(language);
    const bool hasLinguist=c.characterClass=="magus" && std::any_of(c.classAbilitySelections.begin(),c.classAbilitySelections.end(),
        [](const auto& selection){return selection.tier==1&&selection.name=="Linguist";});
    if (hasLinguist) {
        const auto selected=c.classChoices.find("linguist_languages");
        if (selected!=c.classChoices.end()) expectedUnderstood.insert(selected->second.begin(),selected->second.end());
    }
    if (understood.size()!=c.understoodLanguages.size()||understood!=expectedUnderstood) {
        error="Understood languages do not match the selected race's granted languages."; return false;
    }
    std::set<std::string> companionSources;
    for (const auto& companion : c.companions) {
        if (companion.species.empty() || companion.quantity<=0 || companion.source.empty() || !companionSources.insert(companion.source).second) {
            error="Starting companions need a unique recognized source, species, and positive quantity."; return false;
        }
        const auto& source = companion.source;
        const bool ranger = source == "ranger_wildling";
        const bool cohort = source == "sarophu_cordyceps";
        const auto options = companionOptions(source, companion.habitatBiome);
        if (std::find(options.begin(), options.end(), companion.profile) == options.end() || source == "mount" ||
            companion.species != companion.profile ||
            companion.quantity != gameCatalog()["profiles"][companion.profile]["quantity"].asInt() ||
            (cohort ? !companion.name.empty() : !hasNonWhitespaceCharacter(companion.name)) ||
            (cohort && c.race != "sarophu") || (source == "wood_elf_animal_bond" && c.race != "wood_elf") ||
            (source == "orc_guardian_spirit" && c.race != "orc") ||
            (ranger ? c.characterClass != "ranger" : !companion.biome.empty() || !companion.habitatBiome.empty())) {
            error = "Invalid starting companion profile or source.";
            return false;
        }
    }
    for (const auto& bonus : race->bonuses) {
        std::string skillId=bonus.skill, specialization=bonus.specialization;
        if (skillId=="choose") {
            const auto choice=c.racialChoices.find("specialized_skill_bonus");
            if (choice==c.racialChoices.end()) { error="Race requires a selected skill for its racial bonus."; return false; }
            skillId=choice->second;
            if (skillId.ends_with(".")) {
                error = "Invalid skill.";
                return false;
            }
            if (const auto dot=skillId.find('.');dot!=std::string::npos) { specialization=skillId.substr(dot+1); skillId.resize(dot); }
        } else if (specialization=="choose") {
            const auto choice=c.racialChoices.find("thaumetic_study_bonus_school");
            if (choice==c.racialChoices.end()) { error="Race requires a selected Thaumetic Study school for its racial bonus."; return false; }
            specialization=choice->second;
        }
        if (!isValidSkillSelection(skillId,specialization)) { error="Race contains an invalid selected skill specialization."; return false; }
        const auto skill=std::find_if(c.skills.begin(),c.skills.end(),[&](const auto& item){return item.id==skillId&&item.specialization==specialization;});
        if (skill==c.skills.end() || skill->bonus<bonus.points) { error="A required racial skill bonus is missing or below its catalogued value."; return false; }
    }
    if (c.race=="wood_elf") {
        const auto companion=std::find_if(c.companions.begin(),c.companions.end(),[](const auto& x){return x.source=="wood_elf_animal_bond";});
        const auto species=c.racialChoices.find("animal_bond_species");
        if (companion==c.companions.end() || companion->species.empty() || companion->name.empty() || companion->quantity!=1 ||
            species==c.racialChoices.end() || species->second!=companion->species) {
            error="Wood Elves require their lifelong animal companion."; return false;
        }
    } else if (c.race=="drakari") {
        const auto aspect=c.racialChoices.find("heartfire_aspect");
        const auto& aspects=heartfireAspects();
        if (aspect==c.racialChoices.end() || std::find(aspects.begin(),aspects.end(),aspect->second)==aspects.end()) {
            error="Drakari require one valid elemental Heartfire aspect."; return false;
        }
    } else if (c.race=="atlantean") {
        const auto function=c.racialChoices.find("specialized_function");
        const auto bonus=c.racialChoices.find("specialized_skill_bonus");
        auto allowed = purposeOptions(bonus == c.racialChoices.end() ? "" : bonus->second);
        if (function == c.racialChoices.end() || std::find(allowed.begin(),allowed.end(),function->second)==allowed.end() ||
            bonus == c.racialChoices.end()) {
            error="Atlanteans require a defined specialized function and skill bonus."; return false;
        }
        std::string id=bonus->second, specialization;
        if (const auto dot=id.find('.'); dot!=std::string::npos) { specialization=id.substr(dot+1); id=id.substr(0,dot); }
        const auto skill=std::find_if(c.skills.begin(),c.skills.end(),[&](const auto& item){return item.id==id && item.specialization==specialization;});
        if (skill==c.skills.end() || skill->bonus<2) { error="Atlantean selected skill does not contain its +2 racial bonus."; return false; }
    } else if (c.race=="orc") {
        auto id = c.racialChoices.find("guardian_spirit");
        if (id == c.racialChoices.end() || std::none_of(c.companions.begin(), c.companions.end(), [&](auto& x) {
                return x.source == "orc_guardian_spirit" && x.profile == id->second;
            })) {
            error = "Choose one guardian spirit template.";
            return false;
        }
    } else if (c.race=="sarophu") {
        const auto entourage=c.racialChoices.find("cordyceps_entourage");
        const auto companion=std::find_if(c.companions.begin(),c.companions.end(),[](const auto& x){return x.source=="sarophu_cordyceps";});
        if (entourage == c.racialChoices.end() || companion == c.companions.end() ||
            companion->profile != entourage->second) {
            error="Sarophu require the correct starting Cordyceps entourage."; return false;
        }
    }
    return true;
}

bool recordUriExpenditure(Character& c, int amount, std::string& error) {
    error.clear();
    const auto race=std::find_if(raceDefinitions().begin(),raceDefinitions().end(),[&](const auto& item){return item.id==c.race;});
    if (race==raceDefinitions().end()) { error="Cannot spend Uri for an unknown character race."; return false; }
    if (!c.canUseUri || race->noUri) { error="This character cannot spend Uri."; return false; }
    if (amount<=0) { error="Uri expenditure must be a positive whole number."; return false; }
    if (c.uriSpentTowardFatigue<0 || c.fatigue<0) { error="Character has invalid Uri fatigue state."; return false; }
    if (c.uriThresholdModifier!=race->uriThresholdModifier) { error="Character Uri threshold does not match its race."; return false; }
    const long long threshold=uriFatigueThreshold(c);
    if (threshold<=0 || threshold>std::numeric_limits<int>::max() || c.uriSpentTowardFatigue>=threshold) {
        error="Character has an invalid Uri fatigue threshold state."; return false;
    }
    const long long total=static_cast<long long>(c.uriSpentTowardFatigue)+amount;
    const long long fatigueGained=total/threshold;
    if (fatigueGained>std::numeric_limits<int>::max()-c.fatigue) { error="Uri expenditure exceeds supported fatigue capacity."; return false; }
    c.fatigue+=static_cast<int>(fatigueGained);
    c.uriSpentTowardFatigue=static_cast<int>(total%threshold);
    return true;
}

bool exchangeResourcesForCurrency(Character& c, const std::string& currencyId, int resourcePoints, std::string& error) {
    error.clear();
    if (!validCurrencyId(currencyId) || resourcePoints<0 || resourcePoints>c.resources || c.resources<0) {
        error = "Currency exchange needs a catalogued currency and a resource amount within the remaining budget.";
        return false;
    }
    const int units=resourcePoints/4;
    if (units==0) return true;
    int* balance=nullptr;
    if (currencyId=="silver") balance=&c.silver;
    else balance=&c.otherCurrencies[currencyId];
    if (*balance<0 || units>std::numeric_limits<int>::max()-*balance) {
        error="Currency balance exceeds the supported amount.";
        return false;
    }
    *balance+=units;
    c.resources-=units*4;
    return true;
}

bool absorbOrcSolarEnergy(Character& c, int hours, bool exposedToSunlight, std::string& error) {
    error.clear();
    if (c.race!="orc") { error="Only Orc characters can store solar energy."; return false; }
    if (hours<=0 || c.solarEnergy<0 || c.solarEnergy>10) { error="Solar absorption needs positive hours and a valid reserve."; return false; }
    if (!exposedToSunlight) { error="Orc solar energy can only be absorbed while exposed to sunlight."; return false; }
    c.solarEnergy=static_cast<int>(std::min<long long>(10,static_cast<long long>(c.solarEnergy)+hours));
    return true;
}

bool useOrcSolarEnergy(Character& c, OrcSolarEffect effect, OrcSolarEffectResult& result, std::string& error) {
    error.clear();
    result={};
    if (c.race!="orc") { error="Only Orc characters can spend solar energy."; return false; }
    if (c.solarEnergy<0 || c.solarEnergy>10) { error="Orc solar-energy reserve is invalid."; return false; }
    switch (effect) {
    case OrcSolarEffect::StrengthRoll: result.energySpent=5; result.rollBonus=1; break;
    case OrcSolarEffect::FocusRoll: result.energySpent=5; result.rollBonus=1; break;
    case OrcSolarEffect::SpeedRoll: result.energySpent=5; result.rollBonus=1; break;
    case OrcSolarEffect::RecoverFatigue:
        if (c.fatigue<=0) { error="There is no fatigue to recover."; return false; }
        result.energySpent=5; break;
    case OrcSolarEffect::LightDamage: result.energySpent=1; result.damageType="light"; break;
    case OrcSolarEffect::ElectricDamage: result.energySpent=1; result.damageType="electric"; break;
    case OrcSolarEffect::StandOnUnsupportedSurface: result.energySpent=1; result.durationMinutes=10; break;
    case OrcSolarEffect::ClingToSurface: result.energySpent=1; break;
    case OrcSolarEffect::StrengthenObject: result.energySpent=1; break;
    case OrcSolarEffect::EruptLiquid: result.energySpent=1; result.liquidVolumeCubicFeet=1; break;
    }
    if (c.solarEnergy<result.energySpent) { error="Insufficient Orc solar energy for the selected effect."; result={}; return false; }
    c.solarEnergy-=result.energySpent;
    if (effect==OrcSolarEffect::RecoverFatigue) --c.fatigue;
    return true;
}

bool validateClassProgression(const Character& c, std::string& error) {
    if (c.level!=1) { error="This validator checks level-1 character creation only."; return false; }
    const auto raceDefinition=std::find_if(raceDefinitions().begin(),raceDefinitions().end(),[&](const auto& item){return item.id==c.race;});
    if (raceDefinition==raceDefinitions().end()) { error="Unknown race while validating class progression."; return false; }
    const auto cls=std::find_if(classDetails().begin(),classDetails().end(),[&](const auto& d){return d.id==c.characterClass;});
    if (cls==classDetails().end()) { error="Unknown character class."; return false; }
    if (!isClassAllowed(c.race,c.characterClass)) { error="This class is not available to the selected race."; return false; }
    if (c.coreAbility!=cls->coreAbility) { error="Character core ability does not match the selected class."; return false; }
    if (c.characterClass!="nomad" && !c.classLanguages.empty()) {
        error="Only Nomads receive a Well-Traveled class language."; return false;
    }
    for (const auto& [choice,values] : c.classChoices) {
        const bool allowed=(c.characterClass=="magus" && (choice=="prodigy_specialization" || choice=="linguist_languages")) ||
                           (c.characterClass=="nomad" && (choice=="varied_experience" || choice=="cultural_immersion_language")) ||
                           (c.characterClass=="berserker" && (choice=="berserk_attributes" || choice=="whirlwind_howl_aspect"));
        if (!allowed || values.empty()) { error="Character contains an invalid or empty class creation choice."; return false; }
    }
    for (const auto& starting : cls->startingAbilities) {
        if (std::find(c.abilities.begin(),c.abilities.end(),starting)==c.abilities.end()) {
            error="A required class starting ability is missing: "+starting; return false;
        }
    }
    if (c.classAbilitySelections.size()!=1) { error="A level-1 character must spend exactly one class ability point."; return false; }
    const auto& selection=c.classAbilitySelections.front();
    if (selection.tier!=1 || selection.points!=1) { error="Level-1 class ability selection must be one point in a tier-one ability."; return false; }
    const auto tenet=cls->tierOneAbilities.find(selection.tenet);
    if (tenet==cls->tierOneAbilities.end() || std::find(tenet->second.begin(),tenet->second.end(),selection.name)==tenet->second.end()) {
        error="Selected ability does not belong to the selected class tenet."; return false;
    }
    if (c.tenets.size()!=3) { error="A level-1 character must choose exactly three class tenets."; return false; }
    std::set<std::string> chosenTenets;
    for (const auto& tenet : c.tenets) {
        if (std::find(cls->tenets.begin(),cls->tenets.end(),tenet)==cls->tenets.end() || !chosenTenets.insert(tenet).second) {
            error="Chosen class tenets must be three distinct tenets from the selected class."; return false;
        }
    }
    if (!chosenTenets.contains(selection.tenet)) { error="Purchased ability must belong to one of the three chosen tenets."; return false; }
    std::map<std::string,int> expectedAbilities, actualAbilities;
    for (const auto& starting : cls->startingAbilities) ++expectedAbilities[starting];
    ++expectedAbilities[selection.name];
    for (const auto& ability : c.abilities) ++actualAbilities[ability];
    if (actualAbilities!=expectedAbilities) { error="Character ability list does not match the class's granted and purchased abilities."; return false; }
    if (c.characterClass=="ranger") {
        const std::vector<std::string> biomes{"forest & jungle","desert & grasslands","marine & coastal","arctic & tundra","swamp & marsh","mountains & caves"};
        if (std::find(biomes.begin(),biomes.end(),c.wildernessBiome)==biomes.end()) { error="Ranger must choose one valid Wildling biome pair."; return false; }
        if (!isValidSkillSelection("creature_study",c.favoritePrey)) { error="Ranger must select a valid Favorite Prey category."; return false; }
        const auto wildlingCount=std::count_if(c.companions.begin(),c.companions.end(),[](const auto& companion){return companion.source=="ranger_wildling";});
        const auto companion=std::find_if(c.companions.begin(),c.companions.end(),[](const auto& item){return item.source=="ranger_wildling";});
        if (wildlingCount!=1 || companion==c.companions.end() || companion->species.empty() || companion->name.empty() || companion->biome!=c.wildernessBiome) {
            error="Ranger Wildling requires one named beast companion from the selected biome."; return false;
        }
        const auto habitatOptions=wildlingBiomeMembers(c.wildernessBiome);
        if (std::find(habitatOptions.begin(), habitatOptions.end(), companion->habitatBiome) == habitatOptions.end()) {
            error="Ranger Wildling companion habitat must be one member of the selected biome pair (Rules.pdf p. 75)."; return false;
        }
        const bool hasNatureBond=selection.name=="Nature Bond";
        if ((hasNatureBond && c.rangerCantrips.size()!=static_cast<std::size_t>(selection.points)) ||
            (!hasNatureBond && !c.rangerCantrips.empty())) {
            error=hasNatureBond ? "Nature Bond requires one Nature cantrip per rank." : "Ranger cantrips are only valid with Nature Bond.";
            return false;
        }
        std::set<std::string> rangerCantripNames;
        for (const auto& cantrip : c.rangerCantrips) {
            std::vector<const ThaumaturgySchool*> schools;
            if (!resolvePsalmSchools(cantrip.aspect,cantrip.additionalAspects,schools,error)) return false;
            if (cantrip.name.empty() || cantrip.effect.empty() ||
                !rangerCantripNames.insert(cantrip.signature).second || schools.size() != 1 ||
                schools.front()->id != "nature" || cantrip.uriCost < 0 || cantrip.uriCost > 2) {
                error =
                    "Nature Bond cantrips require distinct component selections, effects, aspects all belonging to Nature, and base costs no greater than 2 Uri.";
                return false;
            }

            if (!validatePsalm(c, cantrip, true, error))
                return false;
            if (!canMemorizePsalmInSchool(c,"nature")) {
                error="Nature Bond designates cantrips when memorizing psalms; Wood Elves and Nymphs may memorize Nature psalms without literacy (Rules.pdf pp. 24, 47)."; return false;
            }
            if (!validateInvocationAspectSelection(cantrip.aspect,cantrip.additionalAspects,cantrip.invocationAspects,error) ||
                !validatePsalmUseSkillCost(c,schools,cantrip.aspect,cantrip.additionalAspects,cantrip.invocationAspects,cantrip.uriCost,error)) return false;
        }
    }
    if (c.characterClass=="prophet") {
        if (c.commandments.size() < 3 || c.commandments.size() > 5 ||
            std::any_of(c.commandments.begin(), c.commandments.end(),
                        [](const auto& item) { return !gameCatalog()["presets"]["commandments"].isMember(item); }) ||
            std::set<std::string>(c.commandments.begin(), c.commandments.end()).size() != c.commandments.size()) {
            error="Prophets must define three to five non-empty commandments."; return false;
        }
    }
    if (c.characterClass=="nomad") {
        if (c.classLanguages.size()!=1 ||
            (std::find(c.languages.begin(),c.languages.end(),c.classLanguages.front())==c.languages.end() &&
             std::find(c.understoodLanguages.begin(),c.understoodLanguages.end(),c.classLanguages.front())==c.understoodLanguages.end())) {
            error="Nomad Well-Traveled ability requires one additional language."; return false;
        }
        const auto language=std::find_if(languageDefinitions().begin(),languageDefinitions().end(),[&](const auto& item){return item.name==c.classLanguages.front();});
        if (language==languageDefinitions().end()) {
            error="Nomad Well-Traveled must select a catalogued language."; return false;
        }
        const auto choices=c.classChoices.find("varied_experience");
        if (choices==c.classChoices.end() || choices->second.size()!=3) { error="Nomads must choose three skills for Varied Experience."; return false; }
        std::set<std::string> selected;
        for (const auto& value : choices->second) {
            std::string id=value, specialization;
            if (const auto dot=value.find('.');dot!=std::string::npos) { id=value.substr(0,dot); specialization=value.substr(dot+1); }
            const std::string normalized=id+(specialization.empty()?"":"."+specialization);
            if (value != normalized || !selected.insert(normalized).second ||
                !isValidSkillSelection(id, specialization)) {
                error = "Nomad Varied Experience choices must be three distinct valid skills.";
                return false;
            }
            const auto skill=std::find_if(c.skills.begin(),c.skills.end(),[&](const auto& item){return item.id==id&&item.specialization==specialization;});
            if (skill==c.skills.end() || skill->bonus<2) { error="Each Nomad Varied Experience skill must have its +2 bonus ranks."; return false; }
        }
        const bool hasCulturalImmersion=selection.name=="Cultural Immersion";
        const auto immersion=c.classChoices.find("cultural_immersion_language");
        if (hasCulturalImmersion!=(immersion!=c.classChoices.end()) ||
            (hasCulturalImmersion && (immersion->second.size()!=1 || immersion->second.front().empty()))) {
            error=hasCulturalImmersion ? "Cultural Immersion requires one contacted language choice." : "A Cultural Immersion language is only valid when that ability is selected.";
            return false;
        }
        if (hasCulturalImmersion &&
            std::none_of(languageDefinitions().begin(), languageDefinitions().end(),
                         [&](auto& l) { return l.speakable && l.name == immersion->second.front(); })) {
            error = "Invalid language.";
            return false;
        }
        if (hasCulturalImmersion) {
            const auto race=std::find_if(raceDefinitions().begin(),raceDefinitions().end(),[&](const auto& item){return item.id==c.race;});
            if (race!=raceDefinitions().end() && !race->speakableLanguages.empty() &&
                std::find(race->speakableLanguages.begin(),race->speakableLanguages.end(),immersion->second.front())==race->speakableLanguages.end()) {
                error="This race can only speak its catalogued language(s), so Cultural Immersion cannot add the selected spoken language.";
                return false;
            }
        }
    }
    if (c.characterClass=="scion") {
        if (std::find(thaumaturgyAspects().begin(),thaumaturgyAspects().end(),c.thaumaturgyAspect)==thaumaturgyAspects().end()) {
            error="Scions must choose one valid Thaumaturgy aspect for Inborn Power."; return false;
        }
        const auto inbornSchool=std::find_if(thaumaturgySchools().begin(),thaumaturgySchools().end(),[&](const auto& school) {
            return std::find(school.aspects.begin(),school.aspects.end(),c.thaumaturgyAspect)!=school.aspects.end();
        });
        if (inbornSchool==thaumaturgySchools().end() || !canMemorizePsalmInSchool(c,inbornSchool->id)) {
            error="Memorizing Inborn Power psalms requires literacy, except that Wood Elves and Nymphs may memorize Nature psalms without literacy (Rules.pdf pp. 24, 47)."; return false;
        }
        const int expandedMind=selection.name=="Expanded Mind" ? selection.points : 0;
        if (c.memorizedPsalms.size()!=static_cast<std::size_t>(5+expandedMind)) {
            error="Scions must select five memorized psalms, plus any additional slots granted by Expanded Mind."; return false;
        }
        std::set<std::string> names;
        for (const auto& psalm : c.memorizedPsalms) {
            if (psalm.name.empty() || psalm.effect.empty() || !names.insert(psalm.signature).second) {
                error = "Scion psalms need distinct component selections and a defined effect.";
                return false;
            }

            if (!validatePsalm(c, psalm, false, error))
                return false;
            if (!psalm.targetItem.empty() || !psalm.invocationAspects.empty() || psalm.aspect != c.thaumaturgyAspect ||
                !psalm.additionalAspects.empty()) {
                error="Every Scion psalm must use only the single aspect chosen for Inborn Power."; return false;
            }
            if (psalm.uriCost<0) { error="Scion memorized psalms cannot have a negative base Uri cost."; return false; }
        }
        const bool selectedSoulbound=selection.name=="Soulbound Sword";
        if (selectedSoulbound!=c.soulboundSwordPsalm.has_value()) {
            error=selectedSoulbound ? "Soulbound Sword requires its additional item psalm." : "A Soulbound Sword psalm is only valid when that ability is selected.";
            return false;
        }
        if (c.soulboundSwordPsalm) {
            const auto& psalm=*c.soulboundSwordPsalm;
            if (psalm.name.empty() || psalm.effect.empty() || psalm.targetItem.empty() ||
                !psalm.invocationAspects.empty() || psalm.aspect != c.thaumaturgyAspect ||
                !psalm.additionalAspects.empty() || psalm.uriCost < 0) {
                error =
                    "Soulbound Sword requires a named, nonnegative-cost psalm for the Scion aspect and an item to conjure or bless.";
                return false;
            }

            if (!validatePsalm(c, psalm, false, error))
                return false;
            if (std::any_of(c.memorizedPsalms.begin(), c.memorizedPsalms.end(),
                            [&](const auto& known) { return known.signature == psalm.signature; })) {
                error="The Soulbound Sword psalm must be distinct from the Scion's memorized psalms."; return false;
            }
        }
    }
    if (c.characterClass!="scion" && c.soulboundSwordPsalm) {
        error="Only Scions who select Soulbound Sword may store its additional psalm."; return false;
    }
    if (c.characterClass=="magus") {
        const auto choices=c.classChoices.find("prodigy_specialization");
        if (choices==c.classChoices.end() || choices->second.size()!=1 || !isValidSkillSelection("thaumetic_study",choices->second.front())) {
            error="Magi must choose one valid Thaumetic Study specialization for Prodigy."; return false;
        }
        const auto skill=std::find_if(c.skills.begin(),c.skills.end(),[&](const auto& item){return item.id=="thaumetic_study"&&item.specialization==choices->second.front();});
        if (skill==c.skills.end() || skill->bonus<3) { error="Magus Prodigy requires its +3 bonus ranks in the chosen specialization."; return false; }
        if (c.cantrips.size()!=3) { error="Magi must choose exactly three cantrips for Streamlined Calculations."; return false; }
        std::set<std::string> cantripNames;
        for (const auto& cantrip : c.cantrips) {
            if (cantrip.name.empty() || cantrip.effect.empty() || !cantripNames.insert(cantrip.signature).second) {
                error = "Magus cantrips need three distinct component selections.";
                return false;
            }
            std::vector<const ThaumaturgySchool*> schools;
            if (!resolvePsalmSchools(cantrip.aspect, cantrip.additionalAspects, schools, error) ||
                !validatePsalmMemorizationAccess(c, schools, error) ||
                !validateInvocationAspectSelection(cantrip.aspect, cantrip.additionalAspects, cantrip.invocationAspects,
                                                   error) ||
                !validatePsalmUseSkillCost(c, schools, cantrip.aspect, cantrip.additionalAspects,
                                           cantrip.invocationAspects, cantrip.uriCost, error) ||
                !validatePsalm(c, cantrip, true, error))
                return false;
            if (cantrip.uriCost<0 || cantrip.uriCost>2) { error="Magus cantrips must be based on psalms costing 2 Uri or less."; return false; }
        }
        const bool hasLinguist=selection.name=="Linguist";
        const auto languages=c.classChoices.find("linguist_languages");
        if (hasLinguist!=(languages!=c.classChoices.end()) ||
            (hasLinguist && languages->second.size()!=3)) {
            error=hasLinguist?"Linguist requires exactly three additional language selections.":"Linguist language selections are only valid when Linguist is selected.";
            return false;
        }
        if (hasLinguist) {
            std::set<std::string> unique;
            for (const auto& name : languages->second) {
                const auto language=std::find_if(languageDefinitions().begin(),languageDefinitions().end(),[&](const auto& item){return item.name==name;});
                if (language==languageDefinitions().end() || !language->earthly || !language->written ||
                    !unique.insert(name).second ||
                    std::find(c.languages.begin(),c.languages.end(),name)!=c.languages.end() ||
                    std::find(raceDefinition->understoodLanguages.begin(),raceDefinition->understoodLanguages.end(),name)!=raceDefinition->understoodLanguages.end()) {
                    error="Linguist languages must be three distinct additional Earthly languages with written forms.";
                    return false;
                }
            }
        }
    } else if (!c.cantrips.empty()) {
        error="Only Magi can select Streamlined Calculations cantrips."; return false;
    }
    if (c.characterClass=="berserker") for (const auto& category : {"demons","dragon_kin","thaumar"}) {
        const auto skill=std::find_if(c.skills.begin(),c.skills.end(),[&](const auto& item){return item.id=="creature_study"&&item.specialization==category;});
        if (skill==c.skills.end() || skill->bonus<10) { error="Berserker Monster Hunter requires +10 Creature Study ranks in Demons, Dragon Kin, and Thaumar."; return false; }
    }
    if (c.characterClass=="berserker") {
        const auto choices=c.classChoices.find("berserk_attributes");
        static const std::set<std::string> validAttributes{"focus","endurance","intelligence","speed","will","strength"};
        if (choices==c.classChoices.end() || choices->second.size()!=2 ||
            choices->second[0]==choices->second[1] ||
            !validAttributes.contains(choices->second[0]) || !validAttributes.contains(choices->second[1])) {
            error="Berserkers must choose exactly two distinct attributes to empower."; return false;
        }
        const bool hasWhirlwind=selection.name=="Whirlwind Howl";
        const auto whirlwind=c.classChoices.find("whirlwind_howl_aspect");
        if (hasWhirlwind!=(whirlwind!=c.classChoices.end())) {
            error=hasWhirlwind ? "Whirlwind Howl requires a selected elemental aspect." : "A Whirlwind Howl aspect is only valid when that ability is selected.";
            return false;
        }
        if (hasWhirlwind && (whirlwind->second.size()!=1 ||
            std::find(thaumaturgyAspects().begin(),thaumaturgyAspects().end(),whirlwind->second.front())==thaumaturgyAspects().end())) {
            error="Whirlwind Howl requires one valid Thaumaturgy aspect."; return false;
        }
        const bool hasSearingAnger=selection.name=="Searing Anger";
        if ((hasSearingAnger && c.berserkCantrips.size()!=static_cast<std::size_t>(selection.points)) ||
            (!hasSearingAnger && !c.berserkCantrips.empty())) {
            error=hasSearingAnger ? "Searing Anger requires one cantrip per rank." : "Berserk cantrips are only valid with Searing Anger.";
            return false;
        }
        std::set<std::string> berserkCantripNames;
        for (const auto& cantrip : c.berserkCantrips) {
            std::vector<const ThaumaturgySchool*> schools;
            std::string aspectError;
            if (!resolvePsalmSchools(cantrip.aspect,cantrip.additionalAspects,schools,aspectError)) {
                error=aspectError; return false;
            }
            if (cantrip.name.empty() || cantrip.effect.empty() || !cantrip.invocationAspects.empty() ||
                !berserkCantripNames.insert(cantrip.signature).second || cantrip.uriCost < 0 || cantrip.uriCost > 4) {
                error =
                    "Searing Anger cantrips require distinct component selections, effects, valid aspects, and base costs no greater than 4 Uri.";
                return false;
            }

            if (!validatePsalm(c, cantrip, true, error))
                return false;
        }
    }
    if (c.characterClass!="berserker" && !c.berserkCantrips.empty()) {
        error="Only Berserkers with Searing Anger may select Berserk cantrips."; return false;
    }
    if (c.characterClass!="ranger" && !c.rangerCantrips.empty()) {
        error="Only Rangers with Nature Bond may select Nature Bond cantrips."; return false;
    }
    return true;
}

bool applyTierOneAbilitySelection(Character& c, const std::string& ability, const std::string& tenet,
                                 int points, std::string& error) {
    error.clear();
    if (points!=1) { error="A level-1 character can spend exactly one ability point."; return false; }
    if (!c.classAbilitySelections.empty()) { error="The level-1 class ability point has already been spent."; return false; }
    const auto definition=std::find_if(classDetails().begin(),classDetails().end(),[&](const auto& item){return item.id==c.characterClass;});
    if (definition==classDetails().end()) { error="Unknown class for tier-one ability selection."; return false; }
    if (!isClassAllowed(c.race,c.characterClass)) { error="This class is not available to the selected race."; return false; }
    if (std::find(c.tenets.begin(),c.tenets.end(),tenet)==c.tenets.end()) { error="The ability's tenet must be selected by the character."; return false; }
    const auto found=definition->tierOneAbilities.find(tenet);
    if (found==definition->tierOneAbilities.end() || std::find(found->second.begin(),found->second.end(),ability)==found->second.end()) {
        error="Selected ability does not belong to the chosen class tenet."; return false;
    }
    c.classAbilitySelections.push_back({ability,tenet,1,points});
    c.abilities.push_back(ability);
    if (c.characterClass=="warrior" && ability=="Sturdy") c.painTolerance+=points;
    return true;
}

bool applyClassCreationChoice(Character& c, const std::string& choice, const std::string& value, std::string& error) {
    error.clear();
    std::string skillId, specialization;
    int points=0;
    std::size_t limit=0;
    if (c.characterClass=="magus" && choice=="prodigy_specialization") {
        skillId="thaumetic_study"; specialization=value; points=3; limit=1;
    } else if (c.characterClass=="magus" && choice=="linguist_languages") {
        const auto selection=std::find_if(c.classAbilitySelections.begin(),c.classAbilitySelections.end(),[](const auto& item){return item.tier==1&&item.name=="Linguist";});
        const auto language=std::find_if(languageDefinitions().begin(),languageDefinitions().end(),[&](const auto& item){return item.name==value;});
        if (selection==c.classAbilitySelections.end() || language==languageDefinitions().end() || !language->earthly || !language->written) {
            error="Linguist requires an additional Earthly language with a written form."; return false;
        }
        auto& values=c.classChoices[choice];
        if (values.size()>=3 || std::find(values.begin(),values.end(),value)!=values.end() ||
            std::find(c.languages.begin(),c.languages.end(),value)!=c.languages.end() ||
            std::find(c.understoodLanguages.begin(),c.understoodLanguages.end(),value)!=c.understoodLanguages.end()) {
            error="Choose a distinct additional language not already spoken or understood."; return false;
        }
        values.push_back(value);
        c.understoodLanguages.push_back(value);
        return true;
    } else if (c.characterClass=="nomad" && choice=="varied_experience") {
        if (const auto dot=value.find('.');dot!=std::string::npos) { skillId=value.substr(0,dot); specialization=value.substr(dot+1); }
        else skillId=value;
        points=2; limit=3;
    } else if (c.characterClass=="nomad" && choice=="cultural_immersion_language") {
        if (value.empty()) { error="Cultural Immersion requires a language you have encountered."; return false; }
        const auto language=std::find_if(languageDefinitions().begin(),languageDefinitions().end(),[&](const auto& item){return item.name==value;});
        if (language == languageDefinitions().end() || !language->speakable) {
            error="Cultural Immersion can only teach rough speech in a language with physical speech sounds."; return false;
        }
        const auto race=std::find_if(raceDefinitions().begin(),raceDefinitions().end(),[&](const auto& item){return item.id==c.race;});
        if (race!=raceDefinitions().end() && !race->speakableLanguages.empty() &&
            std::find(race->speakableLanguages.begin(),race->speakableLanguages.end(),value)==race->speakableLanguages.end()) {
            error="This race can only speak its catalogued language(s), so Cultural Immersion cannot add the selected spoken language."; return false;
        }
        auto& values=c.classChoices[choice];
        if (!values.empty()) { error="Cultural Immersion's language has already been selected."; return false; }
        values.push_back(value);
        return true;
    } else if (c.characterClass=="berserker" && choice=="berserk_attributes") {
        static const std::set<std::string> validAttributes{"focus","endurance","intelligence","speed","will","strength"};
        auto& values=c.classChoices[choice];
        if (!validAttributes.contains(value)) { error="Choose a valid attribute to empower when Berserking."; return false; }
        if (values.size()>=2) { error="Berserkers may choose exactly two empowered attributes."; return false; }
        if (std::find(values.begin(),values.end(),value)!=values.end()) { error="Choose two different empowered attributes."; return false; }
        values.push_back(value);
        return true;
    } else if (c.characterClass=="berserker" && choice=="whirlwind_howl_aspect") {
        if (std::find(thaumaturgyAspects().begin(),thaumaturgyAspects().end(),value)==thaumaturgyAspects().end()) {
            error="Choose a valid Thaumaturgy aspect for Whirlwind Howl."; return false;
        }
        auto& values=c.classChoices[choice];
        if (!values.empty()) { error="Whirlwind Howl's aspect has already been selected."; return false; }
        values.push_back(value);
        return true;
    } else { error="That creation choice does not belong to this class."; return false; }
    if (value.ends_with(".") || !isValidSkillSelection(skillId, specialization)) {
        error = "Invalid skill or specialization for the class choice.";
        return false;
    }
    const std::string normalized=(c.characterClass=="magus")?specialization:(skillId+(specialization.empty()?"":"."+specialization));
    auto& values=c.classChoices[choice];
    if (values.size()>=limit) { error="The class choice has already reached its selection limit."; return false; }
    if (std::find(values.begin(),values.end(),normalized)!=values.end()) { error="Choose a different skill for this class feature."; return false; }
    const auto definition=std::find_if(skillDefinitions().begin(),skillDefinitions().end(),[&](const auto& item){return item.id==skillId;});
    auto skill=std::find_if(c.skills.begin(),c.skills.end(),[&](const auto& item){return item.id==skillId&&item.specialization==specialization;});
    if (skill==c.skills.end()) c.skills.push_back({skillId,definition->attribute,0,points,specialization});
    else skill->bonus+=points;
    values.push_back(normalized);
    return true;
}

bool applySoulboundSwordPsalm(Character& c, MemorizedPsalm psalm, const std::string& targetItem, std::string& error) {
    error.clear();
    if (c.characterClass!="scion" || c.classAbilitySelections.size()!=1 || c.classAbilitySelections.front().name!="Soulbound Sword") {
        error="The Soulbound Sword psalm requires a Scion who selected the Soulbound Sword ability."; return false;
    }
    if (c.soulboundSwordPsalm) { error="Soulbound Sword's additional psalm has already been selected."; return false; }
    psalm.targetItem=targetItem;
    if (psalm.name.empty() || psalm.effect.empty() || psalm.targetItem.empty() || !psalm.invocationAspects.empty() ||
        psalm.aspect != c.thaumaturgyAspect || !psalm.additionalAspects.empty() || psalm.uriCost < 0 ||
        std::any_of(
            c.memorizedPsalms.begin(), c.memorizedPsalms.end(),
            [&](const auto& known) { return known.signature == psalm.signature; })) {
        error =
            "Soulbound Sword requires a distinct, named, nonnegative-cost psalm for the Scion aspect and an item to conjure or bless.";
        return false;
    }
    if (!validatePsalm(c, psalm, false, error))
        return false;
    c.soulboundSwordPsalm=std::move(psalm);
    return true;
}

bool applyBerserkerCantrip(Character& c, MemorizedPsalm cantrip, std::string& error) {
    error.clear();
    if (c.characterClass!="berserker" || c.classAbilitySelections.size()!=1 || c.classAbilitySelections.front().name!="Searing Anger") {
        error="Berserk cantrips require a Berserker who selected Searing Anger."; return false;
    }
    const auto limit=static_cast<std::size_t>(c.classAbilitySelections.front().points);
    if (limit==0 || c.berserkCantrips.size()>=limit) { error="Searing Anger has reached its cantrip selection limit."; return false; }
    std::vector<const ThaumaturgySchool*> schools;
    if (!resolvePsalmSchools(cantrip.aspect,cantrip.additionalAspects,schools,error)) return false;
    if (!cantrip.invocationAspects.empty() || cantrip.name.empty() || cantrip.effect.empty() || cantrip.uriCost < 0 ||
        cantrip.uriCost > 4) {
        error = "Berserk cantrips require a name, effect, valid aspects, and base cost from 0 to 4 Uri.";
        return false;
    }
    if (!validatePsalm(c, cantrip, true, error))
        return false;
    if (std::any_of(c.berserkCantrips.begin(), c.berserkCantrips.end(),
                    [&](const auto& existing) { return existing.signature == cantrip.signature; })) {
        error = "Berserk cantrips must be mechanically distinct.";
        return false;
    }
    c.berserkCantrips.push_back(std::move(cantrip));
    return true;
}

bool applyRangerCantrip(Character& c, MemorizedPsalm cantrip, std::string& error) {
    error.clear();
    if (c.characterClass!="ranger" || c.classAbilitySelections.size()!=1 || c.classAbilitySelections.front().name!="Nature Bond") {
        error="Nature Bond cantrips require a Ranger who selected Nature Bond."; return false;
    }
    const auto limit=static_cast<std::size_t>(c.classAbilitySelections.front().points);
    if (limit==0 || c.rangerCantrips.size()>=limit) { error="Nature Bond has reached its cantrip selection limit."; return false; }
    std::vector<const ThaumaturgySchool*> schools;
    if (!resolvePsalmSchools(cantrip.aspect,cantrip.additionalAspects,schools,error)) return false;
    if (cantrip.name.empty() || cantrip.effect.empty() || schools.size()!=1 || schools.front()->id!="nature" ||
        cantrip.uriCost<0 || cantrip.uriCost>2) {
        error =
            "Nature Bond cantrips require a name, effect, aspects all belonging to Nature, and base cost from 0 to 2 Uri.";
        return false;
    }
    if (!validatePsalm(c, cantrip, true, error))
        return false;
    if (!validateInvocationAspectSelection(cantrip.aspect,cantrip.additionalAspects,cantrip.invocationAspects,error) ||
        !validatePsalmUseSkillCost(c,schools,cantrip.aspect,cantrip.additionalAspects,cantrip.invocationAspects,cantrip.uriCost,error)) return false;
    if (std::any_of(c.rangerCantrips.begin(), c.rangerCantrips.end(),
                    [&](const auto& existing) { return existing.signature == cantrip.signature; })) {
        error = "Nature Bond cantrips must be mechanically distinct.";
        return false;
    }
    c.rangerCantrips.push_back(std::move(cantrip));
    return true;
}

bool validateSkillAllocation(const Character& c, int spent, std::string& error) {
    if (spent != 22) { error = "Level 1 characters must allocate exactly 22 skill points."; return false; }
    const auto race=std::find_if(raceDefinitions().begin(),raceDefinitions().end(),[&](const auto& item){return item.id==c.race;});
    if (race==raceDefinitions().end()) { error="Unknown race while validating skill rank limits."; return false; }
    long long purchased = 0;
    std::set<std::pair<std::string,std::string>> uniqueSkills;
    for (const auto& skill : c.skills) {
        if (!isValidSkillSelection(skill.id,skill.specialization)) {
            error="Invalid skill or specialization: "+skill.id;
            if (!skill.specialization.empty()) error+="."+skill.specialization;
            return false;
        }
        if (!uniqueSkills.emplace(skill.id,skill.specialization).second) { error="Duplicate skill entry: "+skill.id; return false; }
        const auto definition=std::find_if(skillDefinitions().begin(),skillDefinitions().end(),[&](const auto& item){return item.id==skill.id;});
        if (definition==skillDefinitions().end() || definition->attribute!=skill.attribute) { error="Skill uses an invalid parent attribute: "+skill.id; return false; }
        if (skill.ranks < 0) { error = "Skill ranks cannot be negative."; return false; }
        if (skill.bonus < 0) { error = "Skill bonus ranks cannot be negative."; return false; }
        purchased += skill.ranks;
        const auto index = static_cast<std::size_t>(skill.attribute);
        const bool hasUncappedRanks=std::find(race->uncappedSkills.begin(),race->uncappedSkills.end(),skill.id)!=race->uncappedSkills.end();
        if (index >= c.attributes.size() || (!hasUncappedRanks && skill.ranks > c.attributes[index])) {
            error = "Purchased skill ranks cannot exceed the associated attribute."; return false;
        }
    }
    if (purchased != spent) { error = "The recorded purchased skill ranks do not match the level-1 skill-point budget."; return false; }
    return true;
}

namespace {
long long encumbranceSubunitsPerItem(const InventoryItem& owned) {
    if (owned.id=="mundane_source") {
        const auto source=std::find_if(sourceDefinitions().begin(),sourceDefinitions().end(),
            [&](const auto& entry){return entry.id==owned.sourceMaterial;});
        if (source!=sourceDefinitions().end() && source->talentsPerEp>0 &&
            EncumbranceSubunitsPerEp%source->talentsPerEp==0)
            return static_cast<long long>(owned.sourceTalents)*(EncumbranceSubunitsPerEp/source->talentsPerEp);
    }
    return static_cast<long long>(owned.encumbranceEach)*EncumbranceSubunitsPerEp;
}

long long multiplySubunits(long long perItem,int quantity) {
    if (perItem<=0 || quantity<=0) return 0;
    if (perItem>std::numeric_limits<long long>::max()/quantity)
        return std::numeric_limits<long long>::max();
    return perItem*quantity;
}

void accumulateSubunits(long long& total,long long amount) {
    if (amount>std::numeric_limits<long long>::max()-total) total=std::numeric_limits<long long>::max();
    else total+=amount;
}
}

bool usesPocketCapacity(const EquipmentDefinition& item) {
    return item.category=="tools" || item.category=="supplies" || item.category=="gear" ||
           item.category=="source" || item.category=="consumable" || item.category=="ammunition";
}
long long itemSubunits(const InventoryItem& item){return encumbranceSubunitsPerItem(item);}
long long fatigueInterval(const Character& c){return uriFatigueThreshold(c);}
int carryLimit(const Character& c){
    auto race=std::find_if(raceDefinitions().begin(),raceDefinitions().end(),[&](auto& r){return r.id==c.race;});
    return 5+c.attributes[5]+(race==raceDefinitions().end()?0:race->encumbranceBonus)+(c.characterClass=="warrior"?3:0);
}

bool validateEquipmentStorage(const Character& c, std::string& error) {
    error.clear();
    std::map<std::string,const EquipmentDefinition*> containers;
    std::map<std::string,long long> containerQuantity, usedEp, usedSlots;
    long long looseEp=0, effectiveLoad=0;
    for (const auto& owned : c.inventory) {
        if (owned.quantity<=0) { error="Inventory quantities must be positive."; return false; }
        const auto definition=std::find_if(equipmentDefinitions().begin(),equipmentDefinitions().end(),[&](const auto& item){return item.id==owned.id;});
        if (definition==equipmentDefinitions().end()) { error="Unknown equipment while validating storage: "+owned.id; return false; }
        if (owned.wornQuantity<0 || owned.wornQuantity>owned.quantity ||
            (definition->category!="armor" && owned.wornQuantity!=0) ||
            (owned.wornQuantity>0 && owned.storage!="person")) {
            error="Worn quantity must be within the item quantity, apply only to armor, and remain stored on the person: "+owned.id;
            return false;
        }
        if (owned.id != "mundane_source" && owned.encumbranceEach != definition->encumbrance) {
            error = "Equipment EP must match the catalog.";
            return false;
        }
        if (!owned.writtenPsalms.empty() && owned.id!="scroll" && owned.id!="enchanted_scroll") {
            error="Recorded psalms can only be stored on parchment scrolls."; return false;
        }
        std::set<std::string> writtenPsalmNames;
        for (const auto& psalm : owned.writtenPsalms) {
            std::vector<const ThaumaturgySchool*> schools;
            if (!resolvePsalmSchools(psalm.aspect, psalm.additionalAspects, schools, error) ||
                !psalm.targetItem.empty() || psalm.name.empty() || psalm.effect.empty() || psalm.uriCost < 0 ||
                !validateInvocationAspectSelection(psalm.aspect, psalm.additionalAspects, psalm.invocationAspects,
                                                   error) ||
                !validatePsalmWritingAccess(c, schools, psalm.aspect, psalm.additionalAspects, psalm.invocationAspects,
                                            error) ||
                !validatePsalm(c, psalm, false, error) || !writtenPsalmNames.insert(psalm.signature).second) {
                if (error.empty()) error="A recorded scroll psalm must have a unique name, defined effect, valid unique aspects, eligible literacy, and a sufficient invested skill in every aspect school.";
                return false;
            }
        }
        if (owned.id=="mundane_source") {
            const auto source=std::find_if(sourceDefinitions().begin(),sourceDefinitions().end(),[&](const auto& item){return item.id==owned.sourceMaterial;});
            if (source==sourceDefinitions().end() || owned.sourceAspect!=source->aspect || owned.sourceTalents<=0 || owned.quantity!=1) {
                error="Mundane Source inventory records require a positive, catalogued talent stack."; return false;
            }
            const long long cost=15LL*owned.sourceTalents+enchantmentSurcharge(owned);
            const long long ep=(static_cast<long long>(owned.sourceTalents)+source->talentsPerEp-1)/source->talentsPerEp;
            if (cost > std::numeric_limits<int>::max() || owned.resourcesEach != cost ||
                ep > std::numeric_limits<int>::max() || owned.encumbranceEach != ep || owned.durability != 0 ||
                owned.enduranceBonus != 0 || owned.minorWoundResistance != 0 || owned.material != "standard" ||
                (!owned.enchantments.empty() && owned.sourceTalents != 1)) {
                error="Mundane Source cost or EP does not match its talent count and catalog entry."; return false;
            }
        } else if (!owned.sourceMaterial.empty() || !owned.sourceAspect.empty() || owned.sourceTalents!=0) {
            error="Source details may only be stored on a mundane Source inventory entry."; return false;
        }
        if (owned.id=="potion") {
            const auto potion=std::find_if(potionDefinitions().begin(),potionDefinitions().end(),[&](const auto& item){return item.id==owned.potionType;});
            if (potion == potionDefinitions().end()) {
                error = "Select a prepared potion.";
                return false;
            }
        } else if (!owned.potionType.empty()) {
            error="Potion type may only be stored on a prepared potion inventory entry."; return false;
        }
        const auto& enchantments = owned.enchantments;
        if (owned.id=="enchanted_scroll" && enchantments.empty()) {
            error="An enchanted scroll requires at least one recorded enchantment."; return false;
        }
        if (!enchantments.empty() && owned.quantity!=1) {
            error="Enchantments require one physical item per inventory record; split stacks before enchanting."; return false;
        }
        const auto intelligence=static_cast<std::size_t>(Attribute::Intelligence);
        for (const auto& enchantment : enchantments) {
            std::vector<const ThaumaturgySchool*> schools;
            std::string aspectError;
            const bool aspectValid=resolvePsalmSchools(enchantment.aspect,enchantment.additionalAspects,schools,aspectError) &&
                !schools.empty() && schools.front()->id==enchantment.school;
            const bool invocationSelectionValid=aspectValid && validateInvocationAspectSelection(
                enchantment.aspect,enchantment.additionalAspects,enchantment.invocationAspects,aspectError);
            const bool schoolAccessValid=invocationSelectionValid && enchantment.uriCost>=0 &&
                validatePsalmSchoolAccess(c,schools,enchantment.aspect,enchantment.additionalAspects,
                    enchantment.invocationAspects,true,owned.id!="scroll" && owned.id!="enchanted_scroll",
                    enchantment.uriCost,aspectError);
            const bool scroll = owned.id == "scroll" || owned.id == "enchanted_scroll";
            if (!schoolAccessValid || !c.canUseUri || enchantment.purchaseCost != 50 ||
                enchantment.creatorWill != c.attributes[static_cast<size_t>(Attribute::Will)] ||
                enchantment.charges < 1 || enchantment.charges > (scroll ? 1 : c.attributes[intelligence]) ||
                enchantment.uriCost > c.attributes[intelligence] || !enchantment.targetItem.empty() ||
                !validatePsalm(c, enchantment, false, error)) {
                if (error.empty())
                    error = aspectError.empty() ? "Invalid starting enchantment" : aspectError;
                return false;
            }
        }
        if (definition->category=="container") {
            if (owned.storage!="person") { error="Containers cannot be stored inside other containers."; return false; }
            containers[owned.id]=&*definition;
            containerQuantity[owned.id]+=owned.quantity;
            if (!definition->requiresMount || !c.mount)
                accumulateSubunits(effectiveLoad,multiplySubunits(encumbranceSubunitsPerItem(owned),owned.quantity));
            continue;
        }
        if (owned.storage=="person") {
            if (usesPocketCapacity(*definition))
                accumulateSubunits(looseEp,multiplySubunits(encumbranceSubunitsPerItem(owned),owned.quantity));
            if (definition->category=="armor") {
                const long long wornEach=carriedEncumbranceEach(c,owned,*definition);
                accumulateSubunits(effectiveLoad,multiplySubunits(wornEach*EncumbranceSubunitsPerEp,owned.wornQuantity));
                accumulateSubunits(effectiveLoad,multiplySubunits(static_cast<long long>(owned.encumbranceEach)*EncumbranceSubunitsPerEp,
                    owned.quantity-owned.wornQuantity));
            } else accumulateSubunits(effectiveLoad,multiplySubunits(encumbranceSubunitsPerItem(owned),owned.quantity));
            continue;
        }
        const auto container=std::find_if(equipmentDefinitions().begin(),equipmentDefinitions().end(),[&](const auto& item){return item.id==owned.storage&&item.category=="container";});
        if (container==equipmentDefinitions().end()) { error="Unknown storage container: "+owned.storage; return false; }
        if (!containerQuantity.contains(owned.storage)) { error="Character does not own the selected storage container: "+owned.storage; return false; }
        if (container->requiresMount && (!c.mount || c.mount->name.empty() || c.mount->profile.empty())) {
            error = "Saddle-bag storage requires a named pack animal from the catalog.";
            return false;
        }
        if (!container->allowedContents.empty() && std::find(container->allowedContents.begin(),container->allowedContents.end(),owned.id)==container->allowedContents.end()) {
            error="Item is not eligible for storage in "+owned.storage+": "+owned.id; return false;
        }
        const long long itemUnits=encumbranceSubunitsPerItem(owned);
        if (container->containerMaxItemEp>0 && itemUnits>static_cast<long long>(container->containerMaxItemEp)*EncumbranceSubunitsPerEp) {
            error="Item exceeds the per-item EP limit for "+owned.storage+": "+owned.id; return false;
        }
        accumulateSubunits(usedEp[owned.storage],multiplySubunits(itemUnits,owned.quantity));
        usedSlots[owned.storage]+=owned.quantity;
        if (container->contentsWeightMode=="half_floor")
            accumulateSubunits(effectiveLoad,multiplySubunits((itemUnits/(2*EncumbranceSubunitsPerEp))*EncumbranceSubunitsPerEp,owned.quantity));
        else if (container->contentsWeightMode=="none" || container->contentsWeightMode=="mount_cargo") {
            // Contents do not add to the wearer's carried load.
        } else accumulateSubunits(effectiveLoad,multiplySubunits(itemUnits,owned.quantity));
    }
    if (looseEp>3*EncumbranceSubunitsPerEp) { error="Loose pocket items exceed the outfit's 3 EP capacity; store items in a suitable container."; return false; }
    for (const auto& [id,quantity] : containerQuantity) {
        const auto& definition=*containers.at(id);
        if (definition.containerCapacityEp>0 && usedEp[id]>static_cast<long long>(definition.containerCapacityEp)*quantity*EncumbranceSubunitsPerEp) {
            error="Contents exceed the EP capacity of "+id+"."; return false;
        }
        if (definition.containerSlots>0 && usedSlots[id]>static_cast<long long>(definition.containerSlots)*quantity) {
            error="Contents exceed the item capacity of "+id+"."; return false;
        }
    }
    const bool hasSaddleBagCargo=std::any_of(c.inventory.begin(),c.inventory.end(),[](const auto& item){return item.storage=="saddle_bags";});
    if (hasSaddleBagCargo && (!c.mount || c.mount->name.empty() || c.mount->profile.empty())) {
        error = "Saddle-bag contents require a named pack animal from the catalog.";
        return false;
    }
    if (c.mount && (!hasSaddleBagCargo || c.mount->name.empty() || c.mount->profile.empty())) {
        error="A mount record must be complete and attached to equipment stored in owned saddle bags."; return false;
    }
    if (c.mount) {
        const auto& profile = gameCatalog()["profiles"][c.mount->profile];
        if (!hasNonWhitespaceCharacter(c.mount->name) || profile["kind"] != "mount" ||
            usedEp["saddle_bags"] > profile["capacity_ep"].asInt() * EncumbranceSubunitsPerEp) {
            error = "Invalid pack animal or cargo exceeds its capacity.";
            return false;
        }
    }
    if (effectiveLoad>std::numeric_limits<int>::max()*EncumbranceSubunitsPerEp) { error="Calculated encumbrance exceeds supported capacity."; return false; }
    return true;
}

long long calculateExactEncumbranceSubunits(const Character& c) {
    long long load=0;
    const std::map<std::string,const EquipmentDefinition*> containers=[&]() {
        std::map<std::string,const EquipmentDefinition*> result;
        for (const auto& definition:equipmentDefinitions()) if (definition.category=="container") result[definition.id]=&definition;
        return result;
    }();
    for (const auto& owned:c.inventory) {
        const auto definition=std::find_if(equipmentDefinitions().begin(),equipmentDefinitions().end(),
            [&](const auto& item){return item.id==owned.id;});
        if (definition==equipmentDefinitions().end() || owned.quantity<=0) continue;
        long long perItem=encumbranceSubunitsPerItem(owned);
        if (definition->category=="container") {
            if (definition->requiresMount && c.mount) continue;
        } else if (owned.storage!="person") {
            const auto container=containers.find(owned.storage);
            if (container==containers.end()) continue;
            if (container->second->contentsWeightMode=="none" || container->second->contentsWeightMode=="mount_cargo") continue;
            if (container->second->contentsWeightMode=="half_floor")
                perItem=(perItem/(2*EncumbranceSubunitsPerEp))*EncumbranceSubunitsPerEp;
        } else if (definition->category=="armor") {
            const long long wornEach=carriedEncumbranceEach(c,owned,*definition);
            accumulateSubunits(load,multiplySubunits(wornEach*EncumbranceSubunitsPerEp,owned.wornQuantity));
            accumulateSubunits(load,multiplySubunits(static_cast<long long>(owned.encumbranceEach)*EncumbranceSubunitsPerEp,
                owned.quantity-owned.wornQuantity));
            continue;
        }
        accumulateSubunits(load,multiplySubunits(perItem,owned.quantity));
    }
    return load;
}

bool recalculateEquipmentEncumbrance(Character& c, std::string& error) {
    if (!validateEquipmentStorage(c,error)) return false;
    const long long load=calculateExactEncumbranceSubunits(c);
    c.totalEncumbrance=static_cast<int>((load+EncumbranceSubunitsPerEp-1)/EncumbranceSubunitsPerEp);
    return true;
}

bool canBuyAtCreation(const Character& c, const EquipmentDefinition& d) {
    return d.basic && !d.automaticClassGrant && d.category!="source" && d.id!="enchanted_scroll" &&
           (d.raceRestriction.empty() || d.raceRestriction==c.race) &&
           (d.classRestriction.empty() || d.classRestriction==c.characterClass);
}

bool purchaseStartingEquipment(Character& character, const std::string& equipmentId, int quantity,
                               const std::string& material, std::string& error, EquipmentPhase phase) {
    error.clear();
    if (quantity<=0) { error="Starting equipment quantity must be positive."; return false; }
    if (character.resources<0) { error="Remaining resources cannot be negative."; return false; }
    const auto definition=std::find_if(equipmentDefinitions().begin(),equipmentDefinitions().end(),
        [&](const auto& item){return item.id==equipmentId;});
    if (definition==equipmentDefinitions().end()) { error="Unknown starting equipment item: "+equipmentId; return false; }
    if (phase==EquipmentPhase::Creation && (!canBuyAtCreation(character,*definition) || material!="standard")) {
        error="Only basic equipment in standard materials can be bought at creation.";
        return false;
    }
    if (definition->automaticClassGrant) {
        error="This item is granted automatically by the selected class and cannot be purchased.";
        return false;
    }
    if (!definition->classRestriction.empty() && definition->classRestriction!=character.characterClass) {
        error="This equipment is restricted to the "+definition->classRestriction+" class.";
        return false;
    }
    // Source purchases have a catalog-dependent talent price and EP calculation.
    if (equipmentId=="mundane_source") {
        error="Mundane Sources require the dedicated Source purchase operation.";
        return false;
    }
    if (!definition->raceRestriction.empty() && definition->raceRestriction!=character.race) {
        error="Character cannot purchase restricted equipment: "+equipmentId;
        return false;
    }

    int materialMultiplier=1;
    if (material=="living_metal") {
        if (character.race!="atlantean" || !definition->livingMetalEligible) {
            error="Living metal is not available for this character or item.";
            return false;
        }
        materialMultiplier=2;
    } else if (material=="adamantine") {
        if (character.race!="dwarf" || !definition->adamantineEligible) {
            error="Adamantine is not available for this character or item.";
            return false;
        }
        materialMultiplier=3;
    } else if (material!="standard") {
        error="Unknown equipment material: "+material;
        return false;
    }

    int encumbranceEach=definition->encumbrance;

    const long long resourcesEach=static_cast<long long>(definition->resources)*materialMultiplier;
    const long long totalCost=resourcesEach*quantity;
    if (definition->resources<0 || resourcesEach>std::numeric_limits<int>::max() ||
        totalCost>character.resources || totalCost>std::numeric_limits<int>::max()) {
        error="Starting equipment is unaffordable or exceeds supported purchase limits.";
        return false;
    }

    InventoryItem purchased;
    purchased.id=definition->id;
    purchased.quantity=quantity;
    purchased.resourcesEach=static_cast<int>(resourcesEach);
    purchased.encumbranceEach=encumbranceEach;
    purchased.durability=definition->durability;
    purchased.enduranceBonus=definition->enduranceBonus;
    purchased.minorWoundResistance=definition->minorWoundResistance;
    purchased.material=material;
    character.inventory.push_back(std::move(purchased));
    character.resources-=static_cast<int>(totalCost);
    return true;
}

bool purchaseMundaneSource(Character& character, const std::string& sourceId,
                           int talentCount, std::string& error, EquipmentPhase phase) {
    error.clear();
    if (phase==EquipmentPhase::Creation) { error="Source is available only during play."; return false; }
    if (talentCount<=0) { error="Mundane Source talent count must be positive."; return false; }
    if (character.resources<0) { error="Remaining resources cannot be negative."; return false; }
    const auto source=std::find_if(sourceDefinitions().begin(),sourceDefinitions().end(),
        [&](const auto& item){return item.id==sourceId;});
    if (source==sourceDefinitions().end()) { error="Unknown mundane Source type: "+sourceId; return false; }
    const long long cost=15LL*talentCount;
    const long long ep=(static_cast<long long>(talentCount)+source->talentsPerEp-1)/source->talentsPerEp;
    if (cost>character.resources || cost>std::numeric_limits<int>::max() || ep>std::numeric_limits<int>::max()) {
        error="Mundane Source purchase is unaffordable or exceeds supported talent/EP limits.";
        return false;
    }
    InventoryItem stack;
    stack.id="mundane_source";
    stack.quantity=1;
    stack.resourcesEach=static_cast<int>(cost);
    stack.encumbranceEach=static_cast<int>(ep);
    stack.sourceMaterial=source->id;
    stack.sourceAspect=source->aspect;
    stack.sourceTalents=talentCount;
    character.inventory.push_back(std::move(stack));
    character.resources-=static_cast<int>(cost);
    return true;
}

bool applyStartingEnchantment(Character& character, InventoryItem& target,
                              const StartingEnchantmentSelection& selection, std::string& error, EquipmentPhase phase) {
    error.clear();
    if (phase==EquipmentPhase::Creation) { error="Enchantments are available only during play."; return false; }
    const auto definition=std::find_if(equipmentDefinitions().begin(),equipmentDefinitions().end(),
        [&](const auto& item){return item.id==target.id;});
    if (definition==equipmentDefinitions().end()) {
        error="Starting enchantments require a catalogued physical item."; return false;
    }
    const auto& existingEnchantments = target.enchantments;
    if (target.quantity!=1) {
        error="Enchant exactly one item at a time; split a stack before applying an enchantment."; return false;
    }
    if (!definition->raceRestriction.empty() && definition->raceRestriction!=character.race) {
        error="Character cannot enchant an item that is ineligible for purchase by the selected race."; return false;
    }
    int materialMultiplier=1;
    if (target.material=="living_metal") {
        if (character.race!="atlantean" || !definition->livingMetalEligible) { error="Living-metal enchantment target is not eligible for this character or item."; return false; }
        materialMultiplier=2;
    } else if (target.material=="adamantine") {
        if (character.race!="dwarf" || !definition->adamantineEligible) { error="Adamantine enchantment target is not eligible for this character or item."; return false; }
        materialMultiplier=3;
    } else if (target.material!="standard") { error="Unknown target equipment material: "+target.material; return false; }
    const long long existingSurcharge=enchantmentSurcharge(target);
    bool targetPropertiesValid=false;
    if (target.id=="mundane_source") {
        const auto source=std::find_if(sourceDefinitions().begin(),sourceDefinitions().end(),[&](const auto& entry){return entry.id==target.sourceMaterial;});
        const long long sourceCost=15LL*target.sourceTalents+existingSurcharge;
        const long long sourceEp=source==sourceDefinitions().end()?0:
            (static_cast<long long>(target.sourceTalents)+source->talentsPerEp-1)/source->talentsPerEp;
        targetPropertiesValid = source != sourceDefinitions().end() && target.sourceTalents == 1 &&
                                target.quantity == 1 && target.sourceAspect == source->aspect &&
                                target.material == "standard" && sourceCost <= std::numeric_limits<int>::max() &&
                                target.resourcesEach == sourceCost && target.encumbranceEach == sourceEp &&
                                target.durability == 0 && target.enduranceBonus == 0 &&
                                target.minorWoundResistance == 0;
    } else {
        const bool encumbranceValid = target.encumbranceEach == definition->encumbrance;
        targetPropertiesValid =
            target.resourcesEach == definition->resources * materialMultiplier + existingSurcharge &&
            encumbranceValid && target.durability == definition->durability &&
            target.enduranceBonus == definition->enduranceBonus &&
            target.minorWoundResistance == definition->minorWoundResistance;
    }
    if (std::any_of(existingEnchantments.begin(),existingEnchantments.end(),[](const auto& entry){return entry.purchaseCost!=50;}) || !targetPropertiesValid) {
        error="Starting enchantment target does not match its catalogued purchase properties."; return false;
    }
    if (target.id=="potion") {
        const auto potion=std::find_if(potionDefinitions().begin(),potionDefinitions().end(),[&](const auto& entry){return entry.id==target.potionType;});
        if (potion == potionDefinitions().end()) {
            error = "Invalid potion.";
            return false;
        }
    }
    if (!character.canUseUri) { error="Starting enchantments require access to Uri."; return false; }
    std::vector<const ThaumaturgySchool*> schools;
    if (!resolvePsalmSchools(selection.aspect,selection.additionalAspects,schools,error)) return false;
    if (schools.empty() || schools.front()->id!=selection.school) {
        error="A starting enchantment's selected school must match its primary psalm aspect."; return false;
    }
    if (!validateInvocationAspectSelection(selection.aspect,selection.additionalAspects,selection.invocationAspects,error)) return false;
    const bool schoolAccessValid=validatePsalmSchoolAccess(character,schools,selection.aspect,selection.additionalAspects,
        selection.invocationAspects,true,target.id!="scroll" && target.id!="enchanted_scroll",selection.uriCost,error);
    if (!schoolAccessValid) return false;
    const auto intelligence=static_cast<std::size_t>(Attribute::Intelligence);
    if (!validatePsalm(character, selection, false, error))
        return false;
    const bool scroll = target.id == "scroll" || target.id == "enchanted_scroll";
    if (selection.uriCost > character.attributes[intelligence] || selection.charges < 1 ||
        selection.charges > (scroll ? 1 : character.attributes[intelligence]) || !selection.targetItem.empty() ||
        character.resources < 50 || target.resourcesEach > std::numeric_limits<int>::max() - 50) {
        error = "Check enchantment cost, charges and available resources.";
        return false;
    }
    auto added = selection;
    added.creatorWill = character.attributes[static_cast<size_t>(Attribute::Will)];
    added.purchaseCost = 50;
    target.enchantments.push_back(std::move(added));
    target.resourcesEach+=50;
    character.resources-=50;
    return true;
}

bool validateEquipmentAllocation(const Character& c, std::string& error, EquipmentPhase phase) {
    if (c.resources<0 || c.silver<0) { error="Resources and silver cannot be negative."; return false; }
    long long otherCurrencyValue=0;
    for (const auto& [currencyId,balance] : c.otherCurrencies) {
        if (!validCurrencyId(currencyId) || currencyId=="silver" || balance<=0) {
            error = "Other currency balances require catalogued IDs and positive amounts.";
            return false;
        }
        otherCurrencyValue+=static_cast<long long>(balance)*4;
    }
    const auto race=std::find_if(raceDefinitions().begin(),raceDefinitions().end(),[&](const auto& item){return item.id==c.race;});
    if (race==raceDefinitions().end()) { error="Cannot validate equipment for an unknown race."; return false; }
    const int expectedBonus=race->encumbranceBonus+(c.characterClass=="warrior"?3:0);
    if (c.encumbranceBonus!=expectedBonus) { error="Race/class encumbrance bonus does not match the selected character."; return false; }
    long long spent=0;
    for (const auto& owned : c.inventory) {
        if (owned.quantity<=0) { error="Inventory quantities must be positive."; return false; }
        const auto definition=std::find_if(equipmentDefinitions().begin(),equipmentDefinitions().end(),[&](const auto& item){return item.id==owned.id;});
        if (definition==equipmentDefinitions().end()) { error="Unknown starting equipment item: "+owned.id; return false; }
        if (phase==EquipmentPhase::Creation && ((!definition->automaticClassGrant && !canBuyAtCreation(c,*definition)) ||
            owned.material!="standard" || !owned.enchantments.empty() || owned.sourceTalents!=0)) {
            error="Only standard basic gear and automatic class grants are allowed at creation: "+owned.id;
            return false;
        }
        if (!definition->classRestriction.empty() && definition->classRestriction!=c.characterClass) {
            error="Class-restricted equipment is not available to the selected class: "+owned.id;
            return false;
        }
        if (definition->automaticClassGrant &&
            (owned.quantity != 1 || owned.resourcesEach != 0 || owned.material != "standard" ||
             owned.encumbranceEach != definition->encumbrance || owned.durability != definition->durability ||
             owned.enduranceBonus != definition->enduranceBonus ||
             owned.minorWoundResistance != definition->minorWoundResistance)) {
            error="Automatically granted class equipment must retain its exact class-granted quantity and properties: "+owned.id;
            return false;
        }
        if (owned.id=="mundane_source") {
            if (owned.quantity!=1 || owned.sourceTalents<=0) { error="Each purchased Source type must be stored as a positive talent stack."; return false; }
            spent+=owned.resourcesEach;
            continue;
        }
        const auto& enchantments = owned.enchantments;
        const long long enchantmentCost=enchantmentSurcharge(owned);
        if (owned.id=="enchanted_scroll" || (owned.id=="scroll" && !enchantments.empty())) {
            if (owned.quantity != 1 || enchantments.empty() ||
                enchantmentCost != 50LL * static_cast<long long>(enchantments.size()) ||
                owned.resourcesEach != definition->resources + enchantmentCost ||
                owned.encumbranceEach != definition->encumbrance || owned.durability != definition->durability ||
                owned.enduranceBonus != definition->enduranceBonus ||
                owned.minorWoundResistance != definition->minorWoundResistance || owned.material != "standard") {
                error="An enchanted scroll costs the catalogued parchment price plus 50 resources per enchantment and must retain catalogued item properties."; return false;
            }
            spent+=owned.resourcesEach;
            continue;
        }
        if (!definition->raceRestriction.empty() && definition->raceRestriction!=c.race) {
            error="Character cannot purchase restricted equipment: "+owned.id; return false;
        }
        int multiplier=1;
        if (owned.material=="living_metal") {
            if (c.race!="atlantean" || !definition->livingMetalEligible) { error="Living metal is not available for this character or item."; return false; }
            multiplier=2;
        } else if (owned.material=="adamantine") {
            if (c.race!="dwarf" || !definition->adamantineEligible) { error="Adamantine is not available for this character or item."; return false; }
            multiplier=3;
        } else if (owned.material!="standard") { error="Unknown equipment material: "+owned.material; return false; }
        const bool encumbranceValid = owned.encumbranceEach == definition->encumbrance;
        if (std::any_of(enchantments.begin(), enchantments.end(),
                        [](const auto& entry) { return entry.purchaseCost != 50; }) ||
            enchantmentCost > std::numeric_limits<int>::max() ||
            owned.resourcesEach != definition->resources * multiplier + enchantmentCost || !encumbranceValid ||
            owned.durability != definition->durability || owned.enduranceBonus != definition->enduranceBonus ||
            owned.minorWoundResistance != definition->minorWoundResistance) {
            error="Stored equipment properties do not match the catalog: "+owned.id; return false;
        }
        spent+=static_cast<long long>(owned.quantity)*owned.resourcesEach;
    }
    for (const auto& definition : equipmentDefinitions()) {
        if (!definition.automaticClassGrant || definition.classRestriction!=c.characterClass) continue;
        const auto count=std::count_if(c.inventory.begin(),c.inventory.end(),[&](const auto& item){return item.id==definition.id;});
        if (count!=1) {
            error="The selected class must possess exactly one automatically granted "+definition.name+".";
            return false;
        }
    }
    if (!validateEquipmentStorage(c,error)) return false;
    Character calculated=c;
    if (!recalculateEquipmentEncumbrance(calculated,error)) return false;
    if (calculated.totalEncumbrance!=c.totalEncumbrance) { error="Recorded total encumbrance does not match the inventory and storage."; return false; }
    // Rules.pdf p. 121 allows a character to exceed the no-penalty carrying
    // capacity; the consequence is disadvantage on physical skills, not an
    // illegal starting character.
    const bool noble=std::any_of(c.traits.begin(),c.traits.end(),[](const auto& trait){return trait.id=="noble";});
    const long long startingBudget=500LL+(noble?500:0);
    if (c.mount) {
        const auto& profile = gameCatalog()["profiles"][c.mount->profile];
        if (!hasNonWhitespaceCharacter(c.mount->name) || profile["kind"] != "mount") {
            error = "Invalid mount.";
            return false;
        }
        spent += profile["price"].asInt();
    }
    if (spent+c.resources+static_cast<long long>(c.silver)*4+otherCurrencyValue!=startingBudget) {
        error="Equipment, remaining resources, and silver do not balance against the starting resource budget."; return false;
    }
    return true;
}

bool validateTraits(const Character& c, std::string& error) {
    if(c.traits.size()<3){error="Choose between three and five traits.";return false;}
    return validateTraitChoices(c,error);
}
bool validateTraitChoices(const Character& c,std::string& error){
    error.clear();
    if(c.traits.size()>5){
        error = "Choose between three and five traits."; return false;
    }
    bool attractive = false, ugly = false, literate = false, illiterate = false;
    std::map<std::string,int> counts;
    for (const auto& t : c.traits) {
        const auto definition=std::find_if(traitDefinitions().begin(),traitDefinitions().end(),[&](const auto& d){return d.id==t.id;});
        if (definition==traitDefinitions().end()) { error="Unknown trait: "+t.id; return false; }
        if (++counts[t.id] > 1 && !definition->repeatable) { error="Trait cannot be selected more than once: "+t.id; return false; }
        if (definition->requiresVariant) {
            if (t.details.size() != 1 || !t.details.contains("variant") ||
                !gameCatalog()["presets"][t.id].isMember(t.details.at("variant"))) {
                error = "Choose a catalogued variant for " + t.id;
                return false;
            }
        } else if (!t.details.empty()) {
            error = "Unexpected trait parameters.";
            return false;
        }
        attractive |= t.id == "attractive"; ugly |= t.id == "ugly";
        literate |= t.id == "literate"; illiterate |= t.id == "illiterate";
    }
    if ((attractive && ugly) || (literate && illiterate)) {
        error = "Attractive/Ugly and Literate/Illiterate are mutually exclusive."; return false;
    }
    const auto race=std::find_if(raceDefinitions().begin(),raceDefinitions().end(),[&](const auto& d){return d.id==c.race;});
    if (race==raceDefinitions().end()) { error="Unknown race while validating literacy traits."; return false; }
    if (literate && race->literate) { error="The Literate trait is only available to races illiterate by default."; return false; }
    if (illiterate && !race->literate) { error="A character already illiterate by race cannot take Illiterate."; return false; }
    const bool expectedLiteracy=literate ? true : (illiterate ? false : race->literate);
    if (c.literate!=expectedLiteracy) { error="Character literacy does not match race and selected literacy traits."; return false; }
    return true;
}

int animalCompanionControlMinimum(const Character& c) {
    long long animalCompanions=0;
    for (const auto& companion : c.companions) {
        if (companion.source=="wood_elf_animal_bond" || companion.source=="ranger_wildling")
            animalCompanions+=std::max(0,companion.quantity);
    }
    if (animalCompanions<=1) return 0;
    return static_cast<int>(std::min<long long>((animalCompanions-1)*5,std::numeric_limits<int>::max()));
}

bool validateAnimalCompanionControl(const Character& c, std::string& error) {
    error.clear();
    const int required=animalCompanionControlMinimum(c);
    if (required==0) return true;
    const auto skill=std::find_if(c.skills.begin(),c.skills.end(),[](const auto& item) {
        return item.id=="animal_handling" && item.specialization.empty();
    });
    const int current=skill==c.skills.end()?0:totalSkillValue(c,*skill);
    if (current<required) {
        error="Rules.pdf p. 107 requires an Animal Handling total of at least "+std::to_string(required)+
            " to control "+std::to_string(required/5+1)+" starting animal companions; current total is "+std::to_string(current)+".";
        return false;
    }
    return true;
}

bool validateCharacterCreation(const Character& c, int skillPointsSpent, std::string& error) {
    error.clear();
    try {designJson(c);} catch(const std::exception& e){error=e.what();return false;}
    const auto genders = genderOptions(c.race);
    if (std::find(genders.begin(),genders.end(),c.sexGenderContext)==genders.end() || c.uri != 0) {
        error = "Invalid identity or starting Uri state.";
        return false;
    }
    if ((c.characterClass != "magus" && !c.cantrips.empty()) ||
        (c.characterClass != "berserker" && !c.berserkCantrips.empty()) ||
        (c.characterClass != "scion" && (c.soulboundSwordPsalm || !c.thaumaturgyAspect.empty())) ||
        (c.characterClass != "prophet" && !c.commandments.empty()) ||
        (c.characterClass != "ranger" &&
         (!c.rangerCantrips.empty() || !c.wildernessBiome.empty() || !c.favoritePrey.empty()))) {
        error = "Class-inapplicable selections.";
        return false;
    }
    if (!hasNonWhitespaceCharacter(c.name)) { error="Character name cannot be empty or whitespace-only."; return false; }
    if (c.level!=1 || c.experience!=0) { error="Character creation produces a level-1 character with zero experience."; return false; }
    if (!validateRaceCreation(c,error)) return false;
    if (!validateSkillAllocation(c, skillPointsSpent, error))
        return false;
    if (!validateStartingSkillBonuses(c, error))
        return false;
    if (!validateClassProgression(c,error)) return false;
    if (c.characterClass!="scion") {
        if (!c.memorizedPsalms.empty()) {
            error="Ordinary psalms are memorized after a short rest (Rules.pdf p. 132); character creation (p. 12) grants no such rest. Only Scion Inborn Power has a starting memorized-psalm selection.";
            return false;
        }
        if (!validateOrdinaryMemorizedPsalms(c,error)) return false;
    }
    if (!validateTraits(c,error)) return false;
    // Rules.pdf p. 107 describes the consequence of exceeding trained-animal
    // control capacity (companions remain friendly but ignore commands); it is
    // not a prerequisite for legally creating a character with companions.
    if (!validateEquipmentAllocation(c,error)) return false;
    if (c.uriSpentTowardFatigue<0 || c.fatigue<0 || c.favor<0) { error="Character has invalid fatigue, Uri remainder, or Favor state."; return false; }
    if (c.fatigue!=0 || c.uriSpentTowardFatigue!=0) { error="A new level-1 character starts without fatigue or prior Uri expenditure."; return false; }
    const int startingFavor=2+(c.characterClass=="prophet"?1:0);
    if (c.favor!=startingFavor) { error="A new character starts with 2 session Favor, plus Lucky Star's Prophet bonus when applicable."; return false; }
    if (c.solarEnergy != 0) {
        error = "Start with zero solar energy.";
        return false;
    }
    const long long uriThreshold=uriFatigueThreshold(c);
    if (uriThreshold<=0 || c.uriSpentTowardFatigue>=uriThreshold) { error="Character Uri remainder is outside its fatigue threshold."; return false; }
    return true;
}

std::vector<std::string> purposeOptions(const std::string& skill) {
    auto ids=presetOptions("specialized");
    std::erase_if(ids,[&](const auto& id) {
        return gameCatalog()["presets"]["specialized"][id]["skill"]!=skill.substr(0,skill.find('.'));
    });
    return ids;
}
std::vector<std::string> genderOptions(const std::string& race) {
    if (race.empty()) return {};
    if (race=="pale_elf" || race=="golem") return {"ungendered"};
    return {"male","female"};
}
Character createCharacter(const std::string& name, const std::string& race,
                          const std::string& characterClass) {
    Character c;
    c.sexGenderContext.clear();
    c.name = name;
    c.race = race;
    c.characterClass = characterClass;
    c.favor=2; // Rules.pdf p. 8: each player begins a session with 2 Favor.
    const auto it = std::find_if(raceDefinitions().begin(), raceDefinitions().end(),
        [&](const auto& def) { return def.id == race; });
    if (it != raceDefinitions().end()) c.attributes = it->attributes;
    const auto cls = std::find_if(classDetails().begin(), classDetails().end(),
        [&](const auto& def) { return def.id == characterClass; });
    if (cls != classDetails().end()) {
        c.coreAbility = cls->coreAbility;
        c.abilities.assign(cls->startingAbilities.begin(), cls->startingAbilities.end());
    }
    auto addBonus = [&](const std::string& id, int points, const std::string& spec = "") {
        const auto def = std::find_if(skillDefinitions().begin(), skillDefinitions().end(),
            [&](const auto& skill) { return skill.id == id; });
        if (def == skillDefinitions().end()) return;
        auto existing = std::find_if(c.skills.begin(), c.skills.end(), [&](const auto& skill) {
            return skill.id == id && skill.specialization == spec;
        });
        if (existing == c.skills.end()) c.skills.push_back({id, def->attribute, 0, points, spec});
        else existing->bonus += points;
    };
    if (it != raceDefinitions().end()) {
        c.literate=it->literate;
        c.canUseUri=!it->noUri;
        c.racialFeatures=it->features;
        for (const auto& language : it->languages)
            if (std::find(c.languages.begin(),c.languages.end(),language)==c.languages.end()) c.languages.push_back(language);
        c.understoodLanguages=it->understoodLanguages;
        c.uriThresholdModifier=it->uriThresholdModifier;
        c.painTolerance=it->painTolerance;
        c.encumbranceBonus=it->encumbranceBonus;
        c.knowledgeSkillPenalty=(race=="golem"?-3:0);
        for (const auto& bonus : it->bonuses) {
            // Choice-backed racial bonuses are added after the player selects a valid
            // skill/specialization. Never expose catalog sentinels as real skills.
            if (bonus.skill=="choose" || bonus.specialization=="choose") continue;
            addBonus(bonus.skill,bonus.points,bonus.specialization);
        }
    }
    for (const auto& bonus : classSkillBonuses(characterClass)) addBonus(bonus.skill,bonus.points,bonus.specialization);
    if (characterClass == "warrior") c.encumbranceBonus+=3;
    else if (characterClass == "prophet") c.favor += 1;
    for (const auto& itemDefinition : equipmentDefinitions()) {
        if (!itemDefinition.automaticClassGrant || itemDefinition.classRestriction!=characterClass) continue;
        InventoryItem item;
        item.id=itemDefinition.id;
        item.quantity=1;
        item.resourcesEach=0;
        item.encumbranceEach=itemDefinition.encumbrance;
        item.durability=itemDefinition.durability;
        item.enduranceBonus=itemDefinition.enduranceBonus;
        item.minorWoundResistance=itemDefinition.minorWoundResistance;
        c.inventory.push_back(std::move(item));
    }
    const auto initialLoad=calculateExactEncumbranceSubunits(c);
    c.totalEncumbrance=static_cast<int>((initialLoad+EncumbranceSubunitsPerEp-1)/EncumbranceSubunitsPerEp);
    return c;
}
}
