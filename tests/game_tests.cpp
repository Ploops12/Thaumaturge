#ifdef NDEBUG
#undef NDEBUG
#endif
#include "thaumaturge/creation.hpp"
#include "thaumaturge/serialization.hpp"

#include <cassert>
#include <algorithm>
#include <set>
#include <stdexcept>

using namespace thaumaturge;

namespace {
template <class F> void rejects(F operation) {
    try {
        operation();
    } catch (const std::invalid_argument&) {
        return;
    }
    assert(false && "invalid input accepted");
}
PsalmDefinition spell(const std::string& aspect, const std::string& id) {
    PsalmDefinition p;
    p.aspect = aspect;
    p.effects = {makeEffect(id)};
    p.mechanisms = {Contact{}};
    return p;
}
void spells() {
    auto c = createCharacter("Scribe", "human", "warrior");
    std::string error;
    std::set<std::string> tested;
    auto& variants = gameCatalog()["variants"];
    for (auto& id : variants.getMemberNames()) {
        auto& v = variants[id];
        auto creator = c;
        if (v["size"] == "colossal" && v["kind"] == "control")
            creator = createCharacter("Scholar", "high_elf", "magus");
        auto p = spell(v["aspects"][0] == "*" ? "fire" : v["aspects"][0].asString(), id);
        if (v["requires"] == "area_of_effect")
            p.mechanisms = {Area{}};
        if (v["requires"] == "sigil")
            p.mechanisms = {Sigil{}};
        assert(finalizePsalm(creator, p, false, error));
        auto j = psalmJson(creator, p);
        assert(psalmJson(creator, readPsalm(creator, j)) == j);
        assert(validatePsalm(creator, p, false, error));
        tested.insert(v["kind"].asString());
        j["effects"][0]["id"] = "invalid";
        rejects([&] { readPsalm(creator, j); });
        ++p.uriCost;
        assert(!validatePsalm(creator, p, false, error));
        p.mechanisms.clear();
        assert(!finalizePsalm(creator, p, false, error));
    }
    assert(tested.size() == 14);
    rejects([] { makeEffect("other_gm_adjudicated"); });
    auto draft = spell("fire", "heat");
    draft.effects.clear();
    const auto choices = availableEffectCosts(c, draft, true, 1);
    assert(choices.at("heat") == 1 && !choices.contains("push") && !choices.contains("ember_wisp"));
    draft.mechanisms = {Projectile{}};
    assert(availableEffectCosts(c, draft, true, 1).empty());
    assert(availableEffectCosts(c, draft, true, 2).at("heat") == 2);
    auto fire = spell("fire", "heat");
    fire.mechanisms = {Projectile{1, false}, Area{}};
    fire.delivery = Delivery::Series;
    fire.effects.push_back(makeEffect("push", Carrier::Area));
    assert(!finalizePsalm(c, fire, false, error));
    bindEffect(fire.effects[0], Carrier::Projectile);
    assert(finalizePsalm(c, fire, false, error));
    assert(fire.uriCost == 8); // Fireblast, p.170: 1+2+2+3
    auto result = psalmJson(c, fire);
    assert(result["mechanisms"][0]["range_ft"] == 80);
    assert(result["mechanisms"][1]["radius_ft"] == 15);
    assert(result["effects"][1]["range_ft"] == 15);
    assert(result["effects"][0]["delivery"] == "projectile" && result["effects"][1]["stage"] == 2);
    assert(availableDeliveries(c, fire, "heat", false) == std::vector<std::string>{"area_of_effect"});
    assert(availableDeliveries(c, fire, "burning_field", false) == std::vector<std::string>{"area_of_effect"});
    assert(!availableEffectCosts(c, fire, false, 100, Carrier::Projectile).contains("burning_field"));
    assert(availableEffectCosts(c, fire, false, 100, Carrier::Area).contains("burning_field"));
    auto moved = fire;
    bindEffect(moved.effects[0], Carrier::Area);
    assert(finalizePsalm(c, moved, false, error) && moved.signature != fire.signature);
    bindEffect(moved.effects[0], Carrier::Rune);
    assert(!finalizePsalm(c, moved, false, error));
    auto forged = result;
    forged["delivery"] = "simultaneous";
    rejects([&] { readPsalm(c, forged); });
    forged = result;
    forged["effects"][0]["delivery"] = "sigil";
    rejects([&] { readPsalm(c, forged); });
    moved = fire;
    std::swap(moved.mechanisms[0], moved.mechanisms[1]);
    assert(finalizePsalm(c, moved, false, error));
    assert(psalmJson(c, moved)["effects"][0]["stage"] == 2);
    auto discounted = psalmPayment(c, fire, 2);
    assert(discounted.baseUri == 8 && discounted.uriAfterReductions == 4 && discounted.optionalTalents == 2);
    fire.descriptors = {{"appearance", "crimson"},
                        {"form", "lance"},
                        {"motion", "spiraling"},
                        {"sound", "silent"},
                        {"trail", "runes"}};
    assert(finalizePsalm(c, fire, false, error));
    auto themed = psalmJson(c, fire);
    assert(result["name"] != themed["name"]);
    for (auto key : {"name", "descriptors"}) {
        result.removeMember(key);
        themed.removeMember(key);
    }
    assert(result == themed);
    fire.descriptors["form"] = "arbitrary";
    assert(!finalizePsalm(c, fire, false, error));
    auto mend = spell("earth", "mend_armor_small");
    assert(finalizePsalm(c, mend, false, error) && mend.uriCost == 2);
    std::get<ScalableEffect<EffectKind::Transmutation>>(mend.effects[0]).increments = 1;
    assert(!finalizePsalm(c, mend, false, error));
    auto boop = spell("air", "push");
    assert(finalizePsalm(c, boop, true, error) && boop.uriCost == 2);
    boop.effects.push_back(makeEffect("heat"));
    assert(!finalizePsalm(c, boop, false, error));
    boop.additionalAspects = {"fire"};
    assert(finalizePsalm(c, boop, false, error) && boop.uriCost == 4);
    boop.additionalAspects.push_back("air");
    assert(!finalizePsalm(c, boop, false, error));
    auto summon = spell("fire", "ember_wisp");
    assert(finalizePsalm(c, summon, false, error) && summon.uriCost == 3);
    assert(!finalizePsalm(c, summon, true, error));
    for (auto id : {"cedar_avatar", "nightmare_colossus", "echo_stag", "brass_cherub"}) {
        auto call = spell(variants[id]["aspects"][0].asString(), id);
        assert(finalizePsalm(c, call, false, error));
        auto entity = psalmJson(c, call)["effects"][0];
        assert(entity["check"] == "opposed_will" && !entity["controlled"].asBool());
        assert(!finalizePsalm(c, call, true, error));
    }
    auto rune = spell("fire", "heat");
    rune.mechanisms = {Rune{Trigger::Approach}};
    assert(finalizePsalm(c, rune, false, error) && rune.uriCost == 3);
    assert(rune.name == "Rune of Flame");
    auto named = rune;
    named.customName = "the last watch";
    assert(finalizePsalm(c, named, false, error));
    assert(named.name == named.customName && named.signature == rune.signature && named.uriCost == rune.uriCost);
    auto record = psalmJson(c, named);
    assert(readPsalm(c, record).customName == named.customName);
    record["name"] = "forged";
    rejects([&] { readPsalm(c, record); });
    named.customName = "First\nSecond";
    assert(!finalizePsalm(c, named, false, error));
    named.customName.clear();
    assert(finalizePsalm(c, named, false, error) && named.name == rune.name);
    auto badRune = psalmJson(c, rune);
    badRune["mechanisms"][0]["trigger"] = "any trigger";
    rejects([&] { readPsalm(c, badRune); });
    rune.effects.push_back(makeEffect("ember_wisp"));
    assert(!finalizePsalm(c, rune, true, error));
    auto area = spell("water", "barrier_area");
    assert(!finalizePsalm(c, area, false, error));
    area.mechanisms = {Area{2}};
    assert(finalizePsalm(c, area, false, error) && area.uriCost == 7);
    area.mechanisms = {Area{-1}};
    assert(!finalizePsalm(c, area, false, error));
    auto incompatible = spell("fire", "heat");
    std::get<ScalableEffect<EffectKind::Damage>>(incompatible.effects.front()).variant = "focus_hex";
    assert(!finalizePsalm(c, incompatible, false, error));
    auto control = spell("earth", "move_object_colossal");
    assert(!finalizePsalm(c, control, false, error));
    control = spell("earth", "move_object_small");
    assert(finalizePsalm(c, control, false, error) && control.uriCost == 1);
    control = spell("earth", "move_object_medium");
    assert(finalizePsalm(c, control, false, error) && control.uriCost == 3);
    auto scion = createCharacter("Mage", "human", "scion");
    scion.classAbilitySelections = {{"Multiphasic Casting", "conjurer", 1, 1}};
    fire.descriptors.clear();
    assert(finalizePsalm(scion, fire, false, error));
    auto pay = psalmPayment(scion, fire);
    assert(pay.baseUri == 8 && pay.uriAfterReductions == 6 && pay.scionExtensionUnits == 1);
    auto item = spell("fire", "heat");
    item.targetItem = "sword";
    assert(!finalizePsalm(scion, item, false, error));
    item.effects = {makeEffect("conjure_dagger")};
    assert(!finalizePsalm(scion, item, false, error));
    item.effects = {makeEffect("conjure_sword")};
    assert(finalizePsalm(scion, item, false, error));
    item.targetItem = "anything";
    assert(!finalizePsalm(scion, item, false, error));
}
void inventory() {
    auto c = createCharacter("Scribe", "human", "warrior");
    c.skills.push_back({"thaumetic_study", Attribute::Intelligence, 1, 0, "elemental"});
    std::string error;
    assert(purchaseStartingEquipment(c, "sword", 1, "standard", error));
    assert(purchaseStartingEquipment(c, "scroll", 1, "standard", error));
    auto& sword = c.inventory[0];
    auto& scroll = c.inventory[1];
    ItemEnchantment e;
    e.school = "elemental";
    e.aspect = "fire";
    e.effects = {makeEffect("heat")};
    e.mechanisms = {Projectile{1, false}};
    assert(finalizePsalm(c, e, false, error) && e.uriCost == 3);
    assert(!applyStartingEnchantment(c, sword, e, error, EquipmentPhase::Adventure));
    e.charges = 2;
    assert(!applyStartingEnchantment(c, scroll, e, error, EquipmentPhase::Adventure));
    e.charges = 1;
    assert(!applyStartingEnchantment(c, scroll, e, error));
    assert(applyStartingEnchantment(c, scroll, e, error, EquipmentPhase::Adventure));
    auto expensive = e;
    expensive.mechanisms = {Projectile{2, false}};
    assert(finalizePsalm(c, expensive, false, error) && expensive.uriCost == 4);
    assert(!applyStartingEnchantment(c, scroll, expensive, error, EquipmentPhase::Adventure));
    assert(applyStartingScrollPsalm(c, scroll, expensive, error));
    e.mechanisms = {Contact{}};
    assert(finalizePsalm(c, e, false, error));
    e.charges = 4;
    assert(!applyStartingEnchantment(c, sword, e, error, EquipmentPhase::Adventure));
    e.charges = 3;
    assert(applyStartingEnchantment(c, sword, e, error, EquipmentPhase::Adventure));
    assert(c.resources == 355);
    assert(recalculateEquipmentEncumbrance(c, error) && validateEquipmentAllocation(c, error, EquipmentPhase::Adventure));
    auto saved = toJson(c);
    assert(!validateEquipmentAllocation(c,error));
    assert(validateEquipmentAllocation(fromJson(saved), error, EquipmentPhase::Adventure));
    saved["inventory"][0]["enchantments"][0]["psalm"]["uri_cost"] = 2;
    rejects([&] { fromJson(saved); });
    ++sword.enchantments[0].uriCost;
    assert(!validateEquipmentAllocation(c, error, EquipmentPhase::Adventure));
    auto atlantean = createCharacter("Machine", "atlantean", "warrior");

    assert(!purchaseStartingEquipment(atlantean,"atlantean_railgun",1,"standard",error));
    assert(!purchaseStartingEquipment(atlantean,"sword",1,"living_metal",error));
    assert(!purchaseStartingEquipment(atlantean,"enchanted_scroll",1,"standard",error));
    assert(!purchaseStartingEquipment(atlantean,"potion",1,"standard",error));
    assert(purchaseStartingEquipment(atlantean, "atlantean_railgun", 1, "standard", error, EquipmentPhase::Adventure));
    assert(atlantean.inventory.back().encumbranceEach == 1);
    assert(purchaseStartingEquipment(atlantean, "atlantean_ion_thrusters", 1, "standard", error, EquipmentPhase::Adventure));
    assert(atlantean.inventory.back().encumbranceEach == 0);
    auto rider = createCharacter("Rider", "human", "warrior");
    assert(purchaseStartingEquipment(rider, "saddle_bags", 1, "standard", error));
    assert(purchaseStartingEquipment(rider, "rope", 1, "standard", error));
    rider.inventory.back().storage = "saddle_bags";
    rider.mount = MountSelection{"Brindle", "mule"};
    rider.resources -= 25;
    assert(recalculateEquipmentEncumbrance(rider, error) && validateEquipmentAllocation(rider, error));
    assert(toJson(fromJson(toJson(rider))) == toJson(rider));
    rider.mount->profile = "free mount";
    assert(!validateEquipmentStorage(rider, error));
    assert(!validateEquipmentAllocation(rider, error));
    auto potions = createCharacter("Herbalist", "human", "warrior");
    assert(purchaseStartingEquipment(potions, "potion", 1, "standard", error, EquipmentPhase::Adventure));
    potions.inventory.back().potionType = "custom";
    assert(!validateEquipmentStorage(potions, error));
}
void presets() {
    std::string error;
    assert(!isClassAllowed("unlisted", "warrior"));
    assert(!isClassAllowed("human", "unlisted"));
    auto gaze = toJson(createCharacter("Test", "gorgon", "warrior"));
    assert(gaze["racial_effects"]["petrifying_gaze"]["daze_recovery_minimum"] == 12);
    assert(gaze["equipment_effects"]["effective_armor"]["lower_body"]["endurance_bonus"] == 0);
    auto light = toJson(createCharacter("Test", "maricora", "warrior"));
    assert(light["racial_effects"]["bioluminescence"]["forehead_blinding_duration_turns"] == 1);
    auto orc = createCharacter("Guard", "orc", "warrior");
    assert(orc.solarEnergy == 0);
    auto guardians = companionOptions("orc_guardian_spirit");
    assert(guardians.size() == 12);
    for (auto& id : guardians) {
        orc.racialChoices["guardian_spirit"] = id;
        orc.companions = {makeCompanion(id, "orc_guardian_spirit", "Guardian")};
        auto j = toJson(orc);
        assert(j["racial_effects"]["guardian_spirit"]["range_ft"].asInt() > 0);
        assert(toJson(fromJson(j)) == j);
        j["companions"][0]["stat_block"]["power"] = 999;
        rejects([&] { fromJson(j); });
    }
    assert(absorbOrcSolarEnergy(orc, 15, true, error) && orc.solarEnergy == 10);
    OrcSolarEffectResult result;
    assert(useOrcSolarEnergy(orc, OrcSolarEffect::FocusRoll, result, error) && orc.solarEnergy == 5 &&
           result.rollBonus == 1);
    rejects([] { makeCompanion("custom", "orc_guardian_spirit", "Guardian"); });
    rejects([] { makeCompanion("wolf", "ranger_wildling", "A", "marine & coastal", "marine"); });
    assert(!isValidSkillSelection("craft", "freehand"));
    assert(!isValidSkillSelection("profession", "unlisted"));
    assert(!isValidSkillSelection("performance", "unlisted"));
    auto c = createCharacter("Mira", "human", "nomad");
    assert(!applyClassCreationChoice(c, "cultural_immersion_language", "invented", error));
    assert(!exchangeResourcesForCurrency(c, "anything", 100, error));
    for (auto& t : traitDefinitions()) {
        if (!t.requiresVariant)
            continue;
        if (t.id == "insane" || t.id == "vow")
            assert(presetOptions(t.id).size() >= 10);
        c.traits = {{"attractive", {}}, {"legendary", {}}, {t.id, {}}};
        assert(!validateTraits(c, error));
        for (auto& id : presetOptions(t.id)) {
            c.traits.back().details = {{"variant", id}};
            assert(validateTraits(c, error));
            assert(toJson(c)["traits"][2]["variant_rules"]["trigger"].isString());
        }
        c.traits.back().details["variant"] = "invalid";
        assert(!validateTraits(c, error));
    }
    auto old = toJson(c);
    old["schema_version"] = 51;
    rejects([&] { fromJson(old); });
}
} // namespace
int main() {
    spells();
    inventory();
    presets();
}
