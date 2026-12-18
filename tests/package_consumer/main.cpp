#include <thaumaturge/creation.hpp>

#include <iostream>

int main() {
    thaumaturge::setRuleDataDirectory(THAUMATURGE_DATA_DIR);
    const auto &races = thaumaturge::raceDefinitions();
    const auto &classes = thaumaturge::classDetails();
    if (races.size() != 17 || classes.size() != 9)
        return 2;
    if (thaumaturge::companionOptions("orc_guardian_spirit").size() != 12)
        return 3;
    auto character = thaumaturge::createCharacter("Test", "human", "warrior");
    thaumaturge::PsalmDefinition spell;
    spell.aspect = "fire";
    spell.mechanisms = {thaumaturge::Contact{}};
    spell.effects = {thaumaturge::makeEffect("heat")};
    std::string error;
    if (!thaumaturge::finalizePsalm(character, spell, false, error) || spell.uriCost != 1)
        return 4;
    std::cout << races.size() << ' ' << classes.size() << '\n';
}
