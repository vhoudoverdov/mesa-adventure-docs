#include "items.hpp"

#include <cmath>

#include "mathx.hpp"

namespace mesa {

static const char* kStatLabels[4] = {"Strength", "Dexterity", "Magic", "Vitality"};

std::vector<std::string> unmet_requirements(const Requirements& req, int level, const CharacterStats& st) {
    std::vector<std::string> out;
    if (level < req.level) out.push_back("Level " + std::to_string(req.level) + " (have " + std::to_string(level) + ")");
    for (int k = 0; k < 4; ++k)
        if (req.stat[k] > 0 && st.value(k) < req.stat[k])
            out.push_back(std::string(kStatLabels[k]) + " " + std::to_string(req.stat[k]) + " (have " + std::to_string(st.value(k)) + ")");
    return out;
}

std::string format_requirements(const Requirements& req) {
    std::string s = "Level " + std::to_string(req.level);
    for (int k = 0; k < 4; ++k)
        if (req.stat[k] > 0) s += ", " + std::to_string(req.stat[k]) + " " + kStatLabels[k];
    return s;
}

static Requirements req_from(const Json& j) {
    Requirements r;
    if (!j.is_object()) return r;
    r.level = std::max(1, j.get_i("level", 1));
    r.stat[0] = j.get_i("strength");
    r.stat[1] = j.get_i("dexterity");
    r.stat[2] = j.get_i("magic");
    r.stat[3] = j.get_i("vitality");
    return r;
}

// ------------------------------------------------------------------ InventoryItem
std::string InventoryItem::stat(const std::string& key) const {
    for (const auto& kv : stats)
        if (kv.first == key) return kv.second;
    return "";
}

void InventoryItem::set_stat(const std::string& key, const std::string& v) {
    for (auto& kv : stats)
        if (kv.first == key) {
            kv.second = v;
            return;
        }
    stats.emplace_back(key, v);
}

bool InventoryItem::has_usable_spell_charges() const {
    std::string cat = lower(trim(category)), sub = lower(trim(subtype));
    return (cat != "weapon" || sub == "mace") && !spell_id.empty() && max_charges > 0;
}

void InventoryItem::sync_charge_stat() {
    if (max_charges <= 0) return;
    if (has_usable_spell_charges()) {
        std::string cur = stat("Right-Click Spell");
        std::string sp = cur.substr(0, cur.find(" ("));
        if (sp.empty()) sp = spell_id;
        set_stat("Right-Click Spell", sp + " (" + std::to_string(charges) + "/" + std::to_string(max_charges) + ")");
    } else {
        set_stat("Charges", std::to_string(charges) + " / " + std::to_string(max_charges));
    }
}

bool InventoryItem::consume_charge() {
    if (max_charges <= 0 || charges <= 0) return false;
    charges = std::max(0, charges - 1);
    sync_charge_stat();
    return true;
}

int InventoryItem::recharge_full() {
    if (max_charges <= 0 || charges >= max_charges) return 0;
    int restored = max_charges - charges;
    charges = max_charges;
    charge_regen_accum = 0;
    sync_charge_stat();
    return restored;
}

bool InventoryItem::tick_charge_regen(double dt, double interval_s) {
    if (max_charges <= 0 || charges >= max_charges || dt <= 0) return false;
    double step = std::max(1.0, interval_s);
    charge_regen_accum += dt;
    bool gained = false;
    while (charge_regen_accum >= step && charges < max_charges) {
        charge_regen_accum -= step;
        ++charges;
        gained = true;
    }
    if (charges >= max_charges) charge_regen_accum = 0;
    if (gained) sync_charge_stat();
    return gained;
}

Json InventoryItem::to_json() const {
    Json d = Json::object();
    d.set("item_id", item_id);
    d.set("name", name);
    d.set("category", category);
    d.set("subtype", subtype);
    d.set("rarity", rarity);
    d.set("value_copper", value_copper);
    d.set("icon_key", icon_key);
    d.set("description", description);
    d.set("quantity", quantity);
    d.set("stackable", stackable);
    d.set("equipped", equipped);
    if (max_charges > 0) {
        d.set("charges", charges);
        d.set("max_charges", max_charges);
    }
    if (!spell_id.empty()) d.set("spell_id", spell_id);
    if (!ammo_type.empty()) d.set("ammo_type", ammo_type);
    if (rolled_min_damage > 0 && rolled_max_damage > 0) {
        d.set("rolled_min_damage", rolled_min_damage);
        d.set("rolled_max_damage", rolled_max_damage);
    }
    if (roll_quality >= 0) d.set("roll_quality", std::round(roll_quality * 1000.0) / 1000.0);
    if (!affixes.empty()) {
        Json a = Json::array();
        for (const auto& af : affixes) {
            Json o = Json::object();
            o.set("stat", af.stat);
            o.set("value", af.value);
            o.set("label", af.label);
            a.push(o);
        }
        d.set("affixes", a);
    }
    if (!stats.empty()) {
        Json s = Json::object();
        for (const auto& kv : stats) s.set(kv.first, kv.second);
        d.set("stats", s);
    }
    Json r = Json::object();
    r.set("level", req.level);
    r.set("strength", req.stat[0]);
    r.set("dexterity", req.stat[1]);
    r.set("magic", req.stat[2]);
    r.set("vitality", req.stat[3]);
    d.set("requirements", r);
    return d;
}

InventoryItem InventoryItem::from_json(const Json& j) {
    InventoryItem it;
    it.item_id = j.get_s("item_id");
    it.name = j.get_s("name", "Unknown Item");
    it.category = j.get_s("category", "misc");
    it.subtype = j.get_s("subtype");
    it.rarity = j.get_s("rarity", "common");
    it.value_copper = std::max(0, j.get_i("value_copper"));
    it.icon_key = j.get_s("icon_key", "generic");
    it.description = j.get_s("description");
    it.quantity = std::max(1, j.get_i("quantity", 1));
    it.stackable = j.get_b("stackable");
    it.equipped = j.get_b("equipped");
    int mc = std::max(0, j.get_i("max_charges"));
    it.max_charges = mc;
    it.charges = mc > 0 ? std::clamp(j.get_i("charges", mc), 0, mc) : 0;
    const Json& sid = j["spell_id"];
    it.spell_id = sid.is_string() ? sid.s() : "";
    const Json& am = j["ammo_type"];
    it.ammo_type = am.is_string() ? am.s() : "";
    it.rolled_min_damage = std::max(0, j.get_i("rolled_min_damage"));
    it.rolled_max_damage = std::max(0, j.get_i("rolled_max_damage"));
    it.roll_quality = j["roll_quality"].num(-1.0);
    for (const auto& a : j["affixes"].items())
        if (a.is_object()) it.affixes.push_back({a.get_s("stat"), a.get_s("label"), a.get_i("value")});
    for (const auto& kv : j["stats"].entries())
        it.stats.emplace_back(kv.first, kv.second.is_string() ? kv.second.s() : kv.second.dump());
    it.req = req_from(j["requirements"]);
    if (mc > 0) it.sync_charge_stat();
    return it;
}

// ------------------------------------------------------------------ weapons
bool WeaponStats::can_hit(float px, float pz, float facing_deg, float tx, float tz, float target_radius) const {
    float dx = tx - px, dz = tz - pz;
    float dist = std::hypot(dx, dz);
    if (dist > reach + target_radius) return false;
    if (dist < 0.55f) return true;
    float target_deg = std::atan2(dx, dz) * kRad2Deg;
    return std::fabs(wrap_deg(target_deg - facing_deg)) <= arc_half_deg;
}

static WeaponStats weapon_from_json(const Json& w) {
    WeaponStats s;
    s.id = w.get_s("id");
    s.name = w.get_s("name");
    s.category = w.get_s("category", "melee");
    s.damage_type = w["damage_type"].str("physical");
    s.min_damage = w.get_i("min_damage", 1);
    s.max_damage = std::max(s.min_damage, w.get_i("max_damage", 1));
    s.reach = w.get_f("reach", 2.5f);
    s.cooldown = w.get_f("cooldown", 0.5f);
    s.knockback = w.get_f("knockback", 3.f);
    s.arc_half_deg = w.get_f("arc_half_deg", 75.f);
    s.swing_duration = w.get_f("swing_duration", 0.26f);
    s.projectile_speed = w.get_f("projectile_speed", 0.f);
    s.two_handed = w.get_b("two_handed");
    s.dual_wield = w.get_b("dual_wield");
    s.thrusting = w.get_b("is_thrusting");
    s.is_mace = w.get_b("is_mace");
    std::string ty = w.get_s("__type");
    s.is_staff = ty == "InventoryStaffWeapon";
    s.ranged = ty == "InventoryRangedWeapon";
    s.ammo_type = w["ammo_type"].str("");
    s.spell_id = w["spell_id"].str("");
    s.charge_regen_seconds = w["charge_regen_seconds"].num(45.0);
    return s;
}

bool ItemDB::load(const std::string& path, std::string* err) {
    Json root = Json::load_file(path, err);
    if (!root.is_object()) return false;
    for (const auto& kv : root.entries()) {
        const Json& e = kv.second;
        ItemDef d;
        d.id = kv.first;
        d.base = InventoryItem::from_json(e["inventory"]);
        d.base.req = req_from(e["requirements"]);
        d.name = d.base.name;
        d.rarity = lower(d.base.rarity);
        d.category = d.base.category;
        d.subtype = d.base.subtype;
        d.in_catalog = e.get_b("in_catalog", true);
        d.two_handed = e.get_b("is_two_handed");
        d.dual_wield = e.get_b("is_dual_wield");
        d.heal_hp = e.get_i("heal_hp");
        d.vendor_sold = e.get_b("vendor_sold", true);
        d.vendor_sold_explicit = e.get_b("vendor_sold_explicit");
        d.vendor_bundle_size = std::max(1, e.get_i("vendor_bundle_size", 50));
        d.charge_regen_seconds = e["charge_regen_seconds"].num(45.0);
        if (lower(d.category) == "weapon" && e["weapon"].is_object()) d.weapon = weapon_from_json(e["weapon"]);
        for (const auto& v : e["variants"].items()) d.variants.push_back(InventoryItem::from_json(v));
        order_.push_back(d.id);
        defs_[d.id] = std::move(d);
    }
    return !defs_.empty();
}

const ItemDef* ItemDB::get(const std::string& id) const {
    auto it = defs_.find(id);
    return it == defs_.end() ? nullptr : &it->second;
}

InventoryItem ItemDB::make_base(const std::string& id, int quantity) const {
    const ItemDef* d = get(id);
    InventoryItem it = d ? d->base : InventoryItem{};
    if (!d) {
        it.item_id = id;
        it.name = id;
    }
    it.quantity = std::max(1, quantity);
    it.equipped = false;
    return it;
}

InventoryItem ItemDB::make(const std::string& id, int quantity, PyRandom& rng) const {
    const ItemDef* d = get(id);
    if (!d || d->variants.empty()) return make_base(id, quantity);
    InventoryItem it = d->variants[static_cast<size_t>(rng.randbelow(static_cast<uint64_t>(d->variants.size())))];
    it.quantity = std::max(1, quantity);
    it.equipped = false;
    return it;
}

std::optional<WeaponStats> ItemDB::weapon_for(const InventoryItem& it) const {
    const ItemDef* d = get(it.item_id);
    if (!d || !d->weapon) return std::nullopt;
    WeaponStats w = *d->weapon;
    if (it.rolled_min_damage > 0 && it.rolled_max_damage > 0) {
        w.min_damage = it.rolled_min_damage;
        w.max_damage = std::max(it.rolled_min_damage, it.rolled_max_damage);
    }
    if (!it.spell_id.empty()) w.spell_id = it.spell_id;
    w.edges = parse_elemental_edges(it.stats);
    w.charge_regen_seconds = d->charge_regen_seconds;
    return w;
}

std::string ItemDB::ammo_type_of(const InventoryItem& it) const {
    std::string cat = lower(trim(it.category));
    if (cat == "ammo") {
        if (!trim(it.ammo_type).empty()) return lower(trim(it.ammo_type));
        const ItemDef* d = get(it.item_id);
        if (d && !d->base.ammo_type.empty()) return lower(d->base.ammo_type);
        return lower(trim(it.subtype.empty() ? it.item_id : it.subtype));
    }
    return "";
}

bool ItemDB::is_dual_wield(const InventoryItem& it) const {
    if (lower(trim(it.category)) != "weapon") return false;
    std::string h = lower(it.stat("Hands"));
    if (h.find("dual-wield") != std::string::npos || h.find("dual_wield") != std::string::npos) return true;
    const ItemDef* d = get(it.item_id);
    return d && d->dual_wield;
}

bool ItemDB::is_two_handed(const InventoryItem& it) const {
    if (lower(trim(it.category)) != "weapon") return false;
    if (is_dual_wield(it)) return true;
    std::string h = lower(it.stat("Hands"));
    if (h.find("two-handed") != std::string::npos || h.find("two_handed") != std::string::npos) return true;
    const ItemDef* d = get(it.item_id);
    return d && d->two_handed;
}

std::vector<std::string> ItemDB::ids_by_rarity(const std::string& r, bool catalog_only) const {
    std::vector<std::string> out;
    for (const auto& id : order_) {
        const ItemDef& d = defs_.at(id);
        if (catalog_only && !d.in_catalog) continue;
        if (d.rarity == r) out.push_back(id);
    }
    return out;
}

// ------------------------------------------------------------------ equip rules
std::optional<std::string> equip_slot_key(const InventoryItem& it) {
    std::string cat = lower(trim(it.category)), sub = lower(trim(it.subtype));
    static const char* eq[] = {"weapon", "armor", "trinket", "profession", "shield", "offhand"};
    bool ok = false;
    for (const char* c : eq) ok = ok || cat == c;
    if (!ok) return std::nullopt;
    if (cat == "shield" || cat == "offhand" || sub == "shield") return std::string("offhand");
    auto has = [&](const char* s) { return sub.find(s) != std::string::npos; };
    if (cat == "armor") {
        std::string slot = lower(trim(it.stat("Slot")));
        if (slot == "head" || slot == "chest" || slot == "legs") return "armor:" + slot;
        if (has("helm") || has("head") || has("hat") || has("hood") || has("crown")) return std::string("armor:head");
        if (has("leg") || has("pant") || has("greave") || has("chauss")) return std::string("armor:legs");
        return std::string("armor:chest");
    }
    if (cat == "trinket") {
        if (has("charm") || lower(it.stat("Slot")).find("charm") != std::string::npos) return std::string("trinket:charm");
        return std::string("trinket:necklace");
    }
    if (cat == "profession") return "profession:" + (sub.empty() ? lower(trim(it.item_id)) : sub);
    return cat;
}

bool is_paper_doll_item(const InventoryItem* it) {
    if (!it || !it->equipped) return false;
    auto k = equip_slot_key(*it);
    if (!k) return false;
    static const char* keys[] = {"armor:head", "armor:chest", "armor:legs", "weapon", "offhand", "trinket:necklace", "trinket:charm"};
    for (const char* s : keys)
        if (*k == s) return true;
    return false;
}

// ------------------------------------------------------------------ bag
int InventoryBag::used_slots() const {
    int n = 0;
    if (paper_doll) {
        for (int i = 0; i < base_capacity; ++i)
            if (slots[static_cast<size_t>(i)] && !is_paper_doll_item(slots[static_cast<size_t>(i)].get())) ++n;
        return n;
    }
    for (const auto& s : slots) n += s ? 1 : 0;
    return n;
}

std::optional<int> InventoryBag::find_empty() {
    for (int i = 0; i < base_capacity; ++i)
        if (!slots[static_cast<size_t>(i)]) return i;
    if (paper_doll)
        for (int i = 0; i < base_capacity; ++i)
            if (is_paper_doll_item(slots[static_cast<size_t>(i)].get())) {
                slots.push_back(slots[static_cast<size_t>(i)]);
                slots[static_cast<size_t>(i)] = nullptr;
                capacity = static_cast<int>(slots.size());
                return i;
            }
    return std::nullopt;
}

bool InventoryBag::has_grid_room_for(const InventoryItem* it) const {
    for (int k = 0; k < base_capacity; ++k)
        if (!slots[static_cast<size_t>(k)] || slots[static_cast<size_t>(k)].get() == it) return true;
    return false;
}

void InventoryBag::normalize_equipment() {
    if (!paper_doll) return;
    size_t base = static_cast<size_t>(base_capacity);
    size_t i = base;
    while (i < slots.size()) {
        ItemPtr it = slots[i];
        if (!it) {
            slots.erase(slots.begin() + static_cast<long>(i));
            continue;
        }
        if (is_paper_doll_item(it.get())) {
            ++i;
            continue;
        }
        size_t dest = base;
        for (size_t k = 0; k < base; ++k)
            if (!slots[k]) { dest = k; break; }
        if (dest < base) {
            slots[dest] = it;
            slots.erase(slots.begin() + static_cast<long>(i));
            continue;
        }
        for (size_t k = 0; k < base; ++k)
            if (is_paper_doll_item(slots[k].get())) {
                std::swap(slots[i], slots[k]);
                break;
            }
        ++i;
    }
    capacity = static_cast<int>(slots.size());
}

bool InventoryBag::set(int idx, ItemPtr it) {
    if (idx < 0 || idx >= capacity) return false;
    slots[static_cast<size_t>(idx)] = std::move(it);
    return true;
}

std::optional<int> InventoryBag::add_item(const InventoryItem& item) {
    if (item.stackable) {
        int remaining = std::max(1, item.quantity);
        std::optional<int> first;
        for (size_t idx = 0; idx < slots.size(); ++idx) {
            auto& ex = slots[idx];
            if (ex && ex->item_id == item.item_id && ex->quantity < MAX_STACK_SIZE) {
                int add_n = std::min(MAX_STACK_SIZE - ex->quantity, remaining);
                ex->quantity += add_n;
                remaining -= add_n;
                if (!first) first = static_cast<int>(idx);
                if (remaining <= 0) return first;
            }
        }
        while (remaining > 0) {
            auto idx = find_empty();
            if (!idx) break;
            int chunk = std::min(MAX_STACK_SIZE, remaining);
            auto placed = std::make_shared<InventoryItem>(item);
            placed->quantity = chunk;
            slots[static_cast<size_t>(*idx)] = placed;
            remaining -= chunk;
            if (!first) first = idx;
        }
        return first;
    }
    auto idx = find_empty();
    if (idx) slots[static_cast<size_t>(*idx)] = std::make_shared<InventoryItem>(item);
    return idx;
}

bool InventoryBag::move_or_swap(int s, int d) {
    if (s < 0 || d < 0 || s >= capacity || d >= capacity || s == d) return false;
    ItemPtr src = slots[static_cast<size_t>(s)];
    if (!src) return false;
    ItemPtr dst = slots[static_cast<size_t>(d)];
    if (dst && src->stackable && dst->item_id == src->item_id && dst->quantity < MAX_STACK_SIZE) {
        int moved = std::min(MAX_STACK_SIZE - dst->quantity, src->quantity);
        dst->quantity += moved;
        src->quantity -= moved;
        if (src->quantity <= 0) slots[static_cast<size_t>(s)] = nullptr;
        return true;
    }
    slots[static_cast<size_t>(d)] = src;
    slots[static_cast<size_t>(s)] = dst;
    return true;
}

ItemPtr InventoryBag::remove(int idx) {
    if (idx < 0 || idx >= capacity) return nullptr;
    ItemPtr it = slots[static_cast<size_t>(idx)];
    slots[static_cast<size_t>(idx)] = nullptr;
    return it;
}

// ------------------------------------------------------------------ inventory
void Inventory::set_paper_doll(bool on) {
    for (auto& b : bags) {
        b.paper_doll = on;
        b.normalize_equipment();
    }
}

std::optional<int> Inventory::add_item(const InventoryItem& it) {
    for (auto& b : bags)
        if (auto s = b.add_item(it)) return s;
    return std::nullopt;
}

ItemPtr Inventory::remove_slot(int idx) {
    ItemPtr it = active_bag().remove(idx);
    if (it) it->equipped = false;
    return it;
}

Inventory::ConsumeResult Inventory::consume_slot(int idx) {
    ItemPtr it = get_slot(idx);
    if (!it) return {false, "No item in that slot.", std::nullopt};
    if (lower(trim(it->category)) != "consumable") return {false, it->name + " cannot be consumed.", std::nullopt};
    InventoryItem c = *it;
    c.quantity = 1;
    if (it->quantity > 1) --it->quantity;
    else active_bag().remove(idx);
    return {true, "Consumed " + c.name + ".", c};
}

ItemPtr Inventory::get_equipped(const std::string& category, const std::string& subtype) const {
    std::string cat = lower(trim(category)), sub = lower(trim(subtype));
    std::string target;
    if (cat == "profession" && !sub.empty()) target = "profession:" + sub;
    else if (cat == "armor" && (sub == "head" || sub == "chest" || sub == "legs")) target = "armor:" + sub;
    else if (cat == "armor" && sub.empty()) target = "armor:chest";
    else if (cat == "trinket" && (sub == "necklace" || sub == "charm")) target = "trinket:" + sub;
    else if (cat == "shield" || cat == "offhand" || sub == "shield") target = "offhand";
    else target = cat;
    for (const auto& b : bags)
        for (const auto& it : b.slots)
            if (it && it->equipped) {
                auto k = equip_slot_key(*it);
                std::string ks = k ? *k : "";
                if (ks == target || (cat == "profession" && sub.empty() && ks.rfind("profession:", 0) == 0) ||
                    (cat == "trinket" && sub.empty() && ks.rfind("trinket:", 0) == 0))
                    return it;
            }
    return nullptr;
}

ItemPtr Inventory::get_equipped_for_item(const InventoryItem* item) const {
    if (!item || item->equipped) return nullptr;
    auto key = equip_slot_key(*item);
    if (!key) return nullptr;
    for (const auto& b : bags)
        for (const auto& eq : b.slots)
            if (eq && eq->equipped && eq.get() != item) {
                auto ek = equip_slot_key(*eq);
                if (ek == key) return eq;
                if (*key == "offhand" && ek && *ek == "weapon" && db && db->is_two_handed(*eq)) return eq;
                if (*key == "weapon" && db && db->is_two_handed(*item) && ek && *ek == "offhand") return eq;
            }
    return nullptr;
}

std::vector<ItemPtr> Inventory::equipped_items() const {
    std::vector<ItemPtr> out;
    for (const auto& b : bags)
        for (const auto& it : b.slots)
            if (it && it->equipped) out.push_back(it);
    return out;
}

CharacterStats Inventory::compute_stats(const StatBlock& allocated, const std::vector<const InventoryItem*>& ignoring,
                                        const StatAccumulator* effects) const {
    StatAccumulator acc;
    if (effects) acc = *effects;
    acc.alloc = allocated;
    for (const auto& it : equipped_items()) {
        if (std::find(ignoring.begin(), ignoring.end(), it.get()) != ignoring.end()) continue;
        acc.apply_item_stats(it->stats, it->category);
        for (const auto& af : it->affixes) acc.apply_affix(af.stat, af.value);
    }
    return acc.build();
}

std::vector<std::string> Inventory::unmet_requirements_for(const InventoryItem& it,
                                                           const std::vector<const InventoryItem*>& ignoring) const {
    if (!requirement_provider) return {};
    auto [level, alloc] = requirement_provider();
    return unmet_requirements(it.req, level, compute_stats(alloc, ignoring));
}

std::pair<bool, std::string> Inventory::equip_slot(int idx) {
    ItemPtr item = get_slot(idx);
    if (!item) return {false, "No item in that slot."};
    auto key = equip_slot_key(*item);
    if (!key) return {false, item->name + " cannot be equipped."};
    InventoryBag* bag_of = &active_bag();
    for (auto& b : bags)
        for (auto& s : b.slots)
            if (s == item) bag_of = &b;
    if (item->equipped) {
        if (bag_of->paper_doll && !bag_of->has_grid_room_for(item.get()))
            return {false, "No room in your pack to unequip " + item->name + "."};
        item->equipped = false;
        return {true, "Unequipped " + item->name + "."};
    }
    std::vector<std::pair<ItemPtr, std::string>> to_unequip;
    for (auto& b : bags)
        for (auto& other : b.slots) {
            if (!other || other == item || !other->equipped) continue;
            auto ok = equip_slot_key(*other);
            if (ok == key) to_unequip.emplace_back(other, other->name);
            else if (*key == "weapon" && db && db->is_two_handed(*item) && ok && *ok == "offhand")
                to_unequip.emplace_back(other, other->name + " (two-handed)");
            else if (*key == "offhand" && ok && *ok == "weapon" && db && db->is_two_handed(*other))
                to_unequip.emplace_back(other, other->name + " (two-handed)");
        }
    if (bag_of->paper_doll && !to_unequip.empty()) {
        int returning = 0, free = 0;
        for (auto& [o, n] : to_unequip) {
            (void)n;
            if (is_paper_doll_item(o.get())) {
                ++returning;
                for (int k = 0; k < bag_of->base_capacity; ++k)
                    if (bag_of->slots[static_cast<size_t>(k)] == o) ++free;
            }
        }
        for (int k = 0; k < bag_of->base_capacity; ++k) {
            if (!bag_of->slots[static_cast<size_t>(k)]) ++free;
            if (bag_of->slots[static_cast<size_t>(k)] == item) ++free;
        }
        if (returning > free) return {false, "No room in your pack to swap out your current gear for " + item->name + "."};
    }
    std::vector<const InventoryItem*> ign;
    for (auto& [o, n] : to_unequip) ign.push_back(o.get());
    auto missing = unmet_requirements_for(*item, ign);
    if (!missing.empty()) {
        std::string m;
        for (size_t i = 0; i < missing.size(); ++i) m += (i ? ", " : "") + missing[i];
        return {false, "Cannot equip " + item->name + ": requires " + m + "."};
    }
    std::string replaced;
    for (auto& [o, n] : to_unequip) {
        o->equipped = false;
        replaced += (replaced.empty() ? "" : ", ") + n;
    }
    item->equipped = true;
    if (!replaced.empty()) return {true, "Equipped " + item->name + " (unequipped " + replaced + ")."};
    return {true, "Equipped " + item->name + "."};
}

bool Inventory::has_item(const std::string& id) const {
    for (const auto& b : bags)
        for (const auto& it : b.slots)
            if (it && it->item_id == id) return true;
    return false;
}

int Inventory::count_ammo(const std::string& ammo) const {
    std::string t = lower(trim(ammo));
    if (t.empty() || !db) return 0;
    int total = 0;
    for (const auto& b : bags)
        for (const auto& it : b.slots)
            if (it && db->ammo_type_of(*it) == t) total += std::max(0, it->quantity);
    return total;
}

std::optional<InventoryItem> Inventory::consume_ammo(const std::string& ammo, int amount) {
    int need = std::max(1, amount);
    std::string t = lower(trim(ammo));
    if (t.empty() || count_ammo(t) < need) return std::nullopt;
    int remaining = need;
    std::optional<InventoryItem> proto;
    for (auto& b : bags)
        for (int idx = 0; idx < static_cast<int>(b.slots.size()); ++idx) {
            auto& it = b.slots[static_cast<size_t>(idx)];
            if (!it || db->ammo_type_of(*it) != t) continue;
            if (!proto) {
                proto = *it;
                proto->quantity = need;
                proto->equipped = false;
            }
            int take = std::min(remaining, std::max(0, it->quantity));
            it->quantity -= take;
            remaining -= take;
            if (it->quantity <= 0) b.remove(idx);
            if (remaining <= 0) return proto;
        }
    return proto;
}

std::vector<ItemPtr> Inventory::tick_staff_charges(double dt) {
    std::vector<ItemPtr> out;
    if (dt <= 0) return out;
    for (auto& b : bags)
        for (auto& it : b.slots) {
            if (!it || it->max_charges <= 0 || it->charges >= it->max_charges) continue;
            const ItemDef* d = db ? db->get(it->item_id) : nullptr;
            if (it->tick_charge_regen(dt, d ? d->charge_regen_seconds : 45.0)) out.push_back(it);
        }
    return out;
}

Json Inventory::to_json() const {
    Json d = Json::object();
    d.set("active_bag_idx", active_bag_idx);
    d.set("starters_seeded", true);
    Json arr = Json::array();
    for (const auto& b : bags) {
        Json bj = Json::object();
        bj.set("name", b.name);
        bj.set("capacity", b.capacity);
        bj.set("base_capacity", b.base_capacity);
        Json sl = Json::object();
        for (size_t i = 0; i < b.slots.size(); ++i)
            if (b.slots[i]) sl.set(std::to_string(i), b.slots[i]->to_json());
        bj.set("slots", sl);
        arr.push(bj);
    }
    d.set("bags", arr);
    return d;
}

Inventory Inventory::from_json(const Json& j, const ItemDB& db) {
    Inventory inv;
    inv.db = &db;
    inv.bags.clear();
    for (const auto& bj : j["bags"].items()) {
        InventoryBag b;
        int cap = std::max(1, bj.get_i("capacity", DEFAULT_BAG_SLOTS));
        b.name = bj.get_s("name", "Backpack");
        b.capacity = cap;
        b.base_capacity = std::clamp(bj.get_i("base_capacity", cap), 1, cap);
        b.slots.assign(static_cast<size_t>(cap), nullptr);
        for (const auto& kv : bj["slots"].entries()) {
            int idx = std::atoi(kv.first.c_str());
            if (idx >= 0 && idx < cap && kv.second.is_object()) {
                auto it = std::make_shared<InventoryItem>(InventoryItem::from_json(kv.second));
                if (!it->item_id.empty()) {
                    if (const ItemDef* d = db.get(it->item_id); d && !kv.second.has("requirements")) it->req = d->base.req;
                    b.slots[static_cast<size_t>(idx)] = it;
                }
            }
        }
        inv.bags.push_back(std::move(b));
    }
    if (inv.bags.empty()) return starter(db);
    inv.active_bag_idx = std::clamp(j.get_i("active_bag_idx"), 0, static_cast<int>(inv.bags.size()) - 1);
    return inv;
}

Inventory Inventory::starter(const ItemDB& db) {
    Inventory inv;
    inv.db = &db;
    const char* ids[] = {"short_sword", "pickaxe", "fishing_rod"};
    for (int i = 0; i < 3; ++i) {
        auto it = std::make_shared<InventoryItem>(db.make_base(ids[i]));
        it->equipped = true;
        inv.bags[0].set(i, it);
    }
    return inv;
}

}  // namespace mesa
