#include "thaumaturge/session.hpp"
#include <algorithm>
#include <map>
#include <vector>
#include "thaumaturge/creation.hpp"
#include "thaumaturge/character.hpp"
#include "thaumaturge/serialization.hpp"
#include <iostream>
#include <string>
#include <cctype>
#include <limits>
#include <cstdlib>
#include <optional>
#include <charconv>
#include <filesystem>

static bool parseInteger(const std::string& text, int& value) {
    if (text.empty()) return false;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    return result.ec == std::errc{} && result.ptr == text.data() + text.size();
}

static bool parseLongLong(const std::string& text, long long& value) {
    if (text.empty()) return false;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    return result.ec == std::errc{} && result.ptr == text.data() + text.size();
}

static bool hasNonWhitespaceCharacter(const std::string& text) {
    return std::any_of(text.begin(),text.end(),[](unsigned char ch) {
        return !std::isspace(ch);
    });
}

static std::string choose(const std::string& label, const std::vector<std::string>& options, bool allowDone = false) {
    if (options.empty())
        return {};
    while (true) {
        std::cerr << label << ":\n";
        for (std::size_t i = 0; i < options.size(); ++i) std::cerr << "  " << i + 1 << ") " << options[i] << '\n';
        std::cerr << "Selection: ";
        std::string input;
        if (!std::getline(std::cin, input)) return {};
        if (allowDone && input == "done") return "done";
        try {
            std::size_t n = 0;
            const auto parsed = std::from_chars(input.data(), input.data() + input.size(), n);
            if (parsed.ec != std::errc{} || parsed.ptr != input.data() + input.size()) throw std::invalid_argument("selection");
            if (n > 0 && n <= options.size()) return options[n - 1];
        } catch (...) {}
        std::cerr << "Enter a number from 1 to " << options.size() << ".\n";
    }
}

static std::optional<std::string> promptRequiredText(const std::string& label) {
    while (true) {
        std::cerr << label;
        std::string value;
        if (!std::getline(std::cin,value)) return std::nullopt;
        if (hasNonWhitespaceCharacter(value))
            return value;
        std::cerr << "A non-empty value is required.\n";
    }
}

static std::vector<std::string> psalmAspectOptions(const thaumaturge::Character& character, bool forWriting,
                                                   bool memorized, bool natureOnly=false) {
    using namespace thaumaturge;
    std::vector<std::string> result;
    for (const auto& school : thaumaturgySchools()) {
        if (school.aspects.empty() || (natureOnly && school.id!="nature")) continue;
        if (forWriting) {
            const auto skill=std::find_if(character.skills.begin(),character.skills.end(),[&](const auto& item) {
                return item.id=="thaumetic_study" && item.specialization==school.id;
            });
            const bool direct=skill!=character.skills.end() && skill->ranks>=1;
            if (!direct || !canWritePsalmInSchool(character,school.id)) continue;
        } else if (memorized && !canMemorizePsalmInSchool(character,school.id)) continue;
        result.insert(result.end(),school.aspects.begin(),school.aspects.end());
    }
    return result;
}

static bool collectInvocationAspects(const thaumaturge::Character& character,
                                     const std::vector<std::string>& aspects,
                                     std::vector<std::string>& invocationAspects,
                                     bool allowFutureSkillInvestment=false) {
    using namespace thaumaturge;
    const auto invocation=std::find_if(character.skills.begin(),character.skills.end(),[](const auto& item) {
        return item.id=="thaumetic_study" && item.specialization=="invocation";
    });
    const bool hasInvocation=invocation!=character.skills.end() && invocation->ranks>=1;
    invocationAspects.clear();
    if (!hasInvocation && !allowFutureSkillInvestment) return true;
    std::cerr << "Invocation uses a Source talent for each invoked aspect, in addition to Uri and other Source; this initial talent does not waive the Intelligence check (Rules.pdf pp. 138–139).";
    if (allowFutureSkillInvestment)
        std::cerr
            << " For cantrips selected before skill allocation, required study ranks will be reserved automatically.";
    std::cerr << '\n';
    for (const auto& aspect : aspects) {
        const auto school=std::find_if(thaumaturgySchools().begin(),thaumaturgySchools().end(),[&](const auto& item) {
            return std::find(item.aspects.begin(),item.aspects.end(),aspect)!=item.aspects.end();
        });
        if (school==thaumaturgySchools().end()) return false;
        const auto direct=std::find_if(character.skills.begin(),character.skills.end(),[&](const auto& item) {
            return item.id=="thaumetic_study" && item.specialization==school->id;
        });
        const bool hasDirect=direct!=character.skills.end() && direct->ranks>=1;
        if (!hasDirect && hasInvocation) {
            invocationAspects.push_back(aspect);
            std::cerr << "No invested " << school->id << " rank: " << aspect << " must use Invocation.\n";
            continue;
        }
        if (!hasDirect && !allowFutureSkillInvestment) {
            std::cerr << "No invested " << school->id << " or Invocation rank for " << aspect << "; choose the aspect only after allocating a relevant skill.\n";
            return false;
        }
        const auto mode = choose("Use direct " + school->id + " study or Invocation for aspect " + aspect + "?",
                                 {"Direct school study", "Invocation (one Source talent at use)"});
        if (mode.empty()) return false;
        if (mode.starts_with("Invocation")) invocationAspects.push_back(aspect);
    }
    return true;
}

static bool collectAdditionalAspects(std::vector<std::string>& additional, const std::vector<std::string>& legalAspects,
                                     const std::string& prompt) {
    std::vector<std::string> selected=additional;
    while (true) {
        std::vector<std::string> options{"No additional aspect"};
        for (const auto& aspect : legalAspects)
            if (std::find(selected.begin(), selected.end(), aspect) == selected.end())
                options.push_back(aspect);
        const auto choice=choose(prompt,options);
        if (choice.empty()) return false;
        if (choice=="No additional aspect") return true;
        additional.push_back(choice);
        selected.push_back(choice);
    }
}

static bool selectedPsalmsRequireLiteracy(const thaumaturge::Character& character) {
    using namespace thaumaturge;
    const auto schoolForAspect=[](const std::string& aspect) -> std::string {
        const auto school=std::find_if(thaumaturgySchools().begin(),thaumaturgySchools().end(),[&](const auto& definition) {
            return std::find(definition.aspects.begin(),definition.aspects.end(),aspect)!=definition.aspects.end();
        });
        return school==thaumaturgySchools().end()?std::string{}:school->id;
    };
    if (character.characterClass=="scion" && !character.thaumaturgyAspect.empty()) {
        const auto school=schoolForAspect(character.thaumaturgyAspect);
        return school.empty() || !canMemorizePsalmInSchool(character,school);
    }
    if (character.characterClass=="magus")
        return std::any_of(character.cantrips.begin(),character.cantrips.end(),[&](const auto& psalm) {
            std::vector<std::string> aspects{psalm.aspect};
            aspects.insert(aspects.end(),psalm.additionalAspects.begin(),psalm.additionalAspects.end());
            return std::any_of(aspects.begin(),aspects.end(),[&](const auto& aspect) {
                const auto school=schoolForAspect(aspect);
                return school.empty() || !canMemorizePsalmInSchool(character,school);
            });
        });
    if (character.characterClass=="ranger" && !character.rangerCantrips.empty())
        return !canMemorizePsalmInSchool(character,"nature");
    return false;
}

