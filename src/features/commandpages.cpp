// commandPages [log]: every button of the command panel can be reached. The panel has 3 rows of 6 cells (4 beside big
// buttons) and gives each group of buttons (the entries' `page`) rows of its own, so the groups past the third row were
// dropped even with cells free. This key places the buttons itself, in four steps:
//
// 1. The panel is laid out as the game does. When every button got a cell, it stays: nothing moves.
// 2. When not all of them did but they are no more than the cells, neighbouring groups share a row, the shortest pairs
//    first (the lowest of equals), until they fit; if that is not enough they follow one another with no gap.
// 3. When they are up to three more than the cells, a seventh column shows at the left of the grid, with a cell per row. The
//    buttons fill the grid one after another and the last ones go in the column, so nothing in the grid moves for it.
//    Only with a layout file that has the column: a fourth row (commandpanel2row3, commandpanel2-button30 to 32), which the
//    game knows and hides at every refresh, placed beside the first cells.
// 4. When they are even more, they go in pages: the last cell, the column's lowest one, is an arrow to the next page, or
//    back to the first one on the last. A unit's modes keep their cells at the end of the grid on every page.
//
// - The refresh FUN_0046188E has one caller, 0x4614D9 in 0x4614A2; its call is redirected here. Steps 2 to 4 hide the grid
//   again (0x46163F, what the caller runs before) and run the refresh a second time in the same frame, so only a selection
//   that does not fit pays for it.
// - Each button's place is given in the shared hook at 0x462317 (panelbuttons.h, after the keys that change a button): the
//   stock code takes the cell, the row's name and the age mark from the row [ui+308h] and the column [esp+1Ch] later on.
// - The arrow is the first button of another page, drawn with the arrow's picture and command; the rest of the other pages
//   are left out. Their hotkeys work all the same: they run a command, not a button.
// - Before 0x462317 the refresh has noted the cell of an ability's button (its recharge pie: a bit per cell at [ui+310h], the
//   IDs in cell order at [ui+31Ch], read by 0x48095C) and of command 35h ([ui+2ECh]); both are noted again for the cell
//   the button really gets.
// - While the column shows, the gadgets of the container uhcSeventhGrid stand in their second place (uigadgets.h), and the
//   rows' names are written in the layout's uhcSeventhRow0 to 2, narrower ones, where it has them (uhcSeventhRowSmall0 to 2 on a
//   screen under 900 lines, where the game's fonts stop shrinking). minUILayout moves what else is around the grid.
// - Entries of page 255 are the data's way to keep a button for the AI off the grid. They never count and never move here.
// - The page stays while the same units, or some of them, are selected; another selection starts on page 1. The command
//   uhcCommandPage(step), what the arrow runs, is also there for a hotkey.
// Interface only: the local player's own panel; nothing goes to the network or the simulation.
#include <windows.h>

#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <utility>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../panelbuttons.h"
#include "../patch.h"
#include "../syscalls.h"
#include "../uigadgets.h"
#include "../worldref.h"

extern "C" void UhcPagesModesHook();
extern "C" void UhcPagesModeCellHook();

