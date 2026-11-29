// Hidden causes (hidden.h, docs/detail-world-model.md section 3.4; tasks/m2): every value is made again from the seed and the
// day with keyed draws, so nothing is saved and the order of the calls never matters. world/ and sim/ only.
#include "world/hidden.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "core/rng.h"
#include "vendor/json.hpp"

namespace sm {
namespace {

using nlohmann::json;

constexpr char kFile[] = "events.json";
constexpr char kTable[] = "events";
constexpr std::string_view kHidden = "hidden.";   // every hidden source starts with it (observe/record.cpp drops these causes)
constexpr std::string_view kItem = "[p]";         // the product's place in a source

[[noreturn]] void fail(const std::string& message) { throw std::runtime_error(message); }

std::string quoted(const std::string& value) { return "\"" + value + "\""; }
std::string counted(double value) { return "(" + std::to_string(value) + ")"; }
std::string counted(int value) { return "(" + std::to_string(value) + ")"; }
// Places in a message, like "events[2]" and "events[2].from".
std::string itemAt(std::size_t index) { return "events[" + std::to_string(index) + "]"; }
std::string fieldAt(const std::string& place, const char* key) { return place + "." + key; }

bool startsWith(const std::string& text, std::string_view prefix) { return std::string_view(text).rfind(prefix, 0) == 0; }

// A member of the row: null when absent. A member of another type than expected is an error naming its place.
const json* opt(const json& row, const char* key) {
    const json::const_iterator it = row.find(key);
    return it == row.end() ? nullptr : &*it;
}
const json& field(const json& row, const char* key, const std::string& place) {
    const json* value = opt(row, key);
    if (value == nullptr) fail(fieldAt(place, key) + " is missing");
    return *value;
}
std::string asText(const json& value, const std::string& place) {
    if (!value.is_string()) fail(place + " is not a string");
    return value.get<std::string>();
}
std::int64_t asInteger(const json& value, const std::string& place) {
    if (!value.is_number_integer()) fail(place + " is not an integer");
    return value.get<std::int64_t>();
}
double asNumber(const json& value, const std::string& place) {
    if (!value.is_number()) fail(place + " is not a number");
    return value.get<double>();
}

// One row of the table; an absent member keeps the default of hidden.h.
HiddenEventDef readEvent(const json& row, std::size_t index) {
    const std::string place = itemAt(index);
    if (!row.is_object()) fail(place + " is not an object");
    HiddenEventDef event;
    event.id = asText(field(row, "id", place), fieldAt(place, "id"));
    event.source = asText(field(row, "source", place), fieldAt(place, "source"));
    event.effectId = asText(field(row, "effectId", place), fieldAt(place, "effectId"));
    if (const json* from = opt(row, "from")) event.from = static_cast<int>(asInteger(*from, fieldAt(place, "from")));
    if (const json* to = opt(row, "to")) event.to = static_cast<int>(asInteger(*to, fieldAt(place, "to")));
    if (const json* chance = opt(row, "chance")) event.chance = asNumber(*chance, fieldAt(place, "chance"));
    if (const json* decoy = opt(row, "decoy")) {
        if (!decoy->is_boolean()) fail(fieldAt(place, "decoy") + " is not true or false");
        event.decoy = decoy->get<bool>();
    }
    if (const json* duration = opt(row, "duration")) {
        event.duration = static_cast<int>(asInteger(*duration, fieldAt(place, "duration")));
    }
    if (const json* products = opt(row, "products")) {
        const std::string productsPlace = fieldAt(place, "products");
        if (!products->is_array()) fail(productsPlace + " is not an array");
        for (std::size_t i = 0; i < products->size(); ++i) {
            event.products.push_back(asText(products->at(i), productsPlace + "[" + std::to_string(i) + "]"));
        }
    }
    return event;
}

// The row against the rules of hidden.h: one problem per broken rule, naming the event.
void checkEvent(const json& row, const HiddenEventDef& event, std::vector<std::string>& problems) {
    const std::string place = "event " + quoted(event.id);
    if (!startsWith(event.source, kHidden)) {
        problems.push_back(place + ": the source must start with " + std::string(kHidden));
    }
    const json* from = opt(row, "from");
    const json* to = opt(row, "to");
    const json* chance = opt(row, "chance");
    const bool window = from != nullptr || to != nullptr;
    if (window && chance != nullptr) problems.push_back(place + ": from/to and chance are both set");
    if (!window && chance == nullptr) problems.push_back(place + ": neither from/to nor chance is set");
    if (window && (from == nullptr || to == nullptr || event.from < 0)) {
        problems.push_back(place + ": the fixed window needs from (0 or more) and to");
    }
    if (chance != nullptr) {
        if (!(event.chance >= 0.0 && event.chance <= 1.0)) {
            problems.push_back(place + ": chance must be within 0..1 " + counted(event.chance));
        }
        if (event.duration < 1) problems.push_back(place + ": duration must be 1 or more " + counted(event.duration));
    }
    if (event.source.find(kItem) != std::string::npos && event.products.empty()) {
        problems.push_back(place + ": a source with " + std::string(kItem) + " needs products");
    }
}

// The "events" table of the document.
const json& eventTable(const json& doc) {
    const std::string place(kFile);
    if (!doc.is_object()) fail(place + " is not an object");
    const json& table = field(doc, kTable, place);
    if (!table.is_array()) fail(fieldAt(place, kTable) + " is not an array");
    return table;
}

// The table, in id order. A file with broken JSON or a member of the wrong type gives one problem (its first error) and no
// event. A row that breaks a rule of hidden.h gives its problems and stays: the caller refuses data that has problems.
std::vector<HiddenEventDef> readEvents(const std::string& text, std::vector<std::string>& problems) {
    std::vector<HiddenEventDef> events;
    try {
        const json doc = json::parse(text);
        const json& table = eventTable(doc);
        std::vector<std::string> rowProblems;   // kept back: they come only when the whole table was read
        std::set<std::string> ids;
        for (std::size_t i = 0; i < table.size(); ++i) {
            events.push_back(readEvent(table.at(i), i));
            const HiddenEventDef& event = events.back();
            if (!ids.insert(event.id).second) rowProblems.push_back("events: duplicate id " + quoted(event.id));
            checkEvent(table.at(i), event, rowProblems);
        }
        problems.insert(problems.end(), rowProblems.begin(), rowProblems.end());
    } catch (const std::exception& e) {
        problems.push_back(std::string(kFile) + ": " + e.what());
        return {};
    }
    std::stable_sort(events.begin(), events.end(), [](const HiddenEventDef& a, const HiddenEventDef& b) { return a.id < b.id; });
    return events;
}

// A fixed window (hidden.h): from is 0 or more; otherwise the event is a chance event.
bool fixedWindow(const HiddenEventDef& event) { return event.from >= 0; }

// The latest day of [day - duration + 1, day] whose draw starts the event, or -1. Days before the first one (0) do not exist.
int latestStart(const HiddenEventDef& event, std::uint64_t seed, int day) {
    for (int back = 0; back < event.duration; ++back) {
        const int d = day - back;
        if (d < 0) break;
        if (uniform(seed, "hidden", event.id, d) < event.chance) return d;
    }
    return -1;
}

// The source of the event's cause on the day, or "" when the event is not active. The fixed window lasts from .. to; the chance
// event, duration days from a start. "[p]" becomes the product drawn for the latest start (hidden.h); a "[p]" source without
// candidates names no cause (the loader reports it).
std::string activeSource(const HiddenEventDef& event, std::uint64_t seed, int day) {
    if (fixedWindow(event)) return event.from <= day && day <= event.to ? event.source : std::string();
    const int start = latestStart(event, seed, day);
    if (start < 0) return std::string();
    const std::size_t item = event.source.find(kItem);
    if (item == std::string::npos) return event.source;
    if (event.products.empty()) return std::string();
    const std::size_t candidate = draw(seed, "hidden2", event.id, start) % event.products.size();
    return event.source.substr(0, item) + "[" + event.products[candidate] + "]" + event.source.substr(item + kItem.size());
}

}  // namespace

std::vector<HiddenEventDef> loadHiddenEvents(const std::string& dir, std::vector<std::string>& problems) {
    const std::string base = dir.empty() || dir.back() == '/' || dir.back() == '\\' ? dir : dir + "/";
    // u8path: the path is UTF-8, as core/game_data.cpp reads the other files.
    std::ifstream in(std::filesystem::u8path(base + kFile), std::ios::binary);
    if (!in) return {};   // no file: no events, no problem (hidden.h)
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return readEvents(buffer.str(), problems);
}

Causes hiddenCausesOf(const std::vector<HiddenEventDef>& events, std::uint64_t seed, int day) {
    Causes causes;
    for (const HiddenEventDef& event : events) {
        const std::string source = activeSource(event, seed, day);
        if (!source.empty()) causes[source] = 1.0;
    }
    return causes;
}

std::vector<std::string> activeHiddenEffects(const std::vector<HiddenEventDef>& events, std::uint64_t seed, int day) {
    std::vector<std::string> ids;   // the order of the events, which loadHiddenEvents sorts by id
    for (const HiddenEventDef& event : events) {
        if (activeSource(event, seed, day).empty()) continue;
        if (std::find(ids.begin(), ids.end(), event.effectId) == ids.end()) ids.push_back(event.effectId);
    }
    return ids;
}

void zeroDecoys(TrueParams& truth, const std::vector<HiddenEventDef>& events) {
    for (const HiddenEventDef& e : events)
        if (e.decoy) truth.coefs[e.effectId] = 0.0;
}

}  // namespace sm