using namespace thaumaturge;
using Options = std::vector<std::string>;
static std::string selectOption(const std::string& label, const Options& options) {
    if (options.empty())
        throw std::logic_error("No legal choices: " + label);
    auto id = choose(label, options);
    if (id.empty())
        throw std::runtime_error("Input ended.");
    return id;
}
static std::string selectPreset(const std::string& label, const std::string& group, const Options& ids) {
    for (auto& id : ids) {
        const auto& preset = gameCatalog()["presets"][group][id];
        if (preset.isMember("trigger"))
            std::cerr << id << ": " << preset["trigger"].asString() << " -> " << preset["action"].asString() << '\n';
    }
    return selectOption(label, ids);
}
static int number(const std::string& label, int maximum = 10000, int minimum = 0) {
    for (;;) {
        std::cerr << label << " [" << minimum << "-" << maximum << "]: ";
        std::string line;
        int value;
        if (!std::getline(std::cin, line))
            throw std::runtime_error("Input ended.");
        if (parseInteger(line, value) && value >= minimum && value <= maximum)
            return value;
    }
}
static void selectCompanion(Character& c, const std::string& source, const std::string& key,
                            const std::string& habitat = {}) {
    auto ids = companionOptions(source, habitat);
    for (auto& id : ids) {
        auto& data = gameCatalog()["profiles"][id];
        std::cerr << id << ": " << data["ability"].asString() << " • Power " << data["power"];
        if (data.isMember("range_ft"))
            std::cerr << " • " << data["range_ft"] << " ft • Str " << data["attributes"][5] << " • Speed "
                      << data["attributes"][3];
        std::cerr << '\n';
    }
    auto id = selectOption("Choose " + source, ids);
    auto name = source == "sarophu_cordyceps"     ? ""
                : source == "orc_guardian_spirit" ? id
                                                  : promptRequiredText("Companion name: ").value();
    c.companions.push_back(makeCompanion(id, source, name, habitat.empty() ? "" : c.wildernessBiome, habitat));
    if (!key.empty())
        c.racialChoices[key] = id;
}
enum class Book { Scion, Soulbound, Magus, Berserk, Ranger, Written, Scroll, Item };
static PsalmDefinition buildPsalm(const Character& c, Book book) {
    const bool cantrip = book == Book::Magus || book == Book::Berserk || book == Book::Ranger;
    const bool scion = book == Book::Scion || book == Book::Soulbound;
    const bool writing = !scion && !cantrip;
    for (;;) {
        PsalmDefinition p;
        if (scion)
            p.aspect = c.thaumaturgyAspect;
        else {
            auto options = psalmAspectOptions(c, writing, false, book == Book::Ranger);
            p.aspect = selectOption("Primary aspect", options);
            std::erase(options, p.aspect);
            if (!collectAdditionalAspects(p.additionalAspects, options, "Additional aspect (+1 Uri)"))
                throw std::runtime_error("Input ended.");
            Options all = p.additionalAspects;
            all.insert(all.begin(), p.aspect);
            if (book != Book::Berserk && !collectInvocationAspects(c, all, p.invocationAspects, cantrip))
                throw std::runtime_error("No school access.");
        }
        if (book == Book::Soulbound)
            p.targetItem = selectOption("Soulbound weapon", presetOptions("soulbound"));
        int ceiling = cantrip ? (book == Book::Berserk ? 4 : 2) : std::numeric_limits<int>::max();
        if (book == Book::Magus || book == Book::Ranger)
            ceiling = cantripStudyCeiling(c, p);
        if (book == Book::Scroll || book == Book::Item)
            ceiling = c.attributes[2];
        if (book == Book::Item)
            ceiling = std::min(ceiling, minimumPsalmSkill(c, p.aspect, p.additionalAspects, p.invocationAspects));
        if (ceiling <= 0 || int(p.additionalAspects.size()) >= ceiling) {
            std::cerr << "Study or class limit exceeded. Choose fewer aspects or a stronger study channel.\n";
            continue;
        }
        if (ceiling != std::numeric_limits<int>::max())
            std::cerr << "Maximum base cost: " << ceiling << " Uri\n";
        const std::vector<std::pair<std::string, Mechanism>> deliveries = {{"contact", Contact{}},
                                                                           {"projectile", Projectile{}},
                                                                           {"area_of_effect", Area{}},
                                                                           {"rune", Rune{}},
                                                                           {"sigil", Sigil{}}};
        while (true) {
            Options mechanisms;
            if (!p.mechanisms.empty())
                mechanisms.push_back("finish");
            for (const auto& [id, component] : deliveries) {
                if (std::any_of(p.mechanisms.begin(), p.mechanisms.end(),
                                [&](auto& m) { return m.index() == component.index(); }))
                    continue;
                auto trial = p;
                trial.mechanisms.push_back(component);
                if (trial.mechanisms.size() > 1)
                    trial.delivery = Delivery::Series;
                if (!availableEffectCosts(c, trial, cantrip, ceiling).empty())
                    mechanisms.push_back(id);
            }
            if (mechanisms.empty() || (mechanisms.size() == 1 && mechanisms.front() == "finish"))
                break;
            auto id = selectOption("Delivery mechanism", mechanisms);
            if (id == "finish")
                break;
            if (id == "contact")
                p.mechanisms.emplace_back(Contact{});
            if (id == "projectile")
                p.mechanisms.emplace_back(Projectile{number("Extra 40ft increments"),
                                                     selectOption("Precision: allow targeted shots at specific spots (+1 Uri)", {"no", "yes"}) == "yes"});
            if (id == "area_of_effect")
                p.mechanisms.emplace_back(Area{number("Extra 15ft increments")});
            if (id == "rune") {
                auto trigger = selectOption("Rune trigger", {"touch", "approach", "break_seal"});
                p.mechanisms.emplace_back(Rune{trigger == "touch"      ? Trigger::Touch
                                               : trigger == "approach" ? Trigger::Approach
                                                                       : Trigger::BreakSeal});
            }
            if (id == "sigil")
                p.mechanisms.emplace_back(Sigil{});
        }
        if (p.mechanisms.size() > 1)
            p.delivery = Delivery::Series;
        bool retry = false;
        do {
            std::map<std::string, Options> byKind;
            auto& variants = gameCatalog()["variants"];
            const auto costs = availableEffectCosts(c, p, cantrip, ceiling);
            for (const auto& [id, cost] : costs)
                byKind[variants[id]["kind"].asString()].push_back(id);
            if (costs.empty() && p.effects.empty()) {
                std::cerr << "No effect fits this delivery. Rebuild with a lower cost.\n";
                retry = true;
                break;
            }
            Options kinds;
            if (!p.effects.empty())
                kinds.push_back("finish");
            for (auto& [k, v] : byKind)
                kinds.push_back(k);
            kinds.push_back("rebuild");
            auto kind = selectOption("Effect category", kinds);
            if (kind == "finish")
                break;
            if (kind == "rebuild") {
                retry = true;
                break;
            }
            for (const auto& option : byKind[kind])
                std::cerr << option << ": " << costs.at(option) << " Uri total before extras\n";
            auto id = selectOption("Mechanical outcome", byKind[kind]);
            auto carriers=availableDeliveries(c,p,id,cantrip);
            if(carriers.empty())continue;
            auto method=carriers.size()==1?carriers.front():selectOption("Deliver this effect through",carriers);
            auto it=std::find_if(deliveries.begin(),deliveries.end(),[&](auto& item){return item.first==method;});
            auto effect = makeEffect(id,Carrier(it-deliveries.begin()));
            std::visit(
                [&](auto& e) {
                    if constexpr (requires { e.increments; }) {
                        if (id != "blink" && !variants[id]["permanent"].asBool()) {
                            auto unit = kind == "damage" || kind == "cure"           ? "instances (+2 Uri)"
                                        : kind == "evocation"                        ? "actions"
                                        : kind == "displacement"                     ? "15 ft"
                                        : kind == "curse"                            ? "5 minutes"
                                        : kind == "cloak" || kind == "transmutation" ? "30 minutes"
                                                                                     : "hours";
                            e.increments = number(std::string("Extra ") + unit);
                        }
                    }
                },
                effect);
            if (auto d = std::get_if<Divination>(&effect)) {
                if (id == "detect_living")
                    d->areaIncrements = number("Extra 10 minutes");
                else {
                    d->pastHours = number("Extra past hours");
                    d->futureHalfHours = number("Extra future half hours");
                    d->miles = number("Extra miles");
                }
            }
            p.effects.push_back(effect);
            std::string error;
            if (!finalizePsalm(c, p, cantrip, error) || p.uriCost > ceiling) {
                std::cerr << "Invalid components or above Uri limit " << ceiling << ". " << error << '\n';
                p.effects.pop_back();
                continue;
            }
            std::cerr << "Current cost: " << p.uriCost << " Uri\n";
            if (book == Book::Soulbound)
                break;
        } while (true);
        if (retry || p.effects.empty())
            continue;
        if (selectOption("Cosmetic descriptors", {"none", "customize"}) == "customize") {
            auto& catalog = gameCatalog()["descriptors"];
            for (auto& group : catalog.getMemberNames()) {
                Options ids = {"none"};
                for (auto& id : catalog[group])
                    ids.push_back(id.asString());
                auto selected = selectOption(group, ids);
                if (selected != "none")
                    p.descriptors[group] = selected;
            }
        }
        std::string error;
        if (!finalizePsalm(c, p, cantrip, error)) {
            std::cerr << error << '\n';
            continue;
        }
        auto preview = psalmJson(c, p);
        std::cerr << p.name << " • " << p.uriCost << " Uri • aspects +" << preview["aspect_uri"];
        if (preview["invocation_talents"].asInt())
            std::cerr << " • Invocation talents: " << preview["invocation_talents"];
        if (preview["multiphasic_discount"].asInt())
            std::cerr << " • after Multiphasic Casting: " << preview["after_multiphasic"] << " Uri";
        if (preview.isMember("extension_units"))
            std::cerr << " • Scion extension units: " << preview["extension_units"];
        for (auto field : {"effects", "mechanisms"})
            for (auto& x : preview[field])
                std::cerr << " • " << x["id"].asString() << " +" << x["uri"];
        std::cerr << '\n';
        auto decision = selectOption("Confirm psalm", {"accept", "rebuild", "name"});
        if (decision == "accept")
            return p;
        if (decision == "name") {
            std::cerr << "Psalm name (blank keeps the automatic title): ";
            if (!std::getline(std::cin, p.customName)) throw std::runtime_error("Missing psalm name");
            if (finalizePsalm(c, p, cantrip, error)) return p;
            std::cerr << error << '\n';
        }
    }
}
static void classPsalms(Character& c, Book book, int count) {
    auto& list = book == Book::Magus     ? c.cantrips
                 : book == Book::Ranger  ? c.rangerCantrips
                 : book == Book::Berserk ? c.berserkCantrips
                                         : c.memorizedPsalms;
    for (int i = 0; i < count;) {
        auto p = buildPsalm(c, book);
        if (std::any_of(list.begin(), list.end(), [&](auto& x) { return x.signature == p.signature; })) {
            std::cerr << "Choose a distinct psalm.\n";
            continue;
        }
        if (book == Book::Soulbound)
            c.soulboundSwordPsalm = p;
        else
            list.push_back(p);
        ++i;
    }
}
[[maybe_unused]] static bool collectStartingEnchantment(Character& c, InventoryItem& item) {
    if (!c.canUseUri || c.resources < 50 || psalmAspectOptions(c, true, false).empty()) {
        std::cerr << "Requires Uri access, 50 resources and an invested writing school.\n";
        return false;
    }
    bool scroll = item.id == "scroll" || item.id == "enchanted_scroll";
    auto aspects = psalmAspectOptions(c, true, false);
    if (!scroll && std::none_of(aspects.begin(), aspects.end(), [&](auto& a) {
            return minimumPsalmSkill(c, a, {}) >= 1 || minimumPsalmSkill(c, a, {}, {a}) >= 1;
        })) {
        std::cerr << "No study channel can support an enchantment.\n";
        return false;
    }
    ItemEnchantment e;
    static_cast<PsalmDefinition&>(e) = buildPsalm(c, scroll ? Book::Scroll : Book::Item);
    for (auto& school : thaumaturgySchools())
        if (std::find(school.aspects.begin(), school.aspects.end(), e.aspect) != school.aspects.end())
            e.school = school.id;
    if (!scroll)
        e.charges = number("Charges", c.attributes[2], 1);
    std::string error;
    if (!applyStartingEnchantment(c, item, e, error)) {
        std::cerr << error << '\n';
        return false;
    }
    return true;
}
static bool collectStartingScrollPsalms(const Character& c, InventoryItem& scroll) {
    if (psalmAspectOptions(c, true, false).empty())
        return true;
    while (selectOption("Written psalms on this starting scroll", {"finish", "write"}) == "write") {
        std::string error;
        if (!applyStartingScrollPsalm(c, scroll, buildPsalm(c, Book::Written), error))
            std::cerr << error << '\n';
    }
    return true;
}
static void printSkillSelectionOptions() {
    using namespace thaumaturge;
    std::cerr << "Skill IDs/options: ";
    bool first = true;
    for (const auto& definition : skillDefinitions()) {
        auto emit = [&](const std::string& value) {
            if (!first)
                std::cerr << ", ";
            std::cerr << value;
            first = false;
        };
        if (!definition.specializationRequired) {
            emit(definition.id);
        } else if (definition.specializations.empty()) {
            emit(definition.id + ".<category>");
        } else {
            for (const auto& specialization : definition.specializations)
                emit(definition.id + "." + specialization);
        }
    }
    std::cerr << ".\n";
    std::cerr
        << "Creature Study: Constructs appears in the p. 103 skill table but is omitted from the p. 108 prose list; it remains selectable under the table-backed policy.\n";
}

