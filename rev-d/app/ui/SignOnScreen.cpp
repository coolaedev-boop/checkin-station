// Sign In (Figma "MainMenu"): pick your class, name and project, then Continue.
// The card, "Sign In!" and the field labels are baked into the background.
#include "Cloud.h"
#include "Device.h"
#include "Inventory.h"
#include "Screens.h"
#include "Session.h"
#include "Theme.h"
#include <algorithm>

using namespace Theme;

namespace SignOnScreen {
namespace {
// Landscape: Figma "Sign-on form" at 285,187: chips 98x60 on a 110 x 76 grid from (285,235),
// name and project dropdowns in a second column. Portrait: one column on the taller card
// (make_assets.py SIGNIN_CARD_P and SIGNIN_LABELS_P place the baked card and labels).
struct Layout {
  int32_t chipsX, chipsY, chipW, chipH, chipDX, chipDY;
  int32_t ddX, nameY, projectY, ddW, ddH;
  int32_t createX, createY, continueX, continueY;
};
constexpr Layout LANDSCAPE{285, 235, 98, 60, 110, 76, 650, 230, 357, 345, 62, 814, 316, 434, 449};
constexpr Layout PORTRAIT{80, 238, 176, 72, 192, 88, 80, 474, 624, 560, 72, 244, 582, 154, 780};
constexpr int32_t COLS = 3, VISIBLE_ROWS = 2;
constexpr size_t  PROJECT_NAME_MAX = 60;
const Layout& L() { return portrait() ? PORTRAIT : LANDSCAPE; }

lv_obj_t*                g_chips = nullptr;
lv_obj_t*                g_name = nullptr;
lv_obj_t*                g_project = nullptr;
lv_obj_t*                g_continue = nullptr;
lv_obj_t*                g_hint = nullptr;
std::vector<std::string> g_classes;
std::vector<lv_obj_t*>   g_chipButtons;
std::string              g_class;
std::vector<std::string> g_namesShown, g_projectsShown;
bool                     g_namesSet = false, g_projectsSet = false;
std::string              g_pickName, g_pickProject;   // kept outside the widgets: the screen is rebuilt on a turn

void remember() {
  g_pickName    = lv_dropdown_get_selected(g_name) > 0 ? selectedText(g_name) : "";
  g_pickProject = lv_dropdown_get_selected(g_project) > 0 ? selectedText(g_project) : "";
}

void pick(lv_obj_t* dd, const std::vector<std::string>& items, const std::string& want) {
  for (size_t i = 0; i < items.size(); ++i)
    if (items[i] == want) lv_dropdown_set_selected(dd, static_cast<uint32_t>(i + 1));
  styleDropdownValue(dd);
}

bool projectsExist() { return !Inventory::projects(g_class).empty(); }

void updateContinue() {
  const bool ok = !g_class.empty() && lv_dropdown_get_selected(g_name) > 0 &&
                  (!projectsExist() || lv_dropdown_get_selected(g_project) > 0);
  setEnabled(g_continue, ok);
}

void styleChips() {
  for (size_t i = 0; i < g_chipButtons.size(); ++i) {
    const bool picked = g_classes[i] == g_class;
    lv_obj_set_style_bg_color(g_chipButtons[i], color(picked ? RED : FIELD), 0);
    lv_obj_set_style_border_color(g_chipButtons[i], color(picked ? RED : BLACK), 0);
    lv_obj_set_style_text_color(g_chipButtons[i], color(picked ? WHITE : INK_SIGNIN), 0);
  }
}

void fillNames(bool keepPick) {
  const std::vector<std::string> names = g_class.empty() ? std::vector<std::string>{} : Inventory::people(g_class);
  if (!(keepPick && g_namesSet && names == g_namesShown)) {
    if (keepPick) setOptionsKeepPick(g_name, "Select your name", names);
    else          lv_dropdown_set_options(g_name, optionsText("Select your name", names).c_str());
    g_namesShown = names;
    g_namesSet   = true;
  }
  styleDropdownValue(g_name);
  setEnabled(g_name, !g_class.empty());
}

void fillProjects(bool keepPick) {
  const std::vector<std::string> projects = Inventory::projects(g_class);
  const bool unchanged = keepPick && g_projectsSet && projects == g_projectsShown;
  g_projectsShown = projects;
  g_projectsSet   = true;
  if (projects.empty()) {
    if (!unchanged) lv_dropdown_set_options(g_project, "No projects yet");
    setEnabled(g_project, false);
  } else {
    setEnabled(g_project, true);
    if (!unchanged) {
      if (keepPick) setOptionsKeepPick(g_project, "Select your project", projects);
      else          lv_dropdown_set_options(g_project, optionsText("Select your project", projects).c_str());
    }
  }
  styleDropdownValue(g_project);
}

void onChip(lv_event_t* e) {
  const size_t i = reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
  if (i >= g_classes.size()) return;
  g_class = g_classes[i];
  styleChips();
  fillNames(false);
  fillProjects(true);
  remember();
  updateContinue();
}

void buildChips() {
  lv_obj_clean(g_chips);
  g_chipButtons.clear();
  g_classes = Inventory::classes();
  const Layout& l0 = L();
  for (size_t i = 0; i < g_classes.size(); ++i) {
    const int32_t x = int32_t(i % COLS) * l0.chipDX, y = int32_t(i / COLS) * l0.chipDY;
    const std::string& c = g_classes[i];
    lv_obj_t* b = button(g_chips, Btn::Outline, c.c_str(), x, y, l0.chipW, l0.chipH,
                         c.size() <= 4 ? F_SEMI_26 : F_SEMI_16, onChip, reinterpret_cast<void*>(i), 12);
    lv_obj_set_style_bg_color(b, color(FIELD), 0);
    lv_obj_t* l = labelOf(b);
    lv_obj_set_width(l, l0.chipW - 2 * BORDER - 8);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(l);
    g_chipButtons.push_back(b);
  }
  setVisible(g_hint, g_classes.empty());
  styleChips();
}

void onPicked(lv_event_t* e) {
  styleDropdownValue(static_cast<lv_obj_t*>(lv_event_get_target(e)));
  remember();
  updateContinue();
}

void onContinue(lv_event_t*) {
  Session::signOn({g_class, selectedText(g_name), projectsExist() ? selectedText(g_project) : ""});
  Nav::signedOn();
}

void onProjectNamed(const std::string& raw) {
  std::string name = raw;
  name.erase(0, name.find_first_not_of(' '));
  name.erase(name.find_last_not_of(' ') + 1);
  if (name.empty()) return;
  Inventory::addProject(name, g_class);
  const std::string by = lv_dropdown_get_selected(g_name) > 0 ? selectedText(g_name) : "";
  Cloud::createProject(name, g_class, by);
  fillProjects(true);
  const std::vector<std::string> list = Inventory::projects(g_class);
  const auto it = std::find(list.begin(), list.end(), name);
  if (it != list.end()) lv_dropdown_set_selected(g_project, static_cast<uint32_t>(it - list.begin() + 1));
  styleDropdownValue(g_project);
  remember();
  updateContinue();
  Haptics::play(Haptics::Effect::Success);
  Chrome::toast("Added project " + name);
}

void onCreateProject(lv_event_t*) {
  TextEntry::open("New project", "Project name", false, PROJECT_NAME_MAX, onProjectNamed);
}
}  // namespace

void build(lv_obj_t* scr) {
  const Layout& l = L();
  g_chips = plain(scr, l.chipsX, l.chipsY, COLS * l.chipDX, VISIBLE_ROWS * l.chipDY - (l.chipDY - l.chipH));
  lv_obj_add_flag(g_chips, LV_OBJ_FLAG_SCROLLABLE);       // more than six classes: scroll
  lv_obj_set_scroll_dir(g_chips, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(g_chips, LV_SCROLLBAR_MODE_OFF);
  g_hint = text(scr, "Add classes to the Roster tab", F_REG_20, MUTED, l.chipsX, l.chipsY + 16);

  g_name = dropdown(scr, l.ddX, l.nameY, l.ddW, l.ddH);
  lv_obj_add_event_cb(g_name, onPicked, LV_EVENT_VALUE_CHANGED, nullptr);
  g_project = dropdown(scr, l.ddX, l.projectY, l.ddW, l.ddH);
  lv_obj_add_event_cb(g_project, onPicked, LV_EVENT_VALUE_CHANGED, nullptr);

  // Figma "Group 4": 127x26 red pill at 814,316
  button(scr, Btn::Primary, "Create Project", l.createX, l.createY, 127, 26, F_SEMI_14, onCreateProject);

  // Figma "Group 3": 411x72 r25, label at +125, arrow at +351
  g_continue = button(scr, Btn::Primary, "Continue", l.continueX, l.continueY, 411, 72, F_SEMI_36, onContinue, nullptr, 25);
  lv_obj_set_style_bg_color(g_continue, color(RED_PURE), 0);
  lv_obj_align(labelOf(g_continue), LV_ALIGN_LEFT_MID, 125, 0);
  icon(g_continue, &img_ic_arrow, 351, 19, WHITE);

  // Fresh widgets: put back what was picked before the rebuild (nothing at first boot)
  g_namesSet = g_projectsSet = false;
  const std::string name = g_pickName, project = g_pickProject;
  buildChips();
  if (std::find(g_classes.begin(), g_classes.end(), g_class) == g_classes.end()) g_class.clear();
  styleChips();
  fillNames(false);
  pick(g_name, g_namesShown, name);
  fillProjects(false);
  pick(g_project, g_projectsShown, project);
  remember();
  updateContinue();
}

void refresh() {
  const std::vector<std::string> classes = Inventory::classes();
  if (classes != g_classes) {
    if (std::find(classes.begin(), classes.end(), g_class) == classes.end()) g_class.clear();
    buildChips();
  }
  fillNames(true);
  fillProjects(true);
  remember();
  updateContinue();
}

void reset() {
  g_class.clear();
  g_pickName.clear();
  g_pickProject.clear();
  styleChips();
  fillNames(false);
  fillProjects(false);
  updateContinue();
}
}  // namespace SignOnScreen
