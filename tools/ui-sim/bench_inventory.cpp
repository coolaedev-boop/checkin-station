// Inventory lookup benchmark on the host CPU: Inventory::findItem (sorted index) against the
// old first-match linear scan over the same rows. Only the scaling is meaningful; the
// ESP32-S3 is far slower per compare and its PSRAM has a much higher miss cost.
//   sh tools/ui-sim/run.sh --bench
#include "Inventory.h"
#include <chrono>
#include <stdio.h>
#include <string>
#include <vector>

namespace {
std::vector<Item> g_copy;   // the same rows, for the old algorithm

bool linearFind(const std::string& code, Item& out) {   // the pre-index findLocked + copy
  for (const Item& it : g_copy)
    if (it.barcode == code) {
      out = it;
      return true;
    }
  return false;
}

template <class F> double nsPerLookup(F find, const std::vector<std::string>& queries, int reps) {
  Item it;
  size_t hits = 0;
  const auto t0 = std::chrono::steady_clock::now();
  for (int r = 0; r < reps; ++r)
    for (const std::string& q : queries) hits += find(q, it);
  const auto t1 = std::chrono::steady_clock::now();
  if (hits == 0) printf("(no hits)\n");
  return std::chrono::duration<double, std::nano>(t1 - t0).count() / (double(reps) * queries.size());
}
}  // namespace

int main() {
  Inventory::begin();
  printf("%8s %14s %14s %8s\n", "items", "index ns", "linear ns", "speedup");
  for (int n : {10, 100, 500, 1000, 3000, 10000}) {
    std::string json = R"({"ok":true,"roster":[],"items":[)";
    g_copy.clear();
    for (int i = 0; i < n; ++i) {
      const std::string code = std::to_string(100000000000LL + (i * 7919LL) % 1000003);   // 12 digits, unsorted
      const std::string name = "Item " + std::to_string(i);
      json += (i ? "," : "") + std::string(R"({"barcode":")") + code + R"(","name":")" + name +
              R"x(","out":false,"holder":"","desc":"Camcorder, Canon XA11 (bag 3)"})x";
      g_copy.push_back({code, name, false, "", "Camcorder, Canon XA11 (bag 3)"});
    }
    json += "]}";
    Inventory::applySnapshot(json);
    std::vector<std::string> queries;                       // hits spread over the list, plus misses
    for (int i = 0; i < 200; ++i) queries.push_back(g_copy[(i * 37) % n].barcode);
    for (int i = 0; i < 50; ++i) queries.push_back("9" + std::to_string(i));
    const int reps = n >= 3000 ? 20 : 200;
    const double idx = nsPerLookup(Inventory::findItem, queries, reps);
    const double lin = nsPerLookup(linearFind, queries, reps);
    printf("%8d %14.0f %14.0f %7.1fx\n", n, idx, lin, lin / idx);
  }
  return 0;
}
