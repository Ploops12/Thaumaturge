#ifdef NDEBUG
#undef NDEBUG
#endif
#include "../src/gui/engraving.hpp"
#include "../src/gui/icon_catalog.hpp"
#include <thaumaturge/session.hpp>
#include <array>
#include <cassert>
#include <cstdlib>
#include <set>
#include <iostream>

using namespace icon_catalog;
using namespace thaumaturge;

int main() {
    std::set<string_view> ids;
    std::set<int> legacy;
    // Ignore pen order and direction so reordered strokes cannot hide a duplicate.
    using Shape = std::set<std::array<float, 5>>;
    std::map<Shape, std::string> owners;
    auto uniqueDrawing = [&](string_view id, string_view path) {
        Shape shape;
        for (auto [a, b, radius] : engrave(path)) {
            for (Point p : {a, b})
                assert(p.x >= 0 && p.x <= 16 && p.y >= 0 && p.y <= 16);
            if (std::pair{a.x, a.y} > std::pair{b.x, b.y})
                std::swap(a, b);
            shape.insert({a.x, a.y, b.x, b.y, radius});
        }
        assert(!shape.empty());
        auto [it, unique] = owners.emplace(std::move(shape), id);
        if (!unique) {
            std::cerr << "Duplicate drawings: " << id << " and " << it->second << '\n';
            std::exit(1);
        }
    };
    for (auto [id, path] : drawings) {
        assert(ids.insert(id).second);
        uniqueDrawing(id, path);
    }
    for (auto [id, index] : traditional)
        assert(ids.insert(id).second && legacy.insert(index).second);
    // Explicit reuse is intentional; catch broken links and accidental copies.
    for (auto [id, motif] : sharedMotifs) {
        assert(!ids.contains(id) && ids.contains(motif));
        assert(motifFor(id) == motif);
    }
    auto check = [&](string_view id) {
        id = motifFor(id);
        if (!ids.contains(id) && !sizeTally(id)) {
            std::cerr << "Missing icon for " << id << '\n';
            std::exit(1);
        }
    };
    for (const auto& race : raceDefinitions()) {
        check(race.id);
        assert(!gameCatalog()["heritage"][race.id].asString().empty());
        assert(!gameCatalog()["introductions"][race.id].asString().empty());
        for (const auto& feature : race.features)
            check(feature.id);
    }
    for (const auto& cls : classDetails()) {
        check(cls.id);
        assert(!gameCatalog()["introductions"][cls.id].asString().empty());
        check(cls.coreAbility);
        for (auto& id : cls.startingAbilities)
            check(id);
        for (auto& tenet : cls.tenets) {
            check(tenet == "untamed" ? "tenet:untamed" : tenet);
            for (auto& id : cls.tierOneAbilities.at(tenet))
                check(id);
            for (auto& tier : cls.progression.at(tenet))
                for (auto& id : tier)
                    check(id);
        }
    }
    for (auto& id : thaumaturgyAspects())
        check(id);
    for (auto& delivery : thaumaturgyMechanisms())
        check(delivery.id);
    for (auto& effect : thaumaturgyEffects())
        check(effect.id);
    for (auto& id : gameCatalog()["variants"].getMemberNames())
        check(id == "metaphysical" ? "effect:metaphysical" : id);
    for (auto& id : gameCatalog()["profiles"].getMemberNames())
        check(id);
    for (auto& id : presetOptions("commandments"))
        check(id);

    // Check the actual generated paths, not just the keys or hash values.
    std::set<std::string> choices(skillKeys().begin(), skillKeys().end());
    for (auto& language : languageDefinitions())
        choices.insert(language.name);
    for (auto& skill : skillDefinitions())
        choices.insert(skill.specializations.begin(), skill.specializations.end());
    for (auto& group : gameCatalog()["presets"].getMemberNames())
        for (auto& id : presetOptions(group))
            choices.insert(id);
    for (auto& id : choices)
        if (!ids.contains(motifFor(id)))
            uniqueDrawing(id, inscription(id));
}
