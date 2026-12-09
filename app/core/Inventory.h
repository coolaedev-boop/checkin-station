#pragma once
// ============================================================================
//  Inventory: who's in each class, which projects and items exist, and which
//  items are out. Thread-safe; every getter returns a copy.
//
//  Google Sheets is the source of truth. Cloud pulls a snapshot every few minutes
//  and hands it to applySnapshot(). The last snapshot is cached in flash, so the
//  device boots with data even when Wi-Fi is down.
// ============================================================================
#include <stdint.h>
#include <string>
#include <utility>
#include <vector>

struct Item {
  std::string barcode;
  std::string name;
  bool        checkedOut = false;
  std::string holder;       // "Ava (2A)" while out, empty otherwise
  std::string description;  // short "type, model" line; may be empty
  std::string photoHash;    // changes when the photo in the Sheet changes; empty = no photo
};

namespace Inventory {
void begin();                                      // cached data (or demo data on first boot)
bool applySnapshot(const std::string& json);       // replace everything with data from Sheets

std::vector<std::string> classes();
std::vector<std::string> people(const std::string& className);
std::vector<std::string> projects(const std::string& className);   // for that class, plus every-class ones
void                     addProject(const std::string& name, const std::string& className);   // Create Project
bool                     findItem(const std::string& barcode, Item& out);
std::vector<std::pair<std::string, std::string>> photoHashes();   // (barcode, hash) for items with a photo

bool checkIn(const std::string& barcode, const std::string& className, const std::string& person,
             const std::string& project);
bool checkOut(const std::string& barcode, const std::string& className, const std::string& person,
              const std::string& project);

uint32_t revision();                               // bumps on every change; the UI redraws when it moves
}  // namespace Inventory