namespace {

constexpr std::uint32_t kAppGlobal = 0x00C66044;   // app; +6A8h the texture manager
constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world
constexpr std::uint32_t kUiGlobal = 0x00C67310;    // +920h: +234h the handle of the unit panels' owner
constexpr std::int32_t kAllRows = 6, kAllColumns = 6, kBigButtonColumns = 4;
constexpr std::uint32_t kRow = 0x308, kCells = 0x1B4, kSpecialCell = 0x2EC;
constexpr std::uint32_t kFourthRow = 0x170, kRowNames = 0x19C;  // handles: commandpanel2row3, the names of the rows
constexpr std::int32_t kNames = 3;
constexpr std::int32_t kSmallScreen = 900;  // lines
constexpr std::uint32_t kBigButtons = 0x2F0;  // four handles, hidden by kHideGrid
constexpr std::int32_t kBigButtonCount = 4;
constexpr std::uint32_t kAbilityBits = 0x310, kAbilityBitBytes = 0x318, kAbilityIds = 0x31C, kAbilityCount = 0x320;
constexpr std::uint32_t kGroupPages = 0x00CF05F0;  // the refresh's list of the unit's groups: the `page` of each
constexpr std::int32_t kHiddenPage = 255;
constexpr std::int32_t kSpecialCommand = 0x30000035;  // the command whose cell the panel keeps at +2ECh
constexpr std::int32_t kArrowId = 0x3000FFFF;         // no command has it
constexpr std::int32_t kRefreshNow = 1000;            // the panel's own period, in ms of game time
constexpr wchar_t kNextFile[] = L"art\\ui\\uhc\\pages\\next.ddt";
constexpr wchar_t kBackFile[] = L"art\\ui\\uhc\\pages\\back.ddt";
constexpr wchar_t kNextTexture[] = L"ui\\uhc\\pages\\next";
constexpr wchar_t kBackTexture[] = L"ui\\uhc\\pages\\back";
constexpr int kMaxLogLines = 400;

using PanelFn = void(__thiscall*)(char* ui);
const auto kRefresh = reinterpret_cast<PanelFn>(0x0046188E);
const auto kHideGrid = reinterpret_cast<PanelFn>(0x0046163F);
using SelectionFn = const char*(*)();
const auto kSelection = reinterpret_cast<SelectionFn>(0x00453B28);
using TextureByNameFn = std::int32_t(__thiscall*)(void* mgr, const wchar_t* path, std::uint32_t, std::uint32_t, std::int32_t);
const auto kTextureByName = reinterpret_cast<TextureByNameFn>(0x0058E3EB);
using BStringClearFn = void(__thiscall*)(void* self);
const auto kBStringClear = reinterpret_cast<BStringClearFn>(0x00443910);
using BStringAppendFn = void(__thiscall*)(void* self, const wchar_t* text, std::int32_t, std::int32_t);
const auto kBStringAppend = reinterpret_cast<BStringAppendFn>(0x00443960);
using GadgetByHandleFn = char*(*)(std::int32_t handle);
const auto kUnitPanels = reinterpret_cast<GadgetByHandleFn>(0x0040439A);

enum class Pass { kNone, kStock, kPlaced };

struct Cell {
  std::int32_t row = -1;  // -1: on another page
  std::int32_t column = 0;
};

struct Plan {
  std::vector<Cell> buttons;  // in the order the refresh makes them
  std::vector<Cell> modes;
  bool column = false;  // with the seventh column
  bool arrow = false;
  bool last = false;  // the arrow goes back to page 1
  Cell arrowCell;
};

// What the first pass sees.
struct Seen {
  std::vector<std::int32_t> groups;  // per button (IsButton), its group
  std::int32_t modes = 0;
  std::int32_t columns = kAllColumns;
  std::int32_t lastColumn = 0;  // the farthest one a button or a mode went to
  bool lost = false;            // a button or a mode got no cell, or one under a big button
};

Pass g_pass = Pass::kNone;
Seen g_seen;
Plan g_plan;
std::int32_t g_rows = 0;
std::int32_t g_columnCells = 0;  // of the seventh column, 0 when the layout has none
std::int32_t g_column = 0;       // the handle of its holder
uhc::ui::SecondPlaces g_places("uhcSeventhGrid", "commandpanel2");
std::size_t g_button = 0;
std::size_t g_mode = 0;
bool g_arrowDrawn = false;
std::int32_t g_rowGroup = -1;  // the group whose name was written last
bool g_modesLost = false;
std::int32_t g_abilitiesKnown = 0;
std::vector<std::pair<std::int32_t, std::int32_t>> g_abilities;  // (cell, ability ID)

uhc::WorldRef g_world;
std::vector<std::int32_t> g_selected;
std::int32_t g_page = 0;
std::int32_t g_pages = 1;

bool g_art = false;
bool g_log = false;
int g_logLines = 0;
std::vector<std::int32_t> g_logged;

template <typename T>
T& Field(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<T*>(const_cast<char*>(static_cast<const char*>(base)) + offset);
}

std::int32_t HandleAt(const char* ui, std::int32_t row, std::int32_t column) {
  return Field<std::int32_t>(ui, kCells + (row * kAllColumns + column) * 4);
}

bool HasCell(const char* ui, std::int32_t row, std::int32_t column) {
  return row >= 0 && row < kAllRows && column >= 0 && column < kAllColumns &&
         uhc::ui::Gadget(HandleAt(ui, row, column), uhc::ui::kAnyGadget) != nullptr;
}

// A side of a cell in pixels: +30h left, +34h top, +40h right, +44h bottom.
std::int32_t CellEdge(const char* ui, std::int32_t row, std::int32_t column, std::uint32_t edge) {
  return Field<std::int32_t>(uhc::ui::Gadget(HandleAt(ui, row, column), uhc::ui::kAnyGadget), edge);
}

// The rows of the grid, from the top, and the seventh column's cells: a last row whose first cell stands beside the grid's.
std::int32_t RowsOf(const char* ui, std::int32_t* column) {
  std::int32_t rows = 0;
  *column = 0;
  while (rows < kAllRows && HasCell(ui, rows, 0)) {
    if (rows > 0 && CellEdge(ui, rows, 0, 0x34) <= CellEdge(ui, rows - 1, 0, 0x34)) {
      while (*column < rows && HasCell(ui, rows, *column)) {
        ++*column;
      }
      break;
    }
    ++rows;
  }
  return rows;
}

bool InGrid(const char* ui, std::int32_t row, std::int32_t column) { return row < g_rows && HasCell(ui, row, column); }

// The columns left of the big buttons on screen. The stock code keeps four columns for the Town Centers of some civs only
// ([esp+0Fh]); a building with a big button drawn over the grid had the buttons under it covered.
std::int32_t ColumnsBesideBigButtons(const char* ui, std::int32_t columns) {
  for (std::int32_t i = 0; i < kBigButtonCount; ++i) {
    const std::int32_t handle = Field<std::int32_t>(ui, kBigButtons + i * 4);
    const void* big = uhc::ui::ShownState(handle) == 1 ? uhc::ui::Gadget(handle, uhc::ui::kAnyGadget) : nullptr;
    for (std::int32_t cell = 0; big != nullptr && cell < g_rows * kAllColumns; ++cell) {
      const std::int32_t column = cell % kAllColumns;
      const void* gadget = uhc::ui::Gadget(HandleAt(ui, cell / kAllColumns, column), uhc::ui::kAnyGadget);
      const auto overlap = [&](std::uint32_t low, std::uint32_t high) {
        return (std::min)(Field<std::int32_t>(gadget, high), Field<std::int32_t>(big, high)) -
               (std::max)(Field<std::int32_t>(gadget, low), Field<std::int32_t>(big, low));
      };
      // The rectangle in pixels: +30h, +34h the top left, +40h, +44h the bottom right; a shared edge is no overlap.
      if (gadget != nullptr && column > 0 && column < columns && overlap(0x30, 0x40) > 3 && overlap(0x34, 0x44) > 3) {
        columns = column;
      }
    }
  }
  return columns;
}

std::int32_t RowsFor(std::int32_t buttons, std::int32_t columns) { return (buttons + columns - 1) / columns; }

// Every button on one page, none of the groups split more than needed. False when they are more than the cells.
bool Compact(const Seen& seen, std::int32_t rows, Plan* plan) {
  const std::int32_t columns = seen.columns;
  std::vector<std::int32_t> parts;
  std::int32_t total = seen.modes, last = -1;
  for (const std::int32_t group : seen.groups) {
    if (parts.empty() || group != last) {
      parts.push_back(0);
      last = group;
    }
    ++parts.back();
    ++total;
  }
  if (seen.modes > 0) {
    parts.push_back(seen.modes);
  }
  if (total > rows * columns) {
    return false;
  }
  const auto rowsNow = [&] {
    std::int32_t sum = 0;
    for (const std::int32_t part : parts) {
      sum += RowsFor(part, columns);
    }
    return sum;
  };
  while (rowsNow() > rows) {
    std::size_t best = parts.size();
    for (std::size_t i = 0; i + 1 < parts.size(); ++i) {
      const std::int32_t both = parts[i] + parts[i + 1];
      if (RowsFor(both, columns) < RowsFor(parts[i], columns) + RowsFor(parts[i + 1], columns) &&
          (best == parts.size() || both <= parts[best] + parts[best + 1])) {
        best = i;
      }
    }
    if (best == parts.size()) {
      parts.assign(1, total);
      break;
    }
    parts[best] += parts[best + 1];
    parts.erase(parts.begin() + static_cast<std::ptrdiff_t>(best) + 1);
  }
  std::int32_t row = 0;
  std::vector<Cell> cells;
  for (const std::int32_t part : parts) {
    for (std::int32_t i = 0; i < part; ++i) {
      cells.push_back({row + i / columns, i % columns});
    }
    row += RowsFor(part, columns);
  }
  plan->buttons.assign(cells.begin(), cells.begin() + static_cast<std::ptrdiff_t>(seen.groups.size()));
  plan->modes.assign(cells.begin() + static_cast<std::ptrdiff_t>(seen.groups.size()), cells.end());
  return true;
}

// The n-th cell for a button, with the seventh column and the unit's modes: the grid's up to the modes, which keep its last
// ones, then the column's.
Cell CellAt(const Seen& seen, std::int32_t rows, std::int32_t n) {
  const std::int32_t grid = rows * seen.columns - seen.modes;
  return n < grid ? Cell{n / seen.columns, n % seen.columns} : Cell{rows, n - grid};
}

void PlaceModes(const Seen& seen, std::int32_t cells, Plan* plan) {
  for (std::int32_t i = cells - seen.modes; i < cells; ++i) {
    plan->modes.push_back({i / seen.columns, i % seen.columns});
  }
}

// Every button on one page with the seventh column.
bool WithColumn(const Seen& seen, std::int32_t rows, Plan* plan) {
  const std::int32_t cells = rows * seen.columns;
  const auto buttons = static_cast<std::int32_t>(seen.groups.size());
  if (g_columnCells == 0 || seen.modes > cells || buttons + seen.modes > cells + g_columnCells) {
    return false;
  }
  for (std::int32_t i = 0; i < buttons; ++i) {
    plan->buttons.push_back(CellAt(seen, rows, i));
  }
  PlaceModes(seen, cells, plan);
  plan->column = true;
  return true;
}

// One page of them: the buttons in order and the arrow in the last cell, the seventh column's when there is one. Sets g_pages
// and keeps g_page inside them. False when there is no room for a button beside the modes.
bool Paged(const Seen& seen, std::int32_t rows, Plan* plan) {
  const std::int32_t cells = rows * seen.columns - (g_columnCells > 0 ? 0 : 1);  // for buttons and modes, without the column
  const std::int32_t room = cells + (std::max)(g_columnCells - 1, 0) - seen.modes;
  const auto buttons = static_cast<std::int32_t>(seen.groups.size());
  if (seen.modes > cells || room <= 0 || buttons <= room) {
    return false;
  }
  const auto cellAt = [&](std::int32_t i) {
    return g_columnCells > 0 ? CellAt(seen, rows, i) : Cell{i / seen.columns, i % seen.columns};
  };
  g_pages = (buttons + room - 1) / room;
  g_page = (std::min)((std::max)(g_page, 0), g_pages - 1);
  const std::int32_t first = g_page * room;
  for (std::int32_t i = 0; i < buttons; ++i) {
    plan->buttons.push_back(i >= first && i < first + room ? cellAt(i - first) : Cell{});
  }
  PlaceModes(seen, cells, plan);
  plan->column = g_columnCells > 0;
  plan->arrow = true;
  plan->last = g_page == g_pages - 1;
  plan->arrowCell = plan->column ? Cell{rows, g_columnCells - 1} : Cell{rows - 1, seen.columns - 1};
  return true;
}

// Notes the abilities again, for the cells their buttons really get.
void WriteAbilities(char* ui) {
  auto* bits = Field<std::uint8_t*>(ui, kAbilityBits);
  const std::uint32_t bytes = Field<std::uint32_t>(ui, kAbilityBitBytes);
  auto* ids = Field<std::int32_t*>(ui, kAbilityIds);
  if (bits == nullptr || ids == nullptr) {
    return;
  }
  std::sort(g_abilities.begin(), g_abilities.end());
  std::memset(bits, 0, bytes);
  for (std::size_t i = 0; i < g_abilities.size(); ++i) {
    const std::int32_t cell = g_abilities[i].first;
    if (static_cast<std::uint32_t>(cell / 8) < bytes) {
      bits[cell / 8] |= static_cast<std::uint8_t>(1 << (cell % 8));
    }
    ids[i] = g_abilities[i].second;
  }
  g_abilitiesKnown = static_cast<std::int32_t>(g_abilities.size());
  Field<std::int32_t>(ui, kAbilityCount) = g_abilitiesKnown;
}

void DrawArrow(const uhc::PanelButton& button) {
  void* textures = *reinterpret_cast<char* const*>(kAppGlobal) + 0x6A8;
  button.Texture() = kTextureByName(textures, g_plan.last ? kBackTexture : kNextTexture, 0, 0, -1);
  button.PartOfTexture() = false;
  button.State() = 0;
  button.Id() = kArrowId;
  button.Overlay()[0] = 0;
  strcpy_s(button.Click(), 256, "uhcCommandPage(1)");
  strcpy_s(button.ShiftClick(), 256, "uhcCommandPage(-1)");
  wchar_t text[96];
  swprintf_s(text, L"%ls\nPage %d of %d", g_plan.last ? L"Back to the first commands" : L"More commands", g_page + 1, g_pages);
  kBStringClear(button.Rollover());
  kBStringAppend(button.Rollover(), text, -1, -1);
}

// Whether the button is one for the player. The data puts what only the AI is to use (the wonders of later ages, its own
// techs) in page 255, after every other group, so that it falls off the grid: that must stay so.
bool IsButton(const uhc::PanelButton& button) {
  const auto* pages = *reinterpret_cast<const std::int32_t* const*>(kGroupPages);
  return button.Texture() >= 0 && (pages == nullptr || pages[button.Group()] != kHiddenPage);
}

bool PlaceButton(const uhc::PanelButton& button) {
  if (g_pass == Pass::kNone) {
    return true;
  }
  char* ui = button.Ui();
  std::int32_t& row = Field<std::int32_t>(ui, kRow);
  if (g_pass == Pass::kStock) {
    g_seen.columns = button.BigButtons() ? kBigButtonColumns : kAllColumns;
    // The stock code moves on to the next row at the sixth column, after this point.
    const bool wraps = button.Column() >= kAllColumns;
    const bool room = InGrid(ui, wraps ? row + 1 : row, wraps ? 0 : button.Column());
    if (IsButton(button)) {
      g_seen.groups.push_back(button.Group());
      g_seen.lost = g_seen.lost || !room;
      g_seen.lastColumn = (std::max)(g_seen.lastColumn, wraps ? 0 : button.Column());
    }
    if (!room) {  // the loop ends at the sixth row: stay before it, to see every button
      row = g_rows;
      button.Column() = 0;
    }
    return room;
  }
  // An ability's button: its ID is the last one the refresh added. Those of the big slots, with no cell here, go.
  const std::int32_t abilities = Field<std::int32_t>(ui, kAbilityCount);
  const bool ability = abilities > g_abilitiesKnown;
  const std::int32_t abilityId = ability ? Field<const std::int32_t*>(ui, kAbilityIds)[abilities - 1] : -1;
  Cell cell;
  const bool shown = IsButton(button);
  if (shown && g_button < g_plan.buttons.size()) {
    cell = g_plan.buttons[g_button++];
  }
  if (ability) {
    if (cell.row >= 0) {
      g_abilities.emplace_back(cell.row * kAllColumns + cell.column, abilityId);
    }
    WriteAbilities(ui);
  }
  if (button.Id() == kSpecialCommand) {
    Field<std::int32_t>(ui, kSpecialCell) = cell.row >= 0 ? HandleAt(ui, cell.row, cell.column) : -1;
  }
  if (cell.row < 0) {
    if (!shown || !g_plan.arrow || g_arrowDrawn) {
      row = 0;  // the refresh's own count of rows never ends the loop
      return false;
    }
    g_arrowDrawn = true;
    DrawArrow(button);
    cell = g_plan.arrowCell;
  }
  // A row of several groups takes the name of its first button's, and none when it goes on with the row above.
  button.NamesRow() = cell.row < g_rows && cell.column == 0 && button.Group() != g_rowGroup;
  g_rowGroup = button.NamesRow() ? button.Group() : g_rowGroup;
  row = cell.row;
  button.Column() = cell.column;
  return true;
}

void LogLayout() {
  std::vector<std::int32_t> state = {static_cast<std::int32_t>(g_seen.groups.size()), g_seen.modes, g_seen.columns, g_rows,
                                     g_seen.lost, g_plan.arrow, g_plan.column, g_page, g_pages};
  if (!g_log || g_logLines >= kMaxLogLines || state == g_logged) {
    return;
  }
  g_logged = state;
  ++g_logLines;
  if (!g_seen.lost) {
    uhc::Log(L"commandPages: %d buttons and %d modes fit (%d x %d)", state[0], state[1], g_rows, g_seen.columns);
  } else if (g_plan.column && !g_plan.arrow) {
    uhc::Log(L"commandPages: %d buttons and %d modes with the seventh column (%d x %d and %d)", state[0], state[1], g_rows,
             g_seen.columns, g_columnCells);
  } else if (!g_plan.arrow) {
    uhc::Log(L"commandPages: %d buttons and %d modes share rows (%d x %d)", state[0], state[1], g_rows, g_seen.columns);
  } else {
    uhc::Log(L"commandPages: %d buttons and %d modes, page %d of %d (%d x %d%ls)", state[0], state[1], g_page + 1, g_pages,
             g_rows, g_seen.columns, g_plan.column ? L" and the seventh column" : L"");
  }
}

// Page 1 for another selection; the page stays when some of the units are gone.
void FollowSelection() {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  const char* world = game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
  const char* selection = world == nullptr ? nullptr : kSelection();
  std::vector<std::int32_t> now;
  if (selection != nullptr) {
    const std::int32_t count = Field<std::int32_t>(selection, 0x14);
    const auto* ids = Field<const std::int32_t*>(selection, 0x10);
    if (ids != nullptr && count > 0) {
      now.assign(ids, ids + count);
      std::sort(now.begin(), now.end());
    }
  }
  if (world != g_world || now.empty() || !std::includes(g_selected.begin(), g_selected.end(), now.begin(), now.end())) {
    g_page = 0;
  }
  g_world = world;
  g_selected = std::move(now);
}

// The narrower names of the rows for the ones of the panel object while the second refresh writes them.
class RowNames {
 public:
  RowNames(char* ui, bool column) : ui_(ui) {
    static std::int32_t holder = 0, names[2][kNames] = {};
    void* const inside = column ? uhc::ui::Gadget(g_column, uhc::ui::kAnyGadget) : nullptr;
    if (inside == nullptr) {
      return;
    }
    if (holder != g_column) {
      holder = g_column;
      for (int small = 0; small < 2; ++small) {
        for (std::int32_t row = 0; row < kNames; ++row) {
          char name[32];
          sprintf_s(name, "uhcSeventhRow%s%d", small != 0 ? "Small" : "", row);
          names[small][row] = uhc::ui::FindChild(inside, name);
        }
      }
    }
    const char* app = *reinterpret_cast<const char* const*>(kAppGlobal);
    const bool small = Field<std::int32_t>(app, 0x608) < kSmallScreen;
    for (std::int32_t row = 0; row < kNames; ++row) {
      uhc::ui::Show(names[0][row], false);
      uhc::ui::Show(names[1][row], false);
      own_[row] = Field<std::int32_t>(ui, kRowNames + row * 4);
      if (names[small][row] != 0) {
        Field<std::int32_t>(ui, kRowNames + row * 4) = names[small][row];
      }
    }
    swapped_ = true;
  }
  ~RowNames() {
    for (std::int32_t row = 0; swapped_ && row < kNames; ++row) {
      Field<std::int32_t>(ui_, kRowNames + row * 4) = own_[row];
    }
  }
  RowNames(const RowNames&) = delete;
  RowNames& operator=(const RowNames&) = delete;