static bool collectPurchasedSkillPoints(thaumaturge::Character& character) {
    using namespace thaumaturge;
    for (const auto& definition : skillDefinitions()) {
        if (definition.specializationRequired)
            continue;
        const auto exists = std::find_if(character.skills.begin(), character.skills.end(), [&](const auto& skill) {
            return skill.id == definition.id && skill.specialization.empty();
        });
        if (exists == character.skills.end())
            character.skills.push_back({definition.id, definition.attribute, 0, 0, {}});
    }
    int remaining = 22;
    for (auto& [school, minimum] : requiredCantripRanks(character)) {
        if (minimum == 0)
            continue;
        auto skill = std::find_if(character.skills.begin(), character.skills.end(),
                                  [&](auto& x) { return x.id == "thaumetic_study" && x.specialization == school; });
        if (skill == character.skills.end())
            character.skills.push_back({"thaumetic_study", Attribute::Intelligence, minimum, 0, school});
        else
            skill->ranks = minimum;
        remaining -= minimum;
        std::cerr << "Reserved " << minimum << " ranks in thaumetic_study." << school << " for cantrips.\n";
    }
    std::cerr << "Allocate remaining skill points. Enter skill id and rank.\n";
    printSkillSelectionOptions();
    if (character.race == "nymph")
        std::cerr
            << "Nymph Youthful Beauty removes the attribute cap on Charisma ranks (Rules.pdf p. 47); the 22-point level-1 skill budget still applies.\n";
    while (remaining > 0) {
        std::cerr << "Remaining " << remaining << "; skills: ";
        std::string skillId;
        if (!std::getline(std::cin, skillId))
            return false;
        if (skillId == "done") {
            std::cerr << "All 22 points must be allocated.\n";
            continue;
        }
        std::string baseId = skillId, specialization;
        if (const auto dot = skillId.find('.'); dot != std::string::npos) {
            baseId = skillId.substr(0, dot);
            specialization = skillId.substr(dot + 1);
        }
        if (skillId.ends_with(".") || !isValidSkillSelection(baseId, specialization)) {
            std::cerr << "Use a valid specialization, e.g. creature_study.beasts or craft.smithing.\n";
            continue;
        }
        auto skill = std::find_if(character.skills.begin(), character.skills.end(), [&](const auto& item) {
            return item.id == baseId && item.specialization == specialization;
        });
        if (skill == character.skills.end()) {
            const auto definition = std::find_if(skillDefinitions().begin(), skillDefinitions().end(),
                                                 [&](const auto& item) { return item.id == baseId; });
            if (definition == skillDefinitions().end()) {
                std::cerr << "Unknown skill id.\n";
                continue;
            }
            character.skills.push_back({baseId, definition->attribute, 0, 0, specialization});
            skill = std::prev(character.skills.end());
        }
        const int attribute = character.attributes[static_cast<std::size_t>(skill->attribute)];
        const auto race = std::find_if(raceDefinitions().begin(), raceDefinitions().end(),
                                       [&](const auto& item) { return item.id == character.race; });
        const bool uncapped = race != raceDefinitions().end() &&
                              std::find(race->uncappedSkills.begin(), race->uncappedSkills.end(), skill->id) !=
                                  race->uncappedSkills.end();
        if (!uncapped && skill->ranks >= attribute) {
            std::cerr << "Skill is already at its attribute cap.\n";
            continue;
        }
        while (true) {
            std::cerr << "Ranks to add: ";
            std::string value;
            if (!std::getline(std::cin, value))
                return false;
            int ranks = 0;
            if (!parseInteger(value, ranks)) {
                std::cerr << "Enter a whole number.\n";
                continue;
            }
            if (ranks <= 0 || ranks > remaining || (!uncapped && skill->ranks + ranks > attribute)) {
                std::cerr << "Invalid rank count or attribute cap exceeded.\n";
                continue;
            }
            skill->ranks += ranks;
            remaining -= ranks;
            break;
        }
    }
    return true;
}

