#include "thaumaturge/character.hpp"
#include <stdexcept>

namespace thaumaturge {
std::string toString(Attribute a) {
    switch (a) {
    case Attribute::Focus: return "focus";
    case Attribute::Endurance: return "endurance";
    case Attribute::Intelligence: return "intelligence";
    case Attribute::Speed: return "speed";
    case Attribute::Will: return "will";
    case Attribute::Strength: return "strength";
    }
    throw std::logic_error("Unknown attribute");
}
}
