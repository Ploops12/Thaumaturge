#pragma once
#include "ui.hpp"

string bindingEffects(const Character&, const Artifice&);
string potionEffects(const Formula&);
string traitNote(const string& key, const string& id);
string equipmentSummary(const Character&, const EquipmentDefinition&);
string equipmentDetail(const EquipmentDefinition&);
struct App : UI {
    CreationSession session;
    const CreationPlan& p = session.plan;
    const CreationBuild& b = session.current;
    const Character& c = b.hero;
    S page = S::Race;
    bool dirty = false, quit = false;
    string search, message;
    double until = 0;
    int artsTab = 0, editingDesign = -1;
    Formula brew;
    Artifice relic;
    void arts(R r);
    void savedWorks(Flow& f);
    void laboratory(R r);
    void sheet(R r);
    string describeOption(const string& id);
    map<string, bool> folded;
    // Modal callbacks capture keys or indices, never references to a frame's layout.
    string modal, title, selected, file, exportError;
    Options options;
    function<void(string)> pickAction;
    function<void()> accept;
    string shopId, category = "all", material, flavor, sortBy = "catalog";
    map<string, int> quantities;
    int owned = -1;
    bool affordable = false;
    optional<PsalmDraft> draft;
    optional<Carrier> effectStage;
    vector<PsalmDraft> edits, redos;
    string tray = "Effects", family = "damage", spellSearch;
    V origin{.18f, .5f}, target{.73f, .5f};
    int moving = 0;
    map<string, string> disabledChoices;
    void frame();
    void go(S s);
    void change(CreationPlan next);
    void flash(string msg) {
        message = playerMessage(msg);
        until = GetTime() + 4;
    }
    void picker(string title, Options list, string current, function<void(string)> onPick);
    void confirm(string prompt, function<void()> onYes);
    void dialog();
    void exportDialog();
    void writeFile();
    void branch(CreationPlan next);
    void editor(R r);
    void choices(Flow& f, string feature = "");
    void traits(Flow& f);
    void abilities(Flow& f);
    void skills(R r);

    void spells(Flow& f);
    void shop(R r);
    void buy(string storage = "person");
    void chooseMount(function<void()> resume);
    void place(int index, string dest);
    void shopDetail(Flow& f);
    void inventory(Flow& f);
    void compose(PsalmUse use, int item = -1, int index = -1, bool copy = false);
    void workshop(R r);
    void diagram(R r, const PsalmPreview& v);
    void history(bool redo);
};