int main(int argc, char** argv) try {
    using namespace thaumaturge;
    const std::filesystem::path executablePath=std::filesystem::absolute(argv[0]).lexically_normal();
    const auto installedDataPath=(executablePath.parent_path().parent_path()/THAUMATURGE_INSTALL_DATA_RELATIVE).lexically_normal();
    const auto buildDataPath=(executablePath.parent_path()/"data").lexically_normal();
    std::error_code filesystemError;
    if (std::filesystem::is_regular_file(installedDataPath/"races.json",filesystemError))
        setRuleDataDirectory(installedDataPath.string());
    else if (std::filesystem::is_regular_file(buildDataPath/"races.json",filesystemError))
        setRuleDataDirectory(buildDataPath.string());
    gameCatalog();
    if (argc == 2 && std::string(argv[1]) == "--validate") {
        Json::Value saved;
        Json::CharReaderBuilder reader;
        std::string errors;
        reader["rejectDupKeys"] = true;
        reader["failIfExtra"] = true;
        if (!Json::parseFromStream(reader, std::cin, &saved, &errors))
            throw std::invalid_argument(errors);
        std::cout << serialize(fromJsonValidated(saved)) << "\n";
        return 0;
    }
    const bool variantAttributes = argc > 1 && std::string(argv[1]) == "--variant-attributes";
    std::string name;
    while (true) {
        std::cerr << "Character name: ";
        if (!std::getline(std::cin,name)) return 1;
        if (hasNonWhitespaceCharacter(name)) break;
        std::cerr << "Character name cannot be empty or whitespace-only.\n";
    }
    std::vector<std::string> races;
    for (const auto& r : raceDefinitions()) races.push_back(r.name);
    auto raceName = choose("Choose a race", races);
    if (raceName.empty()) return 1;
    const auto& race = *std::find_if(raceDefinitions().begin(), raceDefinitions().end(),
        [&](const auto& r) { return r.name == raceName; });
    const auto genders = genderOptions(race.id);
    auto sexGenderContext = genders.size() == 1 ? genders.front() : selectOption("Gender", genders);
    std::cerr << race.name << " racial features (Rules.pdf p. " << race.sourcePage << "):\n";
    for (const auto& feature : race.features)
        std::cerr << "  - " << feature.name << ": " << feature.rule << '\n';
    auto availableClasses=classDefinitions();
    availableClasses.erase(std::remove_if(availableClasses.begin(),availableClasses.end(),[&](const auto& id){return !isClassAllowed(race.id,id);}),availableClasses.end());
    auto characterClass = choose("Choose a class", availableClasses);
    if (characterClass.empty()) return 1;
    auto character = createCharacter(name, race.id, characterClass);
    character.sexGenderContext=sexGenderContext;
    if (race.id=="high_elf" && characterClass=="magus")
        std::cerr << "High Elf/Magus Grimoire access (Rules.pdf pp. 21, 66, 142): Ethereal Form prevents holding the tome in the physical sphere, and a Projection form has no equipment, so it cannot bring the Grimoire into another sphere. Direct Grimoire recitation is unavailable; eligible memorized psalms remain a separate fallback.\n";
    if (race.id=="high_elf" && characterClass=="assassin") {
        std::cerr << "High Elf/Assassin interaction (Rules.pdf pp. 21, 59–63, 142): Assassinate requires a melee attack, while Ethereal Form prevents direct physical interaction in the physical sphere. Projection to another sphere removes Ethereal Form, but Projection form has no equipment and does not bring the starting loadout. Smoke Bombs, Antivenom, and Explosive Charge require Alchemist's tools; Smoke Bombs and Explosive Charge also use reagents. These remain legal ability choices; preparation/use depends on physical access to the required items and current sphere.\n";
    }
    if (race.id=="high_elf" && characterClass=="warrior")
        std::cerr << "High Elf/Warrior equipment access (Rules.pdf pp. 21, 55–58, 142): physical gear cannot be handled in the physical sphere, and Projection form has no equipment. Equipment-dependent abilities remain legal choices, but the starting loadout does not accompany projection; later acquisition is outside character creation.\n";
    if (race.id=="nymph") {
        std::cerr << "Nymph equipment rules (Rules.pdf pp. 46–47): Nymphs ordinarily wear no clothes or wield weapons. Contact with any tool-worked material/man-made item causes one minor wound every 10 seconds (armor and weapons are explicit examples). Starting purchases remain legal; contact/use may be hazardous.\n";
    }
    if (race.id=="wood_elf") {
        selectCompanion(character, "wood_elf_animal_bond", "animal_bond_species");
    } else if (race.id=="drakari") {
        character.racialChoices["heartfire_aspect"]=choose("Choose the Heartfire element inherited from your dragon parent (no psalm or Uri spent; 1 minor fatigue per 2 points above a 2 Uri equivalent)",heartfireAspects());
        if (character.racialChoices["heartfire_aspect"].empty()) return 1;
    } else if (race.id=="orc") {
        selectCompanion(character, "orc_guardian_spirit", "guardian_spirit");
    } else if (race.id=="sarophu") {
        selectCompanion(character, "sarophu_cordyceps", "cordyceps_entourage");
    }
    if (characterClass=="magus") {
        const std::vector<std::string> schools{"elemental","celestial","arcane","chronomancy","psychomancy","nature","invocation"};
        const auto school=choose("Choose the Thaumetic Study specialization for Prodigy",schools);
        if (school.empty()) return 1;
        std::string choiceError;
        if (!applyClassCreationChoice(character,"prodigy_specialization",school,choiceError)) { std::cerr << choiceError << '\n'; return 1; }
    }
    if (characterClass=="ranger") {
        const std::vector<std::string> biomes{"forest & jungle","desert & grasslands","marine & coastal","arctic & tundra","swamp & marsh","mountains & caves"};
        character.wildernessBiome=choose("Choose the Wildling biome pair",biomes);
        if (character.wildernessBiome.empty()) return 1;
        static const std::map<std::string,std::vector<std::string>> habitatByPair{
            {"forest & jungle",{"forest","jungle"}}, {"desert & grasslands",{"desert","grasslands"}},
            {"marine & coastal",{"marine","coastal"}}, {"arctic & tundra",{"arctic","tundra"}},
            {"swamp & marsh",{"swamp","marsh"}}, {"mountains & caves",{"mountains","caves"}}
        };
        const auto habitatOptions=habitatByPair.at(character.wildernessBiome);
        const auto habitatBiome=choose("Choose which biome in the pair the Wildling beast comes from (Rules.pdf p. 75)",habitatOptions);
        if (habitatBiome.empty()) return 1;
        const auto preySkill=std::find_if(skillDefinitions().begin(),skillDefinitions().end(),[](const auto& skill){return skill.id=="creature_study";});
        const auto preyOptions=preySkill==skillDefinitions().end()?std::vector<std::string>{}:preySkill->specializations;
        character.favoritePrey=choose("Choose Favorite Prey",preyOptions);
        if (character.favoritePrey.empty()) return 1;
        selectCompanion(character, "ranger_wildling", "", habitatBiome);
    } else if (characterClass=="prophet") {
        if (character.race=="pale_elf") {
            std::cerr << "Anointed exception (Rules.pdf pp. 19, 80): Pale Elves cannot ordinarily recite psalms or spend Uri, but Anointed expressly permits characters unable to use Thaumaturgy to recite psalms as prayers. This exception applies only to Favor-powered prayer; ordinary recitation and Uri expenditure remain unavailable.\n";
        }
        auto ids = presetOptions("commandments");
        for (int i = 0; i < 5; ++i) {
            if (i == 3)
                ids.insert(ids.begin(), "finish");
            auto id = selectPreset("Commandment (+1 Favor)", "commandments", ids);
            if (id == "finish")
                break;
            character.commandments.push_back(id);
            std::erase(ids, id);
        }
    } else if (characterClass=="scion") {
        character.thaumaturgyAspect=choose("Choose the single aspect for Scion Inborn Power",thaumaturgyAspects());
        if (character.thaumaturgyAspect.empty()) return 1;
        classPsalms(character, Book::Scion, 5);
    } else if (characterClass=="magus") {
        classPsalms(character, Book::Magus, 3);
    }
    const auto classInfo=std::find_if(classDetails().begin(),classDetails().end(),[&](const auto& c){return c.id==characterClass;});
    if (classInfo!=classDetails().end() && !classInfo->tenets.empty()) {
        auto unchosenTenets=classInfo->tenets;
        for (int i=0;i<3;++i) {
            const auto tenet=choose("Choose class tenet " + std::to_string(i+1) + " of 3",unchosenTenets);
            if (tenet.empty()) return 1;
            character.tenets.push_back(tenet);
            unchosenTenets.erase(std::remove(unchosenTenets.begin(),unchosenTenets.end(),tenet),unchosenTenets.end());
        }
        std::vector<std::string> eligible;
        for (const auto& tenet : character.tenets)
            for (const auto& ability : classInfo->tierOneAbilities.at(tenet)) {
                PsalmDefinition nature;
                nature.aspect = "life";
                if (ability == "Nature Bond" && cantripStudyCeiling(character, nature) < 1)
                    continue;
                eligible.push_back(tenet + ": " + ability);
            }
        if (characterClass=="monk" && (race.id=="high_elf" || race.id=="golem" || race.id=="atlantean")) {
            std::cerr << "This race cannot wield Ki (Rules.pdf p. 84). Monk remains a legal class, but Ki and Ki-dependent abilities are unusable; selecting one records the choice without granting access. Ki-dependent tier-one abilities: Spirit Wave, Expanded Awareness, Imposing Rage.\n";
        }
        const auto chosen=choose("Spend the level-1 ability point on a tier-one ability from the chosen tenets",eligible);
        if (chosen.empty()) return 1;
        const auto separator=chosen.find(": ");
        if (separator==std::string::npos) return 1;
        const auto tenet=chosen.substr(0,separator);
        const auto ability=chosen.substr(separator+2);
        std::string selectionError;
        if (!applyTierOneAbilitySelection(character,ability,tenet,1,selectionError)) {
            std::cerr << selectionError << '\n'; return 1;
        }
        if (race.id=="high_elf" && characterClass=="warrior" &&
            (ability=="Pommel Strike" || ability=="Grounded" || ability=="Deflect" ||
             ability=="Conditioning" || ability=="Unbreakable")) {
            std::cerr << "High Elf/Warrior equipment interaction (Rules.pdf pp. 21, 55–58, 142): this ability depends on physical equipment or tools, which cannot be handled in the physical sphere; Projection form has no equipment. The class and ability choices remain legal, but the starting loadout does not satisfy this prerequisite after projection. Later acquisition remains outside character creation.\n";
        }
        if (race.id=="high_elf" && characterClass=="ranger" && ability=="Specialty Arrows") {
            std::cerr << "High Elf/Ranger Specialty Arrows interaction (Rules.pdf pp. 21, 75, 142): this ability requires fletcher's tools, but High Elves cannot directly interact with the physical world and Projection form has no equipment. The class and ability choices remain legal; the starting loadout does not provide tool access in those forms. Later acquisition/use is not determined by level-1 creation rules.\n";
        }
        if (race.id=="high_elf" && characterClass=="monk" &&
            (ability=="Misdirection" || ability=="Windfist")) {
            std::cerr << "High Elf/Monk physical-action interaction (Rules.pdf pp. 21, 86): this ability remains a legal non-Ki choice, but its counterattack or unarmed-attack prerequisite cannot directly interact with physical-world targets while Ethereal Form applies. Metaphysical removes Ethereal Form in other spheres; current sphere and target context are not selected during character creation, so broader use remains context-dependent.\n";
        }
        if (characterClass=="scion" && ability=="Expanded Mind") {
            classPsalms(character, Book::Scion, 1);
        }
        if (characterClass=="scion" && ability=="Soulbound Sword") {
            classPsalms(character, Book::Soulbound, 1);
        } else if (characterClass=="berserker" && ability=="Whirlwind Howl") {
            const auto aspect=choose("Choose the elemental aspect for Whirlwind Howl",thaumaturgyAspects());
            if (aspect.empty()) return 1;
            std::string choiceError;
            if (!applyClassCreationChoice(character,"whirlwind_howl_aspect",aspect,choiceError)) {
                std::cerr << choiceError << '\n'; return 1;
            }
        } else if (characterClass=="berserker" && ability=="Searing Anger") {
            classPsalms(character, Book::Berserk, 1);
        } else if (characterClass=="ranger" && ability=="Nature Bond") {
            classPsalms(character, Book::Ranger, 1);
        } else if (characterClass=="nomad" && ability=="Cultural Immersion") {
            while (true) {
                Options options;
                for (auto& l : languageDefinitions())
                    if (l.speakable && (race.speakableLanguages.empty() ||
                                        std::find(race.speakableLanguages.begin(), race.speakableLanguages.end(),
                                                  l.name) != race.speakableLanguages.end()))
                        options.push_back(l.name);
                auto language = selectOption("Cultural Immersion", options);
                std::string choiceError;
                if (applyClassCreationChoice(character,"cultural_immersion_language",language,choiceError)) break;
                std::cerr << choiceError << '\n';
            }
        }
    }
    for (const auto& bonus : race.bonuses) {
        if (bonus.skill == "choose") {
            printSkillSelectionOptions();
            while (true) {
                std::cerr << "Choose a skill ID for the racial bonus (use skill.specialization for category skills): ";
                std::string selected;
                if (!std::getline(std::cin,selected)) return 1;
                std::string id=selected, specialization;
                if (const auto dot=selected.find('.'); dot!=std::string::npos) { id=selected.substr(0,dot); specialization=selected.substr(dot+1); }
                if (selected.ends_with(".") || !isValidSkillSelection(id, specialization)) {
                    std::cerr << "Unknown skill or invalid specialization.\n";
                    continue;
                }
                applyRacialBonus(character,selected,bonus.points);
                character.racialChoices["specialized_skill_bonus"]=selected;
                break;
            }
        } else if (bonus.specialization == "choose") {
            const std::vector<std::string> schools{"elemental","celestial","arcane","chronomancy","psychomancy","nature","invocation"};
            const auto school=choose("Choose the Thaumetic Study specialization for the racial bonus",schools);
            if (school.empty()) return 1;
            applyRacialBonus(character,bonus.skill+"."+school,bonus.points);
            character.racialChoices["thaumetic_study_bonus_school"]=school;
        }
    }
    if (race.id=="atlantean") {
        character.racialChoices["specialized_function"] =
            selectPreset("Specialized function", "specialized", purposeOptions(character.racialChoices.at("specialized_skill_bonus")));
    }
    if (characterClass == "nomad") {
        std::vector<std::pair<std::string,std::string>> chosenSkills;
        printSkillSelectionOptions();
        std::cerr << "Choose three skills for Varied Experience (+2 bonus ranks each). Enter skill IDs; category skills require a suffix (for example creature_study.beasts or craft.smithing).\n";
        for (int i=0;i<3;++i) {
            while (true) {
                std::cerr << "Varied Experience skill " << i+1 << ": ";
                std::string selected;
                if (!std::getline(std::cin,selected)) return 1;
                std::string id=selected, specialization;
                if (const auto dot=selected.find('.'); dot!=std::string::npos) { id=selected.substr(0,dot); specialization=selected.substr(dot+1); }
                if (selected.ends_with(".") || !isValidSkillSelection(id, specialization)) {
                    std::cerr << "Unknown skill or invalid specialization.\n";
                    continue;
                }
                const auto key=std::make_pair(id,specialization);
                if (std::find(chosenSkills.begin(),chosenSkills.end(),key)!=chosenSkills.end()) { std::cerr << "Choose a different skill.\n"; continue; }
                std::string choiceError;
                if (!applyClassCreationChoice(character,"varied_experience",selected,choiceError)) { std::cerr << choiceError << '\n'; continue; }
                chosenSkills.push_back(key); break;
            }
        }
    } else if (characterClass == "berserker") {
        const std::vector<std::string> attributes{"focus","endurance","intelligence","speed","will","strength"};
        std::cerr << "Choose two different attributes empowered by Berserk; each gains your Will value while the state lasts (Will is doubled if selected).\n";
        for (int i=0;i<2;++i) {
            while (true) {
                const auto selected=choose("Berserk empowered attribute " + std::to_string(i+1),attributes);
                if (selected.empty()) return 1;
                std::string choiceError;
                if (!applyClassCreationChoice(character,"berserk_attributes",selected,choiceError)) { std::cerr << choiceError << '\n'; continue; }
                break;
            }
        }
    }
    if (variantAttributes) {
        std::cerr << "Optional variant attributes enabled: redistribute up to two points; all values must remain at least 1.\n";
        int points = 2;
        const std::vector<std::string> attributes{"focus","endurance","intelligence","speed","will","strength"};
        while (points > 0) {
            std::cerr << "Points available to reassign: " << points << " (enter done to stop)\n";
            const auto fromName=choose("Attribute to reduce",attributes,true);
            if (fromName.empty()) return 1;
            if (fromName=="done") break;
            const auto toName=choose("Attribute to increase",attributes);
            if (toName.empty()) return 1;
            const auto from=static_cast<std::size_t>(std::distance(attributes.begin(),std::find(attributes.begin(),attributes.end(),fromName)));
            const auto to=static_cast<std::size_t>(std::distance(attributes.begin(),std::find(attributes.begin(),attributes.end(),toName)));
            if (from==to) { std::cerr << "Choose two different attributes.\n"; continue; }
            std::cerr << "Number of points to move: ";
            std::string amountText; if (!std::getline(std::cin,amountText)) return 1;
            try {
                int amount=0;
                if (!parseInteger(amountText,amount)) throw std::invalid_argument("amount");
                if (amount <= 0 || amount>points || character.attributes[from]-amount<1) { std::cerr << "Invalid move.\n"; continue; }
                if (fromName == "intelligence") {
                    auto required = requiredCantripRanks(character);
                    if (std::any_of(required.begin(), required.end(),
                                    [&](auto& entry) { return entry.second > character.attributes[from] - amount; })) {
                        std::cerr << "Intelligence would fall below required cantrip ranks.\n";
                        continue;
                    }
                }
                character.attributes[from] -= amount;
                character.attributes[to] += amount;
                points -= amount;
            } catch (...) { std::cerr << "Enter an integer.\n"; }
        }
    }
    std::vector<std::string> traitIds, traitLabels;
    for (const auto& trait : traitDefinitions()) {
        traitIds.push_back(trait.id);
        traitLabels.push_back(trait.name + " — " + trait.summary);
    }
    std::cerr << "Choose three to five traits. Nemesis may be repeated; other traits may only be selected once.\n";
    if (!character.literate && selectedPsalmsRequireLiteracy(character))
        std::cerr << "The selected class psalms require literacy under Rules.pdf p. 132. Choose the Literate trait to make this character legal unless every selected school is covered by a race exception (Wood Elf Nature p. 24; Nymph Nature p. 47).\n";
    if (character.characterClass=="magus" && !character.literate)
        std::cerr << "An Illiterate character cannot read any language or notation, including psalms (Rules.pdf p. 99), so cannot directly recite a psalm by reading the Grimoire (p. 66). Without Grimoire access, rely on memorized psalms only where school and racial rules permit (p. 132).\n";
    while (character.traits.size() < 5) {
        auto selected = choose("Trait " + std::to_string(character.traits.size() + 1) + " (or enter 'done' after three)", traitLabels, true);
        if (selected.empty()) return 1;
        if (selected == "done") {
            if (character.traits.size() >= 3) {
                if (!character.literate && selectedPsalmsRequireLiteracy(character)) {
                    std::cerr << "Selected psalms require literacy. Add the Literate trait before finishing trait selection.\n";
                    continue;
                }
                break;
            }
            std::cerr << "At least three traits are required.\n"; continue;
        }
        const auto selectedTrait = std::find(traitLabels.begin(), traitLabels.end(), selected);
        if (selectedTrait == traitLabels.end()) { std::cerr << "Unknown trait.\n"; continue; }
        const auto traitIndex=static_cast<std::size_t>(std::distance(traitLabels.begin(),selectedTrait));
        const auto& id = traitIds[traitIndex];
        if (character.traits.size()==4 && !character.literate && selectedPsalmsRequireLiteracy(character) && id!="literate") {
            std::cerr << "The fifth trait must be Literate because the selected psalms require literacy.\n"; continue;
        }
        if ((id == "attractive" && std::any_of(character.traits.begin(), character.traits.end(), [](const auto& t){return t.id=="ugly";})) ||
            (id == "ugly" && std::any_of(character.traits.begin(), character.traits.end(), [](const auto& t){return t.id=="attractive";})) ||
            (id == "literate" && (race.literate || std::any_of(character.traits.begin(), character.traits.end(), [](const auto& t){return t.id=="illiterate";}))) ||
            (id == "illiterate" && (!race.literate || std::any_of(character.traits.begin(), character.traits.end(), [](const auto& t){return t.id=="literate";}) || selectedPsalmsRequireLiteracy(character)))) {
            std::cerr << "That trait conflicts with an existing or racial trait.\n"; continue;
        }
        character.traits.push_back({id, {}});
        if (id == "literate") character.literate = true;
        const auto definition=std::find_if(traitDefinitions().begin(),traitDefinitions().end(),[&](const auto& trait){return trait.id==id;});
        if (definition != traitDefinitions().end() && definition->requiresVariant)
            character.traits.back().details["variant"] = selectPreset("Trait variant", id, presetOptions(id));
        if (id == "noble") character.resources += 500;
        if (id == "illiterate") character.literate = false;
        if (definition==traitDefinitions().end() || !definition->repeatable) {
            traitLabels.erase(std::remove(traitLabels.begin(), traitLabels.end(), selected), traitLabels.end());
            traitIds.erase(traitIds.begin()+static_cast<std::ptrdiff_t>(traitIndex));
        }
        if (character.traits.size() == 5) break;
    }
    std::map<std::string,std::string> selectedLanguageChoiceValues;
    for (const auto& group : race.languageChoices) {
        auto options=group.options;
        for (const auto& dependency : race.languageChoiceDependencies) {
            if (dependency.dependentChoice!=group.label) continue;
            const auto prerequisite=selectedLanguageChoiceValues.find(dependency.prerequisiteChoice);
            if (prerequisite==selectedLanguageChoiceValues.end()) { std::cerr << "A dependent language choice has no selected prerequisite.\n"; return 1; }
            const auto allowed=dependency.allowedOptionsByPrerequisite.find(prerequisite->second);
            if (allowed==dependency.allowedOptionsByPrerequisite.end()) { std::cerr << "No regional language choice matches the selected common language.\n"; return 1; }
            options.erase(std::remove_if(options.begin(),options.end(),[&](const auto& option){return std::find(allowed->second.begin(),allowed->second.end(),option)==allowed->second.end();}),options.end());
        }
        for (int i=0; i<group.count; ++i) {
            options.erase(std::remove_if(options.begin(),options.end(),[&](const auto& option) {
                return std::find(character.languages.begin(),character.languages.end(),option)!=character.languages.end();
            }),options.end());
            const auto language=choose("Choose " + group.label + " (" + std::to_string(i+1) + " of " + std::to_string(group.count) + ")",options);
            if (language.empty()) return 1;
            character.languages.push_back(language);
            selectedLanguageChoiceValues[group.label]=language;
            options.erase(std::remove(options.begin(),options.end(),language),options.end());
        }
    }
    if (characterClass=="magus" && !character.classAbilitySelections.empty() &&
        character.classAbilitySelections.front().name=="Linguist") {
        auto options=linguistLanguageOptions();
        for (int index=0;index<3;++index) {
            options.erase(std::remove_if(options.begin(),options.end(),[&](const auto& language) {
                return std::find(character.languages.begin(),character.languages.end(),language)!=character.languages.end() ||
                       std::find(character.understoodLanguages.begin(),character.understoodLanguages.end(),language)!=character.understoodLanguages.end();
            }),options.end());
            const auto language=choose("Choose additional language " + std::to_string(index+1) + " of 3 for Linguist",options);
            if (language.empty()) return 1;
            std::string choiceError;
            if (!applyClassCreationChoice(character,"linguist_languages",language,choiceError)) {
                std::cerr << choiceError << '\n'; return 1;
            }
        }
    }
    if (characterClass=="nomad") {
        std::vector<std::string> options;
        for (const auto& language : languageDefinitions()) {
            if (std::find(character.languages.begin(),character.languages.end(),language.name)!=character.languages.end() ||
                std::find(character.understoodLanguages.begin(),character.understoodLanguages.end(),language.name)!=character.understoodLanguages.end()) continue;
            options.push_back(language.name);
        }
        if (options.empty()) {
            std::cerr << "No eligible additional language is available for this character.\n";
            return 1;
        }
        const auto language=choose("Choose the additional language from Well-Traveled",options);
        if (language.empty()) return 1;
        learnNomadLanguage(character,language);
    }
    // Rules.pdf pp. 12–13 place skill-point distribution after race, class, and traits.
    // Keep it here, after race/class/language/trait choices and before skill-dependent
    // scroll/enchantment authoring and equipment accounting.
    const int animalControlMinimum=animalCompanionControlMinimum(character);
    const auto animalHandlingSkill=std::find_if(character.skills.begin(),character.skills.end(),[](const auto& skill){
        return skill.id=="animal_handling" && skill.specialization.empty();
    });
    const int animalHandlingTotal=animalHandlingSkill==character.skills.end()?0:totalSkillValue(character,*animalHandlingSkill);
    if (animalControlMinimum>animalHandlingTotal) {
        std::cerr << "Animal companion control (Rules.pdf p. 107): this does not prevent character creation; animal companions beyond the control limit remain friendly but ignore commands and behave unpredictably. Animal Handling total "
                  << animalControlMinimum << " controls all starting animal companions reliably; current total is " << animalHandlingTotal
                  << ". Allocate at least " << animalControlMinimum-animalHandlingTotal
                  << " purchased ranks in Animal Handling. Creature Study improves Animal Handling rolls, not this companion-count threshold.\n";
    }
    if (!collectPurchasedSkillPoints(character)) return 1;
    std::cerr << "Starting equipment budget: " << character.resources << " resource points. Enter item ID and quantity; enter 'done' to finish.\n";
    for (const auto& item : equipmentDefinitions()) {
        if(!canBuyAtCreation(character,item))continue;
        std::cerr << "  " << item.id << " - " << item.name << ": " << item.resources << " r, ";
        std::cerr << item.encumbrance << " EP";
        if (item.durability) std::cerr << ", durability " << item.durability;
        if (item.enduranceBonus) std::cerr << ", +" << item.enduranceBonus << " Endurance";
        if (item.minorWoundResistance) std::cerr << ", " << item.minorWoundResistance << " minor wound resistance";
        if (!item.weaponRules.empty()) {
            std::cerr << ", damage " << item.weaponRules["damage"].asString()
                      << " " << item.weaponRules["damage_type"].asString()
                      << ", hands ";
            if (item.weaponRules["hands"].isArray()) {
                for (Json::ArrayIndex index=0;index<item.weaponRules["hands"].size();++index) {
                    if (index) std::cerr << "/";
                    std::cerr << item.weaponRules["hands"][index].asInt();
                }
            }
            if (item.weaponRules.isMember("range_feet")) std::cerr << ", range " << item.weaponRules["range_feet"].asInt() << " ft";
            if (item.weaponRules.isMember("reach_feet")) std::cerr << ", reach " << item.weaponRules["reach_feet"].asInt() << " ft";
            std::cerr << ", tags ";
            for (Json::ArrayIndex index=0;index<item.weaponRules["tags"].size();++index) {
                if (index) std::cerr << ", ";
                std::cerr << item.weaponRules["tags"][index].asString();
            }
        }
        if (!item.raceRestriction.empty()) std::cerr << " [" << item.raceRestriction << " only]";
        if (!item.rule.empty()) std::cerr << " (" << item.rule << ")";
        std::cerr << '\n';
    }
    if (character.characterClass=="magus")
        std::cerr << "Grimoire is included automatically for every Magus (Rules.pdf p. 66): 0 resources, 1 EP. It is not a purchase.\n";
    while (true) {
        std::cerr << "Equipment item ID (or done): ";
        std::string itemId; if (!std::getline(std::cin,itemId)) return 1;
        if (itemId == "done") break;
        const auto item=std::find_if(equipmentDefinitions().begin(),equipmentDefinitions().end(),[&](const auto& x){return x.id==itemId && canBuyAtCreation(character,x);});
        if (item==equipmentDefinitions().end()) { std::cerr << "Choose a basic starting item.\n"; continue; }
        std::cerr << "Quantity: "; std::string quantityText; if (!std::getline(std::cin,quantityText)) return 1;
        try {
            int quantity=0;
            if (!parseInteger(quantityText,quantity)) throw std::invalid_argument("quantity");
            std::string material="standard";
            if (quantity<=0) { std::cerr << "Quantity must be positive.\n"; continue; }
            std::string purchaseError;
            if (!purchaseStartingEquipment(character, itemId, quantity, material, purchaseError)) {
                std::cerr << purchaseError << '\n';
                continue;
            }
            if (race.id=="nymph") {
                std::cerr << "Nymph equipment note (Rules.pdf pp. 46–47): This tool-worked/man-made item can cause one minor wound every 10 seconds of contact; armor and weapons are explicit examples. The purchase remains legal; the creator records no equipment ban.\n";
            }
            if (itemId=="scroll" && !collectStartingScrollPsalms(character,character.inventory.back())) return 1;
        } catch (...) { std::cerr << "Enter a whole number.\n"; }
    }
    std::vector<std::string> storageContainers;
    for (const auto& owned : character.inventory) {
        const auto definition=std::find_if(equipmentDefinitions().begin(),equipmentDefinitions().end(),[&](const auto& item){return item.id==owned.id;});
        if (definition!=equipmentDefinitions().end() && definition->category=="container" &&
            (definition->containerCapacityEp>0 || definition->containerSlots>0) &&
            std::find(storageContainers.begin(),storageContainers.end(),owned.id)==storageContainers.end())
            storageContainers.push_back(owned.id);
    }
    std::string storageError;
    while (true) {
        if (!storageContainers.empty()) {
            std::cerr << "Assign loose equipment to storage. Containers must be purchased first; container contents obey the listed capacities.\n";
            for (std::size_t index=0;index<character.inventory.size();++index) {
                const auto definition=std::find_if(equipmentDefinitions().begin(),equipmentDefinitions().end(),[&](const auto& item){return item.id==character.inventory[index].id;});
                if (definition==equipmentDefinitions().end() || definition->category=="container") continue;
                std::vector<std::string> options{"person"};
                for (const auto& container : storageContainers) options.push_back(container);
                character.inventory[index].storage=choose("Storage for " + definition->name + " x" + std::to_string(character.inventory[index].quantity),options);
                if (character.inventory[index].storage.empty()) return 1;
                if (character.inventory[index].storage=="saddle_bags" && !character.mount) {
                    auto ids = companionOptions("mount");
                    std::erase_if(ids, [&](auto& id) {
                        return gameCatalog()["profiles"][id]["price"].asInt() > character.resources;
                    });
                    if (ids.empty()) {
                        std::cerr << "Insufficient resources for a mount.\n";
                        character.inventory[index].storage = "person";
                        continue;
                    }
                    for (auto& option : ids)
                        std::cerr << option << ": " << gameCatalog()["profiles"][option]["price"] << " resources\n";
                    auto id = selectOption("Pack animal", ids);
                    character.mount = MountSelection{promptRequiredText("Mount name: ").value(), id};
                    character.resources -= gameCatalog()["profiles"][id]["price"].asInt();
                }
            }
        }
        if (character.mount && std::none_of(character.inventory.begin(), character.inventory.end(),
                                            [](const auto& item) { return item.storage == "saddle_bags"; })) {
            character.resources += gameCatalog()["profiles"][character.mount->profile]["price"].asInt();
            character.mount.reset();
        }
        for (auto& owned : character.inventory) {
            const auto definition=std::find_if(equipmentDefinitions().begin(),equipmentDefinitions().end(),
                [&](const auto& item){return item.id==owned.id;});
            if (definition==equipmentDefinitions().end() || definition->category!="armor") continue;
            if (owned.storage!="person") { owned.wornQuantity=0; continue; }
            if (character.race=="high_elf")
                std::cerr << "High Elf armor wearability depends on the current sphere and item location: unavailable in the physical sphere; Ethereal Form is lost in other spheres, but Projection form has no equipment (Rules.pdf pp. 21, 142). Armor protects when worn (p. 125), and the character record does not locate items by sphere.\n";
            while (true) {
                std::cerr << "How many " << definition->name << " x" << owned.quantity
                          << " will be worn (0-" << owned.quantity << "): ";
                std::string wornText;
                if (!std::getline(std::cin,wornText)) return 1;
                int worn=0;
                if (parseInteger(wornText,worn) && worn>=0 && worn<=owned.quantity) {
                    owned.wornQuantity=worn;
                    break;
                }
                std::cerr << "Enter a number from 0 to " << owned.quantity << ".\n";
            }
        }
        if (recalculateEquipmentEncumbrance(character,storageError) && validateEquipmentStorage(character,storageError)) break;
        std::cerr << "Invalid inventory storage: " << storageError
                  << '\n';
        if (storageContainers.empty()) {
            std::cerr << "No eligible storage container was purchased. Restart creation with a suitable container or a lighter loadout.\n";
            return 1;
        }
        std::cerr << "Reassign storage locations and try again.\n";
    }
    while (true) {
        std::cerr << "Resource points remaining: " << character.resources
                  << ". Convert how many to silver (4 r = 1 silver; enter 0 to keep them): ";
        std::string conversionText;
        if (!std::getline(std::cin,conversionText)) return 1;
        try {
            int amount=0;
            if (!parseInteger(conversionText,amount)) throw std::invalid_argument("amount");
            if (amount<0 || amount>character.resources) { std::cerr << "Choose an amount from 0 to " << character.resources << ".\n"; continue; }
            character.silver += amount/4;
            character.resources -= (amount/4)*4;
            if (amount%4) std::cerr << "Unconverted remainder of " << amount%4 << " resource point(s) returned to the resource pool.\n";
            break;
        } catch (...) { std::cerr << "Enter a whole number.\n"; }
    }
    auto currencyId = selectOption("Additional currency", {"none", "gold", "karkorum", "eayu"});
    if (currencyId != "none") {
        while (true) {
            std::cerr << "Resource points to exchange into " << currencyId << " (4 r = 1 unit; remainder stays as resources; 0 to skip): ";
            std::string amountText;
            if (!std::getline(std::cin,amountText)) return 1;
            int amount=0;
            std::string exchangeError;
            if (!parseInteger(amountText,amount) || !exchangeResourcesForCurrency(character,currencyId,amount,exchangeError)) {
                std::cerr << (exchangeError.empty()?"Enter a whole resource-point amount.\n":exchangeError+"\n");
                continue;
            }
            break;
        }
    }
    std::string creationError;
    if (!validateCharacterCreation(character,22,creationError)) {
        std::cerr << "Character creation validation failed: " << creationError << '\n';
        return 1;
    }
    const long long noPenaltyCarryLimit=5LL+character.attributes[static_cast<std::size_t>(Attribute::Strength)]+character.encumbranceBonus;
    if (calculateExactEncumbranceSubunits(character)>noPenaltyCarryLimit*EncumbranceSubunitsPerEp)
        std::cerr << "Encumbrance note (Rules.pdf p. 121): this load exceeds the no-penalty capacity; all physical skill rolls are disadvantaged. The load remains legal.\n";
    std::cout << serialize(character) << '\n';
    return 0;
} catch (const std::exception& ex) {
    std::cerr << ex.what() << '\n';
    return 1;
}
