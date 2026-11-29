#include "Inventory.h"
#include "Cloud.h"
#include "Platform.h"
#include "cJSON.h"
#include <algorithm>
#include <atomic>
#include <mutex>
#include <stdio.h>

namespace {
constexpr const char* TAG = "inventory";

struct RosterClass {
  std::string              name;
  std::vector<std::string> people;
};
struct Project {
  std::string name;
  std::string cls;          // empty = every class
};

// Barcode lookup: positions in g_items sorted by (barcode, position), so a scan is a binary
// search and duplicate barcodes resolve to the first row, as in the Sheet.
using BarcodeIndex = std::vector<uint32_t>;

std::mutex               g_mutex;
std::vector<RosterClass> g_roster;
std::vector<Project>     g_projects;
std::vector<Item>        g_items;
BarcodeIndex             g_index;
std::atomic<uint32_t>    g_revision{0};
uint32_t                 g_cacheCrc = 0;
uint32_t                 g_snapshotRev = UINT32_MAX;   // g_revision right after the last parse

uint32_t crc32(const std::string& s) {
  uint32_t c = 0xFFFFFFFFu;
  for (unsigned char b : s) {
    c ^= b;
    for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
  }
  return ~c;
}

std::string cachePath() { return std::string(Platform::dataDir()) + "/inventory.json"; }

BarcodeIndex buildIndex(const std::vector<Item>& items) {
  BarcodeIndex idx(items.size());
  for (uint32_t i = 0; i < idx.size(); ++i) idx[i] = i;
  std::sort(idx.begin(), idx.end(), [&items](uint32_t a, uint32_t b) {
    const int c = items[a].barcode.compare(items[b].barcode);
    return c < 0 || (c == 0 && a < b);
  });
  return idx;
}

BarcodeIndex::iterator lowerBoundLocked(const std::string& barcode) {
  return std::lower_bound(g_index.begin(), g_index.end(), barcode,
                          [](uint32_t i, const std::string& code) { return g_items[i].barcode < code; });
}

Item* findLocked(const std::string& barcode) {
  const auto it = lowerBoundLocked(barcode);
  if (it == g_index.end() || g_items[*it].barcode != barcode) return nullptr;
  return &g_items[*it];
}

std::string str(const cJSON* obj, const char* key) {
  const cJSON* v = cJSON_GetObjectItemCaseSensitive(obj, key);
  return cJSON_IsString(v) && v->valuestring ? v->valuestring : "";
}

// {"ok":true,"roster":[{"class":"2A","people":["Ava"]}],
//  "projects":["Film Club"],"projectInfo":[{"name":"Film Club","class":""}],
//  "items":[{"barcode":"0123","name":"TI-84 #1","out":false,"holder":"","desc":"...","img":"<hash>"}]}
bool parseSnapshot(const std::string& json) {
  cJSON* doc = cJSON_ParseWithLength(json.data(), json.size());
  if (!doc) return false;
  if (!cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(doc, "ok"))) {
    cJSON_Delete(doc);
    return false;
  }

  std::vector<RosterClass> roster;
  const cJSON* c;
  cJSON_ArrayForEach(c, cJSON_GetObjectItemCaseSensitive(doc, "roster")) {
    RosterClass rc{str(c, "class"), {}};
    const cJSON* p;
    cJSON_ArrayForEach(p, cJSON_GetObjectItemCaseSensitive(c, "people"))
      if (cJSON_IsString(p)) rc.people.push_back(p->valuestring);
    roster.push_back(std::move(rc));
  }

  std::vector<Project> projects;
  const cJSON* info = cJSON_GetObjectItemCaseSensitive(doc, "projectInfo");
  if (cJSON_IsArray(info)) {
    const cJSON* p;
    cJSON_ArrayForEach(p, info) {
      Project pr{str(p, "name"), str(p, "class")};
      if (!pr.name.empty()) projects.push_back(std::move(pr));
    }
  } else {                                           // older script: names only, every class
    const cJSON* p;
    cJSON_ArrayForEach(p, cJSON_GetObjectItemCaseSensitive(doc, "projects"))
      if (cJSON_IsString(p) && *p->valuestring) projects.push_back({p->valuestring, ""});
  }

  std::vector<Item> items;
  const cJSON* it;
  cJSON_ArrayForEach(it, cJSON_GetObjectItemCaseSensitive(doc, "items")) {
    Item item;
    item.barcode     = str(it, "barcode");
    item.name        = str(it, "name");
    item.checkedOut  = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(it, "out"));
    item.holder      = str(it, "holder");
    item.description = str(it, "desc");
    item.photoHash   = str(it, "img");
    if (!item.barcode.empty()) items.push_back(std::move(item));
  }
  cJSON_Delete(doc);

  BarcodeIndex index = buildIndex(items);
  {
    // Swap, so the old data is freed after the lock is released (freeing a big list
    // while holding it would stall the UI's getters).
    std::lock_guard<std::mutex> lock(g_mutex);
    g_roster.swap(roster);
    g_projects.swap(projects);
    g_items.swap(items);
    g_index.swap(index);
    g_snapshotRev = ++g_revision;
  }
  return true;
}

