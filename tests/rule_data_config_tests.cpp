#ifdef NDEBUG
#undef NDEBUG
#endif
#include "thaumaturge/creation.hpp"

#include <cassert>
#include <stdexcept>

int main() {
    using namespace thaumaturge;

    bool rejectedEmptyDirectory=false;
    try {
        setRuleDataDirectory("");
    } catch (const std::invalid_argument&) {
        rejectedEmptyDirectory=true;
    }
    assert(rejectedEmptyDirectory);

    setRuleDataDirectory(THAUMATURGE_TEST_DATA_DIR);
    assert(ruleDataDirectory()==THAUMATURGE_TEST_DATA_DIR);
    assert(raceDefinitions().size()==17);
    assert(classDetails().size()==9);
    assert(!traitDefinitions().empty());
    assert(!equipmentDefinitions().empty());
    assert(!thaumaturgySchools().empty());
    assert(!languageDefinitions().empty());
    assert(!potionDefinitions().empty());
    assert(!gameCatalog()["variants"].empty());

    bool rejectedLateReconfiguration=false;
    try {
        setRuleDataDirectory(THAUMATURGE_TEST_DATA_DIR);
    } catch (const std::logic_error&) {
        rejectedLateReconfiguration=true;
    }
    assert(rejectedLateReconfiguration);
}
