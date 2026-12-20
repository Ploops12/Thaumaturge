#include "app.hpp"

namespace {
int basePrice(const EquipmentDefinition& d) {
    return d.id == "mundane_source" ? 15 : d.resources + (d.id == "enchanted_scroll" ? 50 : 0);
}
bool permitted(const Character& c, const EquipmentDefinition& d) {
    return (d.raceRestriction.empty() || d.raceRestriction == c.race) &&
           (d.classRestriction.empty() || d.classRestriction == c.characterClass);
}
string describe(const EquipmentDefinition& d);
string itemStat(const Character& c, const EquipmentDefinition& d) {
    const auto& weapon = d.weaponRules;
    if (!weapon.empty()) {
        string damage = weapon["damage"].asString();
        if (d.id == "spear")
            return "DMG " + to_string(c.attributes[5] + 1) + " / " + to_string(c.attributes[5] + 3) +
                   "  ·  1H / 2H";
        if (damage.starts_with("strength + "))
            damage = to_string(c.attributes[5] + stoi(damage.substr(11)));
        if (d.id == "dwarven_flamethrower")
            return "Inflicts burning";
        if (d.id == "dwarven_dart_gun")
            return "Delivers liquid payload";
        if (d.id == "dwarven_blunderbuss")
            return "DMG 12 · 5 beyond 20 ft";
        return "DMG " + damage + "  ·  " +
               (weapon.isMember("range_feet") ? weapon["range_feet"].asString() + " ft"
                                              : pretty(weapon["damage_type"].asString()));
    }
    if (d.category == "armor")
        return "END +" + to_string(d.enduranceBonus) + "  ·  Resist " + to_string(d.minorWoundResistance);
    if (d.category == "shield")
        return "Block  ·  Durability " + to_string(d.durability);
    if (d.containerSlots)
        return to_string(d.containerSlots) + " slots";
    if (d.containerCapacityEp)
        return to_string(d.containerCapacityEp) + " EP capacity";
    if (d.id == "mundane_source")
        return "Per talent";
    if (d.id == "potion")
        return "Choose a formula";
    if (d.id == "scroll")
        return "Record written psalms";
    if (d.id == "enchanted_scroll")
        return "Single-use psalm";
    return describe(d);
}
string describe(const EquipmentDefinition& d) {
    Options list;
    static const map<string, string> uses = {
        {"rope", "Thirty feet of cord for climbing, hauling or securing a load."},
        {"grappling_hook", "Make a Throwing check to catch a ledge or other suitable surface."},
        {"reagents", "One EP of ingredients for your alchemical formulas."},
        {"bandages", "Five sets of bandages and medicinal salve for treating wounds."},
        {"rations", "Preserved food for travel away from settlements."},
        {"fishing_tackle", "A rod, ten hooks and twine for catching fish."},
        {"magus_grimoire", "Hold open to recite written psalms without memorizing them."},
        {"artificers_implements", "Tools for binding psalms, stabilizing constructs and powering enchantments."},
        {"alchemists_tools", "Required for Craft: Alchemy. Combine reagents into potions."},
        {"armorers_tools", "Smithing tools for making or repairing metal gear."},
        {"tailors_tools", "Tools for tailoring and repairing clothing."},
        {"fletchers_tools", "Required for Craft: Fletching to make ammunition."},
        {"brewers_tools", "A portable kit for brewing a gallon of alcohol."},
        {"long_bow", "Long-range archery. Cannot counterattack."}};
    if (uses.contains(d.id))
        list.push_back(uses.at(d.id));
    if (!d.armorWeight.empty())
        list.push_back(pretty(d.armorWeight) + " armor");
    if (d.containerMaxItemEp)
        list.push_back("Each item at most " + to_string(d.containerMaxItemEp) + " EP");
    if (!d.allowedContents.empty())
        list.push_back("Stores " + join(d.allowedContents, ", "));
    if (d.durability)
        list.push_back("Durability " + to_string(d.durability));
    if (d.enduranceBonus)
        list.push_back("Endurance +" + to_string(d.enduranceBonus));
    if (d.minorWoundResistance)
        list.push_back("Resistance " + to_string(d.minorWoundResistance));
    if (!d.armorCoverage.empty())
        list.push_back(join(d.armorCoverage, ", "));
    auto& v = d.weaponRules;
    if (!v.empty()) {
        list.push_back(v["damage"].asString() + " " + v["damage_type"].asString());
        Options hands;
        for (auto& x : v["hands"])
            hands.push_back(x.asString());
        list.push_back(join(hands, " or ") + (hands == Options{"1"} ? " hand" : " hands"));
        if (v.isMember("range_feet"))
            list.push_back(v["range_feet"].asString() + " ft");
        if (v.isMember("ammunition_id"))
            list.push_back("Uses " + pretty(v["ammunition_id"].asString()));
        static const map<string, string> traits = {
            {"crush", "Successful damage removes 1 extra armor durability."},
            {"cleave", "Strike up to two more targets at -3 Fighting on one shared roll."},
            {"reach", "Only reach or ranged weapons can counter this attack."},
            {"thrust", "A shield block allows a minor-wound counterattack."},
            {"dual_wield", "Use another one-handed weapon or item in the same action."},
            {"thrown", "Throw with Aim or Fighting for normal damage."},
            {"ranged", "Beyond range, lose 1 Aim and another 1 per 10 ft."},
            {"overpower", "Targets below Strength 5 or two sizes smaller cannot block or parry."}};
        for (auto& x : v["tags"])
            if (traits.contains(x.asString()))
                list.push_back(traits.at(x.asString()));
    }
    if (!d.rule.empty() && d.id != "long_bow")
        list.push_back(d.rule);
    if (list.empty())
        list.push_back(pretty(d.category));
    return join(list, "  ·  ");
}
Options materials(const Character&, const EquipmentDefinition&) {
    return {"standard"};
}
int categorySeal(string category) {
    static const map<string, int> ids = {{"all", 0},        {"weapon", 1},     {"armor", 10},
                                         {"shield", 2},     {"ammunition", 4}, {"source", 9},
                                         {"consumable", 7}, {"container", 6},  {"tools", 3},
                                         {"supplies", 11},  {"gear", 5},       {"special_equipment", 8}};
    return ids.at(category);
}
bool order(Character& trial, string id, int n, string material, string variant, string& error) {
    if ((id == "potion" || id == "mundane_source") && variant.empty()) {
        error = "Choose a " + string(id == "potion" ? "potion" : "source material") + " first.";
        return false;
    }
    if (material.empty()) {
        if (materials(trial, equipmentById(id)).size() > 1) {
            error = "Choose a material.";
            return false;
        }
        material = "standard";
    }
    if (id == "mundane_source")
        return purchaseMundaneSource(trial, variant, n, error);
    if (!purchaseStartingEquipment(trial, id, n, material, error))
        return false;
    if (id == "potion")
        trial.inventory.back().potionType = variant;
    return true;
}
} // namespace
string equipmentSummary(const Character& c, const EquipmentDefinition& d) {
    return itemStat(c, d);
}
string equipmentDetail(const EquipmentDefinition& d) {
    return describe(d);
}
void App::buy(string storage) {
    if (storage == "saddle_bags" && p.mount.empty()) {
        chooseMount([this, storage] { buy(storage); });
        return;
    }
    if (storage == "worn" && equipmentById(shopId).category != "armor") {
        flash("Only armor can be worn.");
        return;
    }
    if (!canBuyAtCreation(c, equipmentById(shopId))) {
        flash("Only basic gear is available at creation.");
        return;
    }
    auto trial = c;
    string err;
    if (!order(trial, shopId, quantities.at(shopId), material, flavor, err)) {
        flash(err);
        return;
    }
    auto next = p;
    auto x = trial.inventory.back();
    if (storage == "worn") {
        x.wornQuantity = x.quantity;
        storage = "person";
    }
    x.storage = storage;
    next.gear.push_back(x);
    auto result = evaluate(next);
    if (result.hero.resources < 0) {
        flash("Not enough resources for the mount.");
        return;
    }
    if ((storage != "person" || x.wornQuantity) && !result.equipment.storageError.empty() &&
        !result.equipment.storageError.starts_with("Loose pocket")) {
        flash(result.equipment.storageError);
        return;
    }
    change(next);
    owned = int(p.gear.size()) - 1;
    quantities[shopId] = 1;
    scroll["owned"] = {};
    flash("Purchased " + equipmentById(x.id).name);
}
void App::chooseMount(function<void()> resume) {
    picker("Choose a mount", companionOptions("mount"), p.mount, [this, resume](string id) {
        auto next = p;
        next.mount = id;
        change(next);
        resume();
    });
}
void App::place(int index, string dest) {
    if (dest == "saddle_bags" && p.mount.empty()) {
        chooseMount([this, index, dest] { place(index, dest); });
        return;
    }
    if (index < 0 || index >= int(p.gear.size()))
        return;
    auto next = p;
    auto& x = next.gear.at(index);
    if (dest == "worn" && equipmentById(x.id).category != "armor") {
        flash("Only armor can be worn.");
        return;
    }
    x.storage = dest == "worn" ? "person" : dest;
    x.wornQuantity = dest == "worn" ? x.quantity : 0;
    auto trial = evaluate(next);
    const auto& why = trial.equipment.storageError;
    if (dest != "person" && !why.empty() && !why.starts_with("Loose pocket") && why != b.equipment.storageError) {
        flash(why);
        return;
    }
    if (trial.hero.resources < 0 && trial.hero.resources < c.resources) {
        flash("Insufficient funds for a pack animal.");
        return;
    }
    change(next);
    owned = index;
}
void App::shopDetail(Flow& f) {
    if (shopId.empty()) {
        auto banner = f.row(94);
        card(banner, night, gold);
        emblem(banner.x + 44, banner.y + 45, 26, 6, gold);
        text("Choose your wares", banner.x + 86, banner.y + 16, 23, gold, 2);
        text("Inspect an item or drag it into your pack.", banner.x + 86, banner.y + 51, 16, cream, 0,
             banner.width - 100);
        return;
    }
    auto& d = equipmentById(shopId);
    if (!canBuyAtCreation(c, d)) {
        paragraph(f, d.name + " · Available during play", oxblood, 18);
        paragraph(f, describe(d), ink);
        return;
    }
    text(d.name, f.x, f.y + 4, 18, ink, 2, f.w - 210);
    int quantity = quantities.at(shopId);
    text("Drag to buy  ·  " + to_string(quantity) + " × " + to_string(basePrice(d)) + " r", f.x + f.w - 5, f.y + 5,
         15, oxblood, 1, 202, 1);
    f.y += 36;
    if (d.id == "potion" || d.id == "mundane_source") {
        Options ids;
        bool potion = d.id == "potion";
        if (potion)
            for (auto& x : potionDefinitions())
                ids.push_back(x.id);
        else
            for (auto& x : sourceDefinitions())
                ids.push_back(x.id);
        if (!contains(ids, flavor))
            flavor.clear();
        if (dropdown(f.row(32), flavor.empty() ? potion ? "Choose potion" : "Choose material" : pretty(flavor)))
            picker(potion ? "Prepared potion" : "Source material", ids, flavor, [this](string v) { flavor = v; });
    } else {
        auto m = materials(c, d);
        if (!contains(m, material))
            material.clear();
        if (m.size() > 1 && dropdown(f.row(32), material.empty() ? "Choose material" : pretty(material)))
            picker("Material", m, material, [this](string v) { material = v; });
    }
    auto trial = c;
    string error;
    bool ok = order(trial, d.id, quantity, material, flavor, error);
    bool enchanted = d.id == "enchanted_scroll";
    if (ok && enchanted && (!c.canUseUri || trial.resources < 50)) {
        ok = false;
        error = "Requires Uri access and 70 resources.";
    }
    if (ok) {
        auto e = inspectEquipment(trial);
        text("After: " + to_string(trial.resources - (enchanted ? 50 : 0)) + " r     /     " + ep(e.load) + " of " +
                 to_string(e.limit) + " EP",
             f.x, f.y, 16, e.overloaded() ? red : oxblood, 1, f.w);
        f.y += 26;
    }
    if (!ok)
        paragraph(f, error, red);
    if (ok) {
        auto preview = inspectEquipment(trial);
        if (preview.overloaded())
            paragraph(f, "Over capacity: disadvantage on physical skills.", red);
        if (!enchanted && !preview.storageError.empty())
            paragraph(f, preview.storageError, red);
    }
    paragraph(f, describe(d), ink);
    for (auto& x : p.gear)
        if (equipmentById(x.id).category == d.category && x.id != d.id &&
            (d.category == "weapon" || d.category == "armor")) {
            paragraph(f, "Owned: " + equipmentById(x.id).name + "  /  " + describe(equipmentById(x.id)));
            break;
        }
    if (d.id == "potion")
        for (auto& v : potionDefinitions())
            if (v.id == flavor)
                paragraph(f, v.delivery + ": " + v.effect);
    if (d.id == "mundane_source")
        for (auto& v : sourceDefinitions())
            if (v.id == flavor)
                paragraph(f, pretty(v.aspect) + "  /  " + to_string(v.talentsPerEp) + " talents per EP");
}
void App::inventory(Flow& f) {
    if (owned < 0) {
        paragraph(f, "Select an item to manage it or drag it to a storage heading.");
        small(f, "Currency exchange   /   4 resources per unit");
        int n = 0;
        float half = (f.w - 18) / 2;
        for (string id : {"silver", "gold", "karkorum", "eayu"}) {
            Flow coin{f.x + (n % 2) * (half + 18), f.y + (n / 2) * 40, half};
            ++n;
            auto next = p;
            int& units = next.coins[id];
            if (step(coin, pretty(id), units, 0, units + max(0, c.resources / 4)))
                change(next);
        }
        f.y += 80;
        return;
    }
    int i = owned;
    auto next = p;
    auto& x = next.gear[i];
    auto& d = equipmentById(x.id);
    auto row = f.row(32);
    text(d.name, row.x, row.y + 4, 20, ink, 2, f.w - 125);
    if (button({row.x + row.width - 115, row.y, 115, 32}, "Close / coins")) {
        owned = -1;
        return;
    }
    Options locations = {"person"};
    if (d.category == "armor")
        locations.push_back("worn");
    if (d.category != "container")
        for (auto& y : p.gear)
            if (equipmentById(y.id).category == "container" && !contains(locations, y.id))
                locations.push_back(y.id);
    if (locations.size() > 1 && dropdown(f.row(33), "Move: " + pretty(x.wornQuantity ? "worn" : x.storage)))
        picker("Move to", locations, x.storage, [this, i](string v) { place(i, v); });
    bool source = x.id == "mundane_source", isScroll = x.id == "scroll" || x.id == "enchanted_scroll";
    int n = source ? x.sourceTalents : x.quantity;
    if (d.category == "armor" && x.storage == "person" && step(f, "Worn", x.wornQuantity, 0, x.quantity)) {
        change(next);
        return;
    }
    if (n > 1) {
        if (button(f.row(35), "Split one from stack")) {
            InventoryItem split = x;
            if (source) {
                auto trial = c;
                trial.resources += x.resourcesEach;
                string err;
                purchaseMundaneSource(trial, x.sourceMaterial, n - 1, err);
                purchaseMundaneSource(trial, x.sourceMaterial, 1, err);
                auto store = x.storage;
                x = trial.inventory[trial.inventory.size() - 2];
                split = trial.inventory.back();
                x.storage = split.storage = store;
            } else {
                --x.quantity;
                split.quantity = 1;
                split.wornQuantity = x.wornQuantity > x.quantity;
                if (split.wornQuantity)
                    --x.wornQuantity;
            }
            next.gear.push_back(split);
            change(next);
            owned = int(p.gear.size()) - 1;
            return;
        }
    } else {
        if (isScroll && button(f.row(34), "Write psalm", 2))
            compose(PsalmUse::Written, i);
    }
    for (int j = 0; j < int(x.writtenPsalms.size() + x.enchantments.size()); j++) {
        bool written = j < int(x.writtenPsalms.size());
        int idx = written ? j : j - int(x.writtenPsalms.size());
        auto a = f.row(34);
        string label = written ? "Text: " + x.writtenPsalms[idx].name : "Magic: " + x.enchantments[idx].name;
        if (button({a.x, a.y, a.width - 49, 34}, label))
            compose(written ? PsalmUse::Written : PsalmUse::Enchant, i, idx);
        if (button({a.x + a.width - 44, a.y, 44, 34}, "X", 0, "Remove psalm")) {
            if (written)
                x.writtenPsalms.erase(x.writtenPsalms.begin() + idx);
            else {
                x.resourcesEach -= x.enchantments[idx].purchaseCost;
                x.enchantments.erase(x.enchantments.begin() + idx);
                if (x.id == "enchanted_scroll" && x.enchantments.empty())
                    x.id = "scroll";
            }
            change(next);
            return;
        }
    }
    auto m = materials(c, d);
    if (m.size() > 1 && dropdown(f.row(34), "Material: " + pretty(x.material))) {
        picker("Change material", m, x.material, [this, i](string id) {
            auto next = p;
            auto& item = next.gear.at(i);
            Character trial = c;
            trial.resources += item.quantity * item.resourcesEach;
            string err;
            if (!purchaseStartingEquipment(trial, item.id, item.quantity, id, err)) {
                flash(err);
                return;
            }
            item.resourcesEach = trial.inventory.back().resourcesEach;
            for (auto& e : item.enchantments)
                item.resourcesEach += e.purchaseCost;
            item.material = id;
            if (evaluate(next).hero.resources < 0) {
                flash("Insufficient resources.");
                return;
            }
            change(next);
        });
    }
    if (d.id == "saddle_bags" || x.storage == "saddle_bags") {
        small(f, "Mount charged when bags hold cargo");
        for (auto& id : companionOptions("mount")) {
            int price = gameCatalog()["profiles"][id]["price"].asInt();
            if (button(f.row(32), pretty(id) + "   /   " + to_string(price) + " r", p.mount == id ? 1 : 0)) {
                next.mount = id;
                if (evaluate(next).hero.resources < 0)
                    flash("Not enough resources.");
                else
                    change(next);
                return;
            }
        }
        if (field(f.row(), "mount", next.mountName, "Name the mount"))
            change(next);
    }
    paragraph(f, describe(d));
}
void App::shop(R r) {
    auto counter = [&](float x, float y, int value, int limit, bool enabled, Color color) {
        int delta = 0;
        if (button({x, y, 23, 24}, "-", 0, "Remove one", enabled && value > 1))
            delta = -1;
        center({x + 23, y, 43, 24}, to_string(value), color, 14, 2);
        if (button({x + 66, y, 23, 24}, "+", 0,
                   !enabled         ? "Individual items only"
                   : value >= limit ? "Not enough resources"
                                    : "Add one",
                   enabled && value < limit))
            delta = 1;
        return delta;
    };
    float split = r.x + r.width * .5f;
    float pane = r.width * .5f - 13;
    auto e = b.equipment;
    float a = r.x;
    r.x = split + 10;
    float top = r.y + 53;
    // Size the two inspectors independently from the last complete layout.
    // A short extra line grows the inspector instead of creating a tiny scroll range.
    auto splitAt = [&](const string& id) {
        float normal = clamp(r.height * .17f, 116.f, 156.f);
        float needed = ceilf(scroll[id].content) + 6;
        float limit = min(r.height - 290, normal + 96);
        // Fit the last few lines, even just beyond the usual expansion limit.
        // Only genuinely long descriptions need a scrolling reader.
        float height = needed <= limit + 72 ? max(normal, needed) : limit;
        return r.y + r.height - height;
    };
    float cut = splitAt("detail");
    float packCut = splitAt("owned");
    for (bool market : {false, true}) {
        float x = market ? r.x : a;
        card({x, r.y, pane, 46}, night, gold);
        emblem(x + 27, r.y + 23, 16, market ? 0 : 6, gold);
        text(market ? "The Bazaar" : "Your pack", x + 57, r.y + 7, 25, cream, 2);
        string balance =
            market ? to_string(c.resources) + " resources" : ep(e.load) + " / " + to_string(e.limit) + " EP";
        text(balance, x + pane - 16, r.y + 10, 20, gold, 2, pane - 220, 1);
    }
    gauge({a + 2, r.y + 41, pane - 4, 4}, e.load / (840.f * e.limit), e.overloaded() ? red : gold, dim);
    box({split - 3, r.y, 2, r.height}, line);
    // Merchant's striped canopy.
    for (int i = 0; i < 19; i++) {
        float width = pane / 19, x = r.x + width * i;
        Color canvas = i % 2 ? oxblood : cream;
        box({x, r.y, width, 5}, canvas);
        DrawTriangle({x, r.y + 5}, {x + width / 2, r.y + 11}, {x + width, r.y + 5}, canvas);
    }

    text(pretty(category == "all" ? "all_wares" : category), r.x, top + 9, 21, oxblood, 2, pane - 216);
    if (button({r.x + pane - 108, top + 6, 103, 34}, affordable ? "Affordable" : "All prices",
               affordable ? 2 : 0)) {
        affordable = !affordable;
        scroll["market"] = {};
    }
    auto visible = [&](const EquipmentDefinition& d) {
        return permitted(c, d) &&
               (canBuyAtCreation(c, d) || (!d.raceRestriction.empty() && !d.automaticClassGrant));
    };
    if (field({r.x, top + 48, pane - 128, 36}, "find", search, "Search items"))
        scroll["market"] = {};
    Options cats = {"all"};
    for (auto& d : equipmentDefinitions())
        if (visible(d) && !contains(cats, d.category))
            cats.push_back(d.category);
    if (!contains(cats, category))
        category = "all";
    float slot = pane / cats.size();
    for (auto& cat : cats) {
        R tile{r.x + slot * (&cat - cats.data()), top + 91, slot - 3, 58};
        card(tile, category == cat ? oxblood : hit(tile) ? dim : night, category == cat ? gold : line);
        string label = pretty(cat);
        bool fits = width(label, 16, 2) + 8 < tile.width;
        emblem(tile.x + tile.width / 2, tile.y + (fits ? 19 : 28), 15, categorySeal(cat), gold);
        if (fits)
            text(label, tile.x + tile.width / 2, tile.y + 36, 16, gold, 2, tile.width - 6, .5f);
        if (action(tile, pretty(cat))) {
            category = cat;
            scroll["market"] = {};
            shopId.clear();
        }
    }
    if (dropdown({r.x + pane - 120, top + 48, 119, 36}, pretty(sortBy)))
        picker("Sort by", {"catalog", "price", "weight", "name"}, sortBy, [this](string s) {
            sortBy = s;
            scroll["market"] = {};
        });
    vector<const EquipmentDefinition*> list;
    for (auto& d : equipmentDefinitions())
        if (visible(d) && matches(d.name, search) && (category == "all" || category == d.category) &&
            (!affordable || basePrice(d) <= c.resources))
            list.push_back(&d);
    if (sortBy != "catalog")
        stable_sort(list.begin(), list.end(), [&](auto x, auto y) {
            if (sortBy == "price")
                return basePrice(*x) < basePrice(*y);
            if (sortBy == "weight")
                return x->encumbrance < y->encumbrance;
            return x->name < y->name;
        });
    auto f = panel("market", {r.x, top + 156, pane, cut - top - 162});
    string group;
    int col = 0;
    if (sortBy == "catalog")
        stable_sort(list.begin(), list.end(), [&](auto x, auto y) {
            return find(cats.begin(), cats.end(), x->category) < find(cats.begin(), cats.end(), y->category);
        });
    if (list.empty())
        paragraph(f, "No matches. Change your search or filters.");
    for (auto d : list) {
        string section = sortBy == "catalog" ? d->category : "sorted wares";

        if (section != group) {
            if (col) {
                f.y += 61;
                col = 0;
            }
            group = section;
            if (category == "all" && sortBy == "catalog") {
                auto title = f.row(31, 4);
                card(title, sand, line);
                text(pretty(group), title.x + 12, title.y + 5, 17, ink, 2);
            }
        }
        int cols = clamp(int(f.w / 286), 1, 3);
        float width = f.w / cols;
        R row{f.x + col * width, f.y, width - 5, 56};
        if (++col == cols) {
            col = 0;
            f.y += 61;
        }
        bool sel = d->id == shopId, ok = canBuyAtCreation(c, *d);
        if (!CheckCollisionRecs(row, clip))
            continue;
        card(row, sel ? oxblood : hit(row) ? honey : cream, sel ? gold : line);
        float x = row.x, y = row.y;
        diamond(x + 23, y + 28, 19, night);
        emblem(x + 23, y + 28, 13, categorySeal(d->category), gold);
        float end = x + row.width - 6;
        int& amount = quantities.try_emplace(d->id, 1).first->second;
        int limit = max(1, c.resources / max(1, basePrice(*d)));
        int diff = counter(end - 89, y + 28, amount, limit, ok && d->id != "enchanted_scroll", sel ? gold : ink);
        amount += diff;
        text(d->name, x + 47, y + 5, 16, sel ? cream : ink, 2, row.width - 153);
        text(itemStat(c, *d), x + 47, y + 30, 14, sel ? gold : dim, 1, row.width - 146);
        string price = to_string(basePrice(*d)) + "r · " + to_string(d->encumbrance) + " EP";
        text(ok ? price : "Later in play", end, y + 5, 14, sel ? gold : oxblood, 2, 98, 1);
        string label = to_string(amount) + " × " + d->name;
        if (diff ||
            action({x, y, row.width - 99, row.height}, describe(*d), true, ok ? "buy:" + d->id : "", label) ||
            drag == "buy:" + d->id) {
            if (shopId != d->id) {
                material.clear();
                flavor.clear();
                scroll["detail"] = {};
            }
            shopId = d->id;
        }
    }
    if (col)
        f.y += 61;
    finish(f);
    rule(r.x, cut, pane, line);
    rule(a, packCut, pane, line);
    f = panel("detail", {r.x, cut + 6, pane, r.y + r.height - cut - 6});
    shopDetail(f);
    finish(f);
    text("Storage", a, top + 9, 23, ink, 2);
    if (button({a + pane - 207, top + 6, 88, 34}, "Coins")) {
        owned = -1;
        scroll["owned"] = {};
    }
    if (button({a + pane - 113, top + 6, 111, 34}, "Auto-pack", 2,
               "Fill eligible containers without moving manually packed items.")) {
        auto next = p;
        autoPack(next);
        change(next);
    }
    auto pocket = b.equipment.pockets, projected = pocket;
    if (!shopId.empty()) {
        auto trial = c;
        string reason;
        if (order(trial, shopId, quantities.at(shopId), material, flavor, reason))
            projected = inspectEquipment(trial).pockets;
    }
    R belt{a, top + 48, pane - 6, 47};
    card(belt, night, line);
    emblem(a + 24, belt.y + 22, 14, 6, gold);
    constexpr float pocketLimit = 3 * EncumbranceSubunitsPerEp;
    text("Pockets    " + ep(pocket) + " / 3 EP", a + 48, belt.y + 8, 18, pocket > pocketLimit ? gold : cream, 2);
    text(projected > pocket ? "After purchase: " + ep(projected) + " EP" : "Loose goods only", a + pane - 21,
         belt.y + 9, 15, gold, 1, pane - 237, 1);
    gauge({a + 45, belt.y + 33, pane - 69, 7}, projected / pocketLimit, projected > pocketLimit ? red : line, dim);
    box({a + 45, belt.y + 33, (pane - 69) * min(1.f, pocket / pocketLimit), 7}, gold);
    f = panel("inventory", {a, top + 102, pane, packCut - top - 108});
    Options groups = {"worn", "person"};
    map<string, int> counts;
    for (auto& x : p.gear)
        if (equipmentById(x.id).category == "container") {
            if (!counts[x.id]++)
                groups.push_back(x.id);
        }
    int removeIndex = -1, resizeIndex = -1, newAmount = 0;
    string drop;
    for (auto& id : groups) {
        auto row = f.row(34, 4);
        bool target = hit(row) && !drag.empty();
        box(row, target ? honey : sand);
        string label = id == "worn"     ? "Worn armor"
                       : id == "person" ? "Carried & containers"
                                        : equipmentById(id).name;
        bool full = false;
        if (id == "person") {
            label += "   ·   weapons and bags do not use pockets";
            full = e.pockets > 3 * EncumbranceSubunitsPerEp;
        }
        if (counts[id]) {
            auto& d = equipmentById(id);
            full = d.containerSlots
                       ? e.slots[id] > counts[id] * d.containerSlots
                       : e.contents[id] > counts[id] * d.containerCapacityEp * EncumbranceSubunitsPerEp;
            label += "   /   " + (d.containerSlots ? countOf(e.slots[id], counts[id] * d.containerSlots)
                                                   : ep(e.contents[id]) + " / " +
                                                         to_string(counts[id] * d.containerCapacityEp) + " EP");
            if (id == "saddle_bags") {
                int capacity = gameCatalog()["profiles"][p.mount]["capacity_ep"].asInt();
                full |= e.contents[id] > capacity * EncumbranceSubunitsPerEp;
                label += p.mount.empty() ? "  /  Select a mount"
                         : c.mount ? "  /  " + p.mountName + " (" + to_string(capacity) + " EP)"
                                   : "  +" + gameCatalog()["profiles"][p.mount]["price"].asString() + " r mount";
            }
        }
        diamond(row.x + 16, row.y + 17, 5, oxblood);
        text(label, row.x + 33, row.y + 7, 17, full ? red : ink, 2, row.width - 38);
        if (target && IsMouseButtonReleased(0))
            drop = id;

        if (id == "person")
            for (auto& item : c.inventory)
                if (equipmentById(item.id).automaticClassGrant)
                    paragraph(f, equipmentById(item.id).name + "   /   Granted   /   " +
                                     to_string(item.encumbranceEach) + " EP");
        for (int i = 0; i < int(p.gear.size()); i++) {
            auto& x = p.gear[i];
            if ((x.wornQuantity ? "worn" : x.storage) != id)
                continue;
            auto item = f.row(52, 4);
            card(item, i == owned ? honey : hit(item) ? sand : cream, line);
            auto name = equipmentById(x.id).name;
            string type = x.potionType + x.sourceMaterial;
            if (x.wornQuantity)
                name += " (" + to_string(x.wornQuantity) + " worn)";
            if (!type.empty())
                name += ": " + pretty(type);
            if (x.material != "standard")
                name += " / " + pretty(x.material);
            if (!x.enchantments.empty())
                name += " *";
            const auto& d = equipmentById(x.id);
            diamond(item.x + 23, item.y + 26, 19, night);
            emblem(item.x + 23, item.y + 26, 13, categorySeal(d.category), gold);
            float end = item.x + item.width;
            int amount = x.sourceTalents ? x.sourceTalents : x.quantity;
            int diff = counter(end - 175, item.y + 14, amount,
                               amount + max(0, c.resources / max(1, x.sourceTalents ? 15 : x.resourcesEach)),
                               x.enchantments.empty() && x.writtenPsalms.empty(), ink);
            if (diff) {
                resizeIndex = i;
                newAmount = amount + diff;
            }
            text(name, item.x + 49, item.y + 4, 17, ink, 2, item.width - 291);
            string info = itemStat(c, d);
            if (!x.enchantments.empty())
                info = "Enchanted · " + info;
            if (!x.writtenPsalms.empty())
                info = "Inscribed · " + info;
            text(info, item.x + 49, item.y + 27, 14, dim, 0, item.width - 291);
            text(ep(itemSubunits(x) * x.quantity) + " EP", end - 182, item.y + 16, 15, oxblood, 1, 63, 1);
            if (button({end - 78, item.y + 9, 72, 34}, "Remove", 0,
                       "Remove this stack and recover " + to_string(x.resourcesEach * x.quantity) + " resources."))
                removeIndex = i;
            if (action({item.x, item.y, item.width - 180, item.height}, describe(d), true, "move:" + to_string(i),
                       name)) {
                owned = i;
                scroll["owned"] = {};
            }
        }
    }
    if (p.gear.empty())
        paragraph(f, "Set the amount on a market item, then drag it here or onto a storage heading.");
    finish(f);
    if (resizeIndex >= 0) {
        auto next = p;
        auto& item = next.gear[resizeIndex];
        if (item.sourceTalents) {
            auto trial = c;
            trial.resources += item.resourcesEach;
            string error;
            if (purchaseMundaneSource(trial, item.sourceMaterial, newAmount, error)) {
                auto storage = item.storage;
                item = trial.inventory.back();
                item.storage = storage;
                change(next);
            } else
                flash(error);
        } else {
            item.quantity = newAmount;
            item.wornQuantity = min(newAmount, item.wornQuantity);
            change(next);
        }
    }
    if (removeIndex >= 0) {
        auto next = p;
        auto id = next.gear[removeIndex].id;
        next.gear.erase(next.gear.begin() + removeIndex);
        if (equipmentById(id).category == "container" &&
            none_of(next.gear.begin(), next.gear.end(), [&](auto& z) { return z.id == id; }))
            for (auto& z : next.gear)
                if (z.storage == id) {
                    z.storage = "person";
                    z.wornQuantity = 0;
                }
        if (owned == removeIndex)
            owned = -1;
        else if (owned > removeIndex)
            --owned;
        change(move(next));
    }
    if (drop.empty() && drag.starts_with("buy:") && IsMouseButtonReleased(0) &&
        hit({a, top + 48, pane, packCut - top - 48}))
        drop = "person";
    if (!drop.empty()) {
        if (drag.starts_with("move:"))
            place(stoi(drag.substr(5)), drop);
        else if (drag.starts_with("buy:"))
            buy(drop);
    }
    f = panel("owned", {a, packCut + 6, pane, r.y + r.height - packCut - 6});
    inventory(f);
    finish(f);
}