 private:
  char* ui_;
  std::int32_t own_[kNames] = {};
  bool swapped_ = false;
};

void __fastcall RefreshPanel(char* ui) {
  static bool reached = false;
  if (!reached) {
    reached = true;
    uhc::Log(L"hook reached: commandPages panel refresh (0x4614D9)");
  }
  FollowSelection();
  g_pages = 1;
  g_seen = Seen{};
  g_plan = Plan{};
  g_rows = RowsOf(ui, &g_columnCells);
  g_column = g_columnCells > 0 ? Field<std::int32_t>(ui, kFourthRow) : 0;
  g_mode = 0;
  g_modesLost = false;
  g_pass = g_rows > 0 ? Pass::kStock : Pass::kNone;
  kRefresh(ui);
  if (g_pass == Pass::kStock) {
    g_seen.columns = ColumnsBesideBigButtons(ui, g_seen.columns);
    g_seen.lost = g_seen.lost || g_seen.lastColumn >= g_seen.columns;
  }
  if (g_pass == Pass::kStock && g_seen.lost &&
      (Compact(g_seen, g_rows, &g_plan) || WithColumn(g_seen, g_rows, &g_plan) ||
       (g_art && Paged(g_seen, g_rows, &g_plan)))) {
    g_button = g_mode = 0;
    g_arrowDrawn = false;
    g_rowGroup = -1;
    g_abilities.clear();
    g_abilitiesKnown = 0;
    kHideGrid(ui);
    Field<std::int32_t>(ui, kRow) = 0;
    g_pass = Pass::kPlaced;
    {
      const RowNames names(ui, g_plan.column);
      kRefresh(ui);
    }
    if (g_plan.column) {
      uhc::ui::Show(g_column, true);
    }
  }
  g_places.Apply(g_plan.column);
  g_pass = Pass::kNone;
  LogLayout();
}

void __cdecl UhcCommandPage(std::int32_t step) {
  if (g_pages < 2) {
    return;
  }
  g_page = ((g_page + step) % g_pages + g_pages) % g_pages;
  // The panel is laid out again on the next update, which it does once a second by itself: its clock is made due.
  const char* app = *reinterpret_cast<const char* const*>(kUiGlobal);
  const char* screens = app == nullptr ? nullptr : Field<const char*>(app, 0x920);
  char* panels = screens == nullptr ? nullptr : kUnitPanels(Field<std::int32_t>(screens, 0x234));
  if (panels != nullptr) {
    Field<std::int32_t>(panels, 0xB0) = kRefreshNow;
  }
}

}  // namespace

