// Host tests for the parts that need no LVGL: the inventory's barcode index, the Serial
// line framer and the timing report's rate limit. Built and run by tools/ui-sim/run.sh.
// Single-threaded with a no-op mutex stub: logic and ordering only, not concurrency.
#include "Inventory.h"
#include "LineFramer.h"
#include "Scanner.h"
#include "UiTiming.h"
#include <stdio.h>
#include <random>
#include <string>
#include <vector>

namespace hostfake {
extern std::vector<std::string> events;
}

namespace {
int g_failures = 0;

void expect(bool ok, const std::string& what) {
  printf("%s  %s\n", ok ? "PASS" : "FAIL", what.c_str());
  if (!ok) ++g_failures;
}

std::string nameOf(const std::string& code) {
  Item it;
  return Inventory::findItem(code, it) ? it.name : "<none>";
}

struct RefItem {        // what the old linear scan would have answered
  std::string code, name;
  bool        out;
};

std::string snapshotJson(const std::vector<RefItem>& items) {
  std::string j = R"({"ok":true,"roster":[{"class":"1A","people":["Ann"]}],"items":[)";
  for (size_t i = 0; i < items.size(); ++i) {
    if (i) j += ",";
    j += R"({"barcode":")" + items[i].code + R"(","name":")" + items[i].name + R"(","out":)" +
         (items[i].out ? "true" : "false") + R"(,"holder":""})";
  }
  return j + "]}";
}

const RefItem* refFind(const std::vector<RefItem>& ref, const std::string& code) {
  for (const RefItem& r : ref)
    if (r.code == code) return &r;     // first match, like the old findLocked
  return nullptr;
}

// ---- Inventory -----------------------------------------------------------------------
void inventoryTests() {
  Inventory::begin();                                  // no cache in the fake LittleFS: demo data
  expect(nameOf("012345678905") == "TI-84 #1" && nameOf("036000291452") == "Chromebook 7" &&
             nameOf("012345678912") == "TI-84 #2",
         "demo data: every demo barcode is found");
  expect(nameOf("999") == "<none>", "demo data: unknown barcode isn't found");

  // Snapshot replacement: the old items go, the new ones are found.
  std::vector<RefItem> a = {{"300", "C", false}, {"100", "A", false}, {"200", "B", true}};
  expect(Inventory::applySnapshot(snapshotJson(a)), "snapshot A parses");
  expect(nameOf("100") == "A" && nameOf("200") == "B" && nameOf("300") == "C", "snapshot A: unsorted barcodes all found");
  expect(nameOf("012345678905") == "<none>", "snapshot A replaced the demo items");

  // Duplicate barcodes: the first row in the Sheet wins, as with the linear scan.
  std::vector<RefItem> dup = {{"500", "first", true}, {"400", "x", false}, {"500", "second", false},
                              {"500", "third", false}};
  expect(Inventory::applySnapshot(snapshotJson(dup)), "snapshot with duplicates parses");
  expect(nameOf("500") == "first", "duplicate barcode: first row is the one found");
  hostfake::events.clear();
  expect(!Inventory::checkOut("500", "1A", "Ann", ""), "duplicate: check-out sees the first row (already out)");
  expect(hostfake::events.empty(), "and sends nothing");
  expect(Inventory::checkIn("500", "1A", "Ann", ""), "duplicate: check-in");
  Item it;
  expect(Inventory::findItem("500", it) && it.name == "first" && !it.checkedOut, "check-in changed the first row");
  expect(Inventory::checkOut("500", "1A", "Ann", "") && Inventory::findItem("500", it) && it.name == "first" &&
             it.checkedOut && it.holder == "Ann (1A)",
         "check-out changes the first row");

  // Unknown check-ins append rows; each must be findable right away and keep the rest findable,
  // including after the item list reallocates.
  const uint32_t rev0 = Inventory::revision();
  const char* unknown[] = {"zzz", "000", "450", "aaa", "4500", "45", "mmm"};
  for (const char* u : unknown) Inventory::checkIn(u, "1A", "Ann", "");
  bool allFound = true;
  for (const char* u : unknown) allFound &= nameOf(u) == "Unknown item";
  expect(allFound, "unknown check-ins: every appended item is found");
  expect(nameOf("400") == "x" && nameOf("500") == "first", "unknown check-ins: earlier items still found");
  expect(Inventory::revision() == rev0 + 7, "each check-in bumps the revision once");
  expect(Inventory::checkIn("zzz", "1A", "Ann", "") && Inventory::revision() == rev0 + 8 && nameOf("zzz") == "Unknown item",
         "a second check-in of an appended item finds it, doesn't append again");
  for (int i = 0; i < 300; ++i) Inventory::checkIn("u" + std::to_string(i * 7919 % 1000), "1A", "Ann", "");
  bool bulk = true;
  for (int i = 0; i < 300; ++i) bulk &= nameOf("u" + std::to_string(i * 7919 % 1000)) == "Unknown item";
  expect(bulk && nameOf("400") == "x" && nameOf("zzz") == "Unknown item", "300 more appends (reallocations): all found");

  // A fresh snapshot drops the local unknown items (Sheets is the source of truth).
  expect(Inventory::applySnapshot(snapshotJson(a)) && nameOf("zzz") == "<none>" && nameOf("100") == "A",
         "snapshot after appends: index rebuilt from the snapshot");

  // Revision publication: an identical snapshot is skipped only while nothing changed locally.
  const uint32_t r1 = Inventory::revision();
  expect(Inventory::applySnapshot(snapshotJson(a)) && Inventory::revision() == r1, "identical snapshot: no revision bump");
  Inventory::checkOut("100", "1A", "Ann", "");
  const uint32_t r2 = Inventory::revision();
  expect(r2 == r1 + 1, "local check-out bumps the revision");
  expect(Inventory::applySnapshot(snapshotJson(a)) && Inventory::revision() == r2 + 1 && Inventory::findItem("100", it) &&
             !it.checkedOut,
         "identical snapshot after a local change is parsed and corrects it");
  expect(Inventory::applySnapshot(snapshotJson(a)) && Inventory::revision() == r2 + 1, "and then skipped again");

  // Randomized: findItem answers exactly what a first-match linear scan of the same rows would.
  std::mt19937 rng(12345);
  bool same = true;
  for (int round = 0; round < 40 && same; ++round) {
    std::vector<RefItem> ref;
    const int n = 1 + static_cast<int>(rng() % 200);
    for (int i = 0; i < n; ++i) {
      const std::string code = std::to_string(rng() % 150);   // plenty of duplicates
      ref.push_back({code, "n" + std::to_string(i), (rng() % 3) == 0});
    }
    if (!Inventory::applySnapshot(snapshotJson(ref))) { same = false; break; }
    for (int op = 0; op < 100 && same; ++op) {
      const std::string code = std::to_string(rng() % 170);   // some unknown
      switch (rng() % 3) {
        case 0: {                                             // check in: first match, or append
          Inventory::checkIn(code, "1A", "Ann", "");
          RefItem* r = const_cast<RefItem*>(refFind(ref, code));
          if (r) r->out = false;
          else   ref.push_back({code, "Unknown item", false});
          break;
        }
        case 1: {
          RefItem* r = const_cast<RefItem*>(refFind(ref, code));
          const bool want = r && !r->out;
          if (Inventory::checkOut(code, "1A", "Ann", "") != want) same = false;
          if (want) r->out = true;
          break;
        }
        default: break;
      }
      for (int q = 0; q < 170 && same; ++q) {
        const std::string c = std::to_string(q);
        const RefItem* r = refFind(ref, c);
        Item got;
        const bool found = Inventory::findItem(c, got);
        if (found != (r != nullptr) || (r && (got.name != r->name || got.checkedOut != r->out))) {
          printf("      mismatch round %d op %d barcode %s\n", round, op, c.c_str());
          same = false;
        }
      }
    }
  }
  expect(same, "randomized snapshots + check-ins/outs: matches a first-match linear scan");
}

// ---- LineFramer (Serial Monitor scans) -----------------------------------------------
std::vector<std::string> frame(const std::string& bytes) {
  LineFramer<Scanner::BARCODE_MAX_LEN> f;
  std::vector<std::string> out;
  for (char c : bytes)
    if (f.push(c)) out.push_back(f.line());
  return out;
}

void framerTests() {
  const std::string max(Scanner::BARCODE_MAX_LEN, '7');
  const std::string over = std::string(Scanner::BARCODE_MAX_LEN, '8') + "TAIL";
  expect(frame("100001\n") == std::vector<std::string>{"100001"}, "framer: one line");
  expect(frame("100001\r\n100002\r\n") == std::vector<std::string>{"100001", "100002"}, "framer: CRLF, two lines in order");
  expect(frame("\n\r\n  \n") == std::vector<std::string>{}, "framer: blank lines are not scans");
  expect(frame("  100003 \t\n") == std::vector<std::string>{"100003"}, "framer: spaces trimmed like String::trim");
  expect(frame(max + "\n") == std::vector<std::string>{max}, "framer: a 63-character barcode (scanner maximum) passes");
  expect(frame(over + "\n100004\n") == std::vector<std::string>{"100004"},
         "framer: oversized line dropped whole (no suffix scan), next line fine");
  expect(frame(over + over + over + "\r\n") == std::vector<std::string>{}, "framer: very long line, nothing emitted");
  expect(frame("100005") == std::vector<std::string>{}, "framer: no newline yet, nothing emitted");
}

// ---- UiTiming report rate limit ---------------------------------------------------------
void timingTests() {
  char line[256];
  UiTiming::Window w(5000, 30000, false);
  expect(!w.report(0, line, sizeof(line)), "timing: first call only starts the window");
  for (int i = 0; i < 100; ++i) w.addPass(10, 1000, 5000, 2000, 900, 2);
  expect(!w.report(4999, line, sizeof(line)), "timing: nothing before the period ends");
  expect(!w.report(5000, line, sizeof(line)), "timing: a window with no slow pass prints nothing");
  w.addPass(10, 40000, 5000, 2000, 1200, 2);
  expect(!w.report(6000, line, sizeof(line)), "timing: slow pass, but still rate-limited");
  bool reported = w.report(10000, line, sizeof(line));
  expect(reported && std::string(line).find("1 >30000us") != std::string::npos &&
             std::string(line).find("ui 40000") != std::string::npos,
         "timing: slow window reported once with its max");
  printf("      %s\n", line);
  expect(!w.report(10001, line, sizeof(line)), "timing: window restarted after a report");
  UiTiming::Window every(1000, 30000, true);
  every.report(0, line, sizeof(line));
  every.addPass(1, 2, 3, 0, 0, 0);
  expect(every.report(1000, line, sizeof(line)), "timing: every-window mode reports quiet windows too");
}
}  // namespace

int main() {
  inventoryTests();
  framerTests();
  timingTests();
  printf("%d failure(s)\n", g_failures);
  return g_failures ? 1 : 0;
}