void saveCache(const std::string& json) {
  const uint32_t crc = crc32(json);
  if (crc == g_cacheCrc) return;                     // unchanged: skip the flash write
  const std::string path = cachePath(), tmp = path + ".tmp";
  FILE* f = fopen(tmp.c_str(), "wb");
  if (!f) return;
  const bool ok = fwrite(json.data(), 1, json.size(), f) == json.size();
  fclose(f);
  if (ok && rename(tmp.c_str(), path.c_str()) == 0) g_cacheCrc = crc;   // a power cut mid-write keeps the old cache
  else remove(tmp.c_str());
}

bool readFile(const std::string& path, std::string& out) {
  FILE* f = fopen(path.c_str(), "rb");
  if (!f) return false;
  fseek(f, 0, SEEK_END);
  const long n = ftell(f);
  fseek(f, 0, SEEK_SET);
  out.resize(n > 0 ? static_cast<size_t>(n) : 0);
  const bool ok = n >= 0 && fread(&out[0], 1, out.size(), f) == out.size();
  fclose(f);
  return ok;
}

void loadDemoData() {
  std::vector<Item> items = {{"012345678905", "TI-84 #1", false, "", "Calculator, TI-84 Plus", ""},
                             {"012345678912", "TI-84 #2", false, "", "Calculator, TI-84 Plus", ""},
                             {"036000291452", "Chromebook 7", false, "", "Laptop, Lenovo 100e", ""}};
  BarcodeIndex index = buildIndex(items);
  std::lock_guard<std::mutex> lock(g_mutex);
  g_roster   = {{"2A", {"Ava", "Jordan", "Malik"}}, {"2B", {"Chris", "Dana"}}, {"3A", {"Sam"}}};
  g_projects = {{"Morning Show", ""}, {"Film Club", ""}};
  g_items.swap(items);
  g_index.swap(index);
  ++g_revision;
}
}  // namespace

void Inventory::begin() {
  std::string json;
  if (readFile(cachePath(), json) && parseSnapshot(json)) {
    g_cacheCrc = crc32(json);
    BESS_LOG(TAG, "loaded cached data (%u bytes)", static_cast<unsigned>(json.size()));
    return;
  }
  loadDemoData();
  BESS_LOG(TAG, "no cache yet, using demo data until the first sync");
}

bool Inventory::applySnapshot(const std::string& json) {
  // Same bytes as the cache and nothing changed locally: skip the parse and the revision
  // bump, so the UI doesn't redraw every few minutes for nothing.
  bool untouched;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    untouched = g_revision.load() == g_snapshotRev;
  }
  if (g_cacheCrc != 0 && untouched && crc32(json) == g_cacheCrc) return true;
  if (!parseSnapshot(json)) return false;
  saveCache(json);
  return true;
}

std::vector<std::string> Inventory::classes() {
  std::lock_guard<std::mutex> lock(g_mutex);
  std::vector<std::string> out;
  for (const RosterClass& c : g_roster) out.push_back(c.name);
  return out;
}

std::vector<std::string> Inventory::people(const std::string& className) {
  std::lock_guard<std::mutex> lock(g_mutex);
  for (const RosterClass& c : g_roster)
    if (c.name == className) return c.people;
  return {};
}

std::vector<std::string> Inventory::projects(const std::string& className) {
  std::lock_guard<std::mutex> lock(g_mutex);
  std::vector<std::string> out;
  for (const Project& p : g_projects)
    if ((p.cls.empty() || p.cls == className) && std::find(out.begin(), out.end(), p.name) == out.end())
      out.push_back(p.name);
  return out;
}

void Inventory::addProject(const std::string& name, const std::string& className) {
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    for (const Project& p : g_projects)
      if (p.name == name) return;
    g_projects.push_back({name, className});
    ++g_revision;
  }
}

bool Inventory::findItem(const std::string& barcode, Item& out) {
  std::lock_guard<std::mutex> lock(g_mutex);
  const Item* it = findLocked(barcode);
  if (!it) return false;
  out = *it;
  return true;
}

std::vector<std::pair<std::string, std::string>> Inventory::photoHashes() {
  std::lock_guard<std::mutex> lock(g_mutex);
  std::vector<std::pair<std::string, std::string>> out;
  for (const Item& it : g_items)
    if (!it.photoHash.empty()) out.emplace_back(it.barcode, it.photoHash);
  return out;
}

bool Inventory::checkIn(const std::string& barcode, const std::string& className, const std::string& person,
                        const std::string& project) {
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    const auto pos = lowerBoundLocked(barcode);
    if (pos != g_index.end() && g_items[*pos].barcode == barcode) {
      Item& it = g_items[*pos];
      it.checkedOut = false;
      it.holder.clear();
    } else {                                         // Sheets adds it too; name it on the dashboard
      g_items.push_back({barcode, "Unknown item", false, "", "", ""});
      g_index.insert(pos, static_cast<uint32_t>(g_items.size() - 1));
    }
    ++g_revision;
  }
  Cloud::sendEvent("checkin", barcode, className, person, project);
  return true;
}

bool Inventory::checkOut(const std::string& barcode, const std::string& className, const std::string& person,
                         const std::string& project) {
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    Item* it = findLocked(barcode);
    if (!it || it->checkedOut) return false;
    it->checkedOut = true;
    it->holder     = person + " (" + className + ")";
    ++g_revision;
  }
  Cloud::sendEvent("checkout", barcode, className, person, project);
  return true;
}

uint32_t Inventory::revision() { return g_revision.load(); }