// The modes' loop stops at once in a row the layout file has not: it starts in one that exists.
extern "C" void __stdcall UhcPagesModesStart(char* ui) {
  std::int32_t& row = Field<std::int32_t>(ui, kRow);
  if (g_pass == Pass::kStock) {
    g_modesLost = row >= g_rows;
    row = g_modesLost ? 0 : row;
  } else if (g_pass == Pass::kPlaced) {
    row = g_plan.modes.empty() ? 0 : g_plan.modes[0].row;
  }
}

// The handle of the cell of the next mode, or -1 to leave it out. `frame` is ESP at 0x996D0B.
extern "C" std::int32_t __stdcall UhcPagesModeCell(char* frame) {
  char* ui = Field<char*>(frame, 0x1C);
  std::int32_t& column = Field<std::int32_t>(frame, 0x18);
  std::int32_t& row = Field<std::int32_t>(ui, kRow);
  if (g_pass == Pass::kNone) {
    return HandleAt(ui, row, column);
  }
  if (g_pass == Pass::kStock) {
    ++g_seen.modes;
    g_modesLost = g_modesLost || !InGrid(ui, row, column);
    if (!g_modesLost) {
      g_seen.lastColumn = (std::max)(g_seen.lastColumn, column);
      return HandleAt(ui, row, column);
    }
    g_seen.lost = true;
  } else if (g_mode < g_plan.modes.size()) {
    const Cell cell = g_plan.modes[g_mode++];
    row = cell.row;
    column = cell.column;
    return HandleAt(ui, row, column);
  }
  row = 0;
  column = 0;
  return -1;
}

