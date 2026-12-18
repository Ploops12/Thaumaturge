#pragma once
#include "thaumaturge/character.hpp"
#include <json/json.h>
#include <string>

namespace thaumaturge {
Json::Value toJson(const Character& character);
Character fromJson(const Json::Value& value);
Character fromJsonValidated(const Json::Value& value);
std::string serialize(const Character& character);
}