namespace uhc {

// The panel's holder may be hidden with the column still marked as shown: nothing selected, a treasure, the home city.
bool SeventhColumnShown() {
  static std::int32_t panel = 0;
  if (g_column == 0 || !g_plan.column || ui::ShownState(g_column) != 1) {
    return false;
  }
  if (ui::Gadget(panel, ui::kAnyGadget) == nullptr) {
    panel = ui::FindAnywhere("commandpanel2");
  }
  return ui::ShownState(panel) == 1;
}

Outcome ApplyCommandPages(const Config& config) {
  const Config::Args* args = config.First("commandPages");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") != 0) {
      Log(L"commandPages: bad argument %hs (expected nothing or log); not applied", arg.c_str());
      return Outcome::kFailed;
    }
    g_log = true;
  }
  if (!ui::VerifyUiGadgets("commandPages") || !ui::VerifyUiShow("commandPages") ||
      !VerifyAll("commandPages",
                 {&sites::kPanelRefreshCall, &sites::kPanelRefreshHead, &sites::kPanelHideGrid, &sites::kPanelNextEntry,
                  &sites::kPanelGroupPage, &sites::kPanelAbilityCell, &sites::kPanelModesHead, &sites::kPanelModeCell,
                  &sites::kPanelModeNext, &sites::kPanelPeriod, &sites::kUnitPanelsByHandle, &sites::kUnitPanelsForced,
                  &sites::kGadgetSetRect, &sites::kBStringClear, &sites::kBStringAppend, &sites::kCurrentSelectionGroup, &sites::kTextureByName}) ||
      !InstallUiSyscallHook("commandPages") || !SetPanelButtonLayout(&PlaceButton)) {
    return Outcome::kFailed;
  }
  if (!WriteCall(sites::kPanelRefreshCall.va, reinterpret_cast<const void*>(&RefreshPanel)) ||
      !WriteJmp(sites::kPanelModesHead.va, reinterpret_cast<const void*>(&UhcPagesModesHook), 6) ||
      !WriteJmp(sites::kPanelModeCell.va, reinterpret_cast<const void*>(&UhcPagesModeCellHook), 7)) {
    return Outcome::kFailed;
  }
  SyscallDef def;
  def.group = SyscallGroup::kUi;
  def.retType = kSyscallVoid;
  def.name = "uhcCommandPage";
  def.fn = reinterpret_cast<const void*>(&UhcCommandPage);
  def.comment = "Shows another page of the selected unit's commands: 1 the next one, -1 the one before.";
  def.source = "commandPages";
  SyscallParam step;
  step.type = kSyscallInt;
  step.intValue = 1;
  def.params.push_back(step);
  AddSyscall(std::move(def));
  g_art = GetFileAttributesW(kNextFile) != INVALID_FILE_ATTRIBUTES && GetFileAttributesW(kBackFile) != INVALID_FILE_ATTRIBUTES;
  if (g_art) {
    Log(L"commandPages: command buttons that do not fit share rows, or go in a seventh column "
        L"when the layout has it, or in pages with an arrow in the last cell; UI syscall "
        L"uhcCommandPage(step) added");
  } else {
    Log(L"commandPages: art\\ui\\uhc\\pages\\next.ddt and back.ddt are not in the game folder: command buttons that do not fit "
        L"share rows or go in a seventh column when the layout has it, but there are no pages");
  }
  return Outcome::kApplied;
}

}  // namespace uhc
