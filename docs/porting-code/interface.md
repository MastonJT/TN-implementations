# Code for WoL: Interface

Generated from `src/` by `tools/porting_code.py`. Don't edit this page: change `src/` and run the
script. The code is under the [MIT license](../../LICENSE): keep the notice when you copy it.

Read the [porting guide](../porting-to-another-dll.md) first: it says what each hook expects and what it must preserve.
Every feature also needs the core [helpers](helpers.md): the site table, patching and the log.

Contents:
- [abilitySlots](#abilityslots)
- [wonderPanelSkipAuras](#wonderpanelskipauras)
- [nativePreview](#nativepreview)
- [noCorpseDopples](#nocorpsedopples)
- [steadyHitpointBars](#steadyhitpointbars)
- [inventoryBars](#inventorybars)
- [multiplierDecimals](#multiplierdecimals)
- [attackTypeIcons](#attacktypeicons)
- [minUIStats](#minuistats)
- [minUILayout](#minuilayout)
- [legacyMinUI](#legacyminui)
- [playerIcon](#playericon)
- [cardCountBadges](#cardcountbadges)
- [sliderArt](#sliderart)
- [wheelScrollsText](#wheelscrollstext)
- [matchPortraitFix](#matchportraitfix)
- [randomMapPick](#randommappick)
- [loadingScreenCount](#loadingscreencount)
- [randomCivLobby](#randomcivlobby)
- [lobbyDecks](#lobbydecks)
- [homeCityRename](#homecityrename)
- [autoScout](#autoscout)
- [moveStartAnimation](#movestartanimation)
- [towBend](#towbend)
- [towTurn](#towturn)
- [transformChecks](#transformchecks)
- [editorSearch](#editorsearch)
- [editorAutosave](#editorautosave)
- [techGadgets](#techgadgets)
- [incomeRates](#incomerates)
- [selectFattened](#selectfattened)
- [overlappingGroups](#overlappinggroups)
- [filledDecals](#filleddecals)
- [cultureUI](#cultureui)
- [commandPages](#commandpages)
- [ageUpTitles](#ageuptitles)

## abilitySlots

Contract: [abilitySlots](../porting-to-another-dll.md#abilityslots).

Besides the core helpers, it needs: [`worldref.h`](helpers.md#which-match-it-is).

Sites: `AbilityPage11Branch` `0x4C5AEB` (16 B), `AbilitySlotCopies` `0x695BB6` (76 B), `AbilityNthCall` `0x696C0B` (101 B), `AbilityButtonCost` `0x696C70` (11 B).

### src/features/abilityslots.cpp

```cpp
// abilitySlots <N> [log]: how many abilities (abilities.xml) the command panel asks for per unit.
//
// A proto's <Command page='11'>Abilities</Command> is the Abilities page of the command panel
// (commandpanel2, FUN_0046188E). On each refresh the panel appends that command entry 6 times:
// once at 0x4C5ACA, then 5 more in the do-while at 0x695BB6 (mov edi,5 at 0x695BD2). Each copy
// asks AbilityMgr::GetNth (0x6EE5CC) for the unit's next ability, n = 0, 1, ... 5. GetNth counts
// the unit's records that are not NeverShowInGrid, so an ability at position 7 or later never
// gets a button, even when the first 6 are disabled by their <Tech> or <Age>: a disabled one
// takes no column but still uses up one n. abilitySlots writes N-1 over the 5, so the panel asks
// for n = 0..N-1. GetNth returns false past the end of a unit's list, so a unit with 6 abilities
// or fewer looks the same. The extra buttons wrap to the next row of the 6x6 grid like any page
// wider than 6 columns, and the grid still stops at row 6.
//
// Only the local panel changes: a click runs the same ability(record, unit) UI command as stock,
// and the hotkey route doAbilityInSelected already reaches abilities past the 6th.
//
// log: the call at 0x696C70, on the path GetNth's "true" takes, goes through
// hooks/abilityslot_hooks.asm, which logs every button at n >= 6 once per unit and record.
#include <cstdint>
#include <cstring>
#include <set>
#include <string>
#include <utility>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../worldref.h"

namespace {

constexpr int kStockSlots = 6;  // 1 entry at 0x4C5ACA + 5 copies
constexpr int kMaxSlots = 36;   // the 6x6 button grid at [commandpanel2+1B4h]

// (unit ID, record index) pairs already logged; the panel refreshes many times a second.
// Read and written only from the game thread, by the hook. Unit IDs start again in every game: a
// new world, or a step count [world+F8h] that went back, clears it.
std::set<std::pair<std::int32_t, std::int32_t>> g_logged;
uhc::WorldRef g_logWorld;
std::uint32_t g_logStep = 0;

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

void ForgetOtherGames() {
  const char* game = *reinterpret_cast<const char* const*>(0x00C66234);
  const char* world = game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
  const std::uint32_t step = world == nullptr ? 0 : Field<std::uint32_t>(world, 0xF8);
  if (world != g_logWorld || step < g_logStep) {
    g_logged.clear();
  }
  g_logWorld = world;
  g_logStep = step;
}

const char* ProtoName(const char* unit) {
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name == nullptr ? "?" : name;
}

}  // namespace

extern "C" {
void UhcAbilityButtonHook();

// Called by the hook when GetNth returned true for n >= 6: the unit gets a button that stock
// never asks for. `enabled` is GetNth's out byte (0 for AlwaysDisabledInGrid). The panel's loop over the 36 cells
// (0x695202..0x695440) draws the recharge on any button, so one past the sixth gets it too.
void __stdcall UhcAbilitySlotsLogButton(const char* unit, std::int32_t n, std::int32_t record, std::int32_t power,
                                        std::int32_t enabled) {
  ForgetOtherGames();
  const std::int32_t id = unit == nullptr ? -1 : Field<std::int32_t>(unit, 0x10);
  if (!g_logged.insert({id, record}).second) {
    return;
  }
  uhc::Log(L"abilitySlots: unit %d (%hs) shows ability %d of its list (record %d, power %d, %ls), past the stock 6",
           id, ProtoName(unit), n + 1, record, power, enabled != 0 ? L"enabled" : L"greyed");
}
}

namespace uhc {

Outcome ApplyAbilitySlots(const Config& config) {
  const Config::Args* args = config.First("abilitySlots");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  const auto slots = config.Int("abilitySlots");
  if (!slots || *slots < kStockSlots || *slots > kMaxSlots) {
    Log(L"abilitySlots: expected an integer from %d to %d, then optionally log; feature not applied", kStockSlots,
        kMaxSlots);
    return Outcome::kFailed;
  }
  bool log = false;
  for (std::size_t i = 1; i < args->size(); ++i) {
    const std::string& arg = (*args)[i];
    if (_stricmp(arg.c_str(), "log") == 0 && !log) {
      log = true;
    } else {
      Log(L"abilitySlots: unexpected argument %hs (expected: <N> [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll("abilitySlots", {&sites::kAbilitySlotCopies, &sites::kAbilityPage11Branch, &sites::kAbilityNthCall,
                                  &sites::kAbilityButtonCost})) {
    return Outcome::kFailed;
  }
  // mov edi,5 at 0x695BD2, the do-while's count: the imm32 starts one byte in. N-1 >= 5, so the
  // loop's sub edi,1 / je never starts from 0.
  if (!WriteDword(sites::kAbilitySlotCopies.va + 0x1D, static_cast<std::uint32_t>(*slots - 1))) {
    return Outcome::kFailed;
  }
  if (log && !WriteJmp(sites::kAbilityButtonCost.va, reinterpret_cast<const void*>(&UhcAbilityButtonHook), 5)) {
    return Outcome::kFailed;
  }
  Log(L"abilitySlots: the command panel asks for %d abilities per unit (stock %d)%ls", *slots, kStockSlots,
      log ? L", every button past the 6th logged once per unit" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/abilityslot_hooks.asm

```asm
; Hook for "abilitySlots <N> log". Entered through a jmp written over the stock code; leaves
; through an explicit jmp to a verified continuation (docs/engine-symbols.md, "Abilities").
; abilitySlots itself is a one-dword patch (features/abilityslots.cpp) and needs no hook.
.686
.model flat, c
option casemap :none

include common.inc

UhcAbilitySlotsLogButton PROTO STDCALL unit:DWORD, n:DWORD, recordIndex:DWORD, power:DWORD, enabled:DWORD

.data
costTotal       dd 0045EE37h    ; float thiscall(list): total of the ResList GetNth filled, the ability's cost, in ST0
costNext        dd 00696C75h    ; fcomp dword ptr [0B84BE4h] (compares that result with 0.0)

.code

; Replaces 0x696C70 (call 45EE37h, ECX = [esp+58h]) in FUN_0046188E, the command panel refresh:
; the path taken when AbilityMgr::GetNth (call at 0x696C59) found the unit's n-th ability.
; The frame is the stock one. EDI = the unit; GetNth's out slots are [esp+0Ch] (enabled byte),
; [esp+2Ch] (record index) and [esp+78h] (power ID); [esp+34h] = n + 1 (0x696C1F). Logs the
; buttons at n >= 6, which stock never asks for, then makes the stock call: EAX, ECX, EDX and the
; flags are dead before a call, and the FPU stack is empty there, so the log runs before it.
UhcAbilityButtonHook PROC
    TRACE_ONCE "abilitySlots log (0x696C70)"
    cmp dword ptr [esp+34h], 7      ; n + 1 >= 7: past the stock 6
    jl stock
    pushad
    movzx eax, byte ptr [esp+20h+0Ch]
    push eax                        ; enabled
    push dword ptr [esp+24h+78h]    ; power ID
    push dword ptr [esp+28h+2Ch]    ; record index
    mov eax, dword ptr [esp+2Ch+34h]
    sub eax, 1
    push eax                        ; n
    push edi                        ; unit
    call UhcAbilitySlotsLogButton
    popad
stock:
    call costTotal                  ; stolen 0x696C70, ECX unchanged
    jmp costNext
UhcAbilityButtonHook ENDP

END
```

## wonderPanelSkipAuras

Contract: [wonderPanelSkipAuras](../porting-to-another-dll.md#wonderpanelskipauras).

Besides the core helpers, it needs: [`worldref.h`](helpers.md#which-match-it-is).

Sites: `AbilityByIndex` `0x44E702` (29 B), `WonderPanelAbilityArgs` `0x69EE37` (38 B), `WonderPanelAbilityCall` `0x69EE5D` (45 B), `NthVisibleAbility` `0x6EE5CC` (20 B).

### src/features/wonderpanel.cpp

```cpp
// wonderPanelSkipAuras: the wonder power panel (the row of global power buttons, gadget
// uiwonderpowerpanel) shows a wonder's first available ability that is not a passive aura,
// instead of only its first ability.
//
// Stock: for each <Command page='11'>Abilities</Command> of an AbstractWonder the local player
// owns, the panel refresh (a cold chunk of FUN_004586B1) asks the ability manager [world+56Ch]
// for the unit's ability n = 0 only (push 0 / call 6EE5CCh at 0x69EE5B), and adds no button when
// that call fails (the ability's tech is not active, or its age differs) or when the record is
// AlwaysDisabledInGrid (0x69EE80), the flag abilities.xml puts on passive auras. A wonder that
// lists an aura first (Toshogu Shrine, Shogunate, ...) therefore never gets a panel button for a
// global power listed after it, although the command grid of the selected wonder shows both.
//
// The hook replaces that call: it asks for n = 0, 1, ... 7 and returns the first ability that
// exists, is available and is not AlwaysDisabledInGrid, with the outputs of that call. With stock
// data every wonder has a single ability, so the panel is unchanged. The button still runs
// ability(record, unit, true), the UI command a command grid button already sends, so only what
// the panel shows changes (UI only). The hook is in hooks/wonderpanel_hooks.asm.
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../worldref.h"

namespace {

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

const char* ProtoName(const char* unit) {
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name == nullptr ? "?" : name;
}

// Ability records already logged with "log": the panel asks again on every refresh, so each
// record is logged once per game (a new world, or a step count [world+F8h] that went back,
// clears it). Used only by the hook, on the game thread.
std::vector<std::int32_t> g_loggedRecords;
uhc::WorldRef g_logWorld;
std::uint32_t g_logStep = 0;

void ForgetOtherGames() {
  const char* game = *reinterpret_cast<const char* const*>(0x00C66234);
  const char* world = game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
  const std::uint32_t step = world == nullptr ? 0 : Field<std::uint32_t>(world, 0xF8);
  if (world != g_logWorld || step < g_logStep) {
    g_loggedRecords.clear();
  }
  g_logWorld = world;
  g_logStep = step;
}

}  // namespace

extern "C" {
std::int32_t g_uhcWonderPanelLog = 0;

void UhcWonderPanelAbilityHook();

// Called by the hook, with "log", when the panel shows an ability that stock would not (n > 0).
void __stdcall UhcWonderPanelLogAbility(const char* unit, std::int32_t n, std::int32_t record, std::int32_t power) {
  ForgetOtherGames();
  if (std::find(g_loggedRecords.begin(), g_loggedRecords.end(), record) != g_loggedRecords.end()) {
    return;
  }
  g_loggedRecords.push_back(record);
  uhc::Log(L"wonderPanelSkipAuras: unit %d (%hs) shows its ability n=%d in the wonder power panel "
           L"(record %d, power %d)",
           Field<std::int32_t>(unit, 0x10), ProtoName(unit), n, record, power);
}
}

namespace uhc {

Outcome ApplyWonderPanelSkipAuras(const Config& config) {
  const Config::Args* args = config.First("wonderPanelSkipAuras");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  bool log = false;
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      log = true;
    } else {
      Log(L"wonderPanelSkipAuras: unexpected argument %hs (expected: [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }

  if (!VerifyAll("wonderPanelSkipAuras", {&sites::kWonderPanelAbilityArgs, &sites::kWonderPanelAbilityCall,
                                          &sites::kNthVisibleAbility, &sites::kAbilityByIndex})) {
    return Outcome::kFailed;
  }
  g_uhcWonderPanelLog = log ? 1 : 0;
  if (!WriteCall(sites::kWonderPanelAbilityCall.va, reinterpret_cast<const void*>(&UhcWonderPanelAbilityHook))) {
    return Outcome::kFailed;
  }
  Log(L"wonderPanelSkipAuras: the wonder power panel shows a wonder's first available ability that is not a "
      L"passive aura (AlwaysDisabledInGrid)%ls (UI only)",
      log ? L", each ability it shows past the first logged once" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/wonderpanel_hooks.asm

```asm
; Hook for wonderPanelSkipAuras. Entered through a call redirected from the stock code, so it
; leaves through ret 24h, like the function it stands in for, to the verified test al,al after
; the call (docs/engine-symbols.md, "Abilities and the wonder power panel").
.686
.model flat, c
option casemap :none

include common.inc

EXTERNDEF g_uhcWonderPanelLog:SDWORD   ; nonzero with "wonderPanelSkipAuras log"

UhcWonderPanelLogAbility PROTO STDCALL unit:DWORD, n:DWORD, recIdx:DWORD, powerId:DWORD

.data
nthAbility      dd 006EE5CCh    ; bool thiscall(mgr, n, player, unit, cost*, icon*, rollover*,
                                ; usable*, recIdx*, powerId*), ret 24h: the unit's n-th visible ability
abilityByIndex  dd 0044E702h    ; record* thiscall(mgr, int index), ret 4; 0 when out of range

.code

; Called instead of 0x6EE5CC by the call at 0x69EE5D in the wonder power panel refresh, so it
; returns to 0x69EE62 (test al,al / je 69F31Bh). ECX = the ability manager ([world+56Ch], never 0
; here: 0x458744 skips the panel otherwise); the nine stack arguments are those of 0x6EE5CC, with
; n = 0 (push 0 at 0x69EE5B). Asks for n = 0..7 and returns true with the first ability that
; exists, is available (tech and age, checked by 0x6EE5CC) and is not AlwaysDisabledInGrid (byte
; +1Dh bit 0, a passive aura); the outputs are those of that call. With none it returns false.
; EBX and ESI are saved, EDI and EBP are kept by every callee; the stock code after the call
; reads neither EAX above AL, ECX, EDX nor the flags it was entered with.
UhcWonderPanelAbilityHook PROC
    TRACE_ONCE "wonderPanelSkipAuras (0x69EE5D)"
    push ebx
    push esi
    mov esi, ecx                    ; ability manager
    xor ebx, ebx                    ; n
scan:
    push dword ptr [esp+2Ch]        ; powerId*   (each push moves the next argument to +2Ch)
    push dword ptr [esp+2Ch]        ; recIdx*
    push dword ptr [esp+2Ch]        ; usable*
    push dword ptr [esp+2Ch]        ; rollover*
    push dword ptr [esp+2Ch]        ; icon*
    push dword ptr [esp+2Ch]        ; cost*
    push dword ptr [esp+2Ch]        ; unit
    push dword ptr [esp+2Ch]        ; player
    push ebx                        ; n
    mov ecx, esi
    call nthAbility
    test al, al
    je next                         ; no n-th ability, or its tech or age is not reached
    mov eax, dword ptr [esp+28h]    ; recIdx*
    push dword ptr [eax]
    mov ecx, esi
    call abilityByIndex             ; the record, as the stock code after the call reads it
    test eax, eax
    je next
    test byte ptr [eax+1Dh], 1      ; AlwaysDisabledInGrid: a passive aura, never a panel button
    je found
next:
    inc ebx
    cmp ebx, 8
    jb scan
    xor al, al
    jmp done
found:
    test ebx, ebx
    je shown                        ; n = 0: the ability stock shows
    cmp g_uhcWonderPanelLog, 0
    je shown
    mov eax, dword ptr [esp+2Ch]    ; powerId*
    push dword ptr [eax]
    mov eax, dword ptr [esp+2Ch]    ; recIdx* (one push deeper)
    push dword ptr [eax]
    push ebx                        ; n
    push dword ptr [esp+20h]        ; unit
    call UhcWonderPanelLogAbility
shown:
    mov al, 1
done:
    pop esi
    pop ebx
    ret 24h
UhcWonderPanelAbilityHook ENDP

END
```

## nativePreview

Contract: [nativePreview](../porting-to-another-dll.md#nativepreview).

Besides the core helpers, it needs: [`prototags.h`](helpers.md#proto-tags), [`unittypes.h`](helpers.md#extra-abstract-unit-types), [`worldref.h`](helpers.md#which-match-it-is).

Sites: `IsA` `0x44D7FA` (105 B), `PlayerProtoEntry` `0x45311B` (8 B), `NpSocketPanelSkip` `0x454354` (4 B), `NpGate` `0x46193E` (15 B), `NpProto` `0x461BBD` (11 B), `NpCollectSkip` `0x461C3F` (4 B), `NpTechLayout` `0x4620B9` (12 B), `NpTechBuild` `0x462172` (3 B), `NpLayoutNext` `0x46268A` (4 B), `NpCollect` `0x4C58AD` (12 B), `NpCollectAppend` `0x4C59F5` (7 B), `NpTechPrereqAge` `0x4C5DDA` (8 B), `NpTechNoPrereq` `0x4C7330` (6 B), `ProtoByName` `0x5A2346` (32 B), `NpSocketPanel` `0x645FE7` (15 B), `NpSubCiv` `0x646124` (9 B), `NpSubCivSkip` `0x646163` (5 B), `SocketOccupant` `0xA01A20` (14 B).

### src/features/nativepreview.cpp

```cpp
// nativePreview [tagged] [log] [<BuildingProto>]: selecting an empty native socket shows the command
// panel its Trading Post would have there: the native's units and techs, as disabled buttons with
// their normal rollovers. A click on one does nothing.
//
// Stock, for a selected native socket: the bottom panel chooser (FUN_00454270 and its chunks)
// hides the command panel ([ui+78h]) and shows the native's settlement panel instead; and the
// command panel refresh FUN_0046188E, when it runs, leaves at once (0x46194D) unless the
// selection's player [sel+0Ch] is the local player. Its entries come from the selected unit's
// proto ([proto+0E8h], 6-byte records {word id, kind 0 Train / 1 Tech / 2 Command, page,
// column}); a socket proto has none. The Trading Post has one list for every native, and the
// panel shows what the player's alliances made available.
//
// The hooks (hooks/nativepreview_hooks.asm). In the chooser:
// - 0x645FE7, where a selected Socket would get the settlement panel, and 0x646124, where a
//   socket with a <SubCiv> hides the command panel: a socket that gets a preview goes on as any
//   other unit, so the chooser shows the command panel.
// In the command panel refresh:
// - 0x46193E, the gate: the refresh goes on as for the local player's own unit, and the preview is
//   on for this refresh;
// - 0x461BBD: the entries are the local player's copy of the building (TradingPost by default);
// - 0x4C58AD: of those, only the Train entries of units the native's age techs enable (Data effect
//   Enable) and the Tech entries they make obtainable (TechStatus) are collected; the stock
//   availability tests, which would drop all of them, are skipped;
// - 0x4620B9: a tech skips the "can research here" and status tests but keeps the stock
//   prerequisite test (0x4C7330, 0x4C5DDA): one waiting for another tech stays hidden, and one
//   waiting for an age gets its age mark, as on a real Trading Post;
// - 0x462317 (the shared button hook, panelbuttons.*): every button of the preview is disabled and gets
//   no command.
//
// A socket gets a preview when its proto carries NativeSocket (and, with "tagged", the tag
// <NativePreview/>), names a <SubCiv>, and no building of its socket type stands on it (0xA01A20,
// the occupant lookup of trPlayerControlsSocket). The native's sets come from the civ's age techs
// ([civ+50h]): their effects are read once per civ and database. Nothing here writes game state;
// the panel is the local player's own view, so nothing reaches the other machines.
#include <cstdint>
#include <cstring>
#include <map>
#include <set>
#include <string>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../panelbuttons.h"
#include "../patch.h"
#include "../prototags.h"
#include "../unittypes.h"
#include "../worldref.h"

extern "C" {
std::int32_t g_uhcNpActive = 0;        // 1 while the current refresh builds a preview
const char* g_uhcNpEntries = nullptr;  // the building's entries, &[proto+0E8h]
void UhcNpSocketPanelHook();
void UhcNpSubCivHook();
void UhcNpGateHook();
void UhcNpProtoHook();
void UhcNpCollectHook();
void UhcNpTechLayoutHook();
}

namespace {

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

using IsAFn = bool(__thiscall*)(const char* proto, std::int32_t typeId);
using PlayerProtoFn = char*(__thiscall*)(const char* player, std::int32_t protoId);
using ProtoByNameFn = std::int32_t(__thiscall*)(const char* database, const char* name);
using SocketOccupantFn = std::int32_t(__thiscall*)(const char* world, const float* position, const char* socketProto);
const auto kIsA = reinterpret_cast<IsAFn>(0x0044D7FA);
const auto kPlayerProto = reinterpret_cast<PlayerProtoFn>(0x0045311B);
const auto kProtoByName = reinterpret_cast<ProtoByNameFn>(0x005A2346);
const auto kSocketOccupant = reinterpret_cast<SocketOccupantFn>(0x00A01A20);

constexpr std::uint32_t kTechStatusVtable = 0x00B969B0;  // BEffect TechStatus (ctor 0x620B4D)
constexpr std::uint32_t kDataVtable = 0x00B9E5A8;        // BEffect Data (ctor 0x620BAC)
constexpr std::int32_t kSubtypeEnable = 0x10;            // registered at 0x524F2B
constexpr int kMaxDepth = 4;                              // "active" techs followed this deep

bool g_tagged = false;
bool g_log = false;
std::string g_buildingName = "TradingPost";
std::int32_t g_nativeSocketType = -1;  // set on each database load

std::set<std::int32_t> g_taggedProtos;  // protos with <NativePreview/>, by ID

struct NativeSets {
  std::set<std::int32_t> units;
  std::set<std::int32_t> techs;
};
std::map<std::int32_t, NativeSets> g_sets;  // by civ ID, for the database below
const char* g_setsDatabase = nullptr;
std::int32_t g_buildingId = -2;  // -2: not looked up for this database
const NativeSets* g_current = nullptr;

std::int32_t g_loggedSocket = -1;  // the socket last logged with "log"
uhc::WorldRef g_logWorld;

void ForgetData(char*) {
  g_taggedProtos.clear();
  g_sets.clear();
  g_setsDatabase = nullptr;
  g_buildingId = -2;
  g_current = nullptr;
}

bool __cdecl ReadTag(void*, const char*, char* proto) {
  g_taggedProtos.insert(Field<std::int32_t>(proto, 0x04));
  return true;
}

void AddTechEffects(const char* database, std::int32_t techId, NativeSets& sets, int depth) {
  const char* tree = Field<const char*>(database, 0x5D9C);
  if (tree == nullptr || techId < 0 || techId >= Field<std::int32_t>(tree, 0x10)) {
    return;
  }
  const char* node = Field<const char*>(Field<const char*>(tree, 0x0C) + 0x24 * techId, 0);
  if (node == nullptr) {
    return;
  }
  const char* const* effects = Field<const char* const*>(node, 0x24);
  const std::int32_t count = Field<std::int32_t>(node, 0x28);
  for (std::int32_t i = 0; effects != nullptr && i < count; ++i) {
    const char* effect = effects[i];
    if (effect == nullptr) {
      continue;
    }
    const std::uint32_t vtable = Field<std::uint32_t>(effect, 0);
    if (vtable == kTechStatusVtable) {
      const std::int32_t target = Field<std::int32_t>(effect, 0x0C);
      const std::uint8_t status = Field<std::uint8_t>(effect, 0x10);  // 0 unobtainable, 1 obtainable, 2 active
      if (target >= 0 && (status == 1 || status == 2) && sets.techs.insert(target).second && status == 2 &&
          depth < kMaxDepth) {
        AddTechEffects(database, target, sets, depth + 1);
      }
    } else if (vtable == kDataVtable) {
      const std::int32_t target = Field<std::int32_t>(effect, 0x04);
      if (Field<std::int32_t>(effect, 0x0C) == kSubtypeEnable && Field<float>(effect, 0x18) > 0.0f && target >= 0) {
        sets.units.insert(target);
      }
    }
  }
}

const NativeSets& SetsOf(const char* database, std::int32_t civId) {
  if (database != g_setsDatabase) {
    g_sets.clear();
    g_setsDatabase = database;
    g_buildingId = -2;
  }
  auto found = g_sets.find(civId);
  if (found != g_sets.end()) {
    return found->second;
  }
  NativeSets& sets = g_sets[civId];
  const char* civ = Field<const char* const*>(database, 0x24)[civId];
  const char* ages = civ == nullptr ? nullptr : Field<const char*>(civ, 0x50);
  const std::int32_t ageCount = civ == nullptr ? 0 : Field<std::int32_t>(civ, 0x54);
  for (std::int32_t age = 0; ages != nullptr && age < ageCount; ++age) {
    AddTechEffects(database, Field<std::int32_t>(ages, 8 * age), sets, 0);
  }
  return sets;
}

const char* UnitById(const char* world, std::int32_t id) {
  if (world == nullptr || id < 0 || (id & 0x3FFFF) >= Field<std::int32_t>(world, 0x10)) {
    return nullptr;
  }
  const char* unit = Field<const char* const*>(world, 0x0C)[id & 0x3FFFF];
  return unit != nullptr && Field<std::int32_t>(unit, 0x10) == id ? unit : nullptr;
}

// Techs the layout would put in one of its four big-button slots instead of the grid (tech flags
// 27, 36, 37, 39, tested before 0x696652): that path skips the button hook, so they are left out of
// a preview. No native tech of the data tested has them.
bool BigButtonTech(const char* database, std::int32_t techId) {
  const char* tree = Field<const char*>(database, 0x5D9C);
  if (tree == nullptr || techId < 0 || techId >= Field<std::int32_t>(tree, 0x10)) {
    return true;
  }
  const char* record = Field<const char*>(tree, 0x0C) + 0x24 * techId;
  const std::uint8_t* bits = Field<const std::uint8_t*>(record, 0x04);
  const std::uint32_t bitCount = Field<std::uint32_t>(record, 0x08);
  for (const std::uint32_t bit : {27u, 36u, 37u, 39u}) {
    if (bits != nullptr && bit < bitCount && (bits[bit >> 3] & (1u << (bit & 7))) != 0) {
      return true;
    }
  }
  return false;
}

bool Shown(const std::uint8_t* entry, const NativeSets& sets, const char* database) {
  const std::int32_t id = *reinterpret_cast<const std::uint16_t*>(entry);
  const std::uint8_t kind = entry[2];
  const std::uint8_t page = entry[3];
  if (page == 0xFF || page == 0x0A) {
    return false;
  }
  if (kind == 0) {
    return sets.units.count(id) != 0;
  }
  if (kind == 1) {
    return sets.techs.count(id) != 0 && !BigButtonTech(database, id);
  }
  return false;
}

// The preview a selected unit gets: the building whose entries the panel shows, with the native's
// sets; a null building for a unit that keeps the stock panels.
struct Preview {
  const char* building = nullptr;  // the local player's copy
  const NativeSets* sets = nullptr;
  std::int32_t civId = -1;
};

Preview PreviewOf(const char* unit) {
  const Preview none;
  const char* game = *reinterpret_cast<const char* const*>(0x00C66234);
  const char* world = game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
  const char* database = game == nullptr ? nullptr : Field<const char*>(game, 0x140);
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  if (world == nullptr || database == nullptr || proto == nullptr || g_nativeSocketType < 0 ||
      !kIsA(proto, g_nativeSocketType)) {
    return none;
  }
  if (g_tagged && g_taggedProtos.count(Field<std::int32_t>(proto, 0x04)) == 0) {
    return none;
  }
  const std::uint8_t civId = Field<std::uint8_t>(proto, 0x1D1);  // <SubCiv>, 0xFF for none
  if (civId == 0xFF || civId >= Field<std::int32_t>(database, 0x28)) {
    return none;
  }
  const std::int32_t local = Field<std::int32_t>(game, 0x3C0);
  if (local < 0 || local >= Field<std::int32_t>(world, 0x5C)) {
    return none;
  }
  const char* player = Field<const char* const*>(world, 0x58)[local];
  if (player == nullptr) {
    return none;
  }
  if (kSocketOccupant(world, reinterpret_cast<const float*>(unit + 0x14), proto) >= 0) {
    return none;  // a building stands on it: its own panel, as in stock
  }
  const NativeSets& sets = SetsOf(database, civId);
  if (g_buildingId == -2) {
    g_buildingId = kProtoByName(database, g_buildingName.c_str());
    if (g_buildingId < 0) {
      uhc::Log(L"nativePreview: no proto %hs in this data; no preview", g_buildingName.c_str());
    }
  }
  if (g_buildingId < 0) {
    return none;
  }
  const char* building = kPlayerProto(player, g_buildingId);
  if (building == nullptr || Field<std::int32_t>(building, 0xEC) <= 0) {
    return none;
  }
  Preview preview;
  preview.building = building;
  preview.sets = &sets;
  preview.civId = civId;
  return preview;
}

void LogPreview(const char* unit, const Preview& preview, const char* database, const char* world) {
  if (world != g_logWorld) {
    g_loggedSocket = -1;
    g_logWorld = world;
  }
  const std::int32_t socketId = Field<std::int32_t>(unit, 0x10);
  if (socketId == g_loggedSocket) {
    return;
  }
  g_loggedSocket = socketId;
  const char* entries = Field<const char*>(preview.building, 0xE8);
  const std::int32_t count = Field<std::int32_t>(preview.building, 0xEC);
  int units = 0;
  int techs = 0;
  for (std::int32_t i = 0; entries != nullptr && i < count; ++i) {
    const auto* entry = reinterpret_cast<const std::uint8_t*>(entries + 6 * i);
    if (Shown(entry, *preview.sets, database)) {
      ++(entry[2] == 0 ? units : techs);
    }
  }
  const char* civ = Field<const char* const*>(database, 0x24)[preview.civId];
  const char* civName = civ == nullptr ? nullptr : Field<const char*>(civ, 0x04);
  const char* socketName = Field<const char*>(Field<const char*>(unit, 0x5C), 0x10);
  uhc::Log(L"nativePreview: socket %d (%hs, %hs): %d unit(s) and %d tech(s) of %hs, read-only", socketId,
           socketName == nullptr ? "?" : socketName, civName == nullptr ? "?" : civName, units, techs,
           g_buildingName.c_str());
}

// In a preview every button is disabled (its age mark stays as the stock code set it) and has no command for a
// click or a shift-click.
void PreviewButton(const uhc::PanelButton& button) {
  if (g_uhcNpActive == 0) {
    return;
  }
  button.State() = 1;
  button.Click()[0] = 0;
  button.ShiftClick()[0] = 0;
}

}  // namespace

extern "C" {

// From the two chooser hooks: true for a unit that gets a preview, so the chooser treats it as any
// other unit and shows the command panel. The chooser runs hundreds of times a second while a socket
// is selected, so the answer is kept for one simulation step ([world+F8h]) of one unit.
bool __stdcall UhcNpChooserPreview(const char* unit) {
  static const char* cachedUnit = nullptr;
  static std::int32_t cachedId = -1;
  static std::uint32_t cachedStep = 0;
  static uhc::WorldRef cachedWorld;
  static bool cached = false;
  const char* game = *reinterpret_cast<const char* const*>(0x00C66234);
  const char* world = game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
  if (unit == nullptr || world == nullptr) {
    return false;
  }
  const std::uint32_t step = Field<std::uint32_t>(world, 0xF8);
  const std::int32_t id = Field<std::int32_t>(unit, 0x10);
  if (unit != cachedUnit || id != cachedId || step != cachedStep || world != cachedWorld) {
    cached = PreviewOf(unit).building != nullptr;
    cachedUnit = unit;
    cachedId = id;
    cachedStep = step;
    cachedWorld = world;
  }
  return cached;
}

// From the gate hook, on every refresh that reaches it. Returns the player the refresh compares with
// the local one: the selection's, or the local player's for a socket that gets a preview.
std::int32_t __stdcall UhcNpGate(const char* selection) {
  g_uhcNpActive = 0;
  g_current = nullptr;
  const std::int32_t owner = Field<std::int32_t>(selection, 0x0C);
  const char* game = *reinterpret_cast<const char* const*>(0x00C66234);
  if (game == nullptr || Field<std::int32_t>(selection, 0x14) != 1 || owner == Field<std::int32_t>(game, 0x3C0)) {
    return owner;
  }
  const char* world = Field<const char*>(game, 0x13C);
  const char* unit = UnitById(world, Field<const std::int32_t*>(selection, 0x10)[0]);
  const Preview preview = PreviewOf(unit);
  if (preview.building == nullptr) {
    return owner;
  }
  g_uhcNpEntries = preview.building + 0xE8;
  g_current = preview.sets;
  g_uhcNpActive = 1;
  if (g_log) {
    LogPreview(unit, preview, Field<const char*>(game, 0x140), world);
  }
  return Field<std::int32_t>(game, 0x3C0);
}

// From the collection hook in a preview: true to show this entry of the building.
bool __stdcall UhcNpTakeEntry(const std::uint8_t* entry) {
  const char* game = *reinterpret_cast<const char* const*>(0x00C66234);
  const char* database = game == nullptr ? nullptr : Field<const char*>(game, 0x140);
  return g_current != nullptr && database != nullptr && Shown(entry, *g_current, database);
}

}  // extern "C"

namespace uhc {

Outcome ApplyNativePreview(const Config& config) {
  const Config::Args* args = config.First("nativePreview");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  bool named = false;
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else if (_stricmp(arg.c_str(), "tagged") == 0) {
      g_tagged = true;
    } else if (!named) {
      g_buildingName = arg;
      named = true;
    } else {
      Log(L"nativePreview: unexpected argument %hs (expected: [tagged] [log] [BuildingProto]); feature not applied",
          arg.c_str());
      return Outcome::kFailed;
    }
  }

  if (!VerifyAll("nativePreview",
                 {&sites::kNpSocketPanel, &sites::kNpSocketPanelSkip, &sites::kNpSubCiv, &sites::kNpSubCivSkip,
                  &sites::kNpGate, &sites::kNpProto, &sites::kNpCollect, &sites::kNpCollectAppend,
                  &sites::kNpCollectSkip, &sites::kNpTechLayout, &sites::kNpTechBuild, &sites::kNpLayoutNext,
                  &sites::kNpTechNoPrereq, &sites::kNpTechPrereqAge,
                  &sites::kSocketOccupant, &sites::kIsA, &sites::kPlayerProtoEntry, &sites::kProtoByName})) {
    return Outcome::kFailed;
  }
  if (!RequestAbstractUnitType("NativeSocket", &g_nativeSocketType) || !OnDatabaseLoad(&ForgetData) ||
      !AddProtoTagHandler("NativePreview", &ReadTag) || !AddPanelButtonFilter(&PreviewButton)) {
    return Outcome::kFailed;
  }
  struct Jump {
    const Site& site;
    void (*hook)();
    std::size_t size;
  };
  const Jump jumps[] = {
      {sites::kNpSocketPanel, &UhcNpSocketPanelHook, 12}, {sites::kNpSubCiv, &UhcNpSubCivHook, 7},
      {sites::kNpGate, &UhcNpGateHook, 9},                {sites::kNpProto, &UhcNpProtoHook, 9},
      {sites::kNpCollect, &UhcNpCollectHook, 6},          {sites::kNpTechLayout, &UhcNpTechLayoutHook, 7},
  };
  for (const Jump& jump : jumps) {
    if (!WriteJmp(jump.site.va, reinterpret_cast<const void*>(jump.hook), jump.size)) {
      return Outcome::kFailed;
    }
  }
  Log(L"nativePreview: an empty native socket%ls shows the panel of %hs for its native, read-only%ls",
      g_tagged ? L" with <NativePreview/>" : L"", g_buildingName.c_str(), g_log ? L", previews logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/nativepreview_hooks.asm

```asm
; Hooks for nativePreview, in the bottom panel chooser FUN_00454270 and in the command panel refresh
; FUN_0046188E. Each is entered through a jmp written over the stock code and leaves through an
; explicit jmp to a verified continuation (docs/engine-symbols.md, "Native socket preview"). Nothing
; here writes game state: the hooks only change which panel shows, which entries the command panel
; collects and how it draws them.
.686
.model flat, c
option casemap :none

include common.inc

UhcNpChooserPreview PROTO STDCALL unit:DWORD
UhcNpGate PROTO STDCALL selection:DWORD
UhcNpTakeEntry PROTO STDCALL entry:DWORD

EXTERN g_uhcNpActive:DWORD      ; nativepreview.cpp: 1 while the refresh builds a socket's preview
EXTERN g_uhcNpEntries:DWORD     ; the building proto's command entries ([proto+0E8h])

.data
socketPanelNext dd 00645FF3h    ; mov eax,[esi+5Ch]: the trade route socket test, then the settlement panel
socketPanelSkip dd 00454354h    ; the end of the unit tests, as for a unit none of them claims
subCivNext      dd 0064612Bh    ; cmp al,0FFh after the <SubCiv> read
subCivSkip      dd 00646163h    ; the chooser's next test, as for a unit with no <SubCiv>
gateNext        dd 00461947h    ; cmp edx,[ecx+3C0h]: the selection's player against the local one
protoNext       dd 00461BC6h    ; push 1, after EBX = the proto's command entries
collectNext     dd 004C58B3h    ; je 6959D1h: the Train branch of the collection
collectAppend   dd 004C59F5h    ; the collection's append of the entry (index, column, page)
collectSkip     dd 00461C3Fh    ; the collection loop's next entry
techNext        dd 004620C0h    ; call 4C6968h: can this unit research the tech
techBuild       dd 00462172h    ; the tech button's build-up (rollover, icon, cost)
layoutNext      dd 0046268Ah    ; the layout's next entry

.code

; 0x645FE7: mov ecx,[0C66234h] / mov edx,[ecx+140h] (12 B), in the chooser's branch for a selected
; unit of type Socket (4Bh), which ends with the settlement panel in place of the command panel.
; ESI = the unit; EAX, ECX and EDX are dead at both continuations (each reloads what it reads), and
; the stack is the chooser's frame at both (0x4BC5D7 jumps to 0x454354 from the same level). A
; socket that gets a preview goes on at 0x454354 as a unit no test claims: [esp+12h] stays 1, so
; the chooser keeps the command grid ([grid+342h] = 0, set by 0x45447D) and its refresh runs.
UhcNpSocketPanelHook PROC
    TRACE_ONCE "nativePreview chooser socket (0x645FE7)"
    push esi
    call UhcNpChooserPreview        ; -> al = 1: preview
    test al, al
    jne preview
    mov ecx, dword ptr ds:[0C66234h]
    mov edx, dword ptr [ecx+140h]
    jmp socketPanelNext
preview:
    jmp socketPanelSkip
UhcNpSocketPanelHook ENDP

; 0x646124: mov ecx,ebx / call 4BC54Ah (7 B), the <SubCiv> read of the chooser's test that hides the
; command panel for a native socket. EBX = the unit. The stock call (it returns the byte
; [[unit+5Ch]+1D1h] in AL) is made here for any other unit; a socket that gets a preview goes on at
; 0x646163, as a unit without one. ECX and EDX are dead at both continuations.
UhcNpSubCivHook PROC
    TRACE_ONCE "nativePreview chooser sub-civ (0x646124)"
    push ebx
    call UhcNpChooserPreview        ; -> al = 1: preview
    test al, al
    jne preview
    mov ecx, ebx
    mov eax, 004BC54Ah
    call eax
    jmp subCivNext
preview:
    jmp subCivSkip
UhcNpSubCivHook ENDP

; 0x46193E: mov edx,[eax+0Ch] / mov ecx,[0C66234h] (9 B). EAX = the selection (count >= 1 checked
; above), EBX = the panel, ESI = 0; the stock compares EDX with the local player at 0x461947 and
; leaves the refresh when they differ. The helper returns the selection's player, or the local
; player when the selection is a native socket that gets a preview. EAX, EBX, ESI, EDI and EBP are
; kept; ECX is reloaded as in stock.
UhcNpGateHook PROC
    TRACE_ONCE "nativePreview gate (0x46193E)"
    push eax
    push eax
    call UhcNpGate                  ; -> eax = the player to compare with the local one
    mov edx, eax
    pop eax
    mov ecx, dword ptr ds:[0C66234h]
    jmp gateNext
UhcNpGateHook ENDP

; 0x461BBD: mov ebx,[esi+5Ch] / add ebx,0E8h (9 B). ESI = the selected unit. In a preview EBX gets
; the building's command entries instead of the socket proto's (which has none). No flag is read
; before the next write.
UhcNpProtoHook PROC
    TRACE_ONCE "nativePreview entries (0x461BBD)"
    cmp g_uhcNpActive, 0
    jne preview
    mov ebx, dword ptr [esi+5Ch]
    add ebx, 0E8h
    jmp protoNext
preview:
    mov ebx, g_uhcNpEntries
    jmp protoNext
UhcNpProtoHook ENDP

; 0x4C58AD: mov cl,[esi+eax+2] / test cl,cl (6 B), the kind test of the collection loop. EAX = the
; entries, ESI = 6 * index, EBX = &entries. In a preview the helper decides: an entry of the
; native goes straight to the append (the stock availability tests and the unit's action check
; would drop it), any other entry to the next one. ECX and EDX are dead at both targets.
UhcNpCollectHook PROC
    TRACE_ONCE "nativePreview collection (0x4C58AD)"
    cmp g_uhcNpActive, 0
    jne preview
    mov cl, byte ptr [esi+eax+2]
    test cl, cl
    jmp collectNext
preview:
    push eax
    lea ecx, [eax+esi]
    push ecx
    call UhcNpTakeEntry             ; -> al = 1: show it
    test al, al
    pop eax
    jne take
    jmp collectSkip
take:
    jmp collectAppend
UhcNpCollectHook ENDP

; 0x4620B9: mov edi,[esp+28h] / push edi / mov ecx,esi (7 B), before the call of 0x4C6968 in the
; tech branch of the layout. ESI = the player's tech entry, [esp+20h] = the player. In a preview the
; tech skips the "can research here" test and the status tests (the socket has no actions and the
; tech is not obtainable for the player), but keeps the stock prerequisite test of 0x462115..
; 0x462136: 0x4C7330, then 0x4C5DDA, whose -1 (a tech prerequisite not met) hides the tech and
; whose age index goes to [esp+6Ch] for the age mark. It then goes to the stock build-up as a
; disabled button ([esp+24h] = 1), with EBX = the player as at 0x4C6918. Both calls are thiscall
; on the tech entry and keep EBX, ESI, EDI and EBP.
UhcNpTechLayoutHook PROC
    TRACE_ONCE "nativePreview tech button (0x4620B9)"
    mov edi, dword ptr [esp+28h]
    cmp g_uhcNpActive, 0
    jne preview
    push edi
    mov ecx, esi
    jmp techNext
preview:
    mov ebx, dword ptr [esp+20h]
    push edi
    mov ecx, esi
    mov eax, 004C7330h
    call eax                        ; al = 1: no prerequisite to show
    test al, al
    jne build
    push edi
    push ebx
    mov ecx, esi
    mov eax, 004C5DDAh
    call eax                        ; eax = -1: hidden; else the age it waits for
    test eax, eax
    jl hidden
    mov dword ptr [esp+6Ch], eax
build:
    mov dword ptr [esp+24h], 1
    jmp techBuild
hidden:
    jmp layoutNext
UhcNpTechLayoutHook ENDP


END
```

## noCorpseDopples

Contract: [noCorpseDopples](../porting-to-another-dll.md#nocorpsedopples).

Besides the core helpers, it needs: [`unittypes.h`](helpers.md#extra-abstract-unit-types).

Sites: `NoCorpseDoppleAliveCall` `0x4868FA` (21 B), `NoCorpseDoppleSkip` `0x486A30` (23 B), `NoCorpseFogFlags` `0x486B1A` (80 B), `NoCorpseFogKeepNone` `0x486BF6` (5 B), `NoCorpseFogTest` `0x48A9EF` (59 B), `DoppleUpdateCall` `0x49198B` (5 B), `NoCorpseDoppleCreate` `0x49534D` (36 B), `DoppleInitProto` `0x4E4701` (6 B), `NoCorpseDoppleGaiaCheck` `0x4F1088` (17 B), `NoCorpseFogRules` `0x55F5B2` (30 B), `NoCorpseFogFalse` `0x55F6DD` (8 B).

### src/features/dopples.cpp

```cpp
// noCorpseDopples [UnitType] [expire=<seconds>] [keepFog] [log]: a dead unit of the marker type leaves no
// dopple, and is not drawn under the fog of war.
//
// A dopple is the copy of a unit that a player keeps seeing under the fog of war after the unit
// left his view. The per-unit visibility update FUN_0048679A creates one when a unit leaves a
// player's view (0x49520B) and its proto is Doppled, the unit is in the world (state bit 8) and
// state bit 1Dh is clear; a DoppleOnlyWhenDead proto only while gaia owns it. The creation call
// 0x4DB3D0 makes the dopple for that player and for the players who share his vision. Nothing
// asks whether the unit is alive: a hunt's carcass that still holds food gets a dopple in its
// death pose, and the dopple stays until the player sees the spot again, long after the carcass
// was eaten (by other players' hunters, or allies') or abandoned. A depleted carcass is never
// doppled, because the game takes it out of the world (bit 8) before it decays. Stock hunts use
// VisibleUnderFogOnlyAfterSeen instead and are never doppled; a mod that makes its hunts Doppled
// keeps a live herd stays where it was last seen.
//
// The hook runs just before the creation call: a unit whose proto is of the marker type (default
// AbstractNoCorpseDopple; "Huntable" covers every hunt with no data change) and that is not alive
// (unit vtable slot A4h, the stock test) gets no dopple, for any player. It simply disappears
// into the fog. A live marked unit is still doppled. The hook is in hooks/dopple_hooks.asm.
//
// A dopple made while the unit lived stays when it dies out of sight. expire= ends every dopple of a marked
// proto that many seconds after it was made, live or dead, so its going says nothing about the unit. The
// world update's manager update 0x491961 asks 0x49192B of each dopple whether it ends (true: 0x5038E0 takes it
// out); the call at 0x49198B goes to a wrapper that also says true past that age. [dopple+0] is the game time
// it was made and [dopple+12Ch] its proto ID. Simulation time and data only, in the simulation update, so
// every machine ends the same dopples.
//
// The carcass itself: a hunt is usually not Doppled but VisibleUnderFogOnlyAfterSeen (some mods' boars also
// VisibleUnderFogIfGaia), so the unit (not a copy) stays drawn under the fog once seen, dead or alive. The
// visibility update computes the unit's masks in FUN_00486B1A (thiscall(proto, ...), ret 38h), which gets the
// isAlive result as its argument 3 and the unit's "seen by" mask &[[unit+B4h]+B4h] as its argument 8. It
// turns VisibleUnderFog (flag 8), a live gaia DoppleOnlyWhenDead (55h) unit and a gaia VisibleUnderFogIfGaia
// (9) unit into "kept under the fog" (0x486B51..0x486BF6), and keeps a VisibleUnderFogOnlyAfterSeen (79h)
// unit for every player in the "seen by" mask (0x486D59, 0x486DBC, 0x49329C, each reading no mask when the
// argument is 0). The fog flags hook at 0x486B51, for a dead unit of the marker type called from the unit
// update (return address 0x48691E; the dopples' own caller 0x4A9D7F is left alone), zeroes argument 8 and
// skips to "not kept" (0x486BF6): the carcass then counts as in view only where a player sees it now, like
// any unit without those flags. The engine updates a carcass's visibility when sight around it changes
// (checked in game: its "in view" bit for the player goes when he leaves, comes back when he returns). A live
// one keeps the stock flags.
//
// FUN_0048A9EF (bool thiscall(unit, player)) asks the same question for some callers from the stored masks:
// true when the unit is in his view, else the rules at 0x55F5B2 (VisibleUnderFog, IfGaia, and for a player
// who saw it OnlyAfterSeen or Doppled). The rules hook there returns false for a dead unit of the marker type,
// so those callers agree. It was not reached in the tests (the render does not ask it). keepFog leaves both
// hooks out (the dopple skip only). Both read simulation data only (the proto, the stock alive result, vtable
// slot A4h), so every machine computes the same masks.
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../unittypes.h"

namespace {

// One line per skipped dopple; a long game with many hunts stops logging after this many.
constexpr unsigned kMaxLogLines = 1000;
unsigned g_logged = 0;

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +140h database
constexpr float kMaxExpireSeconds = 3600.0f;

using DoppleUpdateFn = bool(__thiscall*)(char* dopple, std::int32_t a, std::int32_t b, std::int32_t c);
using ProtoByIdFn = const char*(__thiscall*)(const char* database, std::int32_t id);
using ProtoIsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t typeId);
const auto kDoppleUpdate = reinterpret_cast<DoppleUpdateFn>(0x0049192B);
const auto kProtoById = reinterpret_cast<ProtoByIdFn>(0x0045316E);
const auto kProtoIsType = reinterpret_cast<ProtoIsTypeFn>(0x0044D7FA);

std::uint32_t g_expireMs = 0;
bool g_fogLog = false;
// Units already logged by the fog hook, which asks every frame.
std::vector<std::int32_t> g_fogLogged;
std::vector<std::int32_t> g_fogLoggedProtos;
// By proto ID: 0 not asked yet, 1 marked, 2 not. Cleared on each database load.
std::vector<std::uint8_t> g_marked;

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

// A unit's proto is at [unit+5Ch]; its name, for the log, at [proto+10h].
const char* ProtoName(const char* unit) {
  const char* proto = Field<const char*>(unit, 0x5C);
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name == nullptr ? "?" : name;
}

}  // namespace

extern "C" {
extern std::int32_t g_uhcNoCorpseDoppleType;
extern std::int32_t g_uhcNoCorpseDoppleLog;
}

namespace {

void NewDatabase(char*) {
  g_marked.clear();
  g_fogLogged.clear();
  g_fogLoggedProtos.clear();
}

bool IsMarked(const char* database, std::int32_t protoId) {
  if (protoId < 0 || g_uhcNoCorpseDoppleType < 0) {
    return false;
  }
  if (static_cast<std::size_t>(protoId) >= g_marked.size()) {
    g_marked.resize(static_cast<std::size_t>(protoId) + 1, 0);
  }
  std::uint8_t& known = g_marked[protoId];
  if (known == 0) {
    const char* proto = kProtoById(database, protoId);
    known = proto != nullptr && kProtoIsType(proto, g_uhcNoCorpseDoppleType) ? 1 : 2;
  }
  return known == 1;
}

// In place of the call at 0x49198B. Runs the stock update, and ends a marked dopple past its age.
bool __fastcall DoppleUpdate(char* dopple, void*, std::int32_t a, std::int32_t b, std::int32_t c) {
  if (kDoppleUpdate(dopple, a, b, c)) {
    return true;
  }
  const char* game = *reinterpret_cast<char* const*>(kGameGlobal);
  const char* world = game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
  const char* database = game == nullptr ? nullptr : Field<const char*>(game, 0x140);
  if (world == nullptr || database == nullptr) {
    return false;
  }
  const std::uint32_t now = Field<std::uint32_t>(world, 0x108);
  const std::uint32_t made = Field<std::uint32_t>(dopple, 0x00);
  if (static_cast<std::int32_t>(now - made) < static_cast<std::int32_t>(g_expireMs) ||
      !IsMarked(database, Field<std::int32_t>(dopple, 0x12C))) {
    return false;
  }
  if (g_uhcNoCorpseDoppleLog != 0 && g_logged < kMaxLogLines) {
    ++g_logged;
    uhc::Log(L"noCorpseDopples: the dopple of unit %d, made at %.1f s, ends at %.1f s (player %d)",
             Field<std::int32_t>(dopple, 0x0C), made / 1000.0, now / 1000.0, b);
  }
  return true;
}

}  // namespace

extern "C" {
std::int32_t g_uhcNoCorpseDoppleType = -1;  // marker unittype ID, set on each database load
std::int32_t g_uhcNoCorpseDoppleLog = 0;    // 1 with "noCorpseDopples ... log"

void UhcNoCorpseDoppleHook();
void UhcNoCorpseFogHook();
void UhcNoCorpseFogFlagsHook();

using IsAliveFn = bool(__thiscall*)(const char* unit);

// Called by the fog hook for a unit no longer in a player's view: nonzero hides it.
std::int32_t __stdcall UhcNoCorpseFogHidden(const char* unit) {
  const char* proto = Field<const char*>(unit, 0x5C);
  const char* game = *reinterpret_cast<char* const*>(kGameGlobal);
  const char* database = game == nullptr ? nullptr : Field<const char*>(game, 0x140);
  if (proto == nullptr || database == nullptr || !IsMarked(database, Field<std::int32_t>(proto, 0x04))) {
    return 0;
  }
  const auto isAlive = reinterpret_cast<IsAliveFn>(Field<const void*>(Field<const char*>(unit, 0x00), 0xA4));
  if (isAlive(unit)) {
    return 0;
  }
  if (g_fogLog && g_logged < kMaxLogLines) {
    const std::int32_t id = Field<std::int32_t>(unit, 0x10);
    bool seen = false;
    for (std::int32_t logged : g_fogLogged) {
      seen = seen || logged == id;
    }
    if (!seen) {
      g_fogLogged.push_back(id);
      ++g_logged;
      uhc::Log(L"noCorpseDopples: unit %d (%hs) is dead and out of view; not drawn under the fog", id,
               ProtoName(unit));
    }
  }
  return 1;
}

// Called by the fog flags hook for a dead unit: nonzero when its proto is of the marker type.
std::int32_t __stdcall UhcNoCorpseFogMarked(const char* proto) {
  const char* game = *reinterpret_cast<char* const*>(kGameGlobal);
  const char* database = game == nullptr ? nullptr : Field<const char*>(game, 0x140);
  if (proto == nullptr || database == nullptr) {
    return 0;
  }
  const std::int32_t protoId = Field<std::int32_t>(proto, 0x04);
  if (!IsMarked(database, protoId)) {
    return 0;
  }
  if (g_fogLog && g_logged < kMaxLogLines) {
    bool seen = false;
    for (std::int32_t logged : g_fogLoggedProtos) {
      seen = seen || logged == protoId;
    }
    if (!seen) {
      g_fogLoggedProtos.push_back(protoId);
      ++g_logged;
      const char* name = Field<const char*>(proto, 0x10);
      uhc::Log(L"noCorpseDopples: a dead %hs is not kept under the fog (first one; the next ones are not logged)",
               name == nullptr ? "?" : name);
    }
  }
  return 1;
}

// Called by the hook for every dopple it skips (only with "log"). `player` lost sight of `unit`.
void __stdcall UhcNoCorpseDoppleLog(const char* unit, std::int32_t player) {
  if (g_logged >= kMaxLogLines) {
    return;
  }
  ++g_logged;
  uhc::Log(L"noCorpseDopples: unit %d (%hs, hp %.1f) left player %d's view dead; no dopple",
           Field<std::int32_t>(unit, 0x10), ProtoName(unit), static_cast<double>(Field<float>(unit, 0x64)), player);
  if (g_logged == kMaxLogLines) {
    uhc::Log(L"noCorpseDopples: %u dopples logged; the next ones are skipped without a log line", kMaxLogLines);
  }
}
}

namespace uhc {

Outcome ApplyNoCorpseDopples(const Config& config) {
  const Config::Args* args = config.First("noCorpseDopples");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }

  std::string typeName = "AbstractNoCorpseDopple";
  bool typeGiven = false;
  bool log = false;
  bool fog = true;
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      log = true;
    } else if (_stricmp(arg.c_str(), "keepFog") == 0) {
      fog = false;
    } else if (_strnicmp(arg.c_str(), "expire=", 7) == 0) {
      const float seconds = static_cast<float>(std::atof(arg.c_str() + 7));
      if (!(seconds > 0.0f) || seconds > kMaxExpireSeconds) {
        Log(L"noCorpseDopples: %hs: expected seconds above 0 and at most %.0f; feature not applied", arg.c_str(),
            static_cast<double>(kMaxExpireSeconds));
        return Outcome::kFailed;
      }
      g_expireMs = static_cast<std::uint32_t>(seconds * 1000.0f);
    } else if (!typeGiven) {
      typeName = arg;
      typeGiven = true;
    } else {
      Log(L"noCorpseDopples: unexpected argument %hs (expected: [UnitType] [expire=<seconds>] [keepFog] [log]); feature not applied",
          arg.c_str());
      return Outcome::kFailed;
    }
  }

  if (!VerifyAll("noCorpseDopples", {&sites::kNoCorpseDoppleCreate, &sites::kNoCorpseDoppleGaiaCheck,
                                     &sites::kNoCorpseDoppleSkip, &sites::kNoCorpseDoppleAliveCall})) {
    return Outcome::kFailed;
  }
  if (g_expireMs != 0 && !VerifyAll("noCorpseDopples expire", {&sites::kDoppleUpdateCall, &sites::kDoppleInitProto})) {
    return Outcome::kFailed;
  }
  if (fog && !VerifyAll("noCorpseDopples fog", {&sites::kNoCorpseFogTest, &sites::kNoCorpseFogRules,
                                                 &sites::kNoCorpseFogFalse, &sites::kNoCorpseFogFlags,
                                                 &sites::kNoCorpseFogKeepNone})) {
    return Outcome::kFailed;
  }
  if (!RequestAbstractUnitType(typeName.c_str(), &g_uhcNoCorpseDoppleType)) {
    return Outcome::kFailed;
  }
  g_uhcNoCorpseDoppleLog = log ? 1 : 0;
  g_fogLog = log;
  // Replaces mov eax,[esp+2Ch] / mov ecx,[esp+54h] at 0x49534D; the hook re-executes them.
  if (!WriteJmp(sites::kNoCorpseDoppleCreate.va, reinterpret_cast<const void*>(&UhcNoCorpseDoppleHook), 8)) {
    return Outcome::kFailed;
  }
  if ((g_expireMs != 0 || fog) && !OnDatabaseLoad(&NewDatabase)) {
    return Outcome::kFailed;
  }
  if (g_expireMs != 0 && !WriteCall(sites::kDoppleUpdateCall.va, reinterpret_cast<const void*>(&DoppleUpdate))) {
    return Outcome::kFailed;
  }
  // Replaces cmp ecx,20h / jge 55F6DDh at 0x55F5B2; the hook continues after them (the jge never jumps).
  // Replaces cmp dword [edi+54h],8 / jbe at 0x486B51; the hook re-executes them.
  if (fog && (!WriteJmp(sites::kNoCorpseFogRules.va, reinterpret_cast<const void*>(&UhcNoCorpseFogHook), 9) ||
              !WriteJmp(sites::kNoCorpseFogFlags.va + 0x37, reinterpret_cast<const void*>(&UhcNoCorpseFogFlagsHook), 6))) {
    return Outcome::kFailed;
  }
  Log(L"noCorpseDopples: dead units of unittype %hs leave no dopple%ls in the fog of war%ls (every player needs the same line)",
      typeName.c_str(), fog ? L" and are not drawn" : L"", log ? L", every skipped dopple logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/dopple_hooks.asm

```asm
; Hook for noCorpseDopples. Entered through a jmp written over the stock code; leaves through an
; explicit jmp to a verified continuation (docs/engine-symbols.md, "Dopples").
.686
.model flat, c
option casemap :none

include common.inc

EXTERNDEF g_uhcNoCorpseDoppleType:SDWORD   ; marker unittype ID, set on each database load; -1 before
EXTERNDEF g_uhcNoCorpseDoppleLog:SDWORD    ; 1 with "noCorpseDopples ... log"

UhcNoCorpseDoppleLog PROTO STDCALL unit:DWORD, player:DWORD
UhcNoCorpseFogHidden PROTO STDCALL unit:DWORD
UhcNoCorpseFogMarked PROTO STDCALL protoPtr:DWORD

.data
protoIsType     dd 0044D7FAh    ; bool thiscall(proto, int unitTypeId): proto IDs and abstract types
doppleCreate    dd 00495355h    ; mov edx,[esi+10h] / push eax / ... / call 4DB3D0h (create the dopples)
noDopple        dd 00486A30h    ; the stock exit when no dopple is made: on to the next player
fogRules        dd 0055F5BBh    ; mov edi,1 / shl edi,cl / mov ebx,eax / ...: the fog rules
fogFalse        dd 0055F6DDh    ; pop edi / pop esi / xor al,al / pop ebx / ret 4
flagsFogTest    dd 00486B57h    ; mov ecx,[edi+50h] / mov dl,[ecx+1] / and edx,1 / ...
flagsDoppleTest dd 00486B6Ah    ; push 55h / ...: the DoppleOnlyWhenDead test
flagsKeepNone   dd 00486BF6h    ; mov byte ptr [esp+38h],0: not kept under the fog

.code

; Replaces 0x49534D..0x495354 (mov eax,[esp+2Ch] / mov ecx,[esp+54h]) in FUN_0048679A, the unit
; visibility update, where unit ESI has left the view of player EBX (EBP = 1 << EBX, EDI = that
; player) and has passed the stock dopple tests. The frame is the stock one: [esp+2Ch] is the new
; visibility mask and [esp+54h] the forced argument, both passed on to 0x4DB3D0. EAX, ECX, EDX
; and the flags are dead here and at 0x486A30. A unit whose proto is of the marker type and that
; is not alive skips the creation; any other unit, and gaia (for whom 0x4DB3D0 makes nothing),
; runs the stock code.
UhcNoCorpseDoppleHook PROC
    TRACE_ONCE "noCorpseDopples (0x49534D)"
    cmp g_uhcNoCorpseDoppleType, 0
    jl stock
    test ebx, ebx                   ; player 0 (gaia)
    je stock
    mov ecx, dword ptr [esi+5Ch]    ; proto
    test ecx, ecx
    je stock
    push g_uhcNoCorpseDoppleType
    call protoIsType
    test al, al
    je stock
    mov eax, dword ptr [esi]        ; unit vtable
    mov ecx, esi
    call dword ptr [eax+0A4h]       ; isAlive, called as the stock code does at 0x4868FA
    test al, al
    jne stock
    cmp g_uhcNoCorpseDoppleLog, 0
    je skip
    pushad
    push ebx
    push esi
    call UhcNoCorpseDoppleLog
    popad
skip:
    jmp noDopple
stock:
    mov eax, dword ptr [esp+2Ch]    ; stolen 0x49534D
    mov ecx, dword ptr [esp+54h]    ; stolen 0x495351
    jmp doppleCreate
UhcNoCorpseDoppleHook ENDP

; Replaces 0x55F5B2..0x55F5BA (cmp ecx,20h / jge 55F6DDh), the entry of the fog rules of
; FUN_0048A9EF (bool thiscall(unit, player), "visible or remembered under fog"). It is entered
; only from 0x48AA1C, when unit ESI is not in player ECX's view right now (ECX in 0..31, checked
; at 0x48AA00, so the stolen cmp/jge never jumps). EAX = the unit's visibility record [unit+B4h],
; EDX = 1 << player; the rules read EAX, ECX and ESI. A unit whose proto is of the marker type and
; that is not alive returns false at once, through the stock exit 0x55F6DD (pop edi/esi, al = 0,
; pop ebx, ret 4): the VisibleUnderFog, VisibleUnderFogIfGaia, VisibleUnderFogOnlyAfterSeen and
; Doppled rules do not keep it under the fog. Any other unit runs the stock rules.
UhcNoCorpseFogHook PROC
    TRACE_ONCE "noCorpseDopples fog (0x55F5B2)"
    cmp g_uhcNoCorpseDoppleType, 0
    jl fogStock
    push eax
    push ecx
    push edx
    push esi
    call UhcNoCorpseFogHidden       ; stdcall(unit): nonzero for a dead unit of the marker type
    test eax, eax
    pop edx
    pop ecx
    pop eax
    jne fogHidden
fogStock:
    jmp fogRules
fogHidden:
    jmp fogFalse
UhcNoCorpseFogHook ENDP

; Replaces 0x486B51..0x486B56 (cmp dword [edi+54h],8 / jbe 486B6Ah) in FUN_00486B1A, the
; visibility computation (thiscall(proto, ...), ret 38h; EDI = the proto). Its unit caller, the
; visibility update FUN_0048679A (return address 0x48691E), passes the stock isAlive result as
; argument 3, the byte [esp+38h] here, and the unit's "seen by" mask &[[unit+B4h]+B4h] as argument
; 8, [esp+4Ch] here. From here to 0x486BF6 the stock code turns argument 3 into "kept under the
; fog": 1 for VisibleUnderFog, a live gaia DoppleOnlyWhenDead unit or a gaia VisibleUnderFogIfGaia
; unit, else 0 (0x486BF6). Later each VisibleUnderFogOnlyAfterSeen test (0x486D59, 0x486DBC,
; 0x49329C) keeps the unit for a player whose bit is in that mask, and reads no mask when the
; argument is 0 (0x493345, 0x4933AC, 0x67DAB9), as for the dopples' caller 0x4A9D7F. For a dead
; unit whose proto is of the marker type the hook zeroes argument 8 and goes to 0x486BF6: the unit
; is kept by no flag and is seen only where a player sees it. Dopples and every other unit run the
; stock tests. EAX, ECX and EDX are kept.
UhcNoCorpseFogFlagsHook PROC
    TRACE_ONCE "noCorpseDopples fog flags (0x486B51)"
    cmp g_uhcNoCorpseDoppleType, 0
    jl flagsStock
    cmp dword ptr [esp+2Ch], 0048691Eh  ; called by the unit visibility update
    jne flagsStock
    cmp byte ptr [esp+38h], 0       ; alive
    jne flagsStock
    push eax
    push ecx
    push edx
    push edi
    call UhcNoCorpseFogMarked       ; stdcall(proto): nonzero for a proto of the marker type
    test eax, eax
    pop edx
    pop ecx
    pop eax
    je flagsStock
    mov dword ptr [esp+4Ch], 0      ; no "seen by" mask: VisibleUnderFogOnlyAfterSeen keeps nothing
    jmp flagsKeepNone               ; 0x486BF6: mov byte [esp+38h],0
flagsStock:
    cmp dword ptr [edi+54h], 8      ; stolen 0x486B51
    jbe flagsNoFog
    jmp flagsFogTest                ; 0x486B57: the VisibleUnderFog bit
flagsNoFog:
    jmp flagsDoppleTest             ; 0x486B6A: DoppleOnlyWhenDead
UhcNoCorpseFogFlagsHook ENDP

END
```

## steadyHitpointBars

Contract: [steadyHitpointBars](../porting-to-another-dll.md#steadyhitpointbars).

Besides the core helpers, it needs: [`unittypes.h`](helpers.md#extra-abstract-unit-types), [`worldref.h`](helpers.md#which-match-it-is).

Sites: `IsA` `0x44D7FA` (105 B), `BoneLocalPosition` `0x45F22D` (95 B), `SteadyBarBone` `0x45FAE2` (93 B), `SteadyBarFallback` `0x460633` (73 B).

### src/features/steadybars.cpp

```cpp
// steadyHitpointBars [UnitType ...] [log]: the floating HP bars stay still while the unit gallops,
// attacks or works, instead of following its animation.
//
// The unit visual update's bar chunk (0x45FAE2) asks 0x45F22D for the HITPOINTBAR tag of the unit's
// model, in model space, and takes it to the world with the unit's matrix (0x406BDB); the bar is
// queued there (0x45FB71). When the current animation has no such tag, the cold block 0x460633 puts
// the bar at the unit's position plus a height from data instead. The tag's position is not a pose
// of the model: each animation file carries its own sampled track of it (0x45F072 interpolates two
// keys at the visual's clock), so the bar follows the rider through a gallop, and it jumps to the
// other height whenever the unit switches to an animation without the tag. There is no rest position
// to read: an animation is chosen per state and variation, and its track is the only one the game
// keeps.
//
// So the key holds, per unit, what the tag did over the last 3 to 6 seconds of animations that have
// it: the highest height (where the bar is when the unit stands) and the middle of its sideways and
// forward range, and moves the bar toward that by at most 1.5 model units a second. While the
// animation has no tag, the bar stays at that held position instead of the fallback; a unit whose
// tag was never seen keeps the stock fallback. A building's or a static model's tag never moves, so
// its bar stays exactly where it was.
//
// Display only: the hook writes the model-space vector the stock code takes to the world, nothing
// else; the clock is the real one, which only this machine's drawing reads.
#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../unittypes.h"
#include "../worldref.h"

extern "C" void UhcSteadyBarHook();

namespace {

constexpr std::size_t kMaxTypes = 8;
constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world
constexpr DWORD kBucketMs = 3000;                  // the history is two buckets: 3 to 6 s of tag time
constexpr DWORD kStepMs = 100;                     // the most one call counts, for the clock and the rate
constexpr DWORD kForgetMs = 10000;                 // unseen longer: the unit's history is dropped
constexpr DWORD kPurgeMs = 5000;
constexpr float kRate = 1.5f;                      // model units per second

using ProtoIsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t typeId);
const auto kProtoIsType = reinterpret_cast<ProtoIsTypeFn>(0x0044D7FA);

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

// What the tag did in one bucket, in model space.
struct Range {
  float lo[3];
  float hi[3];
  void Reset(const float* v) {
    for (int i = 0; i < 3; ++i) {
      lo[i] = hi[i] = v[i];
    }
  }
  void Add(const float* v) {
    for (int i = 0; i < 3; ++i) {
      lo[i] = std::min(lo[i], v[i]);
      hi[i] = std::max(hi[i], v[i]);
    }
  }
};

struct Steady {
  std::int32_t id = -1;           // [unit+10h]: a reused pointer is another unit
  const char* proto = nullptr;    // [unit+5Ch] when `marked` was decided
  bool marked = false;
  bool held = false;              // the tag was seen: `out` is valid
  bool logged = false;
  DWORD seen = 0;                 // the last call, real time
  DWORD clock = 0;                // tag time: what the calls with the tag add up to, kStepMs at most each
  DWORD bucketStart = 0;          // on `clock`
  std::uint32_t calls = 0;
  std::uint32_t missing = 0;      // calls without the tag
  Range current{};
  Range previous{};
  float out[3] = {};              // what the bar uses
};

std::int32_t g_types[kMaxTypes] = {-1, -1, -1, -1, -1, -1, -1, -1};
std::size_t g_typeCount = 0;
bool g_log = false;
std::unordered_map<const char*, Steady> g_units;
uhc::WorldRef g_world;
DWORD g_lastPurge = 0;
std::set<std::string> g_loggedProtos;

bool Marked(const char* proto) {
  if (g_typeCount == 0) {
    return true;
  }
  if (proto == nullptr) {
    return false;
  }
  for (std::size_t i = 0; i < g_typeCount; ++i) {
    if (g_types[i] >= 0 && kProtoIsType(proto, g_types[i])) {
      return true;
    }
  }
  return false;
}

void Purge(DWORD now) {
  if (now - g_lastPurge < kPurgeMs) {
    return;
  }
  g_lastPurge = now;
  for (auto it = g_units.begin(); it != g_units.end();) {
    it = now - it->second.seen > kForgetMs ? g_units.erase(it) : std::next(it);
  }
}

void LogOnce(const char* unit, const Steady& s) {
  const char* proto = Field<const char*>(unit, 0x5C);
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  const std::string key = name == nullptr ? "?" : name;
  if (!g_loggedProtos.insert(key).second) {
    return;
  }
  uhc::Log(L"steadyHitpointBars: unit %d (%hs): the bar holds at height %.2f in model space; over 3 s the tag went "
           L"from %.2f to %.2f (sideways %.2f..%.2f, forward %.2f..%.2f), and %u of %u frames had no tag; logged once "
           L"per proto",
           s.id, key.c_str(), static_cast<double>(s.out[1]), static_cast<double>(s.previous.lo[1]),
           static_cast<double>(s.previous.hi[1]), static_cast<double>(s.previous.lo[0]),
           static_cast<double>(s.previous.hi[0]), static_cast<double>(s.previous.lo[2]),
           static_cast<double>(s.previous.hi[2]), s.missing, s.calls);
}

// The held position: the tag's highest height and the middle of its other two ranges, over both buckets.
void Target(const Steady& s, float* target) {
  for (int i = 0; i < 3; ++i) {
    const float lo = std::min(s.current.lo[i], s.previous.lo[i]);
    const float hi = std::max(s.current.hi[i], s.previous.hi[i]);
    target[i] = i == 1 ? hi : (lo + hi) * 0.5f;
  }
}

}  // namespace

// From the bar chunk (0x45FB24). `found`: the current animation has the HITPOINTBAR tag, and
// `local` holds it in model space. True: `local` holds the bar's position (the stock path takes it
// to the world); false: the stock fallback (no tag, and none seen yet for this unit).
extern "C" bool __stdcall UhcSteadyBarLocal(const char* unit, float* local, std::int32_t found) {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  const char* world = game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
  if (world != g_world) {  // a new game: no unit of the last one is drawn again
    g_units.clear();
    g_world = world;
  }
  const DWORD now = GetTickCount();
  Purge(now);

  const std::int32_t id = Field<std::int32_t>(unit, 0x10);
  const char* proto = Field<const char*>(unit, 0x5C);
  Steady& s = g_units[unit];
  if (s.id != id || s.proto != proto) {  // a new unit, or a transform in place: another model
    s = Steady{};
    s.id = id;
    s.proto = proto;
    s.marked = Marked(proto);
    s.seen = now;
  }
  if (!s.marked) {
    s.seen = now;
    return found != 0;
  }
  const DWORD step = std::min<DWORD>(now - s.seen, kStepMs);
  s.seen = now;
  ++s.calls;
  if (found == 0) {
    ++s.missing;
    if (!s.held) {
      return false;
    }
    std::copy(s.out, s.out + 3, local);
    return true;
  }
  if (!s.held) {
    s.held = true;
    s.clock = 0;
    s.bucketStart = 0;
    s.current.Reset(local);
    s.previous.Reset(local);
    std::copy(local, local + 3, s.out);
    return true;
  }

  s.clock += step;
  if (s.clock - s.bucketStart >= kBucketMs) {
    s.previous = s.current;
    s.current.Reset(local);
    s.bucketStart = s.clock;
    if (g_log && !s.logged) {
      s.logged = true;
      LogOnce(unit, s);
    }
  } else {
    s.current.Add(local);
  }

  float target[3];
  Target(s, target);
  const float most = kRate * static_cast<float>(step) / 1000.0f;
  for (int i = 0; i < 3; ++i) {
    const float d = target[i] - s.out[i];
    s.out[i] += d > most ? most : (d < -most ? -most : d);
  }
  std::copy(s.out, s.out + 3, local);
  return true;
}

namespace uhc {

Outcome ApplySteadyHitpointBars(const Config& config) {
  const Config::Args* args = config.First("steadyHitpointBars");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  std::vector<std::string> typeNames;
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else if (typeNames.size() == kMaxTypes) {
      Log(L"steadyHitpointBars: more than %u unit types (expected: [UnitType ...] [log]); feature not applied",
          static_cast<unsigned>(kMaxTypes));
      return Outcome::kFailed;
    } else {
      typeNames.push_back(arg);
    }
  }
  if (!VerifyAll("steadyHitpointBars", {&sites::kSteadyBarBone, &sites::kSteadyBarFallback, &sites::kBoneLocalPosition,
                                           &sites::kIsA})) {
    return Outcome::kFailed;
  }
  for (std::size_t i = 0; i < typeNames.size(); ++i) {
    if (!RequestAbstractUnitType(typeNames[i].c_str(), &g_types[i])) {
      return Outcome::kFailed;
    }
  }
  g_typeCount = typeNames.size();
  g_units.reserve(1024);
  // test al,al / jz 460633h at 0x45FB24 (8 bytes), inside the verified range 0x45FAE2..0x45FB3F
  if (!WriteJmp(0x0045FB24, reinterpret_cast<const void*>(&UhcSteadyBarHook), 8)) {
    return Outcome::kFailed;
  }
  std::string types;
  for (const std::string& name : typeNames) {
    types += (types.empty() ? "" : ", ") + name;
  }
  Log(L"steadyHitpointBars: floating HP bars hold their position (%hs)%ls (display only)",
      types.empty() ? "every unit" : types.c_str(), g_log ? L", log" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/steadybar_hooks.asm

```asm
; Hook for steadyHitpointBars. Entered through a jmp written over the stock code and left through
; an explicit jmp to a verified continuation (docs/how-it-works.md, "steadyHitpointBars").
;
; The floating bar chunk of the unit visual update (0x45FAE2..0x45FB6C): 0x45F22D(tag, 0, &v, 0, 0)
; returns AL = 1 when the current animation has the HITPOINTBAR tag, and then wrote its position in
; model space to v at [esp+2Ch]. Stock then tests AL (test al,al / jz 460633h at 0x45FB24, 8 bytes):
; with the tag it goes on at 0x45FB2C, which takes v to the world (0x406BDB) with the unit's matrix
; [esp+74h]; without it the cold block 0x460633 places the bar at the unit's position plus a height
; from data. The hook asks UhcSteadyBarLocal(unit, &v, AL): 1 = v holds the unit's steady position
; (go on at 0x45FB2C), 0 = no steady position, the stock fallback (0x460633). ESI = the unit.
; EAX, ECX, EDX and the flags are written before they are read on both paths (0x45FB2C: lea ecx /
; push ecx / lea edx; 0x460633: mov eax,[esp+48h] / mov ecx,[eax] / mov edx,[eax+4]); the helper
; keeps EBX, ESI, EDI and EBP, and the x87 stack is empty here and after it.
.686
.model flat, c
option casemap :none

include common.inc

UhcSteadyBarLocal PROTO STDCALL unit:DWORD, modelPos:DWORD, found:DWORD

.data
steadyBarNext     dd 0045FB2Ch  ; lea ecx,[esp+18h] / push ecx / lea edx,[esp+30h] / push edx / call 406BDBh
steadyBarFallback dd 00460633h  ; the stock position without the tag: the unit's position + a height

.code

UhcSteadyBarHook PROC
    TRACE_ONCE "steadyHitpointBars bar position (0x45FB24)"
    movzx eax, al                   ; 1: the tag was found and v holds it
    lea ecx, [esp+2Ch]              ; v: the tag's position in model space
    push eax
    push ecx
    push esi                        ; the unit
    call UhcSteadyBarLocal
    test al, al
    jz noSteady
    jmp steadyBarNext
noSteady:
    jmp steadyBarFallback
UhcSteadyBarHook ENDP

END
```

## inventoryBars

Contract: [inventoryBars](../porting-to-another-dll.md#inventorybars).

Besides the core helpers, it needs: [`floatingbars.h`](helpers.md#floating-bars), [`unittypes.h`](helpers.md#extra-abstract-unit-types).

Sites: `IsA` `0x44D7FA` (105 B), `IsATrue` `0x44F139` (5 B), `InventoryNoHpBar` `0x452EC5` (100 B), `ProtoFlag` `0x45EE02` (53 B), `VisualSize` `0x4605C1` (16 B), `SteadyBarFallback` `0x460633` (73 B).

### src/features/inventorybars.cpp

```cpp
// inventoryBars [UnitType] [always] [noSites] [trees] [other=RRGGBB] [log]: while Alt is held, a unit with a resource
// inventory shows a second floating bar under its HP bar: what it still holds, as a share of what it was created with,
// in the colour of the resource it holds most of (other=: the colour of a resource that is not gold, wood or food).
// Mines, bushes and carcasses, which have no HP bar, get one too unless noSites; trees only with trees. A proto with
// the UnlimitedSupply flag (a mill, a plantation) gets none: what it holds never runs out.
//
// Stock: holding Alt shows the HP bar of every unit whose proto has the HP bar flag (proto flag 5), with the profile
// option 57h on (FUN_00451F9D: the modifier query 0x473E37(2) into BL at 0x452EBD, read at 0x511D80). Each unit with
// resources has its own inventory at [[unit+B4h]+94h] (+4 a resource list), seeded at creation from its proto's
// resource object [proto+E0h] (+0 the InitialResource list): gathering takes from the inventory, and nothing on
// screen shows how much is left.
//
// The bar is queued right after the unit's HP bar, through the shared floating bar hooks (floatingbars.h), with the
// Alt state the bar chunk read, so it shows for the units whose HP bar shows then. Its kind (player ID 0x80494E00 |
// resource) moves its six vertices one bar height and a gap down the camera's up vector and gives them the resource's
// colour. Display only: reading the inventory changes nothing, and Alt is this machine's key. "always" shows the bars
// with every HP bar, Alt or not (for a test or a video).
#include <windows.h>

#include <bit>
#include <cstdint>
#include <cstdlib>
#include <set>
#include <string>

#include "../features.h"
#include "../floatingbars.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../unittypes.h"

namespace {

constexpr std::uint32_t kKind = 0x80494E00;  // 'IN', negative: no player has it; the low byte is the resource
// A resource list is 8 bytes: +0 an array of [kResourceCount] floats, entry r XORed with the dword at
// kEntryKeys + 4r; +4 their total, XORed with [kTotalKey] (ResList total recompute 0x58EF02).
constexpr std::uint32_t kTotalKey = 0x00C6DF10;
constexpr std::uint32_t kEntryKeys = 0x00C6DF14;
constexpr std::uint32_t kResourceCount = 0x00C6DF38;
constexpr std::int32_t kMaxResources = 64;
constexpr float kEpsilon = 1e-6f;  // the engine's "holds this resource" threshold (0xBA1388)
constexpr unsigned kMaxLogLines = 40;

using ProtoIsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t typeId);
const auto kProtoIsType = reinterpret_cast<ProtoIsTypeFn>(0x0044D7FA);
// FUN_0045EE02, thiscall(proto, bit): a proto flag. 24h is UnlimitedSupply (the gather tick skips the take, 0x4ED062):
// a mill, a plantation, a rice paddy never runs out, so a bar of what it holds says nothing.
using ProtoFlagFn = bool(__thiscall*)(const char* proto, std::int32_t bit);
const auto kProtoFlag = reinterpret_cast<ProtoFlagFn>(0x0045EE02);
constexpr std::int32_t kProtoFlagUnlimited = 0x24;

// ARGB per resource ID: 0 Gold, 1 Wood, 2 Food; any other (Fame, XP, a mod's own) the last one.
constexpr std::uint32_t kColours[] = {0xFFFFD23C, 0xFFB4783C, 0xFFE8503C};
std::uint32_t g_otherColour = 0xFF50B4FF;

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +3C0h the local player's ID

bool g_always = false;
bool g_trees = false;         // "trees": trees too, on the no-HP-bar path
std::int32_t g_treeType = -1;  // the built-in unittype Tree, set on each database load
bool g_log = false;
bool g_typeGiven = false;
std::int32_t g_type = -1;  // the UnitType's ID, set on each database load
std::string g_typeName;
std::set<std::int32_t> g_loggedProtos;
std::set<std::int32_t> g_sitesLogged;  // "log": protos whose bar position on the no-HP-bar path was logged
unsigned g_logLines = 0;

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

std::uint32_t Global(std::uint32_t va) {
  return *reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(va));
}

// Entry r of a resource list, decoded as ResList get 0x44EFFF does; 0 if the list has no array.
float Amount(const char* list, std::int32_t r) {
  const auto* entries = Field<const std::uint32_t*>(list, 0);
  if (entries == nullptr) {
    return 0.0f;
  }
  return std::bit_cast<float>(entries[r] ^ Global(kEntryKeys + 4u * static_cast<std::uint32_t>(r)));
}

float Total(const char* list) { return std::bit_cast<float>(Field<std::uint32_t>(list, 4) ^ Global(kTotalKey)); }

// Queues the inventory bar of a unit with resources, at the position of its HP bar.
void QueueInventoryBar(const char* unit, const float* position, bool altHeld) {
  const char* proto = Field<const char*>(unit, 0x5C);
  const char* block = Field<const char*>(unit, 0xB4);
  if (proto == nullptr || block == nullptr) {
    return;
  }
  const char* inventory = Field<const char*>(block, 0x94);
  const char* resources = Field<const char*>(proto, 0xE0);
  if (inventory == nullptr || resources == nullptr) {
    return;
  }
  if (g_typeGiven && (g_type < 0 || !kProtoIsType(proto, g_type))) {
    return;
  }
  if (kProtoFlag(proto, kProtoFlagUnlimited)) {
    if (g_log && g_logLines < kMaxLogLines && g_loggedProtos.insert(Field<std::int32_t>(proto, 0x04)).second) {
      ++g_logLines;
      const char* name = Field<const char*>(proto, 0x10);
      uhc::Log(L"inventoryBars: unit %d (%hs) has UnlimitedSupply: no bar; logged once per proto",
               Field<std::int32_t>(unit, 0x10), name == nullptr ? "?" : name);
    }
    return;
  }
  const std::int32_t count = static_cast<std::int32_t>(Global(kResourceCount));
  if (count <= 0 || count > kMaxResources) {
    return;
  }
  const float initial = Total(resources);
  if (!(initial > kEpsilon)) {
    return;
  }
  const char* held = inventory + 4;
  // The colour: the resource it holds most of; an empty inventory, the one it was created with most of.
  std::int32_t main = -1;
  float most = kEpsilon;
  for (const char* list : {held, resources}) {
    for (std::int32_t r = 0; r < count; ++r) {
      const float amount = Amount(list, r);
      if (amount > most) {
        most = amount;
        main = r;
      }
    }
    if (main >= 0) {
      break;
    }
  }
  if (main < 0) {
    return;
  }
  float fill = Total(held) / initial;
  fill = fill < 0.0f ? 0.0f : (fill > 1.0f ? 1.0f : fill);
  uhc::QueueFloatingBar(position, fill, kKind | static_cast<std::uint32_t>(main & 0xFF));
  if (g_log && g_logLines < kMaxLogLines && g_loggedProtos.insert(Field<std::int32_t>(proto, 0x04)).second) {
    ++g_logLines;
    const char* name = Field<const char*>(proto, 0x10);
    uhc::Log(L"inventoryBars: unit %d (%hs) holds %.1f of %.1f (resource %d most): bar %.0f %% at (%.1f, %.1f, %.1f)"
             L"%ls; logged once per proto",
             Field<std::int32_t>(unit, 0x10), name == nullptr ? "?" : name, static_cast<double>(Total(held)),
             static_cast<double>(initial), main, static_cast<double>(fill * 100.0f), static_cast<double>(position[0]),
             static_cast<double>(position[1]), static_cast<double>(position[2]), altHeld ? L", Alt held" : L"");
  }
}

// After a unit's HP bar was queued (floatingbars.h).
void BarQueued(const char* unit, const float* position, bool constructing, bool altHeld) {
  if (!constructing && (altHeld || g_always)) {
    QueueInventoryBar(unit, position, altHeld);
  }
}

// The six vertices of an inventory bar: one bar height and a gap below the HP bar, in the resource's colour.
void BarVertices(const uhc::FloatingBarRecord& record, uhc::FloatingBarVertex* vertices, const char* camera) {
  const std::uint32_t resource = static_cast<std::uint32_t>(record.player) & 0xFFu;
  const std::uint32_t colour = resource < sizeof(kColours) / sizeof(kColours[0]) ? kColours[resource] : g_otherColour;
  // The quad's half height is scale / 16 along the camera's up vector A (0x45C4AF): the bar is scale / 8 high.
  const float drop = record.scale * 0.17f;
  const float* up = reinterpret_cast<const float*>(camera + 0x1C);
  for (int k = 0; k < 6; ++k) {
    for (int axis = 0; axis < 3; ++axis) {
      vertices[k].position[axis] -= drop * up[axis];
    }
    vertices[k].colour = colour;
  }
}

void ResetForDataLoad(char*) {
  g_loggedProtos.clear();
  g_sitesLogged.clear();
  g_logLines = 0;
}

// FUN_004605C1, thiscall(unit, vec3* out): the size of the unit's visual (its bounding box), into out.
using VisualSizeFn = const float*(__thiscall*)(const char* unit, float* out);
const auto kVisualSize = reinterpret_cast<VisualSizeFn>(0x004605C1);

}  // namespace

extern "C" {

void UhcInventoryNoHpBarHook();  // hooks/inventorybars_hooks.asm
void UhcInventoryCorpseHook();
std::int32_t g_uhcInventorySites = 1;   // 0 with "noSites"
std::int32_t g_uhcInventoryAlways = 0;  // 1 with "always"

// From the hook at 0x452F1B, for a unit with no HP bar (a mine, a tree, a bush) while Alt is held, or always: its
// bar goes where the bar chunk's fallback (0x460633) would put an HP bar, the unit's position raised by its visual's
// height plus [[unit+B4h]+24h], times its scale [unit+A8h], plus 1.
void __stdcall UhcInventoryNoHpBar(const char* unit, const float* position, std::int32_t altHeld) {
  if (unit == nullptr || position == nullptr || Field<const char*>(unit, 0xB4) == nullptr) {
    return;
  }
  // Only what the local player ([game+3C0h]) sees now: the visual update also runs for units drawn under the black
  // map and the fog, whose HP bar stock never shows. [[unit+B4h]+ACh] is the mask of the players that see the unit
  // (0x486A60).
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  const std::int32_t local = game == nullptr ? -1 : Field<std::int32_t>(game, 0x3C0);
  if (local < 0 || local >= 32 || (Field<std::uint32_t>(Field<const char*>(unit, 0xB4), 0xAC) & (1u << local)) == 0) {
    return;
  }
  // Most of these units (projectiles, revealers, corpses of soldiers) have no resources: nothing else is read for them.
  const char* proto = Field<const char*>(unit, 0x5C);
  if (proto == nullptr || Field<const char*>(proto, 0xE0) == nullptr ||
      Field<const char*>(Field<const char*>(unit, 0xB4), 0x94) == nullptr) {
    return;
  }
  if (!g_trees && g_treeType >= 0 && kProtoIsType(proto, g_treeType)) {
    return;
  }
  float size[3] = {0.0f, 0.0f, 0.0f};
  const float* box = kVisualSize(unit, size);
  const float height = box == nullptr ? 0.0f : box[1];
  // The fallback's base [[esp+48h]] keeps the height 0 for such a unit (seen in game: a mine at y 0.0 on ground at
  // about 1.3); its own position [unit+14h] has the ground's height.
  const float* ground = reinterpret_cast<const float*>(unit + 0x14);
  float bar[3] = {position[0], ground[1] > position[1] ? ground[1] : position[1], position[2]};
  // 1 m higher than the fallback's + 1: a low model (a mine's rocks, a corpse) would hide a bar on its top.
  bar[1] += (height + Field<float>(Field<const char*>(unit, 0xB4), 0x24)) * Field<float>(unit, 0xA8) + 2.0f;
  if (g_log && g_logLines < kMaxLogLines && g_sitesLogged.insert(Field<std::int32_t>(proto, 0x04)).second) {
    ++g_logLines;
    uhc::Log(L"inventoryBars: unit %d with no HP bar at (%.1f, %.1f, %.1f): bar at height %.2f (visual %.2f, offset "
             L"%.2f, scale %.2f)",
             Field<std::int32_t>(unit, 0x10), static_cast<double>(position[0]), static_cast<double>(position[1]),
             static_cast<double>(position[2]), static_cast<double>(bar[1]), static_cast<double>(height),
             static_cast<double>(Field<float>(Field<const char*>(unit, 0xB4), 0x24)),
             static_cast<double>(Field<float>(unit, 0xA8)));
  }
  QueueInventoryBar(unit, bar, altHeld != 0);
}

}  // extern "C"

namespace uhc {

Outcome ApplyInventoryBars(const Config& config) {
  const Config::Args* args = config.First("inventoryBars");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else if (_stricmp(arg.c_str(), "always") == 0) {
      g_always = true;
      g_uhcInventoryAlways = 1;
    } else if (_stricmp(arg.c_str(), "noSites") == 0) {
      g_uhcInventorySites = 0;
    } else if (_stricmp(arg.c_str(), "trees") == 0) {
      g_trees = true;
    } else if (_strnicmp(arg.c_str(), "other=", 6) == 0) {
      char* end = nullptr;
      const unsigned long rgb = std::strtoul(arg.c_str() + 6, &end, 16);
      if (arg.size() != 12 || end != arg.c_str() + 12) {
        Log(L"inventoryBars: %hs: expected other=RRGGBB (hex); feature not applied", arg.c_str());
        return Outcome::kFailed;
      }
      g_otherColour = 0xFF000000u | static_cast<std::uint32_t>(rgb);
    } else if (!g_typeGiven) {
      g_typeGiven = true;
      g_typeName = arg;
    } else {
      Log(L"inventoryBars: unexpected argument %hs (expected: [UnitType] [always] [noSites] [trees] [other=RRGGBB] [log]); "
          L"feature not applied",
          arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll("inventoryBars", {&sites::kIsA, &sites::kIsATrue, &sites::kInventoryNoHpBar,
                                   &sites::kSteadyBarFallback, &sites::kVisualSize, &sites::kProtoFlag}) ||
      !OnDatabaseLoad(&ResetForDataLoad) || (g_typeGiven && !RequestAbstractUnitType(g_typeName.c_str(), &g_type)) ||
      !RequestAbstractUnitType("Tree", &g_treeType) ||
      !AddFloatingBarQueued(&BarQueued, "inventoryBars") || !AddFloatingBarKind(kKind, &BarVertices, "inventoryBars")) {
    return Outcome::kFailed;
  }
  // test al,al / jne 45F78Bh (8 B) at 0x452F1B: the HP bar flag test of the unit visual update; test al,al / je
  // 452F23h / push 5 / mov ecx,esi (8 B) at 0x452ED4: its test of a live unit, which a corpse fails.
  if (g_uhcInventorySites != 0 &&
      (!WriteJmp(0x00452F1B, reinterpret_cast<const void*>(&UhcInventoryNoHpBarHook), 8) ||
       !WriteJmp(0x00452ED4, reinterpret_cast<const void*>(&UhcInventoryCorpseHook), 8))) {
    return Outcome::kFailed;
  }
  Log(L"inventoryBars: units%hs%hs with resources show what they hold under their HP bar %ls%ls (display only)",
      g_typeGiven ? " of unittype " : "", g_typeGiven ? g_typeName.c_str() : "",
      g_always ? L"whenever it shows (always)" : L"while Alt is held",
      g_uhcInventorySites == 0 ? L""
      : g_trees                ? L"; units with no HP bar (mines, bushes, trees) too"
                               : L"; units with no HP bar but trees (mines, bushes) too");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/inventorybars_hooks.asm

```asm
; The hook of inventoryBars for units with no HP bar (features/inventorybars.cpp), entered through a jmp written over
; the stock code and left through an explicit jmp to one of its two stock targets (docs/how-it-works.md,
; "inventoryBars").
.686
.model flat, c
option casemap :none

include common.inc

UhcInventoryNoHpBar PROTO STDCALL :DWORD, :DWORD, :DWORD

EXTERNDEF g_uhcInventorySites:DWORD     ; 1 with the bars on units with no HP bar
EXTERNDEF g_uhcInventoryAlways:DWORD    ; 1 with "always"

.data
hpBarChecks     dd 0045F78Bh    ; cmp byte [esp+16h],0: the unit has the HP bar flag; the bar's conditions
noHpBar         dd 00452F23h    ; mov eax,[esi+0B4h]: no HP bar for this unit
flagTest        dd 00452EDCh    ; sub esp,4: the inlined test of proto flag 5

.code

; Replaces test al,al / jne 45F78Bh (8 bytes) at 0x452F1B in FUN_00451F9D, the unit visual update: AL = proto flag 5
; (the HP bar flag) of unit ESI, BL = the Alt state (0x452EBD). A unit with the flag goes on to the stock bar
; conditions. A unit without it (a mine, a tree, a bush) while Alt is held, or always with "always", is given to
; UhcInventoryNoHpBar with [esp+48h], the pointer to its position that the bar chunk's fallback (0x460633) reads in
; this same frame. Both targets write EAX, ECX, EDX and the flags before they read them (0x45F78B cmp, 0x452F23 mov /
; fld / fcomp).
UhcInventoryNoHpBarHook PROC
    TRACE_ONCE "inventoryBars no HP bar (0x452F1B)"
    test al, al
    jne hasFlag
    cmp g_uhcInventorySites, 0
    je done
    test bl, bl
    jne queue
    cmp g_uhcInventoryAlways, 0
    je done
queue:
    pushad
    movzx eax, bl
    push eax                        ; Alt held
    push dword ptr [esp+24h+48h]    ; the position pointer
    push esi                        ; unit
    call UhcInventoryNoHpBar
    popad
done:
    jmp noHpBar
hasFlag:
    jmp hpBarChecks
UhcInventoryNoHpBarHook ENDP

; Replaces test al,al / je 452F23h / push 5 / mov ecx,esi (8 bytes) at 0x452ED4, right after the unit's vtable +A4h
; test (0x452ECF; false for a corpse, which stock never gives an HP bar): AL = its result, BL = Alt, ESI = the unit.
; A unit that passes goes on with the re-executed push 5 / mov ecx,esi at 0x452EDC (the inlined test of proto flag 5,
; then the hook above). One that fails (a hunted animal's corpse that settlers gather) is given to
; UhcInventoryNoHpBar like a unit with no HP bar, then goes to the stock target 0x452F23.
UhcInventoryCorpseHook PROC
    TRACE_ONCE "inventoryBars corpse (0x452ED4)"
    test al, al
    je corpse
    push 5                          ; stolen 0x452ED8
    mov ecx, esi                    ; stolen 0x452EDA
    jmp flagTest
corpse:
    cmp g_uhcInventorySites, 0
    je skip
    test bl, bl
    jne queue
    cmp g_uhcInventoryAlways, 0
    je skip
queue:
    pushad
    movzx eax, bl
    push eax                        ; Alt held
    push dword ptr [esp+24h+48h]    ; the position pointer
    push esi                        ; unit
    call UhcInventoryNoHpBar
    popad
skip:
    jmp noHpBar
UhcInventoryCorpseHook ENDP

END
```

## multiplierDecimals

Contract: [multiplierDecimals](../porting-to-another-dll.md#multiplierdecimals).

Sites: `BStringFree` `0x4010CA` (31 B), `BStringSet` `0x40196F` (36 B), `BStringFromWide` `0x401A12` (40 B), `BStringLoadId` `0x447719` (19 B), `MultiplierTipStat` `0x4D7FB6` (10 B), `MultiplierTipMin` `0x699E95` (10 B), `MultiplierFormat` `0xBA2060` (22 B).

### src/features/multiplierdecimals.cpp

```cpp
// multiplierDecimals: the decimals of the bonus multipliers in the attack rows of both selection panels.
//
//   multiplierDecimals [N]   (N 0..3, default 2)
//
// A multiplier that is not whole is written with the wide format ", %.1fx %s" at 0xBA2060 (.rdata) by the stat panel
// fill (0x4D7F7D) and by the minimized block's attack rows (0x699E1F), so a DamageBonus of 1.25 shows as "1.3x" and
// 0.75 as "0.8x". The key writes N over the format's digit (0xBA2068): "1.25x" with N = 2. Whole multipliers keep
// their own format ", %dx %s" (0xC364A8): "2x".
// Each multiplier's rollover line is string 42229, "%1.1fX Bonus Damage against %2s (%3s)" in the English table,
// loaded at 0x4D7FBB (fill) and 0x699E9A (minimized block) through 0x447719; those two calls go to a loader that
// gives the string's "%1.1f" the same N, so the help text says "1.25X" as the row does. A table whose string has
// no "%1.1f" is left as it is.
// The other "%.1fx" of the exe (0xBF1AD0: "Bonus Damage: %s" in the special attacks' and abilities' rollovers,
// 0x69BC28 and 0x6EEC97) is not changed.
// Beside another DLL that already wrote the same digit, the key logs it and writes nothing there.
#include <cstdint>
#include <cstring>
#include <string>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"

namespace {

struct BString {
  wchar_t* text;
};

using BStringLoadIdFn = BString*(__thiscall*)(BString* self, std::int32_t id);
using BStringFromWideFn = BString*(__thiscall*)(BString* self, const wchar_t* text);
using BStringSetFn = void(__thiscall*)(BString* self, const BString* source);
using BStringFreeFn = void(__thiscall*)(BString* self);
const auto kBStringLoadId = reinterpret_cast<BStringLoadIdFn>(0x00447719);
const auto kBStringFromWide = reinterpret_cast<BStringFromWideFn>(0x00401A12);
const auto kBStringSet = reinterpret_cast<BStringSetFn>(0x0040196F);
const auto kBStringFree = reinterpret_cast<BStringFreeFn>(0x004010CA);

constexpr std::uint32_t kDigitOffset = 8;  // the '1' of ", %.1fx %s" (UTF-16)
wchar_t g_digit = L'2';
bool g_tipLogged = false;

// The redirected calls are thiscall (ECX = the BString, the string ID on the stack, popped by the callee); __fastcall
// with an unused EDX has the same frame.
BString* __fastcall LoadMultiplierTip(BString* self, void* /*edx*/, std::int32_t id) {
  BString* result = kBStringLoadId(self, id);
  if (self == nullptr || self->text == nullptr) {
    return result;
  }
  std::wstring text = self->text;
  const size_t at = text.find(L"%1.1f");
  if (at == std::wstring::npos || text[at + 3] == g_digit) {
    return result;
  }
  text[at + 3] = g_digit;
  BString copy{nullptr};
  kBStringFromWide(&copy, text.c_str());
  kBStringSet(self, &copy);
  kBStringFree(&copy);
  if (!g_tipLogged) {
    g_tipLogged = true;
    uhc::Log(L"multiplierDecimals: rollover string %d written with %%1.%lcf", id, g_digit);
  }
  return result;
}

}  // namespace

namespace uhc {

Outcome ApplyMultiplierDecimals(const Config& config) {
  const Config::Args* args = config.First("multiplierDecimals");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  int decimals = 2;
  if (args->size() > 1 || (args->size() == 1 && ((*args)[0].size() != 1 || (*args)[0][0] < '0' ||
                                                  (*args)[0][0] > '3'))) {
    Log(L"multiplierDecimals: expected at most one argument, the decimals 0..3; feature not applied");
    return Outcome::kFailed;
  }
  if (args->size() == 1) {
    decimals = (*args)[0][0] - '0';
  }
  g_digit = static_cast<wchar_t>(L'0' + decimals);
  // The format: stock, or already this digit (another DLL wrote it); anything else is someone else's format.
  const Site& format = sites::kMultiplierFormat;
  const auto* live = reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(format.va));
  bool othersMatch = true;
  for (std::uint32_t i = 0; i < format.size; ++i) {
    if (i != kDigitOffset && live[i] != format.bytes[i]) {
      othersMatch = false;
    }
  }
  const wchar_t liveDigit = static_cast<wchar_t>(live[kDigitOffset] | (live[kDigitOffset + 1] << 8));
  bool wrote = false;
  if (othersMatch && liveDigit == g_digit) {
    Log(L"multiplierDecimals: the multiplier format at 0x%08X already has %d decimals; not written", format.va,
        decimals);
  } else if (Matches(format)) {
    const std::uint8_t digit[2] = {static_cast<std::uint8_t>(g_digit), 0};
    if (!WriteBytes(format.va + kDigitOffset, digit, sizeof(digit))) {
      return Outcome::kFailed;
    }
    wrote = true;
  } else {
    Log(L"multiplierDecimals: site %hs at 0x%08X does not hold the stock bytes (nor %d decimals); feature not "
        L"applied",
        format.name, format.va, decimals);
    return Outcome::kFailed;
  }
  // The rollover lines: only while both calls and the loader are stock; otherwise they keep their own text.
  const bool tips = Matches(sites::kMultiplierTipStat) && Matches(sites::kMultiplierTipMin) &&
                    Matches(sites::kBStringLoadId) && Matches(sites::kBStringFromWide) &&
                    Matches(sites::kBStringSet) && Matches(sites::kBStringFree);
  if (tips && (!WriteCall(sites::kMultiplierTipStat.va + 5, reinterpret_cast<const void*>(&LoadMultiplierTip)) ||
               !WriteCall(sites::kMultiplierTipMin.va + 5, reinterpret_cast<const void*>(&LoadMultiplierTip)))) {
    return Outcome::kFailed;
  }
  Log(L"multiplierDecimals: bonus multipliers with %d decimals (%ls)%ls", decimals,
      wrote ? L"format written" : L"format as another DLL left it",
      tips ? L", their rollover lines too" : L"; the rollover calls are not stock, their lines left as they are");
  return Outcome::kApplied;
}

}  // namespace uhc
```

## attackTypeIcons

Contract: [attackTypeIcons](../porting-to-another-dll.md#attacktypeicons).

Besides the core helpers, it needs: [`unittypes.h`](helpers.md#extra-abstract-unit-types).

Sites: `BStringFormat` `0x444EFB` (20 B), `TypeIconStatFound` `0x4D7F44` (9 B), `TypeIconMinChain` `0x699D31` (7 B), `TypeIconMinFound` `0x699DE6` (9 B), `TypeIconStatChain` `0x69B909` (7 B).

### src/features/attacktypeicons.cpp

```cpp
// attackTypeIcons: a bonus multiplier against an abstract type the panels have no icon for shows in the attack rows.
//
//   attackTypeIcons <UnitType> <StringID> <IconPath> [<UnitType> <StringID> <IconPath> ...]
//
// The attack rows list a DamageBonus only when its type is one of the stock chain's types with an icon (the stat
// panel fill 0x4D7E86.. and its cold part, the minimized block 0x699A95..); any other type is skipped, so an
// Escopetero's "1.5x against AbstractRangedCavalry" is not shown at all. With the key, a listed type gets its row
// part as the stock types do: ", 1.50x <icon>" with the icon at IconPath (a texture path, as ui\ingame\stat_icon_cavalry),
// and the rollover line "1.50X Bonus Damage against <StringID's text> (<icon>)".
// Hooks (hooks/attacktypeicons_hooks.asm) at the chain's test of type +11h, after every stock type but +11h and +54h:
// 0x69B909 (fill, icons "(16)") and 0x699D31 (minimized block, "(10)"). A listed type there writes the icon into the
// row's icon BString through the BString format 0x444EFB and joins the stock path with its string ID (0x4D7F44,
// 0x699DE6); any other type re-executes the test and goes on.
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../unittypes.h"

extern "C" {
void UhcTypeIconStatHook();  // hooks/attacktypeicons_hooks.asm
void UhcTypeIconMinHook();
}

namespace {

struct BString {
  wchar_t* text;
};

using BStringFormatFn = void(__cdecl*)(BString* out, const wchar_t* format, ...);
const auto kBStringFormat = reinterpret_cast<BStringFormatFn>(0x00444EFB);

struct TypeIcon {
  std::string name;
  std::int32_t stringId = -1;
  std::wstring path;
  std::int32_t id = -1;  // the unittype ID, set on each database load (unittypes.h)
};

std::vector<TypeIcon>* g_icons = nullptr;  // never freed: read by the hooks until the process ends
bool g_logged = false;

}  // namespace

extern "C" {

// From the hooks: the icon of `type` into `out` at `size` and its string ID, or -1 for a type the key does not list.
std::int32_t __stdcall UhcAttackTypeIcon(std::int32_t type, BString* out, std::int32_t size) {
  if (g_icons == nullptr || out == nullptr) {
    return -1;
  }
  for (const TypeIcon& icon : *g_icons) {
    if (icon.id >= 0 && icon.id == type) {
      kBStringFormat(out, L"<icon=\"(%d)(%s)\">", size, icon.path.c_str());
      if (!g_logged) {
        g_logged = true;
        uhc::Log(L"attackTypeIcons: first multiplier against %hs shown", icon.name.c_str());
      }
      return icon.stringId;
    }
  }
  return -1;
}

}  // extern "C"

namespace uhc {

Outcome ApplyAttackTypeIcons(const Config& config) {
  const Config::Args* args = config.First("attackTypeIcons");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  if (args->empty() || args->size() % 3 != 0) {
    Log(L"attackTypeIcons: expected triples <UnitType> <StringID> <IconPath>, got %zu values; feature not applied",
        args->size());
    return Outcome::kFailed;
  }
  auto* icons = new std::vector<TypeIcon>();
  for (size_t i = 0; i + 2 < args->size(); i += 3) {
    char* end = nullptr;
    const long id = std::strtol((*args)[i + 1].c_str(), &end, 10);
    if (end == (*args)[i + 1].c_str() || *end != '\0' || id < 0) {
      Log(L"attackTypeIcons: %hs: string ID %hs is not a number; feature not applied", (*args)[i].c_str(),
          (*args)[i + 1].c_str());
      delete icons;
      return Outcome::kFailed;
    }
    const std::string& path = (*args)[i + 2];
    icons->push_back({(*args)[i], static_cast<std::int32_t>(id), std::wstring(path.begin(), path.end())});
  }
  if (!VerifyAll("attackTypeIcons", {&sites::kTypeIconStatChain, &sites::kTypeIconStatFound, &sites::kTypeIconMinChain,
                                     &sites::kTypeIconMinFound, &sites::kBStringFormat})) {
    delete icons;
    return Outcome::kFailed;
  }
  for (TypeIcon& icon : *icons) {
    if (!RequestAbstractUnitType(icon.name.c_str(), &icon.id)) {
      delete icons;
      return Outcome::kFailed;
    }
  }
  g_icons = icons;  // the vector does not move again: the IDs above are written into it on each database load
  if (!WriteJmp(sites::kTypeIconStatChain.va, reinterpret_cast<const void*>(&UhcTypeIconStatHook), 5) ||
      !WriteJmp(sites::kTypeIconMinChain.va, reinterpret_cast<const void*>(&UhcTypeIconMinHook), 5)) {
    return Outcome::kFailed;
  }
  Log(L"attackTypeIcons: %zu unit types get an icon in the attack rows' bonus multipliers", icons->size());
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/attacktypeicons_hooks.asm

```asm
; attackTypeIcons (features/attacktypeicons.cpp): the bonus multipliers' type chain of the two selection panels.
; Entered through a jmp written over lea edx,[eax+11h] / cmp esi,edx; leaves through an explicit jmp to the stock
; jne that follows (an unlisted type, the two instructions re-executed) or to the stock path of a type with an icon.
.686
.model flat, c
option casemap :none

include common.inc

UhcAttackTypeIcon PROTO STDCALL unitType:DWORD, iconText:DWORD, iconSize:DWORD

.data
typeIconId      dd -1           ; the listed type's string ID, or -1
statFound       dd 004D7F44h    ; lea ecx,[esp+40h] / call 447719h: the fill's path of a type with an icon
statNext        dd 0069B90Eh    ; jne 69B939h: the fill's next type test
minFound        dd 00699DE6h    ; lea ecx,[esp+44h] / call 447719h: the minimized block's path
minNext         dd 00699D36h    ; jne 699D65h: the minimized block's next type test

.code

; Replaces 0x69B909..0x69B90D in the stat panel fill's cold part. ESI = the bonus's unittype, EAX = the proto count
; [db+19B0h], ECX = the game; the row's icon BString is [esp+28h] (a stock branch pushes the texture, then formats
; into [esp+2Ch]). A listed type: the icon goes there, its string ID is pushed and the stock path joined, as the
; stock branches do (they leave EAX, ECX and EDX dead there). Otherwise every register is as it was and the test is
; re-executed.
UhcTypeIconStatHook PROC
    TRACE_ONCE "attackTypeIcons stat panel (0x69B909)"
    pushad
    push 16
    lea edx, [esp+4+20h+28h]            ; the icon BString, past pushad and the push above
    push edx
    push esi
    call UhcAttackTypeIcon
    mov typeIconId, eax
    popad
    cmp typeIconId, -1
    je statStock
    push typeIconId
    jmp statFound
statStock:
    lea edx, [eax+11h]
    cmp esi, edx
    jmp statNext
UhcTypeIconStatHook ENDP

; Replaces 0x699D31..0x699D35 in the minimized block's attack rows: the same registers; the icon BString is
; [esp+24h] (a stock branch pushes the texture, then formats into [esp+28h]).
UhcTypeIconMinHook PROC
    TRACE_ONCE "attackTypeIcons minimized panel (0x699D31)"
    pushad
    push 10
    lea edx, [esp+4+20h+24h]
    push edx
    push esi
    call UhcAttackTypeIcon
    mov typeIconId, eax
    popad
    cmp typeIconId, -1
    je minStock
    push typeIconId
    jmp minFound
minStock:
    lea edx, [eax+11h]
    cmp esi, edx
    jmp minNext
UhcTypeIconMinHook ENDP

END
```

## minUIStats

Contract: [minUIStats](../porting-to-another-dll.md#minuistats).

Besides the core helpers, it needs: [`datarefs.h`](helpers.md#data-refs), [`progresspie.h`](helpers.md#progress-pie), [`unitinfo.h`](helpers.md#unit-info-for-the-panels), [`unitpanel.h`](helpers.md#unit-panel-row-the-minimized-interface), [`unittypes.h`](helpers.md#extra-abstract-unit-types).

Sites: `BStringFree` `0x4010CA` (31 B), `BStringSet` `0x40196F` (36 B), `BStringFromWide` `0x401A12` (40 B), `GadgetLookup` `0x40423C` (16 B), `GadgetLookupAny` `0x404296` (49 B), `GadgetRelease` `0x40431B` (44 B), `BStringAssign` `0x443BB8` (15 B), `GadgetShow` `0x447F7B` (70 B), `GadgetHide` `0x448F13` (57 B), `GadgetMove` `0x44B7D0` (47 B), `IsA` `0x44D7FA` (105 B), `ResListGet` `0x44EFFF` (61 B), `ProtoFlag` `0x45EE02` (53 B), `HoldsResource` `0x45EE8B` (20 B), `MaxHitpointsGetter` `0x480408` (38 B), `LosGetterHead` `0x48206D` (52 B), `UnitActionOfType` `0x485CAC` (16 B), `RateLookupHead` `0x487C45` (16 B), `AttackListFill` `0x487EEE` (24 B), `RegenPlayerHead` `0x4905E1` (16 B), `RegenRateRead` `0x4907FF` (31 B), `UnitCarryCapacity` `0x494503` (16 B), `ActionRangeEntry` `0x4946D6` (55 B), `MaxContained` `0x49EB5A` (17 B), `AutoGatherRateEntry` `0x49EBE4` (8 B), `GadgetRef` `0x4C519C` (27 B), `StackLayoutCall` `0x4C7DB3` (14 B), `MinBlockChoice` `0x4C8276` (11 B), `StackLayout` `0x4C8F49` (675 B), `StackFillReset` `0x4C9458` (42 B), `StackFillCurrent` `0x4C9587` (65 B), `StackFillAppend` `0x4C979A` (27 B), `StatFillHead` `0x4D70ED` (24 B), `StatFillMinGate` `0x4D721B` (76 B), `StatFillRowCap` `0x4D7944` (28 B), `AttackRowName` `0x4D7A2E` (116 B), `AttackRowDamage` `0x4D7AC8` (273 B), `AttackRowTypeIcon` `0x4D7BD9` (126 B), `AttackRowRange` `0x4D7D2A` (120 B), `AttackRowSiege` `0x4D8265` (79 B), `MainResource` `0x4DBEC1` (16 B), `HeldAmount` `0x4E5979` (20 B), `BStringFromId` `0x58EA52` (25 B), `GadgetSetBackground` `0x593B58` (60 B), `PowerUnitActionStore` `0x5F22CA` (54 B), `ActionRawName` `0x5F8FC3` (24 B), `ResourceNameId` `0x60782A` (34 B), `GadgetSetTexture` `0x638823` (16 B), `DrawableSetPath` `0x6388D6` (54 B), `MinResistsUnitGate` `0x698BE2` (26 B), `MinResistsArmorTest` `0x698BFC` (26 B), `AttackRowCold` `0x69B617` (128 B), `AttackRowModifier` `0x69FDDC` (28 B), `AttackRowTyped` `0x69FE1F` (25 B), `AbilityAvailableTest` `0x6EE68C` (118 B), `CurrentUnitRef` `0x6F49B1` (65 B), `ResourceIconText` `0x706EFB` (16 B), `BuildPointsAdd` `0x7ADE95` (16 B), `BuildPointsAddCall` `0x9C4BE3` (30 B), `BuilderFactor` `0x9C4C0C` (26 B), `BuildTickRateHead` `0x9D3D6B` (16 B), `BuildTickScale` `0x9D3D80` (71 B), `BuildTickAdd` `0x9D3DE9` (12 B), `GadgetByName` `0xAB7C2F` (38 B), `PowerUnitActionVtable` `0xB855F4` (4 B).

### src/features/minuistats.cpp

```cpp
// minUIStats: the minimized in-game interface shows what the normal one shows, and more, in rows a data file lists.
//
//   minUIStats [file]      (default minuirows.xml in the build's data folder; without it, the rows below)
//
// The minimized selection panel (uiunitselectionmin.xml) gets top-level formatText gadgets the DLL fills:
// - <row gadget="..." item="speed" label="Speed: " types="Unit"/>: one catalog item (kItems) per gadget;
// - <bigPanelRows gadget="unitselectionpanel-uhcRow%d" first="3" skip="auto,speed"/>: the rows the normal
//   interface's stat panel shows (FUN_004D70ED), mirrored: the fill runs for these gadgets and its rows are kept
//   in order, less the ones the minimized panel already shows ("auto") and the kinds `skip` names.
//   With stockRows="take" the original attack rows (StackLabel0..2) are written from the same list, so that every
//   attack row gets rofIcon="..." (the action's ROF and that icon after its damage) and the ability attacks the unit
//   cannot use are left out (ActionEnabled; abilities="all" keeps them). With projectilesIcon="...", an attack that
//   fires more than one projectile before its reload gets shots x projectiles and that icon after its ROF: the
//   tags as the data writes them (<NumberOfShots>, <NumberProjectiles>: unitinfo.h, Shots), or with
//   projectiles="combat" as combat fires them (numberOfShots and its "projectiles" option). The multipliers lose the
//   zeros that end their decimals ("1.50x" is "1.5x"; multiplierZeros="keep" keeps them), and each attack row's help
//   text gets a line for its ROF and one for its projectiles (rofTip, projectilesTip) after the game's own lines,
//   whose parentheses around an icon or around the name after one go (tipParentheses="keep" keeps them).
// - "[string:ID]" in a text, label or tip: that string of the game's string table, as the player's language has it
//   (resolved when shown: "[string:68852]" is "Hitpoints" in the English table).
// - <replace row="..." stock="a,b"/>: while that row shows, those original gadgets are hidden (the hit points and
//   resists rows with icons over the original ones, which the layout keeps in place for the panel without the key);
//   <stockLabel gadget="..." text="..."/>: an original label's text, written over the game's while it shows.
// - fit="drop" on a text= row: the last parts that do not fit its line are left out (the help text has them all).
// - join="line" on a text= row: each part on a line of its own (a two-line block); spill="<gadget>": when the row is
//   too wide for its gadget and the row of that gadget shows nothing, the words that do not fit go there.
// - <attackColumns gadget="unitselectionpanel-uhcAttack%d"/>: the attacks in four columns, siege, ranged, hand and
//   special, each value in a cell of its own: a picture (gadget ...Icon) and a number. With healIcon="...", what the
//   unit heals takes a column that the attacks leave free. <statColumn gadget="..."/> and
//   its <stat item="..." icon="..."/> lines: a column of such cells, filled from the bottom up without gaps.
// A row whose gadget the selection's stack portraits cover (one per unit type, placed by the panel each fill), or
// that a shown <avoid gadget="..."/> covers, is hidden for that fill (a bigPanelRows gadget is skipped and the rows
// go on in the next one); overlap="show" on a row or bigPanelRows keeps it.
// It also shows a building's armor in the stock resists gadgets (the minimized block's test of abstract type Unit
// goes), and adds a {uhc...} data ref per item for a layout's own texts (datarefs.h).
// The normal interface is unchanged: it has none of these gadgets, and every write is to a gadget found by name.
// docs/how-it-works.md, "minUIStats"; docs/unit-panel-catalog.md.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <map>
#include <string>
#include <vector>

#include "../datarefs.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../progresspie.h"
#include "../uigadgets.h"
#include "../unitpanel.h"
#include "../unitinfo.h"
#include "../unittypes.h"
#include "../xmllist.h"

extern "C" {
// 1 while minUIStats runs the stat panel fill for the minimized panel's rows (hooks/minuistats_hooks.asm).
std::uint32_t g_uhcMinUiForceFill = 0;
void UhcStatFillMinGate();
void UhcMinBlockChoice();
}

namespace {

// ---- Engine layout (docs/engine-symbols.md, "Unit panels") ----

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // +13Ch world, +140h database, +920h the UI's view
constexpr std::uint32_t kUiGlobal = 0x00C67310;    // [[+920h]+13Ch]: the data refs' current unit ID
constexpr std::uint32_t kUiManager = 0x00C66244;   // [[+44h]]: the gadget manager (show / hide)
constexpr std::uint32_t kNoGadget = 0x00C672C0;    // [..]: the handle of "no gadget"; valid ones are above it
constexpr std::uint32_t kLabelStyle = 0x00D6F5D0;  // the stat rows' label style
constexpr std::uint32_t kAttackStyle = 0x00CF05A4; // the attack rows' label style (0x4D7A90)
constexpr std::uint32_t kStatRowLabels = 0x174;    // the stat panel's row handles, 9 labels then 9 values
constexpr std::uint32_t kStatRowValues = 0x198;
constexpr int kStatRows = 9;
constexpr std::uint32_t kGadgetTip = 0x68;         // a gadget's help text, a BString
constexpr float kWholeEpsilon = 1e-6f;             // the panels' "%d" test (0xBA20B4)
// The icon size of every icon the key writes in the minimized panel (IconSize, below the Field helper).
int IconSize();

struct BString {
  wchar_t* text;
};

using GadgetByNameFn = std::int32_t*(__thiscall*)(char* panel, std::int32_t* out, BString* name, std::int32_t flag);
using GadgetRefFn = std::int32_t*(__thiscall*)(std::int32_t* ref, std::int32_t handle);
using GadgetReleaseFn = std::int32_t(__cdecl*)(std::int32_t handle);
using GadgetShowFn = void(__thiscall*)(void* manager, std::int32_t handle);
using BStringFromWideFn = BString*(__thiscall*)(BString* self, const wchar_t* text);
using BStringFromIdFn = BString*(__thiscall*)(BString* self, std::int32_t id);
using BStringSetFn = void(__thiscall*)(BString* self, const BString* source);
using BStringAssignFn = void(__thiscall*)(BString* self, const BString* source, std::int32_t, std::int32_t);
using BStringFreeFn = void(__thiscall*)(BString* self);
using StatFillFn = void(__thiscall*)(char* panel, const char* selection);
using UnitFloatFn = float(__thiscall*)(const char* unit);
using ProtoIntFn = std::int32_t(__thiscall*)(const char* proto);
using ProtoIsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t typeId);
const auto kGadgetByName = reinterpret_cast<GadgetByNameFn>(0x00AB7C2F);
const auto kGadgetRef = reinterpret_cast<GadgetRefFn>(0x004C519C);
const auto kGadgetRelease = reinterpret_cast<GadgetReleaseFn>(0x0040431B);
const auto kGadgetShow = reinterpret_cast<GadgetShowFn>(0x00447F7B);
const auto kGadgetHide = reinterpret_cast<GadgetShowFn>(0x00448F13);
const auto kBStringFromWide = reinterpret_cast<BStringFromWideFn>(0x00401A12);
const auto kBStringFromId = reinterpret_cast<BStringFromIdFn>(0x0058EA52);
const auto kBStringSet = reinterpret_cast<BStringSetFn>(0x0040196F);
const auto kBStringAssign = reinterpret_cast<BStringAssignFn>(0x00443BB8);
const auto kBStringFree = reinterpret_cast<BStringFreeFn>(0x004010CA);
const auto kStatFill = reinterpret_cast<StatFillFn>(0x004D70ED);
const auto kMaxHp = reinterpret_cast<UnitFloatFn>(0x00480408);
const auto kLos = reinterpret_cast<UnitFloatFn>(0x0048206D);
const auto kMaxContained = reinterpret_cast<ProtoIntFn>(0x0049EB5A);
const auto kProtoIsType = reinterpret_cast<ProtoIsTypeFn>(0x0044D7FA);

template <typename T>
T Field(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

template <typename Fn>
Fn VirtualAt(const void* object, std::uint32_t offset) {
  return *reinterpret_cast<const Fn*>(*reinterpret_cast<const char* const*>(object) + offset);
}

const char* Game() { return *reinterpret_cast<const char* const*>(kGameGlobal); }

// The screen's height in pixels: [[0C66044h]+608h], an int (the divisor of every gadget's fractions, 0x402FCA).
int ScreenHeight() {
  const char* ui = *reinterpret_cast<const char* const*>(0x00C66044);
  return ui == nullptr ? 0 : Field<std::int32_t>(ui, 0x608);
}

// An inline icon <icon="(N)(texture)"> is drawn N + 1 pixels wide and as tall as its text line (measured at 1024 x 768
// to 2560 x 1440). The panel's font has a 17 px line on a screen kLargeFontHeight px tall or more (fonts3.xml's
// ResolutionOverride ResX="1280" sizes; 1280 x 960 has it, 1600 x 900 not) and a 14 px one below, so N = line - 1
// draws a square texture square. The game's own minimized rows write "(10)" (0xC36508, 0xC364C0): 11 x 17 at
// 1920 x 1080, every icon squeezed to 0.65 of its width; the big stat panel writes "(16)" (0xBA2100), not the key's.
constexpr int kLargeFontHeight = 960;
constexpr int kIconSizeLarge = 16;
constexpr int kIconSizeSmall = 13;

int IconSize() {
  static int logged = -1;
  const int height = ScreenHeight();
  const int size = height > 0 && height < kLargeFontHeight ? kIconSizeSmall : kIconSizeLarge;
  if (height != logged && height > 0) {
    logged = height;
    uhc::Log(L"minUIStats: screen %d px tall: icons (%d), %d px square", height, size, size + 1);
  }
  return size;
}

const char* UnitById(std::int32_t id) {
  const char* game = Game();
  const char* world = game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
  if (world == nullptr || id < 0) {
    return nullptr;
  }
  const std::int32_t index = id & 0x3FFFF;
  if (index >= Field<std::int32_t>(world, 0x10)) {
    return nullptr;
  }
  const char* unit = Field<const char* const*>(world, 0x0C)[index];
  return unit != nullptr && Field<std::int32_t>(unit, 0x10) == id ? unit : nullptr;
}

// The unit the data refs describe, as the stock providers find it (FUN_006F49B1).
const char* CurrentRefUnit() {
  const char* ui = *reinterpret_cast<const char* const*>(kUiGlobal);
  const char* view = ui == nullptr ? nullptr : Field<const char*>(ui, 0x920);
  return view == nullptr ? nullptr : UnitById(Field<std::int32_t>(view, 0x13C));
}

std::wstring Number(float value) {
  wchar_t text[32];
  const float whole = std::floor(value);
  if (value - whole <= kWholeEpsilon) {
    swprintf_s(text, L"%d", static_cast<int>(whole));
  } else {
    swprintf_s(text, L"%.2f", static_cast<double>(value));
  }
  return text;
}

// An armor as a percent stuck to its value, to a tenth: 0.30 is "30%", 0.125 "12.5%".
std::wstring Percent(float value) {
  wchar_t text[32];
  const float tenths = std::floor(value * 1000.0f + 0.5f);
  const int whole = static_cast<int>(tenths) / 10;
  const int tenth = static_cast<int>(tenths) % 10;
  if (tenth == 0) {
    swprintf_s(text, L"%d%%", whole);
  } else {
    swprintf_s(text, L"%d.%d%%", whole, tenth);
  }
  return text;
}

std::wstring StringById(std::int32_t id) {
  BString text{nullptr};
  kBStringFromId(&text, id);
  std::wstring copy = text.text == nullptr ? L"" : text.text;
  kBStringFree(&text);
  return copy;
}

// ---- Catalog items: the value of one item for one unit, or false when it does not apply ----

// As the minimized block's hit points value: "%d/%d" (0x698B63), or overheal's text when that key runs (its max, its
// colour above 100 %).
bool ItemHitpoints(const char* unit, std::wstring* out) {
  if (uhc::unitinfo::HitpointsText(unit, out)) {
    return true;
  }
  wchar_t text[48];
  swprintf_s(text, L"%d/%d", static_cast<int>(Field<float>(unit, 0x64)), static_cast<int>(kMaxHp(unit)));
  *out = text;
  return true;
}

// The live maximum speed, with techs, snares and auras, as the stat panel's Speed row (the unit's vtable +34h).
bool ItemSpeed(const char* unit, std::wstring* out) {
  const float speed = VirtualAt<UnitFloatFn>(unit, 0x34)(unit);
  if (!(speed > 0.0f)) {
    return false;
  }
  *out = Number(speed);
  return true;
}

bool ItemBaseSpeed(const char* unit, std::wstring* out) {
  const float speed = Field<float>(Field<const char*>(unit, 0x5C), 0x80);
  if (!(speed > 0.0f)) {
    return false;
  }
  *out = Number(speed);
  return true;
}

bool ItemLos(const char* unit, std::wstring* out) {
  const float los = kLos(unit);
  if (!(los > 0.0f)) {
    return false;
  }
  *out = std::to_wstring(static_cast<int>(los));
  return true;
}

// Another DLL replaced the minimized block's armor read (0x698BFC.., e.g. a multiarmor of its own): the armor items
// then answer nothing, so a layout's armor row stays hidden and the block's own resists row shows that DLL's text.
bool g_armorOther = false;

std::wstring DamageIcon(std::uint8_t type) {
  const char* view = Game() == nullptr ? nullptr : Field<const char*>(Game(), 0x920);
  if (view == nullptr || type > 2) {
    return L"";
  }
  wchar_t tag[64];
  swprintf_s(tag, L" <icon=\"(%d)(TextureID(%d))\">", IconSize(), Field<std::int32_t>(view, 0x1CC + 4u * type));
  return tag;
}

// The armor as a percent ("20%", where the stock resists value writes "0.20") and the icon of its damage type
// ([proto+1D3h]: 0 hand, 1 ranged, 2 siege, icons [[game+920h]+1CCh/1D0h/1D4h]). With multiarmor (a proto with an
// armor per damage type), every armor above 0, by damage type: "30% <hand>  20% <ranged>".
bool ArmorText(const char* unit, bool icon, std::wstring* out) {
  if (g_armorOther) {
    return false;
  }
  const char* proto = Field<const char*>(unit, 0x5C);
  unsigned char types[8];
  float values[8];
  const int n = uhc::unitinfo::Armors(proto, types, values, 8);
  if (n >= 2) {
    std::vector<std::pair<unsigned char, float>> armors;
    for (int i = 0; i < n; ++i) {
      armors.emplace_back(types[i], values[i]);
    }
    std::sort(armors.begin(), armors.end());  // hand, ranged, siege, then the mod's own
    out->clear();
    for (const auto& [type, armor] : armors) {
      *out += (out->empty() ? L"" : L"  ") + Percent(armor) + (icon ? DamageIcon(type) : L"");
    }
    return true;
  }
  const float armor = Field<float>(proto, 0xC4);
  if (!(armor > 0.0f)) {
    return false;
  }
  *out = Percent(armor) + (icon ? DamageIcon(Field<std::uint8_t>(proto, 0x1D3)) : L"");
  return true;
}

bool ItemArmor(const char* unit, std::wstring* out) { return ArmorText(unit, true, out); }
bool ItemArmorValue(const char* unit, std::wstring* out) { return ArmorText(unit, false, out); }

bool ItemGarrison(const char* unit, std::wstring* out) {
  const std::int32_t capacity = kMaxContained(Field<const char*>(unit, 0x5C));
  if (capacity <= 0) {
    return false;
  }
  wchar_t text[48];
  swprintf_s(text, L"%d / %d", Field<std::int32_t>(unit, 0x74), capacity);
  *out = text;
  return true;
}

bool ProtoPoints(const char* unit, std::uint32_t field, std::wstring* out) {
  const float points = Field<float>(Field<const char*>(unit, 0x5C), field);
  if (!(points > 0.0f)) {
    return false;
  }
  *out = Number(points);
  return true;
}

// Train points are a unit's: a building keeps a default value there (30) that trains nothing.
std::int32_t g_unitTypeId = -1;  // the abstract type Unit, set on each database load (unittypes.h)
bool ItemTrainPoints(const char* unit, std::wstring* out) {
  if (g_unitTypeId < 0 || !kProtoIsType(Field<const char*>(unit, 0x5C), g_unitTypeId)) {
    return false;
  }
  return ProtoPoints(unit, 0x6C, out);
}
bool ItemBuildPoints(const char* unit, std::wstring* out) { return ProtoPoints(unit, 0xCC, out); }

// ---- Batch 2: attacks, costs and what other keys know ----

constexpr std::uint32_t kAttackList = 0x00CF05B0;   // the stat panel fill's attack list {data, count, capacity}
constexpr std::uint32_t kAttackListGuard = 0x00CF05BC;  // bit 0: the list was constructed (0x4D7905)

using AttackListFn = void(__thiscall*)(const char* tactic, const char* unit, std::int32_t, std::int32_t, std::int32_t,
                                       void* list);
using ResListGetFn = float(__thiscall*)(const char* list, std::int32_t resource);
using ResourceIconFn = const char*(__thiscall*)(const char* database, std::int32_t resource);
using UnitResourceFn = std::int32_t(__thiscall*)(const char* unit);
using UnitAmountFn = float(__thiscall*)(const char* unit, std::int32_t resource);
using UnitTestFn = bool(__thiscall*)(const char* unit);
const auto kAttackListFill = reinterpret_cast<AttackListFn>(0x00487EEE);
const auto kResListGet = reinterpret_cast<ResListGetFn>(0x0044EFFF);
const auto kResourceIcon = reinterpret_cast<ResourceIconFn>(0x00706EFB);
const auto kHoldsResource = reinterpret_cast<UnitTestFn>(0x0045EE8B);
using ProtoFlagFn = bool(__thiscall*)(const char* proto, std::int32_t flag);
const auto kProtoFlag = reinterpret_cast<ProtoFlagFn>(0x0045EE02);
constexpr std::int32_t kInfiniteString = 11727;  // "Infinite"
constexpr std::int32_t kInfiniteFlag = 0x24;  // the stock resource row writes "Infinite" for it
using ResourceNameIdFn = std::int32_t(__thiscall*)(const char* database, std::int32_t resource);
const auto kResourceNameId = reinterpret_cast<ResourceNameIdFn>(0x0060782A);
const auto kHeldResource = reinterpret_cast<UnitResourceFn>(0x004DBEC1);
const auto kHeldAmount = reinterpret_cast<UnitAmountFn>(0x004E5979);
const auto kHeldInitial = reinterpret_cast<UnitAmountFn>(0x00494503);

const char* Database() { return Game() == nullptr ? nullptr : Field<const char*>(Game(), 0x140); }

// ---- Ability attacks: shown only when the unit can use them ----
//
// An action of a tactics file that a power names in its <unitAction> (powers.xml) is used only through that power,
// that is through an ability record of abilities.xml (Crack Shot, Sharpshooter...). The tactic lists it as active
// all the same, so the stat panels show it on every unit of the tactics file, though most cannot use it. Such an
// action counts as enabled when one of the unit's ability records is available, as the command panel's GetNth
// (0x6EE68C..0x6EE701) tests it: the player's proto (0x45311B) is the record's +4, the record's tech +0Ch is active
// (0x94AF27), its age +10h is the player's [player+50h], and its power (0x6076E9) names that action
// ([power+12Ch]: a 4-byte block with the action name's index, set by the <unitAction> handler 0x5F22CA, the index
// space of [action+4]). Any other action is enabled.

using PlayerProtoFn = const char*(__thiscall*)(const char* player, std::int32_t protoId);
using TechActiveFn = bool(__thiscall*)(const char* techs, std::int32_t player, std::int32_t tech);
using PowerByIdFn = const char*(__thiscall*)(const char* database, std::int32_t power);
const auto kPlayerProto = reinterpret_cast<PlayerProtoFn>(0x0045311B);
const auto kTechActive = reinterpret_cast<TechActiveFn>(0x0094AF27);
const auto kPowerById = reinterpret_cast<PowerByIdFn>(0x006076E9);
constexpr std::uint32_t kWorldAbilities = 0x56C;  // [world+56Ch]: the ability manager, records {data, count}
constexpr std::uint32_t kPowerAction = 0x12C;     // [power+12Ch]: the <unitAction> block, or null
// The UnitAction powers' vtable: its +24h slot (0xB855F4) is that <unitAction> handler's function 0x5F2231, the only
// vtable slot that points there; other power classes keep other data at +12Ch.
constexpr std::uint32_t kUnitActionPowerVtable = 0x00B855D0;

bool g_abilityReads = false;  // the GetNth test and the <unitAction> handler hold the stock bytes
bool g_filterAbilities = true;  // <bigPanelRows abilities="all"> turns the filter off

struct AbilityCache {
  const char* manager = nullptr;
  std::int32_t count = -1;
  std::vector<std::int32_t> actions;  // the action name indices a power of a record names, sorted
} g_abilityCache;

std::int32_t PowerActionName(const char* database, std::int32_t powerId) {
  const char* power = kPowerById(database, powerId);
  if (power == nullptr || Field<std::uint32_t>(power, 0) != kUnitActionPowerVtable) {
    return -1;  // another kind of power: +12Ch is something else
  }
  const std::int32_t* block = Field<const std::int32_t*>(power, kPowerAction);
  return block == nullptr ? -1 : *block;
}

const char* AbilityManager() {
  const char* world = Game() == nullptr ? nullptr : Field<const char*>(Game(), 0x13C);
  return world == nullptr ? nullptr : Field<const char*>(world, kWorldAbilities);
}

// The actions some ability record's power names, rebuilt when the manager or its record count changes (a game load).
const std::vector<std::int32_t>& AbilityActions() {
  const char* manager = AbilityManager();
  const char* database = Database();
  const std::int32_t count = manager == nullptr ? 0 : Field<std::int32_t>(manager, 4);
  if (manager != g_abilityCache.manager || count != g_abilityCache.count) {
    g_abilityCache = AbilityCache{manager, count, {}};
    for (std::int32_t i = 0; database != nullptr && i < count; ++i) {
      const char* record = Field<const char* const*>(manager, 0)[i];
      const std::int32_t name = record == nullptr ? -1 : PowerActionName(database, Field<std::int32_t>(record, 8));
      if (name >= 0) {
        g_abilityCache.actions.push_back(name);
      }
    }
    std::sort(g_abilityCache.actions.begin(), g_abilityCache.actions.end());
    g_abilityCache.actions.erase(std::unique(g_abilityCache.actions.begin(), g_abilityCache.actions.end()),
                                 g_abilityCache.actions.end());
  }
  return g_abilityCache.actions;
}

bool ActionEnabled(const char* unit, const char* action) {
  if (!g_filterAbilities || !g_abilityReads || unit == nullptr || action == nullptr) {
    return true;
  }
  const std::int32_t name = Field<std::int32_t>(action, 4);
  const std::vector<std::int32_t>& powered = AbilityActions();
  if (name < 0 || !std::binary_search(powered.begin(), powered.end(), name)) {
    return true;  // not an ability's action: the tactic uses it itself
  }
  const char* manager = AbilityManager();
  const char* database = Database();
  const char* player = Field<const char*>(unit, 0x44);
  const char* proto = Field<const char*>(unit, 0x5C);
  const char* world = Field<const char*>(Game(), 0x13C);
  const char* techs = world == nullptr ? nullptr : Field<const char*>(world, 0x7C);
  if (manager == nullptr || database == nullptr || player == nullptr || proto == nullptr || techs == nullptr) {
    return true;
  }
  const char* own = kPlayerProto(player, Field<std::int32_t>(proto, 8));
  if (own == nullptr) {
    return true;
  }
  const std::int32_t ownId = Field<std::int32_t>(own, 4);
  const std::int32_t count = Field<std::int32_t>(manager, 4);
  for (std::int32_t i = 0; i < count; ++i) {
    const char* record = Field<const char* const*>(manager, 0)[i];
    if (record == nullptr || Field<std::int32_t>(record, 4) != ownId) {
      continue;
    }
    const std::int32_t tech = Field<std::int32_t>(record, 0x0C);
    if (tech >= 0 && !kTechActive(techs, Field<std::int32_t>(player, 0), tech)) {
      continue;
    }
    const std::int32_t age = Field<std::int32_t>(record, 0x10);
    if (age >= 0 && Field<std::int32_t>(player, 0x50) != age) {
      continue;
    }
    if (PowerActionName(database, Field<std::int32_t>(record, 8)) == name) {
      return true;
    }
  }
  return false;
}

// The unit's attacks, as the stat panel lists them (0x4D7892..0x4D79A1): its current tactic
// [[[proto+44h]+10h] + [[unit+58h]+0A8h]*4] fills the list through 0x487EEE, each entry's +4 an index into the
// proto's actions [[proto+44h]+1Ch]; only actions with damage ([action+24h]) are kept.
// withoutDamage: also the listed actions with no damage record, as the stat panel fill writes a row for each.
// enabledOnly: without the ability actions the unit cannot use (ActionEnabled).
std::vector<const char*> Attacks(const char* unit, bool withoutDamage = false, bool enabledOnly = true) {
  std::vector<const char*> out;
  const char* manager = Field<const char*>(unit, 0x58);
  const char* data = Field<const char*>(Field<const char*>(unit, 0x5C), 0x44);
  if (manager == nullptr || data == nullptr) {
    return out;
  }
  const std::int32_t tacticIndex = Field<std::int32_t>(manager, 0xA8);
  if (tacticIndex < 0 || tacticIndex >= Field<std::int32_t>(data, 0x14)) {
    return out;
  }
  const char* tactic = Field<const char* const*>(data, 0x10)[tacticIndex];
  if (tactic == nullptr) {
    return out;
  }
  auto* guard = reinterpret_cast<std::uint32_t*>(kAttackListGuard);
  auto* list = reinterpret_cast<std::int32_t*>(kAttackList);
  if ((*guard & 1) == 0) {  // as the fill's own first use does, less the exit handler
    *guard |= 1;
    list[0] = list[1] = list[2] = 0;
  }
  if (list[2] >= 0) {
    list[1] = 0;
  }
  kAttackListFill(tactic, unit, 0, -1, 1, list);
  const char* entries = reinterpret_cast<const char*>(static_cast<std::intptr_t>(list[0]));
  const std::int32_t actions = Field<std::int32_t>(data, 0x20);
  for (std::int32_t k = 0; entries != nullptr && k < list[1]; ++k) {
    const std::int32_t id = Field<std::int32_t>(entries, 12u * k + 4);
    const char* action = id >= 0 && id < actions ? Field<const char* const*>(data, 0x1C)[id] : nullptr;
    if (action != nullptr && (withoutDamage || Field<const char*>(action, 0x24) != nullptr) &&
        (!enabledOnly || ActionEnabled(unit, action))) {
      out.push_back(action);
    }
  }
  return out;
}

// The icon of a damage type (0 hand, 1 ranged, 2 siege), as the panels show it.
std::wstring TypeIcon(std::uint8_t type) {
  const char* view = Game() == nullptr ? nullptr : Field<const char*>(Game(), 0x920);
  if (view == nullptr || type > 2) {
    return L"";
  }
  wchar_t tag[64];
  swprintf_s(tag, L" <icon=\"(%d)(TextureID(%d))\">", IconSize(), Field<std::int32_t>(view, 0x1CC + 4u * type));
  return tag;
}

// The distinct values of the unit's attacks, each with the damage type icon of the first attack that has it (the
// panel has little room: a Musketeer's ROF reads "3 (ranged) 1.5 (hand)"), skipping the values `value` rejects.
template <typename Fn>
bool PerAttack(const char* unit, std::wstring* out, Fn value) {
  std::vector<float> seen;
  out->clear();
  for (const char* action : Attacks(unit)) {
    float v = 0.0f;
    if (!value(action, &v)) {
      continue;
    }
    bool repeated = false;
    for (const float s : seen) {
      repeated |= std::fabs(s - v) < 0.01f;
    }
    if (!repeated) {
      seen.push_back(v);
      *out += (out->empty() ? L"" : L"  ") + Number(v) +
              TypeIcon(Field<std::uint8_t>(Field<const char*>(action, 0x24), 5));
    }
  }
  return !out->empty();
}

// Hand attacks (damage type 0) have a melee reach, not a range worth a row.
bool Ranged(const char* action) { return Field<std::uint8_t>(Field<const char*>(action, 0x24), 5) != 0; }

// ROF [action+34h], ms (<ROF> x 1000), shown divided by desperateFight's factor; ranges at [[action+18h]+4] (min) and
// +8 (max); area byte [[action+24h]+6].
bool ItemRof(const char* unit, std::wstring* out) {
  const float speed = uhc::unitinfo::AttackSpeed(unit) * uhc::unitinfo::PassiveAttackRate(unit);
  return PerAttack(unit, out, [speed](const char* a, float* v) {
    *v = static_cast<float>(Field<std::int32_t>(a, 0x34)) / 1000.0f / speed;
    return *v > 0.0f;
  });
}

bool ItemRange(const char* unit, std::wstring* out) {
  return PerAttack(unit, out, [](const char* a, float* v) {
    const char* ranges = Field<const char*>(a, 0x18);
    *v = ranges == nullptr ? 0.0f : Field<float>(ranges, 8);
    return Ranged(a) && *v > 0.0f;
  });
}

bool ItemMinRange(const char* unit, std::wstring* out) {
  return PerAttack(unit, out, [](const char* a, float* v) {
    const char* ranges = Field<const char*>(a, 0x18);
    *v = ranges == nullptr ? 0.0f : Field<float>(ranges, 4);
    return *v > 0.0f;
  });
}

bool ItemArea(const char* unit, std::wstring* out) {
  return PerAttack(unit, out, [](const char* a, float* v) {
    *v = static_cast<float>(Field<std::uint8_t>(Field<const char*>(a, 0x24), 6));
    return *v > 0.0f;
  });
}

// The projectiles an attack fires before its reload: <NumberOfShots> x <NumberProjectiles> (or <NumberOfProjectiles>)
// as the data writes them, with or without numberOfShots (the default, projectiles="data"). With
// projectiles="combat", as combat fires them: the shots while numberOfShots is on, the projectiles only with its
// "projectiles" option; 1 otherwise (no game code but that key reads the tags).
bool g_projectilesData = true;

int ProjectilesPerReload(const char* unit, const char* action) {
  int shots = 1;
  int projectiles = 1;
  if (!uhc::unitinfo::Shots(Field<const char*>(unit, 0x5C), action, &shots, &projectiles, g_projectilesData)) {
    return 1;
  }
  return shots * projectiles;
}

bool ItemProjectiles(const char* unit, std::wstring* out) {
  return PerAttack(unit, out, [unit](const char* a, float* v) {
    *v = static_cast<float>(ProjectilesPerReload(unit, a));
    return *v > 1.0f;
  });
}

// ---- An attack row the stat panel fill had no room for ----

using ActionNameFn = const wchar_t* const*(__thiscall*)(const char* action);
const auto kActionName = reinterpret_cast<ActionNameFn>(0x005F8FC3);  // the action's raw name (0x69B617)

bool ActionFlag(const char* action, std::uint32_t bit) {  // the bit set [action+64h], size [action+68h] in bits
  if (bit >= Field<std::uint32_t>(action, 0x68)) {
    return false;
  }
  return (Field<const std::uint8_t*>(action, 0x64)[bit >> 3] & (1u << (bit & 7))) != 0;
}

// A modifier factor of the unit's modifier record, as the fill reads it: 1.0 below 1e-6 (0xB9FB64) or without one.
float DamageFactor(const char* unit, std::uint32_t field) {
  const char* sub = Field<const char*>(unit, 0xB4);
  const char* record = sub == nullptr ? nullptr : Field<const char*>(sub, 0xC8);
  if (record == nullptr) {
    return 1.0f;
  }
  const float value = Field<float>(record, field);
  return value < *reinterpret_cast<const float*>(0x00B9FB64) ? 1.0f : value;
}

// The label and value of one attack row as the stat panel fill writes them (0x4D7A2E..0x4D7E0F): "%s:" with the
// action's name (string ID [[db+1FE4h] + [action+4]*4], or its raw name), then "%d <icon>": the damage
// [[action+24h]] x the count scale (flag 12h: the contained units [unit+74h], capped by [action+48h] when above 0)
// x the modifier record's +8 x its +14h (hand, ranged) or +10h (siege), truncated, with the damage type's icon;
// then, with flag 0Ah, " %d <icon>": the range of the action's range entry -1 (0x4946D6) and the range icon
// [[game+920h]+218h]. The bonus multipliers that follow in the stock row are left out.
// The name the stat panel fill gives an action's row (0x4D7A2E): its string, or its raw name.
std::wstring ActionDisplayName(const char* action) {
  const char* database = Database();
  if (database == nullptr) {
    return L"";
  }
  const std::int32_t nameIndex = Field<std::int32_t>(action, 4);
  std::int32_t stringId = -1;
  if (nameIndex >= 0 && nameIndex < Field<std::int32_t>(database, 0x1FDC)) {
    stringId = Field<const std::int32_t*>(database, 0x1FE4)[nameIndex];
  }
  std::wstring name = stringId >= 0 ? StringById(stringId) : L"";
  if (name.empty()) {
    const wchar_t* const* raw = kActionName(action);
    name = raw != nullptr && *raw != nullptr ? *raw : L"";
  }
  return name;
}

bool AttackRow(const char* unit, const char* action, std::wstring* label, std::wstring* value) {
  const char* database = Database();
  const char* view = Game() == nullptr ? nullptr : Field<const char*>(Game(), 0x920);
  if (database == nullptr || view == nullptr) {
    return false;
  }
  *label = ActionDisplayName(action) + L":";
  const char* damage = Field<const char*>(action, 0x24);
  const float base = damage == nullptr ? 0.0f : Field<float>(damage, 0);
  const std::uint8_t type = damage == nullptr ? 0 : Field<std::uint8_t>(damage, 5);
  float scale = 1.0f;
  if (ActionFlag(action, 0x12)) {
    scale = static_cast<float>(Field<std::int32_t>(unit, 0x74));
    const float cap = Field<float>(action, 0x48);
    if (scale > cap && cap > 0.0f) {
      scale = cap;
    }
  }
  scale *= DamageFactor(unit, 0x08);
  const float typed = DamageFactor(unit, type == 2 ? 0x10 : 0x14);
  wchar_t text[160];
  swprintf_s(text, L"%d <icon=\"(%d)(TextureID(%d))\">", static_cast<int>(typed * scale * base), IconSize(),
             type <= 2 ? Field<std::int32_t>(view, 0x1CC + 4u * type) : 0);
  *value = text;
  if (ActionFlag(action, 0x0A)) {
    const char* ranges = Field<const char*>(action, 0x18);
    const std::int32_t count = Field<std::int32_t>(action, 0x1C);
    for (std::int32_t i = 0; ranges != nullptr && i < count; ++i) {
      if (Field<std::int32_t>(ranges, 16u * i) == -1) {
        swprintf_s(text, L" %d <icon=\"(%d)(TextureID(%d))\">", static_cast<int>(Field<float>(ranges, 16u * i + 8)),
                   IconSize(), Field<std::int32_t>(view, 0x218));
        *value += text;
        break;
      }
    }
  }
  return true;
}

// The player's proto cost list [proto+70h] (with its techs; read through 0x44EFFF, which unmasks it): each resource's
// icon, then its amount, as the game's resource bar shows them ("<food> 100  <gold> 25").
bool ItemCost(const char* unit, std::wstring* out) {
  const char* proto = Field<const char*>(unit, 0x5C);
  const char* database = Database();
  if (database == nullptr) {
    return false;
  }
  out->clear();
  const std::int32_t resources = Field<std::int32_t>(database, 0x80);
  for (std::int32_t r = 0; r < resources && r < 16; ++r) {
    const float cost = kResListGet(proto + 0x70, r);
    if (cost > 0.0f) {
      wchar_t text[96];
      swprintf_s(text, L"%ls<icon=\"(%d)(%hs)\">%d", out->empty() ? L"" : L" ", IconSize(), kResourceIcon(database, r),
                 static_cast<int>(cost + 0.5f));
      *out += text;
    }
  }
  return !out->empty();
}

bool ProtoInt(const char* unit, std::uint32_t field, std::wstring* out) {
  const std::int32_t value = Field<std::int32_t>(Field<const char*>(unit, 0x5C), field);
  if (value <= 0) {
    return false;
  }
  *out = std::to_wstring(value);
  return true;
}

// PopulationCount [proto+0D8h], stored times K by decimalPopulation (its own panels divide it back the same way).
bool ItemPopulation(const char* unit, std::wstring* out) {
  const std::int32_t value = Field<std::int32_t>(Field<const char*>(unit, 0x5C), 0xD8);
  if (value <= 0) {
    return false;
  }
  *out = Number(static_cast<float>(value) / static_cast<float>(uhc::unitinfo::PopulationScale()));
  return true;
}
bool ItemBuildLimit(const char* unit, std::wstring* out) { return ProtoInt(unit, 0x108, out); }  // BuildLimit

bool ItemBounty(const char* unit, std::wstring* out) {  // <Bounty>, float [proto+168h] (handler 0x5F5D79)
  const float bounty = Field<float>(Field<const char*>(unit, 0x5C), 0x168);
  if (!(bounty > 0.0f)) {
    return false;
  }
  *out = Number(bounty);
  return true;
}

// What a mine, bush, carcass or herd animal holds, as the stock "resource held" row reads it. A proto with an
// infinite resource (flag 24h, a Mill or a Plantation: the stock row writes "Infinite") answers nothing: its amount
// is a placeholder (a Mill read 999/100).
bool ItemInventory(const char* unit, std::wstring* out) {
  const char* database = Database();
  if (database == nullptr || !kHoldsResource(unit) || kProtoFlag(Field<const char*>(unit, 0x5C), kInfiniteFlag)) {
    return false;
  }
  if (uhc::unitinfo::GatherBothInventory(unit, IconSize(), out)) {
    return true;
  }
  const std::int32_t resource = kHeldResource(unit);
  if (resource < 0) {
    return false;
  }
  // Rounded up as the stock row writes it (a Silver Mine with 1928.x: 1929, a tree 268.x: 269); the initial amount
  // only when the unit has one (a placed Mine has 0: the stock row writes the amount alone).
  const int amount = static_cast<int>(std::ceil(kHeldAmount(unit, resource)));
  const int initial = static_cast<int>(kHeldInitial(unit, resource) + 0.5f);
  wchar_t text[96];
  if (initial > 0) {
    swprintf_s(text, L"%d/%d <icon=\"(%d)(%hs)\">", amount, initial, IconSize(), kResourceIcon(database, resource));
  } else {
    swprintf_s(text, L"%d <icon=\"(%d)(%hs)\">", amount, IconSize(), kResourceIcon(database, resource));
  }
  *out = text;
  return true;
}

// The countdown of a unit with a lifespan, [[unit+0B4h]+1Ch], while state bit 3 is set (setLifespan 0x48DCB9).
bool ItemLifespan(const char* unit, std::wstring* out) {
  const auto* bits = Field<const std::uint8_t*>(unit, 4);
  const char* sub = Field<const char*>(unit, 0xB4);
  if (bits == nullptr || sub == nullptr || (bits[0] & 0x08) == 0) {
    return false;
  }
  const float left = Field<float>(sub, 0x1C);
  if (!(left > 0.0f)) {
    return false;
  }
  wchar_t text[32];
  swprintf_s(text, L"%ds", static_cast<int>(left + 0.5f));
  *out = text;
  return true;
}

// overhealHitpointBars: the hit points above InitialHitpoints of a marked unit.
bool ItemOverheal(const char* unit, std::wstring* out) {
  const char* proto = Field<const char*>(unit, 0x5C);
  if (!uhc::unitinfo::OverhealOn(proto)) {
    return false;
  }
  const float above = Field<float>(unit, 0x64) - Field<float>(proto, 0x9C);
  if (!(above >= 1.0f)) {
    return false;
  }
  *out = L"+" + std::to_wstring(static_cast<int>(above));
  return true;
}

bool ItemVeterancy(const char* unit, std::wstring* out) { return uhc::unitinfo::Veterancy(unit, out); }
bool ItemDesperateFight(const char* unit, std::wstring* out) { return uhc::unitinfo::DesperateFight(unit, out); }
bool ItemLowHitpointHeal(const char* unit, std::wstring* out) { return uhc::unitinfo::LowHitpointHeal(unit, out); }
bool ItemPassives(const char* unit, std::wstring* out) { return uhc::unitinfo::Passives(unit, out); }
bool ItemPoison(const char* unit, std::wstring* out) { return uhc::unitinfo::Poison(unit, out); }
bool ItemRandomCost(const char* unit, std::wstring* out) { return uhc::unitinfo::RandomCost(unit, out); }
bool ItemShipments(const char* unit, std::wstring* out) { return uhc::unitinfo::ShipmentCounts(unit, out); }
bool ItemGatherRate(const char* unit, std::wstring* out) { return uhc::unitinfo::GatherRate(unit, out); }

// ---- Batch 3: building, regeneration, our auras ----

constexpr std::uint8_t kBuildActionType = 0;  // [action+60h] of a unit's Build action (the type list, 0x5227B4)
constexpr std::uint8_t kBuildingState = 8;    // [action+61h] while it works (its animation loop, 0x9D34B1)
constexpr int kMaxWorkers = 64;
bool g_buildReads = false;  // the build tick's code matches what BuildRateOn mirrors
bool g_regenReads = false;  // the regeneration's code matches what ItemRegen mirrors

bool AllMatch(std::initializer_list<const uhc::Site*> list) {
  bool all = true;
  for (const uhc::Site* site : list) {
    if (!uhc::Matches(*site)) {
      uhc::Log(L"minUIStats: site %hs at 0x%08X does not hold the stock bytes", site->name, site->va);
      all = false;
    }
  }
  return all;
}

using RateForFn = float(__thiscall*)(const char* tacticsAction, const char* target);
using BuilderFactorFn = float(__thiscall*)(const char* target, std::int32_t builderId, std::int32_t protoActionId);
const auto kRateFor = reinterpret_cast<RateForFn>(0x00487C45);
const auto kBuilderFactor = reinterpret_cast<BuilderFactorFn>(0x009C4C0C);

// What one builder adds to its target per second, as the build tick 0x9D3D6B..0x9D3DC3 computes it before it
// multiplies by the frame time [world+104h]: the rate of its tactics action for the target (0x487C45; with
// buildingWorkRateAuras, the factor that key's hook of that call applies), the builder factor 0x9C4C0C (1.0 for
// the first builder of the site, the civ's figure for the others), the world's rate [world+318h] and the
// builder's player's [player+37Ch]. 0 when the unit is not building `target` right now.
float BuildRateOn(const char* builder, const char* target) {
  if (!g_buildReads) {
    return 0.0f;
  }
  const char* manager = Field<const char*>(builder, 0x58);
  const char* action = manager == nullptr ? nullptr : Field<const char*>(manager, 0x24);
  const char* player = Field<const char*>(builder, 0x44);
  const char* world = Game() == nullptr ? nullptr : Field<const char*>(Game(), 0x13C);
  if (action == nullptr || player == nullptr || world == nullptr || Field<std::uint8_t>(action, 0x60) != kBuildActionType ||
      Field<std::uint8_t>(action, 0x61) != kBuildingState || Field<std::int32_t>(action, 0x14) != Field<std::int32_t>(target, 0x10)) {
    return 0.0f;
  }
  const char* tactics = Field<const char*>(action, 0x04);
  if (tactics == nullptr) {
    return 0.0f;
  }
  const float rate = kRateFor(tactics, target) * uhc::unitinfo::BuildWorkFactor(builder);
  const float factor = kBuilderFactor(target, Field<std::int32_t>(builder, 0x10), Field<std::int32_t>(tactics, 0x08));
  return rate * factor * Field<float>(world, 0x318) * Field<float>(player, 0x37C);
}

// A building under construction: its building data [unit+68h] (+4 the build points so far, +8 the fraction),
// below 1.0.
bool UnderConstruction(const char* unit, const char** data) {
  *data = Field<const char*>(unit, 0x68);
  return *data != nullptr && Field<float>(*data, 8) < 1.0f;
}

// The builders of a site: its worker list [unit+94h], count [unit+98h], 18h-byte entries whose +0 is the worker's
// ID (the list 0x9C4C0C walks).
float SiteBuildRate(const char* unit, int* builders) {
  const std::int32_t count = Field<std::int32_t>(unit, 0x98);
  const char* entries = Field<const char*>(unit, 0x94);
  float total = 0.0f;
  *builders = 0;
  std::int32_t seen[kMaxWorkers];
  for (std::int32_t i = 0; entries != nullptr && i < count && i < kMaxWorkers; ++i) {
    const std::int32_t id = Field<std::int32_t>(entries, 0x18u * i);
    seen[i] = id;
    bool repeated = false;
    for (std::int32_t j = 0; j < i && !repeated; ++j) {
      repeated = seen[j] == id;  // a unit is counted once, by its one current action
    }
    const char* worker = repeated ? nullptr : UnitById(id);
    const float rate = worker == nullptr ? 0.0f : BuildRateOn(worker, unit);
    if (rate > 0.0f) {
      total += rate;
      ++*builders;
    }
  }
  return total;
}

// "0:45" to finish: the build points left ([proto+0CCh], the cap the tick passes to the add 0x7ADE95, less
// [data+4]) over the sum of the builders' rates. Nothing while nobody builds it.
bool ItemBuildTime(const char* unit, std::wstring* out) {
  const char* data = nullptr;
  if (!UnderConstruction(unit, &data)) {
    return false;
  }
  int builders = 0;
  const float rate = SiteBuildRate(unit, &builders);
  const float left = Field<float>(Field<const char*>(unit, 0x5C), 0xCC) - Field<float>(data, 4);
  if (!(rate > 0.0f) || left < 0.0f) {
    return false;
  }
  const int seconds = static_cast<int>(left / rate + 0.5f);
  wchar_t text[32];
  swprintf_s(text, L"%d:%02d", seconds / 60, seconds % 60);
  *out = text;
  return true;
}

bool ItemBuildProgress(const char* unit, std::wstring* out) {
  const char* data = nullptr;
  if (!g_buildReads || !UnderConstruction(unit, &data)) {
    return false;
  }
  *out = std::to_wstring(static_cast<int>(Field<float>(data, 8) * 100.0f)) + L"%";
  return true;
}

// A builder at work: the points per second it adds to the site it builds.
bool ItemBuildRate(const char* unit, std::wstring* out) {
  const char* manager = Field<const char*>(unit, 0x58);
  const char* action = manager == nullptr ? nullptr : Field<const char*>(manager, 0x24);
  const char* target = action == nullptr ? nullptr : UnitById(Field<std::int32_t>(action, 0x14));
  const float rate = target == nullptr ? 0.0f : BuildRateOn(unit, target);
  if (!(rate > 0.0f)) {
    return false;
  }
  wchar_t text[32];
  swprintf_s(text, L"%.2f", static_cast<double>(rate));
  *out = text;
  return true;
}

// Regeneration, per player (FUN_004905E1, from the player update 0x490A52; `this` the player). For each civ ID of
// the list [player+20h] (count +24h) that the database's civ table knows ([db+24h], count [db+28h]), the records
// [player+44h] + ID*0Ch ({data, count}) of 14h bytes: +0 the unit type healed (the player's query 0x45356D),
// +8 the rate in % of max HP per second (skipped when |rate| is below 0xB9FD78), +0Ch the idle time it needs
// (0: none). A unit of that type gains rate x max HP x 0.01 per second (0x490811..0x49085D), while idle that long
// when the record asks for it. The fire pit's Regeneration dance (0x679E66, native civs and danceBonusCivs) is a
// separate source, not added here.
bool ItemRegen(const char* unit, std::wstring* out) {
  const char* player = Field<const char*>(unit, 0x44);
  const char* proto = Field<const char*>(unit, 0x5C);
  const char* database = Game() == nullptr ? nullptr : Field<const char*>(Game(), 0x140);
  if (!g_regenReads || player == nullptr || proto == nullptr || database == nullptr) {
    return false;
  }
  const std::int32_t* civs = Field<const std::int32_t*>(player, 0x20);
  const std::int32_t civCount = Field<std::int32_t>(player, 0x24);
  const char* table = Field<const char*>(player, 0x44);
  const char* const* civTable = Field<const char* const*>(database, 0x24);
  const std::int32_t civTableCount = Field<std::int32_t>(database, 0x28);
  if (civs == nullptr || table == nullptr || civTable == nullptr) {
    return false;
  }
  const float minRate = *reinterpret_cast<const float*>(0x00B9FD78);
  float percent = 0.0f;
  for (std::int32_t k = 0; k < civCount && k < 64; ++k) {
    const std::int32_t civ = civs[k];
    if (civ < 0 || civ >= civTableCount || civTable[civ] == nullptr) {
      continue;
    }
    const char* records = Field<const char*>(table, 0x0Cu * civ);
    const std::int32_t count = Field<std::int32_t>(table, 0x0Cu * civ + 4);
    for (std::int32_t r = 0; records != nullptr && r < count && r < 256; ++r) {
      const float rate = Field<float>(records, 0x14u * r + 8);
      if (!(std::fabs(rate) < minRate) && kProtoIsType(proto, Field<std::int32_t>(records, 0x14u * r))) {
        percent += rate;
      }
    }
  }
  if (!(percent > 0.0f)) {
    return false;
  }
  *out = Number(percent * kMaxHp(unit) * 0.01f);
  return true;
}

// Our aura keys only.
bool ItemAuras(const char* unit, std::wstring* out) {
  out->clear();
  std::wstring part;
  if (uhc::unitinfo::WorkAura(unit, &part)) {
    *out += part;
  }
  if (uhc::unitinfo::GatherAura(unit, &part)) {
    *out += (out->empty() ? L"" : L" ") + part;
  }
  if (uhc::unitinfo::ShieldAura(unit, &part)) {
    *out += (out->empty() ? L"" : L" ") + part;
  }
  if (uhc::unitinfo::ShieldCarrier(unit, &part)) {
    *out += (out->empty() ? L"" : L" ") + part;
  }
  if (uhc::unitinfo::ResourceAura(unit, &part)) {
    *out += (out->empty() ? L"" : L" ") + part;
  }
  return !out->empty();
}

using ItemFn = bool (*)(const char* unit, std::wstring* out);

template <ItemFn Item>
bool __stdcall ItemRef(uhc::DataRefValue* value) {
  if (value == nullptr || value->type != uhc::kDataRefString) {
    return false;
  }
  const char* unit = CurrentRefUnit();
  std::wstring text;
  if (unit == nullptr || Field<const char*>(unit, 0x5C) == nullptr || !Item(unit, &text)) {
    return true;  // the empty string the evaluator made
  }
  const BString source{text.data()};
  kBStringAssign(reinterpret_cast<BString*>(&value->text), &source, -1, -1);
  return true;
}

struct ItemInfo {
  const char* name;     // the data file's item
  const wchar_t* ref;   // its data ref
  ItemFn fn;
  uhc::DataRefProvider provider;
};

const ItemInfo kItems[] = {
    {"hitpoints", L"uhcHitpoints", &ItemHitpoints, &ItemRef<&ItemHitpoints>},
    {"speed", L"uhcSpeed", &ItemSpeed, &ItemRef<&ItemSpeed>},
    {"baseSpeed", L"uhcBaseSpeed", &ItemBaseSpeed, &ItemRef<&ItemBaseSpeed>},
    {"los", L"uhcLOS", &ItemLos, &ItemRef<&ItemLos>},
    {"armor", L"uhcArmor", &ItemArmor, &ItemRef<&ItemArmor>},
    {"armorValue", L"uhcArmorValue", &ItemArmorValue, &ItemRef<&ItemArmorValue>},
    {"garrison", L"uhcGarrison", &ItemGarrison, &ItemRef<&ItemGarrison>},
    {"trainPoints", L"uhcTrainPoints", &ItemTrainPoints, &ItemRef<&ItemTrainPoints>},
    {"buildPoints", L"uhcBuildPoints", &ItemBuildPoints, &ItemRef<&ItemBuildPoints>},
    {"rof", L"uhcROF", &ItemRof, &ItemRef<&ItemRof>},
    {"range", L"uhcRange", &ItemRange, &ItemRef<&ItemRange>},
    {"minRange", L"uhcMinRange", &ItemMinRange, &ItemRef<&ItemMinRange>},
    {"area", L"uhcArea", &ItemArea, &ItemRef<&ItemArea>},
    {"projectiles", L"uhcProjectiles", &ItemProjectiles, &ItemRef<&ItemProjectiles>},
    {"cost", L"uhcCost", &ItemCost, &ItemRef<&ItemCost>},
    {"population", L"uhcPopulation", &ItemPopulation, &ItemRef<&ItemPopulation>},
    {"bounty", L"uhcBounty", &ItemBounty, &ItemRef<&ItemBounty>},
    {"buildLimit", L"uhcBuildLimit", &ItemBuildLimit, &ItemRef<&ItemBuildLimit>},
    {"inventory", L"uhcInventory", &ItemInventory, &ItemRef<&ItemInventory>},
    {"lifespan", L"uhcLifespan", &ItemLifespan, &ItemRef<&ItemLifespan>},
    {"overheal", L"uhcOverheal", &ItemOverheal, &ItemRef<&ItemOverheal>},
    {"veterancy", L"uhcVeterancy", &ItemVeterancy, &ItemRef<&ItemVeterancy>},
    {"desperateFight", L"uhcDesperateFight", &ItemDesperateFight, &ItemRef<&ItemDesperateFight>},
    {"lowHitpointHeal", L"uhcLowHitpointHeal", &ItemLowHitpointHeal, &ItemRef<&ItemLowHitpointHeal>},
    {"passives", L"uhcPassives", &ItemPassives, &ItemRef<&ItemPassives>},
    {"poison", L"uhcPoison", &ItemPoison, &ItemRef<&ItemPoison>},
    {"randomCost", L"uhcRandomCost", &ItemRandomCost, &ItemRef<&ItemRandomCost>},
    {"shipments", L"uhcShipments", &ItemShipments, &ItemRef<&ItemShipments>},
    {"gatherRate", L"uhcGatherRate", &ItemGatherRate, &ItemRef<&ItemGatherRate>},
    {"buildTime", L"uhcBuildTime", &ItemBuildTime, &ItemRef<&ItemBuildTime>},
    {"buildProgress", L"uhcBuildProgress", &ItemBuildProgress, &ItemRef<&ItemBuildProgress>},
    {"buildRate", L"uhcBuildRate", &ItemBuildRate, &ItemRef<&ItemBuildRate>},
    {"regen", L"uhcRegen", &ItemRegen, &ItemRef<&ItemRegen>},
    {"auras", L"uhcAuras", &ItemAuras, &ItemRef<&ItemAuras>},
};

const ItemInfo* FindItem(const std::string& name) {
  for (const ItemInfo& item : kItems) {
    if (_stricmp(item.name, name.c_str()) == 0) {
      return &item;
    }
  }
  return nullptr;
}

// ---- The data file ----

struct TypeFilter {
  std::string name;
  std::int32_t id = -1;  // set on each database load (unittypes.h)
};

struct Row {
  std::wstring gadget;
  const ItemInfo* item = nullptr;  // item= ...
  std::wstring label;
  std::wstring text;               // ... or text=: segments split by '|', each with its {item}s
  std::vector<TypeFilter*> types;  // empty: every unit
  bool keep = false;               // overlap="show": shown even over the stack portraits or an <avoid> gadget
  std::wstring tip;                // tip= / tipId=: the help text (what the icons mean)
  bool lines = false;              // join="line": each part on a line of its own instead of joined by spaces
  // spill="...": the gadget of another row, the next line; when this row's text is too wide for its gadget and that
  // row shows nothing, the words that do not fit go there (four costs over the portrait of a unit without population)
  std::wstring spill;
  bool fitDrop = false;            // fit="drop": the last parts that do not fit the line go; the help text has all
  int spillRow = -1;               // its index in g_rows, set after the file is read
};

// <stockLabel gadget="..." text="..." tip="..."/>: a label of the original panel whose text the key replaces while
// the original panel shows it (the hit points and resists labels by an icon). The panel's own fill writes it each
// time; the key writes it again after.
struct StockLabel {
  std::wstring gadget;
  std::wstring text;
  std::wstring tip;
};
std::vector<StockLabel> g_labels;

// <replace row="..." stock="a,b"/>: while that row of the key shows, the original gadgets named are hidden (the
// panel's own fill shows them each time; the key hides them again after it). The layout can then keep the original
// gadgets where they were, so it reads the same without the key, and draw the key's version in a gadget of its own
// (the hit points and resists rows with their icons).
struct Replace {
  std::wstring row;
  std::vector<std::wstring> stock;
};
std::vector<Replace> g_replaces;

// "[icon:ui\ingame\stat_icon_los]" in a data file's text: the icon markup at the minimized panel's icon size.
std::wstring ExpandIcons(const std::wstring& text) {
  std::wstring out;
  size_t pos = 0;
  for (size_t open = text.find(L"[icon:"); open != std::wstring::npos; open = text.find(L"[icon:", pos)) {
    const size_t close = text.find(L']', open);
    if (close == std::wstring::npos) {
      break;
    }
    out += text.substr(pos, open - pos);
    wchar_t size[16];
    swprintf_s(size, L"(%d)", IconSize());
    out += L"<icon=\"" + std::wstring(size) + L"(" + text.substr(open + 6, close - open - 6) + L")\">";
    pos = close + 1;
  }
  return out + text.substr(pos);
}

// "[string:68852]" in a text, label or tip: that string of the game's string table, read when the row is shown (the
// tables load after the DLL starts) and kept once read.
std::map<std::int32_t, std::wstring> g_stringCache;

std::wstring ExpandStrings(const std::wstring& text) {
  static const std::wstring kOpen = L"[string:";
  size_t open = text.find(kOpen);
  if (open == std::wstring::npos) {
    return text;
  }
  std::wstring out;
  size_t pos = 0;
  for (; open != std::wstring::npos; open = text.find(kOpen, pos)) {
    const size_t close = text.find(L']', open);
    if (close == std::wstring::npos) {
      break;
    }
    out += text.substr(pos, open - pos);
    pos = close + 1;
    const std::int32_t id = _wtoi(text.c_str() + open + kOpen.size());
    auto found = g_stringCache.find(id);
    if (found == g_stringCache.end()) {
      std::wstring value = StringById(id);
      if (value.empty()) {
        continue;  // not kept: the table may not be read yet
      }
      found = g_stringCache.emplace(id, std::move(value)).first;
    }
    out += found->second;
  }
  return out + text.substr(pos);
}

// A text= row: each '|'-separated segment with its {item}s replaced; a segment with an item that has nothing for
// the unit is left out, the rest are joined by three spaces. False when no segment is left.
bool RenderTemplate(const std::wstring& text, const char* unit, std::wstring* out, bool lines = false) {
  out->clear();
  size_t start = 0;
  while (start <= text.size()) {
    size_t bar = text.find(L'|', start);
    if (bar == std::wstring::npos) {
      bar = text.size();
    }
    const std::wstring segment = text.substr(start, bar - start);
    std::wstring rendered;
    bool ok = true;
    size_t pos = 0;
    while (ok && pos < segment.size()) {
      const size_t open = segment.find(L'{', pos);
      const size_t close = open == std::wstring::npos ? std::wstring::npos : segment.find(L'}', open);
      if (open == std::wstring::npos || close == std::wstring::npos) {
        rendered += ExpandStrings(segment.substr(pos));
        break;
      }
      rendered += ExpandStrings(segment.substr(pos, open - pos));
      const std::wstring name = segment.substr(open + 1, close - open - 1);
      std::string narrow(name.begin(), name.end());
      const ItemInfo* item = FindItem(narrow);
      std::wstring value;
      ok = item != nullptr && item->fn(unit, &value);
      rendered += value;
      pos = close + 1;
    }
    if (ok && !rendered.empty()) {
      *out += (out->empty() ? L"" : (lines ? L"\n" : L"   ")) + rendered;
    }
    start = bar + 1;
  }
  return !out->empty();
}

// Kinds of mirrored stat rows.
enum Kind : std::uint32_t {
  kName = 1u << 0, kHitpoints = 1u << 1, kGroupHealth = 1u << 2, kResource = 1u << 3, kGatherers = 1u << 4,
  kRate = 1u << 5, kSpeed = 1u << 6, kResists = 1u << 7, kAttack = 1u << 8, kShownAttack = 1u << 9,
  kSpecial = 1u << 10, kOther = 1u << 11, kDropped = 1u << 12, kAuto = 1u << 31,
};

struct BigPanel {
  bool on = false;
  std::wstring pattern;  // with one %d
  int first = 0;
  int count = 16;
  std::uint32_t skip = kAuto;
  bool keep = false;  // overlap="show"
  bool takeStock = false;  // stockRows="take": the original attack rows (StackLabel0..2) are written by the key too
  std::wstring rofIcon;    // rofIcon="...": each attack row gets its ROF and this icon after its damage
  std::wstring projectilesIcon;  // projectilesIcon="...": shots x projectiles before the reload, when above 1
  bool trimZeros = true;   // multiplierZeros="keep" turns it off: "1.50x" written as "1.5x", "2.00x" as "2x"
  // tipParentheses="keep" turns it off: the game's help text lines lose the parentheses around an icon and around
  // the name right after one ("11 <icon> (Ranged) Damage" is "11 <icon> Ranged Damage")
  bool unwrapIcons = true;
  // The attack rows' help text gets a line for the ROF and one for the projectiles ("%s": the number), each with
  // its icon, after the stock lines (damage, range and area, one per multiplier).
  std::wstring rofTip = L"Rate of fire: %ss";
  std::wstring projectilesTip = L"%s projectiles";
};

// <attackColumns>: up to four columns of the unit's attacks. Column %d of the pattern has the gadgets <column>Name,
// <column>Damage, <column>Trait0..3 (range, ROF, area, projectiles, without gaps) and <column>Bonus0..3 (the largest
// multipliers); each but the name has its picture in <gadget>Icon. An optional <column>NameSmall, with a smaller font
// and lines that wrap, takes the title of two words or more that is too long for <column>Name. An attack with more than four multipliers puts the
// largest ones in the trait cells it leaves free, from the third on, in bonusColour. The gadgets of rods="...%d" show
// only while a column has an attack. The rows' icons and help text settings are <bigPanelRows>'s attributes (rofIcon,
// projectilesIcon, rofTip...), which this element takes too.
constexpr int kColumns = 4;  // siege, ranged, hand, special
constexpr int kCells = 4;    // traits and multipliers of a column
struct AttackColumns {
  bool on = false;
  std::wstring pattern;
  std::wstring titles[3] = {L"[string:35761]", L"[string:35760]", L"[string:35759]"};  // "Siege", "Ranged", "Hand"
  std::wstring rangeIcon = L"ui\\ingame\\stat_icon_range";
  std::wstring healIcon;  // the picture of what a unit heals; without it, no column for its healing
  std::wstring healTip = L"%s hitpoints per second";
  std::wstring areaIcon = L"ui\\ingame\\stat_icon_area";
  std::wstring rods;                            // rods="uhcFrame-column%d": the lines between the columns
  std::wstring ownNames;  // ownNames="[string:ID]": attacks with this name have it as their title, not their type's
  std::wstring bonusColour = L"1, 0.71, 0.31";  // of a multiplier in a trait's cell, whose gadget has the traits' colour
};

// <economyColumns gadget="...uhcGather%d" lines="4" .../>: what a unit holds, a nursery's count and what it gathers by
// itself, each in a column that the attacks leave free, with the column's title and up to `lines` lines of its own.
struct EconomyColumns {
  bool on = false;
  std::wstring pattern;
  int lines = 4;
  std::wstring titles[3] = {L"Inventory", L"Nursery", L"Autogather"};
  std::wstring gatherersIcon;
  std::wstring nurseryIcon;
  std::wstring gatherersColour = L"0.59, 0.92, 0.51";
  std::vector<TypeFilter*> skip;  // units of these types keep their amounts in the corner, as <amountLine> writes them
};

// <statColumn gadget="...%d" count="7" side="...%d"/> and its <stat> lines, in order: cell 0 is the first line that has
// a value. side: a second cell in some rows (the gadgets the layout has), for the lines with beside= when the unit has
// more values than cells.
struct StatLine {
  const ItemInfo* item = nullptr;
  bool armor = false;            // item="armor": a cell per damage type, its picture the type's (icon= not used)
  bool cost = false;             // item="cost": a cell per resource, icon="...%s" with its name (food, wood...)
  std::wstring icon;
  const ItemInfo* without = nullptr;  // without="garrison": only for a unit that has nothing for that item
  std::wstring tip;
  int drop = 0;                  // drop="1": the first to go when the unit has more values than cells; 0 never
  std::vector<std::wstring> order;         // a cost's order="ships,gold,food": the resources in it first, as listed
  std::vector<const ItemInfo*> beside;     // beside="population,los": the lines whose row it may share, the first best
};
struct StatColumn {
  bool on = false;
  std::wstring pattern;
  std::wstring side;
  int count = 7;
  std::vector<StatLine> lines;
};

// <unitName big="..." bigSize="18" small="..." smallSize="12" aside="..." asideSmall="..." types="5"/>: the unit's name
// where the game writes it (big), or, when it is wider than that gadget, in the small one; with `types` stacks or more
// in the selection, whose portraits take the place of both, in aside or asideSmall. The sizes are the fonts' own.
// strip: the gadget whose middle the name and its owner stand in, each one going up while it has a second line under it:
// the row `under` for the name; the name aside or the amounts for the owner.
// gap: with it, whatever the number of types, the portraits go right, up to the owner's name, until the unit's name fits at
// their left with this much air (at 768 lines); it goes aside only when it does not fit even so.
struct UnitName {
  bool on = false;
  std::wstring big, small, aside, asideSmall, strip, under;
  int bigSize = 18, smallSize = 12, types = 5, gap = 0;
  std::wstring face = L"Formal436 BT";
};

std::vector<Row> g_rows;
UnitName g_name;
std::wstring g_ownerColour;  // <ownerColour gadget="..."/>: filled with the owner's colour, whose name is then white
std::wstring g_ownerBoard;   // its board=, the frame that goes up and down with it
std::wstring g_amountIcon;   // <amountLine icon="ui\uhc\cost_%s"/>: what the unit holds and its rates, in one gadget
bool g_amountLine = false;
BigPanel g_big;
AttackColumns g_columns;
EconomyColumns g_economy;
StatColumn g_stats;
std::vector<TypeFilter*> g_filters;
std::vector<std::wstring> g_avoid;  // <avoid gadget="..."/>: stock gadgets whose text a row must not cover
std::wstring g_file;
bool g_stackReads = false;  // the stack portrait code matches what CollectBlockers reads
bool g_attackReads = false;  // the stat fill's attack rows match what AttackRow mirrors

const char kDefaultRows[] =
    "<minUIRows>"
    "<row gadget='unitselectionpanel-uhcCost' text='{cost}' tip='Cost' spill='unitselectionpanel-uhcPop'/>"
    "<row gadget='unitselectionpanel-uhcPop' text='[icon:ui\\ingame\\stat_icon_building]{population}' "
    "tip='Population'/>"
    "<row gadget='unitselectionpanel-uhcSight' text='[icon:ui\\ingame\\stat_icon_los]{los}|"
    "[icon:ui\\ingame\\stat_icon_speed]{speed}' tip='Line of sight, speed'/>"
    "<row gadget='unitselectionpanel-uhcTrainGarrison' text='[icon:ui\\ingame\\stat_icon_traintime]{trainPoints}|"
    "[icon:ui\\cursors\\cursor_garrison]{garrison}' tip='Train time (seconds), garrison'/>"
    "<row gadget='unitselectionpanel-uhcRow2' text='Done in {buildTime}|Builds {buildRate}/s|Regen {regen}/s|"
    "Overheal {overheal}|Poison {poison}|Aura {auras}|{desperateFight}|{lowHitpointHeal}|"
    "{passives}'/>"
    "<row gadget='unitselectionpanel-uhcHitpoints' "
    "text='&lt;color=1, 1, 0&gt;[string:68852]:&lt;/color&gt;  {hitpoints}' tipId='68852'/>"
    "<row gadget='unitselectionpanel-uhcResists' text='[icon:ui\\ingame\\stat_icon_armor] {armor}' tipId='35758'/>"
    "<replace row='unitselectionpanel-uhcHitpoints' "
    "stock='unitselectionpanel-unitHitPointsLabel,unitselectionpanel-unitHitPointsValue'/>"
    "<replace row='unitselectionpanel-uhcResists' "
    "stock='unitselectionpanel-unitResistsLabel,unitselectionpanel-unitResistsValue'/>"
    "<bigPanelRows gadget='unitselectionpanel-uhcRow%d' first='3' skip='auto,speed' stockRows='take' "
    "rofIcon='ui\\ingame\\stat_icon_rof' projectilesIcon='ui\\ingame\\stat_icon_projectiles'/>"
    "<avoid gadget='unitselectionpanel-unitResourceValue'/>"
    "<avoid gadget='unitselectionpanel-unitResourceRateLabel'/>"
    "</minUIRows>";

std::string Lower(std::string text) {
  for (char& c : text) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return text;
}

std::string Trim(const std::string& text) {
  const size_t a = text.find_first_not_of(" \t\r\n");
  const size_t b = text.find_last_not_of(" \t\r\n");
  return a == std::string::npos ? std::string() : text.substr(a, b - a + 1);
}

std::wstring Wide(const std::string& text) {
  if (text.empty()) {
    return {};
  }
  const int length = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), nullptr, 0);
  std::wstring out(static_cast<size_t>(length), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), out.data(), length);
  return out;
}

std::string Decode(const std::string& text) {
  std::string out;
  for (size_t i = 0; i < text.size(); ++i) {
    if (text[i] == '&') {
      static const struct { const char* name; char c; } kEntities[] = {
          {"&lt;", '<'}, {"&gt;", '>'}, {"&amp;", '&'}, {"&quot;", '"'}, {"&apos;", '\''}};
      bool done = false;
      for (const auto& e : kEntities) {
        const size_t n = std::strlen(e.name);
        if (text.compare(i, n, e.name) == 0) {
          out += e.c;
          i += n - 1;
          done = true;
          break;
        }
      }
      if (done) {
        continue;
      }
    }
    out += text[i];
  }
  return out;
}

struct Element {
  std::string tag;
  std::map<std::string, std::string> attributes;
};

// The start tags of `text` with their attributes (names lowercased); comments and declarations skipped. False if a
// tag is not closed or an attribute is malformed.
bool ParseTags(const std::string& text, std::vector<Element>* out) {
  size_t pos = 0;
  while ((pos = text.find('<', pos)) != std::string::npos) {
    if (text.compare(pos, 4, "<!--") == 0) {
      const size_t end = text.find("-->", pos + 4);
      if (end == std::string::npos) {
        return false;
      }
      pos = end + 3;
      continue;
    }
    size_t gt = pos + 1;
    for (char quote = 0; gt < text.size(); ++gt) {
      const char c = text[gt];
      if (quote != 0) {
        quote = c == quote ? 0 : quote;
      } else if (c == '"' || c == '\'') {
        quote = c;
      } else if (c == '>') {
        break;
      }
    }
    if (gt >= text.size()) {
      return false;
    }
    const std::string body = text.substr(pos + 1, gt - pos - 1);
    pos = gt + 1;
    if (body.empty() || body[0] == '?' || body[0] == '!' || body[0] == '/') {
      continue;
    }
    Element element;
    size_t i = 0;
    while (i < body.size() && (std::isalnum(static_cast<unsigned char>(body[i])) || body[i] == '_')) {
      ++i;
    }
    element.tag = Lower(body.substr(0, i));
    while (i < body.size()) {
      while (i < body.size() && (std::isspace(static_cast<unsigned char>(body[i])) || body[i] == '/')) {
        ++i;
      }
      if (i >= body.size()) {
        break;
      }
      const size_t nameStart = i;
      while (i < body.size() && body[i] != '=' && !std::isspace(static_cast<unsigned char>(body[i]))) {
        ++i;
      }
      const std::string name = Lower(body.substr(nameStart, i - nameStart));
      while (i < body.size() && std::isspace(static_cast<unsigned char>(body[i]))) {
        ++i;
      }
      if (i >= body.size() || body[i] != '=') {
        return false;
      }
      ++i;
      while (i < body.size() && std::isspace(static_cast<unsigned char>(body[i]))) {
        ++i;
      }
      if (i >= body.size() || (body[i] != '"' && body[i] != '\'')) {
        return false;
      }
      const size_t close = body.find(body[i], i + 1);
      if (close == std::string::npos) {
        return false;
      }
      element.attributes[name] = Decode(body.substr(i + 1, close - i - 1));
      i = close + 1;
    }
    out->push_back(std::move(element));
  }
  return true;
}

const std::string* Attr(const Element& element, const char* name) {
  const auto found = element.attributes.find(name);
  return found == element.attributes.end() ? nullptr : &found->second;
}

std::vector<std::string> SplitList(const std::string& text) {
  std::vector<std::string> out;
  size_t start = 0;
  while (start <= text.size()) {
    const size_t comma = text.find(',', start);
    const std::string part = Trim(text.substr(start, comma == std::string::npos ? std::string::npos : comma - start));
    if (!part.empty()) {
      out.push_back(part);
    }
    if (comma == std::string::npos) {
      break;
    }
    start = comma + 1;
  }
  return out;
}

std::wstring Label(const Element& element) {
  if (const std::string* id = Attr(element, "labelid")) {
    return L"\x01" + Wide(*id);  // resolved when shown: the string table is read after the DLL starts
  }
  const std::string* label = Attr(element, "label");
  return label == nullptr ? std::wstring() : ExpandIcons(Wide(*label));
}

// tip="..." or tipId="..." (a string ID, resolved when shown, as labelId).
std::wstring Tip(const Element& element) {
  if (const std::string* id = Attr(element, "tipid")) {
    return L"\x01" + Wide(*id);
  }
  const std::string* tip = Attr(element, "tip");
  return tip == nullptr ? std::wstring() : Wide(*tip);
}

bool LoadRows(const std::string& arg) {
  std::wstring path;
  std::string raw;
  std::string text;
  if (uhc::ReadDataListFile(arg, L"minuirows.xml", &path, &raw)) {
    g_file = path;
    if (raw.size() >= 2 && static_cast<unsigned char>(raw[0]) == 0xFF && static_cast<unsigned char>(raw[1]) == 0xFE) {
      const wchar_t* wide = reinterpret_cast<const wchar_t*>(raw.data() + 2);
      const int count = static_cast<int>((raw.size() - 2) / 2);
      const int length = WideCharToMultiByte(CP_UTF8, 0, wide, count, nullptr, 0, nullptr, nullptr);
      text.assign(static_cast<size_t>(length), '\0');
      WideCharToMultiByte(CP_UTF8, 0, wide, count, text.data(), length, nullptr, nullptr);
    } else {
      text = raw.compare(0, 3, "\xEF\xBB\xBF") == 0 ? raw.substr(3) : raw;
    }
  } else if (!arg.empty()) {
    uhc::Log(L"minUIStats: cannot read %ls (error %lu); feature not applied", path.c_str(), GetLastError());
    return false;
  } else {
    g_file = L"(built-in rows; no " + path + L")";
    text = kDefaultRows;
  }
  std::vector<Element> elements;
  if (!ParseTags(text, &elements)) {
    uhc::Log(L"minUIStats: %ls is not well-formed XML; feature not applied", g_file.c_str());
    return false;
  }
  std::map<std::string, TypeFilter*> filters;
  auto typeList = [&](const Element& element, const char* attribute = "types") {
    std::vector<TypeFilter*> list;
    if (const std::string* types = Attr(element, attribute)) {
      for (const std::string& name : SplitList(*types)) {
        TypeFilter*& filter = filters[Lower(name)];
        if (filter == nullptr) {
          filter = new TypeFilter{name};
          g_filters.push_back(filter);
        }
        list.push_back(filter);
      }
    }
    return list;
  };
  // overlap="show" keeps a row over the stack portraits and <avoid> gadgets; "hide" (the default) hides it there.
  auto keepOnOverlap = [&](const Element& element) {
    const std::string* overlap = Attr(element, "overlap");
    if (overlap == nullptr || _stricmp(Trim(*overlap).c_str(), "hide") == 0) {
      return false;
    }
    if (_stricmp(Trim(*overlap).c_str(), "show") != 0) {
      uhc::Log(L"minUIStats: %ls: overlap=\"%hs\" is not hide or show; hide used", g_file.c_str(), overlap->c_str());
      return false;
    }
    return true;
  };
  for (const Element& element : elements) {
    if (element.tag == "minuirows") {
      continue;
    }
    if (element.tag == "avoid") {
      const std::string* gadget = Attr(element, "gadget");
      if (gadget == nullptr || Trim(*gadget).empty()) {
        uhc::Log(L"minUIStats: %ls: avoid needs gadget; ignored", g_file.c_str());
        continue;
      }
      g_avoid.push_back(Wide(Trim(*gadget)));
      continue;
    }
    if (element.tag == "row") {
      const std::string* gadget = Attr(element, "gadget");
      const std::string* item = Attr(element, "item");
      const std::string* text = Attr(element, "text");
      const ItemInfo* info = item == nullptr ? nullptr : FindItem(Trim(*item));
      if (gadget == nullptr || (info == nullptr && text == nullptr)) {
        uhc::Log(L"minUIStats: %ls: a row needs gadget and a known item= (%hs) or text=; ignored", g_file.c_str(),
                 item == nullptr ? "none" : item->c_str());
        continue;
      }
      if (text != nullptr) {
        const std::wstring wide = Wide(*text);
        for (size_t open = wide.find(L'{'); open != std::wstring::npos; open = wide.find(L'{', open + 1)) {
          const size_t close = wide.find(L'}', open);
          const std::wstring name = close == std::wstring::npos ? L"" : wide.substr(open + 1, close - open - 1);
          if (FindItem(std::string(name.begin(), name.end())) == nullptr) {
            uhc::Log(L"minUIStats: %ls: unknown item {%ls} in a text= row; its segment never shows", g_file.c_str(),
                     name.c_str());
          }
        }
        const std::string* join = Attr(element, "join");
        g_rows.push_back({Wide(Trim(*gadget)), nullptr, L"", ExpandIcons(wide), typeList(element),
                          keepOnOverlap(element), Tip(element),
                          join != nullptr && _stricmp(Trim(*join).c_str(), "line") == 0});
      } else {
        g_rows.push_back({Wide(Trim(*gadget)), info, Label(element), L"", typeList(element), keepOnOverlap(element),
                          Tip(element)});
      }
      const std::string* fit = Attr(element, "fit");
      g_rows.back().fitDrop = fit != nullptr && _stricmp(Trim(*fit).c_str(), "drop") == 0;
      if (const std::string* spill = Attr(element, "spill")) {
        g_rows.back().spill = Wide(Trim(*spill));
      }
      continue;
    }
    if (element.tag == "replace") {
      const std::string* row = Attr(element, "row");
      const std::string* stock = Attr(element, "stock");
      if (row == nullptr || stock == nullptr) {
        uhc::Log(L"minUIStats: %ls: replace needs row and stock; ignored", g_file.c_str());
        continue;
      }
      Replace replace{Wide(Trim(*row)), {}};
      for (const std::string& name : SplitList(*stock)) {
        replace.stock.push_back(Wide(name));
      }
      g_replaces.push_back(replace);
      continue;
    }
    if (element.tag == "stocklabel") {
      const std::string* gadget = Attr(element, "gadget");
      const std::string* labelText = Attr(element, "text");
      if (gadget == nullptr || labelText == nullptr) {
        uhc::Log(L"minUIStats: %ls: stockLabel needs gadget and text; ignored", g_file.c_str());
        continue;
      }
      g_labels.push_back({Wide(Trim(*gadget)), ExpandIcons(Wide(*labelText)), Tip(element)});
      continue;
    }
    if (element.tag == "statcolumn") {
      const std::string* gadget = Attr(element, "gadget");
      if (gadget == nullptr || gadget->find("%d") == std::string::npos) {
        uhc::Log(L"minUIStats: %ls: statColumn needs gadget with %%d; ignored", g_file.c_str());
        continue;
      }
      g_stats.on = true;
      g_stats.pattern = Wide(Trim(*gadget));
      if (const std::string* count = Attr(element, "count")) {
        g_stats.count = (std::min)((std::max)(std::atoi(count->c_str()), 1), 16);
      }
      const std::string* side = Attr(element, "side");
      if (side != nullptr && side->find("%d") != std::string::npos) {
        g_stats.side = Wide(Trim(*side));
      }
      continue;
    }
    if (element.tag == "unitname") {
      const std::string* big = Attr(element, "big");
      if (big == nullptr) {
        uhc::Log(L"minUIStats: %ls: unitName needs big=, the game's name gadget; ignored", g_file.c_str());
        continue;
      }
      g_name.on = true;
      for (const auto& [name, field] : {std::pair<const char*, std::wstring*>{"big", &g_name.big},
                                        {"small", &g_name.small},
                                        {"aside", &g_name.aside},
                                        {"asidesmall", &g_name.asideSmall},
                                        {"strip", &g_name.strip},
                                        {"under", &g_name.under},
                                        {"face", &g_name.face}}) {
        if (const std::string* value = Attr(element, name)) {
          *field = Wide(Trim(*value));
        }
      }
      for (const auto& [name, field] : {std::pair<const char*, int*>{"bigsize", &g_name.bigSize},
                                        {"smallsize", &g_name.smallSize},
                                        {"types", &g_name.types},
                                        {"gap", &g_name.gap}}) {
        if (const std::string* value = Attr(element, name)) {
          *field = (std::max)(std::atoi(value->c_str()), 1);
        }
      }
      continue;
    }
    if (element.tag == "ownercolour") {
      if (const std::string* gadget = Attr(element, "gadget")) {
        g_ownerColour = Wide(Trim(*gadget));
      }
      if (const std::string* board = Attr(element, "board")) {
        g_ownerBoard = Wide(Trim(*board));
      }
      continue;
    }
    if (element.tag == "amountline") {
      g_amountLine = true;
      if (const std::string* icon = Attr(element, "icon")) {
        g_amountIcon = Wide(Trim(*icon));
      }
      continue;
    }
    if (element.tag == "stat") {
      const std::string* item = Attr(element, "item");
      const std::string* icon = Attr(element, "icon");
      StatLine line;
      line.item = item == nullptr ? nullptr : FindItem(Trim(*item));
      line.armor = line.item != nullptr && line.item->fn == &ItemArmor;
      if (line.item == nullptr || (icon == nullptr && !line.armor)) {
        uhc::Log(L"minUIStats: %ls: a stat needs a known item= (%hs) and icon=; ignored", g_file.c_str(),
                 item == nullptr ? "none" : item->c_str());
        continue;
      }
      line.cost = _stricmp(line.item->name, "cost") == 0;
      line.icon = icon == nullptr ? L"" : Wide(Trim(*icon));
      line.tip = Tip(element);
      if (const std::string* order = Attr(element, "order")) {
        for (const std::string& name : SplitList(*order)) {
          line.order.push_back(Wide(name));
        }
      }
      if (const std::string* beside = Attr(element, "beside")) {
        for (const std::string& name : SplitList(*beside)) {
          if (const ItemInfo* other = FindItem(name)) {
            line.beside.push_back(other);
          } else {
            uhc::Log(L"minUIStats: %ls: beside=\"%hs\" is not an item; ignored", g_file.c_str(), name.c_str());
          }
        }
      }
      if (const std::string* without = Attr(element, "without")) {
        line.without = FindItem(Trim(*without));
        if (line.without == nullptr) {
          uhc::Log(L"minUIStats: %ls: without=\"%hs\" is not an item; ignored", g_file.c_str(), without->c_str());
        }
      }
      if (const std::string* drop = Attr(element, "drop")) {
        line.drop = std::atoi(drop->c_str());
      }
      g_stats.lines.push_back(line);
      continue;
    }
    if (element.tag == "economycolumns") {
      const std::string* gadget = Attr(element, "gadget");
      if (gadget == nullptr || gadget->find("%d") == std::string::npos) {
        uhc::Log(L"minUIStats: %ls: economyColumns needs gadget with %%d; ignored", g_file.c_str());
        continue;
      }
      g_economy.on = true;
      g_economy.pattern = Wide(Trim(*gadget));
      g_economy.skip = typeList(element, "skip");
      if (const std::string* lines = Attr(element, "lines")) {
        g_economy.lines = (std::max)(1, (std::min)(std::atoi(lines->c_str()), 8));
      }
      for (const auto& [name, field] : {std::pair<const char*, std::wstring*>{"inventorytitle", &g_economy.titles[0]},
                                        {"nurserytitle", &g_economy.titles[1]},
                                        {"autogathertitle", &g_economy.titles[2]},
                                        {"gatherersicon", &g_economy.gatherersIcon},
                                        {"nurseryicon", &g_economy.nurseryIcon},
                                        {"gathererscolour", &g_economy.gatherersColour}}) {
        if (const std::string* value = Attr(element, name)) {
          *field = Wide(Trim(*value));
        }
      }
      continue;
    }
    const bool columns = element.tag == "attackcolumns";
    if (columns || element.tag == "bigpanelrows") {
      const std::string* gadget = Attr(element, "gadget");
      if (gadget == nullptr || gadget->find("%d") == std::string::npos) {
        uhc::Log(L"minUIStats: %ls: %hs needs gadget with %%d; ignored", g_file.c_str(), element.tag.c_str());
        continue;
      }
      if (columns) {
        g_columns.on = true;
        g_columns.pattern = Wide(Trim(*gadget));
        for (const auto& [name, field] : {std::pair<const char*, std::wstring*>{"siegetitle", &g_columns.titles[0]},
                                          {"rangedtitle", &g_columns.titles[1]},
                                          {"handtitle", &g_columns.titles[2]},
                                          {"rangeicon", &g_columns.rangeIcon},
                                          {"healicon", &g_columns.healIcon},
                                          {"healtip", &g_columns.healTip},
                                          {"areaicon", &g_columns.areaIcon},
                                          {"rods", &g_columns.rods},
                                          {"ownnames", &g_columns.ownNames},
                                          {"bonuscolour", &g_columns.bonusColour}}) {
          if (const std::string* value = Attr(element, name)) {
            *field = Wide(Trim(*value));
          }
        }
      } else {
        g_big.on = true;
        g_big.pattern = Wide(Trim(*gadget));
      }
      g_big.keep = keepOnOverlap(element);
      if (const std::string* first = Attr(element, "first")) {
        g_big.first = std::atoi(first->c_str());
      }
      if (const std::string* count = Attr(element, "count")) {
        g_big.count = std::atoi(count->c_str());
      }
      if (const std::string* skip = Attr(element, "skip")) {
        static const struct { const char* name; std::uint32_t kind; } kKinds[] = {
            {"auto", kAuto}, {"name", kName}, {"hitpoints", kHitpoints}, {"grouphealth", kGroupHealth},
            {"resource", kResource}, {"gatherers", kGatherers}, {"rate", kRate}, {"speed", kSpeed},
            {"resists", kResists}, {"attacks", kAttack}, {"shownattacks", kShownAttack}, {"special", kSpecial},
            {"other", kOther}};
        g_big.skip = 0;
        for (const std::string& part : SplitList(*skip)) {
          bool known = false;
          for (const auto& kind : kKinds) {
            if (_stricmp(kind.name, part.c_str()) == 0) {
              g_big.skip |= kind.kind;
              known = true;
            }
          }
          if (!known) {
            uhc::Log(L"minUIStats: %ls: unknown skip kind %hs; ignored", g_file.c_str(), part.c_str());
          }
        }
      }
      g_big.count = g_big.count < 2 ? 2 : (g_big.count > 32 ? 32 : g_big.count);
      if (const std::string* stock = Attr(element, "stockrows")) {
        g_big.takeStock = _stricmp(Trim(*stock).c_str(), "take") == 0;
        if (!g_big.takeStock && _stricmp(Trim(*stock).c_str(), "keep") != 0) {
          uhc::Log(L"minUIStats: %ls: stockRows=\"%hs\" is not take or keep; keep used", g_file.c_str(), stock->c_str());
        }
      }
      if (const std::string* rof = Attr(element, "roficon")) {
        g_big.rofIcon = Wide(Trim(*rof));
      }
      if (const std::string* projectiles = Attr(element, "projectilesicon")) {
        g_big.projectilesIcon = Wide(Trim(*projectiles));
      }
      if (const std::string* from = Attr(element, "projectiles")) {
        g_projectilesData = _stricmp(Trim(*from).c_str(), "combat") != 0;
        if (g_projectilesData && _stricmp(Trim(*from).c_str(), "data") != 0) {
          uhc::Log(L"minUIStats: %ls: projectiles=\"%hs\" is not data or combat; data used", g_file.c_str(),
                   from->c_str());
        }
      }
      if (const std::string* zeros = Attr(element, "multiplierzeros")) {
        g_big.trimZeros = _stricmp(Trim(*zeros).c_str(), "keep") != 0;
        if (g_big.trimZeros && _stricmp(Trim(*zeros).c_str(), "drop") != 0) {
          uhc::Log(L"minUIStats: %ls: multiplierZeros=\"%hs\" is not drop or keep; drop used", g_file.c_str(),
                   zeros->c_str());
        }
      }
      if (const std::string* parentheses = Attr(element, "tipparentheses")) {
        g_big.unwrapIcons = _stricmp(Trim(*parentheses).c_str(), "keep") != 0;
        if (g_big.unwrapIcons && _stricmp(Trim(*parentheses).c_str(), "drop") != 0) {
          uhc::Log(L"minUIStats: %ls: tipParentheses=\"%hs\" is not drop or keep; drop used", g_file.c_str(),
                   parentheses->c_str());
        }
      }
      for (const auto& [name, field] : {std::pair<const char*, std::wstring*>{"roftip", &g_big.rofTip},
                                        {"projectilestip", &g_big.projectilesTip}}) {
        if (const std::string* tip = Attr(element, name)) {
          const std::wstring wide = Wide(*tip);
          const size_t at = wide.find(L"%s");
          if (!wide.empty() && (at == std::wstring::npos || wide.find(L'%', at + 2) != std::wstring::npos)) {
            uhc::Log(L"minUIStats: %ls: %hs=\"%hs\" needs one %%s (the number) and no other %%; the default used",
                     g_file.c_str(), name, tip->c_str());
          } else {
            *field = wide;  // empty: no such line
          }
        }
      }
      if (const std::string* abilities = Attr(element, "abilities")) {
        g_filterAbilities = _stricmp(Trim(*abilities).c_str(), "all") != 0;
      }
      continue;
    }
    uhc::Log(L"minUIStats: %ls: unknown element <%hs>; ignored", g_file.c_str(), element.tag.c_str());
  }
  for (Row& row : g_rows) {
    if (row.spill.empty()) {
      continue;
    }
    for (size_t j = 0; j < g_rows.size(); ++j) {
      if (&g_rows[j] != &row && _wcsicmp(g_rows[j].gadget.c_str(), row.spill.c_str()) == 0) {
        row.spillRow = static_cast<int>(j);
      }
    }
    if (row.spillRow < 0) {
      uhc::Log(L"minUIStats: %ls: spill=\"%ls\" is not the gadget of another row; ignored", g_file.c_str(),
               row.spill.c_str());
    }
  }
  return true;
}

// ---- The gadgets of the panel ----

struct Gadget {
  std::int32_t handle = 0;
  bool valid = false;
  bool shown = true;  // as far as the DLL knows: show and hide only on a change
  bool known = false;
  std::wstring text;
  std::uint32_t style = 0;
  std::wstring tip;
};

constexpr std::uint32_t kStockRows = 0x344;      // the selection panel's StackLabel0..2 handles (bind 0x9BB18F)
constexpr std::uint32_t kResourceLabel = 0x300;  // unitResourceLabel: shown, the attack rows start at StackLabel1

// A cell of the columns: a text gadget and the gadget its picture is drawn in.
struct Cell {
  Gadget text;
  Gadget icon;  // its `text` is the picture set last
};

// A column's title: the first of these gadgets in which it fits.
struct Title {
  Gadget name;
  Gadget mid;    // optional: one line, a size smaller
  Gadget small;  // optional: the smallest font, in two lines when the title has two words
};

struct Column {
  Title title;
  Title economyTitle;  // optional: an economy column's own title, as wide as the column
  Cell damage;
  Cell traits[kCells];
  Cell bonuses[kCells];
  std::vector<Cell> lines;  // <economyColumns>
};

struct PanelGadgets {
  char* panel = nullptr;
  std::int32_t typeNameHandle = 0;
  std::vector<Gadget> rows;  // g_rows order
  std::vector<Gadget> big;   // the bigPanelRows block, consecutive gadgets
  std::vector<std::int32_t> avoid;  // the <avoid> gadgets this layout has
  std::vector<Gadget> stock;        // StackLabel0..2 ([panel+344h+i*4]), written by the key with stockRows="take"
  std::vector<std::int32_t> labels; // the <stockLabel> gadgets, in g_labels order (0 when the layout lacks one)
  struct ReplaceState {
    int row = -1;                       // its index in g_rows, or -1
    std::vector<std::int32_t> stock;    // the original gadgets this layout has
    bool active = false;                // the row showed at the last full fill
  };
  std::vector<ReplaceState> replaces;  // in g_replaces order
  std::vector<Column> columns;         // <attackColumns>: kColumns, or none when the layout lacks one's name gadget
  std::vector<Cell> stats;             // <statColumn>
  std::vector<Cell> sides;             // its second cells, one per cell of `stats`, valid where the layout has one
  std::vector<Gadget> rods;            // <attackColumns rods>
  Gadget bigName, smallName, aside, asideSmall;  // <unitName>
  std::int32_t ownerColour = 0;        // <ownerColour>, or 0
  std::int32_t ownerBoard = 0;         // its board=, or 0
  std::int32_t nameStrip = 0;          // <unitName strip=>, or 0
  bool any = false;
  bool logged = false;  // the first fill with stack portraits in our rows' band was logged
};
PanelGadgets g_panel;

void* Manager() {
  const char* ui = *reinterpret_cast<const char* const*>(kUiManager);
  return ui == nullptr ? nullptr : Field<void*>(ui, 0x44);
}

std::int32_t Lookup(char* panel, const std::wstring& name) {
  BString text{nullptr};
  kBStringFromWide(&text, name.c_str());
  std::int32_t handle = 0;
  kGadgetByName(panel, &handle, &text, 1);
  kBStringFree(&text);
  return handle;
}

bool ValidHandle(std::int32_t handle) {
  return handle != *reinterpret_cast<const std::int32_t*>(kNoGadget) && handle != 0;
}

// The gadget object behind a handle, or null; the reference is released at once, as stock does.
void* GadgetObject(std::int32_t handle) {
  std::int32_t ref[2] = {0, 0};
  std::int32_t* result = kGadgetRef(ref, handle);
  void* gadget = reinterpret_cast<void*>(static_cast<std::intptr_t>(result[1]));
  if (gadget != nullptr) {
    kGadgetRelease(result[0]);
  }
  return gadget;
}

Gadget NamedGadget(char* panel, const std::wstring& name) {
  Gadget gadget;
  gadget.handle = Lookup(panel, name);
  gadget.valid = ValidHandle(gadget.handle);
  return gadget;
}

Cell NamedCell(char* panel, const std::wstring& name) {
  return {NamedGadget(panel, name), NamedGadget(panel, name + L"Icon")};
}

Title NamedTitle(char* panel, const std::wstring& base) {
  return {NamedGadget(panel, base + L"Name"), NamedGadget(panel, base + L"NameMid"), NamedGadget(panel, base + L"NameSmall")};
}

std::wstring Numbered(const std::wstring& pattern, int n) {
  std::wstring name = pattern;
  return name.replace(name.find(L"%d"), 2, std::to_wstring(n));
}

// Finds this panel's gadgets by name, once per panel (the panel's own type name handle tells a new panel at the
// same address).
void ResolvePanel(char* panel) {
  const std::int32_t typeName = Field<std::int32_t>(panel, 0x2E8);
  if (g_panel.panel == panel && g_panel.typeNameHandle == typeName) {
    return;
  }
  g_panel = PanelGadgets{};
  g_panel.panel = panel;
  g_panel.typeNameHandle = typeName;
  for (const Row& row : g_rows) {
    Gadget gadget;
    gadget.handle = Lookup(panel, row.gadget);
    gadget.valid = ValidHandle(gadget.handle);
    g_panel.any |= gadget.valid;
    g_panel.rows.push_back(gadget);
  }
  if (g_big.on) {
    for (int i = 0; i < g_big.count; ++i) {
      wchar_t name[160];
      swprintf_s(name, g_big.pattern.c_str(), g_big.first + i);
      Gadget gadget;
      gadget.handle = Lookup(panel, name);
      gadget.valid = ValidHandle(gadget.handle);
      if (!gadget.valid) {
        break;
      }
      g_panel.big.push_back(gadget);
    }
    g_panel.any |= !g_panel.big.empty();
  }
  if (g_columns.on) {
    for (int c = 0; c < kColumns; ++c) {
      const std::wstring base = Numbered(g_columns.pattern, c);
      Column column;
      column.title = NamedTitle(panel, base);
      if (!column.title.name.valid) {
        g_panel.columns.clear();
        break;
      }
      column.damage = NamedCell(panel, base + L"Damage");
      for (int i = 0; i < kCells; ++i) {
        column.traits[i] = NamedCell(panel, base + L"Trait" + std::to_wstring(i));
        column.bonuses[i] = NamedCell(panel, base + L"Bonus" + std::to_wstring(i));
      }
      if (g_economy.on) {
        column.economyTitle = NamedTitle(panel, Numbered(g_economy.pattern, c));
      }
      for (int i = 0; g_economy.on && i < g_economy.lines; ++i) {
        const Cell line = NamedCell(panel, Numbered(g_economy.pattern, c) + L"Line" + std::to_wstring(i));
        if (!line.text.valid) {
          break;
        }
        column.lines.push_back(line);
      }
      g_panel.columns.push_back(column);
    }
    g_panel.any |= !g_panel.columns.empty();
  }
  for (int i = 0; g_stats.on && i < g_stats.count; ++i) {
    const Cell cell = NamedCell(panel, Numbered(g_stats.pattern, i));
    if (!cell.text.valid) {
      break;
    }
    g_panel.stats.push_back(cell);
    g_panel.sides.push_back(g_stats.side.empty() ? Cell{} : NamedCell(panel, Numbered(g_stats.side, i)));
    g_panel.any = true;
  }
  if (!g_panel.columns.empty() && g_columns.rods.find(L"%d") != std::wstring::npos) {
    for (int i = 0; i < kColumns; ++i) {
      const Gadget rod = NamedGadget(panel, Numbered(g_columns.rods, i));
      if (!rod.valid) {
        break;
      }
      g_panel.rods.push_back(rod);
    }
  }
  if (g_name.on) {
    g_panel.bigName = NamedGadget(panel, g_name.big);
    for (const auto& [name, gadget] : {std::pair<const std::wstring*, Gadget*>{&g_name.small, &g_panel.smallName},
                                       {&g_name.aside, &g_panel.aside},
                                       {&g_name.asideSmall, &g_panel.asideSmall}}) {
      if (!name->empty()) {
        *gadget = NamedGadget(panel, *name);
        g_panel.any |= gadget->valid;
      }
    }
  }
  for (const auto& [name, handle] : {std::pair<const std::wstring*, std::int32_t*>{&g_ownerColour, &g_panel.ownerColour},
                                     {&g_ownerBoard, &g_panel.ownerBoard},
                                     {&g_name.strip, &g_panel.nameStrip}}) {
    const std::int32_t found = name->empty() ? 0 : Lookup(panel, *name);
    *handle = ValidHandle(found) ? found : 0;
  }
  for (const std::wstring& name : g_avoid) {
    const std::int32_t handle = Lookup(panel, name);
    if (ValidHandle(handle)) {
      g_panel.avoid.push_back(handle);
    }
  }
  if (g_big.takeStock) {
    for (int i = 0; i < 3; ++i) {
      Gadget gadget;
      gadget.handle = Field<std::int32_t>(panel, kStockRows + 4u * i);
      gadget.valid = ValidHandle(gadget.handle);
      g_panel.stock.push_back(gadget);
    }
  }
  for (const StockLabel& label : g_labels) {
    const std::int32_t handle = Lookup(panel, label.gadget);
    g_panel.labels.push_back(ValidHandle(handle) ? handle : 0);
  }
  for (const Replace& replace : g_replaces) {
    PanelGadgets::ReplaceState state;
    for (size_t i = 0; i < g_rows.size(); ++i) {
      if (_wcsicmp(g_rows[i].gadget.c_str(), replace.row.c_str()) == 0 && g_panel.rows[i].valid) {
        state.row = static_cast<int>(i);
      }
    }
    for (const std::wstring& name : replace.stock) {
      const std::int32_t handle = Lookup(panel, name);
      if (ValidHandle(handle)) {
        state.stock.push_back(handle);
      }
    }
    g_panel.replaces.push_back(state);
  }
  int rows = 0;
  for (const Gadget& g : g_panel.rows) {
    rows += g.valid ? 1 : 0;
  }
  uhc::Log(L"minUIStats: panel %p: %d of %u row gadgets, %u big panel row gadgets, %u attack columns, %u stat cells",
           panel, rows, static_cast<unsigned>(g_panel.rows.size()), static_cast<unsigned>(g_panel.big.size()),
           static_cast<unsigned>(g_panel.columns.size()), static_cast<unsigned>(g_panel.stats.size()));
}

void SetVisible(Gadget* gadget, bool visible) {
  void* manager = Manager();
  if (manager == nullptr || (gadget->known && gadget->shown == visible)) {
    return;
  }
  (visible ? kGadgetShow : kGadgetHide)(manager, gadget->handle);
  gadget->shown = visible;
  gadget->known = true;
}

// Writes the gadget's text (and style, when not 0, and help text) only when they changed.
void SetText(Gadget* gadget, const std::wstring& text, std::uint32_t style, const std::wstring& tip) {
  if (gadget->text == text && gadget->style == style && gadget->tip == tip && !gadget->text.empty()) {
    SetVisible(gadget, true);
    return;
  }
  void* object = GadgetObject(gadget->handle);
  if (object == nullptr) {
    return;
  }
  BString value{nullptr};
  kBStringFromWide(&value, text.c_str());
  if (style != 0) {
    VirtualAt<void(__thiscall*)(void*, std::uint32_t)>(object, 0x84)(object, style);
  }
  VirtualAt<void(__thiscall*)(void*, const BString*)>(object, 0x80)(object, &value);
  VirtualAt<void(__thiscall*)(void*)>(object, 0x54)(object);
  kBStringFree(&value);
  BString help{nullptr};
  kBStringFromWide(&help, tip.c_str());
  kBStringSet(reinterpret_cast<BString*>(static_cast<char*>(object) + kGadgetTip), &help);
  kBStringFree(&help);
  gadget->text = text;
  gadget->style = style;
  gadget->tip = tip;
  SetVisible(gadget, true);
}

void Hide(Gadget* gadget) {
  gadget->text.clear();
  SetVisible(gadget, false);
}

using SetTextureFn = void(__thiscall*)(void* gadget, const BString* path);
const auto kSetTexture = reinterpret_cast<SetTextureFn>(0x00638823);  // a new background drawable with that texture
constexpr std::uint32_t kGadgetBackground = 0x58;  // the background drawable (0x593B58 stores it)

// Shows a picture in a gadget: a texture path, or "TextureID(n)", the way the panels' own icon markup names a texture
// the engine loaded: then the drawable gets it by number, its vtable +78h (texture, -1), what the setter by path
// (+7Ch, 0x638883) ends in.
void SetPicture(Gadget* gadget, const std::wstring& picture, const std::wstring& tip) {
  if (!gadget->valid || picture.empty()) {
    return;
  }
  if (gadget->text != picture || gadget->tip != tip) {
    // GadgetObject asks for a text gadget: a picture's gadget is of the plain type.
    void* object = uhc::ui::Gadget(gadget->handle, uhc::ui::kAnyGadget);
    if (object == nullptr) {
      return;
    }
    if (gadget->text != picture) {
      static const std::wstring kById = L"TextureID(";
      const bool byId = picture.compare(0, kById.size(), kById) == 0;
      BString path{nullptr};
      kBStringFromWide(&path, byId ? L"ui\\ingame\\stat_icon_attack" : picture.c_str());
      // The layout's own drawable keeps its place and size: only its texture changes. A gadget the layout gave no
      // background gets a new one (0x638823).
      void* drawable = Field<void*>(object, kGadgetBackground);
      if (drawable == nullptr) {
        kSetTexture(object, &path);
        drawable = Field<void*>(object, kGadgetBackground);
      } else if (!byId) {
        VirtualAt<void(__thiscall*)(void*, const BString*, std::int32_t)>(drawable, 0x7C)(drawable, &path, -1);
      }
      if (byId && drawable != nullptr) {
        VirtualAt<void(__thiscall*)(void*, std::int32_t, std::int32_t)>(drawable, 0x78)(
            drawable, _wtoi(picture.c_str() + kById.size()), -1);
      }
      kBStringFree(&path);
    }
    BString help{nullptr};
    kBStringFromWide(&help, tip.c_str());
    kBStringSet(reinterpret_cast<BString*>(static_cast<char*>(object) + kGadgetTip), &help);
    kBStringFree(&help);
    gadget->text = picture;
    gadget->tip = tip;
  }
  SetVisible(gadget, true);
}

void SetCell(Cell* cell, const std::wstring& picture, const std::wstring& text, const std::wstring& tip) {
  if (cell->text.valid) {
    SetText(&cell->text, text, 0, tip);
  }
  SetPicture(&cell->icon, picture, tip);
}

void HideCell(Cell* cell) {
  if (cell->text.valid) {
    Hide(&cell->text);
  }
  if (cell->icon.valid) {
    SetVisible(&cell->icon, false);  // its picture stays set
  }
}

// A gadget the panel's own fill writes and shows each time (the original attack rows and labels): what the DLL
// knows of it is stale after every fill, so it is written again as if new.
void ForceText(Gadget* gadget, const std::wstring& text, std::uint32_t style, const std::wstring& tip) {
  gadget->text.clear();
  gadget->known = false;
  SetText(gadget, text, style, tip);
}

void ForceHide(Gadget* gadget) {
  gadget->known = false;
  Hide(gadget);
}

// A label of the original panel: only its text (and help text when one is given), not whether it shows.
void WriteLabel(std::int32_t handle, const std::wstring& text, const std::wstring& tip) {
  void* object = GadgetObject(handle);
  if (object == nullptr) {
    return;
  }
  BString value{nullptr};
  kBStringFromWide(&value, text.c_str());
  VirtualAt<void(__thiscall*)(void*, const BString*)>(object, 0x80)(object, &value);
  VirtualAt<void(__thiscall*)(void*)>(object, 0x54)(object);
  kBStringFree(&value);
  if (!tip.empty()) {
    BString help{nullptr};
    kBStringFromWide(&help, tip.c_str());
    kBStringSet(reinterpret_cast<BString*>(static_cast<char*>(object) + kGadgetTip), &help);
    kBStringFree(&help);
  }
}

// ---- The stack portraits and the <avoid> gadgets: where a row must not be drawn ----

// A gadget's rectangle in screen pixels: its top left point at +28h ({x, y} as fractions of the screen, then
// {x, y} in pixels at +30h / +34h) and its bottom right one at +38h (+40h / +44h), as 0x44B9D8 and the stack
// layout 0x4C8F49 read them. Every gadget of the screen uses the same space, whatever its parent.
struct Box {
  std::int32_t left = 0, top = 0, right = 0, bottom = 0;
  float screenHeight = 0.0f;  // the screen's height in pixels, from the gadget's top as pixels and as a fraction
};

// Any gadget behind a handle, buttons included (0x404296: the lookup 0x40423C with type mask 0; GadgetObject's
// 0x44900A asks for mask 10h, which a button does not have), released at once as the stack layout does (0x40431B).
using GadgetAnyFn = void*(__cdecl*)(std::int32_t handle);
const auto kGadgetAny = reinterpret_cast<GadgetAnyFn>(0x00404296);

bool g_anyLookup = false;  // 0x404296 holds the stock bytes

const char* AnyGadget(std::int32_t handle) {
  if (!g_anyLookup) {
    return nullptr;
  }
  void* object = kGadgetAny(handle);
  if (object != nullptr) {
    kGadgetRelease(handle);
  }
  return static_cast<const char*>(object);
}

bool GadgetBox(std::int32_t handle, Box* out) {
  if (!ValidHandle(handle)) {
    return false;
  }
  const char* object = AnyGadget(handle);
  if (object == nullptr) {
    return false;
  }
  *out = {Field<std::int32_t>(object, 0x30), Field<std::int32_t>(object, 0x34), Field<std::int32_t>(object, 0x40),
          Field<std::int32_t>(object, 0x44)};
  const float fy = Field<float>(object, 0x2C);  // the top as a fraction of the screen
  out->screenHeight = fy > 0.01f ? static_cast<float>(out->top) / fy : 0.0f;
  return out->right > out->left && out->bottom > out->top;
}

// About how wide one character of the panel's text font is, in pixels: the font follows the screen's height, not the
// gadget's (measured at 1920 x 1080: 38 characters and two icons, an icon counting as two, in 210 px, 4.9 px each).
// Below 1080 lines it does not shrink with it: at 1024 x 768 an attack row is as wide in pixels as at 1920 x 1080
// (an Escopetero's ranged row, 61 characters in 314 px, 5.1 px each).
float CharPixelsAt(float screenHeight) {
  return screenHeight > 0.0f ? 0.00452f * (std::max)(screenHeight, 1080.0f) : 0.217f * 23.0f;
}

float CharPixels(const Box& box) { return CharPixelsAt(box.screenHeight); }

// Shown, as the base show (0x447BBC) tests it before doing nothing: flag bits 0 and 1 of [gadget+0A4h] set, bit 7
// clear.
bool GadgetShown(std::int32_t handle) {
  if (!ValidHandle(handle)) {
    return false;
  }
  const char* object = AnyGadget(handle);
  const std::uint8_t flags = object == nullptr ? 0 : Field<std::uint8_t>(object, 0xA4);
  return (flags & 0x03) == 0x03 && (flags & 0x80) == 0;
}

constexpr std::uint32_t kStackPlaced = 0x2CC;     // the buttons the stack fill placed this fill {data, count}
constexpr std::uint32_t kStackBigIndex = 0x36C;   // the index of the current stack's Big0 in that list, or -1
constexpr std::uint32_t kStackBigBack = 0x324;    // unitStackButtonBigBackground
constexpr int kMaxStackButtons = 16;              // 9 small + Big0 in the stock fill

struct Blockers {
  std::vector<Box> stack;  // the portraits the panel shows now
  std::vector<Box> avoid;  // the <avoid> gadgets shown now
};

// The stack portraits as the selection panel's fill placed them earlier in this same fill (0x4C940E: the list
// [panel+2CCh] emptied, then one button per stack, at most 9; 0x4C8F49 centred them in buttonArea and showed
// them, with the big background around the current one), and the <avoid> gadgets that are shown.
void CollectBlockers(const char* panel, Blockers* out) {
  out->stack.clear();
  out->avoid.clear();
  if (g_stackReads) {
    const std::int32_t* placed = Field<const std::int32_t*>(panel, kStackPlaced);
    const std::int32_t count = Field<std::int32_t>(panel, kStackPlaced + 4);
    for (std::int32_t i = 0; placed != nullptr && i < count && i < kMaxStackButtons; ++i) {
      Box box;
      if (GadgetBox(placed[i], &box)) {
        out->stack.push_back(box);
      }
    }
    const std::int32_t big = Field<std::int32_t>(panel, kStackBigIndex);
    Box box;
    if (big >= 0 && big < count && GadgetBox(Field<std::int32_t>(panel, kStackBigBack), &box)) {
      out->stack.push_back(box);
    }
  }
  for (const std::int32_t handle : g_panel.avoid) {
    Box box;
    if (GadgetShown(handle) && GadgetBox(handle, &box)) {
      out->avoid.push_back(box);
    }
  }
}

// A portrait is an image that fills its rectangle: any common pixel blocks the row. A text gadget's rectangle is
// padded (the stock ones overlap each other by a few pixels): it blocks only a row it covers over more than half
// the row's height.
bool Blocked(const Gadget& gadget, const Blockers& blockers) {
  if (blockers.stack.empty() && blockers.avoid.empty()) {
    return false;
  }
  Box own;
  if (!GadgetBox(gadget.handle, &own)) {
    return false;
  }
  auto across = [&](const Box& other) {
    return (std::min)(own.right, other.right) - (std::max)(own.left, other.left);
  };
  auto down = [&](const Box& other) {
    return (std::min)(own.bottom, other.bottom) - (std::max)(own.top, other.top);
  };
  for (const Box& box : blockers.stack) {
    if (across(box) > 0 && down(box) > 0) {
      return true;
    }
  }
  for (const Box& box : blockers.avoid) {
    if (across(box) > 0 && 2 * down(box) > own.bottom - own.top) {
      return true;
    }
  }
  return false;
}

// Once per panel, the first time the portraits cover one of our rows: where they are, for the log.
void LogBlocked(const Blockers& blockers, const std::wstring& names) {
  if (g_panel.logged) {
    return;
  }
  g_panel.logged = true;
  std::wstring boxes;
  for (const Box& box : blockers.stack) {
    wchar_t text[64];
    swprintf_s(text, L" %d,%d-%d,%d", box.left, box.top, box.right, box.bottom);
    boxes += text;
  }
  uhc::Log(L"minUIStats: %u stack portraits (px%ls) and %u avoid gadgets shown; hidden for them:%ls",
           static_cast<unsigned>(blockers.stack.size()), boxes.c_str(), static_cast<unsigned>(blockers.avoid.size()),
           names.c_str());
}

// ---- The mirrored stat panel rows ----

struct StatRow {
  std::uint32_t labelStyle = 0;
  std::wstring label;
  std::wstring value;
  std::wstring tip;
  bool labelSet = false;
  bool valueSet = false;
  const char* action = nullptr;  // an attack row matched with its action (MarkAttacks)
  size_t compactEnd = std::wstring::npos;  // an attack row: the end of its damage, ROF and projectiles (MarkAttacks)
};

constexpr int kVtableSlots = 128;
void* g_stageLabel = nullptr;
void* g_stageValue = nullptr;
StatRow g_current;
std::vector<StatRow> g_stat;
void* g_vtableCopy[kVtableSlots];
const void* g_vtableOf = nullptr;

std::wstring BStringText(const void* field) {
  const wchar_t* text = *reinterpret_cast<const wchar_t* const*>(field);
  return text == nullptr ? std::wstring() : std::wstring(text);
}

void FinishRow() {
  if (!g_current.labelSet && !g_current.valueSet) {
    return;
  }
  g_current.tip = BStringText(static_cast<char*>(g_stageLabel) + kGadgetTip);
  g_stat.push_back(g_current);
  g_current = StatRow{};
}

// The staging gadgets' vtable entries while the fill runs (thiscall: ECX = the gadget, the callee pops the
// arguments, as __fastcall with the EDX slot unused does).
void __fastcall RecordStyle(void* gadget, void*, std::uint32_t style) {
  if (gadget == g_stageLabel) {
    if (g_current.labelSet || g_current.valueSet) {
      FinishRow();
    }
    g_current.labelStyle = style;
  }
}

void __fastcall RecordText(void* gadget, void*, const BString* text) {
  const std::wstring copy = text == nullptr || text->text == nullptr ? std::wstring() : std::wstring(text->text);
  if (gadget == g_stageLabel) {
    if (g_current.labelSet) {
      FinishRow();
    }
    g_current.label = copy;
    g_current.labelSet = true;
  } else if (gadget == g_stageValue) {
    g_current.value = copy;
    g_current.valueSet = true;
  }
}

void __fastcall RecordRefresh(void*, void*) {}
void __fastcall RecordShow(void*, void*, std::int32_t) {}

// The fill's rows for the selection, as the normal interface's stat panel would show them; false if it could not
// run. The fill writes row i into the gadgets of handles [panel+174h+i*4] / [panel+198h+i*4] and reads nothing
// else of its panel; here every row points to the same two staging gadgets, whose text, style, refresh and
// show calls are recorded instead of done while it runs.
bool MirrorStatRows(const char* selection) {
  std::int32_t staging[2];
  if (g_panel.big.size() >= 2) {
    staging[0] = g_panel.big[0].handle;
    staging[1] = g_panel.big[1].handle;
  } else if (g_panel.columns.size() >= 2) {
    staging[0] = g_panel.columns[0].title.name.handle;
    staging[1] = g_panel.columns[1].title.name.handle;
  } else {
    return false;
  }
  void* label = GadgetObject(staging[0]);
  void* value = GadgetObject(staging[1]);
  if (label == nullptr || value == nullptr || label == value) {
    return false;
  }
  const void* vtable = *static_cast<void**>(label);
  if (vtable != *static_cast<void**>(value)) {
    return false;
  }
  if (g_vtableOf != vtable) {
    std::memcpy(g_vtableCopy, vtable, sizeof(g_vtableCopy));
    g_vtableCopy[0x54 / 4] = reinterpret_cast<void*>(&RecordRefresh);
    g_vtableCopy[0x58 / 4] = reinterpret_cast<void*>(&RecordShow);
    g_vtableCopy[0x80 / 4] = reinterpret_cast<void*>(&RecordText);
    g_vtableCopy[0x84 / 4] = reinterpret_cast<void*>(&RecordStyle);
    g_vtableOf = vtable;
  }
  char panel[kStatRowValues + 4 * kStatRows] = {};
  for (int i = 0; i < kStatRows; ++i) {
    *reinterpret_cast<std::int32_t*>(panel + kStatRowLabels + 4 * i) = staging[0];
    *reinterpret_cast<std::int32_t*>(panel + kStatRowValues + 4 * i) = staging[1];
  }
  // The staging gadgets' help texts, which the fill overwrites, are put back after.
  const std::wstring labelTip = BStringText(static_cast<char*>(label) + kGadgetTip);
  const std::wstring valueTip = BStringText(static_cast<char*>(value) + kGadgetTip);
  g_stageLabel = label;
  g_stageValue = value;
  g_current = StatRow{};
  g_stat.clear();
  *static_cast<const void**>(label) = g_vtableCopy;
  *static_cast<const void**>(value) = g_vtableCopy;
  g_uhcMinUiForceFill = 1;
  kStatFill(panel, selection);
  g_uhcMinUiForceFill = 0;
  FinishRow();
  *static_cast<const void**>(label) = vtable;
  *static_cast<const void**>(value) = vtable;
  for (const auto& [object, tip] : {std::pair<void*, const std::wstring*>{label, &labelTip}, {value, &valueTip}}) {
    BString help{nullptr};
    kBStringFromWide(&help, tip->c_str());
    kBStringSet(reinterpret_cast<BString*>(static_cast<char*>(object) + kGadgetTip), &help);
    kBStringFree(&help);
  }
  g_stageLabel = g_stageValue = nullptr;
  return true;
}

struct KindStrings {
  std::wstring hitpoints, speed, resists, gatherers;
  bool loaded = false;
} g_strings;

void LoadKindStrings() {
  if (g_strings.loaded) {
    return;
  }
  g_strings.hitpoints = StringById(24320);  // "Hitpoints:" (0x4D750E)
  g_strings.speed = StringById(24323);      // "Speed:" (0x69B21C)
  g_strings.resists = StringById(35758);    // "Resists:" (0x69B3DF)
  g_strings.gatherers = StringById(34986);  // "Gatherers:" (0x69AED2)
  g_strings.loaded = !g_strings.hitpoints.empty();
}

std::uint32_t Classify(const StatRow& row, size_t index) {
  if (index == 0) {
    return kName;
  }
  if (row.labelStyle == kAttackStyle) {
    return kAttack;
  }
  if (row.label == g_strings.hitpoints) {
    return kHitpoints;
  }
  if (row.label == g_strings.speed) {
    return kSpeed;
  }
  if (row.label == g_strings.resists) {
    return kResists;
  }
  if (row.label == g_strings.gatherers) {
    return kGatherers;
  }
  if (row.label == L"Group Health") {  // a literal in the exe (0xC36838)
    return kGroupHealth;
  }
  if (row.value.size() >= 2 && row.value.compare(row.value.size() - 2, 2, L"/s") == 0) {
    return kRate;
  }
  if (row.label.find(L"<icon=\"(32)") != std::wstring::npos) {
    return kResource;  // "%s (<icon="(32)(%S)">):" with a held amount
  }
  return kOther;
}

// The stat panel fill stops at its 9th row (0x4D7957: cmp ebx,9 / jge): a unit with more attacks than rows left
// loses the last ones. They are added after the fill's last attack row, from the same list (0x487EEE, every action
// it gives, as the fill writes a row for each) and in the fill's own format (AttackRow).
void AddOverflowAttacks(const char* unit, std::vector<std::uint32_t>* kinds, size_t* lastAttack) {
  if (!g_attackReads || unit == nullptr || g_stat.size() < static_cast<size_t>(kStatRows)) {
    return;
  }
  size_t written = 0;
  for (const std::uint32_t kind : *kinds) {
    written += kind == kAttack ? 1 : 0;
  }
  const std::vector<const char*> actions = Attacks(unit, true, false);  // as the fill lists them; MarkAttacks filters
  size_t at = *lastAttack;
  for (size_t i = written; i < actions.size() && i < 32; ++i) {
    StatRow row;
    if (!AttackRow(unit, actions[i], &row.label, &row.value)) {
      break;
    }
    row.labelStyle = kAttackStyle;
    row.labelSet = row.valueSet = true;
    g_stat.insert(g_stat.begin() + static_cast<std::ptrdiff_t>(at), row);
    kinds->insert(kinds->begin() + static_cast<std::ptrdiff_t>(at), kAttack);
    *lastAttack = ++at;
  }
}

// The text without its markup (<icon=...> and the like).
std::wstring StripMarkup(const std::wstring& text) {
  std::wstring out;
  bool tag = false;
  for (const wchar_t c : text) {
    if (c == L'<') {
      tag = true;
    } else if (c == L'>') {
      tag = false;
    } else if (!tag) {
      out += c;
    }
  }
  return out;
}

// Characters on screen, an icon counting as the characters its width takes (IconSize + 1 pixels: 17 px, about three
// and a half characters, at 1920 x 1080).
size_t VisibleLength(const std::wstring& text) {
  size_t icons = 0;
  for (size_t at = text.find(L"<icon"); at != std::wstring::npos; at = text.find(L"<icon", at + 1)) {
    ++icons;
  }
  const float perIcon = static_cast<float>(IconSize() + 1) / CharPixelsAt(static_cast<float>(ScreenHeight()));
  return StripMarkup(text).size() + static_cast<size_t>(std::ceil(perIcon * static_cast<float>(icons)));
}

// About how many characters of the stat font fit one line of the gadget (CharPixels, with 10 % to spare).
size_t LineBudget(const Gadget& gadget) {
  Box box;
  if (!GadgetBox(gadget.handle, &box) || box.bottom <= box.top) {
    return 30;
  }
  return static_cast<size_t>(0.9f * static_cast<float>(box.right - box.left) / CharPixels(box));
}

// A row in short form, for the last gadget when the rows outnumber the gadgets: an attack's name and damage (its
// value up to the first icon), any other row's label and value. With `withRof`, an attack keeps what MarkAttacks put
// after its damage too (its ROF and projectiles), which a row too long for its column shows when that fits.
std::wstring Compact(const StatRow& row, bool withRof = false) {
  if (row.labelStyle != kAttackStyle) {
    return row.value.empty() ? row.label : row.label + L" " + row.value;
  }
  const size_t icon = row.value.find(L'>');
  std::wstring name = row.label;
  if (!name.empty() && name.back() == L':') {
    name.pop_back();
  }
  if (withRof && row.compactEnd != std::wstring::npos && row.compactEnd <= row.value.size()) {
    return name + L" " + row.value.substr(0, row.compactEnd);
  }
  return name + L" " + (icon == std::wstring::npos ? row.value : row.value.substr(0, icon + 1));
}

// Every icon of a row at the minimized panel's icon size: the stat panel fill writes "(16)" icons (0xBA2100), the
// minimized block "(10)" ones (0xC36508), and both kinds of rows share the panel.
std::wstring NormaliseIcons(const std::wstring& text) {
  static const std::wstring kOpen = L"<icon=\"(";
  std::wstring out = text;
  for (size_t at = out.find(kOpen); at != std::wstring::npos; at = out.find(kOpen, at + 1)) {
    const size_t start = at + kOpen.size();
    const size_t close = out.find(L')', start);
    if (close == std::wstring::npos) {
      break;
    }
    out.replace(start, close - start, std::to_wstring(IconSize()));
  }
  return out;
}

// The multipliers of a text without the zeros that end their decimals: "1.50x" is "1.5x", "2.00x" is "2x", "1.25x"
// stays (a number with a decimal point right before an x or X that ends a word, as the rows' ", %.2fx <icon>" and the
// help text's "%1.2fX Bonus Damage" write them).
std::wstring TrimMultipliers(const std::wstring& text) {
  std::wstring out;
  out.reserve(text.size());
  for (size_t i = 0; i < text.size(); ++i) {
    const wchar_t c = text[i];
    const bool endsWord = i + 1 == text.size() || text[i + 1] == L' ' || text[i + 1] == L'<';
    if ((c == L'x' || c == L'X') && endsWord && !out.empty() && iswdigit(out.back())) {
      size_t digits = out.size();
      while (digits > 0 && iswdigit(out[digits - 1])) {
        --digits;
      }
      if (digits >= 2 && out[digits - 1] == L'.' && iswdigit(out[digits - 2])) {
        size_t end = out.size();
        while (end > digits && out[end - 1] == L'0') {
          --end;
        }
        out.erase(end == digits ? digits - 1 : end);
      }
    }
    out += c;
  }
  return out;
}

// One help text line of the key: `format` with the number for its %s, then " <icon>" (no parentheses).
std::wstring TipLine(const std::wstring& format, const std::wstring& number, const std::wstring& icon) {
  const size_t at = format.find(L"%s");
  if (format.empty() || at == std::wstring::npos) {
    return L"";
  }
  std::wstring line = ExpandStrings(format.substr(0, at) + number + format.substr(at + 2));
  if (!icon.empty()) {
    line += L" <icon=\"(16)(" + icon + L")\">";
  }
  return line;
}

// A help text without the parentheses around its icons, nor around the name right after an icon: the game's lines
// "11 <icon> (Ranged) Damage" (string 42226, "%1s (%2s) Damage"), "1.5X Bonus Damage against <icon> (<color>Maneuver
// Unit</color>)" (42229 and 42230, "... against %2s (%3s)") and "Resists 20% of Ranged (<icon>) Damage" (42223) read
// "11 <icon> Ranged Damage", "... against <icon> Maneuver Unit" and "... of Ranged <icon> Damage". A pair is removed
// only when it holds no other parenthesis and does not run past the line (the next "<ttf>").
std::wstring UnwrapIcons(const std::wstring& text) {
  static const std::wstring kOpen = L"<icon=\"";
  std::wstring out = text;
  for (size_t at = out.find(kOpen); at != std::wstring::npos; at = out.find(kOpen, at + 1)) {
    const size_t end = out.find(L"\">", at);
    if (end == std::wstring::npos) {
      break;
    }
    const size_t after = end + 2;
    size_t before = at;  // "(<icon>)": the icon alone in its pair
    while (before > 0 && out[before - 1] == L' ') {
      --before;
    }
    size_t close = after;
    while (close < out.size() && out[close] == L' ') {
      ++close;
    }
    if (before > 0 && out[before - 1] == L'(' && close < out.size() && out[close] == L')') {
      out.erase(close, 1);
      out.erase(before - 1, 1);
      at = before - 1;
      continue;
    }
    if (close < out.size() && close > after && out[close] == L'(') {  // "<icon> (name)": the name after the icon
      const size_t shut = out.find(L')', close + 1);
      const size_t line = out.find(L"<ttf>", close + 1);
      const size_t nested = out.find(L'(', close + 1);
      if (shut != std::wstring::npos && (line == std::wstring::npos || shut < line) &&
          (nested == std::wstring::npos || nested > shut)) {
        out.erase(shut, 1);
        out.erase(close, 1);
      }
    }
  }
  return out;
}

// What starts each bulleted line of a help text the fill builds: 0x4C5076(text, line, 1, 0) puts "<ttf><ttb>" before
// the line (0x4C50B0); with its fourth argument 1, "<ttf><ttr>" (0x4C8F35), a red line; with both 0, "<ttf><tti>".
const std::wstring kTipLine = L"<ttf><ttb>";

// The attack rows of the fill (and the ones AddOverflowAttacks added), matched in order with the attack list they
// come from (0x487EEE, every listed action, as the fill writes one row per action): a row of an ability action the
// unit cannot use is dropped (ActionEnabled), the others get the minimized panel's icon size and, with rofIcon,
// the action's ROF after the damage: "Ranged ATK:  23 <ranged> 3 <rof> 12 <range>, 3x <cavalry>", and with
// projectilesIcon the projectiles it fires before its reload after that, when above 1 ("4 <cylinder>"); their help
// text gets the same two numbers as lines of their own. The row's label must be the action's name; at the first
// that is not, the matching stops (rows left as written, less the multipliers' zeros).
void MarkAttacks(const char* unit, std::vector<std::uint32_t>* kinds) {
  const std::vector<const char*> actions = Attacks(unit, true, false);
  const float speed = uhc::unitinfo::AttackSpeed(unit) * uhc::unitinfo::PassiveAttackRate(unit);
  size_t next = 0;
  for (size_t i = 0; i < g_stat.size(); ++i) {
    if ((*kinds)[i] != kAttack) {
      continue;
    }
    StatRow& row = g_stat[i];
    row.value = NormaliseIcons(row.value);
    if (g_big.trimZeros) {
      row.value = TrimMultipliers(row.value);
      row.tip = TrimMultipliers(row.tip);
    }
    if (g_big.unwrapIcons) {
      row.tip = UnwrapIcons(row.tip);
    }
    const std::wstring shown = StripMarkup(row.label);
    if (shown.find_first_not_of(L" :") == std::wstring::npos) {
      (*kinds)[i] = kDropped;  // nothing to read: a blank line in the panel
    }
    if (next >= actions.size()) {
      break;
    }
    const char* action = actions[next++];
    const std::wstring name = ActionDisplayName(action);
    if (row.label != name + L":") {
      break;
    }
    if (name.empty() || !ActionEnabled(unit, action)) {  // a nameless action's row is a blank line
      (*kinds)[i] = kDropped;
      continue;
    }
    row.action = action;
    const float rof = static_cast<float>(Field<std::int32_t>(action, 0x34)) / 1000.0f / speed;
    const size_t icon = row.value.find(L"\">");
    if (icon == std::wstring::npos) {
      continue;
    }
    wchar_t size[16];
    swprintf_s(size, L"(%d)", IconSize());
    size_t at = icon + 2;  // after the damage and its icon
    std::wstring tipLines;
    if (!g_big.rofIcon.empty() && rof > 0.0f) {
      const std::wstring text = L" " + Number(rof) + L" <icon=\"" + size + L"(" + g_big.rofIcon + L")\">";
      row.value.insert(at, text);
      at += text.size();
      const std::wstring line = TipLine(g_big.rofTip, Number(rof), g_big.rofIcon);
      tipLines += line.empty() ? L"" : kTipLine + line;
    }
    const int projectiles = g_big.projectilesIcon.empty() ? 1 : ProjectilesPerReload(unit, action);
    if (projectiles > 1) {
      const std::wstring text =
          L" " + std::to_wstring(projectiles) + L" <icon=\"" + size + L"(" + g_big.projectilesIcon + L")\">";
      row.value.insert(at, text);
      at += text.size();
      const std::wstring line = TipLine(g_big.projectilesTip, std::to_wstring(projectiles), g_big.projectilesIcon);
      tipLines += line.empty() ? L"" : kTipLine + line;
    }
    row.compactEnd = at;
    if (!tipLines.empty()) {
      // After the game's first bulleted line (the damage), as the numbers follow the damage in the row; at the end
      // when the help text has no such line.
      const size_t first = row.tip.find(kTipLine);
      const size_t next = first == std::wstring::npos ? first : row.tip.find(L"<ttf>", first + kTipLine.size());
      if (next == std::wstring::npos) {
        row.tip += tipLines;
      } else {
        row.tip.insert(next, tipLines);
      }
    }
  }
}

// What the key writes into the original attack rows this fill (stockRows="take"), written again after each fill of
// the panel, which rewrites them, until the next selection change or refresh.
struct StockWrite {
  bool show = false;
  std::wstring text;
  std::uint32_t style = 0;
  std::wstring tip;
};
std::vector<StockWrite> g_stockPlan;

void ApplyStockPlan() {
  for (size_t i = 0; i < g_stockPlan.size() && i < g_panel.stock.size(); ++i) {
    Gadget& gadget = g_panel.stock[i];
    if (!gadget.valid) {
      continue;
    }
    if (g_stockPlan[i].show) {
      ForceText(&gadget, g_stockPlan[i].text, g_stockPlan[i].style, g_stockPlan[i].tip);
    } else {
      ForceHide(&gadget);
    }
  }
}

constexpr std::uint32_t kResistsValue = 0x2FC;  // the selection panel's unitResistsValue handle

// The minimized block's resists value is the stock armor as "%.2f %s" (0x698C41..): "0.30 <ranged>". The key writes
// it as the armor items do, a percent stuck to the value, and with multiarmor (a proto with an armor per damage type)
// every armor above 0: "30% <hand>  20% <ranged>". Another DLL's armor text there (g_armorOther) is left as it is.
void ApplyResists(const char* unit) {
  unsigned char types[8];
  float values[8];
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  const std::int32_t handle = Field<std::int32_t>(g_panel.panel, kResistsValue);
  if (g_armorOther || proto == nullptr || !ValidHandle(handle) || !GadgetShown(handle)) {
    return;
  }
  int n = uhc::unitinfo::Armors(proto, types, values, 8);
  if (n == 0) {  // no multiarmor, or no armor above 0: the stock armor, as the game shows it
    types[0] = Field<std::uint8_t>(proto, 0x1D3);
    values[0] = Field<float>(proto, 0xC4);
    n = 1;
  }
  std::vector<std::pair<unsigned char, float>> armors;
  for (int i = 0; i < n; ++i) {
    armors.emplace_back(types[i], values[i]);
  }
  std::sort(armors.begin(), armors.end());  // by damage type: hand, ranged, siege, then the mod's own
  std::wstring text;
  for (const auto& [type, armor] : armors) {
    text += (text.empty() ? L"" : L"  ") + Percent(armor) + TypeIcon(type);
  }
  WriteLabel(handle, text, L"");
}

// <replace>: the original gadgets of a row the key shows are hidden again after the panel's own fill showed them.
void ApplyReplaces() {
  void* manager = Manager();
  if (manager == nullptr) {
    return;
  }
  for (const auto& state : g_panel.replaces) {
    if (state.active) {
      for (const std::int32_t handle : state.stock) {
        kGadgetHide(manager, handle);
      }
    }
  }
}

// The <stockLabel> texts, while the original panel shows those labels.
void ApplyStockLabels(const char* unit) {
  ApplyResists(unit);
  for (size_t i = 0; i < g_labels.size() && i < g_panel.labels.size(); ++i) {
    if (g_panel.labels[i] != 0 && GadgetShown(g_panel.labels[i])) {
      std::wstring tip = g_labels[i].tip;
      if (!tip.empty() && tip[0] == L'\x01') {
        tip = StringById(_wtoi(tip.c_str() + 1));
        while (!tip.empty() && (tip.back() == L':' || tip.back() == L' ')) {
          tip.pop_back();
        }
      }
      WriteLabel(g_panel.labels[i], ExpandStrings(g_labels[i].text), ExpandStrings(tip));
    }
  }
}

// An original attack row (its gadget spans the panel to its right edge) too long for its line: the multipliers at its
// end go, last first, until it fits, and " (+N)" says how many; the help text lists them all. At 1920 x 1080 every
// row tested fits; at 1024 x 768 the font is relatively wider and an Escopetero's three multipliers reach the edge.
std::wstring FitMultipliers(const std::wstring& text, const Gadget& gadget) {
  Box box;
  if (!GadgetBox(gadget.handle, &box) || box.right <= box.left) {
    return text;
  }
  const size_t budget = static_cast<size_t>(static_cast<float>(box.right - box.left) / CharPixels(box));
  if (VisibleLength(text) <= budget) {
    return text;
  }
  // Where each multiplier begins: ", " then a digit, up to an x right after a digit (", 1.25x <icon>").
  std::vector<size_t> starts;
  for (size_t at = text.find(L", "); at != std::wstring::npos; at = text.find(L", ", at + 1)) {
    size_t i = at + 2;
    if (i >= text.size() || !iswdigit(text[i])) {
      continue;
    }
    while (i < text.size() && (iswdigit(text[i]) || text[i] == L'.')) {
      ++i;
    }
    if (i < text.size() && (text[i] == L'x' || text[i] == L'X')) {
      starts.push_back(at);
    }
  }
  for (size_t dropped = 1; dropped <= starts.size(); ++dropped) {
    const std::wstring shorter = text.substr(0, starts[starts.size() - dropped]) + L" (+" +
                                 std::to_wstring(dropped) + L")";
    if (VisibleLength(shorter) <= budget || dropped == starts.size()) {
      return shorter;
    }
  }
  return text;
}

// The help text of a row shown in short form: the game's own help text of the row (an attack's damage, range, area
// and multipliers, worded, with the key's ROF and projectiles lines), or the whole row as text when it has none.
// `first`: the help text starts with it (otherwise a plain row goes on a line of its own).
std::wstring FullTip(const StatRow& row, bool first) {
  if (!row.tip.empty()) {
    return row.tip;
  }
  return (first ? L"" : L"\n") + StripMarkup(row.label + L" " + row.value);
}

bool FillBigRows(const char* selection, const char* unit, bool minimizedBlock, const Blockers& blockers,
                 std::wstring* blockedNames) {
  const bool take = g_big.takeStock && minimizedBlock && g_panel.stock.size() == 3;
  g_stockPlan.clear();
  if (!MirrorStatRows(selection)) {
    for (Gadget& gadget : g_panel.big) {
      Hide(&gadget);
    }
    return false;  // the original attack rows stay as the panel wrote them
  }
  LoadKindStrings();
  std::uint32_t skip = g_big.skip;
  bool resourceShown = false;
  std::vector<std::uint32_t> kinds;
  size_t lastAttack = 0;
  for (size_t i = 0; i < g_stat.size(); ++i) {
    kinds.push_back(Classify(g_stat[i], i));
    resourceShown |= kinds.back() == kResource;
    if (kinds.back() == kAttack) {
      lastAttack = i + 1;
    }
  }
  AddOverflowAttacks(unit, &kinds, &lastAttack);
  MarkAttacks(unit, &kinds);
  if (skip & kAuto) {
    // What the minimized block shows itself (0x6987D7..0x69A60F): the owner, hit points, resists, the resource held,
    // the AutoGather rate, the special attacks inline, and the first three rows of attacks less the resource row.
    // With stockRows="take" the key writes those attack and special rows itself, from the first original row on.
    skip |= minimizedBlock ? (kName | kHitpoints | kResists | kResource | kRate | kShownAttack | kSpecial) : kName;
  }
  if (take) {
    skip &= ~(kShownAttack | kSpecial);
  }
  skip |= kDropped;
  int shownAttacks = (skip & kShownAttack) ? (resourceShown ? 2 : 3) : 0;
  // The rows to show, in order.
  std::vector<const StatRow*> rows;
  for (size_t i = 0; i < g_stat.size(); ++i) {
    std::uint32_t kind = kinds[i];
    if (kind == kOther && lastAttack != 0 && i >= lastAttack) {
      kind = kSpecial;
    }
    if (kind == kAttack && shownAttacks > 0) {
      --shownAttacks;
      continue;
    }
    const std::wstring visible = StripMarkup(g_stat[i].label + g_stat[i].value);
    if (!(skip & kind) && visible.find_first_not_of(L" :") != std::wstring::npos) {
      rows.push_back(&g_stat[i]);  // a row with nothing to read would be a blank line
    }
  }
  // The gadgets the rows go into, in order: with stockRows="take", the original attack rows the minimized block
  // used (StackLabel0..2, from StackLabel1 when it showed a resource row), then the bigPanelRows block. A block
  // gadget under a stack portrait or a shown <avoid> gadget is left empty, and the rows go on in the next one; the
  // original rows are never covered (they are the panel's own lines).
  struct Slot {
    Gadget* gadget;
    int stock;  // its StackLabel index, or -1
  };
  std::vector<Slot> free;
  if (take) {
    g_stockPlan.assign(3, StockWrite{});
    // The block's resource row (its own gadgets, on the first line) moved its attacks down one line; a shown but
    // empty resource label (seen on cavalry) does not count, so both tests.
    const bool resourceRow = resourceShown && GadgetShown(Field<std::int32_t>(g_panel.panel, kResourceLabel));    for (int i = resourceRow ? 1 : 0; i < 3; ++i) {
      if (g_panel.stock[i].valid) {
        free.push_back({&g_panel.stock[i], i});
      }
    }
  }
  // An original row too long for its column (a Villero's ranged row with five multipliers reaches x ~600) runs under
  // the block gadget on its line: that gadget is left empty, and the rows go on in the next one (CharPixels per
  // character, an icon counting as two).
  std::vector<std::pair<Box, size_t>> stockLines;
  for (size_t n = 0; n < free.size() && n < rows.size(); ++n) {
    Box box;
    if (GadgetBox(free[n].gadget->handle, &box)) {
      stockLines.emplace_back(box, VisibleLength(rows[n]->label + L"  " + rows[n]->value));
    }
  }
  auto runsUnder = [&](const Gadget& gadget) {
    Box box;
    if (!GadgetBox(gadget.handle, &box)) {
      return false;
    }
    const int middle = (box.top + box.bottom) / 2;
    for (const auto& [line, chars] : stockLines) {
      if (middle > line.top && middle < line.bottom && box.left > line.left &&
          static_cast<float>(chars) * CharPixels(line) > static_cast<float>(box.left - line.left)) {
        return true;
      }
    }
    return false;
  };
  for (size_t k = 0; k < g_panel.big.size(); ++k) {
    if (runsUnder(g_panel.big[k])) {
      Hide(&g_panel.big[k]);
      continue;
    }
    if (!g_big.keep && Blocked(g_panel.big[k], blockers)) {
      Hide(&g_panel.big[k]);
      wchar_t name[160];
      swprintf_s(name, g_big.pattern.c_str(), g_big.first + static_cast<int>(k));
      *blockedNames += L" " + std::wstring(name);
    } else {
      free.push_back({&g_panel.big[k], -1});
    }
  }
  auto write = [](const Slot& slot, const std::wstring& text, std::uint32_t style, const std::wstring& tip) {
    if (slot.stock >= 0) {
      g_stockPlan[slot.stock] = {true, text, style, tip};
    } else {
      SetText(slot.gadget, text, style, tip);
    }
  };
  for (size_t n = 0; n < free.size(); ++n) {
    if (n >= rows.size()) {
      if (free[n].stock < 0) {
        Hide(free[n].gadget);
      }
      continue;  // an original row left empty stays hidden (its plan entry)
    }
    const StatRow& row = *rows[n];
    const std::uint32_t style = row.labelStyle == kAttackStyle ? kAttackStyle : kLabelStyle;
    if (n + 1 == free.size() && rows.size() > free.size()) {
      // One line: as many short rows as fit the gadget (a formatText wraps a longer text and centres it, which
      // would show a middle line), then "+N more"; the help text lists them all.
      const size_t budget = LineBudget(*free[n].gadget);
      std::wstring text;
      std::wstring tip;
      size_t shown = 0;
      for (size_t r = n; r < rows.size(); ++r) {
        const std::wstring part = Compact(*rows[r]);
        const size_t left = rows.size() - r - 1;
        const std::wstring more = left == 0 ? L"" : L" +" + std::to_wstring(left) + L" more";
        if (shown == 0 || VisibleLength(text + L"   " + part + more) <= budget) {
          text += (text.empty() ? L"" : L"   ") + part;
          ++shown;
        } else {
          text += L" +" + std::to_wstring(rows.size() - r) + L" more";
          break;
        }
      }
      for (size_t r = n; r < rows.size(); ++r) {
        tip += FullTip(*rows[r], tip.empty());
      }
      write(free[n], text, style, tip);
      continue;
    }
    std::wstring text = row.label;
    if (!row.value.empty()) {
      text += L"  " + row.value;
    }
    if (free[n].stock < 0 && VisibleLength(text) > LineBudget(*free[n].gadget)) {
      // Too long for its column ("Anti-artillery Crackshot Attack", a Spanish name): name and damage, the whole row
      // in the help text, rather than a row cut at the panel's edge.
      const std::wstring longer = Compact(row, true);
      write(free[n], VisibleLength(longer) <= LineBudget(*free[n].gadget) ? longer : Compact(row), style,
            FullTip(row, true));
      continue;
    }
    if (free[n].stock >= 0 && row.labelStyle == kAttackStyle) {
      text = FitMultipliers(text, *free[n].gadget);
    }
    write(free[n], text, style, row.tip);
  }
  ApplyStockPlan();
  return true;
}

// ---- The attack columns and the stat column ----

const char* g_columnUnit = nullptr;  // the unit FillColumn writes

struct Bonus {
  float factor = 1.0f;
  std::wstring text;     // "3x"
  std::wstring picture;  // the texture of the unit type's icon
};

// The first icon markup of `text` from `from` on, <icon="(16)(X)">: X, and where the markup ends in *end.
std::wstring IconPicture(const std::wstring& text, size_t from, size_t* end) {
  static const std::wstring kOpen = L"<icon=\"(";
  const size_t open = text.find(kOpen, from);
  const size_t size = open == std::wstring::npos ? open : text.find(L")(", open);
  const size_t close = size == std::wstring::npos ? size : text.find(L")\">", size);
  if (close == std::wstring::npos) {
    return L"";
  }
  if (end != nullptr) {
    *end = close + 3;
  }
  return text.substr(size + 2, close - size - 2);
}

// The multipliers of an attack row as the fill writes them (", 1.5x <icon>" each), the farthest from 1 first.
std::vector<Bonus> RowBonuses(const std::wstring& value) {
  std::vector<Bonus> out;
  for (size_t at = value.find(L", "); at != std::wstring::npos; at = value.find(L", ", at + 1)) {
    const size_t start = at + 2;
    size_t i = start;
    while (i < value.size() && (iswdigit(value[i]) || value[i] == L'.')) {
      ++i;
    }
    if (i == start || i >= value.size() || (value[i] != L'x' && value[i] != L'X')) {
      continue;
    }
    const std::wstring number = value.substr(start, i - start);
    Bonus bonus{static_cast<float>(_wtof(number.c_str())), number + L"x", IconPicture(value, i, nullptr)};
    if (!bonus.picture.empty()) {
      out.push_back(bonus);
    }
  }
  std::stable_sort(out.begin(), out.end(), [](const Bonus& a, const Bonus& b) {
    return std::fabs(a.factor - 1.0f) > std::fabs(b.factor - 1.0f);
  });
  return out;
}

// The text cut at a word (else at a character) to the gadget's line, "..." after it.
std::wstring FitTitle(const std::wstring& text, const Gadget& gadget) {
  const size_t budget = LineBudget(gadget);
  if (text.size() <= budget || budget < 5) {
    return text;
  }
  std::wstring out = text.substr(0, budget - 2);
  const size_t space = out.rfind(L' ');
  if (space != std::wstring::npos && space >= budget / 2) {
    out.resize(space);
  }
  return out + L"...";
}

// A cell's number without the zeros that end its decimals ("1.5", where the rows write "1.50"); any other text, an
// armor or a garrison, as it is.
std::wstring TrimNumber(std::wstring text) {
  if (text.find(L'.') != std::wstring::npos && text.find_first_not_of(L"0123456789.") == std::wstring::npos) {
    text.erase(text.find_last_not_of(L'0') + 1);
    if (text.back() == L'.') {
      text.pop_back();
    }
  }
  return text;
}
std::wstring CellNumber(float value) { return TrimNumber(Number(value)); }

// The attack's name without what the column already says: "Crackshot ATK" is "Crackshot".
std::wstring SpecialTitle(std::wstring name) {
  for (const wchar_t* end : {L" ATK", L" Attack"}) {
    const size_t length = wcslen(end);
    if (name.size() > length && _wcsicmp(name.c_str() + name.size() - length, end) == 0) {
      name.resize(name.size() - length);
    }
  }
  return name;
}

constexpr int kSmallTitleSize = 0;  // the smallest font, 8, for NameWidth
constexpr int kMidTitleSize = 10;
constexpr int kTitleSize = 14;  // the size of the columns' titles, 12, and a margin: the game breaks a line that just fits
constexpr int kWordSize = 12;   // one word has no line to break
bool NameFits(const Gadget& gadget, const std::wstring& name, int size);  // with the unit's name, below

// A column's title, with "+N" after it (`more`): a size smaller, or in the smallest font, in two lines when it has two words, or a word and
// that count, when it is too long for its line. A first word too long even so ends in a dot: the game would break it in two.
void SetTitle(Title* gadgets, const std::wstring& title, const std::wstring& more, const std::wstring& tip) {
  Gadget* const name = &gadgets->name;
  Gadget* const mid = &gadgets->mid;
  Gadget* const small = &gadgets->small;
  const std::wstring whole = title + more;
  const size_t space = (std::min)(whole.find(L' '), whole.size());
  const bool fits = NameFits(*name, whole, space < whole.size() ? kTitleSize : kWordSize);
  if (mid->valid) {
    if (!fits && NameFits(*mid, whole, space < whole.size() ? kMidTitleSize + 1 : kMidTitleSize)) {
      Hide(name);
      if (small->valid) {
        Hide(small);
      }
      SetText(mid, whole, 0, tip);
      return;
    }
    Hide(mid);
  }
  if (small->valid && !fits) {
    std::wstring word = whole.substr(0, space);
    while (word.size() > 4 && !NameFits(*small, word, kSmallTitleSize)) {
      word.resize(word.size() - (word.back() == L'.' ? 2 : 1));
      word += L'.';
    }
    Hide(name);
    SetText(small, word + whole.substr(space), 0, tip);
    return;
  }
  if (small->valid) {
    Hide(small);
  }
  SetText(name, FitTitle(title, *name) + more, 0, tip);
}

void HideTitle(Title* title) {
  for (Gadget* gadget : {&title->name, &title->mid, &title->small}) {
    if (gadget->valid) {
      Hide(gadget);
    }
  }
}

void FillColumn(Column* column, int index, const StatRow& row, const std::wstring& more) {
  HideTitle(&column->economyTitle);
  for (Cell& line : column->lines) {
    HideCell(&line);
  }
  const char* action = row.action;
  const char* damage = Field<const char*>(action, 0x24);
  std::wstring name = row.label;
  if (!name.empty() && name.back() == L':') {
    name.pop_back();
  }
  // A name of its own says more than the type of its damage: "Anti Ship" does siege damage, but not to buildings.
  const bool own = index == 3 || (!g_columns.ownNames.empty() && name == ExpandStrings(g_columns.ownNames));
  const std::wstring title = own ? SpecialTitle(name) : ExpandStrings(g_columns.titles[index]);
  const std::wstring& tip = row.tip;
  SetTitle(&column->title, title, more, tip);
  size_t end = 0;
  const std::wstring picture = IconPicture(row.value, 0, &end);
  SetCell(&column->damage, picture, row.value.substr(0, row.value.find_first_of(L" <")), tip);

  std::vector<std::pair<std::wstring, std::wstring>> traits;  // picture, text
  const char* ranges = Field<const char*>(action, 0x18);
  const float range = ranges == nullptr ? 0.0f : Field<float>(ranges, 8);
  if (Field<std::uint8_t>(damage, 5) != 0 && range > 0.0f) {
    traits.emplace_back(g_columns.rangeIcon, CellNumber(range));
  }
  const float speed = uhc::unitinfo::AttackSpeed(g_columnUnit) * uhc::unitinfo::PassiveAttackRate(g_columnUnit);
  const float rof = static_cast<float>(Field<std::int32_t>(action, 0x34)) / 1000.0f / speed;
  if (rof > 0.0f && !g_big.rofIcon.empty()) {
    traits.emplace_back(g_big.rofIcon, CellNumber(rof));
  }
  if (const std::uint8_t area = Field<std::uint8_t>(damage, 6)) {
    traits.emplace_back(g_columns.areaIcon, std::to_wstring(area));
  }
  const int projectiles = g_big.projectilesIcon.empty() ? 1 : ProjectilesPerReload(g_columnUnit, action);
  if (projectiles > 1) {
    traits.emplace_back(g_big.projectilesIcon, std::to_wstring(projectiles));
  }
  std::vector<Bonus> bonuses = RowBonuses(row.value);
  // The largest ones above four go to the trait cells this attack leaves free: the second line's, then the first's.
  const Bonus* up[kCells] = {};
  size_t moved = 0;
  for (const size_t i : {2u, 3u, 1u}) {
    if (bonuses.size() > kCells + moved && i >= traits.size()) {
      up[i] = &bonuses[moved++];
    }
  }
  for (size_t i = 0; i < kCells; ++i) {
    if (i < traits.size()) {
      SetCell(&column->traits[i], traits[i].first, traits[i].second, tip);
    } else if (up[i] != nullptr) {
      SetCell(&column->traits[i], up[i]->picture,
              L"<color=" + g_columns.bonusColour + L">" + up[i]->text + L"</color>", tip);
    } else {
      HideCell(&column->traits[i]);
    }
    if (const size_t b = i + moved; b < bonuses.size()) {
      std::wstring text = bonuses[b].text;
      if (i + 1 == kCells && b + 1 < bonuses.size()) {  // the help text lists them all
        const std::wstring rest = text + L" +" + std::to_wstring(bonuses.size() - b - 1);
        text = !column->bonuses[i].text.valid || rest.size() <= LineBudget(column->bonuses[i].text) + 1 ? rest : text;
      }
      SetCell(&column->bonuses[i], bonuses[b].picture, text, tip);
    } else {
      HideCell(&column->bonuses[i]);
    }
  }
}

void HideAttack(Column* column) {
  HideCell(&column->damage);
  for (int i = 0; i < kCells; ++i) {
    HideCell(&column->traits[i]);
    HideCell(&column->bonuses[i]);
  }
}

void HideColumn(Column* column) {
  HideTitle(&column->title);
  HideTitle(&column->economyTitle);
  HideAttack(column);
  for (Cell& line : column->lines) {
    HideCell(&line);
  }
}

// ---- The economy columns ----

// A column of <economyColumns>: its title and its lines, each with a picture. The help text has every line.
struct EconomyColumn {
  std::wstring title;
  std::vector<std::pair<std::wstring, std::wstring>> lines;  // picture, text
  std::wstring tip;
  bool rate = false;  // it takes the rate of the corner's amounts; without it, what the unit holds
  bool both = false;  // what the unit holds, and the corner's rate is more of it
};

std::vector<EconomyColumn> EconomyOf(const char* unit, const std::wstring& gatherers);
bool g_tookHeld = false;  // the columns show what the unit holds, or its rate: the corner leaves it out
bool g_tookRate = false;

void FillEconomy(Column* column, const EconomyColumn& economy) {
  HideAttack(column);
  if (column->economyTitle.name.valid) {
    HideTitle(&column->title);
    SetTitle(&column->economyTitle, economy.title, L"", economy.tip);
  } else {
    SetTitle(&column->title, economy.title, L"", economy.tip);
  }
  for (size_t i = 0; i < column->lines.size(); ++i) {
    if (i < economy.lines.size()) {
      SetCell(&column->lines[i], economy.lines[i].first, economy.lines[i].second, economy.tip);
    } else {
      HideCell(&column->lines[i]);
    }
  }
}

constexpr std::uint8_t kHealType = 5;  // [action+8] of a Heal action (the type names' order, 0x52280F)

struct Heal {
  std::wstring name;
  float rate = 0.0f;
  float range = 0.0f;
};

// What the unit heals in its current tactic: its Heal actions that are on, each rate and range once, the fastest
// first. Not ActionEnabled: a power is called Heal too, and a surgeon heals without it. The rate is the action's own, hitpoints per second for one patient at a time.
std::vector<Heal> HealsOf(const char* unit) {
  std::vector<Heal> out;
  const char* manager = Field<const char*>(unit, 0x58);
  const char* data = Field<const char*>(Field<const char*>(unit, 0x5C), 0x44);
  if (g_columns.healIcon.empty() || manager == nullptr || data == nullptr) {
    return out;
  }
  const std::int32_t index = Field<std::int32_t>(manager, 0xA8);
  const char* tactic = index < 0 || index >= Field<std::int32_t>(data, 0x14)
                           ? nullptr
                           : Field<const char* const*>(data, 0x10)[index];
  const char* entries = tactic == nullptr ? nullptr : Field<const char*>(tactic, 0x44);
  for (std::int32_t k = 0; entries != nullptr && k < Field<std::int32_t>(tactic, 0x48); ++k) {
    const std::int32_t id = Field<std::int32_t>(entries, 12u * k + 4);
    const char* action = id >= 0 && id < Field<std::int32_t>(data, 0x20)
                             ? Field<const char* const*>(data, 0x1C)[id]
                             : nullptr;
    if (action == nullptr || Field<std::uint8_t>(action, 8) != kHealType || !ActionFlag(action, 0)) {
      continue;
    }
    Heal heal;
    const char* rates = Field<const char*>(action, 0x0C);
    for (std::int32_t i = 0; rates != nullptr && i < Field<std::int32_t>(action, 0x10); ++i) {
      heal.rate = std::max(heal.rate, Field<float>(rates, 12u * i + 4));
    }
    const char* ranges = Field<const char*>(action, 0x18);
    heal.range = ranges == nullptr ? 0.0f : Field<float>(ranges, 8);
    heal.name = ActionDisplayName(action);
    if (heal.rate > 0.0f && std::none_of(out.begin(), out.end(), [&heal](const Heal& other) {
          return other.rate == heal.rate && other.range == heal.range;
        })) {
      out.push_back(heal);
    }
  }
  std::stable_sort(out.begin(), out.end(), [](const Heal& a, const Heal& b) { return a.rate > b.rate; });
  return out;
}

// "Heal: 20 hitpoints per second".
std::wstring HealTip(const Heal& heal) {
  std::wstring text = g_columns.healTip;
  if (const size_t at = text.find(L"%s"); at != std::wstring::npos) {
    text.replace(at, 2, CellNumber(heal.rate));
  }
  return heal.name + L": " + text;
}

void FillHeal(Column* column, const Heal& heal) {
  HideAttack(column);
  HideTitle(&column->economyTitle);
  for (Cell& line : column->lines) {
    HideCell(&line);
  }
  const std::wstring tip = HealTip(heal);
  SetTitle(&column->title, SpecialTitle(heal.name), L"", tip);
  SetCell(&column->damage, g_columns.healIcon, CellNumber(heal.rate) + L"/s", tip);
  if (heal.range > 0.0f) {
    SetCell(&column->traits[0], g_columns.rangeIcon, CellNumber(heal.range), tip);
  }
}

// The selection's attacks, from the rows the stat panel fill writes for it (their values, icons and help texts),
// each in the column of its damage type; a second one of a type goes to the special column, and "+N" after that
// column's title counts the ones left out, whose help text the title's has. What the unit heals takes the first columns
// that are left, then the economy columns. `mirrored`: FillBigRows ran the fill.
void FillColumns(const char* selection, const char* unit, bool mirrored) {
  if (g_panel.columns.empty()) {
    return;
  }
  const StatRow* shown[kColumns] = {};
  std::vector<const StatRow*> extra;
  std::wstring gatherers;
  g_tookHeld = g_tookRate = false;
  if (mirrored || MirrorStatRows(selection)) {
    if (!mirrored) {
      LoadKindStrings();
      std::vector<std::uint32_t> kinds;
      size_t lastAttack = 0;
      for (size_t i = 0; i < g_stat.size(); ++i) {
        kinds.push_back(Classify(g_stat[i], i));
        lastAttack = kinds.back() == kAttack ? i + 1 : lastAttack;
      }
      AddOverflowAttacks(unit, &kinds, &lastAttack);
      MarkAttacks(unit, &kinds);
    }
    for (const StatRow& row : g_stat) {
      if (!g_strings.gatherers.empty() && row.label == g_strings.gatherers) {
        gatherers = row.value;
      }
      const char* damage = row.action == nullptr ? nullptr : Field<const char*>(row.action, 0x24);
      if (damage == nullptr || row.value.empty() || row.value[0] == L'0') {
        continue;  // no damage to show
      }
      const auto same = [&row](const StatRow* other) {
        return other != nullptr && other->label == row.label && other->value == row.value;
      };
      if (std::any_of(std::begin(shown), std::end(shown), same) || std::any_of(extra.begin(), extra.end(), same)) {
        continue;  // a second action with the very same numbers says nothing new
      }
      const std::uint8_t type = Field<std::uint8_t>(damage, 5);
      int slot = type == 2 ? 0 : (type == 1 ? 1 : (type == 0 ? 2 : 3));
      slot = shown[slot] == nullptr ? slot : 3;
      if (shown[slot] == nullptr) {
        shown[slot] = &row;
      } else {
        extra.push_back(&row);
      }
    }
  }
  g_columnUnit = unit;
  const std::vector<EconomyColumn> economy = EconomyOf(unit, gatherers);
  const std::vector<Heal> heals = HealsOf(unit);
  size_t next = 0;
  size_t healed = 0;
  for (int c = 0; c < kColumns; ++c) {
    if (shown[c] == nullptr) {
      if (healed < heals.size()) {
        FillHeal(&g_panel.columns[c], heals[healed++]);
      } else if (next < economy.size() && !g_panel.columns[c].lines.empty()) {
        (economy[next].rate ? g_tookRate : g_tookHeld) = true;
        g_tookRate |= economy[next].both;
        FillEconomy(&g_panel.columns[c], economy[next++]);
      } else {
        HideColumn(&g_panel.columns[c]);
      }
      continue;
    }
    if (const size_t left = extra.size() + heals.size() - healed; c == 3 && left > 0) {
      StatRow row = *shown[c];
      for (const StatRow* other : extra) {
        row.tip += FullTip(*other, row.tip.empty());
      }
      for (; healed < heals.size(); ++healed) {  // four attacks and healing: its help text has it
        row.tip += (row.tip.empty() ? L"" : L"\n") + HealTip(heals[healed]);
      }
      FillColumn(&g_panel.columns[c], c, row, L" +" + std::to_wstring(left));
      continue;
    }
    FillColumn(&g_panel.columns[c], c, *shown[c], L"");
  }
  const bool any =
      next > 0 || healed > 0 || std::any_of(std::begin(shown), std::end(shown), [](const StatRow* row) { return row != nullptr; });
  for (Gadget& rod : g_panel.rods) {
    SetVisible(&rod, any);
  }
}

constexpr std::uint32_t kGadgetTextString = 0x168;  // a formatText's text, a BString its setter (vtable +80h) fills

struct ArmorCell {
  std::wstring picture, text;
};

std::wstring TypePicture(std::int32_t texture) { return L"TextureID(" + std::to_wstring(texture) + L")"; }

// The armor another DLL wrote in the original resists value (g_armorOther), "0.10 <icon="(20)(TextureID(n))">", once
// per damage type. The fill has just shown that gadget for this unit, or hidden it when the unit has no armor. Only
// for the <statColumn>, whose layout has no place for the original row.
void OtherArmors(std::vector<ArmorCell>* out) {
  const std::int32_t handle = Field<std::int32_t>(g_panel.panel, kResistsValue);
  const char* object = GadgetShown(handle) ? static_cast<const char*>(GadgetObject(handle)) : nullptr;
  if (object == nullptr) {
    return;
  }
  const std::wstring text = BStringText(object + kGadgetTextString);
  for (size_t at = 0; at < text.size();) {
    const size_t digit = text.find_first_of(L"0123456789", at);
    if (digit == std::wstring::npos) {
      return;
    }
    wchar_t* end = nullptr;
    const float armor = wcstof(text.c_str() + digit, &end);
    const size_t tag = text.find(L"TextureID(", digit);
    if (armor > 0.0f && tag != std::wstring::npos) {
      out->push_back({TypePicture(_wtoi(text.c_str() + tag + 10)), Percent(armor)});
    }
    const size_t close = tag == std::wstring::npos ? tag : text.find(L'>', tag);
    if (close == std::wstring::npos) {
      return;
    }
    at = close + 1;
  }
}

// An armor per damage type above 0, each with its type's picture: ArmorText's values, a cell each.
std::vector<ArmorCell> ArmorCells(const char* unit) {
  std::vector<ArmorCell> out;
  if (g_armorOther) {
    OtherArmors(&out);
    return out;
  }
  const char* view = Game() == nullptr ? nullptr : Field<const char*>(Game(), 0x920);
  const char* proto = Field<const char*>(unit, 0x5C);
  unsigned char types[8];
  float values[8];
  int n = uhc::unitinfo::Armors(proto, types, values, 8);
  if (n < 2) {
    n = 1;
    types[0] = Field<std::uint8_t>(proto, 0x1D3);
    values[0] = Field<float>(proto, 0xC4);
  }
  std::vector<std::pair<unsigned char, float>> armors;
  for (int i = 0; i < n; ++i) {
    armors.emplace_back(types[i], values[i]);
  }
  std::sort(armors.begin(), armors.end());  // hand, ranged, siege
  for (const auto& [type, armor] : armors) {
    if (armor > 0.0f && type <= 2 && view != nullptr) {
      out.push_back({TypePicture(Field<std::int32_t>(view, 0x1CC + 4u * type)), Percent(armor)});
    }
  }
  return out;
}

// A resource's short name, from the game's icon of it: "ui\ingame\resource_food" is "food", "ui\ingame\shipment" is
// "shipment", "ui\ingame\resource_skill_16" is "skill"; experience has the population's. Empty when the resource has no icon.
std::wstring ResourceName(const char* database, std::int32_t resource) {
  const char* stock = kResourceIcon(database, resource);
  std::wstring path = stock == nullptr ? L"" : Wide(stock);
  size_t cut = path.find_last_of(L"_\\");
  if (cut != std::wstring::npos && path[cut] == L'_' && path.find_first_not_of(L"0123456789", cut + 1) == std::wstring::npos) {
    path.resize(cut);  // the picture's size
    cut = path.find_last_of(L"_\\");
  }
  return cut == std::wstring::npos ? path : path.substr(cut + 1);
}

std::int32_t Resources(const char* database) {
  return database == nullptr ? 0 : (std::min)(Field<std::int32_t>(database, 0x80), 16);
}

struct StatValue {
  std::wstring picture, text, tip;
  const StatLine* line;
};

// A line's cost, a value per resource: those of order= first, as listed, then the rest.
void CostValues(const char* unit, const StatLine& line, const std::wstring& tip, std::vector<StatValue>* out) {
  const char* database = Database();
  std::vector<std::pair<size_t, StatValue>> costs;
  for (std::int32_t r = 0; r < Resources(database); ++r) {
    const float cost = kResListGet(Field<const char*>(unit, 0x5C) + 0x70, r);
    const std::wstring name = cost > 0.0f ? ResourceName(database, r) : L"";
    if (name.empty()) {
      continue;
    }
    size_t place = 0;
    while (place < line.order.size() && _wcsicmp(line.order[place].c_str(), name.c_str()) != 0) {
      ++place;
    }
    std::wstring picture = line.icon;
    if (const size_t at = picture.find(L"%s"); at != std::wstring::npos) {
      picture.replace(at, 2, name);
    }
    costs.push_back({place, {picture, std::to_wstring(static_cast<int>(cost + 0.5f)), tip, &line}});
  }
  std::stable_sort(costs.begin(), costs.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
  for (auto& [place, value] : costs) {
    out->push_back(std::move(value));
  }
}

// Moves one value of `values` beside the row of another (beside=), where the layout has a second cell that is free.
bool MoveBeside(std::vector<StatValue>* values, std::vector<StatValue>* sides) {
  for (size_t v = 0; v < values->size(); ++v) {
    for (const ItemInfo* target : (*values)[v].line->beside) {
      for (size_t row = 0; row < values->size() && row < sides->size(); ++row) {
        if (row == v || (*values)[row].line->item != target || !g_panel.sides[row].text.valid ||
            (*sides)[row].line != nullptr) {
          continue;
        }
        if (row > v) {
          continue;  // the rows after the one that leaves move down
        }
        (*sides)[row] = (*values)[v];
        values->erase(values->begin() + static_cast<std::ptrdiff_t>(v));
        return true;
      }
    }
  }
  return false;
}

void FillStats(const char* unit) {
  std::vector<StatValue> values;
  for (const StatLine& line : g_stats.lines) {
    std::wstring text;
    if (unit == nullptr || (line.without != nullptr && line.without->fn(unit, &text))) {
      continue;
    }
    const std::wstring tip = line.tip.empty() || line.tip[0] != L'\x01' ? ExpandStrings(line.tip)
                                                                        : StringById(_wtoi(line.tip.c_str() + 1));
    if (line.armor) {
      for (const ArmorCell& armor : ArmorCells(unit)) {
        values.push_back({armor.picture, armor.text, tip, &line});
      }
    } else if (line.cost) {
      CostValues(unit, line, tip, &values);
    } else if (line.item->fn(unit, &text)) {
      values.push_back({line.icon, TrimNumber(text), tip, &line});
    }
  }
  std::vector<StatValue> sides(g_panel.sides.size());
  while (values.size() > g_panel.stats.size()) {
    if (MoveBeside(&values, &sides)) {
      continue;
    }
    auto out = values.end();  // the lowest drop= goes first, then the last value
    for (auto v = values.begin(); v != values.end(); ++v) {
      if (v->line->drop > 0 && (out == values.end() || v->line->drop < out->line->drop)) {
        out = v;
      }
    }
    values.erase(out == values.end() ? values.end() - 1 : out);
  }
  for (size_t i = 0; i < g_panel.stats.size(); ++i) {
    if (i < values.size()) {
      SetCell(&g_panel.stats[i], values[i].picture, values[i].text, values[i].tip);
    } else {
      HideCell(&g_panel.stats[i]);
    }
    if (sides[i].line != nullptr) {
      SetCell(&g_panel.sides[i], sides[i].picture, sides[i].text, sides[i].tip);
    } else {
      HideCell(&g_panel.sides[i]);
    }
  }
}

// ---- The unit's name, its owner and what it holds, in the gadgets the panel's own fill writes every time ----

// How wide a text of the panel's name font is, in pixels: GDI measures it in the game's own typeface, which the game
// has registered for its process, at a size whose ascent is known, and the width goes with the ascent the font has on
// the screen: its size at 768 lines, more on a taller one.
// The game has no such font at size 8 and draws it with the system's, 11 pixels high at 768 lines and 12.4 at 1080
// ("Sharpshoot. +1" is 85 pixels wide there): that is size 0 here, measured one pixel higher, because the game breaks a
// line that just fits.
int NameWidth(const std::wstring& text, int size) {
  struct Face {
    HDC dc = nullptr;
    int ascent = 0;
  };
  static Face faces[2];
  constexpr int kEm = 200;
  const bool small = size == 0;
  Face& face = faces[small ? 1 : 0];
  if (face.dc == nullptr) {
    face.dc = CreateCompatibleDC(nullptr);
    LOGFONTW font{};
    font.lfHeight = -kEm;
    font.lfWeight = small ? FW_NORMAL : FW_BOLD;
    wcsncpy_s(font.lfFaceName, small ? L"Tahoma" : g_name.face.c_str(), _TRUNCATE);
    SelectObject(face.dc, CreateFontIndirectW(&font));
    TEXTMETRICW metric{};
    GetTextMetricsW(face.dc, &metric);
    face.ascent = metric.tmAscent;
    wchar_t got[LF_FACESIZE] = L"";
    GetTextFaceW(face.dc, LF_FACESIZE, got);
    uhc::Log(L"minUIStats: names measured in %ls (asked %ls), ascent %d", got, font.lfFaceName, face.ascent);
  }
  SIZE extent{};
  GetTextExtentPoint32W(face.dc, text.c_str(), static_cast<int>(text.size()), &extent);
  // Below about 900 lines the name's font stops shrinking, and the smaller one sooner (measured: "Foot Artillery" at 18 is 163
  // pixels wide with 1080 lines and 134 with 768, "Nameless (Spanish)" at 12 is 163 and 145).
  const float screen = static_cast<float>(ScreenHeight());
  if (small) {
    const float height = screen <= 1080.0f ? 12.0f + 1.5f * (std::max)(screen - 768.0f, 0.0f) / 312.0f : 13.5f * screen / 1080.0f;
    return static_cast<int>(static_cast<float>(extent.cx) * height / kEm);
  }
  const float lines = (std::max)(screen, size >= 16 ? 900.0f : 970.0f) / 768.0f;
  const float height = static_cast<float>(size);
  return face.ascent <= 0 ? 0 : static_cast<int>(static_cast<float>(extent.cx) * height * lines / face.ascent);
}

bool NameFits(const Gadget& gadget, const std::wstring& name, int size) {
  Box box;
  return !GadgetBox(gadget.handle, &box) || NameWidth(name, size) <= box.right - box.left;
}

constexpr std::uint32_t kStackArea = 0x320;     // buttonArea: the fill centres the portraits in it
constexpr std::uint32_t kOwnerName = 0x2EC;     // [panel+2ECh] unitPlayerName
constexpr std::uint32_t kRateValue = 0x340;     // unitResourceRateValue, under the owner's name

std::wstring ShownText(std::int32_t handle) {
  const char* object = GadgetShown(handle) ? static_cast<const char*>(GadgetObject(handle)) : nullptr;
  return object == nullptr ? L"" : BStringText(object + kGadgetTextString);
}

// Moves a gadget and what is inside it sideways, in pixels.
void MoveAcross(std::int32_t handle, std::int32_t dx) {
  struct Step { float fx, fy; std::int32_t x, y; };
  const Step step{0.0f, 0.0f, dx, 0};
  if (void* object = const_cast<char*>(AnyGadget(handle))) {
    VirtualAt<void(__thiscall*)(void*, const void*)>(object, 0x3C)(object, &step);
  }
}

bool g_ownerAway = false;  // the portraits stand where the owner's name goes: its colour alone says who it is

// The portraits of the selection as far right as the name at their left needs, or in the middle of their place, where every
// fill puts them again. When there is no room for all, the owner's name gives way before the unit's. The size the name fits in
// there, or 0: it goes aside.
int MakeRoom(const char* panel, const std::wstring& name) {
  std::vector<std::int32_t> placed;
  std::int32_t left = INT32_MAX;
  std::int32_t right = 0;
  std::int32_t wide = 0;
  const std::int32_t* handles = Field<const std::int32_t*>(panel, kStackPlaced);
  const std::int32_t count = Field<std::int32_t>(panel, kStackPlaced + 4);
  Box box;
  for (std::int32_t i = 0; handles != nullptr && i < count && i < kMaxStackButtons; ++i) {
    if (GadgetShown(handles[i]) && GadgetBox(handles[i], &box)) {
      placed.push_back(handles[i]);
      left = (std::min)(left, box.left);
      right = (std::max)(right, box.right);
      wide += box.right - box.left + 2;
    }
  }
  Box own;
  Box area;
  if (!GadgetBox(g_panel.bigName.handle, &own) || !GadgetBox(Field<std::int32_t>(panel, kStackArea), &area)) {
    return g_name.bigSize;
  }
  const auto fits = [&](int size) { return NameWidth(name, size) <= own.right - own.left; };
  if (placed.empty()) {
    return fits(g_name.bigSize) ? g_name.bigSize : g_name.smallSize;
  }
  const std::int32_t gap = g_name.gap * (std::max)(ScreenHeight(), 768) / 768;
  std::int32_t limit = area.right;
  std::int32_t whole = area.right;
  if (GadgetBox(Field<std::int32_t>(panel, kOwnerName), &box)) {
    static std::wstring last;
    // The fill has written it, and shows it after this.
    const char* object = static_cast<const char*>(GadgetObject(Field<std::int32_t>(panel, kOwnerName)));
    const std::wstring owner = object == nullptr ? L"" : BStringText(object + kGadgetTextString);
    last = owner.empty() && g_ownerAway ? last : owner;  // emptied by PaintOwner, and not written again since
    limit = box.right - NameWidth(last, g_name.smallSize) - gap;
    whole = box.right - gap;
  }
  const std::int32_t amounts = Field<std::int32_t>(panel, kRateValue);
  const std::wstring held = ShownText(amounts);
  if (!held.empty() && GadgetBox(amounts, &box)) {
    limit = (std::min)(limit, box.right - static_cast<std::int32_t>(CharPixels(box) * VisibleLength(held)) - gap);
  }
  const std::int32_t middle = area.left + (area.right - area.left - (wide - 2)) / 2;  // as 0x4C8FEE
  std::int32_t target = middle;
  int size = 0;
  const bool mayHide = g_panel.ownerColour != 0 && held.empty();
  g_ownerAway = false;
  for (const bool away : {false, true}) {
    for (const int one : {g_name.bigSize, g_name.smallSize}) {
      const std::int32_t start = (std::max)(middle, static_cast<std::int32_t>(own.left + NameWidth(name, one) + gap));
      const bool room = start + right - left <= (away ? whole : limit) || (start == middle && !mayHide);
      if (size == 0 && fits(one) && (!away || mayHide) && room) {
        size = one;
        target = start;
        g_ownerAway = away;
      }
    }
  }
  if (const std::int32_t dx = target - left) {
    for (const std::int32_t handle : placed) {
      MoveAcross(handle, dx);
    }
    const std::int32_t big = Field<std::int32_t>(panel, kStackBigIndex);
    if (big >= 0 && big < count) {
      MoveAcross(Field<std::int32_t>(panel, kStackBigBack), dx);
    }
  }
  return size;
}

// The frame of the chosen portrait, as far out on every side as the 2 pixels that the game leaves at its left and top: it
// has the layout's size, which grows with the screen, so its right side went under the next portrait.
void FrameChosen(const char* panel) {
  constexpr std::int32_t kEdge = 2;
  const std::int32_t* placed = Field<const std::int32_t*>(panel, kStackPlaced);
  const std::int32_t big = Field<std::int32_t>(panel, kStackBigIndex);
  Box face;
  Box frame;
  const std::int32_t handle = Field<std::int32_t>(panel, kStackBigBack);
  if (placed == nullptr || big < 0 || big >= Field<std::int32_t>(panel, kStackPlaced + 4) || big >= kMaxStackButtons ||
      !GadgetBox(placed[big], &face) || !GadgetBox(handle, &frame) ||
      (frame.right == face.right + kEdge && frame.bottom == face.bottom + kEdge)) {
    return;
  }
  struct Step { float fx, fy; std::int32_t x, y; };
  const Step corners[2] = {{0.0f, 0.0f, face.left - kEdge, face.top - kEdge}, {0.0f, 0.0f, face.right + kEdge, face.bottom + kEdge}};
  void* gadget = const_cast<char*>(AnyGadget(handle));
  VirtualAt<void(__thiscall*)(void*, const void*)>(gadget, 0x40)(gadget, corners);
}

// The name the fill wrote in the game's gadget: kept there, or that one emptied and the name written in another.
void PlaceName(bool selected, int stacks) {
  if (!g_name.on || !g_panel.bigName.valid) {
    return;
  }
  Gadget* const others[] = {&g_panel.smallName, &g_panel.aside, &g_panel.asideSmall};
  Gadget* chosen = nullptr;
  std::wstring name;
  if (const char* object = selected ? static_cast<const char*>(GadgetObject(g_panel.bigName.handle)) : nullptr) {
    static std::wstring last;
    name = BStringText(object + kGadgetTextString);
    name = name.empty() ? last : name;  // emptied below, and not written again since
    last = name;
    const bool group = g_name.gap > 0 && g_stackReads && stacks > 1;
    const int room = group ? MakeRoom(g_panel.panel, name) : -1;
    if (g_name.gap > 0 && g_stackReads && stacks > 0) {
      FrameChosen(g_panel.panel);
    }
    g_ownerAway = g_ownerAway && group;
    if (room > 0) {
      chosen = room != g_name.bigSize && g_panel.smallName.valid ? &g_panel.smallName : nullptr;
    } else if ((room == 0 || stacks >= g_name.types) && g_panel.aside.valid) {
      chosen = !g_panel.asideSmall.valid || NameFits(g_panel.aside, name, g_name.bigSize) ? &g_panel.aside
                                                                                           : &g_panel.asideSmall;
    } else if (g_panel.smallName.valid && !NameFits(g_panel.bigName, name, g_name.bigSize)) {
      chosen = &g_panel.smallName;
    }
  }
  for (Gadget* gadget : others) {
    if (gadget->valid && gadget != chosen) {
      Hide(gadget);
    }
  }
  if (chosen != nullptr) {
    SetText(chosen, name, 0, L"");
    WriteLabel(g_panel.bigName.handle, L"", L"");  // not hidden: the panel shows it again after its fill
  }
}

constexpr std::uint32_t kPlayerColour = 0xC8;  // [player+0C8h], 00RRGGBBh, as the fill reads it for the owner's name
constexpr std::uint32_t kWhite = 0x00C6657C;   // the colour the fill gives the names that have none of their own

// The owner's colour in a square of its own, drawn as a train button's cover with nothing done, and its name in white: a
// player's colour can be too dark to read on the panel's wood.
void PaintOwner(const char* unit) {
  const char* player = unit == nullptr ? nullptr : Field<const char*>(unit, 0x44);
  if (g_panel.ownerColour == 0) {
    return;
  }
  if (player == nullptr) {
    uhc::HideGadgetPie(g_panel.ownerColour);
    return;
  }
  uhc::ShowGadgetPie(g_panel.ownerColour, 0.0f, 0xFF000000u | Field<std::uint32_t>(player, kPlayerColour));
  if (void* name = GadgetObject(Field<std::int32_t>(g_panel.panel, kOwnerName))) {
    BString text{nullptr};  // written again: a colour takes effect with the next text
    kBStringFromWide(&text, g_ownerAway ? L"" : BStringText(static_cast<const char*>(name) + kGadgetTextString).c_str());
    VirtualAt<void(__thiscall*)(void*, std::uint32_t)>(name, 0x84)(name, kWhite);
    VirtualAt<void(__thiscall*)(void*, const BString*)>(name, 0x80)(name, &text);
    VirtualAt<void(__thiscall*)(void*)>(name, 0x54)(name);
    kBStringFree(&text);
  }
}

constexpr std::uint32_t kResourceValue = 0x304;  // [panel+..]: unitResourceValue, unitResourceRateLabel
constexpr std::uint32_t kRateLabel = 0x33C;
constexpr std::int32_t kAutoGather = 0x1D;  // the action type of a trickle

using UnitActionFn = const char*(__thiscall*)(const char* manager, std::int32_t type);
using TrickleFn = float(__thiscall*)(const char* action, std::int32_t resource);
const auto kUnitAction = reinterpret_cast<UnitActionFn>(0x00485CAC);
const auto kTrickle = reinterpret_cast<TrickleFn>(0x0049EBE4);
bool g_trickleReads = false;  // the two addresses above hold the stock code (or our own hook of the second)

// `value` with the resource of its label after it, "Food (<icon>):" and "0.67/s" as "0.67/s <icon>". A label with no
// icon, or with words of its own before a value that has one, goes before the value.
std::wstring WithLabel(const std::wstring& label, const std::wstring& value) {
  std::wstring picture = value.find(L"<icon") == std::wstring::npos ? IconPicture(label, 0, nullptr) : L"";
  if (value.empty() || label.empty() || picture.empty()) {
    return value.empty() || label.empty() ? value : label + L" " + value;
  }
  const size_t name = picture.rfind(L"resource_");
  if (const size_t at = g_amountIcon.find(L"%s"); at != std::wstring::npos && name != std::wstring::npos) {
    picture = std::wstring(g_amountIcon).replace(at, 2, picture.substr(name + 9));
  }
  return value + L" <icon=\"(" + std::to_wstring(IconSize()) + L")(" + picture + L")\">";
}

// Every resource a building trickles: the fill writes only the first one, with two decimals always.
std::wstring Trickles(const char* unit) {
  const char* manager = g_trickleReads ? Field<const char*>(unit, 0x58) : nullptr;
  const char* action = manager == nullptr ? nullptr : kUnitAction(manager, kAutoGather);
  const char* database = Database();
  std::wstring out;
  for (std::int32_t r = 0; action != nullptr && r < Resources(database); ++r) {
    const float rate = kTrickle(action, r);
    const std::wstring name = rate > 0.001f ? ResourceName(database, r) : L"";
    if (name.empty()) {
      continue;
    }
    const char* stock = kResourceIcon(database, r);
    std::wstring picture = g_amountIcon.empty() ? Wide(stock) : g_amountIcon;
    if (const size_t at = picture.find(L"%s"); at != std::wstring::npos) {
      picture.replace(at, 2, name);
    }
    out += (out.empty() ? L"" : L"  ") + CellNumber(rate) + L"/s <icon=\"(" + std::to_wstring(IconSize()) + L")(" +
           picture + L")\">";
  }
  return out;
}

// What the fill has just written about the unit's resources: nothing of it for a unit whose amounts the player may not
// see, so the columns only show what the fill does.
struct Amounts {
  std::int32_t unitId = -1;
  bool held = false;
  bool trickle = false;  // the rate is the building's own, "Food (<icon>):", not a villager's or an aura's
  bool other = false;    // it is something else: a nursery's count, or one of those
  bool several = false;  // it is gatherBoth's row: the unit's other resources, which are held too
};
Amounts g_amounts;

void ReadAmounts(const char* unit) {
  const std::wstring label = ShownText(Field<std::int32_t>(g_panel.panel, kRateLabel));
  g_amounts.unitId = Field<std::int32_t>(unit, 0x10);
  g_amounts.held = !ShownText(Field<std::int32_t>(g_panel.panel, kResourceValue)).empty();
  g_amounts.several = uhc::unitinfo::IsGatherBothRow(unit, label);
  g_amounts.trickle = !g_amounts.several && label.find(L"(<icon") != std::wstring::npos;
  g_amounts.other = !label.empty() && !g_amounts.trickle && !g_amounts.several;
}

std::wstring ResourceDisplayName(const char* database, std::int32_t resource) {
  const std::int32_t id = kResourceNameId(database, resource);
  return id < 0 ? L"" : StringById(id);
}

std::wstring AmountPicture(const char* database, std::int32_t resource) {
  const char* stock = kResourceIcon(database, resource);
  if (g_amountIcon.empty() || stock == nullptr) {
    return stock == nullptr ? L"" : Wide(stock);
  }
  std::wstring picture = g_amountIcon;
  if (const size_t at = picture.find(L"%s"); at != std::wstring::npos) {
    picture.replace(at, 2, ResourceName(database, resource));
  }
  return picture;
}

// The name of a unit's own gathering, when its data gives it one that says more than that: a mod may call most of them
// "Autogather gold", whatever they gather, and the lines name the resource.
std::wstring GatherTitle(const char* unit) {
  const char* manager = g_trickleReads ? Field<const char*>(unit, 0x58) : nullptr;
  const char* action = manager == nullptr ? nullptr : kUnitAction(manager, kAutoGather);
  const char* tactics = action == nullptr ? nullptr : Field<const char*>(action, 4);
  const char* database = Database();
  const std::int32_t index = tactics == nullptr ? -1 : Field<std::int32_t>(tactics, 4);
  std::wstring name;
  if (index >= 0 && index < Field<std::int32_t>(database, 0x1FDC)) {
    const std::int32_t id = Field<const std::int32_t*>(database, 0x1FE4)[index];
    name = id < 0 ? L"" : SpecialTitle(StringById(id));
  }
  std::wstring plain;
  for (const wchar_t c : name) {
    if (c != L' ' && c != L'-') {
      plain += static_cast<wchar_t>(towlower(c));
    }
  }
  if (name.empty() || plain.compare(0, 10, L"autogather") == 0) {
    return ExpandStrings(g_economy.titles[2]);
  }
  name[0] = static_cast<wchar_t>(towupper(name[0]));  // "all resources" in the data
  return name;
}

// "58 / 300 Food" per resource the unit holds: all of them with gatherBoth, else its main one as the fill does.
void HeldLines(const char* unit, EconomyColumn* out) {
  const char* database = Database();
  const std::int32_t main = kHeldResource(unit);
  if (main < 0) {
    return;
  }
  if (kProtoFlag(Field<const char*>(unit, 0x5C), kInfiniteFlag)) {
    const bool several = uhc::unitinfo::GathersSeveral(unit);
    for (std::int32_t r = 0; r < Resources(database); ++r) {
      if (r == main || (several && kHeldAmount(unit, r) > 0.0f)) {
        out->lines.emplace_back(AmountPicture(database, r),
                                StringById(kInfiniteString) + L" " + ResourceDisplayName(database, r));
      }
    }
    return;
  }
  std::wstring both;
  const bool all = uhc::unitinfo::GatherBothInventory(unit, IconSize(), &both);
  for (std::int32_t r = 0; r < Resources(database); ++r) {
    const int amount = all || r == main ? static_cast<int>(std::ceil(kHeldAmount(unit, r))) : 0;
    if (amount <= 0 && (all || r != main)) {
      continue;
    }
    const int most = static_cast<int>(kHeldInitial(unit, r) + 0.5f);
    out->lines.emplace_back(AmountPicture(database, r),
                            std::to_wstring(amount) + (most > 0 ? L" / " + std::to_wstring(most) : L"") + L" " +
                                ResourceDisplayName(database, r));
  }
}

void RateLines(const char* unit, EconomyColumn* out) {
  const char* manager = g_trickleReads ? Field<const char*>(unit, 0x58) : nullptr;
  const char* action = manager == nullptr ? nullptr : kUnitAction(manager, kAutoGather);
  const char* database = Database();
  for (std::int32_t r = 0; action != nullptr && r < Resources(database); ++r) {
    const float rate = kTrickle(action, r);
    if (rate > 0.001f) {
      out->lines.emplace_back(AmountPicture(database, r), CellNumber(rate) + L"/s " + ResourceDisplayName(database, r));
    }
  }
}

// The columns a unit fills besides its attacks: what it holds with its gatherers, a nursery's count, and what it gathers
// by itself (under the nursery's count when it is one). None for the types of skip=.
std::vector<EconomyColumn> EconomyOf(const char* unit, const std::wstring& gatherers) {
  std::vector<EconomyColumn> out;
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  if (!g_economy.on || proto == nullptr || Database() == nullptr || g_amounts.unitId != Field<std::int32_t>(unit, 0x10)) {
    return out;
  }
  for (const TypeFilter* filter : g_economy.skip) {
    if (filter->id >= 0 && kProtoIsType(proto, filter->id)) {
      return out;
    }
  }
  EconomyColumn held;
  held.both = g_amounts.several;
  if (g_amounts.held) {
    HeldLines(unit, &held);
  }
  if (!gatherers.empty()) {
    std::wstring label = g_strings.gatherers;
    label.resize(label.find_last_not_of(L": ") + 1);
    held.lines.emplace_back(g_economy.gatherersIcon,
                            L"<color=" + g_economy.gatherersColour + L">" + label + L" " + gatherers + L"</color>");
  }
  if (!held.lines.empty()) {
    held.title = ExpandStrings(g_economy.titles[0]);
    out.push_back(held);
  }
  EconomyColumn own;
  own.rate = true;
  std::wstring count;
  std::wstring countTip;
  if (g_amounts.other && uhc::unitinfo::NurseryCount(unit, &count, &countTip)) {
    own.title = ExpandStrings(g_economy.titles[1]);
    own.lines.emplace_back(g_economy.nurseryIcon, count);
    RateLines(unit, &own);
  } else if (g_amounts.trickle) {
    own.title = GatherTitle(unit);
    RateLines(unit, &own);
  }
  if (!own.lines.empty()) {
    out.push_back(own);
  }
  for (EconomyColumn& column : out) {
    for (const auto& [picture, text] : column.lines) {
      column.tip += (column.tip.empty() ? column.title + L"\n" : L"\n") + StripMarkup(text);
    }
    if (column.rate && !countTip.empty()) {
      column.tip += L"\n" + countTip;
    }
  }
  return out;
}

// What the unit holds and what it gathers, pays or gets, which the fill writes in two pairs of label and value: all in
// the rate's value, one line. Right after a fill, never twice on the same texts.
void JoinAmounts(const char* unit) {
  if (!g_amountLine || unit == nullptr) {
    return;
  }
  const std::int32_t held = Field<std::int32_t>(g_panel.panel, kResourceValue);
  const std::int32_t rate = Field<std::int32_t>(g_panel.panel, kRateValue);
  const std::wstring rateLabel = ShownText(Field<std::int32_t>(g_panel.panel, kRateLabel));
  std::wstring line = WithLabel(ShownText(Field<std::int32_t>(g_panel.panel, kResourceLabel)), ShownText(held));
  std::wstring rates = WithLabel(rateLabel, ShownText(rate));
  if (rateLabel.find(L"(<icon") != std::wstring::npos) {  // the fill's own row, a trickle
    const std::wstring all = Trickles(unit);
    rates = all.empty() ? rates : all;
  }
  if (g_tookHeld) {
    line.clear();
  }
  if (!rates.empty() && !g_tookRate) {
    line += (line.empty() ? L"" : L"   ") + rates;
  }
  if (line.empty()) {
    for (const std::int32_t handle : {held, rate}) {
      if ((g_tookHeld || g_tookRate) && ValidHandle(handle)) {
        kGadgetHide(Manager(), handle);
      }
    }
    return;
  }
  Gadget value;
  value.handle = rate;
  value.valid = ValidHandle(rate);
  if (!value.valid) {
    return;
  }
  SetText(&value, line, kWhite, L"");  // the fill gives this gadget a colour only when it writes a rate there
  if (ValidHandle(held)) {
    kGadgetHide(Manager(), held);
  }
}

// Moves a gadget up or down until its top is at `top`, in pixels; how far it went. Its children stay where they are: the
// health bars are the name's (the only way they show in this panel), and the engine's move takes them along.
std::int32_t MoveTo(std::int32_t handle, std::int32_t top) {
  Box box;
  if (!GadgetBox(handle, &box) || box.top == top) {
    return 0;
  }
  void* object = const_cast<char*>(AnyGadget(handle));
  struct Step { float fx, fy; std::int32_t x, y; };
  const Step step{0.0f, 0.0f, 0, top - box.top};
  const Step back{0.0f, 0.0f, 0, box.top - top};
  VirtualAt<void(__thiscall*)(void*, const void*)>(object, 0x3C)(object, &step);
  const std::int32_t* children = Field<const std::int32_t*>(object, 0x1C);  // handles, their count at +20h
  const std::int32_t count = Field<std::int32_t>(object, 0x20);
  for (std::int32_t i = 0; children != nullptr && i < count; ++i) {
    if (void* child = const_cast<char*>(AnyGadget(children[i]))) {
      VirtualAt<void(__thiscall*)(void*, const void*)>(child, 0x3C)(child, &back);
    }
  }
  return step.y;
}

// The top a line of the strip takes: over the one that is `under` it, or in the middle of the strip.
bool LineTop(std::int32_t handle, const Box& strip, std::int32_t under, std::int32_t* top) {
  Box box;
  Box low;
  if (!GadgetBox(handle, &box)) {
    return false;
  }
  const std::int32_t tall = box.bottom - box.top;
  *top = under != 0 && GadgetBox(under, &low) ? low.top - tall : (strip.top + strip.bottom - tall) / 2;
  return true;
}

// The name and its owner in the middle of their strip, or up while there is a line under them. From where they are now:
// the layout is loaded again, and with it their places, when the screen or the interface changes.
void AlignNames() {
  Box strip;
  if (g_panel.nameStrip == 0 || !GadgetBox(g_panel.nameStrip, &strip)) {
    return;
  }
  std::int32_t status = 0;
  for (size_t i = 0; i < g_rows.size() && i < g_panel.rows.size(); ++i) {
    const Gadget& row = g_panel.rows[i];
    if (g_rows[i].gadget == g_name.under && row.valid && row.shown && !row.text.empty()) {
      status = row.handle;
    }
  }
  std::int32_t top = 0;
  for (const Gadget* name : {&g_panel.bigName, &g_panel.smallName}) {
    if (name->valid && LineTop(name->handle, strip, status, &top)) {
      MoveTo(name->handle, top);
    }
  }
  std::int32_t under = 0;
  for (const Gadget* aside : {&g_panel.aside, &g_panel.asideSmall}) {
    under = aside->valid && aside->shown && !aside->text.empty() ? aside->handle : under;
  }
  for (const std::uint32_t amount : {kResourceValue, kRateValue}) {
    const std::int32_t handle = Field<std::int32_t>(g_panel.panel, amount);
    under = under == 0 && !ShownText(handle).empty() ? handle : under;
  }
  const std::int32_t owner = Field<std::int32_t>(g_panel.panel, kOwnerName);
  if (!LineTop(owner, strip, under, &top)) {
    return;
  }
  if (const std::int32_t step = MoveTo(owner, top)) {
    for (const std::int32_t handle : {g_panel.ownerBoard, g_panel.ownerColour}) {
      Box box;
      if (handle != 0 && GadgetBox(handle, &box)) {
        MoveTo(handle, box.top + step);
      }
    }
  }
}

bool Applies(const Row& row, const char* proto) {
  if (row.types.empty()) {
    return true;
  }
  for (const TypeFilter* filter : row.types) {
    if (filter->id >= 0 && kProtoIsType(proto, filter->id)) {
      return true;
    }
  }
  return false;
}

std::wstring ResolveLabel(const std::wstring& label) {
  if (!label.empty() && label[0] == L'\x01') {
    return StringById(_wtoi(label.c_str() + 1));
  }
  return ExpandStrings(label);
}

// A text too wide for a line of `budget` characters (VisibleLength) cut in two lines at a space outside markup: of the
// cuts whose first part fits, the one that makes the two lines most even ("600 600 / 200 200", not "600 600 200 /
// 200"). The first part stays in `text`, the rest goes to `rest`. False when it fits, or no space does.
bool SplitToFit(std::wstring* text, std::wstring* rest, size_t budget) {
  if (VisibleLength(*text) <= budget) {
    return false;
  }
  size_t cut = std::wstring::npos;
  size_t best = static_cast<size_t>(-1);
  bool tag = false;
  for (size_t k = 0; k < text->size(); ++k) {
    const wchar_t c = (*text)[k];
    tag = c == L'<' ? true : (c == L'>' ? false : tag);
    if (c != L' ' || tag || k == 0) {
      continue;
    }
    const size_t first = VisibleLength(text->substr(0, k));
    const size_t second = VisibleLength(text->substr(k + 1));
    if (first <= budget && (std::max)(first, second) < best) {
      best = (std::max)(first, second);
      cut = k;
    }
  }
  if (cut == std::wstring::npos) {
    return false;
  }
  *rest = text->substr(cut + 1);
  text->resize(cut);
  return true;
}

// The last selection the rows were written for, and when.
std::int32_t g_lastUnitId = -1;
std::int32_t g_lastCount = -1;
std::int32_t g_lastStacks = -1;
std::int32_t g_lastBigIndex = -2;
ULONGLONG g_lastTick = 0;
constexpr ULONGLONG kRefreshMs = 250;
bool g_busy = false;

void __stdcall MinUiTail(char* panel, const char* selection, const char* unit, bool minimizedBlock) {
  if (g_busy) {
    return;
  }
  ResolvePanel(panel);
  if (!g_panel.any) {
    return;  // a layout without these gadgets: the normal interface, or one that does not use them
  }
  const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
  const std::int32_t unitId = unit == nullptr ? -1 : Field<std::int32_t>(unit, 0x10);
  const std::int32_t count = selection == nullptr ? 0 : Field<std::int32_t>(selection, 0x14);
  // The portraits move with the number of stacks and the current one.
  const std::int32_t stacks = g_stackReads ? Field<std::int32_t>(panel, kStackPlaced + 4) : 0;
  const std::int32_t bigIndex = g_stackReads ? Field<std::int32_t>(panel, kStackBigIndex) : 0;
  const ULONGLONG now = GetTickCount64();
  if (unitId == g_lastUnitId && count == g_lastCount && stacks == g_lastStacks && bigIndex == g_lastBigIndex &&
      now - g_lastTick < kRefreshMs && !(minimizedBlock && g_economy.on && unit != nullptr && g_amounts.unitId != unitId)) {
    // The panel's own fill wrote its original rows and labels again: the key's texts go back over them.
    if (minimizedBlock) {
      g_busy = true;
      JoinAmounts(unit);
      PlaceName(proto != nullptr && count > 0, stacks);
      AlignNames();
      PaintOwner(count > 0 ? unit : nullptr);
      ApplyStockPlan();
      ApplyStockLabels(unit);
      ApplyReplaces();
      g_busy = false;
    }
    return;
  }
  g_lastUnitId = unitId;
  g_lastCount = count;
  g_lastStacks = stacks;
  g_lastBigIndex = bigIndex;
  g_lastTick = now;
  g_busy = true;
  Blockers blockers;
  CollectBlockers(panel, &blockers);
  std::wstring blockedNames;
  // Each row's text first (empty: hidden), then the spills, then the writes.
  std::vector<std::wstring> texts(g_rows.size());
  std::vector<std::wstring> tips(g_rows.size());
  std::vector<bool> open(g_rows.size(), false);  // valid and not covered: the row is written or hidden this fill
  for (size_t i = 0; i < g_rows.size(); ++i) {
    Gadget& gadget = g_panel.rows[i];
    if (!gadget.valid) {
      continue;
    }
    if (!g_rows[i].keep && Blocked(gadget, blockers)) {
      Hide(&gadget);
      blockedNames += L" " + g_rows[i].gadget;
      continue;
    }
    open[i] = true;
    std::wstring value;
    const bool has = proto != nullptr && Applies(g_rows[i], proto) &&
                     (g_rows[i].item != nullptr ? g_rows[i].item->fn(unit, &value)
                                                : RenderTemplate(g_rows[i].text, unit, &value, g_rows[i].lines));
    if (has) {
      texts[i] = ResolveLabel(g_rows[i].label) + value;
      tips[i] = ResolveLabel(g_rows[i].tip);
      if (g_rows[i].fitDrop) {
        const size_t budget = LineBudget(gadget);
        const std::wstring whole = StripMarkup(texts[i]);
        for (size_t cut = texts[i].rfind(L"   "); VisibleLength(texts[i]) > budget && cut != std::wstring::npos;
             cut = texts[i].rfind(L"   ")) {
          texts[i].resize(cut);
          tips[i] = whole;
        }
      }
    }
  }
  for (size_t i = 0; i < g_rows.size(); ++i) {
    const int j = g_rows[i].spillRow;
    if (j >= 0 && open[i] && open[j] && !texts[i].empty() && texts[j].empty()) {
      std::wstring rest;
      if (SplitToFit(&texts[i], &rest, LineBudget(g_panel.rows[i]))) {
        texts[j] = rest;
        tips[j] = tips[i];
      }
    }
  }
  for (size_t i = 0; i < g_rows.size(); ++i) {
    if (!open[i]) {
      continue;
    }
    if (texts[i].empty()) {
      Hide(&g_panel.rows[i]);
    } else {
      SetText(&g_panel.rows[i], texts[i], 0, tips[i]);
    }
  }
  const bool selected = proto != nullptr && selection != nullptr && count > 0;
  bool mirrored = false;
  if (!g_panel.big.empty()) {
    if (!selected) {
      for (Gadget& gadget : g_panel.big) {
        Hide(&gadget);
      }
      g_stockPlan.clear();
    } else {
      mirrored = FillBigRows(selection, unit, minimizedBlock, blockers, &blockedNames);
    }
  }
  if (selected) {
    if (minimizedBlock) {
      ReadAmounts(unit);
    }
    FillColumns(selection, unit, mirrored);
  } else {
    for (Column& column : g_panel.columns) {
      HideColumn(&column);
    }
    for (Gadget& rod : g_panel.rods) {
      SetVisible(&rod, false);
    }
  }
  FillStats(selected ? unit : nullptr);
  if (minimizedBlock) {
    JoinAmounts(selected ? unit : nullptr);
  }
  PlaceName(selected, stacks);
  AlignNames();
  PaintOwner(selected ? unit : nullptr);
  for (auto& state : g_panel.replaces) {
    state.active = minimizedBlock && state.row >= 0 && g_panel.rows[state.row].shown &&
                   !g_panel.rows[state.row].text.empty();
  }
  if (minimizedBlock && proto != nullptr) {
    ApplyStockLabels(unit);
    ApplyReplaces();
  }
  if (!blockedNames.empty() && !blockers.stack.empty()) {
    LogBlocked(blockers, blockedNames);
  }
  g_busy = false;
}

void OnDatabase(char*) {}

}  // namespace

namespace uhc {

Outcome ApplyMinUiStats(const Config& config) {
  const Config::Args* args = config.First("minUIStats");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  if (args->size() > 1) {
    Log(L"minUIStats: expected at most one argument, the rows file; feature not applied");
    return Outcome::kFailed;
  }
  if (!LoadRows(args->empty() ? std::string() : args->front())) {
    return Outcome::kFailed;
  }
  if (!VerifyAll("minUIStats",
                 {&sites::kStatFillHead, &sites::kStatFillMinGate, &sites::kMinResistsUnitGate, &sites::kMinBlockChoice,
                  &sites::kGadgetByName, &sites::kGadgetRef, &sites::kGadgetRelease, &sites::kGadgetShow,
                  &sites::kGadgetHide, &sites::kBStringFromWide, &sites::kBStringFromId, &sites::kBStringSet,
                  &sites::kBStringAssign, &sites::kBStringFree, &sites::kCurrentUnitRef, &sites::kMaxHitpointsGetter,
                  &sites::kLosGetterHead, &sites::kMaxContained, &sites::kIsA, &sites::kAttackListFill,
                  &sites::kResListGet, &sites::kResourceIconText, &sites::kHoldsResource, &sites::kMainResource,
                  &sites::kHeldAmount, &sites::kUnitCarryCapacity, &sites::kProtoFlag})) {
    return Outcome::kFailed;
  }
  if ((g_columns.on || g_stats.on) &&
      !VerifyAll("minUIStats", {&sites::kGadgetLookup, &sites::kGadgetSetTexture, &sites::kGadgetSetBackground,
                                &sites::kDrawableSetPath})) {
    Log(L"minUIStats: a gadget's picture cannot be set; <attackColumns> and <statColumn> off");
    g_columns.on = g_stats.on = false;
  }
  if (g_economy.on && (!g_columns.on || !g_amountLine || !VerifyAll("minUIStats", {&sites::kResourceNameId}))) {
    Log(L"minUIStats: <economyColumns> needs <attackColumns>, <amountLine> and the resources' names; off");
    g_economy.on = false;
  }
  if (!g_name.strip.empty() && !VerifyAll("minUIStats", {&sites::kGadgetMove})) {
    Log(L"minUIStats: the names cannot be moved; <unitName strip> off");
    g_name.strip.clear();
  }
  if (!g_ownerColour.empty() && !VerifyProgressPie("minUIStats")) {
    Log(L"minUIStats: the owner's colour cannot be drawn; <ownerColour> off");
    g_ownerColour.clear();
  }
  g_trickleReads = g_amountLine && AllMatch({&sites::kUnitActionOfType}) &&
                   (AllMatch({&sites::kAutoGatherRateEntry}) || *reinterpret_cast<const std::uint8_t*>(0x0049EBE4) == 0xE9);
  // The build and regeneration items mirror stock code they never write to; they are checked apart, so another DLL
  // that changed that code turns off only these items (each checks its flag), not the key.
  g_buildReads = AllMatch({&sites::kBuildTickRateHead, &sites::kBuildTickScale, &sites::kBuildTickAdd,
                           &sites::kBuildPointsAddCall, &sites::kBuildPointsAdd, &sites::kBuilderFactor,
                           &sites::kRateLookupHead});
  g_regenReads = AllMatch({&sites::kRegenPlayerHead, &sites::kRegenRateRead});
  if (!g_buildReads || !g_regenReads) {
    Log(L"minUIStats: the stock %ls code is not what these items mirror; %ls left empty",
        !g_buildReads ? L"build tick" : L"regeneration", !g_buildReads ? L"buildTime, buildProgress, buildRate" : L"regen");
  }
  g_anyLookup = AllMatch({&sites::kGadgetLookupAny});
  // Where the stack portraits are is read from the panel after the fill placed them; checked apart too, so a
  // changed stack code only stops the rows from making room for the portraits.
  g_stackReads = AllMatch({&sites::kStackFillReset, &sites::kStackFillCurrent, &sites::kStackFillAppend,
                           &sites::kStackLayoutCall, &sites::kStackLayout, &sites::kGadgetLookupAny});
  if (!g_stackReads) {
    Log(L"minUIStats: the stock stack portrait code is not what the rows read; rows are not hidden under portraits");
  }
  g_attackReads = AllMatch({&sites::kStatFillRowCap, &sites::kAttackRowName, &sites::kAttackRowDamage,
                            &sites::kAttackRowTypeIcon, &sites::kAttackRowRange, &sites::kAttackRowSiege,
                            &sites::kAttackRowCold, &sites::kAttackRowModifier, &sites::kAttackRowTyped,
                            &sites::kActionRawName, &sites::kActionRangeEntry});
  if (!g_attackReads) {
    Log(L"minUIStats: the stock attack row code is not what the rows mirror; attacks past the 9th stat row left out");
  }
  g_abilityReads =
      AllMatch({&sites::kAbilityAvailableTest, &sites::kPowerUnitActionStore, &sites::kPowerUnitActionVtable});
  if (!g_abilityReads && g_filterAbilities) {
    Log(L"minUIStats: the stock ability code is not what the rows mirror; ability attacks shown on every unit");
  }
  // Building armor: the minimized block's resists show only for type Unit (0x698BF6). The gate goes only while the
  // armor test after it is stock: another DLL's armor there (a multiarmor of its own) writes a text made for units only
  // ("0 (null)" on a building), so then buildings keep the stock rule and show no resists row.
  const bool buildingArmor = AllMatch({&sites::kMinResistsArmorTest});
  g_armorOther = !buildingArmor;
  if (!buildingArmor) {
    Log(L"minUIStats: another DLL changed the resists armor test (0x698BFC); building armor not shown, unit armor as "
        L"that DLL writes it (the armor items answer nothing; a <statColumn> shows that DLL's text)");
  }
  // The projectiles per reload (projectilesIcon, the projectiles item): as the data writes them (the default), the key
  // registers the tag reader itself, with no effect on combat; as combat fires them (projectiles="combat"), they are
  // what numberOfShots fires, so its own reader is enough. Another DLL on the shared action tag site only leaves the
  // number out.
  const bool shotTags = !g_projectilesData || uhc::unitinfo::RequestShotTags();
  if (!shotTags) {
    Log(L"minUIStats: the action tags cannot be read; projectiles per reload not shown");
  }
  for (TypeFilter* filter : g_filters) {
    if (!RequestAbstractUnitType(filter->name.c_str(), &filter->id)) {
      return Outcome::kFailed;
    }
  }
  if (!RequestAbstractUnitType("Unit", &g_unitTypeId)) {  // the trainPoints item
    return Outcome::kFailed;
  }
  static const std::uint8_t kNops[6] = {0x90, 0x90, 0x90, 0x90, 0x90, 0x90};
  if (!WriteJmp(sites::kStatFillMinGate.va + 0x41, reinterpret_cast<const void*>(&UhcStatFillMinGate), 11) ||
      (buildingArmor && !WriteBytes(sites::kMinResistsUnitGate.va + 0x14, kNops, sizeof(kNops))) ||
      !AddUnitPanelTail(&MinUiTail) ||
      // After the tail hook, which verifies these bytes too: the minimized block also runs for a minimized layout
      // loaded without the profile option.
      !WriteJmp(sites::kMinBlockChoice.va, reinterpret_cast<const void*>(&UhcMinBlockChoice), 11)) {
    return Outcome::kFailed;
  }
  int refs = 0;
  for (const ItemInfo& item : kItems) {
    refs += AddDataRef(item.ref, kDataRefString, item.provider) ? 1 : 0;
  }
  Log(L"minUIStats: %u rows and %ls from %ls; %ls; %d data refs {uhc...} (UI only); rows give way to the stack "
      L"portraits and %u avoid gadgets; %u stock labels; attack rows: %ls, %ls, %ls, ability attacks %ls",
      static_cast<unsigned>(g_rows.size()), g_big.on ? L"the normal interface's stat rows" : L"no stat rows",
      g_file.c_str(), buildingArmor ? L"building armor shown in the minimized panel's resists" : L"no building armor",
      refs, static_cast<unsigned>(g_avoid.size()), static_cast<unsigned>(g_labels.size()),
      g_big.takeStock ? L"the original ones written by the key" : L"the original ones kept",
      g_big.rofIcon.empty() ? L"no ROF" : L"ROF after the damage",
      g_big.projectilesIcon.empty() ? L"no projectiles"
      : !shotTags                   ? L"no projectiles (tags not read)"
      : g_projectilesData           ? L"projectiles per reload after it (the tags as the data writes them)"
                                    : L"projectiles per reload after it (as numberOfShots fires them)",
      g_filterAbilities && g_abilityReads ? L"only when enabled" : L"all");
  Log(L"minUIStats: multipliers %ls; help text lines for ROF %ls and projectiles %ls",
      g_big.trimZeros ? L"without their trailing zeros" : L"as written", g_big.rofTip.empty() ? L"off" : L"on",
      g_big.projectilesTip.empty() ? L"off" : L"on");
  (void)&OnDatabase;
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/minuistats_hooks.asm

```asm
; minUIStats (features/minuistats.cpp): the stat panel fill's minimized-interface gate. Entered through a jmp written
; over the stock code; leaves through an explicit jmp to one of the two stock continuations.
.686
.model flat, c
option casemap :none

include common.inc

EXTERNDEF g_uhcMinUiForceFill:DWORD     ; 1 while minUIStats runs the fill for the minimized panel's rows

.data
statFillReturn  dd 004D81A1h    ; pop edi / ... / ret 4: the fill's end, stock with option 49h
statFillGo      dd 004D7267h    ; lea ecx,[esp+14h]: the first row
minBlockGo      dd 006987D7h    ; the selection panel's minimized block
panelTailGo     dd 004C8281h    ; the fill's tail (the shared tail hook, unitpanel.cpp)

.code

; Replaces 0x4C8276..0x4C8280 (cmp byte ptr [esp+5Eh],1 / je 6987D7h) in the selection panel fill FUN_004C7E52:
; byte [esp+5Eh] is profile option 49h, optionminimizedui. Stock runs the minimized block with the option on.
; This also runs it when the panel was built from a minimized layout with the option off (another DLL can force
; that layout without the option): the panel's unitHitPointsLabel handle [panel+2F0h] (bound at 0x9BAD77) is a real
; gadget only in the minimized layouts. The byte is then set to 1, as the block's way back and the tail read it.
; EAX is kept (the block and the tail reload what they use: EBX, the unit, is untouched); the flags are dead.
UhcMinBlockChoice PROC
    TRACE_ONCE "minUIStats minimized block choice (0x4C8276)"
    cmp byte ptr [esp+5Eh], 1
    je minimized
    push eax
    mov eax, dword ptr [esp+4+50h]      ; the panel
    mov eax, dword ptr [eax+2F0h]       ; its unitHitPointsLabel handle
    test eax, eax
    jz normal
    cmp eax, dword ptr ds:[00C672C0h]   ; the "no gadget" handle
    je normal
    pop eax
    mov byte ptr [esp+5Eh], 1
minimized:
    jmp minBlockGo
normal:
    pop eax
    jmp panelTailGo
UhcMinBlockChoice ENDP

; Replaces 0x4D725C..0x4D7266 (cmp byte ptr [esp+63h],1 / je 4D81A1h) in FUN_004D70ED: byte [esp+63h] is profile
; option 49h, optionminimizedui, read just above. Stock returns there; this goes on to the rows when the DLL asked
; for them (g_uhcMinUiForceFill), and otherwise does what stock does. Registers are untouched; the flags are dead
; at both continuations (lea, then the fill's own tests).
UhcStatFillMinGate PROC
    TRACE_ONCE "minUIStats stat fill gate (0x4D725C)"
    cmp byte ptr [esp+63h], 1
    jne go
    cmp g_uhcMinUiForceFill, 0
    jne go
    jmp statFillReturn
go:
    jmp statFillGo
UhcStatFillMinGate ENDP

END
```

## minUILayout

Contract: [minUILayout](../porting-to-another-dll.md#minuilayout).

Besides the core helpers, it needs: [`datarefs.h`](helpers.md#data-refs), [`unitinfo.h`](helpers.md#unit-info-for-the-panels), [`unittypes.h`](helpers.md#extra-abstract-unit-types), [`worldref.h`](helpers.md#which-match-it-is), [`worldtick.h`](helpers.md#world-tick).

Sites: `BStringFree` `0x4010CA` (31 B), `BStringFromWide` `0x401A12` (40 B), `SelectionOfGame` `0x4051B6` (14 B), `UiFindAnywhere` `0x433A2C` (14 B), `BStringAssign` `0x443BB8` (15 B), `DrawableSetTexture` `0x445060` (47 B), `GadgetSetRect` `0x4481BC` (46 B), `GadgetMove` `0x44B7D0` (47 B), `PlayerById` `0x44CB21` (30 B), `UnitById` `0x44CC6D` (58 B), `IsA` `0x44D7FA` (105 B), `MapViewInset` `0x44FBEA` (48 B), `CommandPanelShow` `0x454394` (18 B), `GadgetUpdate` `0x460D60` (56 B), `ShipmentShare` `0x465A33` (97 B), `AgeBarCut` `0x465DEE` (122 B), `SelectionPanelShow` `0x4D6EDA` (18 B), `ButtonSetStates` `0x5BE665` (87 B), `DrawableSetPath` `0x6388D6` (54 B), `SelectionPanelShowReplay` `0x76002C` (18 B), `SelectionPanelShowScreen` `0x76325F` (18 B), `NoticePlace` `0x8C1BB8` (65 B).

### src/features/minuilayout.cpp

```cpp
// minUILayout [selection <gadget>]... [log]: what a minimized layout with the command grid at the bottom needs from
// the engine. Nothing changes unless the layout has a gadget named uhcMinUILayout (any type, it may be off the
// screen): the normal interface and any other minimized layout stay stock with the key on.
//
// - The map view fills the screen. Stock ends it at the top of the command panel (0x44FC12: screen height - the
//   root gadget's top), so a panel narrower than the screen has a black strip beside it.
// - With a gadget named uhcShipsDial, the bar of the next shipment round the flag: its picture has 130 steps of it, and the
//   key shows the one of the moment. Without it, and with a gadget named uhcShipsRing, the edge of the flag, the gadgets uhcShipsBar0 to 4 are laid on it as five strips,
//   clockwise from 12 o'clock, as far as the next shipment has come, between the brass line and the dark one of the
//   picture ui\uhc\ring: the share of the stock bar shipsTimerFG (0x465A33), which has no picture in such a layout. They belong inside the stock bar's background shipsTimerBG,
//   which the game shows with a home city, and deletes when the player changes to the normal interface.
// - With a gadget named uhcAgeBar (it may be off the screen), the age-up bar uimain-AgeAdvFG has the picture
//   ui\uhc\age_1 to age_5 of the shown player's age. Stock cuts the bar to its share at every update: it takes the
//   left and right of uimain-AgeAdvBG's texture coordinates and keeps the bar's own top and bottom, so the pictures
//   have the bar at the same left and right as the stock texture, and fill it from top to bottom.
// - With a gadget named uhcAgeBoard, the age-up bar's container uimain-Score has no picture: the layout draws its own.
//   Both of them are in the main interface file, which the normal interface shares: a switch to it gives them back what they had.
// - With a gadget named uhcMapButtons (it may be off the screen), the minimap's filter button has the pictures
//   ui\ingame\uhc_map_{all,military,econ}_{normal,depressed,active}. The game gives it the ones of the button sets
//   MinimapFilter{Normal,Military,Economic}Min whenever the filter changes, whatever the layout says.
// - With a gadget named uhcNoticeBottom, the game's notice in the middle (NotifyTextDisplay: "choose a place...") ends
//   at its top. Stock puts it right over the flag's button, out of the screen when the flag is at the top.
// - With a gadget named uhcPowersMiddle, the buttons of the wonders' powers that show (WonderPowerPanel-Button0 to 4)
//   stay centred on its middle: the game fills them from the left.
// - While the training queue's column (uiunittrainingpanel) shows a unit, the chat's text and its input box stand at the
//   column's right, and go back when it empties. The game keeps the text on two invisible gadgets of the layout
//   (chatOutputDisplayBorder-defaultLocation, -besideChatLocation), looked at whenever a line is written: they, the
//   box, the history's frame and the lines that show already are moved, and only when the column appears or goes.
// - With the key legacyMinUI, for the player to choose in the options menu: the layout's other arrangement, whose pieces
//   are in the same files, hidden. Those of kLegacyPairs show in place of the ones they stand for, and each gadget of
//   the game in kLegacyMoved goes where the layout has a gadget uhcLegacy-<its name>. All of it is undone, or done,
//   at once when the choice changes, and when the player changes to the normal interface.
// - The gadgets named on the cfg line (default unitselectionpanel and commandpanel2) are hidden while nothing is
//   selected ([0x4051B6(game)+8] = 0), and the command panel also while no selected unit is the shown player's (it
//   would be an empty strip: the game gives no buttons for another player's units or nature's; an empty native
//   socket has nativePreview's), from Direct3D's Present like techGadgets, so also while paused. The key shows
//   again only what it hid itself: a gadget the engine hides (a cinematic, the home city) stays hidden. The match
//   screen shows the command panel again on every update (0x4543A1): that call is redirected.
// - {uhcVillagerPop} and {uhcMilitaryPop}: the population of the shown player's units of type AbstractVillager
//   (a mod's fishing boats may be of it too) and Military, with the decimals of decimalPopulation; counted in the world
//   update every 500 ms of game time.
// Interface only: nothing reaches the simulation or the network.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <string>
#include <vector>

#include "../d3d9hooks.h"
#include "../datarefs.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../menuoptions.h"
#include "../panelbuttons.h"
#include "../patch.h"
#include "../uigadgets.h"
#include "../unitinfo.h"
#include "../unittypes.h"
#include "../worldref.h"
#include "../worldtick.h"

extern "C" {
bool __stdcall UhcNpChooserPreview(const char* unit);  // nativepreview.cpp: false with that key off
void UhcMapViewInset();  // hooks/minuilayout_hooks.asm
void UhcNoticePlace();
bool __stdcall UhcMinLayoutOn();
void __stdcall UhcPlaceNotice(char* notice);
}

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +3C0h the shown player
constexpr const char* kMarker = "uhcMinUILayout";
constexpr const char* kCommandPanel = "commandpanel2";
constexpr std::uint32_t kPlayerAge = 0x50;         // [player+50h], 0 for the first one
constexpr std::int32_t kAges = 5;                  // the pictures age_1 to age_5
constexpr std::uint32_t kUiGlobal = 0x00C67310;    // [[+920h]+234h] the match screen's number
constexpr std::uint32_t kScreens = 0x00C66244;     // [+64h] the screens: [+4] their pointers, [+8] how many
constexpr std::uint32_t kMatchScreen = 0x00B92C98;  // its vtable
constexpr std::uint32_t kChat = 0x274;              // [screen+274h] the chat's text, as at 0x70B8B3
constexpr std::uint32_t kGadgetBackground = 0x58;  // a gadget's background drawable
constexpr std::uint32_t kScreenFilter = 0x234;     // [screen+234h] the minimap's filter button
constexpr std::uint32_t kScreenFilterNow = 0x42C;  // [screen+42Ch] 0 all, 1 military, 2 economic, as at 0x64562E
constexpr std::uint32_t kStateCount = 0x198;       // a button's states: how many, and their drawables at +1A0h
constexpr std::uint32_t kStates = 0x1A0;
constexpr std::uint32_t kStateButton = 0x00B90B58;  // the vtable of type="stateButton", the filter button's
constexpr std::uint32_t kUiDrawable = 0x00B988B0;   // the vtable of the interface's drawable
constexpr std::uint32_t kDrawableTexture = 0xA8;    // its texture's handle, then the second argument of vtable +78h
constexpr std::uint32_t kDrawableCoords = 0xC0;     // null, or its four texture coordinates
constexpr const wchar_t* kNoPicture = L"ui\\uhc\\empty";
constexpr DWORD kRetryMs = 250;
constexpr DWORD kBarsMs = 100;
constexpr std::int32_t kTickMs = 500;
constexpr std::int32_t kMaxUnits = 100000;  // sanity bound on the player's unit list
constexpr int kMaxLogLines = 300;
constexpr std::int32_t kMaxChatLines = 64;

using SelectionOfGameFn = const char*(__thiscall*)(const char* game);
using UnitByIdFn = const char*(__thiscall*)(const void* world, std::int32_t id);
using PlayerByIdFn = const char*(__thiscall*)(const void* world, std::int32_t id);
using ProtoIsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t type);
using BStringAssignFn = void(__thiscall*)(wchar_t** self, const void* source, std::int32_t, std::int32_t);
using BStringFromWideFn = void*(__thiscall*)(wchar_t** self, const wchar_t* text);
using BStringFreeFn = void(__thiscall*)(wchar_t** self);
using UpdateGadgetFn = void(__thiscall*)(void* manager, std::int32_t handle);
using ShipmentShareFn = float(__thiscall*)(const char* player);  // 0 to 1, the stock bar's own share
const auto kSelectionOfGame = reinterpret_cast<SelectionOfGameFn>(0x004051B6);
const auto kUnitById = reinterpret_cast<UnitByIdFn>(0x0044CC6D);
const auto kPlayerById = reinterpret_cast<PlayerByIdFn>(0x0044CB21);
const auto kProtoIsType = reinterpret_cast<ProtoIsTypeFn>(0x0044D7FA);
const auto kBStringAssign = reinterpret_cast<BStringAssignFn>(0x00443BB8);
const auto kBStringFromWide = reinterpret_cast<BStringFromWideFn>(0x00401A12);
const auto kBStringFree = reinterpret_cast<BStringFreeFn>(0x004010CA);
const auto kUpdateGadget = reinterpret_cast<UpdateGadgetFn>(uhc::sites::kGadgetUpdate.va);
const auto kShipmentShare = reinterpret_cast<ShipmentShareFn>(0x00465A33);

using uhc::ui::SetRect;

template <typename T>
T Field(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

// A gadget found by name in any panel, its handle kept until it goes stale (a rebuilt interface), and looked up
// again at most every kRetryMs while missing.
struct Named {
  std::string name;
  std::int32_t handle = 0;
  DWORD lastLookup = 0;
  bool looked = false;
  bool hiddenByKey = false;
  bool ownOnly = false;  // the command panel: only with a unit of the shown player selected, or a previewed socket

  std::int32_t Resolve() {
    if (handle != 0 && uhc::ui::Gadget(handle, uhc::ui::kAnyGadget) != nullptr) {
      return handle;
    }
    const DWORD now = GetTickCount();
    if (looked && handle == 0 && now - lastLookup < kRetryMs) {
      return 0;
    }
    looked = true;
    lastLookup = now;
    hiddenByKey = false;
    handle = uhc::ui::FindAnywhere(name.c_str());
    return handle;
  }
};

Named g_marker{kMarker};
Named g_dial{"uhcShipsDial"};
Named g_ring{"uhcShipsRing"};
Named g_bar[] = {{"uhcShipsBar0"}, {"uhcShipsBar1"}, {"uhcShipsBar2"}, {"uhcShipsBar3"}, {"uhcShipsBar4"}};
constexpr std::size_t kBarPieces = std::size(g_bar);
Named g_noticeBottom{"uhcNoticeBottom"};
Named g_powersMiddle{"uhcPowersMiddle"};
Named g_powers{"uiwonderpowerpanel"};
Named g_power[] = {{"WonderPowerPanel-Button0"}, {"WonderPowerPanel-Button1"}, {"WonderPowerPanel-Button2"},
                   {"WonderPowerPanel-Button3"}, {"WonderPowerPanel-Button4"}};
Named g_ageMark{"uhcAgeBar"};
Named g_ageBoard{"uhcAgeBoard"};
Named g_ageBox{"uimain-Score"};
Named g_mapButtons{"uhcMapButtons"};
Named g_ageBar{"uimain-AgeAdvFG"};
Named g_column{"unitTrainingPanel"};
Named g_columnFirst{"unittrainpanel-unitButton0"};
Named g_chatInput{"chatInput"};
std::vector<Named> g_gadgets;
bool g_log = false;
int g_logLines = 0;
bool g_present = false;
bool g_bars = false;            // the shipments' bar, the age bar's pictures and the filter button's can be drawn
DWORD g_lastBars = 0;
std::int32_t g_ageShown = -1;    // the age whose picture the age-up bar has

uhc::WorldRef g_world;  // the world the populations belong to
std::int32_t g_player = -1;
std::int32_t g_elapsed = 0;
std::int32_t g_villagerType = -1;
std::int32_t g_militaryType = -1;
std::int32_t g_villagers = 0;  // stored times PopulationScale()
std::int32_t g_military = 0;

const char* Game() { return *reinterpret_cast<const char* const*>(kGameGlobal); }

const char* World(const char* game) { return game == nullptr ? nullptr : Field<const char*>(game, 0x13C); }

// True if a selected unit is the shown player's ([game+3C0h]): entries [selection+4] of 12 bytes, the unit ID at +8.
bool OwnUnitSelected(const char* game, const char* selection) {
  const char* entries = Field<const char*>(selection, 0x04);
  const std::int32_t count = Field<std::int32_t>(selection, 0x08);
  for (std::int32_t i = 0; entries != nullptr && i < count && i < kMaxUnits; ++i) {
    const std::int32_t id = Field<std::int32_t>(entries + i * 12, 0x08);
    const char* unit = id < 0 ? nullptr : kUnitById(World(game), id);
    const char* owner = unit == nullptr ? nullptr : Field<const char*>(unit, 0x44);
    if (owner != nullptr && Field<std::int32_t>(owner, 0) == Field<std::int32_t>(game, 0x3C0)) {
      return true;
    }
  }
  return false;
}

// True if a selected unit gets nativePreview's read-only buttons in the command panel.
bool PreviewSelected(const char* game, const char* selection) {
  const char* entries = Field<const char*>(selection, 0x04);
  const std::int32_t count = Field<std::int32_t>(selection, 0x08);
  for (std::int32_t i = 0; entries != nullptr && i < count && i < kMaxUnits; ++i) {
    const std::int32_t id = Field<std::int32_t>(entries + i * 12, 0x08);
    if (id >= 0 && UhcNpChooserPreview(kUnitById(World(game), id))) {
      return true;
    }
  }
  return false;
}

void ApplySelection() {
  const char* game = Game();
  if (World(game) == nullptr || uhc::ui::Manager() == nullptr || !UhcMinLayoutOn()) {
    return;
  }
  const char* selection = kSelectionOfGame(game);
  const bool any = selection != nullptr && Field<std::int32_t>(selection, 0x08) > 0;
  const bool own = any && (OwnUnitSelected(game, selection) || PreviewSelected(game, selection));
  for (Named& gadget : g_gadgets) {
    const bool selected = gadget.ownOnly ? own : any;
    const std::int32_t handle = gadget.Resolve();
    if (handle == 0) {
      continue;
    }
    const int state = uhc::ui::ShownState(handle);
    if (!selected && state == 1) {
      uhc::ui::Show(handle, false);
      gadget.hiddenByKey = true;
    } else if (selected && gadget.hiddenByKey) {
      gadget.hiddenByKey = false;
      if (state == 0) {
        uhc::ui::Show(handle, true);
        // Stock updates a panel once a second, and only while it shows: until then this one would have no buttons.
        kUpdateGadget(uhc::ui::Manager(), handle);
      }
    } else {
      continue;
    }
    if (g_log && g_logLines < kMaxLogLines) {
      ++g_logLines;
      uhc::Log(L"minUILayout: %hs %ls", gadget.name.c_str(), selected ? L"shown: units selected"
                                                                      : L"hidden: no selection for it");
    }
  }
}

template <typename Fn>
Fn VirtualAt(void* object, std::uint32_t offset) {
  return *reinterpret_cast<Fn*>(*reinterpret_cast<char**>(object) + offset);
}

// Another picture in a drawable of the interface (vtable +7Ch): it keeps its texture coordinates.
void SetPicture(void* drawable, const wchar_t* path) {
  wchar_t* text = nullptr;
  kBStringFromWide(&text, path);
  VirtualAt<void(__thiscall*)(void*, wchar_t* const*, std::int32_t)>(drawable, 0x7C)(drawable, &text, -1);
  kBStringFree(&text);
}

// Another picture in a gadget's background drawable, as a picture of the unit panel. The gadget, or null.
void* SetBackground(std::int32_t handle, const wchar_t* path) {
  void* gadget = uhc::ui::Gadget(handle, uhc::ui::kAnyGadget);
  void* drawable = gadget == nullptr ? nullptr : Field<void*>(gadget, kGadgetBackground);
  if (drawable == nullptr) {
    return nullptr;
  }
  SetPicture(drawable, path);
  return gadget;
}

// A gadget of the main interface file while it has a picture of this layout, with what it had: that file is loaded once for both
// interfaces, so a switch in the match does not bring the stock picture back.
struct Lent {
  std::int32_t handle = 0;
  std::int32_t texture = 0;
  std::int32_t extra = 0;
  bool hasCoords = false;
  float coords[4] = {};

  // Keeps what the gadget has now, once per gadget. False when it is no gadget with the interface's own drawable.
  bool Keep(std::int32_t gadgetHandle) {
    if (gadgetHandle != 0 && gadgetHandle == handle) {
      return true;
    }
    const void* gadget = uhc::ui::Gadget(gadgetHandle, uhc::ui::kAnyGadget);
    const void* drawable = gadget == nullptr ? nullptr : Field<const void*>(gadget, kGadgetBackground);
    if (drawable == nullptr || Field<std::uint32_t>(drawable, 0) != kUiDrawable) {
      return false;
    }
    handle = gadgetHandle;
    texture = Field<std::int32_t>(drawable, kDrawableTexture);
    extra = Field<std::int32_t>(drawable, kDrawableTexture + 4);
    const float* now = Field<const float*>(drawable, kDrawableCoords);
    hasCoords = now != nullptr;
    if (hasCoords) {
      std::copy(now, now + 4, coords);
    }
    return true;
  }

  // Puts it back, unless the gadget is gone (another match).
  void GiveBack() {
    void* gadget = handle == 0 ? nullptr : uhc::ui::Gadget(handle, uhc::ui::kAnyGadget);
    void* drawable = gadget == nullptr ? nullptr : Field<void*>(gadget, kGadgetBackground);
    handle = 0;
    if (drawable == nullptr || Field<std::uint32_t>(drawable, 0) != kUiDrawable) {
      return;
    }
    VirtualAt<void(__thiscall*)(void*, std::int32_t, std::int32_t)>(drawable, 0x78)(drawable, texture, extra);
    if (hasCoords) {
      VirtualAt<void(__thiscall*)(void*, float, float, float, float)>(gadget, 0xD8)(gadget, coords[0], coords[1],
                                                                                    coords[2], coords[3]);
    }
  }
};
Lent g_ageBarLent, g_ageBoxLent;

// The picture of the shown player's age in the age-up bar, once per age and per bar: its drawable gets another texture
// and the bar its whole height (+0D8h: left, top, right, bottom; stock
// writes the left and the right again on its next update).
void ApplyAge(const char* player) {
  if (g_ageMark.Resolve() == 0) {
    return;
  }
  const std::int32_t handle = g_ageBar.Resolve();
  const std::int32_t age = (std::min)((std::max)(Field<std::int32_t>(player, kPlayerAge), 0), kAges - 1);
  if (handle == 0 || (handle == g_ageBarLent.handle && age == g_ageShown) || !g_ageBarLent.Keep(handle)) {
    return;
  }
  wchar_t path[32];
  swprintf_s(path, L"ui\\uhc\\age_%d", age + 1);
  void* bar = SetBackground(handle, path);
  if (bar == nullptr) {
    return;
  }
  VirtualAt<void(__thiscall*)(void*, float, float, float, float)>(bar, 0xD8)(bar, 0.0f, 0.0f, 0.0f, 1.0f);
  g_ageShown = age;
  uhc::Log(L"minUILayout: the age bar shows %ls", path);
}

// No picture in the age-up bar's stock container when the layout draws its own.
void ApplyAgeBoard() {
  const std::int32_t handle = g_ageBoard.Resolve() == 0 ? 0 : g_ageBox.Resolve();
  if (handle != 0 && handle != g_ageBoxLent.handle && g_ageBoxLent.Keep(handle)) {
    SetBackground(handle, kNoPicture);
  }
}

// The powers' row moved so that the buttons that show are centred. In pixels: [gadget+30h] left, [gadget+40h] right.
void CentrePowers() {
  const void* middle = uhc::ui::Gadget(g_powersMiddle.Resolve(), uhc::ui::kAnyGadget);
  void* row = middle == nullptr ? nullptr : uhc::ui::Gadget(g_powers.Resolve(), uhc::ui::kAnyGadget);
  if (row == nullptr) {
    return;
  }
  std::int32_t left = INT32_MAX;
  std::int32_t right = INT32_MIN;
  for (Named& power : g_power) {
    const std::int32_t handle = power.Resolve();
    if (uhc::ui::ShownState(handle) == 1) {
      const void* button = uhc::ui::Gadget(handle, uhc::ui::kAnyGadget);
      left = (std::min)(left, Field<std::int32_t>(button, 0x30));
      right = (std::max)(right, Field<std::int32_t>(button, 0x40));
    }
  }
  if (left >= right) {
    return;
  }
  const std::int32_t off = Field<std::int32_t>(middle, 0x30) + Field<std::int32_t>(middle, 0x40) - left - right;
  if (off >= -1 && off <= 1) {
    return;
  }
  struct { float fx, fy; std::int32_t x, y; } step{0.0f, 0.0f, off / 2, 0};
  VirtualAt<void(__thiscall*)(void*, const void*)>(row, 0x3C)(row, &step);
}

struct Step {
  float fx, fy;
  std::int32_t x, y;
};

// Moves a gadget and its children sideways, in pixels.
void MoveBy(std::int32_t handle, std::int32_t dx) {
  if (void* gadget = uhc::ui::Gadget(handle, uhc::ui::kAnyGadget)) {
    const Step step{0.0f, 0.0f, dx, 0};
    VirtualAt<void(__thiscall*)(void*, const void*)>(gadget, 0x3C)(gadget, &step);
  }
}

// The match screen, or null outside a match.
const char* Screen() {
  const char* ui = *reinterpret_cast<const char* const*>(kUiGlobal);
  const char* owner = ui == nullptr ? nullptr : Field<const char*>(ui, 0x920);
  const char* all = *reinterpret_cast<const char* const*>(kScreens);
  const char* screens = all == nullptr ? nullptr : Field<const char*>(all, 0x64);
  if (owner == nullptr || screens == nullptr) {
    return nullptr;
  }
  const std::int32_t index = Field<std::int32_t>(owner, 0x234);
  if (index < 0 || index >= Field<std::int32_t>(screens, 0x08)) {
    return nullptr;
  }
  const char* screen = Field<const char* const*>(screens, 0x04)[index];
  return screen == nullptr || Field<std::uint32_t>(screen, 0) != kMatchScreen ? nullptr : screen;
}

// Its chat text: [+8] the text's box, [+0Ch] and [+10h] the box's two places, [+70h] the lines that show (handles,
// count [+74h]). Null before the game has found them.
const char* Chat() {
  const char* screen = Screen();
  return screen == nullptr || Field<std::uint8_t>(screen, kChat) == 0 ? nullptr : screen + kChat;
}

// How far right the chat stands from its place in the layout, and the gadget that was moved: a layout loaded again has
// them back in place, under new handles.
struct Aside {
  std::int32_t handle = 0;
  std::int32_t by = 0;
};
Aside g_chatPlace, g_chatBeside, g_chatBox;

// The chat's text beside the column while it shows a unit (beside), else in its own place.
void PlaceChat(bool beside) {
  const char* chat = Chat();
  if (chat == nullptr) {
    return;
  }
  const std::int32_t place = Field<std::int32_t>(chat, 0x0C);
  const void* home = uhc::ui::Gadget(place, uhc::ui::kAnyGadget);
  if (home == nullptr) {
    return;
  }
  if (g_chatPlace.handle != place) {
    g_chatPlace = {place, 0};
  }
  const std::int32_t left = Field<std::int32_t>(home, 0x30) - g_chatPlace.by;
  std::int32_t by = 0;
  const std::int32_t first = beside ? g_columnFirst.Resolve() : 0;
  if (first != 0 && uhc::ui::ShownState(g_column.Resolve()) == 1 && uhc::ui::ShownState(first) == 1) {
    // as far from the column as from the edge of the screen
    const std::int32_t right = Field<std::int32_t>(uhc::ui::Gadget(first, uhc::ui::kAnyGadget), 0x40);
    by = right > left ? (std::max)(right, 0) : 0;
  }
  const std::int32_t step = by - g_chatPlace.by;
  const auto move = [by](Aside& what, std::int32_t handle) {
    if (what.handle != handle) {
      what = {handle, 0};
    }
    if (handle != 0 && what.by != by) {
      MoveBy(handle, by - what.by);
      what.by = by;
    }
  };
  move(g_chatPlace, place);
  move(g_chatBeside, Field<std::int32_t>(chat, 0x10));
  move(g_chatBox, g_chatInput.Resolve());
  if (step == 0) {
    return;
  }
  MoveBy(Field<std::int32_t>(chat, 0x08), step);  // the history's frame: the game moves it only with the next line
  const std::int32_t* lines = Field<const std::int32_t*>(chat, 0x70);
  const std::int32_t count = Field<std::int32_t>(chat, 0x74);
  for (std::int32_t i = 0; lines != nullptr && i < count && i < kMaxChatLines; ++i) {
    MoveBy(lines[i], step);
  }
  static int logged = 0;
  if (g_log || logged < 2) {
    ++logged;
    uhc::Log(L"minUILayout: the chat stands %d px from its place (%d lines moved; the queue's column %ls)", by, count,
             by != 0 ? L"shows" : L"is empty");
  }
}

// The next shipment's bar on the flag's edge: five pieces, clockwise from the middle of the top, that together go round
// it once, each as long as the share reaches into it. One with nothing to show stands outside the screen.
void PlaceBar(const void* ring, float share) {
  std::int32_t left = Field<std::int32_t>(ring, 0x30), top = Field<std::int32_t>(ring, 0x34);
  std::int32_t right = Field<std::int32_t>(ring, 0x40), bottom = Field<std::int32_t>(ring, 0x44);
  // The picture ring is 48 pixels tall: a brass line of 2, the green's groove, a dark line of 1; 8 in all.
  const std::int32_t rim = (std::max)((bottom - top + 12) / 24, 1);
  const std::int32_t edge = (std::max)((8 * (bottom - top) + 24) / 48 - rim - 1, 2);
  left += rim;
  top += rim;
  right -= rim;
  bottom -= rim;
  const std::int32_t middle = (left + right) / 2;
  const std::int32_t across = right - left - edge, down = bottom - top - edge;
  const std::int32_t length[kBarPieces] = {right - middle, down, across, down, middle - left - edge};
  std::int32_t rest = 0;
  for (const std::int32_t piece : length) {
    rest += piece;
  }
  rest = static_cast<std::int32_t>(std::lround((std::min)((std::max)(share, 0.0f), 1.0f) * static_cast<float>(rest)));
  for (std::size_t i = 0; i < kBarPieces; ++i) {
    const std::int32_t done = (std::min)(rest, length[i]);
    rest -= done;
    if (done <= 0) {
      SetRect(g_bar[i].Resolve(), -64, -64, -60, -60);
    } else if (i == 0) {
      SetRect(g_bar[i].Resolve(), middle, top, middle + done, top + edge);
    } else if (i == 1) {
      SetRect(g_bar[i].Resolve(), right - edge, top + edge, right, top + edge + done);
    } else if (i == 2) {
      SetRect(g_bar[i].Resolve(), right - edge - done, bottom - edge, right - edge, bottom);
    } else if (i == 3) {
      SetRect(g_bar[i].Resolve(), left, bottom - edge - done, left + edge, bottom - edge);
    } else {
      SetRect(g_bar[i].Resolve(), left + edge, top, left + edge + done, top + edge);
    }
  }
}

// The same bar as one picture with all its steps, in a gadget uhcShipsDial: 1024 x 512 with 130 of 75 x 48, each in a cell of 76 x
// 49, 13 in a row from the top left; the first one empty and the last one full.
void ShowBarStep(std::int32_t handle, float share) {
  constexpr std::int32_t kSteps = 130, kInRow = 13;
  static std::int32_t lastHandle = 0, lastStep = -1;
  const std::int32_t step = share >= 1.0f ? kSteps - 1
                                          : (std::min)(static_cast<std::int32_t>(std::lround((std::max)(share, 0.0f) * (kSteps - 1))),
                                                       kSteps - 2);
  void* gadget = uhc::ui::Gadget(handle, uhc::ui::kAnyGadget);
  if (gadget == nullptr || (handle == lastHandle && step == lastStep)) {
    return;
  }
  lastHandle = handle;
  lastStep = step;
  const float left = static_cast<float>(step % kInRow * 76), top = static_cast<float>(step / kInRow * 49);
  VirtualAt<void(__thiscall*)(void*, float, float, float, float)>(gadget, 0xD8)(gadget, left / 1024.0f, top / 512.0f,
                                                                                (left + 75.0f) / 1024.0f, (top + 48.0f) / 512.0f);
}

// The bar for the shown player. Its gadgets are the stock bar's own, so the game hides and deletes them with it.
void ApplyShipments(const char* player, std::int32_t playerId) {
  const std::int32_t dial = g_dial.Resolve();
  const void* ring = dial != 0 ? nullptr : uhc::ui::Gadget(g_ring.Resolve(), uhc::ui::kAnyGadget);
  if (dial == 0 && ring == nullptr) {
    return;
  }
  const float share = kShipmentShare(player);
  static bool logged = false;
  if (!logged) {
    logged = true;
    uhc::Log(L"minUILayout: the shipments' bar runs (player %d, %.0f%% of the next one)", playerId, share * 100.0f);
  }
  if (dial != 0) {
    ShowBarStep(dial, share);
  } else {
    PlaceBar(ring, share);
  }
}

// legacyMinUI: the layout's other arrangement (off: the one the files show).
bool g_legacy = false;
struct Pair {
  Named now, old;
};
struct Moved {
  Named gadget, place;    // place: the hidden gadget uhcLegacy-<name>
  std::int32_t home = 0;  // the handle whose own place x, y is
  std::int32_t x = 0, y = 0, width = 0;
  bool wide = false;  // takes the place's width too, with what is inside kept in the middle
  bool city = false;  // of the flag and the shipments, which the home city's cards would cover
};
std::vector<Pair> g_legacyPairs;
std::vector<Moved> g_legacyMoved;
Named g_cityHeader{"homecitytransportpanel-header"};
Named g_cityPlace{"uhcLegacy-uhcPopulationOld"}, g_cityOpen{"uhcLegacy-cityOpen"};  // their box, and with the city open
std::vector<Named> g_legacyHolders;  // the resource panels, two per pair: as large as the arrangement that shows

void NameLegacy() {
  g_legacyPairs.push_back({{"uhcPopulation"}, {"uhcPopulationOld"}});
  g_legacyPairs.push_back({{"uhcAgeBoard"}, {"uhcAgeBoardOld"}});
  for (const char* kind : {"default", "advanced"}) {
    for (const char* culture : {"Eur", "Asi", "Nat"}) {
      const std::string panel = std::string("SettlerCountDialog-") + kind + "Panel" + culture + "Min";
      for (const char* war : {"preGW", "postGW"}) {
        const std::string end = std::string(1, kind[0]) + culture + war;
        g_legacyPairs.push_back({{"uhcBarNew" + end}, {"uhcBarOld" + end}});
        g_legacyHolders.push_back({panel + "-" + war});
        g_legacyHolders.push_back({panel});
      }
    }
  }
  std::vector<std::string> names = {"unitselectionpanel", "uhcPowersMiddle", "uimain-homeCityToggle", "shipsTimerFG",
                                    "shipsTimerBG", "shipsDisplay", "uimain-Score", "titleBarPanel-text2",
                                    "uimain-AgeAdvBG", "uimain-AgeAdvFG", "idleVillagerBanner",
                                    "objectivesDialogButton"};
  for (int k = 0; k < 9; ++k) {
    names.push_back("armyBanner-unfurled" + std::to_string(k));
  }
  names.push_back("uhcPopulationOld");
  for (const std::string& name : names) {
    Moved moved{{name}, {"uhcLegacy-" + name}};
    moved.city = name == "uimain-homeCityToggle" || name.compare(0, 5, "ships") == 0 || name == "uhcPopulationOld";
    g_legacyMoved.push_back(moved);
  }
  // The home city's header stands over the age, which is wider there.
  Moved header{{"homecitytransportpanel-header"}, {"uhcLegacy-homecitytransportpanel-header"}};
  header.wide = true;
  g_legacyMoved.push_back(header);
}

// A gadget and its children, by pixels.
void MoveTo(void* gadget, std::int32_t x, std::int32_t y) {
  const Step step{0.0f, 0.0f, x - Field<std::int32_t>(gadget, 0x30), y - Field<std::int32_t>(gadget, 0x34)};
  if (step.x != 0 || step.y != 0) {
    VirtualAt<void(__thiscall*)(void*, const void*)>(gadget, 0x3C)(gadget, &step);
  }
}

void SetWidth(std::int32_t handle, const void* gadget, std::int32_t left, std::int32_t right) {
  SetRect(handle, left, Field<std::int32_t>(gadget, 0x34), right, Field<std::int32_t>(gadget, 0x44));
}

// How far the flag and the shipments stand from their place: while the home city is open, at the gadget uhcLegacy-cityOpen.
POINT CityOpenShift() {
  const void* from = uhc::ui::Gadget(g_cityPlace.Resolve(), uhc::ui::kAnyGadget);
  const void* to = uhc::ui::Gadget(g_cityOpen.Resolve(), uhc::ui::kAnyGadget);
  if (from == nullptr || to == nullptr || uhc::ui::ShownState(g_cityHeader.Resolve()) != 1) {
    return {0, 0};
  }
  return {Field<std::int32_t>(to, 0x30) - Field<std::int32_t>(from, 0x30),
          Field<std::int32_t>(to, 0x34) - Field<std::int32_t>(from, 0x34)};
}

void ApplyLegacy() {
  if (g_legacyMoved.empty()) {
    return;
  }
  const bool layout = UhcMinLayoutOn();
  const bool on = g_legacy && layout;
  static bool used = false;
  if (!on && !used) {
    return;
  }
  used = on;
  // Their own places first, all of them: some are inside another, and move with it.
  for (Moved& moved : g_legacyMoved) {
    const std::int32_t handle = moved.gadget.Resolve();
    const void* gadget = uhc::ui::Gadget(handle, uhc::ui::kAnyGadget);
    if (on && gadget != nullptr && moved.home != handle) {
      moved.home = handle;
      moved.x = Field<std::int32_t>(gadget, 0x30);
      moved.y = Field<std::int32_t>(gadget, 0x34);
      moved.width = Field<std::int32_t>(gadget, 0x40) - moved.x;
    }
  }
  const POINT open = on ? CityOpenShift() : POINT{0, 0};
  for (Moved& moved : g_legacyMoved) {
    const std::int32_t handle = moved.gadget.Resolve();
    void* gadget = uhc::ui::Gadget(handle, uhc::ui::kAnyGadget);
    if (gadget == nullptr || moved.home != handle) {
      continue;  // one made after the last move is in its own place
    }
    const void* place = on ? uhc::ui::Gadget(moved.place.Resolve(), uhc::ui::kAnyGadget) : nullptr;
    if (moved.wide) {
      const std::int32_t left = Field<std::int32_t>(gadget, 0x30), right = Field<std::int32_t>(gadget, 0x40);
      const std::int32_t to = place != nullptr ? Field<std::int32_t>(place, 0x30) : moved.x;
      const std::int32_t end = place != nullptr ? Field<std::int32_t>(place, 0x40) : moved.x + moved.width;
      if (left != to || right != end) {
        const std::int32_t inner = (left + right - moved.width) / 2;  // its own width again, then the move, then the new one
        SetWidth(handle, gadget, inner, inner + moved.width);
        MoveTo(gadget, (to + end - moved.width) / 2, moved.y);
        SetWidth(handle, gadget, to, end);
      }
    } else if (place != nullptr) {
      MoveTo(gadget, Field<std::int32_t>(place, 0x30) + (moved.city ? open.x : 0),
             Field<std::int32_t>(place, 0x34) + (moved.city ? open.y : 0));
    } else {
      MoveTo(gadget, moved.x, moved.y);
    }
  }
  if (!layout) {
    return;  // the rest belongs to the minimized interface, and went with it
  }
  for (std::size_t i = 0; i < g_legacyPairs.size(); ++i) {
    Pair& pair = g_legacyPairs[i];
    const std::int32_t show = (on ? pair.old : pair.now).Resolve(), hide = (on ? pair.now : pair.old).Resolve();
    if (show == 0 || hide == 0) {
      continue;
    }
    uhc::ui::Show(hide, false);
    uhc::ui::Show(show, true);
    const std::size_t holder = 2 * (i - 2);  // the first two pairs have none
    const void* size = uhc::ui::Gadget(show, uhc::ui::kAnyGadget);
    for (std::size_t k = holder; i >= 2 && size != nullptr && k < holder + 2; ++k) {
      SetRect(g_legacyHolders[k].Resolve(), Field<std::int32_t>(size, 0x30), Field<std::int32_t>(size, 0x34),
              Field<std::int32_t>(size, 0x40), Field<std::int32_t>(size, 0x44));
    }
  }
}

void OnLegacySwitch(bool on) {
  g_legacy = on;
  uhc::Log(L"legacyMinUI: %ls from the options menu", on ? L"on" : L"off");
}

// The filter button's pictures, again each time the game gives it another button set (0x5BE665 makes new drawables).
void ApplyFilterButton() {
  static std::int32_t doneHandle = 0, doneFilter = -1;
  static const void* doneState = nullptr;
  const char* screen = g_mapButtons.Resolve() == 0 ? nullptr : Screen();
  if (screen == nullptr) {
    return;
  }
  const std::int32_t handle = Field<std::int32_t>(screen, kScreenFilter);
  const std::int32_t filter = Field<std::int32_t>(screen, kScreenFilterNow);
  const char* button = static_cast<const char*>(uhc::ui::Gadget(handle, uhc::ui::kAnyGadget));
  if (button == nullptr || filter < 0 || filter > 2 ||
      Field<std::uint32_t>(button, 0) != kStateButton) {
    return;
  }
  void* const* states = Field<void* const*>(button, kStates);
  const std::int32_t count = Field<std::int32_t>(button, kStateCount);
  if (states == nullptr || count <= 0 || (handle == doneHandle && filter == doneFilter && states[0] == doneState)) {
    return;
  }
  constexpr const wchar_t* kFilters[] = {L"all", L"military", L"econ"};
  constexpr const wchar_t* kStateNames[] = {L"normal", L"depressed", L"active", L"active"};  // +18h to +24h of the set
  for (std::int32_t i = 0; i < count && i < 4; ++i) {
    if (states[i] != nullptr && Field<std::uint32_t>(states[i], 0) == kUiDrawable) {
      wchar_t path[48];
      swprintf_s(path, L"ui\\ingame\\uhc_map_%ls_%ls", kFilters[filter], kStateNames[i]);
      SetPicture(states[i], path);
    }
  }
  doneHandle = handle;
  doneFilter = filter;
  doneState = states[0];
  static int logged = 0;
  if (g_log || logged < 3) {
    ++logged;
    uhc::Log(L"minUILayout: the minimap's filter button shows uhc_map_%ls (%d states)", kFilters[filter], count);
  }
}

// What follows the shown player ([game+3C0h]): the shipments' bar, the age bar; and the filter button, the powers' row
// and the chat's place.
void ApplyBars() {
  const char* game = Game();
  if (!g_bars || World(game) == nullptr) {
    return;
  }
  const bool on = UhcMinLayoutOn();
  if (on) {
    ApplyFilterButton();
  }
  const DWORD now = GetTickCount();
  if (now - g_lastBars < kBarsMs) {
    return;
  }
  g_lastBars = now;
  static bool used = false;
  if (!on) {
    if (used) {
      g_ageBarLent.GiveBack();
      g_ageBoxLent.GiveBack();
      PlaceChat(false);
    }
    return;
  }
  used = true;
  const std::int32_t playerId = Field<std::int32_t>(game, 0x3C0);
  const char* player = playerId < 0 ? nullptr : kPlayerById(World(game), playerId);
  if (player == nullptr) {
    return;
  }
  ApplyShipments(player, playerId);
  ApplyAge(player);
  ApplyAgeBoard();
  CentrePowers();
  PlaceChat(true);
}

uhc::ui::SecondPlaces g_narrow("uhcSeventhLegacy", "unitselectionpanel");

// What the grid's seventh column (commandPages) changes around it. The row of the building's queue that lies on the grid makes the
// grid's round corner a square one; with the column that corner is one cell further left, and the piece would stand on the wood. And
// with legacyMinUI the unit panel, which stands against the grid, gives up that width: the layout has the places of its pieces.
void ApplySeventhColumn(bool column, bool narrowed) {
  static Named corners[] = {{"uhcFrame-Queue0UnderLeft"}, {"uhcFrame-Queue1UnderLeft"}, {"uhcFrame-Queue2UnderLeft"}};
  static Named rows[] = {{"trainsandcontains-row0"}, {"trainsandcontains-row1"}, {"trainsandcontains-row2"}};
  static Named grid{kCommandPanel}, unit{"unitselectionpanel"};
  static bool used = false;
  if (!column && !used) {
    return;
  }
  used = column;
  const void* board = uhc::ui::Gadget(grid.Resolve(), uhc::ui::kAnyGadget);
  for (std::size_t i = 0; i < std::size(rows); ++i) {
    const void* row = uhc::ui::Gadget(rows[i].Resolve(), uhc::ui::kAnyGadget);
    if (board != nullptr && row != nullptr) {
      uhc::ui::Show(corners[i].Resolve(), !column || Field<std::int32_t>(row, 0x44) + 2 < Field<std::int32_t>(board, 0x34));
    }
  }
  if (narrowed || g_narrow.Apply(column && g_legacy)) {
    kUpdateGadget(uhc::ui::Manager(), unit.Resolve());  // it puts the portraits in the middle of the new width
  }
}

void BeforePresent() {
  if (g_bars && World(Game()) != nullptr && uhc::ui::Manager() != nullptr) {
    const bool column = uhc::SeventhColumnShown() && UhcMinLayoutOn();
    // The unit panel is as wide as it was before legacyMinUI may move it, and gets narrower only after that.
    const bool narrowed = !(column && g_legacy) && g_narrow.Apply(false);
    ApplyLegacy();
    ApplySeventhColumn(column, narrowed);
  }
  ApplySelection();
  ApplyBars();
}

using ShowFn = void(__fastcall*)(void* manager, void* edx, std::int32_t handle);
const auto kShow = reinterpret_cast<ShowFn>(0x00447F7B);

// The screen's own call that shows the command panel: left out while the key keeps that gadget hidden.
void __fastcall ShowCommandPanel(void* manager, void* edx, std::int32_t handle) {
  static bool reached = false;
  if (!reached) {
    reached = true;
    uhc::Log(L"hook reached: minUILayout command panel show (0x4543A1)");
  }
  for (const Named& gadget : g_gadgets) {
    if (gadget.hiddenByKey && gadget.handle == handle) {
      return;
    }
  }
  kShow(manager, edx, handle);
}

// The game's calls that show the selection panel. It shows it each time the selection is marked as changed, which a unit's
// death anywhere does: with nothing selected the panel would be there until the next Present, one frame per death.
void __fastcall ShowSelectionPanel(void* manager, void* edx, std::int32_t handle) {
  static bool reached = false;
  if (!reached) {
    reached = true;
    uhc::Log(L"hook reached: minUILayout selection panel show (0x4D6EE7)");
  }
  const char* game = Game();
  if (World(game) != nullptr && UhcMinLayoutOn()) {
    const char* selection = kSelectionOfGame(game);
    for (Named& gadget : g_gadgets) {
      if (!gadget.ownOnly && gadget.Resolve() == handle && (selection == nullptr || Field<std::int32_t>(selection, 0x08) <= 0)) {
        gadget.hiddenByKey = true;
        uhc::ui::Show(handle, false);
        return;
      }
    }
  }
  kShow(manager, edx, handle);
}

// The populations of the shown player: the units of its list ([player+0F8h], count +0FCh) that live (state byte
// [unit+88h] from 8), garrisoned ones too, each by its player proto's PopulationCount [proto+0D8h].
void Tick(char* world, std::int32_t deltaMs) {
  const char* game = Game();
  if (game == nullptr || world == nullptr) {
    return;
  }
  const std::int32_t playerId = Field<std::int32_t>(game, 0x3C0);
  const bool fresh = world != g_world || playerId != g_player;
  g_elapsed += deltaMs;
  if (!fresh && g_elapsed < kTickMs) {
    return;
  }
  g_elapsed = 0;
  g_world = world;
  g_player = playerId;
  g_villagers = g_military = 0;
  const char* player = playerId < 0 ? nullptr : kPlayerById(world, playerId);
  const std::int32_t* ids = player == nullptr ? nullptr : Field<const std::int32_t*>(player, 0xF8);
  const std::int32_t count = player == nullptr ? 0 : Field<std::int32_t>(player, 0xFC);
  if (ids != nullptr && count > 0 && count <= kMaxUnits) {
    for (std::int32_t i = 0; i < count; ++i) {
      const char* unit = ids[i] < 0 ? nullptr : kUnitById(world, ids[i]);
      const char* proto = unit == nullptr || Field<std::uint8_t>(unit, 0x88) < 8 ? nullptr
                                                                                : Field<const char*>(unit, 0x5C);
      const std::int32_t population = proto == nullptr ? 0 : Field<std::int32_t>(proto, 0xD8);
      if (population <= 0) {
        continue;
      }
      if (g_villagerType >= 0 && kProtoIsType(proto, g_villagerType)) {
        g_villagers += population;
      } else if (g_militaryType >= 0 && kProtoIsType(proto, g_militaryType)) {
        g_military += population;
      }
    }
  }
  if (fresh) {
    uhc::Log(L"minUILayout: player %d: population %d of villagers, %d military (stored x%d)", playerId, g_villagers,
             g_military, uhc::unitinfo::PopulationScale());
  }
  if (!g_present) {
    ApplySelection();
    ApplyBars();
  }
}

bool PopulationRef(uhc::DataRefValue* value, std::int32_t population) {
  if (value == nullptr || value->type != uhc::kDataRefString) {
    return false;
  }
  const double real = static_cast<double>(population) / uhc::unitinfo::PopulationScale();
  wchar_t text[32];
  swprintf_s(text, L"%.2f", real);
  for (size_t n = wcslen(text); n > 0 && (text[n - 1] == L'0' || text[n - 1] == L'.'); --n) {
    const bool point = text[n - 1] == L'.';
    text[n - 1] = L'\0';
    if (point) {
      break;
    }
  }
  const wchar_t* source = text;
  kBStringAssign(&value->text, &source, -1, -1);
  return true;
}
bool __stdcall VillagerPopRef(uhc::DataRefValue* value) { return PopulationRef(value, g_villagers); }
bool __stdcall MilitaryPopRef(uhc::DataRefValue* value) { return PopulationRef(value, g_military); }

}  // namespace

extern "C" {

bool __stdcall UhcMinLayoutOn() { return g_marker.Resolve() != 0; }

// The bottoms of the notice, with and without a selection (+34h, +38h), in pixels.
void __stdcall UhcPlaceNotice(char* notice) {
  const void* line = uhc::ui::Gadget(g_noticeBottom.Resolve(), uhc::ui::kAnyGadget);
  if (line != nullptr) {
    *reinterpret_cast<std::int32_t*>(notice + 0x34) = *reinterpret_cast<std::int32_t*>(notice + 0x38) =
        Field<std::int32_t>(line, 0x34);
  }
}

}  // extern "C"

namespace uhc {

Outcome ApplyMinUiLayout(const Config& config) {
  const Config::Args* args = config.First("minUILayout");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (std::size_t i = 0; i < args->size(); ++i) {
    const std::string& arg = (*args)[i];
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else if (_stricmp(arg.c_str(), "selection") == 0 && i + 1 < args->size()) {
      g_gadgets.push_back(Named{(*args)[++i]});
    } else {
      Log(L"minUILayout: bad argument %hs (expected [selection <gadget>]... [log]); not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (g_gadgets.empty()) {
    g_gadgets.push_back(Named{"unitselectionpanel"});
    g_gadgets.push_back(Named{kCommandPanel});
  }
  for (Named& gadget : g_gadgets) {
    gadget.ownOnly = _stricmp(gadget.name.c_str(), kCommandPanel) == 0;
  }
  if (!ui::VerifyUiGadgets("minUILayout") || !ui::VerifyUiShow("minUILayout") ||
      !VerifyAll("minUILayout", {&sites::kMapViewInset, &sites::kCommandPanelShow, &sites::kGadgetUpdate, &sites::kUiFindAnywhere,
                                 &sites::kSelectionOfGame, &sites::kUnitById, &sites::kPlayerById, &sites::kIsA,
                                 &sites::kBStringAssign})) {
    return Outcome::kFailed;
  }
  if (!RequestAbstractUnitType("AbstractVillager", &g_villagerType) ||
      !RequestAbstractUnitType("Military", &g_militaryType)) {
    return Outcome::kFailed;
  }
  if (!AddDataRef(L"uhcVillagerPop", kDataRefString, &VillagerPopRef) ||
      !AddDataRef(L"uhcMilitaryPop", kDataRefString, &MilitaryPopRef) || !AddWorldTick(&Tick) ||
      !WriteJmp(sites::kMapViewInset.va + 0x28, reinterpret_cast<const void*>(&UhcMapViewInset), 8) ||
      !WriteCall(sites::kCommandPanelShow.va + 0x0D, reinterpret_cast<const void*>(&ShowCommandPanel))) {
    return Outcome::kFailed;
  }
  if (!VerifyAll("minUILayout", {&sites::kSelectionPanelShow, &sites::kSelectionPanelShowReplay,
                                 &sites::kSelectionPanelShowScreen}) ||
      !WriteCall(sites::kSelectionPanelShow.va + 0x0D, reinterpret_cast<const void*>(&ShowSelectionPanel)) ||
      !WriteCall(sites::kSelectionPanelShowReplay.va + 0x0D, reinterpret_cast<const void*>(&ShowSelectionPanel)) ||
      !WriteCall(sites::kSelectionPanelShowScreen.va + 0x0D, reinterpret_cast<const void*>(&ShowSelectionPanel))) {
    Log(L"minUILayout: the unit panel flashes when a unit dies with nothing selected");
  }
  if (!VerifyAll("minUILayout", {&sites::kNoticePlace}) ||
      !WriteJmp(sites::kNoticePlace.va + 0x38, reinterpret_cast<const void*>(&UhcNoticePlace), 9)) {
    Log(L"minUILayout: the game's notice stays over the flag");
  }
  // Checked apart: without them the layout works, with no shipments' bar, the stock age bar and the stock filter button.
  g_bars = VerifyAll("minUILayout", {&sites::kShipmentShare, &sites::kBStringFromWide, &sites::kBStringFree,
                                     &sites::kDrawableSetPath, &sites::kDrawableSetTexture, &sites::kAgeBarCut,
                                     &sites::kGadgetMove, &sites::kGadgetSetRect, &sites::kButtonSetStates});
  if (!g_bars) {
    Log(L"minUILayout: no shipments' bar, no pictures of the age bar and the filter button, no centred powers");
  }
  g_present = AddD3D9Observer({nullptr, nullptr, &BeforePresent, nullptr}, "minUILayout");
  if (!g_present) {
    Log(L"minUILayout: no Present observer; the gadgets are set from the world update (not while paused)");
  }
  std::string names;
  for (const Named& gadget : g_gadgets) {
    names += (names.empty() ? "" : ", ") + gadget.name;
  }
  Log(L"minUILayout: with a gadget %hs in the layout: the map view fills the screen, and "
      L"%hs show only with a selection; {uhcVillagerPop} and {uhcMilitaryPop} added (interface only)",
      kMarker, names.c_str());
  return Outcome::kApplied;
}

// legacyMinUI: minUILayout's other arrangement. It needs that key: with it off the choice does nothing.
Outcome ApplyLegacyMinUi(const Config& config) {
  if (config.First("legacyMinUI") == nullptr) {
    return Outcome::kNotConfigured;
  }
  if (!g_bars || !g_present) {
    Log(L"legacyMinUI: it needs minUILayout, which is not applied");
    return Outcome::kFailed;
  }
  NameLegacy();
  g_legacy = true;
  const bool follows = FollowMenuSwitch("legacyMinUI", &OnLegacySwitch, &g_legacy);
  Log(L"legacyMinUI: the resources beside the minimap, the population and the home city over them%ls",
      !follows   ? L""
      : g_legacy ? L"; on in the options menu"
                 : L"; off in the options menu");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/minuilayout_hooks.asm

```asm
; minUILayout (features/minuilayout.cpp): the map view's bottom inset, for a layout that has the marker gadget
; uhcMinUILayout. It is entered through a jmp written over the stock code and leaves through an explicit jmp to the
; stock continuation; without the marker it does what stock does.
.686
.model flat, c
option casemap :none

include common.inc

UhcMinLayoutOn PROTO STDCALL                              ; bool: the layout has the marker
UhcPlaceNotice PROTO STDCALL :DWORD                       ; writes the notice's two bottoms

.data
mapViewGo   dd 004159E8h    ; pop edi / esi / ebp / ebx / ret 8: the inset function's end

noticeGo    dd 008C1BF9h    ; mov ebx,eax: the notice's gadget, after its lookup
gadgetById  dd 0044900Ah    ; cdecl(handle)

.code

; Replaces 0x44FC12..0x44FC19 (mov [ebp],eax / jmp 4159E8h) in the match screen's inset function 0x415920: EAX is the
; height the command panel takes from the map view at the bottom of the screen, EBP the out pointer (0 already
; written there). With the marker it stays 0, so the map fills the screen. All registers but ESP are dead after.
UhcMapViewInset PROC
    TRACE_ONCE "minUILayout map view inset (0x44FC12)"
    push eax
    call UhcMinLayoutOn
    test al, al
    pop eax
    jnz whole
    mov dword ptr [ebp], eax
whole:
    jmp mapViewGo
UhcMapViewInset ENDP

; Replaces 0x8C1BF0..0x8C1BF8 (mov esi,[edi+4] / push esi / call 44900Ah) in the function that keeps the bottoms of the
; notice, EDI. EAX, ECX and EDX are dead before.
UhcNoticePlace PROC
    TRACE_ONCE "minUILayout notice's place (0x8C1BF0)"
    push edi
    call UhcPlaceNotice
    mov esi, dword ptr [edi+4]
    push esi
    call gadgetById
    jmp noticeGo
UhcNoticePlace ENDP

END
```

## legacyMinUI

Contract: [legacyMinUI](../porting-to-another-dll.md#legacyminui).

Besides the core helpers, it needs: [`datarefs.h`](helpers.md#data-refs), [`unitinfo.h`](helpers.md#unit-info-for-the-panels), [`unittypes.h`](helpers.md#extra-abstract-unit-types), [`worldref.h`](helpers.md#which-match-it-is), [`worldtick.h`](helpers.md#world-tick).

Sites: `BStringFree` `0x4010CA` (31 B), `BStringFromWide` `0x401A12` (40 B), `SelectionOfGame` `0x4051B6` (14 B), `UiFindAnywhere` `0x433A2C` (14 B), `BStringAssign` `0x443BB8` (15 B), `DrawableSetTexture` `0x445060` (47 B), `GadgetSetRect` `0x4481BC` (46 B), `GadgetMove` `0x44B7D0` (47 B), `PlayerById` `0x44CB21` (30 B), `UnitById` `0x44CC6D` (58 B), `IsA` `0x44D7FA` (105 B), `MapViewInset` `0x44FBEA` (48 B), `CommandPanelShow` `0x454394` (18 B), `GadgetUpdate` `0x460D60` (56 B), `ShipmentShare` `0x465A33` (97 B), `AgeBarCut` `0x465DEE` (122 B), `SelectionPanelShow` `0x4D6EDA` (18 B), `ButtonSetStates` `0x5BE665` (87 B), `DrawableSetPath` `0x6388D6` (54 B), `SelectionPanelShowReplay` `0x76002C` (18 B), `SelectionPanelShowScreen` `0x76325F` (18 B), `NoticePlace` `0x8C1BB8` (65 B).

### src/features/minuilayout.cpp

```cpp
// minUILayout [selection <gadget>]... [log]: what a minimized layout with the command grid at the bottom needs from
// the engine. Nothing changes unless the layout has a gadget named uhcMinUILayout (any type, it may be off the
// screen): the normal interface and any other minimized layout stay stock with the key on.
//
// - The map view fills the screen. Stock ends it at the top of the command panel (0x44FC12: screen height - the
//   root gadget's top), so a panel narrower than the screen has a black strip beside it.
// - With a gadget named uhcShipsDial, the bar of the next shipment round the flag: its picture has 130 steps of it, and the
//   key shows the one of the moment. Without it, and with a gadget named uhcShipsRing, the edge of the flag, the gadgets uhcShipsBar0 to 4 are laid on it as five strips,
//   clockwise from 12 o'clock, as far as the next shipment has come, between the brass line and the dark one of the
//   picture ui\uhc\ring: the share of the stock bar shipsTimerFG (0x465A33), which has no picture in such a layout. They belong inside the stock bar's background shipsTimerBG,
//   which the game shows with a home city, and deletes when the player changes to the normal interface.
// - With a gadget named uhcAgeBar (it may be off the screen), the age-up bar uimain-AgeAdvFG has the picture
//   ui\uhc\age_1 to age_5 of the shown player's age. Stock cuts the bar to its share at every update: it takes the
//   left and right of uimain-AgeAdvBG's texture coordinates and keeps the bar's own top and bottom, so the pictures
//   have the bar at the same left and right as the stock texture, and fill it from top to bottom.
// - With a gadget named uhcAgeBoard, the age-up bar's container uimain-Score has no picture: the layout draws its own.
//   Both of them are in the main interface file, which the normal interface shares: a switch to it gives them back what they had.
// - With a gadget named uhcMapButtons (it may be off the screen), the minimap's filter button has the pictures
//   ui\ingame\uhc_map_{all,military,econ}_{normal,depressed,active}. The game gives it the ones of the button sets
//   MinimapFilter{Normal,Military,Economic}Min whenever the filter changes, whatever the layout says.
// - With a gadget named uhcNoticeBottom, the game's notice in the middle (NotifyTextDisplay: "choose a place...") ends
//   at its top. Stock puts it right over the flag's button, out of the screen when the flag is at the top.
// - With a gadget named uhcPowersMiddle, the buttons of the wonders' powers that show (WonderPowerPanel-Button0 to 4)
//   stay centred on its middle: the game fills them from the left.
// - While the training queue's column (uiunittrainingpanel) shows a unit, the chat's text and its input box stand at the
//   column's right, and go back when it empties. The game keeps the text on two invisible gadgets of the layout
//   (chatOutputDisplayBorder-defaultLocation, -besideChatLocation), looked at whenever a line is written: they, the
//   box, the history's frame and the lines that show already are moved, and only when the column appears or goes.
// - With the key legacyMinUI, for the player to choose in the options menu: the layout's other arrangement, whose pieces
//   are in the same files, hidden. Those of kLegacyPairs show in place of the ones they stand for, and each gadget of
//   the game in kLegacyMoved goes where the layout has a gadget uhcLegacy-<its name>. All of it is undone, or done,
//   at once when the choice changes, and when the player changes to the normal interface.
// - The gadgets named on the cfg line (default unitselectionpanel and commandpanel2) are hidden while nothing is
//   selected ([0x4051B6(game)+8] = 0), and the command panel also while no selected unit is the shown player's (it
//   would be an empty strip: the game gives no buttons for another player's units or nature's; an empty native
//   socket has nativePreview's), from Direct3D's Present like techGadgets, so also while paused. The key shows
//   again only what it hid itself: a gadget the engine hides (a cinematic, the home city) stays hidden. The match
//   screen shows the command panel again on every update (0x4543A1): that call is redirected.
// - {uhcVillagerPop} and {uhcMilitaryPop}: the population of the shown player's units of type AbstractVillager
//   (a mod's fishing boats may be of it too) and Military, with the decimals of decimalPopulation; counted in the world
//   update every 500 ms of game time.
// Interface only: nothing reaches the simulation or the network.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <string>
#include <vector>

#include "../d3d9hooks.h"
#include "../datarefs.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../menuoptions.h"
#include "../panelbuttons.h"
#include "../patch.h"
#include "../uigadgets.h"
#include "../unitinfo.h"
#include "../unittypes.h"
#include "../worldref.h"
#include "../worldtick.h"

extern "C" {
bool __stdcall UhcNpChooserPreview(const char* unit);  // nativepreview.cpp: false with that key off
void UhcMapViewInset();  // hooks/minuilayout_hooks.asm
void UhcNoticePlace();
bool __stdcall UhcMinLayoutOn();
void __stdcall UhcPlaceNotice(char* notice);
}

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +3C0h the shown player
constexpr const char* kMarker = "uhcMinUILayout";
constexpr const char* kCommandPanel = "commandpanel2";
constexpr std::uint32_t kPlayerAge = 0x50;         // [player+50h], 0 for the first one
constexpr std::int32_t kAges = 5;                  // the pictures age_1 to age_5
constexpr std::uint32_t kUiGlobal = 0x00C67310;    // [[+920h]+234h] the match screen's number
constexpr std::uint32_t kScreens = 0x00C66244;     // [+64h] the screens: [+4] their pointers, [+8] how many
constexpr std::uint32_t kMatchScreen = 0x00B92C98;  // its vtable
constexpr std::uint32_t kChat = 0x274;              // [screen+274h] the chat's text, as at 0x70B8B3
constexpr std::uint32_t kGadgetBackground = 0x58;  // a gadget's background drawable
constexpr std::uint32_t kScreenFilter = 0x234;     // [screen+234h] the minimap's filter button
constexpr std::uint32_t kScreenFilterNow = 0x42C;  // [screen+42Ch] 0 all, 1 military, 2 economic, as at 0x64562E
constexpr std::uint32_t kStateCount = 0x198;       // a button's states: how many, and their drawables at +1A0h
constexpr std::uint32_t kStates = 0x1A0;
constexpr std::uint32_t kStateButton = 0x00B90B58;  // the vtable of type="stateButton", the filter button's
constexpr std::uint32_t kUiDrawable = 0x00B988B0;   // the vtable of the interface's drawable
constexpr std::uint32_t kDrawableTexture = 0xA8;    // its texture's handle, then the second argument of vtable +78h
constexpr std::uint32_t kDrawableCoords = 0xC0;     // null, or its four texture coordinates
constexpr const wchar_t* kNoPicture = L"ui\\uhc\\empty";
constexpr DWORD kRetryMs = 250;
constexpr DWORD kBarsMs = 100;
constexpr std::int32_t kTickMs = 500;
constexpr std::int32_t kMaxUnits = 100000;  // sanity bound on the player's unit list
constexpr int kMaxLogLines = 300;
constexpr std::int32_t kMaxChatLines = 64;

using SelectionOfGameFn = const char*(__thiscall*)(const char* game);
using UnitByIdFn = const char*(__thiscall*)(const void* world, std::int32_t id);
using PlayerByIdFn = const char*(__thiscall*)(const void* world, std::int32_t id);
using ProtoIsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t type);
using BStringAssignFn = void(__thiscall*)(wchar_t** self, const void* source, std::int32_t, std::int32_t);
using BStringFromWideFn = void*(__thiscall*)(wchar_t** self, const wchar_t* text);
using BStringFreeFn = void(__thiscall*)(wchar_t** self);
using UpdateGadgetFn = void(__thiscall*)(void* manager, std::int32_t handle);
using ShipmentShareFn = float(__thiscall*)(const char* player);  // 0 to 1, the stock bar's own share
const auto kSelectionOfGame = reinterpret_cast<SelectionOfGameFn>(0x004051B6);
const auto kUnitById = reinterpret_cast<UnitByIdFn>(0x0044CC6D);
const auto kPlayerById = reinterpret_cast<PlayerByIdFn>(0x0044CB21);
const auto kProtoIsType = reinterpret_cast<ProtoIsTypeFn>(0x0044D7FA);
const auto kBStringAssign = reinterpret_cast<BStringAssignFn>(0x00443BB8);
const auto kBStringFromWide = reinterpret_cast<BStringFromWideFn>(0x00401A12);
const auto kBStringFree = reinterpret_cast<BStringFreeFn>(0x004010CA);
const auto kUpdateGadget = reinterpret_cast<UpdateGadgetFn>(uhc::sites::kGadgetUpdate.va);
const auto kShipmentShare = reinterpret_cast<ShipmentShareFn>(0x00465A33);

using uhc::ui::SetRect;

template <typename T>
T Field(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

// A gadget found by name in any panel, its handle kept until it goes stale (a rebuilt interface), and looked up
// again at most every kRetryMs while missing.
struct Named {
  std::string name;
  std::int32_t handle = 0;
  DWORD lastLookup = 0;
  bool looked = false;
  bool hiddenByKey = false;
  bool ownOnly = false;  // the command panel: only with a unit of the shown player selected, or a previewed socket

  std::int32_t Resolve() {
    if (handle != 0 && uhc::ui::Gadget(handle, uhc::ui::kAnyGadget) != nullptr) {
      return handle;
    }
    const DWORD now = GetTickCount();
    if (looked && handle == 0 && now - lastLookup < kRetryMs) {
      return 0;
    }
    looked = true;
    lastLookup = now;
    hiddenByKey = false;
    handle = uhc::ui::FindAnywhere(name.c_str());
    return handle;
  }
};

Named g_marker{kMarker};
Named g_dial{"uhcShipsDial"};
Named g_ring{"uhcShipsRing"};
Named g_bar[] = {{"uhcShipsBar0"}, {"uhcShipsBar1"}, {"uhcShipsBar2"}, {"uhcShipsBar3"}, {"uhcShipsBar4"}};
constexpr std::size_t kBarPieces = std::size(g_bar);
Named g_noticeBottom{"uhcNoticeBottom"};
Named g_powersMiddle{"uhcPowersMiddle"};
Named g_powers{"uiwonderpowerpanel"};
Named g_power[] = {{"WonderPowerPanel-Button0"}, {"WonderPowerPanel-Button1"}, {"WonderPowerPanel-Button2"},
                   {"WonderPowerPanel-Button3"}, {"WonderPowerPanel-Button4"}};
Named g_ageMark{"uhcAgeBar"};
Named g_ageBoard{"uhcAgeBoard"};
Named g_ageBox{"uimain-Score"};
Named g_mapButtons{"uhcMapButtons"};
Named g_ageBar{"uimain-AgeAdvFG"};
Named g_column{"unitTrainingPanel"};
Named g_columnFirst{"unittrainpanel-unitButton0"};
Named g_chatInput{"chatInput"};
std::vector<Named> g_gadgets;
bool g_log = false;
int g_logLines = 0;
bool g_present = false;
bool g_bars = false;            // the shipments' bar, the age bar's pictures and the filter button's can be drawn
DWORD g_lastBars = 0;
std::int32_t g_ageShown = -1;    // the age whose picture the age-up bar has

uhc::WorldRef g_world;  // the world the populations belong to
std::int32_t g_player = -1;
std::int32_t g_elapsed = 0;
std::int32_t g_villagerType = -1;
std::int32_t g_militaryType = -1;
std::int32_t g_villagers = 0;  // stored times PopulationScale()
std::int32_t g_military = 0;

const char* Game() { return *reinterpret_cast<const char* const*>(kGameGlobal); }

const char* World(const char* game) { return game == nullptr ? nullptr : Field<const char*>(game, 0x13C); }

// True if a selected unit is the shown player's ([game+3C0h]): entries [selection+4] of 12 bytes, the unit ID at +8.
bool OwnUnitSelected(const char* game, const char* selection) {
  const char* entries = Field<const char*>(selection, 0x04);
  const std::int32_t count = Field<std::int32_t>(selection, 0x08);
  for (std::int32_t i = 0; entries != nullptr && i < count && i < kMaxUnits; ++i) {
    const std::int32_t id = Field<std::int32_t>(entries + i * 12, 0x08);
    const char* unit = id < 0 ? nullptr : kUnitById(World(game), id);
    const char* owner = unit == nullptr ? nullptr : Field<const char*>(unit, 0x44);
    if (owner != nullptr && Field<std::int32_t>(owner, 0) == Field<std::int32_t>(game, 0x3C0)) {
      return true;
    }
  }
  return false;
}

// True if a selected unit gets nativePreview's read-only buttons in the command panel.
bool PreviewSelected(const char* game, const char* selection) {
  const char* entries = Field<const char*>(selection, 0x04);
  const std::int32_t count = Field<std::int32_t>(selection, 0x08);
  for (std::int32_t i = 0; entries != nullptr && i < count && i < kMaxUnits; ++i) {
    const std::int32_t id = Field<std::int32_t>(entries + i * 12, 0x08);
    if (id >= 0 && UhcNpChooserPreview(kUnitById(World(game), id))) {
      return true;
    }
  }
  return false;
}

void ApplySelection() {
  const char* game = Game();
  if (World(game) == nullptr || uhc::ui::Manager() == nullptr || !UhcMinLayoutOn()) {
    return;
  }
  const char* selection = kSelectionOfGame(game);
  const bool any = selection != nullptr && Field<std::int32_t>(selection, 0x08) > 0;
  const bool own = any && (OwnUnitSelected(game, selection) || PreviewSelected(game, selection));
  for (Named& gadget : g_gadgets) {
    const bool selected = gadget.ownOnly ? own : any;
    const std::int32_t handle = gadget.Resolve();
    if (handle == 0) {
      continue;
    }
    const int state = uhc::ui::ShownState(handle);
    if (!selected && state == 1) {
      uhc::ui::Show(handle, false);
      gadget.hiddenByKey = true;
    } else if (selected && gadget.hiddenByKey) {
      gadget.hiddenByKey = false;
      if (state == 0) {
        uhc::ui::Show(handle, true);
        // Stock updates a panel once a second, and only while it shows: until then this one would have no buttons.
        kUpdateGadget(uhc::ui::Manager(), handle);
      }
    } else {
      continue;
    }
    if (g_log && g_logLines < kMaxLogLines) {
      ++g_logLines;
      uhc::Log(L"minUILayout: %hs %ls", gadget.name.c_str(), selected ? L"shown: units selected"
                                                                      : L"hidden: no selection for it");
    }
  }
}

template <typename Fn>
Fn VirtualAt(void* object, std::uint32_t offset) {
  return *reinterpret_cast<Fn*>(*reinterpret_cast<char**>(object) + offset);
}

// Another picture in a drawable of the interface (vtable +7Ch): it keeps its texture coordinates.
void SetPicture(void* drawable, const wchar_t* path) {
  wchar_t* text = nullptr;
  kBStringFromWide(&text, path);
  VirtualAt<void(__thiscall*)(void*, wchar_t* const*, std::int32_t)>(drawable, 0x7C)(drawable, &text, -1);
  kBStringFree(&text);
}

// Another picture in a gadget's background drawable, as a picture of the unit panel. The gadget, or null.
void* SetBackground(std::int32_t handle, const wchar_t* path) {
  void* gadget = uhc::ui::Gadget(handle, uhc::ui::kAnyGadget);
  void* drawable = gadget == nullptr ? nullptr : Field<void*>(gadget, kGadgetBackground);
  if (drawable == nullptr) {
    return nullptr;
  }
  SetPicture(drawable, path);
  return gadget;
}

// A gadget of the main interface file while it has a picture of this layout, with what it had: that file is loaded once for both
// interfaces, so a switch in the match does not bring the stock picture back.
struct Lent {
  std::int32_t handle = 0;
  std::int32_t texture = 0;
  std::int32_t extra = 0;
  bool hasCoords = false;
  float coords[4] = {};

  // Keeps what the gadget has now, once per gadget. False when it is no gadget with the interface's own drawable.
  bool Keep(std::int32_t gadgetHandle) {
    if (gadgetHandle != 0 && gadgetHandle == handle) {
      return true;
    }
    const void* gadget = uhc::ui::Gadget(gadgetHandle, uhc::ui::kAnyGadget);
    const void* drawable = gadget == nullptr ? nullptr : Field<const void*>(gadget, kGadgetBackground);
    if (drawable == nullptr || Field<std::uint32_t>(drawable, 0) != kUiDrawable) {
      return false;
    }
    handle = gadgetHandle;
    texture = Field<std::int32_t>(drawable, kDrawableTexture);
    extra = Field<std::int32_t>(drawable, kDrawableTexture + 4);
    const float* now = Field<const float*>(drawable, kDrawableCoords);
    hasCoords = now != nullptr;
    if (hasCoords) {
      std::copy(now, now + 4, coords);
    }
    return true;
  }

  // Puts it back, unless the gadget is gone (another match).
  void GiveBack() {
    void* gadget = handle == 0 ? nullptr : uhc::ui::Gadget(handle, uhc::ui::kAnyGadget);
    void* drawable = gadget == nullptr ? nullptr : Field<void*>(gadget, kGadgetBackground);
    handle = 0;
    if (drawable == nullptr || Field<std::uint32_t>(drawable, 0) != kUiDrawable) {
      return;
    }
    VirtualAt<void(__thiscall*)(void*, std::int32_t, std::int32_t)>(drawable, 0x78)(drawable, texture, extra);
    if (hasCoords) {
      VirtualAt<void(__thiscall*)(void*, float, float, float, float)>(gadget, 0xD8)(gadget, coords[0], coords[1],
                                                                                    coords[2], coords[3]);
    }
  }
};
Lent g_ageBarLent, g_ageBoxLent;

// The picture of the shown player's age in the age-up bar, once per age and per bar: its drawable gets another texture
// and the bar its whole height (+0D8h: left, top, right, bottom; stock
// writes the left and the right again on its next update).
void ApplyAge(const char* player) {
  if (g_ageMark.Resolve() == 0) {
    return;
  }
  const std::int32_t handle = g_ageBar.Resolve();
  const std::int32_t age = (std::min)((std::max)(Field<std::int32_t>(player, kPlayerAge), 0), kAges - 1);
  if (handle == 0 || (handle == g_ageBarLent.handle && age == g_ageShown) || !g_ageBarLent.Keep(handle)) {
    return;
  }
  wchar_t path[32];
  swprintf_s(path, L"ui\\uhc\\age_%d", age + 1);
  void* bar = SetBackground(handle, path);
  if (bar == nullptr) {
    return;
  }
  VirtualAt<void(__thiscall*)(void*, float, float, float, float)>(bar, 0xD8)(bar, 0.0f, 0.0f, 0.0f, 1.0f);
  g_ageShown = age;
  uhc::Log(L"minUILayout: the age bar shows %ls", path);
}

// No picture in the age-up bar's stock container when the layout draws its own.
void ApplyAgeBoard() {
  const std::int32_t handle = g_ageBoard.Resolve() == 0 ? 0 : g_ageBox.Resolve();
  if (handle != 0 && handle != g_ageBoxLent.handle && g_ageBoxLent.Keep(handle)) {
    SetBackground(handle, kNoPicture);
  }
}

// The powers' row moved so that the buttons that show are centred. In pixels: [gadget+30h] left, [gadget+40h] right.
void CentrePowers() {
  const void* middle = uhc::ui::Gadget(g_powersMiddle.Resolve(), uhc::ui::kAnyGadget);
  void* row = middle == nullptr ? nullptr : uhc::ui::Gadget(g_powers.Resolve(), uhc::ui::kAnyGadget);
  if (row == nullptr) {
    return;
  }
  std::int32_t left = INT32_MAX;
  std::int32_t right = INT32_MIN;
  for (Named& power : g_power) {
    const std::int32_t handle = power.Resolve();
    if (uhc::ui::ShownState(handle) == 1) {
      const void* button = uhc::ui::Gadget(handle, uhc::ui::kAnyGadget);
      left = (std::min)(left, Field<std::int32_t>(button, 0x30));
      right = (std::max)(right, Field<std::int32_t>(button, 0x40));
    }
  }
  if (left >= right) {
    return;
  }
  const std::int32_t off = Field<std::int32_t>(middle, 0x30) + Field<std::int32_t>(middle, 0x40) - left - right;
  if (off >= -1 && off <= 1) {
    return;
  }
  struct { float fx, fy; std::int32_t x, y; } step{0.0f, 0.0f, off / 2, 0};
  VirtualAt<void(__thiscall*)(void*, const void*)>(row, 0x3C)(row, &step);
}

struct Step {
  float fx, fy;
  std::int32_t x, y;
};

// Moves a gadget and its children sideways, in pixels.
void MoveBy(std::int32_t handle, std::int32_t dx) {
  if (void* gadget = uhc::ui::Gadget(handle, uhc::ui::kAnyGadget)) {
    const Step step{0.0f, 0.0f, dx, 0};
    VirtualAt<void(__thiscall*)(void*, const void*)>(gadget, 0x3C)(gadget, &step);
  }
}

// The match screen, or null outside a match.
const char* Screen() {
  const char* ui = *reinterpret_cast<const char* const*>(kUiGlobal);
  const char* owner = ui == nullptr ? nullptr : Field<const char*>(ui, 0x920);
  const char* all = *reinterpret_cast<const char* const*>(kScreens);
  const char* screens = all == nullptr ? nullptr : Field<const char*>(all, 0x64);
  if (owner == nullptr || screens == nullptr) {
    return nullptr;
  }
  const std::int32_t index = Field<std::int32_t>(owner, 0x234);
  if (index < 0 || index >= Field<std::int32_t>(screens, 0x08)) {
    return nullptr;
  }
  const char* screen = Field<const char* const*>(screens, 0x04)[index];
  return screen == nullptr || Field<std::uint32_t>(screen, 0) != kMatchScreen ? nullptr : screen;
}

// Its chat text: [+8] the text's box, [+0Ch] and [+10h] the box's two places, [+70h] the lines that show (handles,
// count [+74h]). Null before the game has found them.
const char* Chat() {
  const char* screen = Screen();
  return screen == nullptr || Field<std::uint8_t>(screen, kChat) == 0 ? nullptr : screen + kChat;
}

// How far right the chat stands from its place in the layout, and the gadget that was moved: a layout loaded again has
// them back in place, under new handles.
struct Aside {
  std::int32_t handle = 0;
  std::int32_t by = 0;
};
Aside g_chatPlace, g_chatBeside, g_chatBox;

// The chat's text beside the column while it shows a unit (beside), else in its own place.
void PlaceChat(bool beside) {
  const char* chat = Chat();
  if (chat == nullptr) {
    return;
  }
  const std::int32_t place = Field<std::int32_t>(chat, 0x0C);
  const void* home = uhc::ui::Gadget(place, uhc::ui::kAnyGadget);
  if (home == nullptr) {
    return;
  }
  if (g_chatPlace.handle != place) {
    g_chatPlace = {place, 0};
  }
  const std::int32_t left = Field<std::int32_t>(home, 0x30) - g_chatPlace.by;
  std::int32_t by = 0;
  const std::int32_t first = beside ? g_columnFirst.Resolve() : 0;
  if (first != 0 && uhc::ui::ShownState(g_column.Resolve()) == 1 && uhc::ui::ShownState(first) == 1) {
    // as far from the column as from the edge of the screen
    const std::int32_t right = Field<std::int32_t>(uhc::ui::Gadget(first, uhc::ui::kAnyGadget), 0x40);
    by = right > left ? (std::max)(right, 0) : 0;
  }
  const std::int32_t step = by - g_chatPlace.by;
  const auto move = [by](Aside& what, std::int32_t handle) {
    if (what.handle != handle) {
      what = {handle, 0};
    }
    if (handle != 0 && what.by != by) {
      MoveBy(handle, by - what.by);
      what.by = by;
    }
  };
  move(g_chatPlace, place);
  move(g_chatBeside, Field<std::int32_t>(chat, 0x10));
  move(g_chatBox, g_chatInput.Resolve());
  if (step == 0) {
    return;
  }
  MoveBy(Field<std::int32_t>(chat, 0x08), step);  // the history's frame: the game moves it only with the next line
  const std::int32_t* lines = Field<const std::int32_t*>(chat, 0x70);
  const std::int32_t count = Field<std::int32_t>(chat, 0x74);
  for (std::int32_t i = 0; lines != nullptr && i < count && i < kMaxChatLines; ++i) {
    MoveBy(lines[i], step);
  }
  static int logged = 0;
  if (g_log || logged < 2) {
    ++logged;
    uhc::Log(L"minUILayout: the chat stands %d px from its place (%d lines moved; the queue's column %ls)", by, count,
             by != 0 ? L"shows" : L"is empty");
  }
}

// The next shipment's bar on the flag's edge: five pieces, clockwise from the middle of the top, that together go round
// it once, each as long as the share reaches into it. One with nothing to show stands outside the screen.
void PlaceBar(const void* ring, float share) {
  std::int32_t left = Field<std::int32_t>(ring, 0x30), top = Field<std::int32_t>(ring, 0x34);
  std::int32_t right = Field<std::int32_t>(ring, 0x40), bottom = Field<std::int32_t>(ring, 0x44);
  // The picture ring is 48 pixels tall: a brass line of 2, the green's groove, a dark line of 1; 8 in all.
  const std::int32_t rim = (std::max)((bottom - top + 12) / 24, 1);
  const std::int32_t edge = (std::max)((8 * (bottom - top) + 24) / 48 - rim - 1, 2);
  left += rim;
  top += rim;
  right -= rim;
  bottom -= rim;
  const std::int32_t middle = (left + right) / 2;
  const std::int32_t across = right - left - edge, down = bottom - top - edge;
  const std::int32_t length[kBarPieces] = {right - middle, down, across, down, middle - left - edge};
  std::int32_t rest = 0;
  for (const std::int32_t piece : length) {
    rest += piece;
  }
  rest = static_cast<std::int32_t>(std::lround((std::min)((std::max)(share, 0.0f), 1.0f) * static_cast<float>(rest)));
  for (std::size_t i = 0; i < kBarPieces; ++i) {
    const std::int32_t done = (std::min)(rest, length[i]);
    rest -= done;
    if (done <= 0) {
      SetRect(g_bar[i].Resolve(), -64, -64, -60, -60);
    } else if (i == 0) {
      SetRect(g_bar[i].Resolve(), middle, top, middle + done, top + edge);
    } else if (i == 1) {
      SetRect(g_bar[i].Resolve(), right - edge, top + edge, right, top + edge + done);
    } else if (i == 2) {
      SetRect(g_bar[i].Resolve(), right - edge - done, bottom - edge, right - edge, bottom);
    } else if (i == 3) {
      SetRect(g_bar[i].Resolve(), left, bottom - edge - done, left + edge, bottom - edge);
    } else {
      SetRect(g_bar[i].Resolve(), left + edge, top, left + edge + done, top + edge);
    }
  }
}

// The same bar as one picture with all its steps, in a gadget uhcShipsDial: 1024 x 512 with 130 of 75 x 48, each in a cell of 76 x
// 49, 13 in a row from the top left; the first one empty and the last one full.
void ShowBarStep(std::int32_t handle, float share) {
  constexpr std::int32_t kSteps = 130, kInRow = 13;
  static std::int32_t lastHandle = 0, lastStep = -1;
  const std::int32_t step = share >= 1.0f ? kSteps - 1
                                          : (std::min)(static_cast<std::int32_t>(std::lround((std::max)(share, 0.0f) * (kSteps - 1))),
                                                       kSteps - 2);
  void* gadget = uhc::ui::Gadget(handle, uhc::ui::kAnyGadget);
  if (gadget == nullptr || (handle == lastHandle && step == lastStep)) {
    return;
  }
  lastHandle = handle;
  lastStep = step;
  const float left = static_cast<float>(step % kInRow * 76), top = static_cast<float>(step / kInRow * 49);
  VirtualAt<void(__thiscall*)(void*, float, float, float, float)>(gadget, 0xD8)(gadget, left / 1024.0f, top / 512.0f,
                                                                                (left + 75.0f) / 1024.0f, (top + 48.0f) / 512.0f);
}

// The bar for the shown player. Its gadgets are the stock bar's own, so the game hides and deletes them with it.
void ApplyShipments(const char* player, std::int32_t playerId) {
  const std::int32_t dial = g_dial.Resolve();
  const void* ring = dial != 0 ? nullptr : uhc::ui::Gadget(g_ring.Resolve(), uhc::ui::kAnyGadget);
  if (dial == 0 && ring == nullptr) {
    return;
  }
  const float share = kShipmentShare(player);
  static bool logged = false;
  if (!logged) {
    logged = true;
    uhc::Log(L"minUILayout: the shipments' bar runs (player %d, %.0f%% of the next one)", playerId, share * 100.0f);
  }
  if (dial != 0) {
    ShowBarStep(dial, share);
  } else {
    PlaceBar(ring, share);
  }
}

// legacyMinUI: the layout's other arrangement (off: the one the files show).
bool g_legacy = false;
struct Pair {
  Named now, old;
};
struct Moved {
  Named gadget, place;    // place: the hidden gadget uhcLegacy-<name>
  std::int32_t home = 0;  // the handle whose own place x, y is
  std::int32_t x = 0, y = 0, width = 0;
  bool wide = false;  // takes the place's width too, with what is inside kept in the middle
  bool city = false;  // of the flag and the shipments, which the home city's cards would cover
};
std::vector<Pair> g_legacyPairs;
std::vector<Moved> g_legacyMoved;
Named g_cityHeader{"homecitytransportpanel-header"};
Named g_cityPlace{"uhcLegacy-uhcPopulationOld"}, g_cityOpen{"uhcLegacy-cityOpen"};  // their box, and with the city open
std::vector<Named> g_legacyHolders;  // the resource panels, two per pair: as large as the arrangement that shows

void NameLegacy() {
  g_legacyPairs.push_back({{"uhcPopulation"}, {"uhcPopulationOld"}});
  g_legacyPairs.push_back({{"uhcAgeBoard"}, {"uhcAgeBoardOld"}});
  for (const char* kind : {"default", "advanced"}) {
    for (const char* culture : {"Eur", "Asi", "Nat"}) {
      const std::string panel = std::string("SettlerCountDialog-") + kind + "Panel" + culture + "Min";
      for (const char* war : {"preGW", "postGW"}) {
        const std::string end = std::string(1, kind[0]) + culture + war;
        g_legacyPairs.push_back({{"uhcBarNew" + end}, {"uhcBarOld" + end}});
        g_legacyHolders.push_back({panel + "-" + war});
        g_legacyHolders.push_back({panel});
      }
    }
  }
  std::vector<std::string> names = {"unitselectionpanel", "uhcPowersMiddle", "uimain-homeCityToggle", "shipsTimerFG",
                                    "shipsTimerBG", "shipsDisplay", "uimain-Score", "titleBarPanel-text2",
                                    "uimain-AgeAdvBG", "uimain-AgeAdvFG", "idleVillagerBanner",
                                    "objectivesDialogButton"};
  for (int k = 0; k < 9; ++k) {
    names.push_back("armyBanner-unfurled" + std::to_string(k));
  }
  names.push_back("uhcPopulationOld");
  for (const std::string& name : names) {
    Moved moved{{name}, {"uhcLegacy-" + name}};
    moved.city = name == "uimain-homeCityToggle" || name.compare(0, 5, "ships") == 0 || name == "uhcPopulationOld";
    g_legacyMoved.push_back(moved);
  }
  // The home city's header stands over the age, which is wider there.
  Moved header{{"homecitytransportpanel-header"}, {"uhcLegacy-homecitytransportpanel-header"}};
  header.wide = true;
  g_legacyMoved.push_back(header);
}

// A gadget and its children, by pixels.
void MoveTo(void* gadget, std::int32_t x, std::int32_t y) {
  const Step step{0.0f, 0.0f, x - Field<std::int32_t>(gadget, 0x30), y - Field<std::int32_t>(gadget, 0x34)};
  if (step.x != 0 || step.y != 0) {
    VirtualAt<void(__thiscall*)(void*, const void*)>(gadget, 0x3C)(gadget, &step);
  }
}

void SetWidth(std::int32_t handle, const void* gadget, std::int32_t left, std::int32_t right) {
  SetRect(handle, left, Field<std::int32_t>(gadget, 0x34), right, Field<std::int32_t>(gadget, 0x44));
}

// How far the flag and the shipments stand from their place: while the home city is open, at the gadget uhcLegacy-cityOpen.
POINT CityOpenShift() {
  const void* from = uhc::ui::Gadget(g_cityPlace.Resolve(), uhc::ui::kAnyGadget);
  const void* to = uhc::ui::Gadget(g_cityOpen.Resolve(), uhc::ui::kAnyGadget);
  if (from == nullptr || to == nullptr || uhc::ui::ShownState(g_cityHeader.Resolve()) != 1) {
    return {0, 0};
  }
  return {Field<std::int32_t>(to, 0x30) - Field<std::int32_t>(from, 0x30),
          Field<std::int32_t>(to, 0x34) - Field<std::int32_t>(from, 0x34)};
}

void ApplyLegacy() {
  if (g_legacyMoved.empty()) {
    return;
  }
  const bool layout = UhcMinLayoutOn();
  const bool on = g_legacy && layout;
  static bool used = false;
  if (!on && !used) {
    return;
  }
  used = on;
  // Their own places first, all of them: some are inside another, and move with it.
  for (Moved& moved : g_legacyMoved) {
    const std::int32_t handle = moved.gadget.Resolve();
    const void* gadget = uhc::ui::Gadget(handle, uhc::ui::kAnyGadget);
    if (on && gadget != nullptr && moved.home != handle) {
      moved.home = handle;
      moved.x = Field<std::int32_t>(gadget, 0x30);
      moved.y = Field<std::int32_t>(gadget, 0x34);
      moved.width = Field<std::int32_t>(gadget, 0x40) - moved.x;
    }
  }
  const POINT open = on ? CityOpenShift() : POINT{0, 0};
  for (Moved& moved : g_legacyMoved) {
    const std::int32_t handle = moved.gadget.Resolve();
    void* gadget = uhc::ui::Gadget(handle, uhc::ui::kAnyGadget);
    if (gadget == nullptr || moved.home != handle) {
      continue;  // one made after the last move is in its own place
    }
    const void* place = on ? uhc::ui::Gadget(moved.place.Resolve(), uhc::ui::kAnyGadget) : nullptr;
    if (moved.wide) {
      const std::int32_t left = Field<std::int32_t>(gadget, 0x30), right = Field<std::int32_t>(gadget, 0x40);
      const std::int32_t to = place != nullptr ? Field<std::int32_t>(place, 0x30) : moved.x;
      const std::int32_t end = place != nullptr ? Field<std::int32_t>(place, 0x40) : moved.x + moved.width;
      if (left != to || right != end) {
        const std::int32_t inner = (left + right - moved.width) / 2;  // its own width again, then the move, then the new one
        SetWidth(handle, gadget, inner, inner + moved.width);
        MoveTo(gadget, (to + end - moved.width) / 2, moved.y);
        SetWidth(handle, gadget, to, end);
      }
    } else if (place != nullptr) {
      MoveTo(gadget, Field<std::int32_t>(place, 0x30) + (moved.city ? open.x : 0),
             Field<std::int32_t>(place, 0x34) + (moved.city ? open.y : 0));
    } else {
      MoveTo(gadget, moved.x, moved.y);
    }
  }
  if (!layout) {
    return;  // the rest belongs to the minimized interface, and went with it
  }
  for (std::size_t i = 0; i < g_legacyPairs.size(); ++i) {
    Pair& pair = g_legacyPairs[i];
    const std::int32_t show = (on ? pair.old : pair.now).Resolve(), hide = (on ? pair.now : pair.old).Resolve();
    if (show == 0 || hide == 0) {
      continue;
    }
    uhc::ui::Show(hide, false);
    uhc::ui::Show(show, true);
    const std::size_t holder = 2 * (i - 2);  // the first two pairs have none
    const void* size = uhc::ui::Gadget(show, uhc::ui::kAnyGadget);
    for (std::size_t k = holder; i >= 2 && size != nullptr && k < holder + 2; ++k) {
      SetRect(g_legacyHolders[k].Resolve(), Field<std::int32_t>(size, 0x30), Field<std::int32_t>(size, 0x34),
              Field<std::int32_t>(size, 0x40), Field<std::int32_t>(size, 0x44));
    }
  }
}

void OnLegacySwitch(bool on) {
  g_legacy = on;
  uhc::Log(L"legacyMinUI: %ls from the options menu", on ? L"on" : L"off");
}

// The filter button's pictures, again each time the game gives it another button set (0x5BE665 makes new drawables).
void ApplyFilterButton() {
  static std::int32_t doneHandle = 0, doneFilter = -1;
  static const void* doneState = nullptr;
  const char* screen = g_mapButtons.Resolve() == 0 ? nullptr : Screen();
  if (screen == nullptr) {
    return;
  }
  const std::int32_t handle = Field<std::int32_t>(screen, kScreenFilter);
  const std::int32_t filter = Field<std::int32_t>(screen, kScreenFilterNow);
  const char* button = static_cast<const char*>(uhc::ui::Gadget(handle, uhc::ui::kAnyGadget));
  if (button == nullptr || filter < 0 || filter > 2 ||
      Field<std::uint32_t>(button, 0) != kStateButton) {
    return;
  }
  void* const* states = Field<void* const*>(button, kStates);
  const std::int32_t count = Field<std::int32_t>(button, kStateCount);
  if (states == nullptr || count <= 0 || (handle == doneHandle && filter == doneFilter && states[0] == doneState)) {
    return;
  }
  constexpr const wchar_t* kFilters[] = {L"all", L"military", L"econ"};
  constexpr const wchar_t* kStateNames[] = {L"normal", L"depressed", L"active", L"active"};  // +18h to +24h of the set
  for (std::int32_t i = 0; i < count && i < 4; ++i) {
    if (states[i] != nullptr && Field<std::uint32_t>(states[i], 0) == kUiDrawable) {
      wchar_t path[48];
      swprintf_s(path, L"ui\\ingame\\uhc_map_%ls_%ls", kFilters[filter], kStateNames[i]);
      SetPicture(states[i], path);
    }
  }
  doneHandle = handle;
  doneFilter = filter;
  doneState = states[0];
  static int logged = 0;
  if (g_log || logged < 3) {
    ++logged;
    uhc::Log(L"minUILayout: the minimap's filter button shows uhc_map_%ls (%d states)", kFilters[filter], count);
  }
}

// What follows the shown player ([game+3C0h]): the shipments' bar, the age bar; and the filter button, the powers' row
// and the chat's place.
void ApplyBars() {
  const char* game = Game();
  if (!g_bars || World(game) == nullptr) {
    return;
  }
  const bool on = UhcMinLayoutOn();
  if (on) {
    ApplyFilterButton();
  }
  const DWORD now = GetTickCount();
  if (now - g_lastBars < kBarsMs) {
    return;
  }
  g_lastBars = now;
  static bool used = false;
  if (!on) {
    if (used) {
      g_ageBarLent.GiveBack();
      g_ageBoxLent.GiveBack();
      PlaceChat(false);
    }
    return;
  }
  used = true;
  const std::int32_t playerId = Field<std::int32_t>(game, 0x3C0);
  const char* player = playerId < 0 ? nullptr : kPlayerById(World(game), playerId);
  if (player == nullptr) {
    return;
  }
  ApplyShipments(player, playerId);
  ApplyAge(player);
  ApplyAgeBoard();
  CentrePowers();
  PlaceChat(true);
}

uhc::ui::SecondPlaces g_narrow("uhcSeventhLegacy", "unitselectionpanel");

// What the grid's seventh column (commandPages) changes around it. The row of the building's queue that lies on the grid makes the
// grid's round corner a square one; with the column that corner is one cell further left, and the piece would stand on the wood. And
// with legacyMinUI the unit panel, which stands against the grid, gives up that width: the layout has the places of its pieces.
void ApplySeventhColumn(bool column, bool narrowed) {
  static Named corners[] = {{"uhcFrame-Queue0UnderLeft"}, {"uhcFrame-Queue1UnderLeft"}, {"uhcFrame-Queue2UnderLeft"}};
  static Named rows[] = {{"trainsandcontains-row0"}, {"trainsandcontains-row1"}, {"trainsandcontains-row2"}};
  static Named grid{kCommandPanel}, unit{"unitselectionpanel"};
  static bool used = false;
  if (!column && !used) {
    return;
  }
  used = column;
  const void* board = uhc::ui::Gadget(grid.Resolve(), uhc::ui::kAnyGadget);
  for (std::size_t i = 0; i < std::size(rows); ++i) {
    const void* row = uhc::ui::Gadget(rows[i].Resolve(), uhc::ui::kAnyGadget);
    if (board != nullptr && row != nullptr) {
      uhc::ui::Show(corners[i].Resolve(), !column || Field<std::int32_t>(row, 0x44) + 2 < Field<std::int32_t>(board, 0x34));
    }
  }
  if (narrowed || g_narrow.Apply(column && g_legacy)) {
    kUpdateGadget(uhc::ui::Manager(), unit.Resolve());  // it puts the portraits in the middle of the new width
  }
}

void BeforePresent() {
  if (g_bars && World(Game()) != nullptr && uhc::ui::Manager() != nullptr) {
    const bool column = uhc::SeventhColumnShown() && UhcMinLayoutOn();
    // The unit panel is as wide as it was before legacyMinUI may move it, and gets narrower only after that.
    const bool narrowed = !(column && g_legacy) && g_narrow.Apply(false);
    ApplyLegacy();
    ApplySeventhColumn(column, narrowed);
  }
  ApplySelection();
  ApplyBars();
}

using ShowFn = void(__fastcall*)(void* manager, void* edx, std::int32_t handle);
const auto kShow = reinterpret_cast<ShowFn>(0x00447F7B);

// The screen's own call that shows the command panel: left out while the key keeps that gadget hidden.
void __fastcall ShowCommandPanel(void* manager, void* edx, std::int32_t handle) {
  static bool reached = false;
  if (!reached) {
    reached = true;
    uhc::Log(L"hook reached: minUILayout command panel show (0x4543A1)");
  }
  for (const Named& gadget : g_gadgets) {
    if (gadget.hiddenByKey && gadget.handle == handle) {
      return;
    }
  }
  kShow(manager, edx, handle);
}

// The game's calls that show the selection panel. It shows it each time the selection is marked as changed, which a unit's
// death anywhere does: with nothing selected the panel would be there until the next Present, one frame per death.
void __fastcall ShowSelectionPanel(void* manager, void* edx, std::int32_t handle) {
  static bool reached = false;
  if (!reached) {
    reached = true;
    uhc::Log(L"hook reached: minUILayout selection panel show (0x4D6EE7)");
  }
  const char* game = Game();
  if (World(game) != nullptr && UhcMinLayoutOn()) {
    const char* selection = kSelectionOfGame(game);
    for (Named& gadget : g_gadgets) {
      if (!gadget.ownOnly && gadget.Resolve() == handle && (selection == nullptr || Field<std::int32_t>(selection, 0x08) <= 0)) {
        gadget.hiddenByKey = true;
        uhc::ui::Show(handle, false);
        return;
      }
    }
  }
  kShow(manager, edx, handle);
}

// The populations of the shown player: the units of its list ([player+0F8h], count +0FCh) that live (state byte
// [unit+88h] from 8), garrisoned ones too, each by its player proto's PopulationCount [proto+0D8h].
void Tick(char* world, std::int32_t deltaMs) {
  const char* game = Game();
  if (game == nullptr || world == nullptr) {
    return;
  }
  const std::int32_t playerId = Field<std::int32_t>(game, 0x3C0);
  const bool fresh = world != g_world || playerId != g_player;
  g_elapsed += deltaMs;
  if (!fresh && g_elapsed < kTickMs) {
    return;
  }
  g_elapsed = 0;
  g_world = world;
  g_player = playerId;
  g_villagers = g_military = 0;
  const char* player = playerId < 0 ? nullptr : kPlayerById(world, playerId);
  const std::int32_t* ids = player == nullptr ? nullptr : Field<const std::int32_t*>(player, 0xF8);
  const std::int32_t count = player == nullptr ? 0 : Field<std::int32_t>(player, 0xFC);
  if (ids != nullptr && count > 0 && count <= kMaxUnits) {
    for (std::int32_t i = 0; i < count; ++i) {
      const char* unit = ids[i] < 0 ? nullptr : kUnitById(world, ids[i]);
      const char* proto = unit == nullptr || Field<std::uint8_t>(unit, 0x88) < 8 ? nullptr
                                                                                : Field<const char*>(unit, 0x5C);
      const std::int32_t population = proto == nullptr ? 0 : Field<std::int32_t>(proto, 0xD8);
      if (population <= 0) {
        continue;
      }
      if (g_villagerType >= 0 && kProtoIsType(proto, g_villagerType)) {
        g_villagers += population;
      } else if (g_militaryType >= 0 && kProtoIsType(proto, g_militaryType)) {
        g_military += population;
      }
    }
  }
  if (fresh) {
    uhc::Log(L"minUILayout: player %d: population %d of villagers, %d military (stored x%d)", playerId, g_villagers,
             g_military, uhc::unitinfo::PopulationScale());
  }
  if (!g_present) {
    ApplySelection();
    ApplyBars();
  }
}

bool PopulationRef(uhc::DataRefValue* value, std::int32_t population) {
  if (value == nullptr || value->type != uhc::kDataRefString) {
    return false;
  }
  const double real = static_cast<double>(population) / uhc::unitinfo::PopulationScale();
  wchar_t text[32];
  swprintf_s(text, L"%.2f", real);
  for (size_t n = wcslen(text); n > 0 && (text[n - 1] == L'0' || text[n - 1] == L'.'); --n) {
    const bool point = text[n - 1] == L'.';
    text[n - 1] = L'\0';
    if (point) {
      break;
    }
  }
  const wchar_t* source = text;
  kBStringAssign(&value->text, &source, -1, -1);
  return true;
}
bool __stdcall VillagerPopRef(uhc::DataRefValue* value) { return PopulationRef(value, g_villagers); }
bool __stdcall MilitaryPopRef(uhc::DataRefValue* value) { return PopulationRef(value, g_military); }

}  // namespace

extern "C" {

bool __stdcall UhcMinLayoutOn() { return g_marker.Resolve() != 0; }

// The bottoms of the notice, with and without a selection (+34h, +38h), in pixels.
void __stdcall UhcPlaceNotice(char* notice) {
  const void* line = uhc::ui::Gadget(g_noticeBottom.Resolve(), uhc::ui::kAnyGadget);
  if (line != nullptr) {
    *reinterpret_cast<std::int32_t*>(notice + 0x34) = *reinterpret_cast<std::int32_t*>(notice + 0x38) =
        Field<std::int32_t>(line, 0x34);
  }
}

}  // extern "C"

namespace uhc {

Outcome ApplyMinUiLayout(const Config& config) {
  const Config::Args* args = config.First("minUILayout");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (std::size_t i = 0; i < args->size(); ++i) {
    const std::string& arg = (*args)[i];
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else if (_stricmp(arg.c_str(), "selection") == 0 && i + 1 < args->size()) {
      g_gadgets.push_back(Named{(*args)[++i]});
    } else {
      Log(L"minUILayout: bad argument %hs (expected [selection <gadget>]... [log]); not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (g_gadgets.empty()) {
    g_gadgets.push_back(Named{"unitselectionpanel"});
    g_gadgets.push_back(Named{kCommandPanel});
  }
  for (Named& gadget : g_gadgets) {
    gadget.ownOnly = _stricmp(gadget.name.c_str(), kCommandPanel) == 0;
  }
  if (!ui::VerifyUiGadgets("minUILayout") || !ui::VerifyUiShow("minUILayout") ||
      !VerifyAll("minUILayout", {&sites::kMapViewInset, &sites::kCommandPanelShow, &sites::kGadgetUpdate, &sites::kUiFindAnywhere,
                                 &sites::kSelectionOfGame, &sites::kUnitById, &sites::kPlayerById, &sites::kIsA,
                                 &sites::kBStringAssign})) {
    return Outcome::kFailed;
  }
  if (!RequestAbstractUnitType("AbstractVillager", &g_villagerType) ||
      !RequestAbstractUnitType("Military", &g_militaryType)) {
    return Outcome::kFailed;
  }
  if (!AddDataRef(L"uhcVillagerPop", kDataRefString, &VillagerPopRef) ||
      !AddDataRef(L"uhcMilitaryPop", kDataRefString, &MilitaryPopRef) || !AddWorldTick(&Tick) ||
      !WriteJmp(sites::kMapViewInset.va + 0x28, reinterpret_cast<const void*>(&UhcMapViewInset), 8) ||
      !WriteCall(sites::kCommandPanelShow.va + 0x0D, reinterpret_cast<const void*>(&ShowCommandPanel))) {
    return Outcome::kFailed;
  }
  if (!VerifyAll("minUILayout", {&sites::kSelectionPanelShow, &sites::kSelectionPanelShowReplay,
                                 &sites::kSelectionPanelShowScreen}) ||
      !WriteCall(sites::kSelectionPanelShow.va + 0x0D, reinterpret_cast<const void*>(&ShowSelectionPanel)) ||
      !WriteCall(sites::kSelectionPanelShowReplay.va + 0x0D, reinterpret_cast<const void*>(&ShowSelectionPanel)) ||
      !WriteCall(sites::kSelectionPanelShowScreen.va + 0x0D, reinterpret_cast<const void*>(&ShowSelectionPanel))) {
    Log(L"minUILayout: the unit panel flashes when a unit dies with nothing selected");
  }
  if (!VerifyAll("minUILayout", {&sites::kNoticePlace}) ||
      !WriteJmp(sites::kNoticePlace.va + 0x38, reinterpret_cast<const void*>(&UhcNoticePlace), 9)) {
    Log(L"minUILayout: the game's notice stays over the flag");
  }
  // Checked apart: without them the layout works, with no shipments' bar, the stock age bar and the stock filter button.
  g_bars = VerifyAll("minUILayout", {&sites::kShipmentShare, &sites::kBStringFromWide, &sites::kBStringFree,
                                     &sites::kDrawableSetPath, &sites::kDrawableSetTexture, &sites::kAgeBarCut,
                                     &sites::kGadgetMove, &sites::kGadgetSetRect, &sites::kButtonSetStates});
  if (!g_bars) {
    Log(L"minUILayout: no shipments' bar, no pictures of the age bar and the filter button, no centred powers");
  }
  g_present = AddD3D9Observer({nullptr, nullptr, &BeforePresent, nullptr}, "minUILayout");
  if (!g_present) {
    Log(L"minUILayout: no Present observer; the gadgets are set from the world update (not while paused)");
  }
  std::string names;
  for (const Named& gadget : g_gadgets) {
    names += (names.empty() ? "" : ", ") + gadget.name;
  }
  Log(L"minUILayout: with a gadget %hs in the layout: the map view fills the screen, and "
      L"%hs show only with a selection; {uhcVillagerPop} and {uhcMilitaryPop} added (interface only)",
      kMarker, names.c_str());
  return Outcome::kApplied;
}

// legacyMinUI: minUILayout's other arrangement. It needs that key: with it off the choice does nothing.
Outcome ApplyLegacyMinUi(const Config& config) {
  if (config.First("legacyMinUI") == nullptr) {
    return Outcome::kNotConfigured;
  }
  if (!g_bars || !g_present) {
    Log(L"legacyMinUI: it needs minUILayout, which is not applied");
    return Outcome::kFailed;
  }
  NameLegacy();
  g_legacy = true;
  const bool follows = FollowMenuSwitch("legacyMinUI", &OnLegacySwitch, &g_legacy);
  Log(L"legacyMinUI: the resources beside the minimap, the population and the home city over them%ls",
      !follows   ? L""
      : g_legacy ? L"; on in the options menu"
                 : L"; off in the options menu");
  return Outcome::kApplied;
}

}  // namespace uhc
```

## playerIcon

Contract: [playerIcon](../porting-to-another-dll.md#playericon).

Sites: `PlayerIconStringDtor` `0x4010CA` (7 B), `PlayerIconStringCtor` `0x401A12` (8 B), `PlayerIconCivPortrait` `0x774D56` (10 B), `PlayerIconSlotHandler` `0x776BED` (8 B), `PlayerIconAvatarCase` `0x776DEA` (10 B), `PlayerIconCallCiv` `0x776FFC` (5 B), `PlayerIconCallPersonality` `0x7773DD` (5 B), `PlayerIconSettingSet` `0xA26361` (11 B), `PlayerIconSettingGet` `0xA263C7` (15 B).

### src/features/playericon.cpp

```cpp
// playerIcon <avatarId>: the player's icon in a LAN lobby. The local player's slot gets the avatar <avatarId> of the
// data's avatar_*.xml tables, in place of the civ's portrait, and keeps it when the player changes civ.
//
// Stock already has the field: each lobby slot has a string setting GamePlayer<N>AvatarID, shared through the lobby
// settings like the civ (the setter sends it to the host, which sends it to every peer). When it changes, the slot's
// handler 0x776BED (case 0x776DEA) looks it up in the avatar table loaded from data\avatar_*.xml and puts the
// record's image on the slot's icon. ESO wrote it from the online profile; in a LAN game nothing writes it, and the
// civ portrait FUN_00774D56 sets on every civ change (and AI personality change) covers it again.
//
// The two calls of FUN_00774D56 (0x776FFC, after a civ change; 0x7773DD, after an AI personality change) go through
// a hook that runs it, then, for a slot that is not an AI's:
// - if the slot is the local player's ([slot+14h], the flag that enables its own controls) and its AvatarID is not
//   the cfg's value, writes it with the stock setter 0xA26361;
// - if its AvatarID is not empty, runs the slot's handler for that field again, so the avatar goes back over the civ
//   portrait. A name that is not in the table leaves the civ portrait, as stock does.
// AI slots ([slot+1Ch]) keep the civ portrait, as the stock handler does. A peer without this key shows another
// player's avatar when it has the same avatar_*.xml entry and texture, until that player's next civ change.
#include <windows.h>

#include <cstdint>
#include <string>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"

namespace uhc {
namespace {

// The game's string: a pointer to the characters, with its header 10h bytes before them.
struct GameString {
  wchar_t* text = nullptr;
};

using StringCtorFn = GameString*(__thiscall*)(GameString*, const wchar_t*);
using StringDtorFn = void(__thiscall*)(GameString*);
using SettingGetFn = bool(__thiscall*)(void* lobby, int id, GameString* out);
using SettingSetFn = bool(__thiscall*)(void* lobby, int id, const GameString* value);
using SlotHandlerFn = void(__thiscall*)(void* slot, void* settings, int id, int flags);

const auto kStringCtor = reinterpret_cast<StringCtorFn>(0x00401A12);
const auto kStringDtor = reinterpret_cast<StringDtorFn>(0x004010CA);
const auto kSettingGetString = reinterpret_cast<SettingGetFn>(0x00A263C7);
const auto kSettingSetString = reinterpret_cast<SettingSetFn>(0x00A26361);
const auto kSlotHandler = reinterpret_cast<SlotHandlerFn>(0x00776BED);

constexpr std::uint32_t kCivPortraitCallA = 0x00776FFC;
constexpr std::uint32_t kCivPortraitCallB = 0x007773DD;

// Slot of the lobby page: [+0Ch] the lobby settings, [+14h] the local player's slot, [+18h] its index (0..7),
// [+1Ch] an AI's slot. The lobby settings: [+8] the session, [+20h] the settings table.
// Setting ID of a player field: 3Ah + (index + 1) * 18h + field; AvatarID is field 10.
constexpr int kFieldAvatarId = 10;
constexpr int kHandlerFlags = 0x10;  // the flag the handler tests before it reads a field

std::wstring g_avatar;

std::wstring ReadString(void* lobby, int id) {
  GameString value;
  std::wstring text;
  if (kSettingGetString(lobby, id, &value) && value.text != nullptr) {
    text = value.text;
  }
  kStringDtor(&value);
  return text;
}

}  // namespace

extern "C" {

void __stdcall UhcPlayerIconAfterPortrait(std::uint8_t* slot) {
  void* const lobby = *reinterpret_cast<void**>(slot + 0x0C);
  if (lobby == nullptr || *reinterpret_cast<void**>(static_cast<std::uint8_t*>(lobby) + 8) == nullptr ||
      slot[0x1C] != 0) {
    return;
  }
  const int index = *reinterpret_cast<int*>(slot + 0x18);
  if (index < 0 || index >= 8) {
    return;
  }
  const int id = 0x3A + (index + 1) * 0x18 + kFieldAvatarId;
  std::wstring avatar = ReadString(lobby, id);
  if (slot[0x14] != 0 && avatar != g_avatar) {
    GameString value;
    kStringCtor(&value, g_avatar.c_str());
    kSettingSetString(lobby, id, &value);
    kStringDtor(&value);
    Log(L"playerIcon: player %d's AvatarID set to \"%ls\" (was \"%ls\")", index + 1, g_avatar.c_str(),
        avatar.c_str());
    avatar = g_avatar;
  }
  if (!avatar.empty()) {
    kSlotHandler(slot, *reinterpret_cast<void**>(static_cast<std::uint8_t*>(lobby) + 0x20), id, kHandlerFlags);
  }
}

void UhcPlayerIconHook();

}  // extern "C"

Outcome ApplyPlayerIcon(const Config& config) {
  const auto* args = config.First("playerIcon");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  if (args->size() != 1 || (*args)[0].empty() || (*args)[0].size() > 63) {
    Log(L"playerIcon: give one avatar ID (the id of an <avatar> in data\\avatar_*.xml), up to 63 characters");
    return Outcome::kFailed;
  }
  for (unsigned char c : (*args)[0]) {
    if (c < 0x21 || c > 0x7E) {
      Log(L"playerIcon: the avatar ID may hold only printable ASCII characters, no spaces");
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll("playerIcon",
                 {&sites::kPlayerIconCallCiv, &sites::kPlayerIconCallPersonality, &sites::kPlayerIconCivPortrait,
                  &sites::kPlayerIconSlotHandler, &sites::kPlayerIconAvatarCase, &sites::kPlayerIconSettingGet,
                  &sites::kPlayerIconSettingSet, &sites::kPlayerIconStringCtor, &sites::kPlayerIconStringDtor})) {
    return Outcome::kFailed;
  }
  g_avatar.assign((*args)[0].begin(), (*args)[0].end());
  if (!WriteCall(kCivPortraitCallA, reinterpret_cast<const void*>(&UhcPlayerIconHook)) ||
      !WriteCall(kCivPortraitCallB, reinterpret_cast<const void*>(&UhcPlayerIconHook))) {
    return Outcome::kFailed;
  }
  Log(L"playerIcon: the local player's lobby icon is avatar \"%ls\"", g_avatar.c_str());
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/playericon_hooks.asm

```asm
; playerIcon (src/features/playericon.cpp). The two calls of the lobby slot's civ portrait FUN_00774D56 (0x776FFC and
; 0x7773DD, ECX = the slot) call this hook instead. It runs the stock function itself, then the helper, and returns
; to the caller with every register as the stock function left it.
.686
.model flat, c
option casemap :none

include common.inc

UhcPlayerIconAfterPortrait PROTO STDCALL slot:DWORD


.data
civPortrait dd 00774D56h   ; FUN_00774D56, the slot's civ portrait

.code

UhcPlayerIconHook PROC
    TRACE_ONCE "playerIcon civ portrait (0x776FFC / 0x7773DD)"
    push ecx
    call civPortrait             ; thiscall(slot), no arguments
    pop ecx
    pushfd
    pushad
    push ecx
    call UhcPlayerIconAfterPortrait
    popad
    popfd
    ret
UhcPlayerIconHook ENDP

END
```

## cardCountBadges

Contract: [cardCountBadges](../porting-to-another-dll.md#cardcountbadges).

Sites: `TextureByName` `0x58E3EB` (11 B), `CardBadgeBind` `0x593D42` (16 B), `CardBadgeDeck` `0x99FC72` (23 B), `CardBadgeList` `0x9A1E8B` (23 B), `CardBadgePanel` `0x9A5309` (45 B).

### src/features/cardcountbadges.cpp

```cpp
// cardCountBadges [log]: a home city card that can be sent 3 to 9 times shows its own number, x3 to x9.
//
// The game has two pictures for it, x2 (`ui\home_city\2x_hc_icon`) and infinity. In a match the panel draws x2 on every
// card with more than one send left (0x9A5328). The card lists, "View All Cards" and the cards to choose from in "Build a
// Deck" (0x9A1E8B), and the deck's own rows there (0x99FC72) draw x2 only when <maxcount> is exactly 2, so a card sent 3
// times or more shows nothing.
//
// The three places now ask UhcCardBadge for the picture of the number. The pictures are `art\ui\uhc\badges\3x_hc_icon.ddt` to
// `9x_hc_icon.ddt`; 10 sends or more show x9. A picture that is not in the folder leaves the stock x2. Display only.
#include <windows.h>

#include <array>
#include <cstdint>
#include <string>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../startup.h"

namespace {

using TextureByNameFn = std::int32_t(__thiscall*)(void* manager, const wchar_t* path, int, int, int);
const auto kTextureByName = reinterpret_cast<TextureByNameFn>(0x0058E3EB);
constexpr std::uint32_t kAppGlobal = 0x00C66044;
constexpr std::size_t kTextureMgrOffset = 0x6A8;

constexpr int kFirst = 3;
constexpr int kLast = 9;
constexpr std::int32_t kNotAsked = -2;
constexpr std::int32_t kNoPicture = -1;

bool g_log = false;
std::array<std::int32_t, kLast + 1> g_pictures{};  // by number: the texture's handle, or one of the two above

std::wstring PicturePath(int number) { return L"ui\\uhc\\badges\\" + std::to_wstring(number) + L"x_hc_icon"; }

bool HasFile(int number) {
  const std::wstring file = uhc::ExeFolder() + L"art\\" + PicturePath(number) + L".ddt";
  return GetFileAttributesW(file.c_str()) != INVALID_FILE_ATTRIBUTES;
}

}  // namespace

extern "C" {

// The picture for a card with `count` sends (2 or more); `stock` is the x2 one.
std::int32_t __stdcall UhcCardBadge(int count, std::int32_t stock) {
  if (count < kFirst) {
    return stock;
  }
  const int number = count > kLast ? kLast : count;
  std::int32_t& picture = g_pictures[number];
  if (picture == kNotAsked) {
    char* app = *reinterpret_cast<char**>(kAppGlobal);
    if (app == nullptr) {
      return stock;
    }
    picture = HasFile(number) ? kTextureByName(app + kTextureMgrOffset, PicturePath(number).c_str(), 0, 0, -1) : kNoPicture;
    if (g_log) {
      uhc::Log(L"cardCountBadges: first card with %d sends: x%d, texture ID %d", count, number, picture);
    }
  }
  return picture >= 0 ? picture : stock;
}

void UhcCardBadgePanelHook();
void UhcCardBadgeListHook();
void UhcCardBadgeDeckHook();

}  // extern "C"

namespace uhc {

Outcome ApplyCardCountBadges(const Config& config) {
  const char* key = "cardCountBadges";
  const Config::Args* args = config.First(key);
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else {
      Log(L"%hs: unexpected argument %hs (expected: [log]); feature not applied", key, arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll(key, {&sites::kCardBadgePanel, &sites::kCardBadgeList, &sites::kCardBadgeDeck, &sites::kCardBadgeBind,
                       &sites::kTextureByName})) {
    return Outcome::kFailed;
  }
  g_pictures.fill(kNotAsked);
  std::wstring missing;
  for (int number = kFirst; number <= kLast; ++number) {
    if (!HasFile(number)) {
      missing += L" x" + std::to_wstring(number);
    }
  }
  if (!missing.empty()) {
    Log(L"%hs: no picture in art\\ui\\uhc\\badges for%ls; those cards show x2", key, missing.c_str());
  }
  if (!WriteJmp(0x009A5328, reinterpret_cast<const void*>(&UhcCardBadgePanelHook), 6) ||
      !WriteJmp(0x009A1E8B, reinterpret_cast<const void*>(&UhcCardBadgeListHook), 9) ||
      !WriteJmp(0x0099FC72, reinterpret_cast<const void*>(&UhcCardBadgeDeckHook), 9)) {
    return Outcome::kFailed;
  }
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/cardcountbadges_hooks.asm

```asm
; cardCountBadges (src/features/cardcountbadges.cpp). The three hooks stand where a card's "x2" picture is loaded into ECX and
; put there the picture of the card's own number.
;   0x9A5328, the in-game home city panel (FUN_009A5205): mov ecx,[ebx+404h]. EAX = the card, more than one send left.
;   0x9A1E8B, the card lists (FUN_009A1DC9): cmp eax,2 / jne 9A1F16h. EAX = the card's <maxcount>, not negative.
;   0x99FC72, the deck's rows in "Build a Deck": cmp eax,2 / jne 99FCFDh. EAX as in the card lists.
; EAX, ECX and EDX are free at the three: the stock code after them loads each before it reads it.
.686
.model flat, c
option casemap :none

include common.inc

UhcCardBadge PROTO STDCALL count:DWORD, stock:DWORD

.const
panelContinue DWORD 009A532Eh
listContinue  DWORD 009A1E9Ah
listNoBadge   DWORD 009A1F16h
deckContinue  DWORD 0099FC81h
deckNoBadge   DWORD 0099FCFDh

.code

UhcCardBadgePanelHook PROC
    TRACE_ONCE "cardCountBadges panel (0x9A5328)"
    mov ecx, [ebx+404h]          ; the x2 picture
    mov eax, [eax+20h]           ; the sends left
    push ecx
    push eax
    call UhcCardBadge
    mov ecx, eax
    jmp panelContinue
UhcCardBadgePanelHook ENDP

UhcCardBadgeListHook PROC
    TRACE_ONCE "cardCountBadges card list (0x9A1E8B)"
    cmp eax, 2
    jl noBadge
    mov ecx, [ebx+1E8h]          ; the x2 picture
    push ecx
    push eax
    call UhcCardBadge
    mov ecx, eax
    jmp listContinue
noBadge:
    jmp listNoBadge
UhcCardBadgeListHook ENDP

UhcCardBadgeDeckHook PROC
    TRACE_ONCE "cardCountBadges deck rows (0x99FC72)"
    cmp eax, 2
    jl noBadge
    mov ecx, [ebx+43Ch]          ; the x2 picture
    push ecx
    push eax
    call UhcCardBadge
    mov ecx, eax
    jmp deckContinue
noBadge:
    jmp deckNoBadge
UhcCardBadgeDeckHook ENDP

END
```

## sliderArt

Contract: [sliderArt](../porting-to-another-dll.md#sliderart).

Sites: `RandomMapStringFree` `0x4010CA` (16 B), `SliderThumbTest` `0x46B72B` (13 B), `TextureByName` `0x58E3EB` (11 B), `SliderTrackLoad` `0x5BE44B` (73 B), `SliderThumbLoad` `0x5BE5DC` (52 B), `SliderAttributes` `0x5CDFCD` (14 B), `SliderAttributeText` `0x6288D7` (32 B).

### src/features/sliderart.cpp

```cpp
// sliderArt [log]: a slider or a scroll bar of an interface file with pictures of its own.
//
// The game gives every slider the same pictures: the constructor loads the track's (`slider_background_vertical_18` at
// 0x5BE44C, the horizontal one at 0x5BE46C) and the first drawing the thumb's (`slider_pip_vertical` or `_horizontal`,
// 0x5BE5DC, only while its handle is negative). No attribute of the interface files changes them.
//
// Two new attributes do, on any gadget of the slider family: barTrackArt="<path>" and barThumbArt="<path>", under art\ and
// without the extension. The hook stands at the head of the family's attribute reader 0x5CDFCD, which the three classes
// share and which runs once per gadget, after the constructor and before the slider is drawn. A slider without the
// attributes is left as it is; a picture whose file is missing leaves the game's own and logs one line. Display only.
#include <windows.h>

#include <cstdint>
#include <set>
#include <string>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../startup.h"

namespace {

using TextureByNameFn = std::int32_t(__thiscall*)(void* manager, const wchar_t* path, int, int, int);
const auto kTextureByName = reinterpret_cast<TextureByNameFn>(0x0058E3EB);
constexpr std::uint32_t kAppGlobal = 0x00C66044;
constexpr std::size_t kTextureMgrOffset = 0x6A8;

// An attribute of a gadget's XML node, as the game's own string (one pointer, null when empty); false when it is absent.
using AttributeTextFn = bool(__thiscall*)(void* node, const char* name, wchar_t** text, int);
const auto kAttributeText = reinterpret_cast<AttributeTextFn>(0x006288D7);
using StringFreeFn = void(__thiscall*)(wchar_t** text);
const auto kStringFree = reinterpret_cast<StringFreeFn>(0x004010CA);

// The slider's texture handles.
constexpr std::size_t kThumb = 0x1B8;  // -1 until the first drawing loads the game's own
constexpr std::size_t kTrackVertical = 0x1BC;
constexpr std::size_t kTrackHorizontal = 0x1C0;

bool g_log = false;

// The handle of the picture the attribute names, or -1: no attribute, an empty one or no such file.
std::int32_t Picture(void* node, const char* attribute) {
  wchar_t* text = nullptr;
  std::int32_t picture = -1;
  if (kAttributeText(node, attribute, &text, 0) && text != nullptr && *text != L'\0') {
    const std::wstring path = text;
    const std::wstring file = uhc::ExeFolder() + L"art\\" + path + L".ddt";
    char* app = *reinterpret_cast<char**>(kAppGlobal);
    if (GetFileAttributesW(file.c_str()) == INVALID_FILE_ATTRIBUTES) {
      static std::set<std::wstring> logged;
      if (logged.insert(path).second) {
        uhc::Log(L"sliderArt: %hs: no file art\\%ls.ddt; that slider keeps the game's picture", attribute, path.c_str());
      }
    } else if (app != nullptr) {
      picture = kTextureByName(app + kTextureMgrOffset, path.c_str(), 0, 0, -1);
      if (g_log) {
        uhc::Log(L"sliderArt: %hs=\"%ls\": texture ID %d", attribute, path.c_str(), picture);
      }
    }
  }
  kStringFree(&text);
  return picture;
}

}  // namespace

extern "C" {

void __stdcall UhcSliderArt(char* slider, void* node) {
  const std::int32_t track = Picture(node, "barTrackArt");
  if (track >= 0) {
    *reinterpret_cast<std::int32_t*>(slider + kTrackVertical) = track;
    *reinterpret_cast<std::int32_t*>(slider + kTrackHorizontal) = track;
  }
  const std::int32_t thumb = Picture(node, "barThumbArt");
  if (thumb >= 0) {
    *reinterpret_cast<std::int32_t*>(slider + kThumb) = thumb;
  }
}

void UhcSliderArtHook();

}  // extern "C"

namespace uhc {

Outcome ApplySliderArt(const Config& config) {
  const char* key = "sliderArt";
  const Config::Args* args = config.First(key);
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else {
      Log(L"%hs: unexpected argument %hs (expected: [log]); feature not applied", key, arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll(key, {&sites::kSliderAttributes, &sites::kSliderAttributeText, &sites::kSliderTrackLoad,
                       &sites::kSliderThumbLoad, &sites::kSliderThumbTest, &sites::kRandomMapStringFree,
                       &sites::kTextureByName})) {
    return Outcome::kFailed;
  }
  return WriteJmp(0x005CDFCD, reinterpret_cast<const void*>(&UhcSliderArtHook), 6) ? Outcome::kApplied : Outcome::kFailed;
}

}  // namespace uhc
```

### src/hooks/sliderart_hooks.asm

```asm
; sliderArt (src/features/sliderart.cpp). The head of the slider family's attribute reader 0x5CDFCD, thiscall(slider, XML
; node), ret 4: push esi / push edi / mov edi,[esp+0Ch], re-executed here. On entry ECX = the slider and [esp+4] = the node;
; EAX and EDX are free (the stock code loads each before it reads it) and no flag is live.
.686
.model flat, c
option casemap :none

include common.inc

UhcSliderArt PROTO STDCALL slider:DWORD, node:DWORD

.const
sliderContinue DWORD 005CDFD3h

.code

UhcSliderArtHook PROC
    TRACE_ONCE "sliderArt (0x5CDFCD)"
    push ecx
    push DWORD PTR [esp+8]       ; the node
    push ecx
    call UhcSliderArt
    pop ecx
    push esi
    push edi
    mov edi, [esp+0Ch]
    jmp sliderContinue
UhcSliderArtHook ENDP

END
```

## wheelScrollsText

Contract: [wheelScrollsText](../porting-to-another-dll.md#wheelscrollstext).

Sites: `UiHover` `0x40532A` (15 B), `WheelEvent` `0x6D0C3E` (24 B), `WheelEventEnd` `0x6D0C61` (12 B), `TextBarMade` `0x6D4FA7` (9 B), `SliderWheelStep` `0xAB9951` (44 B), `SliderChangedSlot` `0xB8ABF4` (4 B), `SliderChangedSlot2` `0xB910E4` (4 B).

### src/features/wheeltext.cpp

```cpp
// wheelScrollsText [rows] [log]: the mouse wheel scrolls the text under the cursor.
//
// A `formatText` gadget with textScrollBar has a bar that can be clicked and dragged, but no wheel: the UI turns a wheel step
// into a scroll event (0x6D0C3E) for lists and edit boxes only, and the text has no reader for it.
//
// The hook stands where the UI receives a wheel step, before it looks for a reader. When the cursor is over a text whose bar
// is in use (the text does not fit), the bar moves by `rows` rows per step (default 3) and the step ends there; any other
// step goes on as in the stock game (the camera's zoom, a list). The bar's position is the one a drag writes, and its own
// "value changed" function moves the text. Display only.
#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <string>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../uigadgets.h"

namespace {

constexpr std::uint32_t kFormatText = 0x00B889A0;   // the two vtables of the formatText gadgets
constexpr std::uint32_t kFormatText2 = 0x00B90ED0;
constexpr std::size_t kParent = 0x14;     // any gadget: its parent's handle
constexpr std::size_t kHover = 0x84;      // the gadget manager: the handle of the gadget under the cursor
constexpr std::size_t kTextBar = 0x158;   // formatText: the handle of its scroll bar
constexpr std::size_t kPosition = 0x13C;  // slider: the position, 0 to 1
constexpr std::size_t kMaximum = 0x140;
constexpr std::size_t kMinimum = 0x144;
constexpr std::size_t kValueChanged = 0x1C;  // slider vtable: the position changed, what the drag calls
constexpr std::size_t kSteps = 0x20;         // the wheel event: 120 per step, up positive
constexpr int kMaxParents = 8;

int g_rows = 3;
bool g_log = false;

template <typename T>
T& At(void* base, std::size_t offset) {
  return *reinterpret_cast<T*>(static_cast<char*>(base) + offset);
}

// The scroll bar of the text under the cursor, or null.
void* BarUnderCursor() {
  void* manager = uhc::ui::Manager();
  if (manager == nullptr) {
    return nullptr;
  }
  void* gadget = uhc::ui::Gadget(At<std::int32_t>(manager, kHover), uhc::ui::kAnyGadget);
  for (int i = 0; gadget != nullptr && i < kMaxParents; ++i) {
    const std::uint32_t type = At<std::uint32_t>(gadget, 0);
    if (type == kFormatText || type == kFormatText2) {
      return uhc::ui::Gadget(At<std::int32_t>(gadget, kTextBar), uhc::ui::kAnyGadget);
    }
    gadget = uhc::ui::Gadget(At<std::int32_t>(gadget, kParent), uhc::ui::kAnyGadget);
  }
  return nullptr;
}

}  // namespace

extern "C" {

// True when the step moved a text: the UI does nothing more with it.
bool __stdcall UhcWheelScrollsText(void* event) {
  void* bar = BarUnderCursor();
  if (g_log) {
    void* manager = uhc::ui::Manager();
    void* hover = manager == nullptr ? nullptr : uhc::ui::Gadget(At<std::int32_t>(manager, kHover), 0);
    uhc::Log(L"wheelScrollsText: step %d, cursor over a gadget of class %08X, bar %ls", At<std::int32_t>(event, kSteps),
             hover == nullptr ? 0 : At<std::uint32_t>(hover, 0), bar == nullptr ? L"none" : L"found");
  }
  if (bar == nullptr || uhc::ui::ShownState(uhc::ui::HandleOf(bar)) != 1) {
    return false;
  }
  const float range = At<float>(bar, kMaximum) - At<float>(bar, kMinimum);
  if (!(range > 0.0f)) {
    return false;
  }
  const float steps = static_cast<float>(At<std::int32_t>(event, kSteps)) / 120.0f;
  float& position = At<float>(bar, kPosition);
  const float before = position;
  position = std::clamp(before - steps * static_cast<float>(g_rows) / range, 0.0f, 1.0f);
  if (g_log) {
    uhc::Log(L"wheelScrollsText: range %.2f, position %.4f to %.4f", range, before, position);
  }
  if (position != before) {
    using ValueChangedFn = void(__thiscall*)(void* slider);
    reinterpret_cast<ValueChangedFn>(*reinterpret_cast<std::uint32_t*>(At<char*>(bar, 0) + kValueChanged))(bar);
  }
  return true;
}

void UhcWheelTextHook();

}  // extern "C"

namespace uhc {

Outcome ApplyWheelScrollsText(const Config& config) {
  const char* key = "wheelScrollsText";
  const Config::Args* args = config.First(key);
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    char* end = nullptr;
    const long rows = std::strtol(arg.c_str(), &end, 10);
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else if (!arg.empty() && *end == '\0' && rows >= 1 && rows <= 20) {
      g_rows = static_cast<int>(rows);
    } else {
      Log(L"%hs: unexpected argument %hs (expected: [rows 1-20] [log]); feature not applied", key, arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!ui::VerifyUiGadgets(key) || !ui::VerifyUiShow(key) ||
      !VerifyAll(key, {&sites::kWheelEvent, &sites::kWheelEventEnd, &sites::kUiHover, &sites::kTextBarMade,
                       &sites::kSliderWheelStep, &sites::kSliderChangedSlot, &sites::kSliderChangedSlot2})) {
    return Outcome::kFailed;
  }
  if (!WriteJmp(0x006D0C3E, reinterpret_cast<const void*>(&UhcWheelTextHook), 6)) {
    return Outcome::kFailed;
  }
  Log(L"%hs: %d rows per wheel step", key, g_rows);
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/wheeltext_hooks.asm

```asm
; wheelScrollsText (src/features/wheeltext.cpp). 0x6D0C3E, the UI's case for a wheel step (reached only from 0x43AAED):
; mov ecx,[0C66244h], re-executed here. EDI = the event; EBX, ESI, EBP and EDI stay as they are, and EAX, ECX and EDX are free
; (the stock code loads each before it reads it). When the step moved a text, the hook leaves through 0x6D0C61, the stock exit
; of a step that had a reader (pop edi / esi / ebp, mov al,1, pop ebx, add esp,34h, ret 8).
.686
.model flat, c
option casemap :none

include common.inc

UhcWheelScrollsText PROTO STDCALL event:DWORD

.const
wheelContinue DWORD 006D0C44h
wheelHandled  DWORD 006D0C61h
uiGlobal      DWORD 00C66244h

.code

UhcWheelTextHook PROC
    TRACE_ONCE "wheelScrollsText (0x6D0C3E)"
    push edi
    call UhcWheelScrollsText
    test al, al
    jne handled
    mov ecx, uiGlobal
    mov ecx, [ecx]
    jmp wheelContinue
handled:
    jmp wheelHandled
UhcWheelTextHook ENDP

END
```

## matchPortraitFix

Contract: [matchPortraitFix](../porting-to-another-dll.md#matchportraitfix).

Sites: `MatchPortraitChat` `0x644ADA` (77 B), `MatchPortraitSize` `0x644B6C` (12 B), `MatchPortraitCallA` `0x7097DF` (9 B), `MatchPortraitCallB` `0x70AA43` (9 B), `MatchPortraitLookup` `0x7A77EF` (27 B).

### src/features/matchportrait.cpp

```cpp
// matchPortraitFix: a player with no avatar shows the civ's portrait in the match's chat.
//
// The chat line of a human player draws the texture [player+0DCh] (0x644ADA) and, when that is -1, the small portrait of
// the player's civ, [civ+0D0h] (0x644B06). An AI's line takes its personality's picture before either (0x644A90).
//
// When a match starts, FUN_0070904B (and FUN_0070A488, its multiplayer twin) read each player's AvatarID setting and
// look it up in the avatar table (0x7A77EF). Only the online service ever wrote that setting, and the lookup of an
// empty name returns the table's first entry, so every player gets the same picture, the monk of avatarY52, and the
// civ's portrait is never reached.
//
// The two calls of the lookup (0x7097DF and 0x70AA43) go through a function that answers "no avatar" for an empty name:
// the callers then leave [player+0DCh] at -1 and the path [player+0D8h] empty, and the chat draws the civ's portrait. A
// saved game keeps that path, so the loaded game does the same; a game saved without the key keeps the stock picture.
//
// The chat draws the picture at its texture's own size. The avatars are 64 x 64 and a civ's portrait may be larger, so
// a hook at 0x644B6C caps the size at 64.
#include <windows.h>

#include <cstdint>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"

namespace uhc {
namespace {

using LookupFn = void*(__thiscall*)(void* table, const wchar_t* const* name);
const auto kLookup = reinterpret_cast<LookupFn>(0x007A77EF);

constexpr std::uint32_t kLookupCallA = 0x007097DF;
constexpr std::uint32_t kLookupCallB = 0x0070AA43;

bool g_logged = false;

}  // namespace

extern "C" {

void* __fastcall UhcMatchPortraitLookup(void* table, void*, const wchar_t* const* name) {
  if (name != nullptr && *name != nullptr && **name != L'\0') {
    return kLookup(table, name);
  }
  if (!g_logged) {
    g_logged = true;
    Log(L"hook reached: matchPortraitFix: a player with no avatar shows the civ's portrait");
  }
  return nullptr;
}

void UhcMatchPortraitSizeHook();

}  // extern "C"

Outcome ApplyMatchPortraitFix(const Config& config) {
  if (config.First("matchPortraitFix") == nullptr) {
    return Outcome::kNotConfigured;
  }
  if (!VerifyAll("matchPortraitFix", {&sites::kMatchPortraitCallA, &sites::kMatchPortraitCallB,
                                      &sites::kMatchPortraitLookup, &sites::kMatchPortraitChat,
                                      &sites::kMatchPortraitSize})) {
    return Outcome::kFailed;
  }
  if (!WriteCall(kLookupCallA, reinterpret_cast<const void*>(&UhcMatchPortraitLookup)) ||
      !WriteCall(kLookupCallB, reinterpret_cast<const void*>(&UhcMatchPortraitLookup)) ||
      !WriteJmp(sites::kMatchPortraitSize.va, reinterpret_cast<const void*>(&UhcMatchPortraitSizeHook), 8)) {
    return Outcome::kFailed;
  }
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/matchportrait_hooks.asm

```asm
; matchPortraitFix (src/features/matchportrait.cpp). The chat line draws its picture at the texture's own size, read at
; 0x644B41 into [esp+10h] (height) and [esp+14h] (width). The avatars are 64 x 64; a civ's portrait may be larger. The
; hook replaces 0x644B6C `mov ecx,[esp+10h]` / `mov edx,[esp+14h]` (8 bytes, a jump target only at its first byte), caps
; both at 64 and goes on at 0x644B74, which reads neither EAX nor the flags before writing them.
.686
.model flat, c
option casemap :none

include common.inc

.data
chatPortraitBack dd 00644B74h

.code

UhcMatchPortraitSizeHook PROC
    TRACE_ONCE "matchPortraitFix chat picture size (0x644B6C)"
    mov ecx, [esp+10h]
    cmp ecx, 64
    jle heightOk
    mov ecx, 64
    mov [esp+10h], ecx
heightOk:
    mov edx, [esp+14h]
    cmp edx, 64
    jle widthOk
    mov edx, 64
    mov [esp+14h], edx
widthOk:
    jmp chatPortraitBack
UhcMatchPortraitSizeHook ENDP

END
```

## randomMapPick

Contract: [randomMapPick](../porting-to-another-dll.md#randommappick).

Sites: `RandomMapStringFree` `0x4010CA` (16 B), `RandomMapStringInit` `0x401A12` (16 B), `RandomMapGetInt` `0x402E6A` (16 B), `RandomMapSession` `0x404E8B` (5 B), `RandomMapDraw` `0x4228DF` (64 B), `RandomMapGetText` `0x51850C` (16 B), `RandomMapSeedAll` `0x7052A8` (32 B), `RandomMapStart` `0x709190` (80 B), `RandomMapIsMultiplayer` `0x70A49D` (16 B), `RandomMapFindSet` `0x831673` (64 B), `RandomMapPick` `0x833B93` (24 B), `RandomMapWalk` `0x833BAB` (50 B), `RandomMapLaunch` `0xA2AF42` (81 B), `RandomMapSend` `0xA2B475` (132 B).

### src/features/randommappick.cpp

```cpp
// randomMapPick [recent]: a map set (Normal Maps, Land Maps, ...) does not give a map again before <recent> others.
//
// At the start of a match FUN_00833AC4(stream, set, out name, mask) takes a map from the set: it counts the maps whose
// flags, [0xDCB4AC][i], have a bit of the mask (the map allows this number of players), draws 0..count-1 from stream 2
// of the generator 0xC66588 (0x833BA6, 0x4228DF) and walks the set to that map. In a single player game the stream
// still has the clock's milliseconds the game started with, moved by one draw per AI with a random personality, so the
// draw is even; but nothing remembers the maps already played, and a set of 72 repeats one within 10 games half of
// the time.
//
// The key replaces that one draw. It leaves out the last <recent> maps taken (by name, at most half of the maps that
// fit), counts a map the set lists twice once, and draws among the rest with the same stock function and stream. The
// names are kept in kRecentMapsFile, so the next start of the game knows them.
//
// In a multiplayer game every player makes this draw by itself, as the first one after all streams take the seed the
// host shares (game setting 13h), so the draw stays stock there. The host chooses the seed instead: when everyone is
// ready, 0xA2AEBF sends all the settings again and then the launch. Just before that, the key works out which map the
// seed gives and, when it is a recent one, sets another seed through the lobby's own setter. Only the host needs the key.
#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <string>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../hostfiles.h"
#include "../log.h"
#include "../patch.h"
#include "../startup.h"

namespace uhc {
namespace {

using DrawFn = int(__thiscall*)(void* rng, int stream, int low, int high);
using SessionFn = void*(__cdecl*)();
using IsMultiplayerFn = bool(__thiscall*)(void* session);
const auto kDraw = reinterpret_cast<DrawFn>(0x004228DF);
const auto kSession = reinterpret_cast<SessionFn>(0x00404E8B);

// The lobby's settings and the map sets, called as FUN_0070904B does before the draw.
using GetIntFn = bool(__thiscall*)(void* settings, int id, std::int32_t* value);
using SendFn = bool(__thiscall*)(void* session, int id, const void* value, int size);
using GetTextFn = bool(__thiscall*)(void* settings, int id, wchar_t* text, int size);
using StringInitFn = void(__thiscall*)(const wchar_t** string, const wchar_t* text);
using StringFreeFn = void(__thiscall*)(const wchar_t** string);
using FindSetFn = void*(__thiscall*)(void* game, const wchar_t* const* name);
using PickFn = bool(__thiscall*)(void* game, int stream, void* set, const wchar_t** name, std::uint32_t mask);
const auto kGetInt = reinterpret_cast<GetIntFn>(0x00402E6A);
const auto kSend = reinterpret_cast<SendFn>(0x00A2B475);
const auto kGetText = reinterpret_cast<GetTextFn>(0x0051850C);
const auto kStringInit = reinterpret_cast<StringInitFn>(0x00401A12);
const auto kStringFree = reinterpret_cast<StringFreeFn>(0x004010CA);
const auto kFindSet = reinterpret_cast<FindSetFn>(0x00831673);
const auto kPick = reinterpret_cast<PickFn>(0x00833AC4);

constexpr int kSettingMapFile = 0x0A;
constexpr int kSettingSeed = 0x13;
constexpr int kSettingMask = 0x29;
constexpr int kMapStream = 2;
constexpr int kSeeds = 0x8000;  // the lobby's own seed is 0..7FFFh

constexpr int kMaxRecent = 50;

// The set's list of names, as FUN_00833AC4 walks it.
struct MapNames {
  int unknown;
  const wchar_t* const* names;
  int count;
};

int g_recent = 5;
std::vector<std::wstring> g_taken;  // the maps taken, oldest first

std::wstring RecentPath() { return ExeFolder() + kRecentMapsFile; }

void LoadTaken() {
  std::FILE* file = nullptr;
  if (_wfopen_s(&file, RecentPath().c_str(), L"r, ccs=UTF-8") != 0 || file == nullptr) {
    return;
  }
  wchar_t line[260];
  while (std::fgetws(line, 260, file) != nullptr) {
    std::wstring name = line;
    while (!name.empty() && (name.back() == L'\n' || name.back() == L'\r')) {
      name.pop_back();
    }
    if (!name.empty()) {
      g_taken.push_back(name);
    }
  }
  std::fclose(file);
}

void SaveTaken() {
  std::FILE* file = nullptr;
  if (_wfopen_s(&file, RecentPath().c_str(), L"w, ccs=UTF-8") != 0 || file == nullptr) {
    Log(L"randomMapPick: cannot write %ls", RecentPath().c_str());
    return;
  }
  for (const std::wstring& name : g_taken) {
    std::fputws((name + L"\n").c_str(), file);
  }
  std::fclose(file);
}

bool SameName(const std::wstring& a, const std::wstring& b) { return _wcsicmp(a.c_str(), b.c_str()) == 0; }

bool IsMultiplayer() {
  void* const session = kSession();
  return (*reinterpret_cast<IsMultiplayerFn**>(session))[0x6C / 4](session);
}

struct Choice {
  std::wstring name;
  int place;  // its place among the maps that fit, which is what the stock draw answers
};

// The maps of `set` that fit the mask, each name once; `places` takes how many places the stock draw has.
std::vector<Choice> MapsThatFit(const MapNames* set, std::uint32_t mask, int* places) {
  const auto* const flags = *reinterpret_cast<const std::uint32_t* const*>(0x00DCB4AC);
  std::vector<Choice> maps;
  int place = 0;
  for (int i = 0; i < set->count; ++i) {
    if ((flags[i] & mask) == 0) {
      continue;
    }
    const std::wstring name = set->names[i] != nullptr ? set->names[i] : L"";
    if (std::none_of(maps.begin(), maps.end(), [&](const Choice& c) { return SameName(c.name, name); })) {
      maps.push_back({name, place});
    }
    ++place;
  }
  *places = place;
  return maps;
}

// Takes the recent maps out of `maps`, never more than half of them; answers how many.
int LeaveOutRecent(std::vector<Choice>* maps) {
  const int most = (std::min)(g_recent, static_cast<int>(maps->size()) / 2);
  int left = 0;
  for (auto it = g_taken.rbegin(); it != g_taken.rend() && left < most; ++it) {
    const auto found = std::find_if(maps->begin(), maps->end(), [&](const Choice& c) { return SameName(c.name, *it); });
    if (found != maps->end()) {
      maps->erase(found);
      ++left;
    }
  }
  return left;
}

void Remember(const std::wstring& taken) {
  g_taken.erase(std::remove_if(g_taken.begin(), g_taken.end(),
                               [&](const std::wstring& name) { return SameName(name, taken); }),
                g_taken.end());
  g_taken.push_back(taken);
  if (g_taken.size() > kMaxRecent) {
    g_taken.erase(g_taken.begin(), g_taken.end() - kMaxRecent);
  }
  SaveTaken();
}

// While set, the hook of the draw only lists the maps: nothing is drawn and no stream moves.
struct Peek {
  std::vector<Choice> maps;
  int places = 0;
};
Peek* g_peek = nullptr;

// The first draw of a stream that starts at `seed`, as 0x4228DF makes it for 0..places-1.
int PlaceOfSeed(std::int32_t seed, int places) {
  const std::uint32_t next = static_cast<std::uint32_t>(seed) * 0x343FDu + 0x269EC3u;
  return static_cast<int>((next >> 16) & 0x7FFFu) % places;
}

}  // namespace

extern "C" {

// In place of draw(stream, 0, high): the place, among the maps of `set` whose flags have a bit of `mask`.
int __stdcall UhcRandomMapPick(void* rng, int stream, const MapNames* set, std::uint32_t mask, int high) {
  int places = 0;
  std::vector<Choice> maps = MapsThatFit(set, mask, &places);
  if (g_peek != nullptr) {
    g_peek->maps = std::move(maps);
    g_peek->places = places;
    return 0;
  }
  if (maps.empty()) {
    return kDraw(rng, stream, 0, high);
  }
  const int total = static_cast<int>(maps.size());
  if (IsMultiplayer()) {
    const int place = kDraw(rng, stream, 0, high);
    const auto* const flags = *reinterpret_cast<const std::uint32_t* const*>(0x00DCB4AC);
    for (int i = 0, at = 0; i < set->count; ++i) {
      if ((flags[i] & mask) != 0 && at++ == place && set->names[i] != nullptr) {
        Log(L"randomMapPick: %ls, from %d maps that fit, the stock draw of a multiplayer game", set->names[i], total);
        Remember(set->names[i]);
        break;
      }
    }
    return place;
  }
  const int left = LeaveOutRecent(&maps);
  const Choice& choice = maps[kDraw(rng, stream, 0, static_cast<int>(maps.size()) - 1)];
  Log(L"randomMapPick: %ls, from %d maps that fit, %d recent ones left out", choice.name.c_str(), total, left);
  Remember(choice.name);
  return choice.place;
}

// On the host, when everyone is ready and before the settings and the launch go out: another seed when the shared one
// gives a recent map, or the second entry of a map the set lists twice.
void __stdcall UhcRandomMapHostLaunch(void* session) {
  void* const game = *reinterpret_cast<void**>(0x00C66234);
  void* const settings = *reinterpret_cast<void**>(static_cast<char*>(session) + 0x5C);
  if (game == nullptr || settings == nullptr) {
    return;
  }
  wchar_t file[0x104] = L"";
  std::int32_t seed = -1;
  if (!kGetText(settings, kSettingMapFile, file, 0x104) || !kGetInt(settings, kSettingSeed, &seed)) {
    return;
  }
  const wchar_t* name = nullptr;
  kStringInit(&name, file);
  void* const set = kFindSet(game, &name);
  kStringFree(&name);
  if (set == nullptr) {
    return;  // one map, not a set
  }
  auto mask = *reinterpret_cast<std::int32_t*>(static_cast<char*>(game) + 0xC48);
  kGetInt(settings, kSettingMask, &mask);
  Peek peek;
  const wchar_t* first = nullptr;
  g_peek = &peek;
  kPick(game, kMapStream, set, &first, static_cast<std::uint32_t>(mask));
  g_peek = nullptr;
  kStringFree(&first);
  if (peek.places < 2) {
    return;
  }
  const int total = static_cast<int>(peek.maps.size());
  const int left = LeaveOutRecent(&peek.maps);
  std::int32_t chosen = seed;
  for (int i = 0; i < kSeeds; ++i) {
    const int place = PlaceOfSeed(chosen, peek.places);
    const auto found =
        std::find_if(peek.maps.begin(), peek.maps.end(), [&](const Choice& c) { return c.place == place; });
    if (found != peek.maps.end()) {
      const bool sent = chosen == seed || kSend(session, kSettingSeed, &chosen, sizeof(chosen));
      Log(L"randomMapPick: host: seed %d%ls gives %ls, from %d maps that fit, %d recent ones left out%ls", chosen,
          chosen == seed ? L" (the lobby's own)" : L"", found->name.c_str(), total, left,
          sent ? L"" : L"; the lobby refused it");
      return;
    }
    chosen = (chosen + 0x2F3D) & (kSeeds - 1);  // an odd step goes through every seed once
  }
}

void UhcRandomMapPickHook();
void UhcRandomMapHostLaunchHook();

}  // extern "C"

Outcome ApplyRandomMapPick(const Config& config) {
  const auto* args = config.First("randomMapPick");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  if (!args->empty()) {
    char* end = nullptr;
    const long recent = std::strtol((*args)[0].c_str(), &end, 10);
    if (args->size() != 1 || *end != '\0' || recent < 0 || recent > kMaxRecent) {
      Log(L"randomMapPick: the number of recent maps to leave out must be 0 to %d", kMaxRecent);
      return Outcome::kFailed;
    }
    g_recent = static_cast<int>(recent);
  }
  if (!VerifyAll("randomMapPick", {&sites::kRandomMapPick, &sites::kRandomMapWalk, &sites::kRandomMapDraw,
                                   &sites::kRandomMapSession, &sites::kRandomMapIsMultiplayer, &sites::kRandomMapLaunch,
                                   &sites::kRandomMapStart, &sites::kRandomMapSeedAll, &sites::kRandomMapFindSet,
                                   &sites::kRandomMapGetInt, &sites::kRandomMapSend,
                                   &sites::kRandomMapGetText, &sites::kRandomMapStringInit,
                                   &sites::kRandomMapStringFree})) {
    return Outcome::kFailed;
  }
  LoadTaken();
  if (!WriteCall(0x00833BA6, reinterpret_cast<const void*>(&UhcRandomMapPickHook)) ||
      !WriteJmp(0x00A2AF58, reinterpret_cast<const void*>(&UhcRandomMapHostLaunchHook), 6)) {
    return Outcome::kFailed;
  }
  Log(L"randomMapPick: the last %d maps taken are left out, %d known", g_recent, static_cast<int>(g_taken.size()));
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/randommappick_hooks.asm

```asm
; randomMapPick (src/features/randommappick.cpp). The draw of a map from a set, the call of 0x4228DF at 0x833BA6 (ECX =
; the generator, [esp] = stream, 0, count-1; EDI = the set's list of names, the mask of FUN_00833AC4 at [esp+30h] before
; the call), calls this hook instead. The helper makes the draw; the hook returns as the stock `ret 0Ch` does, with the
; place in EAX. The caller reloads ECX, EDX, EBX and EBP after the call.
.686
.model flat, c
option casemap :none

include common.inc

UhcRandomMapPick PROTO STDCALL rng:DWORD, stream:DWORD, names:DWORD, fits:DWORD, last:DWORD
UhcRandomMapHostLaunch PROTO STDCALL session:DWORD

.data
launchNext dd 00A2AF5Eh    ; mov [esi+0D0h],eax, then the message's constructor

.code

UhcRandomMapPickHook PROC
    TRACE_ONCE "randomMapPick map draw (0x833BA6)"
    mov eax, [esp+0Ch]           ; count - 1
    mov edx, [esp+34h]           ; the mask
    push eax
    push edx
    push edi
    mov eax, [esp+10h]           ; the stream, [esp+4] before the three pushes
    push eax
    push ecx
    call UhcRandomMapPick
    ret 0Ch
UhcRandomMapPickHook ENDP

; In 0xA2AEBF, the host's launch, once every test has passed and before it builds the message with all the settings
; (push 14h / lea ecx,[esp+30h], replaced here). ESI = the session; EAX is stored by the next instruction.
UhcRandomMapHostLaunchHook PROC
    TRACE_ONCE "randomMapPick host launch (0xA2AF58)"
    pushad
    push esi
    call UhcRandomMapHostLaunch
    popad
    push 14h
    lea ecx, [esp+30h]
    jmp launchNext
UhcRandomMapHostLaunchHook ENDP

END
```

## loadingScreenCount

Contract: [loadingScreenCount](../porting-to-another-dll.md#loadingscreencount).

Sites: `LoadingScreenModulo` `0x538A3D` (5 B), `LoadingScreenClampCmp` `0x538A57` (3 B), `LoadingScreenClampMov` `0x648D4C` (5 B).

### src/features/loadingscreens.cpp

```cpp
// loadingScreenCount N: the loading screen picks one of N pictures, loading1024y0 to loading1024y<N-1>
// (stock 3). The pick at 0x538A37 is `rand() % 3` (`mov ecx,3` / `idiv ecx`, imm32 at 0x538A3E), and the
// index is then clamped to 0..2: `cmp esi,2` / `jg` (imm8 at 0x538A59) to the cold block 0x648D4C,
// `mov esi,2` (imm32 at 0x648D4D). The index fills the format string "loading1024y%ld" (0xBE0764).
// Each immediate is rewritten; no hook. The compare's immediate is a signed byte, hence at most 128.
#include <cstdint>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"

namespace uhc {

Outcome ApplyLoadingScreenCount(const Config& config) {
  if (!config.Has("loadingScreenCount")) {
    return Outcome::kNotConfigured;
  }
  const auto value = config.Int("loadingScreenCount");
  constexpr int kMax = 128;
  if (!value || *value < 1 || *value > kMax) {
    Log(L"loadingScreenCount: needs a number from 1 to %d (stock 3)", kMax);
    return Outcome::kFailed;
  }
  if (!VerifyAll("loadingScreenCount",
                 {&sites::kLoadingScreenModulo, &sites::kLoadingScreenClampCmp, &sites::kLoadingScreenClampMov})) {
    return Outcome::kFailed;
  }
  const auto last = static_cast<std::uint8_t>(*value - 1);
  if (!WriteDword(sites::kLoadingScreenModulo.va + 1, static_cast<std::uint32_t>(*value)) ||
      !WriteBytes(sites::kLoadingScreenClampCmp.va + 2, &last, 1) ||
      !WriteDword(sites::kLoadingScreenClampMov.va + 1, last)) {
    return Outcome::kFailed;
  }
  Log(L"loadingScreenCount: loading1024y0 to loading1024y%d (stock 3 pictures)", *value - 1);
  return Outcome::kApplied;
}

}  // namespace uhc
```

## randomCivLobby

Contract: [randomCivLobby](../porting-to-another-dll.md#randomcivlobby).

Sites: `PlayerIconStringDtor` `0x4010CA` (7 B), `RandomCivStringAssign` `0x40196F` (6 B), `PlayerIconStringCtor` `0x401A12` (8 B), `RandomCivGadgetFromHandle` `0x404296` (16 B), `RandomCivGadgetRelease` `0x40431B` (15 B), `RandomCivCivById` `0x405C2E` (19 B), `CivlessGuardRandRange` `0x4228DF` (11 B), `RandomCivDialogFromHandle` `0x449057` (16 B), `RandomCivRandomId` `0x52B4C1` (10 B), `RandomCivRandomFlag` `0x52B528` (6 B), `RandomCivCivIdByName` `0x58E71F` (8 B), `RandomCivStringFromId` `0x58EA52` (14 B), `RandomCivGadgetTexture` `0x593D42` (7 B), `CivlessGuardCallA` `0x7092D9` (8 B), `CivlessGuardCallB` `0x70A638` (8 B), `RandomCivArrayResize` `0x711421` (7 B), `RandomCivPickerCount` `0x711571` (13 B), `RandomCivOkAction` `0x712764` (10 B), `RandomCivPickerLoaded` `0x712F4D` (11 B), `RandomCivPickerQueried` `0x71313C` (21 B), `RandomCivListSelected` `0x8118F1` (6 B), `RandomCivListRefresh` `0x811BF0` (6 B), `RandomCivListSelect` `0x811DFC` (8 B), `RandomCivRecordCopy` `0x8608F4` (7 B), `RandomCivHcSelected` `0x8B9752` (7 B), `CivlessGuardHead` `0x8D53EE` (8 B), `RandomCivBoolSet` `0xA26341` (14 B), `PlayerIconSettingSet` `0xA26361` (11 B), `RandomCivSettingGetInt` `0xA2639F` (20 B), `RandomCivCheckSet` `0xAB7FB6` (14 B), `RandomCivCheckFromHandle` `0xAB8006` (13 B), `RandomCivRowFillSlot` `0xBF5C30` (4 B), `RandomCivRowSelectSlot` `0xBF5C34` (4 B).

### src/features/randomciv.cpp

```cpp
// randomCivLobby: a "Random" civilization in the LAN game setup lobby.
//
// In a LAN lobby a human chooses a home city in the Home Cities dialog (BMPESOHCPickerDlg), and the civ comes from it:
// BMPGameSetupPage::homeCitySelected 0x8B9752 writes the slot's Civ, HCFilename, HCLevel, HomeCityName and
// ExplorerName from the same record, through the lobby's network setters. Stock has a random civ, ID [db+5D74h]
// (1337), with its own "?" portrait and flag, but offers it only to AI slots (the Random Personality).
//
// - The picker: after its loaders (the answer to its home city query, whose epilogue is 0x71314A, and FUN_00712DD4)
//   have read, sorted and selected the profile's home cities, the lobby's
//   picker gets one more record in front, a copy of the first one with the game's own "Random" (string 19269,
//   cStringCPPersonality4, so it reads in the game's language) as its name and civ name, and the level kRandomLevel,
//   the mark the other hooks look for. Its row shows the random civ's flag
//   ([db+5D8Ch]) and "?" as its level (a hook on the picker's row fill, slot 0 of the vtable 0xBF5C30). Only the
//   lobby's picker gets it: its observer is the lobby page (page+5A8h), whose container handle is the picker's.
//   The row is left out when no record has a civ the draw could use.
// - Choosing it: homeCitySelected's head sees the mark and writes the random civ to the slot's Civ (int setter
//   0xA26321, the network path every other pick takes). Every machine, with or without this key, then shows the "?"
//   portrait and flag: the stock slot handlers already do that for the random civ. HCFilename keeps the last real
//   home city, so the lobby's file transfer always has a file.
// - Ready: before a local slot whose Civ is the random civ becomes Ready (its Ready click writes the setting through
//   the lobby's bool setter 0xA26341, hooked at its head), its machine draws a
//   civ among the civs of the player's own home cities that the game lets a human play (flags Visible and bit 2,
//   the test of the stock civ list and of the civ setter 0x8D53EE), one chance per civ, from the lobby's
//   GameRandomSeed (setting 13h, drawn by the host), the slot and the number of draws so far: no clock and no local
//   RNG. It then calls the stock homeCitySelected with the first home city of that civ, so Civ and the home city go
//   out together as a manual pick does. A Random slot never becomes Ready without a real civ.
//
// Nothing reaches the simulation: the game start reads the same settings as after a manual pick.
//
// civlessPlayerGuard: at the game start, the player setup (FUN_0070904B, FUN_0070A488) gives each player its civ
// through FUN_008D53EE, which refuses a civ that does not exist or lacks bit 2 and leaves the player without one; the
// game then falls at 0x7C252C. That happens with a Random Personality AI whose only candidate civs other players
// hold (FUN_008D7F30 returns -1), or a human whose Civ is still the random civ. On those two calls only, the guard
// replaces such a civ with one drawn from the playable civs with the synced RNG (0xC66588, stream 2), the RNG stock
// draws the random AI's civ with. It changes the game start, so every machine of a game needs it.
#include <windows.h>

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"

namespace uhc {
namespace {

struct GameString {
  wchar_t* text = nullptr;
};

using StringCtorFn = GameString*(__thiscall*)(GameString*, const wchar_t*);
using StringFromIdFn = GameString*(__thiscall*)(GameString*, int);
using StringAssignFn = GameString*(__thiscall*)(GameString*, const GameString*);
using StringDtorFn = void(__thiscall*)(GameString*);
using ArrayResizeFn = bool(__thiscall*)(void* array, int count, bool exact);
using RecordCopyFn = void(__thiscall*)(void* dst, const void* src);
using PickerCountFn = void(__thiscall*)(void* picker);
using ListSelectedFn = int(__thiscall*)(void* list);
using ListSelectFn = void(__thiscall*)(void* list, int row);
using ListRefreshFn = void(__thiscall*)(void* list);
using CivIdByNameFn = int(__thiscall*)(void* db, const char* name);
using CivByIdFn = std::uint8_t*(__thiscall*)(void* db, int id);
using GadgetTextureFn = void(__thiscall*)(void* gadget, int texture);
using GadgetSetTextFn = void(__thiscall*)(void* gadget, const GameString* text);
using HandleFn = void*(__cdecl*)(int handle);
using ReleaseFn = void(__cdecl*)(int handle);
using SettingGetIntFn = bool(__thiscall*)(void* lobby, int id, int* out);
using SettingSetIntFn = bool(__thiscall*)(void* lobby, int id, int value);
using SettingGetStringFn = bool(__thiscall*)(void* lobby, int id, GameString* out);
using HcSelectedFn = void(__thiscall*)(void* observer, const void* record);
using RandRangeFn = int(__thiscall*)(void* rng, int stream, int lo, int hi);

const auto kStringCtor = reinterpret_cast<StringCtorFn>(0x00401A12);
const auto kStringFromId = reinterpret_cast<StringFromIdFn>(0x0058EA52);
const auto kStringAssign = reinterpret_cast<StringAssignFn>(0x0040196F);
const auto kStringDtor = reinterpret_cast<StringDtorFn>(0x004010CA);
const auto kArrayResize = reinterpret_cast<ArrayResizeFn>(0x00711421);
const auto kRecordCopy = reinterpret_cast<RecordCopyFn>(0x008608F4);
const auto kPickerCount = reinterpret_cast<PickerCountFn>(0x00711571);
const auto kListSelected = reinterpret_cast<ListSelectedFn>(0x008118F1);
const auto kListSelect = reinterpret_cast<ListSelectFn>(0x00811DFC);
const auto kListRefresh = reinterpret_cast<ListRefreshFn>(0x00811BF0);
const auto kCivIdByName = reinterpret_cast<CivIdByNameFn>(0x0058E71F);
const auto kCivById = reinterpret_cast<CivByIdFn>(0x00405C2E);
const auto kGadgetTexture = reinterpret_cast<GadgetTextureFn>(0x00593D42);
const auto kGadgetFromHandle = reinterpret_cast<HandleFn>(0x00404296);
const auto kDialogFromHandle = reinterpret_cast<HandleFn>(0x00449057);
const auto kRelease = reinterpret_cast<ReleaseFn>(0x0040431B);
const auto kSettingGetInt = reinterpret_cast<SettingGetIntFn>(0x00A2639F);
const auto kSettingSetInt = reinterpret_cast<SettingSetIntFn>(0x00A26321);
const auto kSettingGetString = reinterpret_cast<SettingGetStringFn>(0x00A263C7);
const auto kHcSelected = reinterpret_cast<HcSelectedFn>(0x008B9752);  // our hook passes other records through
const auto kRandRange = reinterpret_cast<RandRangeFn>(0x004228DF);

constexpr std::uint32_t kGame = 0x00C66234;         // [game+140h] = the database
constexpr std::uint32_t kSyncedRng = 0x00C66588;
constexpr std::uint32_t kRowFillSlot = 0x00BF5C30;
constexpr int kRandomNameString = 19269;            // "Random" (cStringCPPersonality4), localised by the game
constexpr int kRandomLevel = -1337;                 // the Random record's level: the mark the hooks test

// BHomeCityInfo, 40h bytes: +4 the home city's name, +18h its civ's name, +24h its level, +3Ch its file.
constexpr int kRecordSize = 0x40;
constexpr int kRecordName = 0x04;
constexpr int kRecordCiv = 0x18;
constexpr int kRecordLevel = 0x24;

// The picker (AHomeCityPicker): +140h its list interface, +200h the container handle, +204h its observer,
// +208h the records (data, count, capacity), +248h its list. Rows i = 0..4: flag gadget +188h+4i, level +1B0h+4i.
// The lobby page: +538h its settings, +544h the local slot, +5A8h the picker's observer, +630h the picker's
// handle, +638h the container handle. Setting IDs: Civ of slot s 56h + 18h*s, GameRandomSeed 13h.

std::uint8_t* Database() {
  const auto game = *reinterpret_cast<std::uint8_t**>(kGame);
  return game == nullptr ? nullptr : *reinterpret_cast<std::uint8_t**>(game + 0x140);
}

int RandomCivId(std::uint8_t* db) { return *reinterpret_cast<int*>(db + 0x5D74); }

bool ReadInt(const void* address, int* out) {
  __try {
    *out = *static_cast<const volatile int*>(address);
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

int GetInt(void* lobby, int id, int fallback) {
  int value = fallback;
  if (!kSettingGetInt(lobby, id, &value)) {
    return fallback;
  }
  return value;
}

bool IsRandomRecord(const std::uint8_t* record) {
  return record != nullptr && *reinterpret_cast<const int*>(record + kRecordLevel) == kRandomLevel;
}

// A civ the game lets a human play: it exists, and has flag bits 0 (Visible) and 2.
bool Playable(std::uint8_t* db, int id) {
  if (id <= 0) {
    return false;
  }
  std::uint8_t* const civ = kCivById(db, id);
  if (civ == nullptr || *reinterpret_cast<std::uint32_t*>(civ + 0x12C) <= 2) {
    return false;
  }
  const std::uint8_t* const bits = *reinterpret_cast<std::uint8_t**>(civ + 0x128);
  return bits != nullptr && (bits[0] & 5) == 5;
}

std::string Narrow(const GameString* s) {
  std::string out;
  if (s->text != nullptr) {
    for (const wchar_t* p = s->text; *p != 0 && out.size() < 255; ++p) {
      out.push_back(*p < 0x80 ? static_cast<char>(*p) : '?');
    }
  }
  return out;
}

std::wstring Wide(const GameString* s) { return s->text == nullptr ? std::wstring() : std::wstring(s->text); }

int RecordCiv(std::uint8_t* db, const std::uint8_t* record) {
  const std::string name = Narrow(reinterpret_cast<const GameString*>(record + kRecordCiv));
  return name.empty() ? -1 : kCivIdByName(db, name.c_str());
}

struct Candidate {
  int civ;
  int record;
};

// The civs of the picker's records a human may play, each once, with its first record (the list's order).
std::vector<Candidate> Pool(std::uint8_t* db, std::uint8_t* records, int count) {
  std::vector<Candidate> pool;
  for (int i = 0; i < count; ++i) {
    const std::uint8_t* const record = records + i * kRecordSize;
    if (IsRandomRecord(record)) {
      continue;
    }
    const int civ = RecordCiv(db, record);
    if (!Playable(db, civ)) {
      continue;
    }
    bool seen = false;
    for (const auto& c : pool) {
      seen = seen || c.civ == civ;
    }
    if (!seen) {
      pool.push_back({civ, i});
    }
  }
  return pool;
}

// The lobby page that owns this picker, or null for any other picker (single player's).
std::uint8_t* LobbyPage(std::uint8_t* picker) {
  const int container = *reinterpret_cast<int*>(picker + 0x200);
  std::uint8_t* const observer = *reinterpret_cast<std::uint8_t**>(picker + 0x204);
  if (container == 0 || observer == nullptr) {
    return nullptr;
  }
  std::uint8_t* const page = observer - 0x5A8;
  int pageContainer = 0;
  if (!ReadInt(page + 0x638, &pageContainer) || pageContainer != container) {
    return nullptr;
  }
  return page;
}

std::uint32_t Mix(std::uint32_t x) {
  x ^= x >> 16;
  x *= 0x7FEB352Du;
  x ^= x >> 15;
  x *= 0x846CA68Bu;
  x ^= x >> 16;
  return x;
}

int g_draws = 0;                   // draws made in this game session, part of the draw's key
std::uint8_t* g_page = nullptr;    // the lobby page last seen by the picker hooks (checked before each use)
bool g_randomRowSelected = false;  // the lobby picker's Random row is its selected row (kept over a reload)
bool g_logPool = false;            // "log": each draw lists its pool

using CheckFromHandleFn = void*(__cdecl*)(int handle);
using CheckSetFn = void(__thiscall*)(void* checkbox, int state);
const auto kCheckFromHandle = reinterpret_cast<CheckFromHandleFn>(0x00AB8006);
const auto kCheckSet = reinterpret_cast<CheckSetFn>(0x00AB7FB6);

// The slot's Ready checkbox back to unchecked, as the slot handler does when it refuses Ready (0x7769F5).
void Uncheck(std::uint8_t* slot) {
  const int handle = *reinterpret_cast<int*>(slot + 0x5C);
  if (void* const box = kCheckFromHandle(handle)) {
    kRelease(handle);
    kCheckSet(box, 0);
  }
}

void SetString(GameString* field, const wchar_t* text) {
  GameString temp;
  kStringCtor(&temp, text);
  kStringAssign(field, &temp);
  kStringDtor(&temp);
}

}  // namespace

extern "C" {

void __stdcall UhcRandomCivPickerLoaded(std::uint8_t* picker) {
  std::uint8_t* const db = Database();
  std::uint8_t* const page = LobbyPage(picker);
  if (db == nullptr || page == nullptr) {
    return;
  }
  g_page = page;
  auto* const array = picker + 0x208;
  auto records = *reinterpret_cast<std::uint8_t**>(array);
  const int count = *reinterpret_cast<int*>(array + 4);
  if (records == nullptr || count < 1 || IsRandomRecord(records)) {
    return;
  }
  if (Pool(db, records, count).empty()) {
    Log(L"randomCivLobby: no home city of a civ the draw can use; the Random row is left out");
    return;
  }
  void* const list = *reinterpret_cast<void**>(picker + 0x248);
  const int selected = list != nullptr ? kListSelected(list) : -1;
  if (!kArrayResize(array, count + 1, false)) {
    return;
  }
  records = *reinterpret_cast<std::uint8_t**>(array);
  // The new last element is a constructed record; move it to the front (the game's own resize moves records as
  // raw bytes too), then make it a copy of the first real one with the Random name, civ name and level.
  std::uint8_t spare[kRecordSize];
  std::memcpy(spare, records + count * kRecordSize, kRecordSize);
  std::memmove(records + kRecordSize, records, count * kRecordSize);
  std::memcpy(records, spare, kRecordSize);
  kRecordCopy(records, records + kRecordSize);
  // The name and the civ name (the tooltip's civilization line) are the game's own "Random", string 19269, so
  // they read in the game's language; no civ has that name, so no lookup by name finds one.
  GameString name;
  kStringFromId(&name, kRandomNameString);
  kStringAssign(reinterpret_cast<GameString*>(records + kRecordName), &name);
  kStringAssign(reinterpret_cast<GameString*>(records + kRecordCiv), &name);
  kStringDtor(&name);
  *reinterpret_cast<int*>(records + kRecordLevel) = kRandomLevel;
  kPickerCount(picker);
  // Keep the selection on the same home city, or on Random when the slot's civ is the random civ.
  // A reload (the answer to the picker's query can arrive after the player clicked a row) keeps Random selected.
  int row = g_randomRowSelected ? 0 : (selected >= 0 ? selected + 1 : -1);
  void* const settings = *reinterpret_cast<void**>(page + 0x538);
  const int slot = *reinterpret_cast<int*>(page + 0x544);
  if (settings != nullptr && slot >= 0 && slot < 8 && GetInt(settings, 0x56 + 0x18 * slot, -1) == RandomCivId(db)) {
    row = 0;
  }
  if (list != nullptr && row >= 0) {
    kListSelect(list, row);
    kListRefresh(list);
  }
}

void __stdcall UhcRandomCivRowsFilled(std::uint8_t* listIface, int top) {
  std::uint8_t* const picker = listIface - 0x140;
  std::uint8_t* const records = *reinterpret_cast<std::uint8_t**>(picker + 0x208);
  const int count = *reinterpret_cast<int*>(picker + 0x20C);
  std::uint8_t* const db = Database();
  if (db == nullptr || records == nullptr || count < 1 || !IsRandomRecord(records) || top > 0 || top < -4) {
    return;
  }
  const int row = -top;  // the row that shows record 0
  const int flagHandle = *reinterpret_cast<int*>(picker + 0x188 + 4 * row);
  if (void* const flag = kGadgetFromHandle(flagHandle)) {
    kRelease(flagHandle);
    kGadgetTexture(flag, *reinterpret_cast<int*>(db + 0x5D8C));
  }
  // The row's tooltip (the row button's text +68h) shows the level; the mark is not one, so it reads "?".
  const int rowHandle = *reinterpret_cast<int*>(picker + 0x174 + 4 * row);
  if (auto* const button = static_cast<std::uint8_t*>(kGadgetFromHandle(rowHandle))) {
    kRelease(rowHandle);
    auto* const tip = reinterpret_cast<GameString*>(button + 0x68);
    std::wstring text = Wide(tip);
    const std::wstring mark = std::to_wstring(kRandomLevel);
    const std::size_t at = text.find(mark);
    if (at != std::wstring::npos) {
      text.replace(at, mark.size(), L"?");
      SetString(tip, text.c_str());
    }
  }
  const int levelHandle = *reinterpret_cast<int*>(picker + 0x1B0 + 4 * row);
  if (void* const level = kGadgetFromHandle(levelHandle)) {
    kRelease(levelHandle);
    GameString text;
    kStringCtor(&text, L"?");
    const auto setText = (*reinterpret_cast<GadgetSetTextFn**>(level))[0x80 / 4];
    setText(level, &text);
    kStringDtor(&text);
  }
}

void __stdcall UhcRandomCivRowSelected(std::uint8_t* listIface) {
  std::uint8_t* const picker = listIface - 0x140;
  std::uint8_t* const records = *reinterpret_cast<std::uint8_t**>(picker + 0x208);
  void* const list = *reinterpret_cast<void**>(picker + 0x248);
  if (LobbyPage(picker) == nullptr || records == nullptr || *reinterpret_cast<int*>(picker + 0x20C) < 1 ||
      list == nullptr) {
    return;
  }
  g_randomRowSelected = IsRandomRecord(records) && kListSelected(list) == 0;
}

// The picker's OK action 0x712764 (a double click on a row, Enter): in a LAN lobby it loads the chosen home city's
// file before it passes it on. The Random row has no file of its own, so it goes to the observer at once, as the
// Submit button does (0x7126F5: observer slot 0, then the dialog hides through its vtable +58h).
int __stdcall UhcRandomCivOkAction(std::uint8_t* picker) {
  void* const list = *reinterpret_cast<void**>(picker + 0x248);
  std::uint8_t* const records = *reinterpret_cast<std::uint8_t**>(picker + 0x208);
  std::uint8_t* const observer = *reinterpret_cast<std::uint8_t**>(picker + 0x204);
  if (list == nullptr || records == nullptr || observer == nullptr || kListSelected(list) != 0 ||
      !IsRandomRecord(records)) {
    return 0;
  }
  using ObserverPickFn = void(__thiscall*)(void* observer, const void* record);
  using HideFn = void(__thiscall*)(void* gadget, int);
  (*reinterpret_cast<ObserverPickFn**>(observer))[0](observer, records);
  (*reinterpret_cast<HideFn**>(picker))[0x58 / 4](picker, 0);
  return 1;
}

int __stdcall UhcRandomCivHcSelected(std::uint8_t* observer, const std::uint8_t* record) {
  if (!IsRandomRecord(record)) {
    return 0;
  }
  std::uint8_t* const db = Database();
  std::uint8_t* const page = observer - 0x5A8;
  g_page = page;
  void* const settings = *reinterpret_cast<void**>(page + 0x538);
  const int slot = *reinterpret_cast<int*>(page + 0x544);
  if (db != nullptr && settings != nullptr && slot >= 0 && slot < 8) {
    const int id = 0x56 + 0x18 * slot;
    if (GetInt(settings, id, -1) != RandomCivId(db)) {
      kSettingSetInt(settings, id, RandomCivId(db));
      kSettingSetInt(settings, 0x63 + 0x18 * slot, 0);  // HCLevel: 0, as stock shows for a random AI
      Log(L"randomCivLobby: player %d chose Random", slot + 1);
    }
  }
  return 1;
}

}  // extern "C"
namespace {

bool DrawForSlot(std::uint8_t* page, void* settings, int index) {
  std::uint8_t* const db = Database();
  const int handle = *reinterpret_cast<int*>(page + 0x630);
  auto* const picker = static_cast<std::uint8_t*>(kDialogFromHandle(handle));
  if (picker == nullptr) {
    Log(L"randomCivLobby: player %d is Random, but the home city picker is gone; not Ready", index + 1);
    return false;
  }
  kRelease(handle);
  std::uint8_t* const records = *reinterpret_cast<std::uint8_t**>(picker + 0x208);
  const int count = *reinterpret_cast<int*>(picker + 0x20C);
  const std::vector<Candidate> pool = Pool(db, records, count);
  if (pool.empty()) {
    Log(L"randomCivLobby: player %d is Random, but none of its home cities has a civ to draw; not Ready", index + 1);
    return false;
  }
  if (g_logPool) {
    std::wstring names;
    for (const auto& c : pool) {
      const std::uint8_t* const civ = kCivById(db, c.civ);
      const char* const n = civ != nullptr ? *reinterpret_cast<const char* const*>(civ + 4) : nullptr;
      names += names.empty() ? L"" : L", ";
      for (const char* q = n != nullptr ? n : "?"; *q != 0; ++q) {
        names.push_back(static_cast<wchar_t>(static_cast<unsigned char>(*q)));
      }
    }
    Log(L"randomCivLobby: player %d's pool (%d civs of %d home cities): %ls", index + 1, static_cast<int>(pool.size()),
        count - 1, names.c_str());
  }
  const std::uint32_t seed = static_cast<std::uint32_t>(GetInt(settings, 0x13, 0));
  const std::uint32_t key = Mix(seed ^ Mix(0x9E3779B9u * static_cast<std::uint32_t>(index + 1) +
                                           0x85EBCA6Bu * static_cast<std::uint32_t>(g_draws)));
  const int pick = static_cast<int>(key % pool.size());
  ++g_draws;
  const std::uint8_t* const record = records + pool[pick].record * kRecordSize;
  const std::uint8_t* const civ = kCivById(db, pool[pick].civ);
  const char* const civName = civ != nullptr ? *reinterpret_cast<const char* const*>(civ + 4) : "?";
  Log(L"randomCivLobby: player %d drew %hs (%d of %d civs, seed %u, draw %d), home city \"%ls\"", index + 1,
      civName != nullptr ? civName : "?", pick + 1, static_cast<int>(pool.size()), seed, g_draws,
      Wide(reinterpret_cast<const GameString*>(record + kRecordName)).c_str());
  kHcSelected(page + 0x5A8, record);
  const int civNow = GetInt(settings, 0x56 + 0x18 * index, -1);
  if (civNow == RandomCivId(db)) {
    Log(L"randomCivLobby: player %d's civ did not change; not Ready", index + 1);
    return false;
  }
  GameString file;
  std::wstring fileName;
  if (kSettingGetString(settings, 0x64 + 0x18 * index, &file) && file.text != nullptr) {
    fileName = file.text;
  }
  kStringDtor(&file);
  Log(L"randomCivLobby: player %d's slot now has civ %d and home city file \"%ls\"", index + 1, civNow,
      fileName.c_str());
  return true;
}

}  // namespace

extern "C" {

int __stdcall UhcRandomCivBeforeBool(void* settings, int id, int value) {
  const int field = id - 0x61;  // Ready of slot s is 61h + 18h*s
  if ((value & 0xFF) == 0 || field < 0 || field % 0x18 != 0 || field / 0x18 >= 8 || g_page == nullptr) {
    return 1;
  }
  const int index = field / 0x18;
  std::uint8_t* const page = g_page;
  int pageSettings = 0;
  int localSlot = -1;
  if (!ReadInt(page + 0x538, &pageSettings) || !ReadInt(page + 0x544, &localSlot) ||
      pageSettings != static_cast<int>(reinterpret_cast<std::uintptr_t>(settings)) || localSlot != index) {
    return 1;  // not the lobby page we know, or not the local player's slot
  }
  std::uint8_t* const db = Database();
  if (db == nullptr || GetInt(settings, 0x56 + 0x18 * index, -1) != RandomCivId(db)) {
    return 1;
  }
  if (!DrawForSlot(page, settings, index)) {
    Uncheck(page + 0x154 + 0x7C * index);
    return 0;
  }
  return 1;
}

void __stdcall UhcCivlessGuard(std::uint8_t* player, int* civArg) {
  std::uint8_t* const db = Database();
  if (db == nullptr) {
    return;
  }
  if (Playable(db, *civArg)) {
    const char* const name = *reinterpret_cast<const char* const*>(kCivById(db, *civArg) + 4);
    Log(L"civlessPlayerGuard: player %d starts as %hs", *reinterpret_cast<int*>(player), name != nullptr ? name : "?");
    return;
  }
  std::vector<int> pool;
  const int civs = *reinterpret_cast<int*>(db + 0x28);
  for (int id = 1; id < civs; ++id) {
    if (Playable(db, id)) {
      pool.push_back(id);
    }
  }
  if (pool.empty()) {
    return;
  }
  const int pick = kRandRange(reinterpret_cast<void*>(kSyncedRng), 2, 0, static_cast<int>(pool.size()) - 1);
  if (pick < 0 || pick >= static_cast<int>(pool.size())) {
    return;
  }
  const int was = *civArg;
  *civArg = pool[pick];
  const char* const name = *reinterpret_cast<const char* const*>(kCivById(db, pool[pick]) + 4);
  Log(L"civlessPlayerGuard: player %d had civ %d, which no player can have; it gets %hs (%d of %d, synced RNG)",
      *reinterpret_cast<int*>(player), was, name != nullptr ? name : "?", pick + 1, static_cast<int>(pool.size()));
}

void UhcRandomCivHcSelectedHook();
void UhcRandomCivBoolSetHook();
void UhcRandomCivPickerLoadedHook();
void UhcRandomCivPickerQueriedHook();
void UhcRandomCivOkActionHook();
void UhcRandomCivRowFillHook();
void UhcRandomCivRowSelectHook();
void UhcCivlessGuardHook();

}  // extern "C"

Outcome ApplyRandomCivLobby(const Config& config) {
  const auto* args = config.First("randomCivLobby");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  if (args->size() > 1 || (args->size() == 1 && _stricmp((*args)[0].c_str(), "log") != 0)) {
    Log(L"randomCivLobby: takes no argument but \"log\"");
    return Outcome::kFailed;
  }
  g_logPool = args->size() == 1;
  if (!VerifyAll("randomCivLobby",
                 {&sites::kRandomCivHcSelected, &sites::kRandomCivBoolSet, &sites::kRandomCivCheckFromHandle, &sites::kRandomCivCheckSet, &sites::kRandomCivPickerLoaded,
                  &sites::kRandomCivPickerQueried, &sites::kRandomCivOkAction,
                  &sites::kRandomCivRowFillSlot, &sites::kRandomCivRowSelectSlot, &sites::kRandomCivArrayResize, &sites::kRandomCivRecordCopy,
                  &sites::kRandomCivPickerCount, &sites::kRandomCivListSelected, &sites::kRandomCivListSelect,
                  &sites::kRandomCivListRefresh, &sites::kRandomCivStringFromId, &sites::kRandomCivStringAssign,
                  &sites::kRandomCivCivIdByName, &sites::kRandomCivCivById, &sites::kRandomCivGadgetTexture,
                  &sites::kRandomCivGadgetFromHandle, &sites::kRandomCivDialogFromHandle,
                  &sites::kRandomCivGadgetRelease, &sites::kRandomCivSettingGetInt, &sites::kRandomCivRandomId,
                  &sites::kRandomCivRandomFlag, &sites::kPlayerIconSettingSet, &sites::kPlayerIconStringCtor,
                  &sites::kPlayerIconStringDtor})) {
    return Outcome::kFailed;
  }
  if (!WriteJmp(sites::kRandomCivHcSelected.va, reinterpret_cast<const void*>(&UhcRandomCivHcSelectedHook), 7) ||
      !WriteJmp(sites::kRandomCivBoolSet.va, reinterpret_cast<const void*>(&UhcRandomCivBoolSetHook), 7) ||
      !WriteJmp(sites::kRandomCivPickerLoaded.va, reinterpret_cast<const void*>(&UhcRandomCivPickerLoadedHook),
                7) ||
      !WriteJmp(sites::kRandomCivPickerQueried.va + 0x0E, reinterpret_cast<const void*>(&UhcRandomCivPickerQueriedHook), 7) ||
      !WriteJmp(sites::kRandomCivOkAction.va, reinterpret_cast<const void*>(&UhcRandomCivOkActionHook), 6) ||
      !WriteDword(kRowFillSlot, reinterpret_cast<std::uint32_t>(&UhcRandomCivRowFillHook)) ||
      !WriteDword(kRowFillSlot + 4, reinterpret_cast<std::uint32_t>(&UhcRandomCivRowSelectHook))) {
    return Outcome::kFailed;
  }
  Log(L"randomCivLobby: the LAN lobby's Home Cities dialog offers Random; the civ is drawn when the player is Ready "
      L"and goes out as a normal home city pick");
  return Outcome::kApplied;
}

Outcome ApplyCivlessPlayerGuard(const Config& config) {
  const auto* args = config.First("civlessPlayerGuard");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  if (!args->empty()) {
    Log(L"civlessPlayerGuard: takes no arguments");
    return Outcome::kFailed;
  }
  if (!VerifyAll("civlessPlayerGuard", {&sites::kCivlessGuardHead, &sites::kCivlessGuardCallA,
                                        &sites::kCivlessGuardCallB, &sites::kCivlessGuardRandRange,
                                        &sites::kRandomCivCivById})) {
    return Outcome::kFailed;
  }
  if (!WriteJmp(sites::kCivlessGuardHead.va, reinterpret_cast<const void*>(&UhcCivlessGuardHook), 8)) {
    return Outcome::kFailed;
  }
  Log(L"civlessPlayerGuard: at the game start, a player whose civ cannot be set gets one from the synced RNG "
      L"(every machine of the game needs this key)");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/randomciv_hooks.asm

```asm
; randomCivLobby and civlessPlayerGuard (src/features/randomciv.cpp). Nothing is relocated: each head hook runs the
; bytes it replaced itself and leaves through an explicit jmp to the verified continuation.
.686
.model flat, c
option casemap :none

include common.inc

UhcRandomCivHcSelected PROTO STDCALL observer:DWORD, hcRecord:DWORD
UhcRandomCivBeforeBool PROTO STDCALL settings:DWORD, id:DWORD, value:DWORD
UhcRandomCivPickerLoaded PROTO STDCALL picker:DWORD
UhcRandomCivOkAction PROTO STDCALL picker:DWORD
UhcRandomCivRowsFilled PROTO STDCALL listIface:DWORD, top:DWORD
UhcRandomCivRowSelected PROTO STDCALL listIface:DWORD
UhcCivlessGuard PROTO STDCALL player:DWORD, civArg:DWORD

.data
hcSelectedBody  dd 008B9759h    ; homeCitySelected after push ebp / push esi / mov esi,ecx / or ebp,-1
boolSetBody     dd 00A26348h    ; the bool setter after mov ecx,[ecx+8] / test ecx,ecx / je
boolSetNone     dd 00A2635Ch    ; its je target: xor al,al / ret 8
pickerNotify    dd 00712F54h    ; the loader's notify block (lea ecx,[esp+10h])
pickerNoNotify  dd 00712FB8h    ; the loader's je target, no notify
okActionBody    dd 0071276Ah    ; the OK action after sub esp,48h / push esi / mov esi,ecx
rowFillStock    dd 007117BFh    ; the picker's row fill, slot 0 of the vtable 0xBF5C30
rowSelectStock  dd 00711C06h    ; its selection change, slot 1
guardBody       dd 008D53F6h    ; the civ setter after sub esp,0Ch / mov eax,[0C66234h]

.code

; BMPGameSetupPage::homeCitySelected 0x8B9752, thiscall(ECX = page+5A8h, [esp+4] = the home city record), ret 4.
; The Random row's record is handled by the helper (it writes the random civ to the slot) and never reaches the
; stock body; any other record runs the stock function unchanged. EDX is not an argument here.
UhcRandomCivHcSelectedHook PROC
    TRACE_ONCE "randomCivLobby home city picked (0x8B9752)"
    push ecx
    push dword ptr [esp + 8]    ; the record
    push ecx
    call UhcRandomCivHcSelected
    pop ecx
    test eax, eax
    jnz handled
    push ebp                    ; the replaced head
    push esi
    mov esi, ecx
    or ebp, -1
    jmp hcSelectedBody
handled:
    ret 4
UhcRandomCivHcSelectedHook ENDP

; The lobby's network bool setter 0xA26341, bool thiscall(ECX = the lobby settings, [esp+4] = id, [esp+8] = value),
; ret 8; the slot's Ready click writes Ready through it (0x776A8F). Before the local Random slot becomes Ready, the
; helper draws its civ and picks the player's home city of it; it returns 0 to refuse (nothing is written).
UhcRandomCivBoolSetHook PROC
    TRACE_ONCE "randomCivLobby bool setting (0xA26341)"
    push ecx
    push dword ptr [esp + 0Ch]  ; value
    push dword ptr [esp + 0Ch]  ; id
    push ecx
    call UhcRandomCivBeforeBool
    pop ecx
    test eax, eax
    jz refuse
    mov ecx, [ecx + 8]          ; the replaced head
    test ecx, ecx
    je noSession
    jmp boolSetBody
noSession:
    jmp boolSetNone
refuse:
    xor al, al
    ret 8
UhcRandomCivBoolSetHook ENDP

; In the home city picker's loader FUN_00712DD4 at 0x712F4D, EBP = the picker, after the records are sorted, counted
; and one is selected. The helper adds the Random row to the lobby's picker; then the replaced
; cmp byte [esp+60h],0 / je runs on the stack the loader left (the helper keeps every register).
UhcRandomCivPickerLoadedHook PROC
    TRACE_ONCE "randomCivLobby picker loaded (0x712F4D)"
    pushfd
    pushad
    push ebp
    call UhcRandomCivPickerLoaded
    popad
    popfd
    cmp byte ptr [esp + 60h], 0
    je noNotify
    jmp pickerNotify
noNotify:
    jmp pickerNoNotify
UhcRandomCivPickerLoadedHook ENDP

; The epilogue of the picker's other loader (the answer to its home city query) at 0x71314A, ESI = the picker: the
; helper adds the Random row, then the replaced pop edi / pop esi / pop ebp / pop ecx / ret 0Ch runs here.
UhcRandomCivPickerQueriedHook PROC
    TRACE_ONCE "randomCivLobby picker query answered (0x71314A)"
    pushad
    push esi
    call UhcRandomCivPickerLoaded
    popad
    pop edi
    pop esi
    pop ebp
    pop ecx
    ret 0Ch
UhcRandomCivPickerQueriedHook ENDP

; The picker's OK action 0x712764, thiscall(ECX = picker), plain ret (a double click on a row, Enter). With the Random
; row selected the helper hands it to the lobby and hides the dialog, and the action returns; else the replaced head
; runs and the stock action goes on.
UhcRandomCivOkActionHook PROC
    TRACE_ONCE "randomCivLobby picker OK action (0x712764)"
    push ecx
    push ecx
    call UhcRandomCivOkAction
    pop ecx
    test eax, eax
    jnz handled
    sub esp, 48h                ; the replaced head
    push esi
    mov esi, ecx
    jmp okActionBody
handled:
    ret
UhcRandomCivOkActionHook ENDP

; Slot 0 of the picker's list interface (vtable 0xBF5C30), thiscall(ECX = picker+140h, a, b, top row), ret 0Ch:
; the stock row fill runs, then the helper puts the random flag and "?" on the Random row when it is visible.
UhcRandomCivRowFillHook PROC
    TRACE_ONCE "randomCivLobby picker rows (vtable 0xBF5C30)"
    push ecx
    push dword ptr [esp + 10h]  ; top row
    push dword ptr [esp + 10h]  ; b
    push dword ptr [esp + 10h]  ; a
    call rowFillStock           ; ECX = the interface; its ret 0Ch pops the copies
    pop ecx
    push eax                    ; whatever the stock fill left in EAX goes back to the caller
    push dword ptr [esp + 10h]  ; top row
    push ecx
    call UhcRandomCivRowsFilled
    pop eax
    ret 0Ch
UhcRandomCivRowFillHook ENDP

; Slot 1 of the picker's list interface (vtable 0xBF5C34), thiscall(ECX = picker+140h, a, b), ret 8, run when the
; selection changes: the stock highlight runs, then the helper notes whether the Random row is the one selected.
UhcRandomCivRowSelectHook PROC
    TRACE_ONCE "randomCivLobby picker selection (vtable 0xBF5C34)"
    push ecx
    push dword ptr [esp + 0Ch]  ; b
    push dword ptr [esp + 0Ch]  ; a
    call rowSelectStock         ; ECX = the interface; its ret 8 pops the copies
    pop ecx
    push eax
    push ecx
    call UhcRandomCivRowSelected
    pop eax
    ret 8
UhcRandomCivRowSelectHook ENDP

; The player civ setter FUN_008D53EE, bool thiscall(ECX = player, [esp+4] = civ), ret 4. Only when it is called by the
; game start's player setup (return address 0x7092E1 or 0x70A640) the helper may replace an invalid civ in the
; argument slot; then the replaced head runs and the stock body goes on.
UhcCivlessGuardHook PROC
    TRACE_ONCE "civlessPlayerGuard civ setter (0x8D53EE)"
    mov eax, [esp]
    cmp eax, 007092E1h
    je check
    cmp eax, 0070A640h
    jne resume
check:
    push ecx
    lea eax, [esp + 8]          ; the civ argument
    push eax
    push ecx
    call UhcCivlessGuard
    pop ecx
resume:
    sub esp, 0Ch                ; the replaced head
    mov eax, dword ptr ds:[00C66234h]
    jmp guardBody
UhcCivlessGuardHook ENDP

END
```

## lobbyDecks

Contract: [lobbyDecks](../porting-to-another-dll.md#lobbydecks).

Sites: `PlayerIconStringDtor` `0x4010CA` (7 B), `LobbyDecksAlloc` `0x401398` (8 B), `PlayerIconStringCtor` `0x401A12` (8 B), `RandomCivGadgetRelease` `0x40431B` (15 B), `LobbyDecksModeHc` `0x40750F` (61 B), `RandomCivDialogFromHandle` `0x449057` (16 B), `RandomCivRandomId` `0x52B4C1` (10 B), `LobbyDecksSetZ` `0x593954` (15 B), `LobbyDecksHcCtor` `0x632E10` (3 B), `LobbyDecksSlotRefresh` `0x77539F` (7 B), `LobbyDecksModeOpen` `0x778F62` (80 B), `LobbyDecksHcLoad` `0x778FDC` (25 B), `LobbyDecksHcLoadCall` `0x779038` (42 B), `LobbyDecksLayout` `0x867525` (8 B), `LobbyDecksSetHomeCity` `0x867F80` (15 B), `LobbyDecksSnapshot` `0x8681E2` (15 B), `LobbyDecksUiFactory` `0x86834C` (28 B), `LobbyDecksPageMessage` `0x8B9846` (7 B), `RandomCivSettingGetInt` `0xA2639F` (20 B), `LobbyDecksSettingGetBool` `0xA263B3` (15 B), `PlayerIconSettingGet` `0xA263C7` (15 B), `LobbyDecksGadgetEnable` `0xAB5B91` (13 B).

### src/features/lobbydecks.cpp

```cpp
// lobbyDecks: build and change the decks of the chosen home city in the LAN game setup lobby.
//
// Stock offers the deck builder only on the home city screens (the ESO page AMPHCPage, the skirmish home city
// screen): a player who wants another deck must leave the lobby. This key opens the same deck builder over the lobby,
// for the home city the local player chose, from a "Decks" button in the player's own slot.
//
// - The buttons: a pack adds one hidden button per slot to the lobby's layout, mpsetup-player<N>-Decks. At each slot
//   refresh (0x77539F, run when a slot's settings change) the local player's slot shows its button, enabled while
//   the player is not Ready (setting 61h + 18h*slot); the other slots hide theirs.
// - The click: the lobby page's message handler (0x8B9846) gets the click (type 2) on the button. The helper loads
//   the slot's home city file (the setting HCFilename, 64h + 18h*slot) as AMPHCPage's loadHomeCity 0x778FB8 does: a
//   new BHomeCity with the slot's civ (56h + 18h*slot), the load 0x62D844 from the home city directory and its
//   finish 0x633C91. It makes a HomeCityUI (the factory 0x86834C) on the lobby page, gives it the home city
//   (setHomeCity 0x867F80) and opens it in the deck builder's mode (2) as AMPHCPage's 0x778F62 does: the snapshot
//   0x8681E2 for Cancel, the mode [ui+1B4h], the show (vtable +54h). Its z (kUiZ) puts it above the lobby's
//   gadgets, and the lobby's own panel is hidden while it is open, so the lobby (Ready among it) takes no click.
// - The deck builder finds its home city through FUN_0040319F, the home city of the top mode (0x40750F), which is 0
//   for the lobby's mode (type 5). While the builder is open the hook at the last case of 0x40750F returns this home
//   city for a type 5 mode.
// - OK saves the file to disk (0x868860 -> 0x868559 -> BHomeCity::save 0x859B8E: outside ESO the save is local and
//   at once), Cancel puts the decks back from the snapshot; both set the mode back to 0 and lay out the panels
//   (0x867525), where the helper hides the HomeCityUI. The game start reads the player's home city file again
//   (FUN_0070904B), and the lobby sends that file to the other machines then, so the new decks are the ones played.
//
// Nothing reaches the simulation but the decks of the home city file, which the player could change on the home
// city screen anyway.
#include <windows.h>

#include <cstdint>
#include <string>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../uigadgets.h"

namespace uhc {
namespace {

struct GameString {
  wchar_t* text = nullptr;
};

using StringCtorFn = GameString*(__thiscall*)(GameString*, const wchar_t*);
using StringDtorFn = void(__thiscall*)(GameString*);
using SettingGetIntFn = bool(__thiscall*)(void* settings, int id, int* out);
using SettingGetBoolFn = bool(__thiscall*)(void* settings, int id, bool* out);
using SettingGetStringFn = bool(__thiscall*)(void* settings, int id, GameString* out);
using AllocFn = void*(__cdecl*)(std::uint32_t size);
using HcCtorFn = void*(__thiscall*)(void* hc);
using HcLoadFn = bool(__thiscall*)(void* hc, int directory, const GameString* file);
using HcFinishFn = bool(__thiscall*)(void* hc, int flag);
using HcDeleteFn = void(__thiscall*)(void* hc, int flags);
using UiFactoryFn = int*(__cdecl*)(int* out, const char* name, int parent, const char* file, int line);
using HandleFn = void*(__cdecl*)(int handle);
using ReleaseFn = void(__cdecl*)(int handle);
using SetHomeCityFn = void(__thiscall*)(void* ui, void* hc);
using UiMethodFn = void(__thiscall*)(void* ui);
using EnableFn = void(__thiscall*)(void* gadget, bool enabled);
using SetZFn = void(__thiscall*)(void* gadget, int z);

const auto kStringCtor = reinterpret_cast<StringCtorFn>(0x00401A12);
const auto kStringDtor = reinterpret_cast<StringDtorFn>(0x004010CA);
const auto kSettingGetInt = reinterpret_cast<SettingGetIntFn>(0x00A2639F);
const auto kSettingGetBool = reinterpret_cast<SettingGetBoolFn>(0x00A263B3);
const auto kSettingGetString = reinterpret_cast<SettingGetStringFn>(0x00A263C7);
const auto kAlloc = reinterpret_cast<AllocFn>(0x00401398);
const auto kHcCtor = reinterpret_cast<HcCtorFn>(0x00632E10);
const auto kHcLoad = reinterpret_cast<HcLoadFn>(0x0062D844);
const auto kHcFinish = reinterpret_cast<HcFinishFn>(0x00633C91);
const auto kUiFactory = reinterpret_cast<UiFactoryFn>(0x0086834C);
const auto kDialogFromHandle = reinterpret_cast<HandleFn>(0x00449057);
const auto kRelease = reinterpret_cast<ReleaseFn>(0x0040431B);
const auto kSetHomeCity = reinterpret_cast<SetHomeCityFn>(0x00867F80);
const auto kSnapshot = reinterpret_cast<UiMethodFn>(0x008681E2);
const auto kEnable = reinterpret_cast<EnableFn>(0x00AB5B91);
const auto kSetZ = reinterpret_cast<SetZFn>(0x00593954);

constexpr std::uint32_t kGame = 0x00C66234;        // [game+140h] the database, [db+5D74h] the random civ
constexpr std::uint32_t kCivContext = 0x00C66240;  // [[+0C1A0h]+28h] the civ a home city loads with
constexpr std::uint32_t kHcDirectory = 0x00D6FD50;

constexpr int kSlots = 8;
constexpr int kModeLobby = 5;         // the LAN game setup's mode type [mode+0Ch]
constexpr int kOwnerSkirmish = 2;     // [ui+1B0h] as the skirmish home city screen sets it: no ESO
constexpr int kModeDeckBuilder = 2;   // [ui+1B4h]
// The HomeCityUI's z among the lobby page's gadgets ([gadget+60h], set by 0x593954). Its init puts its panels at
// z - 1 and z - 2, so it must come before the first setHomeCity: above the lobby's slots and settings (11) and its
// home city picker (25), under its launch countdown (51).
constexpr int kUiZ = 40;

// The lobby page: +0Ch its gadget, +538h the settings, +544h the local slot, slots at +154h + 7Ch*i.
// A slot: +0Ch the settings, +18h its index. Settings of slot s: Civ 56h, Ready 61h, HCFilename 64h (+ 18h*s).
template <typename T>
T& At(void* base, std::uint32_t offset) {
  return *reinterpret_cast<T*>(static_cast<std::uint8_t*>(base) + offset);
}

bool ReadInt(const void* address, int* out) {
  __try {
    *out = *static_cast<const volatile int*>(address);
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

std::uint8_t* g_page = nullptr;  // the lobby page last seen by the message hook
int g_buttons[kSlots] = {};      // the Decks buttons' handles (0: not looked up, or none)
bool g_noButtons = false;        // logged once: the layout has no Decks button
int g_uiHandle = 0;              // the lobby's HomeCityUI
std::uint8_t* g_uiPage = nullptr;
void* g_hc = nullptr;            // the home city the deck builder edits (kept until the next one)
bool g_open = false;             // the deck builder is open over the lobby
bool g_closing = false;          // closed: g_open ends at the page's next message
int g_panelHidden = 0;           // the lobby's own panel, hidden while the builder is open

// The lobby layout's panel with the slots, the chat, the settings and Leave Game. The deck builder's top bar lets it
// show through (and take clicks there), so it is hidden while the builder is open and shown again when it closes.
// A layout without it keeps the lobby visible behind the builder.
constexpr const char* kLobbyPanel = "mpsetup-page-gamesetup";

void* Settings(std::uint8_t* page) {
  int value = 0;
  return ReadInt(page + 0x538, &value) ? reinterpret_cast<void*>(value) : nullptr;
}

int LocalSlot(std::uint8_t* page) {
  int value = -1;
  return ReadInt(page + 0x544, &value) ? value : -1;
}

bool Ready(void* settings, int slot) {
  bool ready = false;
  return kSettingGetBool(settings, 0x61 + 0x18 * slot, &ready) && ready;
}

int Button(int slot) {
  if (slot < 0 || slot >= kSlots) {
    return 0;
  }
  if (g_buttons[slot] == 0 || ui::Gadget(g_buttons[slot], ui::kAnyGadget) == nullptr) {
    char name[40];
    wsprintfA(name, "mpsetup-player%d-Decks", slot + 1);
    g_buttons[slot] = ui::FindAnywhere(name);
    if (g_buttons[slot] == 0 && !g_noButtons) {
      g_noButtons = true;
      Log(L"lobbyDecks: the lobby's layout has no %hs button (the pack lobby-decks adds them); nothing shown", name);
    }
  }
  return g_buttons[slot];
}

void* UiObject() {
  if (g_uiHandle == 0) {
    return nullptr;
  }
  void* const ui = kDialogFromHandle(g_uiHandle);
  if (ui != nullptr) {
    kRelease(g_uiHandle);
  }
  return ui;
}

std::wstring SettingString(void* settings, int id) {
  GameString text;
  std::wstring out;
  if (kSettingGetString(settings, id, &text) && text.text != nullptr) {
    out = text.text;
  }
  kStringDtor(&text);
  return out;
}

int SettingInt(void* settings, int id) {
  int value = -1;
  return kSettingGetInt(settings, id, &value) ? value : -1;
}

void* LoadHomeCity(int civ, const std::wstring& file) {
  int* const context = reinterpret_cast<int*>(At<std::uint8_t*>(*reinterpret_cast<void**>(kCivContext), 0xC1A0) + 0x28);
  *context = civ;
  void* hc = kAlloc(0x594);
  if (hc != nullptr) {
    hc = kHcCtor(hc);
  }
  bool loaded = false;
  if (hc != nullptr) {
    At<int>(hc, 0x4C8) = civ;
    GameString name;
    kStringCtor(&name, file.c_str());
    loaded = kHcLoad(hc, *reinterpret_cast<int*>(kHcDirectory), &name) && kHcFinish(hc, 1);
    kStringDtor(&name);
  }
  *context = -1;
  if (hc != nullptr && !loaded) {
    (*reinterpret_cast<HcDeleteFn**>(hc))[0](hc, 1);
    hc = nullptr;
  }
  return hc;
}

void Open(std::uint8_t* page) {
  void* const settings = Settings(page);
  const int slot = LocalSlot(page);
  std::uint8_t* const game = *reinterpret_cast<std::uint8_t**>(kGame);
  std::uint8_t* const db = game != nullptr ? At<std::uint8_t*>(game, 0x140) : nullptr;
  if (settings == nullptr || slot < 0 || slot >= kSlots || db == nullptr || g_open) {
    return;
  }
  if (Ready(settings, slot)) {
    return;
  }
  const int civ = SettingInt(settings, 0x56 + 0x18 * slot);
  const std::wstring file = SettingString(settings, 0x64 + 0x18 * slot);
  if (civ <= 0 || civ == At<int>(db, 0x5D74) || file.empty()) {
    Log(L"lobbyDecks: player %d has no home city of its own (civ %d, file \"%ls\"); the deck builder stays closed",
        slot + 1, civ, file.c_str());
    return;
  }
  void* const hc = LoadHomeCity(civ, file);
  if (hc == nullptr) {
    Log(L"lobbyDecks: player %d's home city file \"%ls\" did not load; the deck builder stays closed", slot + 1,
        file.c_str());
    return;
  }
  void* ui = g_uiPage == page ? UiObject() : nullptr;
  if (ui == nullptr) {
    int handle = 0;
    kUiFactory(&handle, "LobbyDecksHomeCityUI", At<int>(page, 0x0C), "lobbydecks.cpp", 1);
    g_uiHandle = handle;
    g_uiPage = page;
    ui = UiObject();
    if (ui == nullptr) {
      Log(L"lobbyDecks: the HomeCityUI could not be made; the deck builder stays closed");
      (*reinterpret_cast<HcDeleteFn**>(hc))[0](hc, 1);
      g_uiHandle = 0;
      return;
    }
    At<int>(ui, 0x1B0) = kOwnerSkirmish;
    kSetZ(ui, kUiZ);
  }
  void* const old = g_hc;
  g_hc = hc;
  g_open = true;
  g_closing = false;
  kSetHomeCity(ui, hc);
  if (old != nullptr && old != hc) {
    (*reinterpret_cast<HcDeleteFn**>(old))[0](old, 1);
  }
  At<int>(ui, 0x1B0) = kOwnerSkirmish;
  At<int>(ui, 0x210) = 0;  // no listener: AMPHCPage's tells ESO the save is done
  const int panel = ui::FindAnywhere(kLobbyPanel);
  if (panel != 0 && ui::ShownState(panel) == 1) {
    ui::Show(panel, false);
    g_panelHidden = panel;
  }
  ui::Show(g_uiHandle, true);
  kSnapshot(ui);
  At<int>(ui, 0x1B4) = kModeDeckBuilder;
  (*reinterpret_cast<UiMethodFn**>(ui))[0x54 / 4](ui);
  Log(L"lobbyDecks: player %d opened the deck builder for \"%ls\" (civ %d)", slot + 1, file.c_str(), civ);
}

}  // namespace

extern "C" {

int __stdcall UhcLobbyDecksMessage(std::uint8_t* page, int type, int gadget) {
  if (Settings(page) == nullptr) {
    return 0;
  }
  g_page = page;
  if (g_closing) {
    g_open = false;
    g_closing = false;
  }
  if (g_open && (g_uiPage != page || UiObject() == nullptr)) {
    g_open = false;  // the lobby went away, and the builder with it
    g_panelHidden = 0;
  }
  if (type != 2 || gadget == 0) {
    return 0;
  }
  const int slot = LocalSlot(page);
  if (slot < 0 || slot >= kSlots || gadget != Button(slot)) {
    return 0;
  }
  Open(page);
  return 1;
}

void __stdcall UhcLobbyDecksSlotRefresh(std::uint8_t* slotObject) {
  std::uint8_t* const page = g_page;
  void* const settings = At<void*>(slotObject, 0x0C);
  if (page == nullptr || settings == nullptr || Settings(page) != settings) {
    return;
  }
  const int index = At<int>(slotObject, 0x18);
  const int handle = Button(index);
  if (handle == 0) {
    return;
  }
  const bool local = index == LocalSlot(page);
  ui::Show(handle, local);
  if (local) {
    if (void* const button = ui::Gadget(handle, ui::kAnyGadget)) {
      kEnable(button, !Ready(settings, index));
    }
  }
}

void* __stdcall UhcLobbyDecksModeHc(const std::uint8_t* mode) {
  if (!g_open || mode == nullptr || *reinterpret_cast<const int*>(mode + 0x0C) != kModeLobby) {
    return nullptr;
  }
  return g_hc;
}

void __stdcall UhcLobbyDecksLayout(void* ui) {
  if (!g_open || g_closing || ui == nullptr || ui != UiObject() || At<int>(ui, 0x1B4) != 0) {
    return;
  }
  g_closing = true;
  ui::Show(g_uiHandle, false);
  if (g_panelHidden != 0) {
    ui::Show(g_panelHidden, true);
    g_panelHidden = 0;
  }
  Log(L"lobbyDecks: the deck builder closed");
}

void UhcLobbyDecksMessageHook();
void UhcLobbyDecksSlotHook();
void UhcLobbyDecksModeHook();
void UhcLobbyDecksLayoutHook();

}  // extern "C"

Outcome ApplyLobbyDecks(const Config& config) {
  const auto* args = config.First("lobbyDecks");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  if (!args->empty()) {
    Log(L"lobbyDecks: takes no arguments");
    return Outcome::kFailed;
  }
  if (!ui::VerifyUiGadgets("lobbyDecks") || !ui::VerifyUiShow("lobbyDecks")) {
    return Outcome::kFailed;
  }
  if (!VerifyAll("lobbyDecks",
                 {&sites::kLobbyDecksPageMessage, &sites::kLobbyDecksSlotRefresh, &sites::kLobbyDecksModeHc,
                  &sites::kLobbyDecksLayout, &sites::kLobbyDecksHcLoad, &sites::kLobbyDecksHcLoadCall,
                  &sites::kLobbyDecksModeOpen, &sites::kLobbyDecksUiFactory, &sites::kLobbyDecksSetHomeCity,
                  &sites::kLobbyDecksSnapshot, &sites::kLobbyDecksAlloc, &sites::kLobbyDecksHcCtor,
                  &sites::kLobbyDecksGadgetEnable, &sites::kLobbyDecksSettingGetBool, &sites::kLobbyDecksSetZ,
                  &sites::kRandomCivSettingGetInt, &sites::kPlayerIconSettingGet, &sites::kPlayerIconStringCtor,
                  &sites::kPlayerIconStringDtor, &sites::kRandomCivDialogFromHandle,
                  &sites::kRandomCivGadgetRelease, &sites::kRandomCivRandomId})) {
    return Outcome::kFailed;
  }
  if (!WriteJmp(sites::kLobbyDecksPageMessage.va, reinterpret_cast<const void*>(&UhcLobbyDecksMessageHook), 7) ||
      !WriteJmp(sites::kLobbyDecksSlotRefresh.va, reinterpret_cast<const void*>(&UhcLobbyDecksSlotHook), 7) ||
      !WriteJmp(sites::kLobbyDecksModeHc.va + 0x38, reinterpret_cast<const void*>(&UhcLobbyDecksModeHook), 5) ||
      !WriteJmp(sites::kLobbyDecksLayout.va, reinterpret_cast<const void*>(&UhcLobbyDecksLayoutHook), 8)) {
    return Outcome::kFailed;
  }
  Log(L"lobbyDecks: a Decks button in the player's own slot of the LAN lobby opens the deck builder of the chosen "
      L"home city");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/lobbydecks_hooks.asm

```asm
; lobbyDecks (src/features/lobbydecks.cpp). Nothing is relocated: each hook runs the bytes it replaced itself and
; leaves through an explicit jmp to the verified continuation, or returns as the stock code it replaces does.
.686
.model flat, c
option casemap :none

include common.inc

UhcLobbyDecksMessage PROTO STDCALL lobbyPage:DWORD, msgType:DWORD, gadget:DWORD
UhcLobbyDecksSlotRefresh PROTO STDCALL slot:DWORD
UhcLobbyDecksModeHc PROTO STDCALL mode:DWORD
UhcLobbyDecksLayout PROTO STDCALL ui:DWORD

.data
messageBody     dd 008B984Dh    ; the page's handler after mov eax,[esp+4] / sub esp,38h
slotBody        dd 007753A6h    ; the slot refresh after push ecx / push esi / mov esi,ecx / mov ecx,[esi+0Ch]
layoutBody      dd 0086752Dh    ; the panel layout after mov eax,[0C66244h] / sub esp,1Ch

.code

; BMPGameSetupPage's message handler 0x8B9846, thiscall(ECX = the page, [esp+4] type, [esp+8] gadget, [esp+0Ch]
; arg), ret 0Ch. A click on a Decks button is handled by the helper (it returns 1 and the stock handler never sees
; it); everything else runs the stock handler unchanged.
UhcLobbyDecksMessageHook PROC
    TRACE_ONCE "lobbyDecks lobby page message (0x8B9846)"
    push ecx
    push dword ptr [esp + 0Ch]  ; gadget
    push dword ptr [esp + 0Ch]  ; type
    push ecx
    call UhcLobbyDecksMessage
    pop ecx
    test eax, eax
    jnz handled
    mov eax, [esp + 4]          ; the replaced head
    sub esp, 38h
    jmp messageBody
handled:
    mov eax, 1
    ret 0Ch
UhcLobbyDecksMessageHook ENDP

; The lobby slot's refresh 0x77539F, thiscall(ECX = the slot, [esp+4] bool), ret 4. The helper shows the slot's
; Decks button for the local player only, greyed while Ready; then the stock refresh runs unchanged.
UhcLobbyDecksSlotHook PROC
    TRACE_ONCE "lobbyDecks slot refresh (0x77539F)"
    pushad
    push ecx
    call UhcLobbyDecksSlotRefresh
    popad
    push ecx                    ; the replaced head
    push esi
    mov esi, ecx
    mov ecx, [esi + 0Ch]
    jmp slotBody
UhcLobbyDecksSlotHook ENDP

; The home city of a mode, 0x40750F, at its last case (0x407547: xor eax,eax / ret 4), ECX = the mode or 0. Stock
; returns 0 there; the helper returns the deck builder's home city while it is open over the LAN lobby (mode type
; 5), else 0 too.
UhcLobbyDecksModeHook PROC
    TRACE_ONCE "lobbyDecks mode home city (0x407547)"
    push ecx
    push ecx
    call UhcLobbyDecksModeHc
    pop ecx
    ret 4
UhcLobbyDecksModeHook ENDP

; HomeCityUI's panel layout 0x867525, thiscall(ECX = the HomeCityUI), plain ret. When it is the lobby's and its mode
; is back at 0 (the deck builder's OK or Cancel), the helper hides it; then the stock layout runs unchanged.
UhcLobbyDecksLayoutHook PROC
    TRACE_ONCE "lobbyDecks home city layout (0x867525)"
    pushad
    push ecx
    call UhcLobbyDecksLayout
    popad
    mov eax, dword ptr ds:[0C66244h]    ; the replaced head
    sub esp, 1Ch
    jmp layoutBody
UhcLobbyDecksLayoutHook ENDP

END
```

## homeCityRename

Contract: [homeCityRename](../porting-to-another-dll.md#homecityrename).

Sites: `PlayerIconStringDtor` `0x4010CA` (7 B), `RandomCivStringAssign` `0x40196F` (6 B), `PlayerIconStringCtor` `0x401A12` (8 B), `HcRenameCurrentHc` `0x40319F` (13 B), `CivById` `0x405C2E` (24 B), `GadgetMove` `0x44B7D0` (47 B), `HcRenameArrayAppend` `0x467722` (49 B), `HcRenameFocus` `0x510F81` (23 B), `LobbyDecksSetZ` `0x593954` (15 B), `ProtoByName` `0x5A2346` (32 B), `HcRenameLoadLayout` `0x5BE14F` (14 B), `HcRenameSecondHeroes` `0x6A01A0` (24 B), `HcRenameStartingUnit` `0x7B6221` (28 B), `HcRenameHeroName` `0x853954` (25 B), `HcRenameSave` `0x859B8E` (13 B), `HcRenameUiRefresh` `0x867D3F` (21 B), `HcRenameNamePool` `0x90F4B0` (41 B), `HcRenameNamePoolEntry` `0x90F5D1` (33 B), `HcRenameMessage` `0x9B50D1` (13 B), `HcRenameEnable` `0x9B5507` (12 B), `HcRenameDlgType` `0x9B5951` (14 B), `HcRenameKey` `0x9B5B98` (8 B), `LobbyDecksGadgetEnable` `0xAB5B91` (13 B).

### src/features/homecityrename.cpp

```cpp
// homeCityRename: rename a home city and its heroes from the single player home city screen.
//
// Stock asks for a home city's name and its hero's (two for some civs) when the city is created, and has no screen
// to change them. This key adds a "Rename" button to the screen's options panel, which opens a dialog with the names
// of the current home city, a "Use Random" button per hero, OK and Cancel.
//
// - The gadgets come from two layouts that a pack adds: uiHomeCityRenameButton.xml, loaded into the options panel
//   (SkirmHCOptions_Background), and uiHomeCityRename.xml, the dialog, loaded into the options dialog itself
//   (UISkirmHCOptionsDlg), hidden. Both load the first time the screen enables its options (0x9B5507, after the
//   dialog's init and at each change of home city). Without the files nothing is added.
// - Rename makes five buttons in the panel, or four where stock hides Customize and leaves its place empty. After each
//   enable, which shows or hides Customize, the ones that show are set out again, centred in the rows of the gadget
//   HomeCityRename-Column.
// - Their messages reach the options dialog's handler 0x9B50D1: 2 a click, 0 Enter in an edit box, 13h a
//   character typed, 15h with 0C9h Tab and with 1Bh Escape. With no field focused the keys reach its key handler
//   0x9B5B98. While the dialog is open its z is above the screen's other panels, so
//   its full screen backdrop takes every other click.
// - The names: the city [hc+14h], the hero [hc+18h], and the first of the further heroes' names [hc+20h] (count +24h),
//   which is what a unit of a second hero shows (FUN_004702DC). The second field shows when the civ starts with
//   such a hero: a stock second monk, or an explorerUnits proto of Type 2; without explorerUnits, also when the city
//   has a second name stored.
// - OK saves through the game's own 0x859B8E, what the deck builder's OK runs: to the file the city was read from
//   ([hc+38h]), so the file keeps its name and the profile still finds it. The writer escapes the text.
// - Use Random reads the table of randomnamesy.xml that the game's generator 0x90F462 uses, without calling it: the
//   generator draws from the synced random numbers, repeats the name shown and does not say when a pool is empty.
//
// The names are display data: every player's home city file travels to the others at a game's start as it does in
// stock, and nothing in the simulation reads them.
#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cwchar>
#include <random>
#include <string>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../uigadgets.h"

extern "C" std::int32_t __stdcall UhcExplorerType(std::int32_t proto);  // unitlists.cpp: -1 when not listed

namespace uhc {
namespace {

struct GameString {
  wchar_t* text = nullptr;
};

using StringCtorFn = GameString*(__thiscall*)(GameString*, const wchar_t*);
using StringDtorFn = void(__thiscall*)(GameString*);
using StringAssignFn = void(__thiscall*)(GameString*, const GameString*);
using StringAppendFn = int(__thiscall*)(void* array, const GameString*);
using LoadLayoutFn = int*(__thiscall*)(void* loader, int* out, const char* file, int parent, int flag);
using FocusFn = void(__cdecl*)(int handle, int flag);
using CurrentHcFn = std::uint8_t*(__thiscall*)(void* game);
using SaveFn = bool(__thiscall*)(void* hc);
using UiMethodFn = void(__thiscall*)(void* ui);
using EnableFn = void(__thiscall*)(void* gadget, bool enabled);
using SetZFn = void(__thiscall*)(void* gadget, int z);
using SetTextFn = void(__thiscall*)(void* edit, const GameString*);
using CivByIdFn = std::uint8_t*(__thiscall*)(void* database, int civ);
using ProtoByNameFn = int(__thiscall*)(void* database, const char* name);

const auto kStringCtor = reinterpret_cast<StringCtorFn>(0x00401A12);
const auto kStringDtor = reinterpret_cast<StringDtorFn>(0x004010CA);
const auto kStringAssign = reinterpret_cast<StringAssignFn>(0x0040196F);
const auto kStringAppend = reinterpret_cast<StringAppendFn>(0x00467722);
const auto kLoadLayout = reinterpret_cast<LoadLayoutFn>(0x005BE14F);
const auto kFocus = reinterpret_cast<FocusFn>(0x00510F81);
const auto kCurrentHc = reinterpret_cast<CurrentHcFn>(0x0040319F);
const auto kSave = reinterpret_cast<SaveFn>(0x00859B8E);
const auto kUiRefresh = reinterpret_cast<UiMethodFn>(0x00867D3F);
const auto kEnable = reinterpret_cast<EnableFn>(0x00AB5B91);
const auto kSetZ = reinterpret_cast<SetZFn>(0x00593954);
const auto kCivById = reinterpret_cast<CivByIdFn>(0x00405C2E);
const auto kProtoByName = reinterpret_cast<ProtoByNameFn>(0x005A2346);

constexpr std::uint32_t kGame = 0x00C66234;      // [game+140h] the database, [game+0BBCh] the name generator
constexpr std::uint32_t kNoGadget = 0x00C672C0;  // [..] the handle of "no gadget"

constexpr const char* kPanel = "SkirmHCOptions_Background";
constexpr const char* kSubmenu = "SkirmManageHCSubMenu";  // the three buttons beside Manage Home Cities
constexpr const char* kColumn[] = {"SkirmHCOptions_SelectButton", "SkirmHCOptions_UpgradeButton",
                                   "SkirmHCOptions_DeckButton", "SkirmHCOptions_CustomizeButton"};
constexpr int kStockButtons = 4;
constexpr const char* kButtonFile = "uiHomeCityRenameButton.xml";
constexpr const char* kDialogFile = "uiHomeCityRename.xml";

constexpr int kHeroes = 2;
constexpr int kDialogZ = 60;           // the options dialog's z while the rename dialog is open (the create dialog's is 50)
constexpr std::size_t kMaxChars = 20;  // the create dialog's limit, for a random name (the edit boxes have their own)

// Message types of a dialog's handler.
constexpr int kEnter = 0;
constexpr int kClick = 2;
constexpr int kTyped = 0x13;    // arg: the character
constexpr int kEditKey = 0x15;  // arg: the virtual key, but 0C9h for Tab
constexpr int kTabArg = 0xC9;
constexpr int kKeyDown = 0x16;  // the key handler's; [event+18h] the virtual key

template <typename T>
T& At(void* base, std::uint32_t offset) {
  return *reinterpret_cast<T*>(static_cast<std::uint8_t*>(base) + offset);
}

bool g_explorerUnits = false;   // this DLL applies explorerUnits, so it knows every second hero
int g_dlg = 0;                  // the options dialog the gadgets were loaded into (its handle)
int g_button = 0;               // the Rename button
int g_root = 0;                 // the rename dialog's root gadget
int g_edits[1 + kHeroes] = {};  // the city's edit box, then the heroes'
int g_random[kHeroes] = {};
int g_second = 0;  // what shows only for a city with a second hero
int g_message = 0;     // a name is empty
int g_characters = 0;  // a name has a character it cannot have
int g_ok = 0;
int g_cancel = 0;
int g_column[kStockButtons + 1] = {};  // the options panel's buttons from top to bottom, the Rename button last
int g_submenu = 0;
int g_pitch = 0;   // pixels from one stock button to the next
int g_top = 0;     // the rows the column is centred in, in pixels; both 0 when the layout does not give them
int g_bottom = 0;
bool g_open = false;
bool g_hasSecond = false;
int g_oldZ = 0;
bool g_noFiles = false;  // logged once

std::uint8_t* Game() { return *reinterpret_cast<std::uint8_t**>(kGame); }

std::uint8_t* Database() {
  std::uint8_t* const game = Game();
  return game == nullptr ? nullptr : At<std::uint8_t*>(game, 0x140);
}

std::wstring Text(const GameString& string) { return string.text == nullptr ? std::wstring() : string.text; }

void Assign(GameString* target, const std::wstring& text) {
  GameString value;
  kStringCtor(&value, text.c_str());
  kStringAssign(target, &value);
  kStringDtor(&value);
}

// The game's XML reader drops the spaces right after an escaped character ("d' Or" is read back as "d'Or").
// A no-break space there is kept, and looks the same.
std::wstring KeepSpaces(std::wstring text) {
  for (std::size_t i = 1; i < text.size(); ++i) {
    if (text[i] == L' ' && std::wcschr(L"'\x00A0", text[i - 1]) != nullptr) {
      text[i] = L'\x00A0';
    }
  }
  return text;
}

// The text without control characters and without spaces at its ends.
std::wstring Clean(const std::wstring& text) {
  std::wstring out;
  for (const wchar_t c : text) {
    if (c >= 0x20 && c != 0x7F) {
      out.push_back(c);
    }
  }
  const std::size_t first = out.find_first_not_of(L" \x00A0\x3000");
  if (first == std::wstring::npos) {
    return std::wstring();
  }
  return out.substr(first, out.find_last_not_of(L" \x00A0\x3000") - first + 1);
}

// The game writes the home city's name into the player's profile with no escaping (the setting gameplayer1homecityname,
// at Play), so an & or a < makes a profile it cannot read: the next start makes a new one and every option is lost.
// A name takes letters and digits of any script, and what names have between them.
bool Forbidden(wchar_t c) {
  if (c == L' ' || c == L'\x00A0' || c == L'-' || c == L'\'' || c == L'\x2019' || c == L'.') {
    return false;
  }
  WORD type1 = 0;
  WORD type3 = 0;
  GetStringTypeW(CT_CTYPE1, &c, 1, &type1);
  GetStringTypeW(CT_CTYPE3, &c, 1, &type3);
  const bool mark = c >= 0x0300 && (type3 & C3_NONSPACING) != 0;  // a combining accent
  return (type1 & (C1_ALPHA | C1_DIGIT)) == 0 && !mark;
}

bool HasForbidden(const std::wstring& text) { return std::any_of(text.begin(), text.end(), Forbidden); }

std::wstring EditText(int handle) {
  void* const edit = ui::Gadget(handle, ui::kEditBox);
  return edit == nullptr ? std::wstring() : Clean(Text(At<GameString>(edit, 0x170)));
}

void SetEditText(int handle, const std::wstring& text) {
  if (void* const edit = ui::Gadget(handle, ui::kEditBox)) {
    GameString value;
    kStringCtor(&value, text.c_str());
    (*reinterpret_cast<SetTextFn**>(edit))[0x80 / 4](edit, &value);
    kStringDtor(&value);
  }
}

// --- The heroes and their names ---

// The civ starts with a hero that shows the home city's first further hero name (FUN_004702DC).
bool StartsWithSecondHero(std::uint8_t* civ) {
  std::uint8_t* const db = Database();
  const int count = At<int>(civ, 0xE8);
  const int* const units = At<int*>(civ, 0xE4);
  for (int i = 0; units != nullptr && i < count; ++i) {
    const int proto = units[2 * i];
    if (proto < 0) {
      continue;
    }
    if (proto == At<int>(db, 0x5E80) || proto == At<int>(db, 0x5E8C) || proto == At<int>(db, 0x5E98) ||
        UhcExplorerType(proto) == 2) {
      return true;
    }
  }
  return false;
}

std::uint8_t* CivOf(void* hc) {
  std::uint8_t* const db = Database();
  const int civ = At<int>(hc, 0x30);
  return db == nullptr || civ < 0 ? nullptr : kCivById(db, civ);
}

bool HasSecondHero(void* hc) {
  std::uint8_t* const civ = CivOf(hc);
  if (civ != nullptr && StartsWithSecondHero(civ)) {
    return true;
  }
  return !g_explorerUnits && At<int>(hc, 0x24) > 0;
}

struct NameArray {
  const GameString* data;
  int count;
  int capacity;
};

struct NameEntry {   // one <civ> of a <protounit> in randomnamesy.xml
  int civ;           // -1: Default
  NameArray parts[4];  // title, firstname, lastname and a fourth: a name is one of each that has any
};
static_assert(sizeof(NameEntry) == 0x34, "the generator's entry");

struct NameProto {
  int proto;
  const NameEntry* entries;
  int count;
  int capacity;
};

const NameEntry* FindPool(int proto, int civ) {
  std::uint8_t* const game = Game();
  std::uint8_t* const generator = game == nullptr ? nullptr : At<std::uint8_t*>(game, 0xBBC);
  if (generator == nullptr || proto < 0) {
    return nullptr;
  }
  const NameProto* const table = At<const NameProto*>(generator, 0x08);
  const int count = At<int>(generator, 0x0C);
  for (int i = 0; table != nullptr && i < count; ++i) {
    if (table[i].proto != proto) {
      continue;
    }
    for (int e = 0; e < table[i].count; ++e) {
      const NameEntry& entry = table[i].entries[e];
      if (entry.civ != civ) {
        continue;
      }
      for (const NameArray& part : entry.parts) {
        if (part.count > 0) {
          return &entry;
        }
      }
    }
    return nullptr;  // the generator reads the first record of a proto only
  }
  return nullptr;
}

// The civ's names: its own under Explorer, as the create dialog uses for every hero; else its own or the default ones
// of a hero it starts with; else those of another listed hero that names this civ; last, Explorer's default ones, which
// the create dialog gives to a civ with none.
const NameEntry* PoolOf(void* hc) {
  std::uint8_t* const db = Database();
  std::uint8_t* const civ = CivOf(hc);
  if (db == nullptr || civ == nullptr) {
    return nullptr;
  }
  const int civId = At<int>(hc, 0x30);
  const int explorer = kProtoByName(db, "Explorer");
  if (const NameEntry* const own = FindPool(explorer, civId)) {
    return own;
  }
  const int* const units = At<int*>(civ, 0xE4);
  for (const int wanted : {civId, -1}) {
    for (int i = 0; units != nullptr && i < At<int>(civ, 0xE8); ++i) {
      const NameEntry* const pool = units[2 * i] == explorer ? nullptr : FindPool(units[2 * i], wanted);
      if (pool != nullptr) {
        return pool;
      }
    }
  }
  std::uint8_t* const generator = At<std::uint8_t*>(Game(), 0xBBC);
  const NameProto* const table = generator == nullptr ? nullptr : At<const NameProto*>(generator, 0x08);
  for (int i = 0; table != nullptr && i < At<int>(generator, 0x0C); ++i) {
    const int type = UhcExplorerType(table[i].proto);
    const NameEntry* const pool = type == 1 || type == 2 ? FindPool(table[i].proto, civId) : nullptr;
    if (pool != nullptr) {
      return pool;
    }
  }
  return FindPool(explorer, -1);
}

std::vector<std::wstring> Names(const NameEntry* pool) {
  std::vector<std::wstring> names;
  if (pool == nullptr) {
    return names;
  }
  names.emplace_back();
  for (const NameArray& part : pool->parts) {
    if (part.data == nullptr || part.count <= 0) {
      continue;
    }
    std::vector<std::wstring> next;
    for (const std::wstring& head : names) {
      for (int i = 0; i < part.count; ++i) {
        next.push_back(head + Text(part.data[i]));
      }
    }
    names.swap(next);
  }
  std::vector<std::wstring> out;
  for (const std::wstring& name : names) {
    std::wstring clean = Clean(name);
    if (!clean.empty() && !HasForbidden(clean)) {
      out.push_back(std::move(clean));
    }
  }
  return out;
}

// A name of the pool that is neither the one shown nor the other hero's. One that fits the field is preferred; a pool of
// longer names gives one cut to it, as the create dialog does. Empty when the pool has no other name.
std::wstring RandomName(const std::vector<std::wstring>& pool, const std::wstring& shown, const std::wstring& other) {
  std::vector<std::wstring> fitting;
  std::vector<std::wstring> cut;
  for (const std::wstring& name : pool) {
    const bool fits = name.size() <= kMaxChars;
    std::wstring usable = fits ? name : Clean(name.substr(0, kMaxChars));
    if (usable != shown && usable != other) {
      (fits ? fitting : cut).push_back(std::move(usable));
    }
  }
  const std::vector<std::wstring>& from = fitting.empty() ? cut : fitting;
  if (from.empty()) {
    return std::wstring();
  }
  static std::mt19937 random{std::random_device{}()};  // not the game's: its numbers are part of the simulation
  return from[std::uniform_int_distribution<std::size_t>(0, from.size() - 1)(random)];
}

// --- The column of buttons ---

// A gadget's rectangle on the screen, in pixels.
int Top(void* gadget) { return At<int>(gadget, 0x34); }
int Bottom(void* gadget) { return At<int>(gadget, 0x44); }

void MoveDown(int handle, int pixels) {
  struct {
    float fx, fy;
    int x, y;
  } const step = {0.0f, 0.0f, 0, pixels};
  if (void* const gadget = pixels == 0 ? nullptr : ui::Gadget(handle, ui::kAnyGadget)) {
    using MoveFn = void(__thiscall*)(void* gadget, const void* step);
    (*reinterpret_cast<MoveFn**>(gadget))[0x3C / 4](gadget, &step);  // its children too
  }
}

void LoadColumn(void* dlg, void* dialogRoot) {
  g_top = g_bottom = g_pitch = 0;
  for (int i = 0; i < kStockButtons; ++i) {
    g_column[i] = ui::FindChild(dlg, kColumn[i]);
  }
  g_column[kStockButtons] = g_button;
  g_submenu = ui::FindChild(dlg, kSubmenu);
  void* const area = ui::Gadget(ui::FindChild(dialogRoot, "HomeCityRename-Column"), ui::kAnyGadget);
  void* const first = ui::Gadget(g_column[0], ui::kAnyGadget);
  void* const second = ui::Gadget(g_column[1], ui::kAnyGadget);
  if (area != nullptr && first != nullptr && second != nullptr && Top(second) > Top(first)) {
    g_top = Top(area);
    g_bottom = Bottom(area);
    g_pitch = Top(second) - Top(first);
  }
}

// Puts the buttons that show one under the other, centred in the panel: no gap where Customize is hidden (a civ
// whose home city has nothing to customize), and the stock distance between them, or less when they would not fit.
void PlaceColumn() {
  void* shown[kStockButtons + 1];
  int handles[kStockButtons + 1];
  int count = 0;
  int heights = 0;
  for (const int handle : g_column) {
    void* const button = ui::Gadget(handle, ui::kAnyGadget);
    if (button != nullptr && ui::ShownState(handle) != 0) {
      heights += Bottom(button) - Top(button);
      handles[count] = handle;
      shown[count++] = button;
    }
  }
  if (g_pitch == 0 || count < 2) {
    return;
  }
  const int stockGap = g_pitch - (Bottom(shown[0]) - Top(shown[0]));
  const int fits = (std::max)((g_bottom - g_top - heights) / (count + 1), 0);
  const int gap = (std::min)(stockGap, fits);
  int y = g_top + (g_bottom - g_top - heights - gap * (count - 1)) / 2;
  for (int i = 0; i < count; ++i) {
    const int height = Bottom(shown[i]) - Top(shown[i]);
    const int by = y - Top(shown[i]);
    MoveDown(handles[i], by);
    if (handles[i] == g_column[0]) {
      MoveDown(g_submenu, by);
    }
    y += height + gap;
  }
}

// --- The dialog ---

int LoadLayout(const char* file, int parent) {
  void* const manager = ui::Manager();
  void* const loader = manager == nullptr ? nullptr : At<void*>(manager, 0xC4);
  if (loader == nullptr || parent == 0) {
    return 0;
  }
  int handle = 0;
  kLoadLayout(loader, &handle, file, parent, 1);
  return ui::Gadget(handle, ui::kAnyGadget) == nullptr ? 0 : handle;
}

void Load(void* dlg) {
  g_dlg = ui::HandleOf(dlg);
  g_open = false;
  g_button = g_root = 0;
  const int panel = ui::FindChild(dlg, kPanel);
  const int root = LoadLayout(kDialogFile, g_dlg);
  void* const gadget = ui::Gadget(root, ui::kAnyGadget);
  if (gadget == nullptr) {
    if (!g_noFiles) {
      g_noFiles = true;
      Log(L"homeCityRename: no data\\%hs (the pack homecity-rename adds it); no Rename button", kDialogFile);
    }
    return;
  }
  ui::Show(root, false);
  g_edits[0] = ui::FindChild(gadget, "HomeCityRename-CityText");
  g_edits[1] = ui::FindChild(gadget, "HomeCityRename-HeroText");
  g_edits[2] = ui::FindChild(gadget, "HomeCityRename-Hero2Text");
  g_random[0] = ui::FindChild(gadget, "HomeCityRename-HeroRandom");
  g_random[1] = ui::FindChild(gadget, "HomeCityRename-Hero2Random");
  g_second = ui::FindChild(gadget, "HomeCityRename-Second");
  g_message = ui::FindChild(gadget, "HomeCityRename-Message");
  g_characters = ui::FindChild(gadget, "HomeCityRename-Characters");
  g_ok = ui::FindChild(gadget, "HomeCityRename-OK");
  g_cancel = ui::FindChild(gadget, "HomeCityRename-Cancel");
  if (g_edits[0] == 0 || g_edits[1] == 0 || g_edits[2] == 0 || g_second == 0 || g_ok == 0 || g_cancel == 0) {
    Log(L"homeCityRename: data\\%hs lacks one of its fields or buttons; no Rename button", kDialogFile);
    return;
  }
  const int holder = LoadLayout(kButtonFile, panel);
  void* const holderGadget = ui::Gadget(holder, ui::kAnyGadget);
  g_button = holderGadget == nullptr ? 0 : ui::FindChild(holderGadget, "HomeCityRename-Open");
  if (g_button == 0) {
    g_button = holder;  // the layout's root is the button itself
  }
  if (g_button == 0) {
    Log(L"homeCityRename: data\\%hs is missing or has no button; no Rename button", kButtonFile);
    return;
  }
  g_root = root;
  LoadColumn(dlg, gadget);
}

void EnableButton(int handle, bool enabled) {
  if (void* const button = ui::Gadget(handle, ui::kAnyGadget)) {
    kEnable(button, enabled);
  }
}

std::uint8_t* HomeCity() {
  std::uint8_t* const game = Game();
  return game == nullptr ? nullptr : kCurrentHc(game);
}

std::wstring SecondName(void* hc) {
  const GameString* const names = At<const GameString*>(hc, 0x20);
  return names != nullptr && At<int>(hc, 0x24) > 0 ? Text(names[0]) : std::wstring();
}

void SetSecondName(void* hc, const std::wstring& name) {
  if (At<int>(hc, 0x24) > 0) {
    Assign(At<GameString*>(hc, 0x20), name);
  } else {
    GameString value;
    kStringCtor(&value, name.c_str());
    kStringAppend(&At<int>(hc, 0x20), &value);
    kStringDtor(&value);
  }
}

// Shows one of the dialog's two messages, or none.
void ShowMessage(int message) {
  ui::Show(g_message, message != 0 && message == g_message);
  ui::Show(g_characters, message != 0 && message == g_characters);
}

void Open(void* dlg) {
  std::uint8_t* const hc = HomeCity();
  if (g_open || hc == nullptr) {
    return;
  }
  g_hasSecond = HasSecondHero(hc);
  SetEditText(g_edits[0], Text(At<GameString>(hc, 0x14)));
  SetEditText(g_edits[1], Text(At<GameString>(hc, 0x18)));
  SetEditText(g_edits[2], g_hasSecond ? SecondName(hc) : std::wstring());
  const std::vector<std::wstring> names = Names(PoolOf(hc));
  EnableButton(g_random[0], !names.empty());
  EnableButton(g_random[1], !names.empty());
  if (names.empty()) {
    Log(L"homeCityRename: randomnamesy.xml has no names for civ %d; Use Random is off", At<int>(hc, 0x30));
  }
  g_oldZ = At<int>(dlg, 0x60);
  kSetZ(dlg, kDialogZ);
  ui::Show(g_root, true);
  ui::Show(g_second, g_hasSecond);
  ShowMessage(0);
  g_open = true;
  kFocus(g_edits[0], 1);
}

void Close(void* dlg) {
  if (!g_open) {
    return;
  }
  g_open = false;
  ui::Show(g_root, false);
  kSetZ(dlg, g_oldZ);
}

void Accept(void* dlg) {
  std::uint8_t* const hc = HomeCity();
  if (hc == nullptr) {
    Close(dlg);
    return;
  }
  const std::wstring old[] = {Text(At<GameString>(hc, 0x14)), Text(At<GameString>(hc, 0x18)), SecondName(hc)};
  std::wstring now[] = {KeepSpaces(EditText(g_edits[0])), KeepSpaces(EditText(g_edits[1])),
                        KeepSpaces(EditText(g_edits[2]))};
  if (!g_hasSecond) {
    now[2] = old[2];
  }
  for (int i = 0; i < (g_hasSecond ? 3 : 2); ++i) {  // pasted; an old name left as it is stays
    if (now[i] != old[i] && HasForbidden(now[i])) {
      now[i].erase(std::remove_if(now[i].begin(), now[i].end(), Forbidden), now[i].end());
      SetEditText(g_edits[i], now[i]);
      ShowMessage(g_characters);
      kFocus(g_edits[i], 1);
      return;
    }
  }
  for (int i = 0; i < 1 + kHeroes; ++i) {
    // A name may stay empty only where the city has none (a second hero whose city was made without one).
    if (now[i].empty() && (i < 2 || !old[i].empty())) {
      ShowMessage(g_message);
      kFocus(g_edits[i], 1);
      return;
    }
  }
  if (now[0] == old[0] && now[1] == old[1] && now[2] == old[2]) {
    Close(dlg);
    return;
  }
  const int secondCount = At<int>(hc, 0x24);
  Assign(&At<GameString>(hc, 0x14), now[0]);
  Assign(&At<GameString>(hc, 0x18), now[1]);
  if (now[2] != old[2]) {
    SetSecondName(hc, now[2]);
  }
  const bool saved = kSave(hc);
  const std::wstring file = Text(At<GameString>(hc, 0x38));
  if (saved) {
    Log(L"homeCityRename: \"%ls\" / \"%ls\" / \"%ls\" -> \"%ls\" / \"%ls\" / \"%ls\", saved to %ls", old[0].c_str(),
        old[1].c_str(), old[2].c_str(), now[0].c_str(), now[1].c_str(), now[2].c_str(), file.c_str());
  } else {
    Assign(&At<GameString>(hc, 0x14), old[0]);
    Assign(&At<GameString>(hc, 0x18), old[1]);
    if (secondCount > 0) {
      SetSecondName(hc, old[2]);
    } else {
      At<int>(hc, 0x24) = secondCount;
    }
    Log(L"homeCityRename: the game could not save %ls; the names stay as they were", file.c_str());
  }
  Close(dlg);
  if (void* const screen = At<void*>(hc, 0x514)) {
    kUiRefresh(screen);
  }
}

void Randomize(int hero) {
  std::uint8_t* const hc = HomeCity();
  if (hc == nullptr) {
    return;
  }
  const int field = g_edits[1 + hero];
  const std::wstring other = g_hasSecond ? EditText(g_edits[2 - hero]) : std::wstring();
  const std::wstring name = RandomName(Names(PoolOf(hc)), EditText(field), other);
  if (!name.empty()) {
    SetEditText(field, name);
    ShowMessage(0);
  }
  kFocus(field, 1);  // so that Enter, Tab and Escape go on working
}

int FieldOf(int gadget) {
  for (int i = 0; i < 1 + kHeroes; ++i) {
    if (gadget == g_edits[i]) {
      return i;
    }
  }
  return -1;
}

}  // namespace

extern "C" {

void __stdcall UhcHcRenameEnable(void* dlg, int enabled) {
  if (At<int>(dlg, 0x170) != 0) {
    return;  // the campaign's home city screen
  }
  if (ui::HandleOf(dlg) != g_dlg) {
    Load(dlg);
  }
  if (g_root != 0) {
    EnableButton(g_button, (enabled & 0xFF) != 0);
    PlaceColumn();
  }
}

// The result for the caller, or -1 to run the stock handler.
int __stdcall UhcHcRenameMessage(void* dlg, int type, int gadget, int arg) {
  if (g_root == 0 || ui::HandleOf(dlg) != g_dlg) {
    return -1;
  }
  if (!g_open) {
    if (type != kClick || gadget != g_button) {
      return -1;
    }
    Open(dlg);
    return 1;
  }
  const int field = FieldOf(gadget);
  if (type == kClick) {
    if (gadget == g_ok) {
      Accept(dlg);
    } else if (gadget == g_cancel) {
      Close(dlg);
    } else if (gadget != 0 && gadget == g_random[0]) {
      Randomize(0);
    } else if (gadget != 0 && gadget == g_random[1]) {
      Randomize(1);
    }
    return 1;
  }
  if (type == kEnter && field >= 0) {
    Accept(dlg);
    return 1;
  }
  if (type == kEditKey && arg == VK_ESCAPE) {
    Close(dlg);
    return 1;
  }
  if (type == kEditKey && arg == kTabArg && field >= 0) {
    kFocus(g_edits[(field + 1) % (g_hasSecond ? 3 : 2)], 1);
    return 1;
  }
  if (type == kTyped && field >= 0 && arg >= L' ') {  // Enter, Tab and Backspace come this way too
    const bool forbidden = Forbidden(static_cast<wchar_t>(arg));
    ShowMessage(forbidden ? g_characters : 0);
    return forbidden ? 1 : -1;  // 1: the edit box does not add it
  }
  return -1;
}

int __stdcall UhcHcRenameKey(void* dlg, int type, const std::uint8_t* event) {
  if (!g_open || type != kKeyDown || event == nullptr || ui::HandleOf(dlg) != g_dlg) {
    return -1;
  }
  const int key = *reinterpret_cast<const int*>(event + 0x18);
  if (key == VK_ESCAPE) {
    Close(dlg);
    return 1;
  }
  return key == VK_TAB ? 0 : -1;  // stock's Tab goes through the options panel's buttons
}

void UhcHcRenameMessageHook();
void UhcHcRenameKeyHook();
void UhcHcRenameEnableHook();

}  // extern "C"

Outcome ApplyHomeCityRename(const Config& config) {
  const auto* args = config.First("homeCityRename");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  if (!args->empty()) {
    Log(L"homeCityRename: takes no arguments");
    return Outcome::kFailed;
  }
  if (!ui::VerifyUiGadgets("homeCityRename") || !ui::VerifyUiShow("homeCityRename")) {
    return Outcome::kFailed;
  }
  if (!VerifyAll("homeCityRename",
                 {&sites::kHcRenameMessage, &sites::kHcRenameKey, &sites::kHcRenameEnable, &sites::kHcRenameLoadLayout,
                  &sites::kHcRenameFocus, &sites::kHcRenameCurrentHc, &sites::kHcRenameSave,
                  &sites::kHcRenameUiRefresh, &sites::kHcRenameArrayAppend, &sites::kHcRenameDlgType,
                  &sites::kHcRenameHeroName, &sites::kHcRenameSecondHeroes, &sites::kHcRenameStartingUnit,
                  &sites::kHcRenameNamePool, &sites::kHcRenameNamePoolEntry, &sites::kPlayerIconStringCtor,
                  &sites::kPlayerIconStringDtor, &sites::kRandomCivStringAssign, &sites::kLobbyDecksGadgetEnable,
                  &sites::kLobbyDecksSetZ, &sites::kGadgetMove, &sites::kCivById, &sites::kProtoByName})) {
    return Outcome::kFailed;
  }
  if (!WriteJmp(sites::kHcRenameMessage.va, reinterpret_cast<const void*>(&UhcHcRenameMessageHook), 6) ||
      !WriteJmp(sites::kHcRenameKey.va, reinterpret_cast<const void*>(&UhcHcRenameKeyHook), 5) ||
      !WriteJmp(sites::kHcRenameEnable.va, reinterpret_cast<const void*>(&UhcHcRenameEnableHook), 6)) {
    return Outcome::kFailed;
  }
  g_explorerUnits = config.Has("explorerUnits");
  Log(L"homeCityRename: a Rename button on the single player home city screen changes the names of the home city and "
      L"its heroes");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/homecityrename_hooks.asm

```asm
; homeCityRename (src/features/homecityrename.cpp). Nothing is relocated: each hook runs the bytes it replaced itself and
; leaves through an explicit jmp to the verified continuation, or returns as the stock function does.
.686
.model flat, c
option casemap :none

include common.inc

UhcHcRenameMessage PROTO STDCALL dlg:DWORD, msgType:DWORD, gadget:DWORD, msgArg:DWORD
UhcHcRenameKey PROTO STDCALL dlg:DWORD, msgType:DWORD, keyEvent:DWORD
UhcHcRenameEnable PROTO STDCALL dlg:DWORD, enabled:DWORD

.data
messageBody     dd 009B50D7h    ; the message handler after sub esp,14h / push esi / mov esi,ecx
keyBody         dd 009B5B9Dh    ; the key handler after mov eax,[0C66244h]
enableBody      dd 009B550Dh    ; the enable after push ecx / push ebx / push ebp / push esi / mov ebp,ecx

.code

; UISkirmHCOptionsDlg's message handler 0x9B50D1, bool thiscall(ECX = the dialog, [esp+4] type, [esp+8] gadget,
; [esp+0Ch] arg), ret 0Ch. The helper's result goes back to the caller; -1 runs the stock handler unchanged.
UhcHcRenameMessageHook PROC
    TRACE_ONCE "homeCityRename options message (0x9B50D1)"
    push ecx
    push dword ptr [esp + 10h]  ; arg
    push dword ptr [esp + 10h]  ; gadget
    push dword ptr [esp + 10h]  ; type
    push ecx
    call UhcHcRenameMessage
    pop ecx
    cmp eax, -1
    jne handled
    sub esp, 14h                ; the replaced head
    push esi
    mov esi, ecx
    jmp messageBody
handled:
    ret 0Ch
UhcHcRenameMessageHook ENDP

; Its key handler 0x9B5B98, bool thiscall(ECX = the dialog, [esp+4] type, [esp+8] event), ret 8. As above.
UhcHcRenameKeyHook PROC
    TRACE_ONCE "homeCityRename options key (0x9B5B98)"
    push ecx
    push dword ptr [esp + 0Ch]  ; event
    push dword ptr [esp + 0Ch]  ; type
    push ecx
    call UhcHcRenameKey
    pop ecx
    cmp eax, -1
    jne handled
    mov eax, dword ptr ds:[0C66244h]    ; the replaced head
    jmp keyBody
handled:
    ret 8
UhcHcRenameKeyHook ENDP

; Its enable 0x9B5507, thiscall(ECX = the dialog, [esp+4] bool), ret 4: the stock enable runs first, unchanged (it shows or
; hides Customize); then the helper loads the gadgets the first time, enables the Rename button as stock does Play, and
; sets the buttons out.
UhcHcRenameEnableHook PROC
    TRACE_ONCE "homeCityRename options enable (0x9B5507)"
    push ecx
    push dword ptr [esp + 8]    ; the bool
    call stockEnable            ; ret 4
    pop ecx
    pushad
    push dword ptr [esp + 24h]  ; the bool, above pushad and the return address
    push ecx
    call UhcHcRenameEnable
    popad
    ret 4
stockEnable:
    push ecx                    ; the replaced head
    push ebx
    push ebp
    push esi
    mov ebp, ecx
    jmp enableBody
UhcHcRenameEnableHook ENDP

END
```

## autoScout

Contract: [autoScout](../porting-to-another-dll.md#autoscout).

Besides the core helpers, it needs: [`worldref.h`](helpers.md#which-match-it-is), [`worldtick.h`](helpers.md#world-tick).

Sites: `IsAbstractIndex` `0x44CAC4` (70 B), `UnitById` `0x44CC6D` (58 B), `IsBuilt` `0x44DDB4` (31 B), `AutoScoutIdle` `0x44F1A7` (8 B), `PlayerIsEnemy` `0x484D2D` (32 B), `UnitsNearPoint` `0x4A1C55` (248 B), `AutoScoutSetTactic` `0x4F7ECD` (10 B), `AutoScoutDoMove` `0x50E36A` (10 B), `AutoScoutCmdExecute` `0x7C8E49` (10 B), `AutoScoutTacticIndex` `0x948161` (8 B).

### src/features/autoscout.cpp

```cpp
// autoScout [ScoutTactic [ReturnTactic]] [noAvoid] [noBack] [log]: a unit whose current tactic is ScoutTactic (default "AutoScout")
// explores the map on its own.
//
// The data decides who scouts: a unit gets the behaviour from a tactic of that name in its tactics file, and
// buttons that set it (unitSetTactic, a command every machine runs and saved games keep). A unit whose first
// tactic is the scouting one scouts from birth.
//
// After each world update (the shared wrapper of worldtick.cpp), every 500 ms of game time:
// - every unit of every player (the player's unit list [player+F8h], walked in ID order) whose current tactic
//   [[[proto+44h]+10h][[mgr+A8h]]+8] is the scouting tactic's name ID is a scout;
// - the player's visibility grid ([world+250h]: width +14h, height +18h, dword cells +20h, the player's mask
//   [[world+2D8h]+4*id]; low half explored, high half visible, 0x44E9FE) is summed in blocks of 8x8 cells;
// - a scout that is idle (0x44F1A7), or still on the move order it got from here, gets a new order when it has
//   none, or when its target became explored: the move order of the action manager 0x50E36A (the one the unit
//   order code gives, 0x9444D3), to the unexplored cell nearest to it that its movement type ([proto+1D2h]: 1
//   land, 2 water, 4 air) can stand on (water from the terrain's per-tile water lookup, vtable +194h), skipping
//   blocks another scout of the player has taken and blocks it could not reach, and weighing cells behind its
//   heading against them; the move sets action flag 17h, which the action manager's leash 0x489B15 skips;
// - a scout that stops with its target still unexplored, or is on one target for more than 90 s, gives that
//   block up (it could not get there); with nothing unexplored left in reach, it goes to the block not visible
//   now that was seen longest ago (by game time), the nearest first among equals;
// - a scout's leash anchor [mgr+7Ch] follows it, so that a unit that stops scouting stays where it is.
// Any other action (a fight, a flee) is left alone; the scout goes on once it is idle again.
//
// Danger (both on by default; `noAvoid` and `noBack` switch them off):
// - avoid: each scan, the enemy buildings with a ranged attack (abstract index 2, 0x44CAC4; built, 0x44DDB4; their
//   owner's stance toward the scout's player is enemy, 0x484D2D; the longest range of the proto's actions that deal
//   ranged or siege damage) that stand on a cell the player sees now are remembered, by unit ID, until they die (after
//   a load, a cell it has explored counts as seen, once). Blocks within range + 12 m of one are not targets, and a
//   target whose straight line crosses one (or, for one the scout is in, goes deeper) comes after every clear target,
//   unexplored or seen;
// - back: a scout whose hit points [unit+64h] dropped since the last scan marks a danger circle for 120 s around the
//   nearest hostile unit with an attack within 40 m (0x4A1C55; Gaia's count), or around itself, gives up its target and
//   moves away from it (the same move order, taking over a stock flee or fight), out of its reach + 10 m (24 to 60 m),
//   unless it is on a back-off less than 3 s old; then it goes on scouting. Blocks inside a danger circle are not
//   targets either.
//
// The switch-off: the head of the command execute 0x7C8E49 (hooks/autoscout_hooks.asm), which the world update
// runs for each command in turn, on every machine. A unit order (command type 0: move, attack, gather,
// garrison; type 9: stop) from the unit's owner to a scout that is not inside another unit first puts it in its
// return tactic (ReturnTactic, or the first tactic of its file that is not the scouting one) through the stock
// setTactic 0x4F7ECD, as the SetTactic command does (0x7D107C); then the order applies. Without that hook (another
// DLL owns the site) the key works without the switch-off, and the Stop-scouting button is the way out.
//
// Everything read is simulation state (no local player, no rendering), the time is the game time [world+108h],
// and the per-unit and per-player tables are only a cache: a loaded game rebuilds them from the units' tactics
// and the grid.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdlib>
#include <cwchar>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../worldref.h"
#include "../worldtick.h"

extern "C" void UhcAutoScoutCmdHook();

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;
constexpr int kBlock = 8;                  // cells per block side
constexpr std::uint32_t kScanMs = 500;     // game time between scans
constexpr std::uint32_t kTargetMs = 90000; // a target taking longer than this is given up
constexpr int kMaxLogLines = 400;
constexpr int kMaxTries = 3;
constexpr float kThreatMargin = 12.0f;     // metres added to an enemy building's range
constexpr float kDangerMargin = 16.0f;     // metres added to an attacker's reach
constexpr float kAttackerSearch = 40.0f;   // metres around a hit scout searched for its attacker
constexpr float kBackoffMeters = 24.0f;
constexpr std::uint32_t kDangerMs = 120000;
constexpr std::uint32_t kBackoffMs = 8000;
constexpr std::uint32_t kRetreatRepeatMs = 3000;  // a hit during a back-off younger than this orders no new one
constexpr float kMaxBackoffMeters = 60.0f;
constexpr std::size_t kMaxZones = 32;
constexpr std::int32_t kBuildingIndex = 2;

struct Vec3 {
  float x, y, z;
};

using DoMoveFn = bool(__thiscall*)(char* mgr, const Vec3* point, float tolerance, char a3, char a4, std::int32_t a5,
                                   char a6, char a7, std::int32_t a8, std::int32_t a9, float a10);
using SetTacticFn = char(__thiscall*)(char* mgr, std::int32_t player, std::int32_t index, std::int32_t a3,
                                      std::int32_t a4, float a5, std::int32_t a6, std::int32_t a7);
using IdleFn = bool(__thiscall*)(const char* mgr);
using AliveFn = bool(__thiscall*)(const char* unit);
using WaterFn = std::uint8_t(__thiscall*)(const char* terrain, std::int32_t x, std::int32_t z);
using IsEnemyFn = bool(__thiscall*)(const char* player, std::int32_t otherId);
using IsAbstractIndexFn = bool(__thiscall*)(const char* proto, std::int32_t index);
using IsBuiltFn = bool(__thiscall*)(const char* unit);

// The list FUN_004A1C55 fills (the engine's dynamic array: data, count, capacity).
struct IdList {
  std::int32_t* data;
  std::int32_t count;
  std::int32_t capacity;
};
using UnitsNearFn = std::int32_t(__thiscall*)(const char* world, const float* point, float radius, char precise, IdList* out);

const auto kDoMove = reinterpret_cast<DoMoveFn>(0x0050E36A);
const auto kSetTactic = reinterpret_cast<SetTacticFn>(0x004F7ECD);
const auto kIdle = reinterpret_cast<IdleFn>(0x0044F1A7);
const auto kIsEnemy = reinterpret_cast<IsEnemyFn>(0x00484D2D);
const auto kIsAbstractIndex = reinterpret_cast<IsAbstractIndexFn>(0x0044CAC4);
const auto kIsBuilt = reinterpret_cast<IsBuiltFn>(0x0044DDB4);
const auto kUnitsNear = reinterpret_cast<UnitsNearFn>(0x004A1C55);

std::wstring g_scoutName = L"AutoScout";
std::wstring g_returnName;
bool g_log = false;
bool g_avoid = true;
bool g_back = true;
IdList g_found = {nullptr, 0, 0};  // FUN_004A1C55's output, reused
bool g_switchOff = false;
int g_logLines = 0;

template <typename T>
T Field(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

void Note(const wchar_t* format, ...);

const char* World() {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  return game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
}

const char* Database() {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  return game == nullptr ? nullptr : Field<const char*>(game, 0x140);
}

char* UnitById(const char* world, std::int32_t id) {
  if (id < 0 || (id & 0x3FFFF) >= Field<std::int32_t>(world, 0x10)) {
    return nullptr;
  }
  char* unit = Field<char* const*>(world, 0x0C)[id & 0x3FFFF];
  return unit != nullptr && Field<std::int32_t>(unit, 0x10) == id ? unit : nullptr;
}

std::int32_t OwnerId(const char* unit) {
  const char* player = Field<const char*>(unit, 0x44);
  return player == nullptr ? -1 : Field<std::int32_t>(player, 0);
}

std::int32_t ProtoId(const char* unit) {
  const char* proto = Field<const char*>(unit, 0x5C);
  return proto == nullptr ? -1 : Field<std::int32_t>(proto, 8);
}

bool Alive(const char* unit) {
  const auto alive = reinterpret_cast<AliveFn>(Field<const void* const*>(unit, 0)[0xA4 / 4]);
  return alive(unit);
}

// ---- tactic names ----------------------------------------------------------------------------------------------

// The database's tactic names, [db+1FF0h] (count +1FF4h): the IDs a tactic's +8 holds (0x5E0CA6 looks one up).
std::int32_t g_scoutId = -1;
std::int32_t g_returnId = -1;

// What a proto's actions reach: the longest range of an action with ranged or siege damage (the damage record
// [action+24h], its type byte +5: 0 hand), of any action with damage, and whether it has one. The proto's actions are
// [[proto+44h]+1Ch] (count +20h); an action's ranges [action+18h] (16-byte entries, count [action+1Ch], +8 the
// maximum). A cache by proto (the player's copy), emptied when the data changes.
struct Reach {
  float ranged = 0.0f;
  float any = 0.0f;
  bool attacks = false;
};
std::unordered_map<const char*, Reach> g_reach;

Reach ReachOf(const char* proto) {
  const auto found = g_reach.find(proto);
  if (found != g_reach.end()) {
    return found->second;
  }
  Reach reach;
  const char* data = proto == nullptr ? nullptr : Field<const char*>(proto, 0x44);
  const char* const* actions = data == nullptr ? nullptr : Field<const char* const*>(data, 0x1C);
  const std::int32_t count = data == nullptr ? 0 : Field<std::int32_t>(data, 0x20);
  for (std::int32_t i = 0; actions != nullptr && i < count; ++i) {
    const char* action = actions[i];
    const char* damage = action == nullptr ? nullptr : Field<const char*>(action, 0x24);
    if (damage == nullptr) {
      continue;
    }
    reach.attacks = true;
    const char* ranges = Field<const char*>(action, 0x18);
    const std::int32_t entries = Field<std::int32_t>(action, 0x1C);
    float longest = 0.0f;
    for (std::int32_t k = 0; ranges != nullptr && k < entries && k < 16; ++k) {
      longest = std::max(longest, Field<float>(ranges, 16u * k + 8));
    }
    reach.any = std::max(reach.any, longest);
    if (Field<std::uint8_t>(damage, 5) != 0) {
      reach.ranged = std::max(reach.ranged, longest);
    }
  }
  g_reach.emplace(proto, reach);
  return reach;
}
const char* g_namesDb = nullptr;
std::int32_t g_namesCount = -1;

std::int32_t FindName(const char* db, const std::wstring& name) {
  const char* names = Field<const char*>(db, 0x1FF0);
  const std::int32_t count = Field<std::int32_t>(db, 0x1FF4);
  for (std::int32_t i = 0; names != nullptr && i < count; ++i) {
    const wchar_t* text = Field<const wchar_t*>(names, 4 * i);
    if (text != nullptr && _wcsicmp(text, name.c_str()) == 0) {
      return i;
    }
  }
  return -1;
}

void ResolveNames() {
  const char* db = Database();
  if (db == nullptr) {
    return;
  }
  const std::int32_t count = Field<std::int32_t>(db, 0x1FF4);
  if (db == g_namesDb && count == g_namesCount) {
    return;
  }
  g_namesDb = db;
  g_namesCount = count;
  g_reach.clear();  // the protos of the previous data are gone
  g_scoutId = FindName(db, g_scoutName);
  g_returnId = g_returnName.empty() ? -1 : FindName(db, g_returnName);
  Note(L"autoScout: %d tactic names; '%ls' is name %d%ls", count, g_scoutName.c_str(), g_scoutId,
       g_returnName.empty() ? L"" : (std::wstring(L", '") + g_returnName + L"' is name " +
                                     std::to_wstring(g_returnId)).c_str());
}

// The unit's tactics: the action set [proto+44h], its tactics +10h (count +14h); the current index [mgr+A8h].
std::int32_t TacticNameAt(const char* set, std::int32_t index) {
  if (set == nullptr || index < 0 || index >= Field<std::int32_t>(set, 0x14)) {
    return -1;
  }
  const char* tactic = Field<const char* const*>(set, 0x10)[index];
  return tactic == nullptr ? -1 : Field<std::int32_t>(tactic, 8);
}

bool Scouting(const char* unit) {
  if (g_scoutId < 0) {
    return false;
  }
  const char* mgr = Field<const char*>(unit, 0x58);
  const char* proto = Field<const char*>(unit, 0x5C);
  if (mgr == nullptr || proto == nullptr) {
    return false;
  }
  return TacticNameAt(Field<const char*>(proto, 0x44), Field<std::int32_t>(mgr, 0xA8)) == g_scoutId;
}

// The tactic a scout goes back to: ReturnTactic when the unit has it, else the first one that is not the scouting one.
std::int32_t ReturnIndex(const char* unit) {
  const char* set = Field<const char*>(Field<const char*>(unit, 0x5C), 0x44);
  if (set == nullptr) {
    return -1;
  }
  const std::int32_t count = Field<std::int32_t>(set, 0x14);
  if (g_returnId >= 0) {
    for (std::int32_t i = 0; i < count; ++i) {
      if (TacticNameAt(set, i) == g_returnId) {
        return i;
      }
    }
  }
  for (std::int32_t i = 0; i < count; ++i) {
    const std::int32_t name = TacticNameAt(set, i);
    if (name >= 0 && name != g_scoutId) {
      return i;
    }
  }
  return -1;
}

// ---- the grid --------------------------------------------------------------------------------------------------

enum Move { kLand = 0, kWater = 1, kAir = 2 };

struct Map {
  uhc::WorldRef world;
  std::int32_t w = 0, h = 0;  // cells: x < w, z < h, index x * h + z
  float inv = 0.0f;           // cells per world unit, [terrain+1Ch]
  std::int32_t bw = 0, bh = 0;
  std::vector<std::uint8_t> water;              // per cell
  std::vector<std::int32_t> standCell[3];       // per block and movement: the cell nearest its centre one can stand on
};

Map g_map;

struct Circle {
  float x = 0.0f, z = 0.0f, r = 0.0f;  // metres
};

struct Zone {
  Circle circle;
  std::uint32_t until = 0;  // game time
};

struct PlayerGrid {
  std::vector<std::int32_t> unexploredCell[3];  // per block and movement: an unexplored cell one can stand on, or -1
  std::vector<std::uint8_t> visible;            // per block: a cell of it is visible now
  std::vector<std::uint32_t> lastSeen;          // per block: the game time it was last visible
  std::int32_t unexplored = 0;                  // cells
  std::map<std::int32_t, Circle> threats;       // avoid: the enemy buildings that shoot it has seen, by unit ID
  std::vector<Zone> zones;                      // back: where its scouts were hit, in the order they were
  std::vector<Circle> circles;                  // both, this scan
  std::vector<std::uint8_t> unsafe;             // per block: inside a circle
  bool fresh = true;                            // no scan yet since the tables were built: explored counts as seen
};

std::map<std::int32_t, PlayerGrid> g_grids;

struct Scout {
  std::int32_t cell = -1;    // target cell
  std::int32_t block = -1;
  bool revisit = false;      // the target is a seen block, not an unexplored one
  std::uint32_t orderTime = 0;
  std::int32_t actionId = 0;
  bool interrupted = false;      // another action took over since the order
  bool moved = false;            // a heading is known
  float lastX = 0.0f, lastZ = 0.0f, headX = 0.0f, headZ = 0.0f;
  std::set<std::int32_t> given;  // blocks this unit could not reach
  float hp = -1.0f;              // back: its hit points at the last scan
  bool retreat = false;          // back: its move is the back-off, not a target
  std::uint32_t backoffUntil = 0;
};

std::map<std::int32_t, Scout> g_scouts;
std::uint32_t g_lastScan = 0;
std::uint32_t g_lastTime = 0;
uhc::WorldRef g_lastWorld;

std::int32_t BlockOf(std::int32_t cell) {
  const std::int32_t x = cell / g_map.h;
  const std::int32_t z = cell % g_map.h;
  return (x / kBlock) * g_map.bh + z / kBlock;
}

bool CanStand(std::int32_t cell, int move) {
  if (move == kAir) {
    return true;
  }
  return (g_map.water[cell] != 0) == (move == kWater);
}

bool BuildMap(const char* world) {
  const char* vm = Field<const char*>(world, 0x250);
  const char* terrain = Field<const char*>(world, 0x88);
  if (vm == nullptr || terrain == nullptr || Field<const void*>(vm, 0x20) == nullptr) {
    return false;
  }
  const std::int32_t w = Field<std::int32_t>(vm, 0x14);
  const std::int32_t h = Field<std::int32_t>(vm, 0x18);
  const float inv = Field<float>(terrain, 0x1C);
  if (w <= 0 || h <= 0 || w > 4096 || h > 4096 || !(inv > 0.0f)) {
    return false;
  }
  if (g_map.world == world && g_map.w == w && g_map.h == h) {
    return true;
  }
  g_map = Map{};
  g_map.world = world;
  g_map.w = w;
  g_map.h = h;
  g_map.inv = inv;
  g_map.bw = (w + kBlock - 1) / kBlock;
  g_map.bh = (h + kBlock - 1) / kBlock;
  g_map.water.assign(static_cast<std::size_t>(w) * h, 0);
  const auto water = reinterpret_cast<WaterFn>(Field<const void* const*>(terrain, 0)[0x194 / 4]);
  std::int32_t wet = 0;
  for (std::int32_t x = 0; x < w; ++x) {
    for (std::int32_t z = 0; z < h; ++z) {
      if (water(terrain, x, z) != 0xFF) {
        g_map.water[x * h + z] = 1;
        ++wet;
      }
    }
  }
  const std::size_t blocks = static_cast<std::size_t>(g_map.bw) * g_map.bh;
  for (int move = 0; move < 3; ++move) {
    g_map.standCell[move].assign(blocks, -1);
    for (std::int32_t bx = 0; bx < g_map.bw; ++bx) {
      for (std::int32_t bz = 0; bz < g_map.bh; ++bz) {
        const float cx = bx * kBlock + kBlock / 2.0f;
        const float cz = bz * kBlock + kBlock / 2.0f;
        float best = 1e30f;
        for (std::int32_t x = bx * kBlock; x < std::min(w, (bx + 1) * kBlock); ++x) {
          for (std::int32_t z = bz * kBlock; z < std::min(h, (bz + 1) * kBlock); ++z) {
            const std::int32_t cell = x * h + z;
            const float d = (x + 0.5f - cx) * (x + 0.5f - cx) + (z + 0.5f - cz) * (z + 0.5f - cz);
            if (CanStand(cell, move) && d < best) {
              best = d;
              g_map.standCell[move][bx * g_map.bh + bz] = cell;
            }
          }
        }
      }
    }
  }
  g_grids.clear();
  Note(L"autoScout: map of %d x %d cells (%.2f per metre), %d water cells, %d x %d blocks", w, h,
       static_cast<double>(inv), wet, g_map.bw, g_map.bh);
  return true;
}

// The player's grid in blocks, from the visibility cells.
void Summarize(const char* world, std::int32_t player, std::uint32_t now) {
  PlayerGrid& grid = g_grids[player];
  const std::size_t blocks = static_cast<std::size_t>(g_map.bw) * g_map.bh;
  if (grid.lastSeen.size() != blocks) {
    grid.lastSeen.assign(blocks, 0);
  }
  grid.visible.assign(blocks, 0);
  for (auto& cells : grid.unexploredCell) {
    cells.assign(blocks, -1);
  }
  grid.unexplored = 0;
  const std::int32_t masks = Field<std::int32_t>(world, 0x2DC);
  if (player >= masks) {
    return;
  }
  const std::uint32_t mask = Field<const std::uint32_t*>(world, 0x2D8)[player];
  const std::uint32_t* cells = Field<const std::uint32_t*>(Field<const char*>(world, 0x250), 0x20);
  const std::int32_t w = g_map.w;
  const std::int32_t h = g_map.h;
  for (std::int32_t x = 0; x < w; ++x) {
    const std::int32_t bx = x / kBlock;
    for (std::int32_t z = 0; z < h; ++z) {
      const std::int32_t cell = x * h + z;
      const std::uint32_t bits = cells[cell] & mask;
      const std::int32_t block = bx * g_map.bh + z / kBlock;
      if ((bits & 0xFFFF0000u) != 0) {
        grid.visible[block] = 1;
      }
      if ((bits & 0xFFFFu) != 0) {
        continue;
      }
      ++grid.unexplored;
      for (int move = 0; move < 3; ++move) {
        if (grid.unexploredCell[move][block] < 0 && CanStand(cell, move)) {
          grid.unexploredCell[move][block] = cell;
        }
      }
    }
  }
  for (std::size_t b = 0; b < blocks; ++b) {
    if (grid.visible[b] != 0) {
      grid.lastSeen[b] = now;
    }
  }
}

bool Explored(const char* world, std::int32_t player, std::int32_t cell) {
  if (player >= Field<std::int32_t>(world, 0x2DC)) {
    return true;
  }
  const std::uint32_t mask = Field<const std::uint32_t*>(world, 0x2D8)[player];
  const std::uint32_t* cells = Field<const std::uint32_t*>(Field<const char*>(world, 0x250), 0x20);
  return (cells[cell] & mask & 0xFFFFu) != 0;
}

Vec3 CellPoint(std::int32_t cell, float y) {
  return Vec3{(cell / g_map.h + 0.5f) / g_map.inv, y, (cell % g_map.h + 0.5f) / g_map.inv};
}

int MoveOf(const char* unit) {
  switch (Field<std::uint8_t>(Field<const char*>(unit, 0x5C), 0x1D2)) {
    case 2:
      return kWater;
    case 4:
      return kAir;
    default:
      return kLand;
  }
}

const wchar_t* MoveName(int move) { return move == kAir ? L"air" : move == kWater ? L"water" : L"land"; }

// ---- danger ----------------------------------------------------------------------------------------------------

const char* PlayerAt(const char* world, std::int32_t id) {
  return id < 0 || id >= Field<std::int32_t>(world, 0x5C) ? nullptr : Field<const char* const*>(world, 0x58)[id];
}

// The cell of a point in metres, clamped to the map.
std::int32_t CellAt(float x, float z) {
  const std::int32_t cx = std::clamp(static_cast<std::int32_t>(x * g_map.inv), 0, g_map.w - 1);
  const std::int32_t cz = std::clamp(static_cast<std::int32_t>(z * g_map.inv), 0, g_map.h - 1);
  return cx * g_map.h + cz;
}

// The player's bits of a cell: low half explored, high half visible now.
std::uint32_t CellBits(const char* world, std::int32_t player, std::int32_t cell) {
  if (player >= Field<std::int32_t>(world, 0x2DC)) {
    return 0;
  }
  const std::uint32_t mask = Field<const std::uint32_t*>(world, 0x2D8)[player];
  return Field<const std::uint32_t*>(Field<const char*>(world, 0x250), 0x20)[cell] & mask;
}

bool Inside(const Circle& c, float x, float z) { return std::hypot(x - c.x, z - c.z) < c.r; }

// Whether the segment from a to b passes through the circle.
bool Crosses(const Circle& c, float ax, float az, float bx, float bz) {
  const float dx = bx - ax, dz = bz - az;
  const float len2 = dx * dx + dz * dz;
  float t = len2 > 1e-6f ? ((c.x - ax) * dx + (c.z - az) * dz) / len2 : 0.0f;
  t = std::clamp(t, 0.0f, 1.0f);
  return Inside(c, ax + t * dx, az + t * dz);
}

// avoid: forgets the dead, then remembers the enemy buildings with a ranged attack the player sees now.
void Discover(const char* world, std::int32_t player, PlayerGrid& grid) {
  for (auto it = grid.threats.begin(); it != grid.threats.end();) {
    const char* unit = UnitById(world, it->first);
    it = unit == nullptr || !Alive(unit) ? grid.threats.erase(it) : std::next(it);
  }
  const std::int32_t players = Field<std::int32_t>(world, 0x5C);
  for (std::int32_t q = 1; q < players; ++q) {
    const char* other = PlayerAt(world, q);
    if (q == player || other == nullptr || !kIsEnemy(other, player)) {
      continue;
    }
    const std::int32_t* ids = Field<const std::int32_t*>(other, 0xF8);
    const std::int32_t count = Field<std::int32_t>(other, 0xFC);
    for (std::int32_t i = 0; ids != nullptr && i < count; ++i) {
      if (grid.threats.count(ids[i]) != 0) {
        continue;
      }
      const char* unit = UnitById(world, ids[i]);
      const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
      if (proto == nullptr || OwnerId(unit) != q || !kIsAbstractIndex(proto, kBuildingIndex)) {
        continue;
      }
      const Reach reach = ReachOf(proto);
      if (!(reach.ranged > 0.0f) || !Alive(unit) || !kIsBuilt(unit)) {
        continue;
      }
      const float x = Field<float>(unit, 0x14);
      const float z = Field<float>(unit, 0x1C);
      const std::uint32_t bits = CellBits(world, player, CellAt(x, z));
      if ((bits & (grid.fresh ? 0xFFFFu : 0xFFFF0000u)) == 0) {
        continue;
      }
      grid.threats[ids[i]] = Circle{x, z, reach.ranged + kThreatMargin};
      if (g_log && g_logLines < kMaxLogLines) {
        ++g_logLines;
        uhc::Log(L"autoScout: player %d sees player %d's unit %d (proto %d) at (%.1f, %.1f), range %.1f: avoided within %.1f m",
                 player, q, ids[i], ProtoId(unit), static_cast<double>(x), static_cast<double>(z),
                 static_cast<double>(reach.ranged), static_cast<double>(reach.ranged + kThreatMargin));
      }
    }
  }
  grid.fresh = false;
}

// The circles of this scan and the blocks they cover (a block whose centre is within a circle's radius plus half a
// block side).
void MarkUnsafe(PlayerGrid& grid, std::uint32_t now) {
  grid.zones.erase(std::remove_if(grid.zones.begin(), grid.zones.end(), [now](const Zone& z) { return z.until <= now; }),
                   grid.zones.end());
  grid.circles.clear();
  for (const auto& [id, circle] : grid.threats) {
    grid.circles.push_back(circle);
  }
  for (const Zone& zone : grid.zones) {
    grid.circles.push_back(zone.circle);
  }
  grid.unsafe.assign(static_cast<std::size_t>(g_map.bw) * g_map.bh, 0);
  const float side = kBlock / g_map.inv;  // metres
  for (const Circle& c : grid.circles) {
    const float reach = c.r + side * 0.5f;
    const std::int32_t bx0 = std::max(0, static_cast<std::int32_t>((c.x - reach) / side));
    const std::int32_t bx1 = std::min(g_map.bw - 1, static_cast<std::int32_t>((c.x + reach) / side));
    const std::int32_t bz0 = std::max(0, static_cast<std::int32_t>((c.z - reach) / side));
    const std::int32_t bz1 = std::min(g_map.bh - 1, static_cast<std::int32_t>((c.z + reach) / side));
    for (std::int32_t bx = bx0; bx <= bx1; ++bx) {
      for (std::int32_t bz = bz0; bz <= bz1; ++bz) {
        if (std::hypot((bx + 0.5f) * side - c.x, (bz + 0.5f) * side - c.z) < reach) {
          grid.unsafe[bx * g_map.bh + bz] = 1;
        }
      }
    }
  }
}

bool Unsafe(const PlayerGrid& grid, std::int32_t block) {
  return block >= 0 && static_cast<std::size_t>(block) < grid.unsafe.size() && grid.unsafe[block] != 0;
}

// Whether the straight line from the unit to the cell crosses a circle; for a circle the unit is inside already,
// whether it passes nearer its centre than the unit is now (it goes deeper instead of out).
bool LineCrosses(const PlayerGrid& grid, float ux, float uz, std::int32_t cell) {
  const Vec3 p = CellPoint(cell, 0.0f);
  for (const Circle& c : grid.circles) {
    const float now = std::hypot(ux - c.x, uz - c.z);
    if (now >= c.r) {
      if (Crosses(c, ux, uz, p.x, p.z)) {
        return true;
      }
    } else if (Crosses(Circle{c.x, c.z, now - 1.0f}, ux, uz, p.x, p.z)) {
      return true;
    }
  }
  return false;
}

// The target for a scout: the nearest unexplored cell it can stand on, in a block no other scout of the player
// holds and it has not given up; else the reachable block not visible now that was seen longest ago.
bool PickTarget(const char* world, std::int32_t player, const char* unit, Scout& scout,
                const std::set<std::int32_t>& taken, const PlayerGrid& grid) {
  const int move = MoveOf(unit);
  const float ux = Field<float>(unit, 0x14) * g_map.inv;
  const float uz = Field<float>(unit, 0x1C) * g_map.inv;
  const std::size_t blocks = grid.visible.size();
  // The squared distance in cells, up to 4.8 times more for a cell behind the unit's heading: a scout keeps going
  // the way it goes rather than zigzag between two frontiers.
  auto distance = [&](std::int32_t cell) {
    const float dx = cell / g_map.h + 0.5f - ux;
    const float dz = cell % g_map.h + 0.5f - uz;
    const float d2 = dx * dx + dz * dz;
    if (!scout.moved || d2 < 1e-6f) {
      return d2;
    }
    const float bias = 1.6f - 0.6f * (dx * scout.headX + dz * scout.headZ) / std::sqrt(d2);
    return d2 * bias * bias;
  };
  std::int32_t best = -1;
  float bestDistance = 0.0f;
  std::int32_t crossing = -1;  // the best target whose straight line crosses a danger circle: only when none is clear
  float crossingDistance = 0.0f;
  const float mx = Field<float>(unit, 0x14);
  const float mz = Field<float>(unit, 0x1C);
  for (std::size_t b = 0; b < blocks; ++b) {
    const std::int32_t cell = grid.unexploredCell[move][b];
    if (cell < 0 || taken.count(static_cast<std::int32_t>(b)) != 0 || scout.given.count(static_cast<std::int32_t>(b)) != 0 ||
        Unsafe(grid, static_cast<std::int32_t>(b))) {
      continue;
    }
    const float d = distance(cell);
    if (best >= 0 && d >= bestDistance) {
      continue;  // a clear target is nearer: a crossing one is never taken then
    }
    if (!grid.circles.empty() && LineCrosses(grid, mx, mz, cell)) {
      if (crossing < 0 || d < crossingDistance) {
        crossing = cell;
        crossingDistance = d;
      }
    } else if (best < 0 || d < bestDistance) {
      best = cell;
      bestDistance = d;
    }
  }
  // The nearest unexplored cell of a block it can stand on.
  auto unexplored = [&](std::int32_t first) {
    const std::int32_t block = BlockOf(first);
    const std::int32_t bx = block / g_map.bh;
    const std::int32_t bz = block % g_map.bh;
    std::int32_t cellBest = first;
    float nearest = distance(first);
    for (std::int32_t x = bx * kBlock; x < std::min(g_map.w, (bx + 1) * kBlock); ++x) {
      for (std::int32_t z = bz * kBlock; z < std::min(g_map.h, (bz + 1) * kBlock); ++z) {
        const std::int32_t cell = x * g_map.h + z;
        if (CanStand(cell, move) && !Explored(world, player, cell) && distance(cell) < nearest) {
          nearest = distance(cell);
          cellBest = cell;
        }
      }
    }
    scout.cell = cellBest;
    scout.block = block;
    scout.revisit = false;
    return true;
  };
  if (best >= 0) {
    return unexplored(best);
  }
  // Then the block not visible now that was seen longest ago (the nearest first among equals), by a clear line; then
  // an unexplored target whose line crosses danger; then a seen one whose line does.
  std::int32_t revisit = -1, revisitCrossing = -1;
  std::uint32_t oldest = 0, oldestCrossing = 0;
  float revisitDistance = 0.0f, revisitCrossingDistance = 0.0f;
  for (std::size_t b = 0; b < blocks; ++b) {
    const std::int32_t cell = g_map.standCell[move][b];
    if (cell < 0 || grid.visible[b] != 0 || taken.count(static_cast<std::int32_t>(b)) != 0 ||
        scout.given.count(static_cast<std::int32_t>(b)) != 0 || Unsafe(grid, static_cast<std::int32_t>(b))) {
      continue;
    }
    const float d = distance(cell);
    const bool crosses = !grid.circles.empty() && LineCrosses(grid, mx, mz, cell);
    std::int32_t& pick = crosses ? revisitCrossing : revisit;
    std::uint32_t& seen = crosses ? oldestCrossing : oldest;
    float& pickDistance = crosses ? revisitCrossingDistance : revisitDistance;
    if (pick < 0 || grid.lastSeen[b] < seen || (grid.lastSeen[b] == seen && d < pickDistance)) {
      pick = cell;
      seen = grid.lastSeen[b];
      pickDistance = d;
    }
  }
  if (revisit < 0 && crossing >= 0) {
    return unexplored(crossing);
  }
  if (revisit < 0) {
    revisit = revisitCrossing;
  }
  if (revisit < 0) {
    if (!scout.given.empty()) {
      scout.given.clear();  // everything was given up: try them again on the next scan
    }
    return false;
  }
  scout.cell = revisit;
  scout.block = BlockOf(revisit);
  scout.revisit = true;
  return true;
}

// The action manager's anchor [mgr+7Ch] (x, y, z), where its leash 0x489B15 walks a unit back to when its current
// action has no order and it strays too far (0x489C34 -> 0x50E50E: a move with tolerance 1.0). A scout's anchor
// follows it, so a unit that stops scouting stays where it is instead of walking back to where it was last ordered.
void SetAnchor(char* unit) {
  char* mgr = Field<char*>(unit, 0x58);
  for (std::uint32_t i = 0; i < 3; ++i) {
    *reinterpret_cast<float*>(mgr + 0x7C + 4 * i) = Field<float>(unit, 0x14 + 4 * i);
  }
}

std::int32_t CurrentActionId(const char* mgr) {
  const char* action = Field<const char*>(mgr, 0x24);
  return action == nullptr ? 0 : Field<std::int32_t>(action, 8);
}

void Order(const char* world, char* unit, std::int32_t id, std::int32_t player, Scout& scout,
           std::set<std::int32_t>& taken, const PlayerGrid& grid, std::uint32_t now) {
  char* mgr = Field<char*>(unit, 0x58);
  for (int tries = 0; tries < kMaxTries; ++tries) {
    if (!PickTarget(world, player, unit, scout, taken, grid)) {
      scout.cell = -1;
      return;
    }
    const Vec3 point = CellPoint(scout.cell, Field<float>(unit, 0x18));
    // a4 = 1 sets the move action's flag 17h, which the action manager's leash 0x489B15 honours (0x4B95E4): without
    // it the unit is walked back to its anchor [mgr+7Ch] every few seconds.
    const bool ok = kDoMove(mgr, &point, 0.1f, 0, 1, -1, 0, 0, -1, -1, -1.0f);
    if (g_log && g_logLines < kMaxLogLines) {
      ++g_logLines;
      uhc::Log(L"autoScout: unit %d (proto %d, player %d, %ls) at (%.1f, %.1f) -> %ls cell (%.1f, %.1f), block %d: %ls",
               id, ProtoId(unit), player, MoveName(MoveOf(unit)), static_cast<double>(Field<float>(unit, 0x14)),
               static_cast<double>(Field<float>(unit, 0x1C)), scout.revisit ? L"seen" : L"unexplored",
               static_cast<double>(point.x), static_cast<double>(point.z), scout.block, ok ? L"ordered" : L"refused");
    }
    if (ok) {
      scout.orderTime = now;
      scout.actionId = CurrentActionId(mgr);
      scout.interrupted = false;
      taken.insert(scout.block);
      return;
    }
    scout.given.insert(scout.block);
    scout.cell = -1;
  }
}

// back: the scout moves `meters` away from (ax, az), the first of seven headings (straight away, then 35 degrees
// either side, wider each time) that ends on the map, on ground it can stand on, outside every danger circle; else
// the first that it can stand on. False when none is.
bool Retreat(char* unit, std::int32_t id, const PlayerGrid& grid, Scout& scout, float ax, float az, float meters,
             std::uint32_t now) {
  const float x = Field<float>(unit, 0x14);
  const float z = Field<float>(unit, 0x1C);
  float dx = x - ax, dz = z - az;
  float len = std::hypot(dx, dz);
  if (len < 0.5f) {
    if (!scout.moved) {
      return false;
    }
    dx = -scout.headX;  // hit by something on top of it: back the way it came
    dz = -scout.headZ;
    len = 1.0f;
  }
  dx /= len;
  dz /= len;
  const int move = MoveOf(unit);
  const float width = g_map.w / g_map.inv, height = g_map.h / g_map.inv;
  const float angles[] = {0.0f, 35.0f, -35.0f, 70.0f, -70.0f, 105.0f, -105.0f};
  std::int32_t fallback = -1;
  Vec3 point{0.0f, Field<float>(unit, 0x18), 0.0f};
  bool found = false;
  for (const float degrees : angles) {
    const float a = degrees * 3.14159265f / 180.0f;
    const float px = x + meters * (dx * std::cos(a) - dz * std::sin(a));
    const float pz = z + meters * (dx * std::sin(a) + dz * std::cos(a));
    if (px < 1.0f || pz < 1.0f || px > width - 1.0f || pz > height - 1.0f) {
      continue;
    }
    const std::int32_t cell = CellAt(px, pz);
    if (!CanStand(cell, move)) {
      continue;
    }
    bool safe = true;
    for (const Circle& c : grid.circles) {
      safe = safe && !Inside(c, px, pz);
    }
    if (safe) {
      point.x = px;
      point.z = pz;
      found = true;
      break;
    }
    if (fallback < 0) {
      fallback = cell;
      point.x = px;
      point.z = pz;
    }
  }
  if (!found && fallback < 0) {
    return false;
  }
  char* mgr = Field<char*>(unit, 0x58);
  const bool ok = kDoMove(mgr, &point, 0.5f, 0, 1, -1, 0, 0, -1, -1, -1.0f);
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    uhc::Log(L"autoScout: unit %d backs off from (%.1f, %.1f) to (%.1f, %.1f): %ls", id, static_cast<double>(x),
             static_cast<double>(z), static_cast<double>(point.x), static_cast<double>(point.z), ok ? L"ordered" : L"refused");
  }
  if (!ok) {
    return false;
  }
  scout.retreat = true;
  scout.orderTime = now;
  scout.actionId = CurrentActionId(mgr);
  scout.interrupted = false;
  return true;
}

// back: the scout lost hit points since the last scan. Its attacker is taken to be the nearest unit within
// kAttackerSearch that has an attack and whose owner is Gaia or at war with the scout's player (ties: the lower ID).
void OnHit(const char* world, char* unit, std::int32_t id, std::int32_t player, Scout& scout, std::set<std::int32_t>& taken,
           PlayerGrid& grid, std::uint32_t now, bool free) {
  const float x = Field<float>(unit, 0x14);
  const float z = Field<float>(unit, 0x1C);
  const float point[3] = {x, Field<float>(unit, 0x18), z};
  const char* me = PlayerAt(world, player);
  std::int32_t attacker = -1;
  float attackerDistance = 0.0f, ax = x, az = z, reachOfAttacker = 0.0f;
  kUnitsNear(world, point, kAttackerSearch, 1, &g_found);
  for (std::int32_t i = 0; i < g_found.count && g_found.data != nullptr; ++i) {
    const std::int32_t otherId = g_found.data[i];
    const char* other = UnitById(world, otherId);
    const std::int32_t owner = other == nullptr ? -1 : OwnerId(other);
    if (other == nullptr || owner < 0 || owner == player || !Alive(other)) {
      continue;
    }
    const char* ownerPlayer = PlayerAt(world, owner);
    if (owner != 0 && (ownerPlayer == nullptr || me == nullptr || !kIsEnemy(ownerPlayer, player))) {
      continue;
    }
    const Reach reach = ReachOf(Field<const char*>(other, 0x5C));
    if (!reach.attacks) {
      continue;
    }
    const float d = std::hypot(Field<float>(other, 0x14) - x, Field<float>(other, 0x1C) - z);
    if (attacker < 0 || d < attackerDistance || (d == attackerDistance && otherId < attacker)) {
      attacker = otherId;
      attackerDistance = d;
      ax = Field<float>(other, 0x14);
      az = Field<float>(other, 0x1C);
      reachOfAttacker = reach.any;
    }
  }
  const Circle circle{ax, az, (attacker >= 0 ? std::max(reachOfAttacker, 6.0f) : 8.0f) + kDangerMargin};
  bool refreshed = false;
  for (Zone& zone : grid.zones) {
    if (std::hypot(zone.circle.x - ax, zone.circle.z - az) < 6.0f) {
      zone.circle = circle;
      zone.until = now + kDangerMs;
      refreshed = true;
    }
  }
  if (!refreshed) {
    if (grid.zones.size() >= kMaxZones) {
      grid.zones.erase(grid.zones.begin());  // the oldest
    }
    grid.zones.push_back(Zone{circle, now + kDangerMs});
  }
  MarkUnsafe(grid, now);
  if (scout.cell >= 0) {
    taken.erase(scout.block);
    scout.cell = -1;
  }
  scout.backoffUntil = now + kBackoffMs;
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    if (attacker >= 0) {
      uhc::Log(L"autoScout: unit %d hit at (%.1f, %.1f): unit %d (proto %d, player %d) %.1f m away; danger %.1f m around it for %u s",
               id, static_cast<double>(x), static_cast<double>(z), attacker, ProtoId(UnitById(world, attacker)),
               OwnerId(UnitById(world, attacker)), static_cast<double>(attackerDistance), static_cast<double>(circle.r),
               kDangerMs / 1000);
    } else {
      uhc::Log(L"autoScout: unit %d hit at (%.1f, %.1f), no attacker in sight; danger %.1f m around it for %u s", id,
               static_cast<double>(x), static_cast<double>(z), static_cast<double>(circle.r), kDangerMs / 1000);
    }
  }
  if (free) {
    // Far enough to leave the attacker's reach with a margin: at least kBackoffMeters, at most kMaxBackoffMeters.
    const float wanted = attacker >= 0 ? std::max(reachOfAttacker, 6.0f) + 10.0f - attackerDistance : 0.0f;
    Retreat(unit, id, grid, scout, ax, az, std::clamp(wanted, kBackoffMeters, kMaxBackoffMeters), now);
  }
}

void Forget() {
  g_scouts.clear();
  g_grids.clear();
  g_map = Map{};
  g_lastScan = 0;
}

void Scan(char* world, std::uint32_t now);

void Tick(char* world, std::int32_t) {
  if (world != World()) {
    return;
  }
  const std::uint32_t now = Field<std::uint32_t>(world, 0x108);
  if (world != g_lastWorld || now < g_lastTime) {
    Forget();
    g_lastWorld = world;
  }
  g_lastTime = now;
  if (now - g_lastScan < kScanMs && g_lastScan != 0) {
    return;
  }
  g_lastScan = now == 0 ? 1 : now;
  if (!g_log) {
    Scan(world, now);
    return;
  }
  // With log: the cost of the scans, every 120 of them (a real clock, for the log only: it feeds nothing back).
  static int scans = 0;
  static double total = 0.0, longest = 0.0;
  const auto start = std::chrono::steady_clock::now();
  Scan(world, now);
  const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count();
  total += us;
  longest = std::max(longest, us);
  if (++scans == 120) {
    uhc::Log(L"autoScout: 120 scans, %.0f us on average, %.0f us the longest, %zu scout(s), %d x %d cells",
             total / scans, longest, g_scouts.size(), g_map.w, g_map.h);
    scans = 0;
    total = longest = 0.0;
  }
}

void Scan(char* world, std::uint32_t now) {
  ResolveNames();
  if (g_scoutId < 0 || !BuildMap(world)) {
    return;
  }

  // The scouts, by player then by ID.
  std::map<std::int32_t, std::vector<std::int32_t>> scouts;
  const std::int32_t players = Field<std::int32_t>(world, 0x5C);
  for (std::int32_t p = 1; p < players; ++p) {
    const char* player = Field<const char* const*>(world, 0x58)[p];
    if (player == nullptr) {
      continue;
    }
    const std::int32_t* ids = Field<const std::int32_t*>(player, 0xF8);
    const std::int32_t count = Field<std::int32_t>(player, 0xFC);
    for (std::int32_t i = 0; ids != nullptr && i < count; ++i) {
      const char* unit = UnitById(world, ids[i]);
      if (unit != nullptr && OwnerId(unit) == p && Scouting(unit) && Alive(unit)) {
        scouts[p].push_back(ids[i]);
      }
    }
  }
  for (auto& [player, ids] : scouts) {
    std::sort(ids.begin(), ids.end());
  }
  for (auto it = g_scouts.begin(); it != g_scouts.end();) {
    const char* unit = UnitById(world, it->first);
    const auto list = unit == nullptr ? scouts.end() : scouts.find(OwnerId(unit));
    if (list == scouts.end() || !std::binary_search(list->second.begin(), list->second.end(), it->first)) {
      it = g_scouts.erase(it);
    } else {
      ++it;
    }
  }
  for (auto& [player, ids] : scouts) {
    Summarize(world, player, now);
    PlayerGrid& grid = g_grids[player];
    if (g_avoid) {
      Discover(world, player, grid);
    }
    MarkUnsafe(grid, now);
    std::set<std::int32_t> taken;
    for (const std::int32_t id : ids) {
      const auto found = g_scouts.find(id);
      if (found != g_scouts.end() && found->second.cell >= 0) {
        taken.insert(found->second.block);
      }
    }
    for (const std::int32_t id : ids) {
      char* unit = UnitById(world, id);
      if (Field<std::int32_t>(unit, 0x6C) != -1) {
        continue;  // inside another unit
      }
      Scout& scout = g_scouts[id];
      SetAnchor(unit);
      const float x = Field<float>(unit, 0x14);
      const float z = Field<float>(unit, 0x1C);
      const float step = std::hypot(x - scout.lastX, z - scout.lastZ);
      if (step > 1.0f) {
        if (scout.lastX != 0.0f || scout.lastZ != 0.0f) {
          scout.headX = (x - scout.lastX) / step;
          scout.headZ = (z - scout.lastZ) / step;
          scout.moved = true;
        }
        scout.lastX = x;
        scout.lastZ = z;
      }
      const char* mgr = Field<const char*>(unit, 0x58);
      const bool idle = kIdle(mgr);
      const bool ours = !idle && scout.actionId != 0 && CurrentActionId(mgr) == scout.actionId;
      const float hp = Field<float>(unit, 0x64);
      const bool hit = g_back && scout.hp >= 0.0f && hp < scout.hp - 0.01f;
      scout.hp = hp;
      if (hit) {
        // Backs off unless it is already on a fresh back-off; that takes over a stock flee or fight too, which would
        // leave it in range.
        const bool backing = scout.retreat && ours && now - scout.orderTime < kRetreatRepeatMs;
        OnHit(world, unit, id, player, scout, taken, grid, now, !backing);
        continue;
      }
      if (!idle && !ours) {
        scout.interrupted = true;  // another action (a flee, a fight): leave it, scout again once it is idle
        continue;
      }
      if (scout.retreat) {
        if (ours && now < scout.backoffUntil) {
          continue;  // still backing off
        }
        scout.retreat = false;  // done: a new target, away from the danger
      }
      if (scout.cell >= 0 && Unsafe(grid, scout.block)) {
        taken.erase(scout.block);  // its target became dangerous: another one (not given up)
        scout.cell = -1;
      }
      bool order = scout.cell < 0;
      if (scout.cell >= 0) {
        const bool explored = !scout.revisit && Explored(world, player, scout.cell);
        const bool late = now - scout.orderTime > kTargetMs;
        if (explored || (scout.revisit && grid.visible[scout.block] != 0)) {
          order = true;
        } else if (idle && scout.interrupted) {
          order = true;  // it stopped for another reason: the same target is still good
        } else if (idle || late) {
          scout.given.insert(scout.block);  // it stopped short of its target: out of its reach
          if (g_log && g_logLines < kMaxLogLines) {
            ++g_logLines;
            const Vec3 point = CellPoint(scout.cell, 0.0f);
            uhc::Log(L"autoScout: unit %d stopped at (%.1f, %.1f), %.1f m from its target (%.1f, %.1f)%ls: block %d given up",
                     id, static_cast<double>(Field<float>(unit, 0x14)), static_cast<double>(Field<float>(unit, 0x1C)),
                     static_cast<double>(std::hypot(Field<float>(unit, 0x14) - point.x, Field<float>(unit, 0x1C) - point.z)),
                     static_cast<double>(point.x), static_cast<double>(point.z), late ? L" (too long)" : L"",
                     scout.block);
          }
          order = true;
        }
        if (order) {
          taken.erase(scout.block);
          scout.cell = -1;
        }
      }
      if (order) {
        Order(world, unit, id, player, scout, taken, grid, now);
      }
    }
  }
}

void Note(const wchar_t* format, ...) {
  if (!g_log || g_logLines >= kMaxLogLines) {
    return;
  }
  ++g_logLines;
  wchar_t text[512];
  va_list args;
  va_start(args, format);
  _vsnwprintf_s(text, _TRUNCATE, format, args);
  va_end(args);
  uhc::Log(L"%ls", text);
}

}  // namespace

// From the hook at the head of the command execute, on every machine, in the world update: a unit order from the
// owner puts a scout back in its return tactic before the order applies.
extern "C" void __stdcall UhcAutoScoutCommand(const char* command) {
  if (command == nullptr || g_scoutId < 0) {
    return;
  }
  const std::uint8_t type = Field<std::uint8_t>(command, 0x81);
  if (type != 0 && type != 9) {
    return;
  }
  const char* world = World();
  if (world == nullptr) {
    return;
  }
  const std::int32_t player = Field<std::int32_t>(command, 0x20);
  const std::int32_t* ids = Field<const std::int32_t*>(command, 0x40);
  const std::int32_t count = Field<std::int32_t>(command, 0x44);
  for (std::int32_t i = 0; ids != nullptr && i < count; ++i) {
    char* unit = UnitById(world, ids[i]);
    if (unit == nullptr || OwnerId(unit) != player || Field<std::int32_t>(unit, 0x6C) != -1 || !Scouting(unit)) {
      continue;
    }
    const std::int32_t index = ReturnIndex(unit);
    if (index < 0) {
      continue;
    }
    SetAnchor(unit);
    kSetTactic(Field<char*>(unit, 0x58), player, index, -1, 1, -1.0f, 1, 0);
    g_scouts.erase(ids[i]);
    if (g_log && g_logLines < kMaxLogLines) {
      ++g_logLines;
      uhc::Log(L"autoScout: unit %d (proto %d, player %d) got an order (command type %u): back to tactic %d", ids[i],
               ProtoId(unit), player, static_cast<unsigned>(type), index);
    }
  }
}

namespace uhc {

Outcome ApplyAutoScout(const Config& config) {
  const Config::Args* args = config.First("autoScout");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  int names = 0;
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
      continue;
    }
    if (_stricmp(arg.c_str(), "avoid") == 0 || _stricmp(arg.c_str(), "noAvoid") == 0) {
      g_avoid = _stricmp(arg.c_str(), "avoid") == 0;
      continue;
    }
    if (_stricmp(arg.c_str(), "back") == 0 || _stricmp(arg.c_str(), "noBack") == 0) {
      g_back = _stricmp(arg.c_str(), "back") == 0;
      continue;
    }
    const bool valid = !arg.empty() && std::all_of(arg.begin(), arg.end(), [](char c) {
      return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
    });
    if (!valid || names == 2) {
      Log(L"autoScout: bad argument %hs (expected [ScoutTactic [ReturnTactic]] [noAvoid] [noBack] [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
    (names == 0 ? g_scoutName : g_returnName) = std::wstring(arg.begin(), arg.end());
    ++names;
  }
  if (!VerifyAll("autoScout", {&sites::kAutoScoutDoMove, &sites::kAutoScoutSetTactic, &sites::kAutoScoutTacticIndex,
                               &sites::kAutoScoutIdle, &sites::kUnitById, &sites::kPlayerIsEnemy, &sites::kIsAbstractIndex,
                               &sites::kIsBuilt, &sites::kUnitsNearPoint})) {
    return Outcome::kFailed;
  }
  if (Matches(sites::kAutoScoutCmdExecute)) {
    if (!WriteJmp(sites::kAutoScoutCmdExecute.va, reinterpret_cast<const void*>(&UhcAutoScoutCmdHook), 8)) {
      return Outcome::kFailed;
    }
    g_switchOff = true;
  }
  if (!AddWorldTick(&Tick)) {
    return Outcome::kFailed;
  }
  Log(L"autoScout: units in tactic '%ls' explore the map on their own%ls (every player needs the same line)", g_scoutName.c_str(),
      g_returnName.empty() ? L"" : (std::wstring(L"; they go back to '") + g_returnName + L"'").c_str());
  Log(L"autoScout: %ls enemy buildings that shoot; %ls", g_avoid ? L"keeps away from" : L"does not avoid",
      g_back ? L"backs off when hit" : L"does not back off when hit");
  if (!g_switchOff) {
    Log(L"autoScout: limited mode: the command execute head 0x7C8E49 is not stock (another DLL patched it), so an order "
        L"does not switch scouting off; use the Stop-scouting button");
  }
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/autoscout_hooks.asm

```asm
; autoScout (src/features/autoscout.cpp). Entered through a jmp written over the stock code; it leaves
; through an explicit jmp to the verified continuation.
.686
.model flat, c
option casemap :none

include common.inc

UhcAutoScoutCommand PROTO STDCALL command:DWORD

.data
cmdExecuteNext dd 007C8E51h   ; jbe 7C8E85h, after the four instructions this hook re-executes

.code

; Replaces 0x7C8E49..0x7C8E50 (push ecx / push esi / mov esi,ecx / cmp dword [esi+5Ch],5), the head of the
; command execute FUN_007C8E49, thiscall(cmd), called once per command by the world update's command
; processing (0x64D31A, inside 0x490015, called at 0x481BC2): the simulation, on every machine, in the
; same order. On entry ECX = the command. UhcAutoScoutCommand (stdcall, keeps EBX, ESI, EDI, EBP) looks at
; the command first: a unit order (move, attack, garrison, stop) to a unit in the scouting tactic puts that
; unit back in its other tactic before the order applies. Then the stock head runs, and the jbe at
; 0x7C8E51 takes the flags of its cmp.
UhcAutoScoutCmdHook PROC
    TRACE_ONCE "autoScout command (0x7C8E49)"
    push eax
    push ecx
    push edx
    push ecx                        ; the command
    call UhcAutoScoutCommand
    pop edx
    pop ecx
    pop eax
    push ecx
    push esi
    mov esi, ecx
    cmp dword ptr [esi+5Ch], 5
    jmp cmdExecuteNext
UhcAutoScoutCmdHook ENDP

END
```

## moveStartAnimation

Contract: [moveStartAnimation](../porting-to-another-dll.md#movestartanimation).

Besides the core helpers, it needs: [`worldref.h`](helpers.md#which-match-it-is), [`worldtick.h`](helpers.md#world-tick).

Sites: `BStringFree` `0x4010CA` (31 B), `BStringFromWide` `0x401A12` (40 B), `UnitById` `0x44CC6D` (58 B), `MoveStartShowAnim` `0x486E40` (13 B), `MoveStartWalkAnim` `0x4888D2` (12 B), `MoveStartResolveAnim` `0x49DCD4` (19 B), `NetCommandQueue` `0x568A1A` (8 B), `MoveStartSendAnim` `0x82F689` (24 B), `MoveStartQueueCall` `0x83366B` (5 B), `MoveStartUiQueueCall` `0x8461B7` (5 B).

### src/grannyhooks.h

```cpp
// The game's Granny pose sampling, owned here for every key that needs it: the IAT slot 0xB847AC of
// granny2!GrannySampleModelAnimations (an import bound at load time, no delay load). Every pose the game builds
// goes through it: the four sample sites (0x40768B, the bone frame getter's path that attachments and tags read;
// 0x4DB727; 0xADCC34 and 0xADCE4F, the draw) each sample a model instance [visual+24h] into the shared local pose
// [[0xC67318]+8] and then build its world pose from it (GrannyBuildWorldPose). An observer sees the local pose
// between the two and may change bones in it: what it writes shows in the draw and in every bone a later read takes.
// One owner, so two keys never write the slot twice.
#pragma once

namespace uhc {

// After the stock sampling of `modelInstance`'s bones [first, first + count) into `localPose` (granny_local_pose*).
using GrannySampleObserver = void (*)(void* modelInstance, int first, int count, void* localPose);

// Adds an observer, in kFeatures order. The first one points the IAT slot at the wrapper. False (logged with `who`)
// if the slot does not point at granny2.dll's GrannySampleModelAnimations (another DLL changed it).
bool AddGrannySampleObserver(GrannySampleObserver observer, const char* who);

// granny2.dll's export `name` (e.g. "_GrannyGetLocalPoseTransform@8"), or nullptr (logged with `who`).
void* GrannyExport(const char* name, const char* who);

}  // namespace uhc
```

### src/grannyhooks.cpp

```cpp
#include "grannyhooks.h"

#include <windows.h>

#include <cstdint>

#include "log.h"
#include "patch.h"

namespace uhc {
namespace {

// IAT slot of granny2!GrannySampleModelAnimations (docs/engine-symbols.md, "Turrets, facing and the Granny pose"). It
// holds a runtime address, so it is checked against GetProcAddress instead of generated/sites.h.
constexpr std::uint32_t kSlot = 0x00B847AC;
constexpr int kMaxObservers = 8;  // 5 keys add one

using SampleFn = void(__stdcall*)(void* modelInstance, int first, int count, void* localPose);

SampleFn g_stock = nullptr;
bool g_wrapped = false;
GrannySampleObserver g_observers[kMaxObservers] = {};
int g_observerCount = 0;

std::uint32_t Address(const void* p) { return static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(p)); }

void __stdcall SampleHook(void* modelInstance, int first, int count, void* localPose) {
  g_stock(modelInstance, first, count, localPose);
  for (int i = 0; i < g_observerCount; ++i) {
    g_observers[i](modelInstance, first, count, localPose);
  }
}

}  // namespace

void* GrannyExport(const char* name, const char* who) {
  HMODULE granny = GetModuleHandleW(L"granny2.dll");
  void* p = granny != nullptr ? reinterpret_cast<void*>(GetProcAddress(granny, name)) : nullptr;
  if (p == nullptr) {
    Log(L"%hs: granny2.dll has no %hs", who, name);
  }
  return p;
}

bool AddGrannySampleObserver(GrannySampleObserver observer, const char* who) {
  if (g_observerCount == kMaxObservers) {
    Log(L"%hs: too many Granny sample observers", who);
    return false;
  }
  if (!g_wrapped) {
    void* real = GrannyExport("_GrannySampleModelAnimations@16", who);
    if (real == nullptr || *reinterpret_cast<void* const*>(kSlot) != real) {
      Log(L"%hs: IAT slot 0x%08X does not point at granny2!GrannySampleModelAnimations", who, kSlot);
      return false;
    }
    g_stock = reinterpret_cast<SampleFn>(real);
    if (!WriteDword(kSlot, Address(reinterpret_cast<void*>(&SampleHook)))) {
      return false;
    }
    g_wrapped = true;
  }
  g_observers[g_observerCount++] = observer;
  return true;
}

}  // namespace uhc
```

### src/features/movestart.cpp

```cpp
#include "../features.h"

#include <Windows.h>
#include <DirectXMath.h>
#include <intrin.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "../generated/sites.h"
#include "../grannyhooks.h"
#include "../log.h"
#include "../patch.h"
#include "../worldref.h"
#include "../worldtick.h"
#include "towbend.h"

namespace {

constexpr std::uintptr_t kGame = 0x00C66234;
constexpr std::uintptr_t kMoveReturn = 0x00833670;
constexpr std::uintptr_t kUiMoveReturn = 0x008461BC;
constexpr std::uint8_t kIdle = 7;
constexpr std::uint8_t kMove = 8;
constexpr std::uint8_t kMoveByGroup = 9;
constexpr std::uint8_t kAttack = 15;
constexpr std::uint8_t kCinematic = 0x26;
constexpr std::int32_t kStartTimeoutMs = 1200;
constexpr std::int32_t kEndTimeoutMs = 8000;

using QueueFn = void(__fastcall*)(void* queue, void*, char* command, std::int32_t a, std::int32_t b);
using UnitByIdFn = char*(__thiscall*)(char* world, std::int32_t id);
using StringFromFn = void(__thiscall*)(void** string, const wchar_t* text);
using StringFreeFn = void(__thiscall*)(void** string);
using ResolveFn = std::int32_t(__thiscall*)(const char* unit, void* const* name);
using SendAnimFn = void(__thiscall*)(char* game, std::int32_t player, std::int32_t unit,
                                     std::int32_t animation, std::int32_t variant, std::int32_t loop,
                                     std::int32_t event, std::int32_t noIdlePop);
using DeleteCommandFn = void(__thiscall*)(char* command, int deleteMemory);

extern "C" void UhcMoveStartQueueStock();
extern "C" void UhcMoveStartQueueHook();

const auto kUnitById = reinterpret_cast<UnitByIdFn>(uhc::sites::kUnitById.va);
const auto kStringFrom = reinterpret_cast<StringFromFn>(uhc::sites::kBStringFromWide.va);
const auto kStringFree = reinterpret_cast<StringFreeFn>(uhc::sites::kBStringFree.va);
const auto kResolve = reinterpret_cast<ResolveFn>(uhc::sites::kMoveStartResolveAnim.va);
const auto kSendAnim = reinterpret_cast<SendAnimFn>(uhc::sites::kMoveStartSendAnim.va);

template <class T>
T Field(const void* object, std::size_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(object) + offset);
}

struct Motion {
  std::string proto;
  std::wstring tactic, start, stop, left, right;
  std::wstring combat;  // the start clip for an order given while the unit attacks
  bool steps = false;
  bool blend = false;
};

// Built once at startup, before the command and tick callbacks are registered.
std::vector<Motion> g_motions;

struct Actor {
  std::int32_t id;
  std::int32_t animation;
  const std::wstring* clip;
  bool started = false;
};

struct PendingMove {
  uhc::WorldRef world;
  void* queue;
  char* command;
  std::int32_t a;
  std::int32_t b;
  std::int32_t player;
  std::int32_t time;
  std::vector<Actor> actors;
  const Motion* motion = nullptr;
};

struct Arrival {
  uhc::WorldRef world;
  std::int32_t player;
  std::int32_t id;
  std::int32_t time;
  float x;
  float z;
  const Motion* motion;
  bool moved = false;
  std::int32_t idleSince = -1;
};

std::vector<PendingMove> g_pending;
std::vector<Arrival> g_arrivals;
std::atomic<DWORD> g_gameThread = 0;

void QueueStock(void* queue, char* command, std::int32_t a, std::int32_t b) {
  reinterpret_cast<QueueFn>(&UhcMoveStartQueueStock)(queue, nullptr, command, a, b);
}

void ReleaseCommand(char* command) {
  const void* table = Field<const void*>(command, 0);
  Field<DeleteCommandFn>(table, 8)(command, 1);
}

bool IsLiveOwned(const char* unit, std::int32_t player) {
  if (unit == nullptr || Field<float>(unit, 0x64) <= 0.0f || Field<std::int32_t>(unit, 0x6C) != -1) {
    return false;
  }
  const char* owner = Field<const char*>(unit, 0x44);
  return owner != nullptr && Field<std::int32_t>(owner, 0) == player;
}

std::uint8_t ActionType(const char* mgr) {
  const char* action = Field<const char*>(mgr, 0x24);
  return action == nullptr ? kIdle : Field<std::uint8_t>(action, 0x60);
}

bool IsAttack(std::uint8_t action) { return action == kAttack; }

bool ConfiguredTactic(const char* database, const char* set, const char* mgr, const Motion& motion) {
  const auto index = Field<std::int32_t>(mgr, 0xA8);
  const auto count = Field<std::int32_t>(set, 0x14);
  const auto* tactics = Field<const char* const*>(set, 0x10);
  if (tactics == nullptr || index < 0 || index >= count || tactics[index] == nullptr) {
    return false;
  }
  const auto nameId = Field<std::int32_t>(tactics[index], 8);
  const auto* names = Field<const wchar_t* const*>(database, 0x1FF0);
  const auto namesCount = Field<std::int32_t>(database, 0x1FF4);
  return names != nullptr && nameId >= 0 && nameId < namesCount && names[nameId] != nullptr &&
         _wcsicmp(names[nameId], motion.tactic.c_str()) == 0;
}

// Optional visual layer for a flat pm_ rig. A tick schedules a turn only from a
// heading change at a fixed location. Sampling never queues an action or writes unit data.
namespace steps {
using namespace DirectX;
struct Transform {
  std::uint32_t flags;
  XMFLOAT3 pos;
  XMFLOAT4 rot;
  float scale[9];
};
using Source = const char*(__stdcall*)(const void*);
using Local = Transform*(__stdcall*)(void*, int);
Source source = nullptr;
Local local = nullptr;

struct Turn {
  int id = -1;
  int last = -1, start = 0, duration = 0, ms = 0, strides = 0;
  float x = 0, z = 0, heading = 0, angle = 0;
  float correction = 0, phase = 0;
  bool rear = false;
  // Snapshot only the shared character, never copy component-specific tracks.
  using Body = std::array<Transform,24>;
  Body shown{}, from{};
  XMFLOAT3 rawHip{};
  int sampled = -1, blendStart = 0, blendMs = 0;
  bool moving = false, wasMoving = false;
  float arc = 0;
  bool atRest = false;
  // The `blend` option: the whole figure and the gun as last drawn, and as they were at the last cut.
  bool blend = false;
  std::array<Transform,31> drawn{}, cut{};
  XMFLOAT3 rawPalm[2]{};
  double seen = -1, carryStart = 0, carry = 0;
  float reach = 0;              // how far his hips have to go
  float ahead = 0, speed = 0;   // the unit's way forward so far, and per ms
  float left = 0;               // `ahead` at the cut
  bool behind = false;          // he stands (or is on his way) behind the trail, not beside the wheel
  bool up = false;              // the trail goes up in this blend
  bool afoot = false;           // a clip of his own takes him over: a start, a stop, a change of tactic
  float markZ = 0;              // his hips a moment ago, for their speed
  double markAt = -1;
  // The gun turned on the spot: what his feet, his body and the wheels are off the clip.
  bool standing = false;        // at rest or in a fight, not on the march nor in a clip that moves him
  float yaw = 0, rate = 0;      // the unit's turn so far, and per ms
  float yawLate = 0;            // `yaw` some 40 ms ago: what lies between is a turn, not a correction of a degree
  float yawSeen = 0, pace = 0;  // the turn as last drawn, and its speed evened out
  XMFLOAT3 off[2]{}, offFrom[2]{};
  float toe[2]{}, toeFrom[2]{};
  int air = -1;                 // the foot that is stepping
  double airStart = 0;
  float airTime = 0, face = 0, wheel = 0;
  // In tow (any tactic with no line): the unit's turn, and the walk shown for the end of it.
  uhc::towbend::State tow;
};
std::unordered_map<int, Turn> tracked;
std::unordered_map<void*, Turn*> active;
bool enabled = false;
int logged = 0;

// During a change to transport only the common character prefix is blended.
// Never sample the extra horse or prop tracks through this layer.
bool Matches(void* instance) {
  const auto* model = source(instance);
  const char* skeleton = model ? Field<const char*>(model, 4) : nullptr;
  if (!skeleton) return false;
  const int n = Field<int>(skeleton, 4);
  const char* bones = Field<const char*>(skeleton, 8);
  if (!bones || (n != 31 && n != 32 && n != 40 && n != 60)) return false;
  for (int i = 0; i < 24; ++i) {
    const char* bone = bones + 156 * (7 + i);
    const char* name = Field<const char*>(bone, 0);
    if (Field<int>(bone, 4) != 0 || !name || std::strncmp(name, "pm_", 3) != 0 ||
        name[3] != '0' + i / 10 || name[4] != '0' + i % 10 || name[5] != 0) return false;
  }
  return true;
}

void Rotate(Transform* t, XMVECTOR q) {
  auto old = t->flags & 2 ? XMLoadFloat4(&t->rot) : XMQuaternionIdentity();
  XMStoreFloat4(&t->rot, XMQuaternionNormalize(XMQuaternionMultiply(old, q)));
  t->flags |= 2;
}

float Length(XMVECTOR a) { return XMVectorGetX(XMVector3Length(a)); }
float Dot(XMVECTOR a, XMVECTOR b) { return XMVectorGetX(XMVector3Dot(a, b)); }

XMVECTOR Align(XMVECTOR a, XMVECTOR b) {
  a = XMVector3Normalize(a);
  b = XMVector3Normalize(b);
  return XMQuaternionNormalize(XMVectorSetW(XMVector3Cross(a, b), 1.0f + Dot(a, b)));
}

// Idle has time for anticipation, a planted turn and release. Other actions use a
// shorter overlay so the original clip continues on its own clock.
constexpr int kReach = 285;
constexpr int kRaise = 160;
constexpr int kSet = 150;
constexpr int kRelease = 265;
constexpr int kPreparation = kReach + kRaise;
constexpr int kBookends = kPreparation + kSet + kRelease;

float Ease(float u) {
  u = std::clamp(u, 0.f, 1.f);
  return u*u*(3.f - 2.f*u);
}

float Travel(int ms, int duration) {
  // Short ramps give the middle of the arc a constant walking speed.
  const float u = std::clamp(float(ms-kPreparation) / float(duration-kBookends), 0.f, 1.f);
  const float x = std::min(u, 1.f-u);
  const float s = (x < .15f ? x*x/.30f : x-.075f) / .85f;
  return u < .5f ? s : 1.f-s;
}

XMVECTOR AxisX(float a) { return XMQuaternionRotationNormal(XMVectorSet(1,0,0,0), a); }
XMVECTOR AxisY(float a) { return XMQuaternionRotationNormal(XMVectorSet(0,1,0,0), a); }

void Place(Transform* bone, XMVECTOR position, XMVECTOR rotation) {
  Rotate(bone, rotation);
  XMStoreFloat3(&bone->pos, position);
  bone->flags |= 1;
}

// The pm_ character is a flat rig. Fit the two limb segments to a target
// in model space and blend from the clip's existing bend toward the chosen pole.
void Reach(Transform* first, Transform* second, Transform* end, XMVECTOR start,
           XMVECTOR target, XMVECTOR pole, float influence) {
  const auto a = XMLoadFloat3(&first->pos), b = XMLoadFloat3(&second->pos), c = XMLoadFloat3(&end->pos);
  const float upper = Length(b-a), lower = Length(c-b);
  if (upper < .01f || lower < .01f || Length(target-start) < .001f) return;
  const auto axis = XMVector3Normalize(target-start);
  const float d = std::clamp(Length(target-start), std::abs(upper-lower)+.0001f, upper+lower-.0001f);
  const float h = (d*d + upper*upper - lower*lower) / (2*d);
  const auto oldAxis = XMVector3Normalize(c-a);
  auto bend = b-a - oldAxis * Dot(b-a, oldAxis);
  if (Length(bend) < .001f) bend = XMVectorSet(0, 0, 1, 0);
  bend = XMVectorLerp(XMVector3Normalize(bend), pole, influence);
  bend = XMVector3Normalize(bend - axis * Dot(bend, axis));
  const auto mid = start + h * axis + std::sqrt(std::max(0.f, upper*upper-h*h)) * bend;
  const auto dest = start + d * axis;
  Place(first, start, Align(b-a, mid-start));
  Place(second, mid, Align(c-b, dest-mid));
  XMStoreFloat3(&end->pos, dest);
  end->flags |= 1;
}

// The pose at the end of pm_start supplies the palm offsets and the two
// contact points. The hands follow the moving prop, independently of torso sway.
void IdleTurn(Transform** p, const Turn& t) {
  const int left = t.duration - t.ms;
  const float grip = t.atRest ? Ease(float(t.ms)/kReach) * Ease(float(left)/kRelease)
                              : Ease(t.ms/125.f) * Ease(left/112.f);
  const float raised = t.atRest ? Ease(float(t.ms-kReach)/kRaise) * Ease(float(left-kRelease)/kSet)
                                : Ease((t.ms-125)/65.f) * Ease((left-112)/66.f);
  const float arc = t.atRest ? Travel(t.ms, t.duration) : t.arc;
  const float direction = std::copysign(1.f, t.angle);
  const int steps = t.strides;
  const float step = arc * steps;
  const float beat = std::sin(XM_PI * step);
  const float tilt = .38f * raised;
  const auto axle = XMVectorSet(0, .5555f, 0, 0);
  const auto pitch = AxisX(tilt);
  const auto onCart = [&](XMVECTOR pt) { return axle + XMVector3Rotate(pt-axle, pitch); };
  Place(p[1], onCart(XMLoadFloat3(&p[1]->pos)), pitch);
  // Counter the parent pitch. Opposite rolling directions finish at equivalent
  // spokes of the twelve-sided rims so there is no reset of the silhouette.
  const float roll = std::round(.785f * t.angle / (XM_PI/6)) * (XM_PI/6) * arc;
  Rotate(p[2], AxisX(-tilt-roll));
  Rotate(p[3], AxisX(-tilt+roll));

  const auto hip = XMLoadFloat3(&p[15]->pos);
  const auto center = XMVectorLerp(hip, XMVectorSet(-.015f + .044f*direction*beat,
      .595f + .26f*raised - .026f*beat*beat, -2.10f, 0), grip);
  const float lean = 1.175f*grip - .58f*raised;
  const auto face = AxisY(-.39f*grip);
  const auto body = XMQuaternionMultiply(face, AxisX(lean));
  const auto hips = XMQuaternionMultiply(face, AxisX(.32f*grip));
  const float glance = direction * .24f * raised * (1.f-Ease(arc));
  const auto look = XMQuaternionMultiply(XMQuaternionMultiply(body, AxisX(-.54f*lean)), AxisY(glance));
  const auto upper = [&](int i) {
    return center + XMVector3Rotate(XMLoadFloat3(&p[i]->pos)-hip, body);
  };
  for (int i : {7,9,14,17,22,23,24}) Place(p[i], upper(i), i == 7 || i == 24 ? look : body);
  Place(p[15], center, hips);

  for (int side : {0,1}) {
    const float sign = side ? -1.f : 1.f;
    const int arm = 13 + side*8, elbow = arm-2, hand = 26 + side*3;
    const auto palm = side ? XMVectorSet(.0141f,-.0520f,-.1086f,0) : XMVectorSet(.0315f,-.0692f,-.0944f,0);
    const auto grasp = Align(palm, XMVectorSet(0,-.88f,.48f,0));
    const auto wrist = onCart(XMVectorSet(sign*.17f,.12f,-1.642f,0)) - XMVector3Rotate(palm, grasp);
    const auto goal = XMVectorLerp(XMLoadFloat3(&p[hand]->pos), wrist, grip) +
                      XMVectorSet(0,.08f*std::sin(XM_PI*grip),0,0);
    Reach(p[arm], p[elbow], p[hand], upper(arm), goal, XMVectorSet(sign*.85f,0,-.64f,0), grip);
    Rotate(p[hand], XMQuaternionSlerp(XMQuaternionIdentity(), grasp, grip));
    *p[hand-1] = *p[elbow];
    *p[hand+1] = *p[arm];

    // Shift toward the prop one foot at a time. During the turn, interpolate
    // between planted world angles only while this foot is in the air.
    const int leg = 12 + side*8, foot = leg-2;
    const bool leading = sign == -direction;
    const float arrive = Ease((float(t.ms)/kReach - .4f*side)/.6f);
    const float leave = Ease((float(left)/kRelease - .4f*side)/.6f);
    const float stance = arrive*leave;
    const float delay = leading ? 0.f : 1.f;
    const float k = 2.f*std::floor((step-delay)*.5f) + delay;
    const float swing = Ease(step-k);
    // The lead foot opens the stance and the trailing foot closes it. Bound
    // the reach on wide turns to keep the knees apart and under the hips.
    const auto plant = [steps, leading](float index) {
      if (index <= 1) return 0.f;
      if (index >= steps) return float(steps);
      return index - (leading ? .08f : .92f);
    };
    const float from = plant(k), to = plant(k+2);
    const float offset = std::clamp(t.angle*((from+(to-from)*swing)/steps-arc), -.082f, .082f);
    const float lift = .085f*(std::sin(XM_PI*swing) + std::sin(XM_PI*stance));
    auto dest = XMVectorLerp(XMLoadFloat3(&p[foot]->pos), XMVectorSet(sign*.165f,.116f,-2.1f+.047f*sign,0), stance);
    dest = XMVector3Rotate(dest, AxisY(offset)) + XMVectorSet(0,lift,0,0);
    const auto start = center + XMVector3Rotate(XMLoadFloat3(&p[leg]->pos)-hip, hips);
    Reach(p[leg], p[leg-4], p[foot], start, dest, XMVectorSet(sign*.43f,0,1,0), grip);
    Rotate(p[foot], AxisY(-.39f*stance + offset));
  }
}

// Turn during an active clip. The displayed heading follows the simulation with
// a bounded lag. Keep the gait running across small consecutive heading updates.
void ActiveTurn(Transform** p, const Turn& t) {
  const float strength = Ease(float(t.ms)/108) * Ease(float(t.duration-t.ms)/176) *
                         std::min(1.f, std::abs(t.angle)*4.f);
  const float beat = std::sin(t.phase * XM_PI);
  const float sign = std::copysign(1.f, t.angle);
  const float roll = std::round(.785f*t.angle/(XM_PI/6)) * (XM_PI/6) * t.arc;
  Rotate(p[2], AxisX(-roll));
  Rotate(p[3], AxisX(roll));
  const auto hip = XMLoadFloat3(&p[15]->pos);
  const auto tangent = XMVector3Normalize(XMVectorSet(p[15]->pos.z,0,-p[15]->pos.x,0));
  const auto weight = sign * strength * (.061f + .033f*beat) * tangent +
                      XMVectorSet(0,-strength*(.034f+.032f*beat*beat),0,0);
  const auto lean = XMQuaternionMultiply(AxisX(.19f*strength),AxisY(.22f*sign*strength));
  for (int i = 7; i <= 30; ++i) {
    if (i==8 || i==10 || i==12 || i==16 || i==18 || i==20) continue;
    const auto q = i==7 || i==24 ? XMQuaternionMultiply(lean,AxisY(.16f*sign*strength)) : lean;
    Place(p[i], hip+weight+XMVector3Rotate(XMLoadFloat3(&p[i]->pos)-hip,lean), q);
  }
  for (int side : {0,1}) {
    const int leg=12+8*side, foot=leg-2;
    const float step = t.phase+side;
    const float wave = std::max(0.f,std::sin(XM_PI*step));
    const float stride = -.15f*std::cos(XM_PI*step)*sign*strength;
    const auto to = XMLoadFloat3(&p[foot]->pos) + stride*tangent + XMVectorSet(0,.145f*wave*strength,0,0);
    const auto start = hip+weight+XMVector3Rotate(XMLoadFloat3(&p[leg]->pos)-hip,lean);
    Reach(p[leg],p[leg-4],p[foot],start,to,XMVectorSet(side?-.4f:.4f,0,1,0),strength);
    Rotate(p[foot],AxisY(stride*.72f));
  }
}

void Bridge(Transform** p, Turn& t, const XMFLOAT3& raw) {
  const int now = t.last;
  const bool fresh = t.sampled >= 0 && now >= t.sampled && now-t.sampled <= 180;
  if (!fresh) t.blendMs = 0;
  // Catch clip cuts even when the action manager keeps the same action id.
  // Continuous authored start/stop clips already contain their own footsteps.
  const auto jump = XMLoadFloat3(&raw)-XMLoadFloat3(&t.rawHip);
  const bool interrupt = t.moving && !t.wasMoving && t.shown[8].pos.z > -1.72f;
  if (fresh && (interrupt || Length(jump) > .30f)) {
    t.from = t.shown;
    t.blendStart = now;
    t.blendMs = t.moving || raw.z < -2.f ? 550 : 450;
    static int cuts = 0;
    if (cuts < 12) {
      ++cuts;
      uhc::Log(L"moveStartAnimation: pmSteps bridge unit %d at %d ms, %d ms, hip z %.2f to %.2f",
               t.id, now, t.blendMs, double(t.from[8].pos.z), double(raw.z));
    }
  }
  if (now-t.blendStart >= t.blendMs) t.blendMs = 0;
  if (t.blendMs) {
    const float u = float(now-t.blendStart)/t.blendMs;
    const float a = Ease(u);
    const auto delta = XMLoadFloat3(&p[15]->pos)-XMLoadFloat3(&t.from[8].pos);
    const float amount = std::min(1.f, Length(delta)*1.6f);
    const auto offset = amount*XMVectorSet(-.23f*std::sin(XM_PI*a),
        -.042f*std::abs(std::sin(2.f*XM_PI*u)),0,0);
    for (int i=7; i<=30; ++i) {
      const auto& old = t.from[i-7];
      auto& dst = *p[i];
      const auto q0 = old.flags&2 ? XMLoadFloat4(&old.rot) : XMQuaternionIdentity();
      const auto q1 = dst.flags&2 ? XMLoadFloat4(&dst.rot) : XMQuaternionIdentity();
      XMStoreFloat4(&dst.rot, XMQuaternionSlerp(q0,q1,a));
      XMStoreFloat3(&dst.pos, XMVectorLerp(XMLoadFloat3(&old.pos),XMLoadFloat3(&dst.pos),a)+offset);
      dst.flags |= 3;
    }
    for (int side : {0,1}) {
      const int leg=12+8*side, foot=leg-2;
      const float step = Ease((u-.33f*(side ^ (raw.z < t.from[8].pos.z)))/.67f);
      const auto target = XMLoadFloat3(&p[foot]->pos) - offset +
          amount*XMVectorSet(0,.133f*std::sin(XM_PI*step),0,0) + (step-a)*delta*.44f;
      Reach(p[leg],p[leg-4],p[foot],XMLoadFloat3(&p[leg]->pos),target,
            XMVectorSet(side?-.4f:.4f,0,1,0),std::sin(XM_PI*u)*amount);
    }
  }
  t.rawHip = raw;
  t.wasMoving = t.moving;
  t.sampled = now;
  for (int i=7; i<=30; ++i) t.shown[i-7] = *p[i];
}

// The game's clock between two world updates, for what is drawn: updates are fewer than frames.
double tickGame = -1, tickWall = 0, tickStep = 0, tickRate = 1;

double Wall() {
  static const double scale = [] {
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    return 1000.0 / double(f.QuadPart);
  }();
  LARGE_INTEGER c;
  QueryPerformanceCounter(&c);
  return double(c.QuadPart) * scale;
}

double Clock() { return tickGame + std::clamp((Wall()-tickWall)*tickRate, 0.0, tickStep); }

XMVECTOR Spin(const Transform& t) { return t.flags & 2 ? XMLoadFloat4(&t.rot) : XMQuaternionIdentity(); }
float AngleX(XMVECTOR q) { return std::remainder(2.f*std::atan2(XMVectorGetX(q), XMVectorGetW(q)), XM_2PI); }

void Set(Transform* bone, XMVECTOR position, XMVECTOR rotation) {
  XMStoreFloat3(&bone->pos, position);
  XMStoreFloat4(&bone->rot, XMQuaternionNormalize(rotation));
  bone->flags |= 3;
}

// His joints from the pelvis out, child and parent, as indices of the rig.
constexpr int kJoints[][2] = {{22,15},{23,22},{14,23},{7,14},{24,7},{9,14},{13,9},{11,13},{26,11},{27,9},{25,13},
                              {17,14},{21,17},{19,21},{29,19},{30,17},{28,21},{12,15},{8,12},{10,8},{20,15},{16,20},{18,16}};

// His hips along the gun: beside the wheel at rest, behind the trail in the march, and between the two.
constexpr float kWheel = -1.20f, kTrail = -2.36f, kBehind = -1.60f;
constexpr float kStep = .68f;     // the ground that goes by under him in one step round the gun
constexpr float kSlide = .0012f;  // per ms: faster than his hips go in any clip but the start and the stop

// `blend`, the gun turned where it stands (it aims at something else): the game turns gun and gunner as
// one piece, so he would glide round it. Each foot stays on its place on the ground and steps after the
// gun, his body faces the way he goes, and the wheels roll against each other. Drawn only.
void Round(Transform** p, Turn& t, double now, double gap, bool fresh) {
  const float yaw = t.yaw + t.rate*float(now-tickGame);
  const float turned = fresh ? yaw-t.yawSeen : 0.f;
  t.yawSeen = yaw;
  if (!fresh) {
    t.pace = t.face = t.wheel = 0;
    t.air = -1;
    for (int i : {0,1}) {
      t.off[i] = {};
      t.toe[i] = 0;
    }
    return;
  }
  const auto near0 = [&](float ms) { return 1.f - std::exp(-float(gap)/ms); };
  t.pace += ((t.standing ? t.rate : 0.f) - t.pace) * near0(45.f);
  const float strength = Ease((std::abs(t.pace)-.0002f)/.0010f);
  // The way the ground under him goes: a point at (x, z) of a unit that turns by a moves by a*(z, -x).
  const auto way = XMVectorSet(p[15]->pos.z, 0, -p[15]->pos.x, 0) * t.pace;  // per ms
  const float fast = Length(way);
  const auto ahead = fast > 1e-6f ? XMVectorScale(way, 1.f/fast) : XMVectorZero();
  const float course = fast > 1e-6f ? std::atan2(XMVectorGetX(ahead), XMVectorGetZ(ahead)) : 0.f;
  t.face += (std::clamp(course, -1.0f, 1.15f)*strength - t.face) * near0(80.f);

  // The wheels: one forward, one back, and on to the nearest spoke when the gun stands again.
  if (t.standing) t.wheel += .785f*turned;
  const float spoke = std::round(t.wheel/(XM_PI/6)) * (XM_PI/6);
  t.wheel = std::remainder(t.wheel + (spoke-t.wheel)*near0(120.f)*(1.f-strength), XM_PI);

  for (int i : {0,1}) {
    const auto& foot = p[10+8*i]->pos;
    if (!t.standing) {                       // a clip with steps of its own has him: what is left fades
      const float keep = 1.f-near0(60.f);
      XMStoreFloat3(&t.off[i], XMLoadFloat3(&t.off[i])*keep);
      t.toe[i] *= keep;
    } else if (i != t.air) {                 // planted: the unit turns away over it
      const auto at = XMVectorSet(foot.x+t.off[i].x, 0, foot.z+t.off[i].z, 0);
      XMStoreFloat3(&t.off[i], XMLoadFloat3(&t.off[i]) + XMVector3Rotate(at, AxisY(-turned)) - at);
      t.toe[i] -= turned;
    }
  }
  if (!t.standing) t.air = -1;
  const bool going = strength > .02f;
  if (t.standing && t.air < 0) {
    int next = -1;
    if (going) {                             // the foot that is farther behind
      const float back[2] = {Dot(XMLoadFloat3(&t.off[0]),ahead), Dot(XMLoadFloat3(&t.off[1]),ahead)};
      const bool level = std::abs(back[0]-back[1]) < .03f;
      next = level ? (XMVectorGetX(ahead) > 0 ? 0 : 1) : back[0] < back[1] ? 0 : 1;
      if (back[next] > -.05f) next = -1;
    } else {                                 // the gun stands: he closes his feet
      const auto far0 = [&](int i) { return Length(XMLoadFloat3(&t.off[i])) + .2f*std::abs(t.toe[i]); };
      next = far0(0) > far0(1) ? 0 : 1;
      if (far0(next) < .012f) {
        next = -1;
        for (int i : {0,1}) {
          XMStoreFloat3(&t.off[i], XMLoadFloat3(&t.off[i])*(1.f-near0(60.f)));
          t.toe[i] *= 1.f-near0(60.f);
        }
      }
    }
    if (next >= 0) {
      t.air = next;
      t.airStart = now;
      // Behind the trail he is farther from the axle than beside the wheel: quicker steps, not longer ones.
      t.airTime = going ? std::clamp(kStep/std::max(fast, 1e-6f), 95.f, 175.f) : 210.f;
      t.offFrom[next] = t.off[next];
      t.toeFrom[next] = t.toe[next];
      static int rounds = 0;
      if (going && rounds < 12) {
        ++rounds;
        uhc::Log(L"moveStartAnimation: blend (round) on unit %d at %.0f ms, %.0f degrees a second", t.id, now,
                 double(XMConvertToDegrees(t.pace)*1000.f));
      }
    }
  }
  float lift[2] = {0,0};
  if (t.air >= 0) {
    const int i = t.air;
    const float w = std::clamp(float(now-t.airStart)/t.airTime, 0.f, 1.f);
    const auto to = ahead * std::min(.30f, .5f*fast*t.airTime);
    const auto from = XMLoadFloat3(&t.offFrom[i]);
    XMStoreFloat3(&t.off[i], XMVectorLerp(from, to, Ease(w)));
    t.toe[i] = t.toeFrom[i] + (t.face-t.toeFrom[i])*Ease(w);
    lift[i] = .11f*std::min(1.f, Length(to-from)/.25f)*std::sin(XM_PI*w);
    if (w >= 1.f) t.air = -1;
  }

  const float wide = std::max(Length(XMLoadFloat3(&t.off[0])), Length(XMLoadFloat3(&t.off[1])));
  if (std::abs(t.wheel) > .001f) {
    Rotate(p[2], AxisX(-t.wheel));
    Rotate(p[3], AxisX(t.wheel));
  }
  if (wide < .001f && std::abs(t.face) < .002f && std::abs(t.toe[0])+std::abs(t.toe[1]) < .004f) return;

  // His body: the hips to where he goes, the chest less, the head hardly; a lean into it; arms against legs.
  const auto across = fast > 1e-6f ? XMVector3Cross(XMVectorSet(0,1,0,0), ahead) : XMVectorSet(1,0,0,0);
  const auto tip = [&](float a) { return XMQuaternionRotationNormal(across, a); };
  const float beat = std::clamp(Dot(XMLoadFloat3(&t.off[0])-XMLoadFloat3(&t.off[1]), ahead)/.5f, -1.f, 1.f);
  std::array<XMVECTOR,31> more, was, spin, stood;
  for (int i = 7; i <= 30; ++i) {
    was[i] = XMLoadFloat3(&p[i]->pos);
    spin[i] = Spin(*p[i]);
    const bool head = i == 7 || i == 24, legs = i == 8 || i == 10 || i == 12 || i == 16 || i == 18 || i == 20;
    const float share = i == 15 || legs ? 1.f : i == 22 ? .85f : i == 14 ? .55f : head ? .3f : .72f;
    const float lean = i == 15 || legs ? .05f : head ? .06f : .17f;
    more[i] = XMQuaternionMultiply(AxisY(t.face*share), tip(lean*strength));
    const int arm = i == 13 || i == 27 || i == 11 || i == 25 || i == 26 ? 1 : i == 21 || i == 30 || i == 19 || i == 28 || i == 29 ? -1 : 0;
    // Positive tips the top forward, so a hanging arm goes back: his right arm back as his right leg goes ahead.
    if (arm) more[i] = XMQuaternionMultiply(more[i], tip(.42f*strength*beat*arm));
  }
  stood[15] = was[15];
  for (const auto& [child, parent] : kJoints)
    stood[child] = stood[parent] + XMVector3Rotate(was[child]-was[parent], more[parent]);
  // A foot left farther behind than a stride (or, the slower he goes, than the clip has it) is drawn along.
  for (int i : {0,1}) {
    const int leg = 12+8*i, foot = leg-2;
    const auto flat = [](XMVECTOR v) { return XMVectorSetY(v, 0); };
    const float whole = Length(was[leg-4]-was[leg]) + Length(was[foot]-was[leg-4]);
    const auto away = flat(was[foot] + XMLoadFloat3(&t.off[i]) - stood[leg]);
    const float most = std::max(.40f*whole, Length(flat(was[foot]-was[leg]))*(1.f-strength));
    const float far0 = Length(away);
    if (far0 > most) XMStoreFloat3(&t.off[i], away*(most/far0) + flat(stood[leg]-was[foot]));
  }
  // As low as the leg that reaches farthest needs him.
  XMVECTOR dest[2];
  float drop = 0;
  for (int i : {0,1}) {
    const int leg = 12+8*i, foot = leg-2;
    dest[i] = was[foot] + XMLoadFloat3(&t.off[i]) + XMVectorSet(0,lift[i],0,0);
    const float whole = .998f*(Length(was[leg-4]-was[leg]) + Length(was[foot]-was[leg-4]));
    const auto d = dest[i]-stood[leg];
    const float flat = XMVectorGetX(d)*XMVectorGetX(d) + XMVectorGetZ(d)*XMVectorGetZ(d);
    drop = std::min(drop, XMVectorGetY(d) + std::sqrt(std::max(whole*whole-flat, .25f*whole*whole)));
  }
  for (int i = 7; i <= 30; ++i)
    Set(p[i], stood[i] + XMVectorSet(0,drop,0,0), XMQuaternionMultiply(spin[i], more[i]));
  for (int i : {0,1}) {
    const int leg = 12+8*i, foot = leg-2;
    const float knee = .5f*(t.face+t.toe[i]);
    Reach(p[leg], p[leg-4], p[foot], XMLoadFloat3(&p[leg]->pos), dest[i], XMVectorSet(std::sin(knee),0,std::cos(knee),0),
          std::min(1.f, wide/.05f));
    XMStoreFloat4(&p[foot]->rot, XMQuaternionNormalize(XMQuaternionMultiply(spin[foot], AxisY(t.toe[i]))));
  }
}

// `blend`: where one clip gives way to another that stands him elsewhere (the shot to the march, the
// march to the shot), he walks from the one place to the other while the clips go on, and the trail
// rises or falls with him. Only what is drawn changes.
void Carry(Transform** p, int count, void* pose, Turn& t) {
  // The estimate between updates can run a few ms past the next one: time stands still then.
  double now = Clock();
  if (t.seen >= 0 && now < t.seen && t.seen-now <= 250) now = t.seen;
  const double gap = now - t.seen;
  const bool fresh = t.seen >= 0 && gap >= 0 && gap <= 250;
  const auto hip = XMLoadFloat3(&p[15]->pos);
  const XMVECTOR palm[2] = {XMLoadFloat3(&p[26]->pos), XMLoadFloat3(&p[29]->pos)};
  const float z = p[15]->pos.z;
  const auto start = [&](float reach, bool up, const wchar_t* why) {
    t.cut = t.drawn;
    t.reach = reach;
    t.up = up;
    t.carryStart = now;
    t.carry = 160 + 340*std::min(1.f, reach/.8f);
    t.left = t.ahead + t.speed*float(now-tickGame);
    // The pose left behind has his steps round the gun in it already.
    t.face = t.wheel = 0;
    t.air = -1;
    for (int i : {0,1}) {
      t.off[i] = {};
      t.toe[i] = 0;
    }
    static int cuts = 0;
    if (cuts < 24) {
      ++cuts;
      uhc::Log(L"moveStartAnimation: blend (%ls) on unit %d at %.0f ms, %.0f ms", why, t.id, now, t.carry);
    }
  };
  if (!fresh) {
    t.carry = 0;
    t.markAt = -1;
    t.behind = z < kBehind;
  } else {
    const float moved = Length(hip-XMLoadFloat3(&t.rawHip));
    const float hand = std::max(Length(palm[0]-XMLoadFloat3(&t.rawPalm[0])), Length(palm[1]-XMLoadFloat3(&t.rawPalm[1])));
    const auto was = XMLoadFloat3(&t.drawn[15].pos);
    if (t.markAt < 0 || now-t.markAt > 120) {
      t.markAt = now;
      t.markZ = z;
    }
    const float v = now-t.markAt >= 8 ? (z-t.markZ)/float(now-t.markAt) : 0.f;
    if (moved > .10f + .0025f*float(gap) || hand > .18f + .007f*float(gap)) {
      // From one model to another (the reload has its own) the new clip is there at once.
      start(std::max(Length(hip-was), .32f*hand), AngleX(Spin(*p[1])) > AngleX(Spin(t.drawn[1])) + .02f, L"cut");
      t.behind = z < kBehind;
      t.markAt = -1;
    } else if (!t.afoot && ((!t.behind && z < kWheel-.05f && v < -kSlide) || (t.behind && z > kTrail+.05f && v > kSlide))) {
      // Within one model the game slides him over in a quarter of a second.
      t.behind = !t.behind;
      const auto to = t.behind ? XMVectorSet(-.04f, XMVectorGetY(was), kTrail, 0) : XMVectorSet(-.82f, XMVectorGetY(was), kWheel, 0);
      start(Length(to-was), t.behind, L"slide");
      t.markAt = -1;
    } else if (t.carry <= 0) {
      t.behind = z < kBehind;
    }
    if (t.markAt >= 0 && now-t.markAt >= 24) {
      t.markAt = now;
      t.markZ = z;
    }
  }
  XMStoreFloat3(&t.rawHip, hip);
  for (int i : {0,1}) XMStoreFloat3(&t.rawPalm[i], palm[i]);
  t.seen = now;
  const float u = t.carry > 0 ? float((now-t.carryStart)/t.carry) : 1.f;
  if (u >= 1.f) {
    t.carry = 0;
  } else {
    const float a = Ease(u);
    const float whole = std::min(1.f, t.reach/.8f);
    const auto& from = t.cut;

    // The gun: the trail waits for his hands on the way up and goes down before he leaves it.
    const auto body = Spin(*p[1]), bodyWas = Spin(from[1]);
    const bool up = t.up;
    const float g = up ? Ease((u-.35f)/.65f) : Ease(u/.55f);
    const auto held = XMQuaternionSlerp(bodyWas, body, g);
    for (int i : {2,3}) {
      const auto roll = XMQuaternionMultiply(Spin(*p[i]), body);
      const auto rollWas = XMQuaternionMultiply(Spin(from[i]), bodyWas);
      // Twelve spokes: the wheel goes on from the nearest one that looks the same.
      const float turn = std::remainder(AngleX(rollWas)-AngleX(roll), XM_PI/6) * (1.f-g);
      XMStoreFloat4(&p[i]->rot, XMQuaternionNormalize(XMQuaternionMultiply(
          XMQuaternionMultiply(roll, AxisX(turn)), XMQuaternionConjugate(held))));
      p[i]->flags |= 2;
    }
    Set(p[1], XMVectorLerp(XMLoadFloat3(&from[1].pos), XMLoadFloat3(&p[1]->pos), g), held);
    Set(p[6], XMVectorLerp(XMLoadFloat3(&from[6].pos), XMLoadFloat3(&p[6]->pos), a),
        XMQuaternionSlerp(Spin(from[6]), Spin(*p[6]), a));

    // His body: each bone's turn on its parent from the one pose to the other, the joints at their lengths.
    std::array<XMVECTOR,31> spin, place, offset;
    for (int i = 7; i <= 30; ++i) {
      spin[i] = Spin(*p[i]);
      place[i] = XMLoadFloat3(&p[i]->pos);
    }
    const XMVECTOR foot[2] = {place[10], place[18]}, sole[2] = {spin[10], spin[18]};
    std::array<XMVECTOR,31> turned = spin, stood = place;
    turned[15] = XMQuaternionSlerp(Spin(from[15]), spin[15], a);
    stood[15] = XMVectorLerp(XMLoadFloat3(&from[15].pos), hip, a) +
                whole*XMVectorSet(-.12f*std::sin(XM_PI*a), -.035f*std::abs(std::sin(XM_2PI*u)), 0, 0);
    for (const auto& [child, parent] : kJoints) {
      offset[child] = XMVector3InverseRotate(place[child]-place[parent], spin[parent]);
      const auto was = XMQuaternionMultiply(Spin(from[child]), XMQuaternionConjugate(Spin(from[parent])));
      const auto is = XMQuaternionMultiply(spin[child], XMQuaternionConjugate(spin[parent]));
      turned[child] = XMQuaternionNormalize(XMQuaternionMultiply(XMQuaternionSlerp(was, is, a), turned[parent]));
      stood[child] = stood[parent] + XMVector3Rotate(offset[child], turned[parent]);
    }
    for (int i = 7; i <= 30; ++i) Set(p[i], stood[i], turned[i]);

    // His feet: each stays where it stood on the ground until its step.
    const float gone = t.ahead + t.speed*float(now-tickGame) - t.left;
    for (int side : {0,1}) {
      const int leg = 12+8*side, end = leg-2;
      const bool first = (side == 0) == up;
      const float w = std::clamp(first ? u/.52f : (u-.42f)/.58f, 0.f, 1.f);
      const auto mark = XMLoadFloat3(&from[end].pos) - XMVectorSet(0,0,gone,0);
      const auto to = XMVectorLerp(mark, foot[side], Ease(w)) + XMVectorSet(0, .11f*whole*std::sin(XM_PI*w), 0, 0);
      Reach(p[leg], p[leg-4], p[end], XMLoadFloat3(&p[leg]->pos), to, XMVectorSet(side?-.25f:.25f,0,1,0), .5f);
      XMStoreFloat4(&p[end]->rot, XMQuaternionNormalize(XMQuaternionSlerp(Spin(from[end]), sole[side], Ease(w))));
    }
  }
  Round(p, t, now, gap, fresh);

  // What hangs from his right hand (the lanyard's rings) goes with it, less the nearer the gun it is.
  if (count >= 40) {
    const auto shift = XMLoadFloat3(&p[26]->pos) - palm[0];
    XMFLOAT3 at[9];
    Transform* ring[9];
    for (int i = 0; i < 9; ++i) {
      ring[i] = local(pose, 31+i);
      if (ring[i]) at[i] = ring[i]->pos;
    }
    if (ring[0] && ring[8]) {
      const float length = Length(XMLoadFloat3(&at[0])-XMLoadFloat3(&at[8]));
      for (int i = 0; i < 9; ++i) {
        if (!ring[i]) continue;
        const float w = length < .02f ? 1.f : 1.f - Length(XMLoadFloat3(&at[i])-XMLoadFloat3(&at[8]))/length;
        XMStoreFloat3(&ring[i]->pos, XMLoadFloat3(&at[i]) + std::clamp(w,0.f,1.f)*shift);
      }
    }
  }
  for (int i = 0; i < 31; ++i) t.drawn[i] = *p[i];
}

void Sample(void* instance, int first, int count, void* pose) {
  if (active.empty() || first != 0 || count < 31 || !pose) return;
  const auto it = active.find(instance);
  if (it == active.end() || !Matches(instance)) return;
  Turn& t = *it->second;
  Transform* parts[31];
  for (int i = 0; i < 31; ++i) {
    parts[i] = local(pose, i);
    if (!parts[i]) return;
  }
  if (t.blend) {
    Carry(parts, count, pose, t);
    return;
  }
  const XMFLOAT3 rawHip = parts[15]->pos;
  if (t.correction != 0) {
    const auto q = XMQuaternionRotationNormal(XMVectorSet(0,1,0,0), t.correction);
    Rotate(parts[0], q);
    if (parts[0]->flags & 1)
      XMStoreFloat3(&parts[0]->pos, XMVector3Rotate(XMLoadFloat3(&parts[0]->pos), q));
  }
  if (t.duration) {
    if (t.atRest || t.rear) IdleTurn(parts,t);
    else ActiveTurn(parts,t);
  }
  Bridge(parts,t,rawHip);
  static bool seen = false;
  if (!seen) {
    seen = true;
    uhc::Log(L"moveStartAnimation: pmSteps sampled on unit %d (%d bones)", t.id, count);
  }
}

// The unit's line for the tactic it is in when `db` is given (a gun can have several firing tactics, each with its
// line), else its first line.
const Motion* Rule(const char* unit, const char* db = nullptr) {
  if (!unit) return nullptr;
  const auto* proto = Field<const char*>(unit, 0x5C);
  const auto* name = proto ? Field<const char*>(proto, 0x10) : nullptr;
  if (!name) return nullptr;
  const auto* mgr = db ? Field<const char*>(unit, 0x58) : nullptr;
  const auto* set = mgr ? Field<const char*>(proto, 0x44) : nullptr;
  const Motion* first = nullptr;
  for (const auto& m : g_motions) {
    if ((!m.steps && !m.blend) || _stricmp(name, m.proto.c_str()) != 0) continue;
    if (!first) first = &m;
    if (!set || ConfiguredTactic(db, set, mgr, m)) return &m;
  }
  return first;
}

void Update(Turn& t, char* unit, int now, const char* db) {
  const auto* rule = Rule(unit, db);
  const auto* mgr = rule ? Field<const char*>(unit, 0x58) : nullptr;
  const auto* set = mgr ? Field<const char*>(Field<const char*>(unit, 0x5C), 0x44) : nullptr;
  if (!set || !db || Field<float>(unit, 0x64) <= 0 || Field<int>(unit, 0x6C) != -1 ||
      !ConfiguredTactic(db, set, mgr, *rule)) {
    if (set && db && rule->blend && Field<float>(unit, 0x64) > 0 && Field<int>(unit, 0x6C) == -1 &&
        !uhc::towbend::Listed(unit)) {  // that key bends it
      uhc::towbend::Follow(t.tow, t.id, unit, mgr, now, L"moveStartAnimation: blend (tow)");
    } else {
      uhc::towbend::Rest(t.tow);
    }
    t.last = t.sampled = -1;
    t.seen = -1;
    t.correction = 0;
    t.duration = 0;
    return;
  }
  uhc::towbend::Rest(t.tow);
  uhc::towbend::TakeBack(t.tow, mgr);  // unhitched in the turn
  const float x = Field<float>(unit, 0x14), z = Field<float>(unit, 0x1C);
  const float h = std::atan2(Field<float>(unit, 0x20), Field<float>(unit, 0x28));
  const auto action = ActionType(mgr);
  const auto* visual = Field<const char*>(unit, 0x60);
  const auto* node = visual ? Field<const char*>(visual, 0x1C) : nullptr;
  if (node && Field<std::uint32_t>(node, 0) == 0x00B964A0) {  // model node, as in turretArc
    auto* instance = Field<void*>(node, 0x24);
    if (instance) active[instance] = &t;
  }
  t.blend = rule->blend;
  t.afoot = action != kIdle && action != kMove && action != kMoveByGroup && !IsAttack(action);
  if (t.blend) {
    const float turned = std::remainder(h-t.heading, XM_2PI);
    // A metre and a half or a right angle in one update: it was set elsewhere (hitchBehind, a teleport), it has not walked there.
    const bool next = t.last >= 0 && now > t.last && now-t.last <= 250 && std::abs(turned) < XM_PIDIV2 && std::hypot(x-t.x, z-t.z) < 1.5f;
    const float step = next ? (x-t.x)*std::sin(h) + (z-t.z)*std::cos(h) : 0.f;
    t.ahead += step;
    t.speed = next ? step/float(now-t.last) : now == t.last ? t.speed : 0.f;
    const float turn = next ? turned : 0.f;
    t.yaw += turn;
    t.yawLate = next ? t.yaw - (t.yaw-t.yawLate)*std::exp(-float(now-t.last)/40.f) : now == t.last ? t.yawLate : t.yaw;
    t.rate = next ? turn/float(now-t.last) : now == t.last ? t.rate : 0.f;
    t.heading = h;
    t.standing = action == kIdle || IsAttack(action);
    t.x = x;
    t.z = z;
    t.last = now;
    return;
  }
  t.moving = action == kMove || action == kMoveByGroup;
  const bool stationary = t.last >= 0 && now >= t.last && now-t.last <= 250 &&
      std::abs(x-t.x) < .0001f && std::abs(z-t.z) < .0001f &&
      action != kMove && action != kMoveByGroup && action != kCinematic;
  const float change = std::remainder(h-t.heading, XM_2PI);
  t.x = x;
  t.z = z;
  t.last = now;
  if (!stationary) {
    t.duration = 0;
    t.heading = h;
    t.correction = 0;
    return;
  }
  if (t.duration && (now >= t.start + t.duration || t.atRest != (action == kIdle))) {
    t.duration = 0;
    t.correction = 0;
  }
  t.atRest = action == kIdle;
  // At rest, a correction under 3 degrees (the one the game makes on arrival) is followed without the gesture.
  if (t.atRest && !t.duration && std::abs(change) >= XMConvertToRadians(.75f) &&
      std::abs(change) < XMConvertToRadians(3.f)) {
    t.heading = h;
    return;
  }
  if (std::abs(change) >= XMConvertToRadians(.75f)) {
    t.heading = h;
    // Follow a series of small updates without restarting the stride each tick.
    if (t.atRest && t.duration && t.ms >= kPreparation &&
        (std::abs(change) > XMConvertToRadians(6.f) || change*t.angle < 0)) {
      // A second order during the pivot starts from the displayed heading.
      // Keep contact if the prop is still raised, or reverse the release.
      t.angle = std::remainder(change - t.correction, XM_2PI);
      t.start = now - std::min(kPreparation, t.duration-t.ms);
    } else if (!t.duration || (!t.atRest && change*t.angle < 0)) {
      if (!t.duration) t.correction = 0;
      t.angle = change;
      t.start = now;
      t.phase = 0;
    } else {
      t.angle += change;
    }
    const float degrees = std::abs(XMConvertToDegrees(t.angle));
    if (t.atRest) {
      t.strides = degrees <= 25.01f ? 2 : degrees <= 95.01f ? 4 : 6;
      t.duration = kBookends + (degrees <= 25.01f ? 380 : degrees <= 55.01f ? 660 : degrees <= 95.01f ? 850 : 1080);
    } else {
      if (t.start == now) t.rear = t.sampled >= 0 && t.rawHip.z < -1.78f;
      t.strides = 4;
      t.duration = std::max(700,now-t.start+235);
    }
    if (logged < 12 && now == t.start) {
      ++logged;
      uhc::Log(L"moveStartAnimation: pmSteps unit %d at %d ms, %.1f degrees, %d ms, action %d",
               t.id, now, static_cast<double>(XMConvertToDegrees(t.angle)), t.duration, action);
    }
  }
  if (!t.duration) return;
  t.ms = now-t.start;
  if (t.atRest) t.correction = t.angle * (Travel(t.ms, t.duration) - 1.f);
  if (!t.atRest) {
    // World headings can be stepped over many ticks. Ramp out the initial
    // anticipation on the game clock and follow subsequent deltas directly.
    t.arc = Ease((t.ms-158)/355.f);
    t.correction = (t.arc-1.f)*t.angle;
    t.phase = t.ms/175.f;
  }
}

void Tick(char* world, int now) {
  static uhc::WorldRef previous;
  static int scan = -1;
  const double wall = Wall();
  if (tickGame >= 0 && now > tickGame && now-tickGame <= 250 && wall > tickWall) {
    tickStep = now-tickGame;
    tickRate += .2*(std::clamp(tickStep/(wall-tickWall), .1, 20.0) - tickRate);
  }
  if (now != tickGame) {
    tickGame = now;
    tickWall = wall;
  }
  active.clear();
  if (previous != world || now < scan) {
    tracked.clear();
    previous = world;
    scan = -1;
  }
  if (scan < 0 || now-scan >= 500) {
    scan = now;
    std::erase_if(tracked, [world](const auto& entry) { return !Rule(kUnitById(world, entry.first)); });
    const auto* units = Field<const char* const*>(world, 0x0C);
    const int count = std::min(Field<int>(world, 0x10), 0x40000);
    for (int i = 0; units && i < count; ++i) {
      if (!Rule(units[i])) continue;
      const auto id = Field<int>(units[i], 0x10);
      tracked.try_emplace(id, Turn{id});
    }
  }
  const auto* game = *reinterpret_cast<char**>(kGame);
  const auto* db = game ? Field<const char*>(game, 0x140) : nullptr;
  for (auto& [id, t] : tracked) Update(t, kUnitById(world, id), now, db);
}

// Whether the gun is in the middle of a turn, and `blend` draws him with it. A unit that arrives is set right by
// a degree within one tick, which is none.
bool Swinging(int id) {
  const auto it = tracked.find(id);
  return it != tracked.end() && it->second.blend && std::abs(it->second.yaw-it->second.yawLate) > .05f;  // 3 degrees
}

bool Install() {
  const auto* key = "moveStartAnimation";
  source = reinterpret_cast<Source>(uhc::GrannyExport("_GrannyGetSourceModel@4", key));
  local = reinterpret_cast<Local>(uhc::GrannyExport("_GrannyGetLocalPoseTransform@8", key));
  return source && local && uhc::AddGrannySampleObserver(&Sample, key);
}
}  // namespace steps

bool SharesActors(const PendingMove& pending, const std::int32_t* ids, std::int32_t count) {
  return std::any_of(pending.actors.begin(), pending.actors.end(), [=](const Actor& actor) {
    return std::find(ids, ids + count, actor.id) != ids + count;
  });
}

void TickArrivals(char* world, std::int32_t now) {
  for (auto it = g_arrivals.begin(); it != g_arrivals.end();) {
    auto& arrival = *it;
    const char* unit = arrival.world == world && now >= arrival.time ? kUnitById(world, arrival.id) : nullptr;
    const char* mgr = IsLiveOwned(unit, arrival.player) ? Field<const char*>(unit, 0x58) : nullptr;
    if (mgr == nullptr) {
      it = g_arrivals.erase(it);
      continue;
    }
    const auto type = ActionType(mgr);
    if (type == kMove || type == kMoveByGroup) {
      const float dx = Field<float>(unit, 0x14) - arrival.x;
      const float dz = Field<float>(unit, 0x1C) - arrival.z;
      it->idleSince = -1;
      it->moved |= dx * dx + dz * dz > 0.01f;
      ++it;
      continue;
    }
    if (type == kIdle && !arrival.moved && now - arrival.time < kStartTimeoutMs) {
      ++it;
      continue;
    }
    if (type == kIdle && arrival.moved && steps::Swinging(arrival.id)) {
      // An order to a place close behind: the unit is there after a step and the game goes on turning it. The
      // stop clip's feet would glide round with it, so he goes back to his place on his own steps instead.
      uhc::Log(L"moveStartAnimation: unit %d still turns on arrival at %d ms, no stop clip", arrival.id, now);
    } else if (type == kIdle && arrival.moved) {
      // A brief idle gap between adjacent destinations is still the same walk.
      if (!arrival.motion->left.empty()) {
        if (arrival.idleSince < 0) {
          arrival.idleSince = now;
        }
        if (now - arrival.idleSince < 100) {
          ++it;
          continue;
        }
      }
      char* game = *reinterpret_cast<char**>(kGame);
      const char* db = game == nullptr ? nullptr : Field<const char*>(game, 0x140);
      const char* proto = Field<const char*>(unit, 0x5C);
      const char* set = proto == nullptr ? nullptr : Field<const char*>(proto, 0x44);
      if (db != nullptr && set != nullptr && ConfiguredTactic(db, set, mgr, *arrival.motion)) {
        void* name = nullptr;
        kStringFrom(&name, arrival.motion->stop.c_str());
        const auto animation = kResolve(unit, &name);
        kStringFree(&name);
        if (animation >= 0) {
          uhc::Log(L"moveStartAnimation: unit %d playing %ls on arrival at %d ms",
                   arrival.id, arrival.motion->stop.c_str(), now);
          kSendAnim(game, arrival.player, arrival.id, animation, 0, 0, -1, 0);
        }
      }
    }
    it = g_arrivals.erase(it);
  }
}

void Tick(char* world, std::int32_t) {
  g_gameThread.store(GetCurrentThreadId(), std::memory_order_relaxed);
  const auto now = Field<std::int32_t>(world, 0x108);
  if (steps::enabled) steps::Tick(world, now);
  if (!g_arrivals.empty()) {
    TickArrivals(world, now);
  }
  for (auto it = g_pending.begin(); it != g_pending.end();) {
    auto& move = *it;
    bool valid = move.world == world && move.queue == Field<void*>(world, 8) && now >= move.time;
    bool busy = false;
    if (valid) {
      bool anyLive = false;
      for (Actor& actor : move.actors) {
        const char* unit = kUnitById(world, actor.id);
        if (!IsLiveOwned(unit, move.player) || Field<const char*>(unit, 0x58) == nullptr) {
          continue;
        }
        anyLive = true;
        const auto type = ActionType(Field<const char*>(unit, 0x58));
        actor.started |= type == kCinematic;
        busy |= type == kCinematic || (!actor.started && now - move.time < kStartTimeoutMs);
      }
      valid = anyLive;
    }
    if (valid && busy && now - move.time < kEndTimeoutMs) {
      ++it;
      continue;
    }
    if (valid) {
      uhc::Log(L"moveStartAnimation: %u unit(s), submitting original move at %d ms", move.actors.size(), now);
      if (!move.motion->stop.empty()) {
        for (const auto& actor : move.actors) {
          const char* unit = kUnitById(world, actor.id);
          if (IsLiveOwned(unit, move.player)) {
            g_arrivals.push_back({world, move.player, actor.id, now,
                                  Field<float>(unit, 0x14), Field<float>(unit, 0x1C), move.motion});
          }
        }
      }
      QueueStock(move.queue, move.command, move.a, move.b);
    } else {
      ReleaseCommand(move.command);
    }
    it = g_pending.erase(it);
  }
}

bool DeferMove(char* game, char* world, void* queue, char* command, std::int32_t a, std::int32_t b,
               std::int32_t player, const std::int32_t* ids, std::int32_t count) {
  const auto* points = Field<const float*>(command, 0x4C);
  const char* db = Field<const char*>(game, 0x140);
  if (points == nullptr || Field<std::int32_t>(command, 0x50) <= 0 || db == nullptr || queue != Field<void*>(world, 8)) {
    return false;
  }

  PendingMove pending{world, queue, command, a, b, player, Field<std::int32_t>(world, 0x108), {}};

  for (std::int32_t i = 0; i < count; ++i) {
    const char* unit = kUnitById(world, ids[i]);
    const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
    const char* mgr = unit == nullptr ? nullptr : Field<const char*>(unit, 0x58);
    const char* protoName = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
    const char* set = proto == nullptr ? nullptr : Field<const char*>(proto, 0x44);
    if (!IsLiveOwned(unit, player) || protoName == nullptr || mgr == nullptr || set == nullptr) {
      return false;
    }
    const auto action = ActionType(mgr);
    if (pending.motion == nullptr) {
      for (const auto& motion : g_motions) {
        if (_stricmp(protoName, motion.proto.c_str()) == 0 && ConfiguredTactic(db, set, mgr, motion)) {
          pending.motion = &motion;
          break;
        }
      }
    }
    if (pending.motion == nullptr || _stricmp(protoName, pending.motion->proto.c_str()) != 0 ||
        !ConfiguredTactic(db, set, mgr, *pending.motion)) {
      return false;
    }
    const auto& motion = *pending.motion;
    if (action != kIdle) {
      static std::uint64_t told = 0;
      if (!motion.combat.empty() && action < 64 && (told >> action & 1) == 0) {
        told |= 1ull << action;
        uhc::Log(L"moveStartAnimation: unit %d has a move order during action %d", ids[i], action);
      }
      if (motion.combat.empty() || !IsAttack(action)) return false;
    }
    if (!motion.left.empty() && std::any_of(g_arrivals.begin(), g_arrivals.end(), [&](const Arrival& entry) {
          return entry.world == world && entry.id == ids[i] && entry.player == player &&
                 entry.motion == &motion && entry.moved && pending.time >= entry.time;
        })) {
      return false;
    }
    const float dx = points[0] - Field<float>(unit, 0x14);
    const float dz = points[2] - Field<float>(unit, 0x1C);
    if (dx * dx + dz * dz < 0.01f) {
      return false;
    }
    const std::wstring* clip = action == kIdle ? &motion.start : &motion.combat;
    if (action == kIdle && !motion.left.empty()) {
      // Unit forward vector as in turretarc.cpp. Keep a forward cone of +/- 30 degrees.
      const float fx = Field<float>(unit, 0x20);
      const float fz = Field<float>(unit, 0x28);
      const float side = fz * dx - fx * dz;
      const float front = fx * dx + fz * dz;
      if (front < 0 || 3 * side * side > front * front) {
        clip = side < 0 ? &motion.left : &motion.right;
      }
    }
    void* name = nullptr;
    kStringFrom(&name, clip->c_str());
    const auto animation = kResolve(unit, &name);
    kStringFree(&name);
    if (animation < 0) {
      return false;
    }
    pending.actors.push_back({ids[i], animation, clip});
  }
  if (pending.actors.size() != static_cast<std::size_t>(count)) {
    return false;
  }

  uhc::Log(L"moveStartAnimation: %d unit(s), playing %ls at %d ms", count, pending.actors.front().clip->c_str(), pending.time);
  for (const auto& actor : pending.actors) {
    // This queue is on the issuing machine. Stock sends both the clip and the preserved move through the network.
    kSendAnim(game, player, actor.id, actor.animation, 0, 0, -1, 0);
  }
  g_pending.push_back(std::move(pending));
  return true;
}

void __fastcall Queue(void* queue, void*, char* command, std::int32_t a, std::int32_t b) {
  char* game = *reinterpret_cast<char**>(kGame);
  char* world = game == nullptr ? nullptr : Field<char*>(game, 0x13C);
  if (command != nullptr && world != nullptr && GetCurrentThreadId() == g_gameThread.load(std::memory_order_relaxed)) {
    const auto type = Field<std::uint8_t>(command, 0x81);
    const auto player = Field<std::int32_t>(command, 0x20);
    const auto* ids = Field<const std::int32_t*>(command, 0x40);
    const auto count = Field<std::int32_t>(command, 0x44);
    if ((type == 0 || type == 9 || type == 0x19) && player == Field<std::int32_t>(game, 0x3C0) &&
        ids != nullptr && count > 0 && count <= 256) {
      const auto caller = reinterpret_cast<std::uintptr_t>(_ReturnAddress());
      const auto* flags = Field<const std::uint8_t*>(command, 0x58);
      const bool groundMove = type == 0 && (caller == kMoveReturn || caller == kUiMoveReturn) &&
                              Field<std::int32_t>(command, 0x8C) == -1 && flags != nullptr && (flags[2] & 4) == 0;
      for (auto it = g_pending.begin(); it != g_pending.end();) {
        if (it->world != world) {
          ReleaseCommand(it->command);
          it = g_pending.erase(it);
        } else if (!SharesActors(*it, ids, count)) {
          ++it;
        } else if (groundMove && it->actors.size() == static_cast<std::size_t>(count) &&
                   std::all_of(it->actors.begin(), it->actors.end(), [=](const Actor& actor) {
                     return std::find(ids, ids + count, actor.id) != ids + count;
                   })) {
          ReleaseCommand(it->command);
          it->command = command;
          it->a = a;
          it->b = b;
          return;
        } else {
          std::erase_if(it->actors, [=](const Actor& actor) {
            return std::find(ids, ids + count, actor.id) != ids + count;
          });
          if (it->actors.empty()) {
            ReleaseCommand(it->command);
            it = g_pending.erase(it);
          } else {
            auto* remaining = Field<std::int32_t*>(it->command, 0x40);
            for (const Actor& actor : it->actors) {
              *remaining++ = actor.id;
            }
            *reinterpret_cast<std::int32_t*>(it->command + 0x44) = static_cast<std::int32_t>(it->actors.size());
            ++it;
          }
        }
      }
      if (groundMove && DeferMove(game, world, queue, command, a, b, player, ids, count)) {
        return;
      }
    }
  }
  QueueStock(queue, command, a, b);
}

}  // namespace

extern "C" {
void* g_uhcMoveStartQueue = reinterpret_cast<void*>(&Queue);
}

namespace uhc {

Outcome ApplyMoveStart(const Config& config) {
  const auto* entries = config.All("moveStartAnimation");
  if (entries == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const auto& line : *entries) {
    // The named options go last, in any order: combat <anim>, blend. Then what is left goes by place.
    std::vector<std::string> args = line;
    std::string combat;
    bool blend = false, good = true;
    for (size_t i = 3; i < args.size();) {
      if (_stricmp(args[i].c_str(), "blend") == 0) {
        blend = true;
        args.erase(args.begin() + i);
      } else if (_stricmp(args[i].c_str(), "combat") == 0) {
        good = i + 1 < args.size();
        if (!good) break;
        combat = args[i + 1];
        args.erase(args.begin() + i, args.begin() + i + 2);
      } else {
        ++i;
      }
    }
    const bool stepsOn = args.size() == 7 && _stricmp(args[6].c_str(), "pmSteps") == 0;
    if (!good || (blend && stepsOn) || (args.size() != 3 && args.size() != 4 && args.size() != 6 && !stepsOn) ||
        std::any_of(args.begin(), args.end(), [](const std::string& name) { return name.empty(); })) {
      Log(L"moveStartAnimation: expected <proto> <tactic> <start> [stop [left right [pmSteps]]] [combat <anim>] [blend]");
      return Outcome::kFailed;
    }
    auto wide = [&](size_t i) {
      return i < args.size() ? std::wstring(args[i].begin(), args[i].end()) : std::wstring{};
    };
    steps::enabled |= stepsOn || blend;
    g_motions.push_back({args[0], wide(1), wide(2), wide(3), wide(4), wide(5),
                         std::wstring(combat.begin(), combat.end()), stepsOn, blend});
  }
  if (!VerifyAll("moveStartAnimation", {&sites::kNetCommandQueue, &sites::kUnitById, &sites::kBStringFromWide,
                                      &sites::kBStringFree, &sites::kMoveStartResolveAnim,
                                      &sites::kMoveStartSendAnim, &sites::kMoveStartQueueCall,
                                      &sites::kMoveStartUiQueueCall, &sites::kMoveStartShowAnim,
                                      &sites::kMoveStartWalkAnim}) ||
      (steps::enabled && !steps::Install()) || !AddWorldTick(&Tick) || !WriteJmp(sites::kNetCommandQueue.va,
                                      reinterpret_cast<const void*>(&UhcMoveStartQueueHook), 8)) {
    return Outcome::kFailed;
  }
  for (const auto& motion : g_motions) {
    Log(L"moveStartAnimation: %hs in %ls uses %ls before beginning a move (every player needs the same line)",
        motion.proto.c_str(), motion.tactic.c_str(), motion.start.c_str());
  }
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/movestart_hooks.asm

```asm
.686
.model flat, c
option casemap :none

include common.inc

EXTERN g_uhcMoveStartQueue:DWORD

.data
queueNext dd 00568A22h

.code

; Network command submission: ECX = queue; command and two flags on the stack (ret 0Ch).
UhcMoveStartQueueHook PROC
    TRACE_ONCE "moveStartAnimation command queue (0x568A1A)"
    jmp dword ptr [g_uhcMoveStartQueue]
UhcMoveStartQueueHook ENDP

UhcMoveStartQueueStock PROC
    push ecx
    push ebp
    mov ebp, dword ptr [esp+0Ch]
    test ebp, ebp
    jmp queueNext
UhcMoveStartQueueStock ENDP

END
```

### src/features/towbend.h

```cpp
#pragma once

#include "towstand.h"

namespace uhc::towbend {

// One unit in tow. Any key that bends a unit at the hitch keeps one of these per unit.
struct State {
  int last = -1;
  float heading = 0, yaw = 0, late = 0;  // the unit's turn so far, and as it was some 40 ms ago
  bool walk = false;                     // it is shown walking until the turn ends
  int still = 0;                         // ms since it last turned
  int anim = -1;                         // the walk last shown so
  float bend = 0;                        // how far the piece is behind the unit's turn, at the hitch
  float bendRate = 0;                    // and how fast it comes back, per ms
  bool rolls = false;                    // towBend: it rolls behind the hitch instead, from where that was
  bool hitched = true;                   // and only in tow: unhitched, it goes straight and stays so
  float x = 0, z = 0;
  Stand stand;                           // of a model whose turret alone turns to aim
};

// Once per world tick for a live unit in tow: bends it and keeps its team walking until the turn ends.
void Follow(State& state, int id, char* unit, const char* mgr, int now, const wchar_t* key);

// For a unit that is not in tow now.
void Rest(State& state);

// The unit was set elsewhere, with another heading: its piece is not bent by that (hitchBehind).
void Placed(int id, float heading);

// Takes back the walk that Follow has shown, for a unit that leaves the tow in the middle of a turn.
void TakeBack(State& state, const char* mgr);

// Whether the unit is in tow: in its tactic Limber, or in any if it has none of that name (a cart).
bool InTow(const char* unit, const char* mgr);

// Whether towBend bends this unit: another key that can leaves it to it.
bool Listed(const char* unit);

}  // namespace uhc::towbend
```

### src/features/towbend.cpp

```cpp
#include "towbend.h"

#include <Windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "../evenpace.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../worldref.h"
#include "../worldtick.h"

namespace {

constexpr float kTwoPi = 6.283185307f, kHalfPi = 1.570796327f;
constexpr std::uint8_t kIdle = 7, kChangesMode = 42;
constexpr std::uintptr_t kGame = 0x00C66234;

std::unordered_map<int, float> g_placed;  // units about to be set elsewhere, and the heading they will have

using UnitByIdFn = char*(__thiscall*)(char* world, std::int32_t id);
using ShowAnimFn = bool(__thiscall*)(char* unit, std::int32_t animation, std::int32_t variant, void* action);
using TacticAnimFn = std::int32_t(__thiscall*)(const char* unit);

const auto kUnitById = reinterpret_cast<UnitByIdFn>(uhc::sites::kUnitById.va);
const auto kShowAnim = reinterpret_cast<ShowAnimFn>(uhc::sites::kMoveStartShowAnim.va);
const auto kWalkAnim = reinterpret_cast<TacticAnimFn>(uhc::sites::kMoveStartWalkAnim.va);

template <class T>
T Field(const void* object, std::size_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(object) + offset);
}

// The unit's idle action, whose [78h] is the animation shown instead of its own while it is not -1.
char* IdleAction(const char* mgr) {
  char* action = Field<char*>(mgr, 0x24);
  return action != nullptr && Field<std::uint8_t>(action, 0x60) == kIdle ? action : nullptr;
}

// How far the piece bends at the hitch. The game keeps the direction the piece had ([visual+6Ch], a vector) and
// brings it 3 % nearer to the unit's at every update, so the angle goes by the frame rate. Here it goes by the
// world's clock, up to a right angle, or by the way the hitch has gone (towBend). Only the drawing reads it.
constexpr float kBendTime = 650.f;  // ms: a turn back on itself at 170 degrees a second bends it 90
constexpr float kStraightTime = 140.f, kStraightSpeed = .0045f;  // once it has turned: straight in half a second
constexpr float kNearer = .97f;
// A piece that rolls: its axle, this far behind the hitch, only goes where its wheels point, so the way the hitch
// goes turns it. The front wheels of a wagon do not turn further than this.
constexpr float kAxle = 1.7f, kMostRolling = 1.134f;  // metres; 65 degrees
constexpr float kJump = 1.5f;                         // metres in one tick: it was placed there, not driven
// Where it stops it comes round behind the team, no faster than the team turns, so that nobody ends beside their piece.
constexpr float kSettleTime = 220.f, kSettleSpeed = .0011f;  // ms; radians a ms, 63 degrees a second
constexpr float kStands = .0006f;                            // metres a ms: slower than this it begins to

void Bend(uhc::towbend::State& t, const char* unit, float heading, float turn, int ms, bool changing = false) {
  auto* visual = Field<char*>(unit, 0x60);
  if (!visual) return;
  auto* late = reinterpret_cast<float*>(visual + 0x6C);
  const float x = Field<float>(unit, 0x14), z = Field<float>(unit, 0x1C), dx = x-t.x, dz = z-t.z;
  t.x = x;
  t.z = z;
  if (ms < 0) {
    t.bend = late[0] == 0 && late[2] == 0 ? 0.f : std::remainder(heading-std::atan2(late[0], late[2]), kTwoPi);
  } else if (t.rolls && (!t.hitched || changing)) {
    const float back = std::min(std::abs(t.bend)*(1.f-std::exp(-float(ms)/kStraightTime)), kStraightSpeed*float(ms));
    t.bend -= std::copysign(back, t.bend);
  } else if (t.rolls) {
    t.bend += turn;
    const float piece = heading + t.stand.off - t.bend, way = std::hypot(dx, dz);
    if (way < kJump) t.bend -= (dx*std::cos(piece) - dz*std::sin(piece))/kAxle;
    const float stands = ms > 0 ? std::max(0.f, 1.f - way/(kStands*float(ms))) : 0.f;
    t.bendRate += (stands-t.bendRate)*(1.f-std::exp(-float(ms)/120.f));
    const float back = std::min(std::abs(t.bend)*(1.f-std::exp(-float(ms)/kSettleTime)), kSettleSpeed*float(ms));
    t.bend -= std::copysign(back*t.bendRate, t.bend);
  } else {
    // From one pace to the other over some 100 ms, so that the piece does not jerk as the turn ends.
    const float want = std::abs(turn) < .0005f*float(ms) ? 1.f/kStraightTime : 1.f/kBendTime;
    t.bendRate += (want-t.bendRate)*(1.f-std::exp(-float(ms)/60.f));
    t.bend += turn;
    const float back = std::min(std::abs(t.bend)*(1.f-std::exp(-t.bendRate*float(ms))), kStraightSpeed*float(ms));
    t.bend -= std::copysign(back, t.bend);
  }
  const float most = t.rolls ? kMostRolling : kHalfPi;
  t.bend = std::clamp(t.bend, -most, most);
  const float before = heading - t.bend/kNearer;
  late[0] = std::sin(before);
  late[1] = 0;
  late[2] = std::cos(before);
}

}  // namespace

namespace uhc::towbend {

// A unit that arrives before it has turned all the way is given its idle animation while the game goes on turning
// it, so its team glides round. They keep walking until the turn ends. The world's clock and the unit's heading
// decide it, for every player's units: the same on every machine.
void Follow(State& t, int id, char* unit, const char* mgr, int now, const wchar_t* key) {
  const float h = std::atan2(Field<float>(unit, 0x20), Field<float>(unit, 0x28));
  if (now == t.last) {
    if (t.rolls) Hold(t.stand, unit, nullptr);
    return Bend(t, unit, h, 0, 0);
  }
  const auto set = g_placed.find(id);
  const bool placed = set != g_placed.end() && std::abs(std::remainder(h-set->second, kTwoPi)) < kHalfPi;
  if (placed) {
    g_placed.erase(set);
    if (auto* visual = Field<char*>(unit, 0x60)) {
      *reinterpret_cast<float*>(visual + 0x6C) = std::sin(h);
      *reinterpret_cast<float*>(visual + 0x74) = std::cos(h);
    }
  }
  const bool next = !placed && t.last >= 0 && now > t.last && now-t.last <= 250;
  const float turn = next ? std::remainder(h-t.heading, kTwoPi) : 0.f;
  const int ms = next ? now-t.last : -1;
  const auto* action = Field<const char*>(mgr, 0x24);
  const bool changing = action && Field<std::uint8_t>(action, 0x60) == kChangesMode;
  float front = 0;
  if (t.rolls) {
    const bool moves = next && std::hypot(Field<float>(unit, 0x14)-t.x, Field<float>(unit, 0x1C)-t.z) > .0003f*float(ms);
    const Doing doing{t.hitched, changing, moves, turn, ms};
    front = Hold(t.stand, unit, &doing);
  }
  Bend(t, unit, h, turn+front, ms, changing);
  t.yaw += turn+front;  // the team's own turn
  t.late = next ? t.yaw - (t.yaw-t.late)*std::exp(-float(now-t.last)/40.f) : t.yaw;
  const bool turns = std::abs(turn+front) > .0003f*float(ms);  // 17 degrees a second
  t.still = turns || !next ? 0 : t.still+ms;
  t.heading = h;
  t.last = now;
  const auto* visual = Field<const char*>(unit, 0x60);
  const auto* model = visual ? Field<const char*>(visual, 0) : nullptr;
  auto* idle = IdleAction(mgr);
  if (!model || !idle || (t.stand.has && !t.hitched)) {  // an order has its own animation, and a turret turns alone
    t.walk = false;
    return;
  }
  auto& instead = *reinterpret_cast<int*>(idle + 0x78);
  if (t.walk) {
    if (t.still > 120) {  // the unit does not turn at every tick
      t.walk = false;
      if (instead == t.anim) instead = -1;  // and the game goes back to its own
    }
    return;
  }
  if (t.anim >= 0 && instead == t.anim) instead = -1;  // an order cut the last one short
  if (instead != -1 || std::abs(t.yaw-t.late) < .05f || !turns) return;  // 3 degrees
  const int walk = kWalkAnim(unit);
  if (Field<int>(model, 0x14) != walk && !kShowAnim(unit, walk, 0, nullptr)) return;
  *reinterpret_cast<float*>(unit + 0xB0) = 1.f;  // its pace: the game's own follows the unit's speed, now none
  instead = t.anim = walk;
  t.walk = true;
  static int told = 0;
  if (told < 12) {
    ++told;
    Log(L"%ls on unit %d at %d ms, walks until it has turned", key, id, now);
  }
}

void Placed(int id, float heading) { g_placed[id] = heading; }

void Rest(State& t) {
  t.last = -1;
  t.walk = false;
}

void TakeBack(State& t, const char* mgr) {
  if (t.anim < 0) return;
  if (auto* idle = IdleAction(mgr)) {
    if (Field<int>(idle, 0x78) == t.anim) *reinterpret_cast<int*>(idle + 0x78) = -1;
    t.anim = -1;
  }
}

// The number of the tactic name Limber, -1 if no tactics file has it. The names are read again in each game.
int LimberName() {
  static uhc::WorldRef previous;
  static int seen = -1, limber = -1;
  const auto* game = *reinterpret_cast<const char* const*>(kGame);
  const auto* world = game ? Field<const char*>(game, 0x13C) : nullptr;
  const auto* database = game ? Field<const char*>(game, 0x140) : nullptr;
  if (!world || !database) return -1;
  const int now = Field<int>(world, 0x108);
  if (world != previous || now < seen) {
    previous = world;
    limber = -1;
    const auto* names = Field<const wchar_t* const*>(database, 0x1FF0);
    for (int i = 0, count = Field<int>(database, 0x1FF4); names && i < count && limber < 0; ++i) {
      if (names[i] && _wcsicmp(names[i], L"Limber") == 0) limber = i;
    }
  }
  seen = now;
  return limber;
}

bool InTow(const char* unit, const char* mgr) {
  const auto* set = Field<const char*>(Field<const char*>(unit, 0x5C), 0x44);
  const auto* tactics = set ? Field<const char* const*>(set, 0x10) : nullptr;
  const int limber = LimberName(), now = Field<int>(mgr, 0xA8);
  bool any = false;
  for (int i = 0, count = tactics ? Field<int>(set, 0x14) : 0; i < count; ++i) {
    if (!tactics[i] || Field<int>(tactics[i], 8) != limber) continue;
    if (i == now) return true;
    any = true;
  }
  return !any;
}

}  // namespace uhc::towbend

namespace {

// Built once at startup, before the first tick.
std::vector<std::string> g_protos;
std::unordered_map<int, uhc::towbend::State> g_units;

bool Listed(const std::vector<std::string>& list, const char* name) {
  return std::any_of(list.begin(), list.end(), [name](const std::string& p) { return _stricmp(p.c_str(), name) == 0; });
}

bool Bends(const char* unit) {
  const auto* proto = unit ? Field<const char*>(unit, 0x5C) : nullptr;
  const auto* name = proto ? Field<const char*>(proto, 0x10) : nullptr;
  return name && Listed(g_protos, name);
}

void Tick(char* world, std::int32_t) {
  static uhc::WorldRef previous;
  static int scan = -1;
  const int now = Field<std::int32_t>(world, 0x108);
  const bool fresh = previous != world || now < scan;
  uhc::towbend::ClearStands(fresh);
  if (fresh) {
    g_units.clear();
    previous = world;
    scan = -1;
  }
  if (scan < 0 || now-scan >= 500) {
    scan = now;
    std::erase_if(g_units, [world](const auto& entry) { return !Bends(kUnitById(world, entry.first)); });
    const auto* units = Field<const char* const*>(world, 0x0C);
    const int count = std::min(Field<int>(world, 0x10), 0x40000);
    for (int i = 0; units && i < count; ++i) {
      if (Bends(units[i])) g_units[Field<int>(units[i], 0x10)].rolls = true;
    }
  }
  for (auto& [id, t] : g_units) {
    char* unit = kUnitById(world, id);
    const auto* mgr = Bends(unit) ? Field<const char*>(unit, 0x58) : nullptr;
    if (!mgr || Field<int>(unit, 0x6C) != -1) {
      uhc::towbend::Rest(t);
      continue;
    }
    if (Field<float>(unit, 0x64) <= 0) {  // it falls as bent as it was
      if (t.last >= 0) Bend(t, unit, std::atan2(Field<float>(unit, 0x20), Field<float>(unit, 0x28)), 0, 0);
      uhc::towbend::Hold(t.stand, unit, nullptr);
      continue;
    }
    static bool seen = false;
    if (!seen) {
      seen = true;
      uhc::Log(L"towBend: follows unit %d", id);
    }
    t.hitched = uhc::towbend::InTow(unit, mgr);
    uhc::towbend::Follow(t, id, unit, mgr, now, L"towBend:");
  }
}

}  // namespace

namespace uhc {

bool towbend::Listed(const char* unit) { return Bends(unit); }

Outcome ApplyTowBend(const Config& config) {
  const auto* entries = config.All("towBend");
  if (entries == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const auto& line : *entries) {
    if (line.empty() || std::any_of(line.begin(), line.end(), [](const std::string& name) { return name.empty(); })) {
      Log(L"towBend: expected <proto> [<proto> ...]");
      return Outcome::kFailed;
    }
    g_protos.insert(g_protos.end(), line.begin(), line.end());
  }
  if (!VerifyAll("towBend", {&sites::kUnitById, &sites::kMoveStartShowAnim, &sites::kMoveStartWalkAnim}) ||
      !towbend::PrepareStands() || !AddWorldTick(&Tick) || !AddEvenPace("towBend", &Bends)) {
    return Outcome::kFailed;
  }
  for (const auto& proto : g_protos) {
    Log(L"towBend: %hs", proto.c_str());
  }
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/features/towstand.h

```cpp
#pragma once

namespace uhc::towbend {

// A towed piece whose model has the bones `bone_hold` (its carriage) and `bone_dome` (its turret): unhitched, the
// carriage stays as it stopped and only the turret turns with the unit. Hitched again, both stay as they are until the
// unit moves on: then the carriage follows it, and the turret keeps looking where it looked, from the carriage.
struct Stand {
  bool has = false;      // its model has the bones
  bool placed = false;   // it stands where it was unhitched
  float off = 0;         // the carriage's heading less the unit's, as drawn
  float aim = 0;         // in tow, where the turret looks: its turn on the carriage
  float way = 0;         // and how far from there to its target as it gets ready to fire, the shorter way round
};

// What the unit does, for Stands.
struct Doing {
  bool hitched, changing;    // in tow; on its way from one mode to the other
  bool moves;                // it goes somewhere
  float turn;                // its turn in this tick
  int ms;                    // the tick; below 0 when there was none before it
};

// Once at startup, for the first piece of `towBend`: false when the pose hook cannot be had.
bool PrepareStands();
// Before the units of a tick.
void ClearStands(bool newWorld);
// Once per world tick for each unit, dead ones too (`doing` null: it lies as it stood). Returns how much the carriage's
// front turned on its own.
float Hold(Stand& stand, char* unit, const Doing* doing);

}  // namespace uhc::towbend
```

### src/features/towstand.cpp

```cpp
#include "towstand.h"

#include <Windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <unordered_map>

#include "../generated/sites.h"
#include "../grannyhooks.h"
#include "../log.h"

namespace {

using uhc::towbend::Stand;

constexpr float kPi = 3.141592654f, kTwoPi = 2*kPi;
constexpr float kSwing = kPi/2/1000;  // a ms, once it moves on: the horse comes round at a trot

struct Transform {
  std::uint32_t flags;
  float position[3], rotation[4], scale[9];
};
struct Bones {
  int hold = -1, dome = -1;
};

using SourceFn = const char*(__stdcall*)(const void* instance);
using FindFn = int(__stdcall*)(const void* skeleton, const char* name, int* index);
using LocalFn = Transform*(__stdcall*)(void* pose, int bone);

SourceFn g_source = nullptr;
FindFn g_find = nullptr;
LocalFn g_local = nullptr;

std::unordered_map<const void*, Bones> g_bones;    // by skeleton
std::unordered_map<const void*, Stand*> g_active;  // by the model's instance, built again at every tick

template <class T>
T Field(const void* object, std::size_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(object) + offset);
}

int Find(const void* skeleton, const char* name) {
  int index = -1;
  if (!g_find(skeleton, name, &index) || index < 0 || index >= Field<int>(skeleton, 4)) return -1;
  // It also answers for a name the skeleton lacks: look at the bone's own (156 bytes a bone).
  const char* own = Field<const char*>(Field<const char*>(skeleton, 8), index*156u);
  return own && _stricmp(own, name) == 0 ? index : -1;
}

const Bones* BonesOf(const void* instance) {
  const char* model = g_source(instance);
  const auto* skeleton = model ? Field<const void*>(model, 4) : nullptr;
  if (!skeleton) return nullptr;
  const auto [it, added] = g_bones.try_emplace(skeleton);
  if (added) it->second = {Find(skeleton, "bone_hold"), Find(skeleton, "bone_dome")};
  const Bones& b = it->second;
  return b.hold >= 0 && b.dome >= 0 ? &b : nullptr;
}

float Yaw(const Transform& t) {
  return t.flags & 2 ? std::remainder(2*std::atan2(t.rotation[1], t.rotation[3]), kTwoPi) : 0.f;
}

void SetYaw(Transform& t, float yaw) {
  t.rotation[0] = t.rotation[2] = 0;
  t.rotation[1] = std::sin(yaw/2);
  t.rotation[3] = std::cos(yaw/2);
  t.flags |= 2;
}

// The clip's pose, before it is drawn or anything asks for a bone. The turret's own turn in the clip, from none (in tow)
// to half round (ready to fire), says how far it has gone from where it looked to the unit's target.
void Pose(void* instance, int first, int count, void* pose) {
  if (g_active.empty() || first != 0 || !pose) return;
  const auto it = g_active.find(instance);
  const Bones* b = it == g_active.end() ? nullptr : BonesOf(instance);
  if (!b || std::max(b->hold, b->dome) >= count) return;
  Stand& s = *it->second;
  Transform *hold = g_local(pose, b->hold), *dome = g_local(pose, b->dome);
  if (!hold || !dome) return;
  const float ready = std::clamp(std::abs(Yaw(*dome))/kPi, 0.f, 1.f), target = kPi - s.off;
  const float way = std::remainder(target-s.aim, kTwoPi);
  s.way = ready < .001f || ready > .999f ? way : s.way + std::remainder(way-s.way, kTwoPi);  // not across to the other way
  if (s.off != 0) SetYaw(*hold, s.off);
  SetYaw(*dome, s.aim + s.way*ready);
}

}  // namespace

namespace uhc::towbend {

bool PrepareStands() {
  constexpr char key[] = "towBend";
  g_source = reinterpret_cast<SourceFn>(GrannyExport("_GrannyGetSourceModel@4", key));
  g_find = reinterpret_cast<FindFn>(GrannyExport("_GrannyFindBoneByName@12", key));
  g_local = reinterpret_cast<LocalFn>(GrannyExport("_GrannyGetLocalPoseTransform@8", key));
  return g_source && g_find && g_local && AddGrannySampleObserver(&Pose, key);
}

void ClearStands(bool newWorld) {
  g_active.clear();
  if (newWorld) g_bones.clear();
}

float Hold(Stand& s, char* unit, const Doing* doing) {
  auto* visual = Field<char*>(unit, 0x60);
  const auto* node = visual ? Field<const char*>(visual, 0x1C) : nullptr;
  auto* instance = node && Field<std::uint32_t>(node, 0) == 0x00B964A0 ? Field<void*>(node, 0x24) : nullptr;
  s.has = instance && BonesOf(instance);
  if (!s.has) return 0;
  g_active[instance] = &s;
  if (!doing) return 0;
  const Doing& d = *doing;
  if (d.ms < 0) {
    s.off = 0;
    s.aim = d.hitched ? 0.f : kPi;
    s.placed = !d.hitched;
    return 0;
  }
  const float held = s.off;
  if (!d.hitched || d.changing) {
    s.placed = true;
  } else if (d.moves) {
    s.placed = false;
  }
  if (s.placed) {
    s.off = std::remainder(s.off-d.turn, kTwoPi);
  } else {
    const float swing = kSwing*float(d.ms);
    s.off -= std::clamp(s.off, -swing, swing);
  }
  if (!d.hitched && !d.changing) s.aim = std::remainder(kPi-s.off, kTwoPi);
  static bool told = false;
  if (!told && !d.hitched && std::abs(s.off) > .1f) {
    told = true;
    Log(L"towBend: the carriage of unit %d stays as it stopped", Field<int>(unit, 0x10));
  }
  return d.hitched ? s.off-held : 0.f;
}

}  // namespace uhc::towbend
```

## towBend

Contract: [towBend](../porting-to-another-dll.md#towbend).

Besides the core helpers, it needs: [`worldref.h`](helpers.md#which-match-it-is), [`worldtick.h`](helpers.md#world-tick).

Sites: `UnitById` `0x44CC6D` (58 B), `MoveStartShowAnim` `0x486E40` (13 B), `MoveStartWalkAnim` `0x4888D2` (12 B).

### src/grannyhooks.h

```cpp
// The game's Granny pose sampling, owned here for every key that needs it: the IAT slot 0xB847AC of
// granny2!GrannySampleModelAnimations (an import bound at load time, no delay load). Every pose the game builds
// goes through it: the four sample sites (0x40768B, the bone frame getter's path that attachments and tags read;
// 0x4DB727; 0xADCC34 and 0xADCE4F, the draw) each sample a model instance [visual+24h] into the shared local pose
// [[0xC67318]+8] and then build its world pose from it (GrannyBuildWorldPose). An observer sees the local pose
// between the two and may change bones in it: what it writes shows in the draw and in every bone a later read takes.
// One owner, so two keys never write the slot twice.
#pragma once

namespace uhc {

// After the stock sampling of `modelInstance`'s bones [first, first + count) into `localPose` (granny_local_pose*).
using GrannySampleObserver = void (*)(void* modelInstance, int first, int count, void* localPose);

// Adds an observer, in kFeatures order. The first one points the IAT slot at the wrapper. False (logged with `who`)
// if the slot does not point at granny2.dll's GrannySampleModelAnimations (another DLL changed it).
bool AddGrannySampleObserver(GrannySampleObserver observer, const char* who);

// granny2.dll's export `name` (e.g. "_GrannyGetLocalPoseTransform@8"), or nullptr (logged with `who`).
void* GrannyExport(const char* name, const char* who);

}  // namespace uhc
```

### src/grannyhooks.cpp

```cpp
#include "grannyhooks.h"

#include <windows.h>

#include <cstdint>

#include "log.h"
#include "patch.h"

namespace uhc {
namespace {

// IAT slot of granny2!GrannySampleModelAnimations (docs/engine-symbols.md, "Turrets, facing and the Granny pose"). It
// holds a runtime address, so it is checked against GetProcAddress instead of generated/sites.h.
constexpr std::uint32_t kSlot = 0x00B847AC;
constexpr int kMaxObservers = 8;  // 5 keys add one

using SampleFn = void(__stdcall*)(void* modelInstance, int first, int count, void* localPose);

SampleFn g_stock = nullptr;
bool g_wrapped = false;
GrannySampleObserver g_observers[kMaxObservers] = {};
int g_observerCount = 0;

std::uint32_t Address(const void* p) { return static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(p)); }

void __stdcall SampleHook(void* modelInstance, int first, int count, void* localPose) {
  g_stock(modelInstance, first, count, localPose);
  for (int i = 0; i < g_observerCount; ++i) {
    g_observers[i](modelInstance, first, count, localPose);
  }
}

}  // namespace

void* GrannyExport(const char* name, const char* who) {
  HMODULE granny = GetModuleHandleW(L"granny2.dll");
  void* p = granny != nullptr ? reinterpret_cast<void*>(GetProcAddress(granny, name)) : nullptr;
  if (p == nullptr) {
    Log(L"%hs: granny2.dll has no %hs", who, name);
  }
  return p;
}

bool AddGrannySampleObserver(GrannySampleObserver observer, const char* who) {
  if (g_observerCount == kMaxObservers) {
    Log(L"%hs: too many Granny sample observers", who);
    return false;
  }
  if (!g_wrapped) {
    void* real = GrannyExport("_GrannySampleModelAnimations@16", who);
    if (real == nullptr || *reinterpret_cast<void* const*>(kSlot) != real) {
      Log(L"%hs: IAT slot 0x%08X does not point at granny2!GrannySampleModelAnimations", who, kSlot);
      return false;
    }
    g_stock = reinterpret_cast<SampleFn>(real);
    if (!WriteDword(kSlot, Address(reinterpret_cast<void*>(&SampleHook)))) {
      return false;
    }
    g_wrapped = true;
  }
  g_observers[g_observerCount++] = observer;
  return true;
}

}  // namespace uhc
```

### src/features/towbend.h

```cpp
#pragma once

#include "towstand.h"

namespace uhc::towbend {

// One unit in tow. Any key that bends a unit at the hitch keeps one of these per unit.
struct State {
  int last = -1;
  float heading = 0, yaw = 0, late = 0;  // the unit's turn so far, and as it was some 40 ms ago
  bool walk = false;                     // it is shown walking until the turn ends
  int still = 0;                         // ms since it last turned
  int anim = -1;                         // the walk last shown so
  float bend = 0;                        // how far the piece is behind the unit's turn, at the hitch
  float bendRate = 0;                    // and how fast it comes back, per ms
  bool rolls = false;                    // towBend: it rolls behind the hitch instead, from where that was
  bool hitched = true;                   // and only in tow: unhitched, it goes straight and stays so
  float x = 0, z = 0;
  Stand stand;                           // of a model whose turret alone turns to aim
};

// Once per world tick for a live unit in tow: bends it and keeps its team walking until the turn ends.
void Follow(State& state, int id, char* unit, const char* mgr, int now, const wchar_t* key);

// For a unit that is not in tow now.
void Rest(State& state);

// The unit was set elsewhere, with another heading: its piece is not bent by that (hitchBehind).
void Placed(int id, float heading);

// Takes back the walk that Follow has shown, for a unit that leaves the tow in the middle of a turn.
void TakeBack(State& state, const char* mgr);

// Whether the unit is in tow: in its tactic Limber, or in any if it has none of that name (a cart).
bool InTow(const char* unit, const char* mgr);

// Whether towBend bends this unit: another key that can leaves it to it.
bool Listed(const char* unit);

}  // namespace uhc::towbend
```

### src/features/towbend.cpp

```cpp
#include "towbend.h"

#include <Windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "../evenpace.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../worldref.h"
#include "../worldtick.h"

namespace {

constexpr float kTwoPi = 6.283185307f, kHalfPi = 1.570796327f;
constexpr std::uint8_t kIdle = 7, kChangesMode = 42;
constexpr std::uintptr_t kGame = 0x00C66234;

std::unordered_map<int, float> g_placed;  // units about to be set elsewhere, and the heading they will have

using UnitByIdFn = char*(__thiscall*)(char* world, std::int32_t id);
using ShowAnimFn = bool(__thiscall*)(char* unit, std::int32_t animation, std::int32_t variant, void* action);
using TacticAnimFn = std::int32_t(__thiscall*)(const char* unit);

const auto kUnitById = reinterpret_cast<UnitByIdFn>(uhc::sites::kUnitById.va);
const auto kShowAnim = reinterpret_cast<ShowAnimFn>(uhc::sites::kMoveStartShowAnim.va);
const auto kWalkAnim = reinterpret_cast<TacticAnimFn>(uhc::sites::kMoveStartWalkAnim.va);

template <class T>
T Field(const void* object, std::size_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(object) + offset);
}

// The unit's idle action, whose [78h] is the animation shown instead of its own while it is not -1.
char* IdleAction(const char* mgr) {
  char* action = Field<char*>(mgr, 0x24);
  return action != nullptr && Field<std::uint8_t>(action, 0x60) == kIdle ? action : nullptr;
}

// How far the piece bends at the hitch. The game keeps the direction the piece had ([visual+6Ch], a vector) and
// brings it 3 % nearer to the unit's at every update, so the angle goes by the frame rate. Here it goes by the
// world's clock, up to a right angle, or by the way the hitch has gone (towBend). Only the drawing reads it.
constexpr float kBendTime = 650.f;  // ms: a turn back on itself at 170 degrees a second bends it 90
constexpr float kStraightTime = 140.f, kStraightSpeed = .0045f;  // once it has turned: straight in half a second
constexpr float kNearer = .97f;
// A piece that rolls: its axle, this far behind the hitch, only goes where its wheels point, so the way the hitch
// goes turns it. The front wheels of a wagon do not turn further than this.
constexpr float kAxle = 1.7f, kMostRolling = 1.134f;  // metres; 65 degrees
constexpr float kJump = 1.5f;                         // metres in one tick: it was placed there, not driven
// Where it stops it comes round behind the team, no faster than the team turns, so that nobody ends beside their piece.
constexpr float kSettleTime = 220.f, kSettleSpeed = .0011f;  // ms; radians a ms, 63 degrees a second
constexpr float kStands = .0006f;                            // metres a ms: slower than this it begins to

void Bend(uhc::towbend::State& t, const char* unit, float heading, float turn, int ms, bool changing = false) {
  auto* visual = Field<char*>(unit, 0x60);
  if (!visual) return;
  auto* late = reinterpret_cast<float*>(visual + 0x6C);
  const float x = Field<float>(unit, 0x14), z = Field<float>(unit, 0x1C), dx = x-t.x, dz = z-t.z;
  t.x = x;
  t.z = z;
  if (ms < 0) {
    t.bend = late[0] == 0 && late[2] == 0 ? 0.f : std::remainder(heading-std::atan2(late[0], late[2]), kTwoPi);
  } else if (t.rolls && (!t.hitched || changing)) {
    const float back = std::min(std::abs(t.bend)*(1.f-std::exp(-float(ms)/kStraightTime)), kStraightSpeed*float(ms));
    t.bend -= std::copysign(back, t.bend);
  } else if (t.rolls) {
    t.bend += turn;
    const float piece = heading + t.stand.off - t.bend, way = std::hypot(dx, dz);
    if (way < kJump) t.bend -= (dx*std::cos(piece) - dz*std::sin(piece))/kAxle;
    const float stands = ms > 0 ? std::max(0.f, 1.f - way/(kStands*float(ms))) : 0.f;
    t.bendRate += (stands-t.bendRate)*(1.f-std::exp(-float(ms)/120.f));
    const float back = std::min(std::abs(t.bend)*(1.f-std::exp(-float(ms)/kSettleTime)), kSettleSpeed*float(ms));
    t.bend -= std::copysign(back*t.bendRate, t.bend);
  } else {
    // From one pace to the other over some 100 ms, so that the piece does not jerk as the turn ends.
    const float want = std::abs(turn) < .0005f*float(ms) ? 1.f/kStraightTime : 1.f/kBendTime;
    t.bendRate += (want-t.bendRate)*(1.f-std::exp(-float(ms)/60.f));
    t.bend += turn;
    const float back = std::min(std::abs(t.bend)*(1.f-std::exp(-t.bendRate*float(ms))), kStraightSpeed*float(ms));
    t.bend -= std::copysign(back, t.bend);
  }
  const float most = t.rolls ? kMostRolling : kHalfPi;
  t.bend = std::clamp(t.bend, -most, most);
  const float before = heading - t.bend/kNearer;
  late[0] = std::sin(before);
  late[1] = 0;
  late[2] = std::cos(before);
}

}  // namespace

namespace uhc::towbend {

// A unit that arrives before it has turned all the way is given its idle animation while the game goes on turning
// it, so its team glides round. They keep walking until the turn ends. The world's clock and the unit's heading
// decide it, for every player's units: the same on every machine.
void Follow(State& t, int id, char* unit, const char* mgr, int now, const wchar_t* key) {
  const float h = std::atan2(Field<float>(unit, 0x20), Field<float>(unit, 0x28));
  if (now == t.last) {
    if (t.rolls) Hold(t.stand, unit, nullptr);
    return Bend(t, unit, h, 0, 0);
  }
  const auto set = g_placed.find(id);
  const bool placed = set != g_placed.end() && std::abs(std::remainder(h-set->second, kTwoPi)) < kHalfPi;
  if (placed) {
    g_placed.erase(set);
    if (auto* visual = Field<char*>(unit, 0x60)) {
      *reinterpret_cast<float*>(visual + 0x6C) = std::sin(h);
      *reinterpret_cast<float*>(visual + 0x74) = std::cos(h);
    }
  }
  const bool next = !placed && t.last >= 0 && now > t.last && now-t.last <= 250;
  const float turn = next ? std::remainder(h-t.heading, kTwoPi) : 0.f;
  const int ms = next ? now-t.last : -1;
  const auto* action = Field<const char*>(mgr, 0x24);
  const bool changing = action && Field<std::uint8_t>(action, 0x60) == kChangesMode;
  float front = 0;
  if (t.rolls) {
    const bool moves = next && std::hypot(Field<float>(unit, 0x14)-t.x, Field<float>(unit, 0x1C)-t.z) > .0003f*float(ms);
    const Doing doing{t.hitched, changing, moves, turn, ms};
    front = Hold(t.stand, unit, &doing);
  }
  Bend(t, unit, h, turn+front, ms, changing);
  t.yaw += turn+front;  // the team's own turn
  t.late = next ? t.yaw - (t.yaw-t.late)*std::exp(-float(now-t.last)/40.f) : t.yaw;
  const bool turns = std::abs(turn+front) > .0003f*float(ms);  // 17 degrees a second
  t.still = turns || !next ? 0 : t.still+ms;
  t.heading = h;
  t.last = now;
  const auto* visual = Field<const char*>(unit, 0x60);
  const auto* model = visual ? Field<const char*>(visual, 0) : nullptr;
  auto* idle = IdleAction(mgr);
  if (!model || !idle || (t.stand.has && !t.hitched)) {  // an order has its own animation, and a turret turns alone
    t.walk = false;
    return;
  }
  auto& instead = *reinterpret_cast<int*>(idle + 0x78);
  if (t.walk) {
    if (t.still > 120) {  // the unit does not turn at every tick
      t.walk = false;
      if (instead == t.anim) instead = -1;  // and the game goes back to its own
    }
    return;
  }
  if (t.anim >= 0 && instead == t.anim) instead = -1;  // an order cut the last one short
  if (instead != -1 || std::abs(t.yaw-t.late) < .05f || !turns) return;  // 3 degrees
  const int walk = kWalkAnim(unit);
  if (Field<int>(model, 0x14) != walk && !kShowAnim(unit, walk, 0, nullptr)) return;
  *reinterpret_cast<float*>(unit + 0xB0) = 1.f;  // its pace: the game's own follows the unit's speed, now none
  instead = t.anim = walk;
  t.walk = true;
  static int told = 0;
  if (told < 12) {
    ++told;
    Log(L"%ls on unit %d at %d ms, walks until it has turned", key, id, now);
  }
}

void Placed(int id, float heading) { g_placed[id] = heading; }

void Rest(State& t) {
  t.last = -1;
  t.walk = false;
}

void TakeBack(State& t, const char* mgr) {
  if (t.anim < 0) return;
  if (auto* idle = IdleAction(mgr)) {
    if (Field<int>(idle, 0x78) == t.anim) *reinterpret_cast<int*>(idle + 0x78) = -1;
    t.anim = -1;
  }
}

// The number of the tactic name Limber, -1 if no tactics file has it. The names are read again in each game.
int LimberName() {
  static uhc::WorldRef previous;
  static int seen = -1, limber = -1;
  const auto* game = *reinterpret_cast<const char* const*>(kGame);
  const auto* world = game ? Field<const char*>(game, 0x13C) : nullptr;
  const auto* database = game ? Field<const char*>(game, 0x140) : nullptr;
  if (!world || !database) return -1;
  const int now = Field<int>(world, 0x108);
  if (world != previous || now < seen) {
    previous = world;
    limber = -1;
    const auto* names = Field<const wchar_t* const*>(database, 0x1FF0);
    for (int i = 0, count = Field<int>(database, 0x1FF4); names && i < count && limber < 0; ++i) {
      if (names[i] && _wcsicmp(names[i], L"Limber") == 0) limber = i;
    }
  }
  seen = now;
  return limber;
}

bool InTow(const char* unit, const char* mgr) {
  const auto* set = Field<const char*>(Field<const char*>(unit, 0x5C), 0x44);
  const auto* tactics = set ? Field<const char* const*>(set, 0x10) : nullptr;
  const int limber = LimberName(), now = Field<int>(mgr, 0xA8);
  bool any = false;
  for (int i = 0, count = tactics ? Field<int>(set, 0x14) : 0; i < count; ++i) {
    if (!tactics[i] || Field<int>(tactics[i], 8) != limber) continue;
    if (i == now) return true;
    any = true;
  }
  return !any;
}

}  // namespace uhc::towbend

namespace {

// Built once at startup, before the first tick.
std::vector<std::string> g_protos;
std::unordered_map<int, uhc::towbend::State> g_units;

bool Listed(const std::vector<std::string>& list, const char* name) {
  return std::any_of(list.begin(), list.end(), [name](const std::string& p) { return _stricmp(p.c_str(), name) == 0; });
}

bool Bends(const char* unit) {
  const auto* proto = unit ? Field<const char*>(unit, 0x5C) : nullptr;
  const auto* name = proto ? Field<const char*>(proto, 0x10) : nullptr;
  return name && Listed(g_protos, name);
}

void Tick(char* world, std::int32_t) {
  static uhc::WorldRef previous;
  static int scan = -1;
  const int now = Field<std::int32_t>(world, 0x108);
  const bool fresh = previous != world || now < scan;
  uhc::towbend::ClearStands(fresh);
  if (fresh) {
    g_units.clear();
    previous = world;
    scan = -1;
  }
  if (scan < 0 || now-scan >= 500) {
    scan = now;
    std::erase_if(g_units, [world](const auto& entry) { return !Bends(kUnitById(world, entry.first)); });
    const auto* units = Field<const char* const*>(world, 0x0C);
    const int count = std::min(Field<int>(world, 0x10), 0x40000);
    for (int i = 0; units && i < count; ++i) {
      if (Bends(units[i])) g_units[Field<int>(units[i], 0x10)].rolls = true;
    }
  }
  for (auto& [id, t] : g_units) {
    char* unit = kUnitById(world, id);
    const auto* mgr = Bends(unit) ? Field<const char*>(unit, 0x58) : nullptr;
    if (!mgr || Field<int>(unit, 0x6C) != -1) {
      uhc::towbend::Rest(t);
      continue;
    }
    if (Field<float>(unit, 0x64) <= 0) {  // it falls as bent as it was
      if (t.last >= 0) Bend(t, unit, std::atan2(Field<float>(unit, 0x20), Field<float>(unit, 0x28)), 0, 0);
      uhc::towbend::Hold(t.stand, unit, nullptr);
      continue;
    }
    static bool seen = false;
    if (!seen) {
      seen = true;
      uhc::Log(L"towBend: follows unit %d", id);
    }
    t.hitched = uhc::towbend::InTow(unit, mgr);
    uhc::towbend::Follow(t, id, unit, mgr, now, L"towBend:");
  }
}

}  // namespace

namespace uhc {

bool towbend::Listed(const char* unit) { return Bends(unit); }

Outcome ApplyTowBend(const Config& config) {
  const auto* entries = config.All("towBend");
  if (entries == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const auto& line : *entries) {
    if (line.empty() || std::any_of(line.begin(), line.end(), [](const std::string& name) { return name.empty(); })) {
      Log(L"towBend: expected <proto> [<proto> ...]");
      return Outcome::kFailed;
    }
    g_protos.insert(g_protos.end(), line.begin(), line.end());
  }
  if (!VerifyAll("towBend", {&sites::kUnitById, &sites::kMoveStartShowAnim, &sites::kMoveStartWalkAnim}) ||
      !towbend::PrepareStands() || !AddWorldTick(&Tick) || !AddEvenPace("towBend", &Bends)) {
    return Outcome::kFailed;
  }
  for (const auto& proto : g_protos) {
    Log(L"towBend: %hs", proto.c_str());
  }
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/features/towstand.h

```cpp
#pragma once

namespace uhc::towbend {

// A towed piece whose model has the bones `bone_hold` (its carriage) and `bone_dome` (its turret): unhitched, the
// carriage stays as it stopped and only the turret turns with the unit. Hitched again, both stay as they are until the
// unit moves on: then the carriage follows it, and the turret keeps looking where it looked, from the carriage.
struct Stand {
  bool has = false;      // its model has the bones
  bool placed = false;   // it stands where it was unhitched
  float off = 0;         // the carriage's heading less the unit's, as drawn
  float aim = 0;         // in tow, where the turret looks: its turn on the carriage
  float way = 0;         // and how far from there to its target as it gets ready to fire, the shorter way round
};

// What the unit does, for Stands.
struct Doing {
  bool hitched, changing;    // in tow; on its way from one mode to the other
  bool moves;                // it goes somewhere
  float turn;                // its turn in this tick
  int ms;                    // the tick; below 0 when there was none before it
};

// Once at startup, for the first piece of `towBend`: false when the pose hook cannot be had.
bool PrepareStands();
// Before the units of a tick.
void ClearStands(bool newWorld);
// Once per world tick for each unit, dead ones too (`doing` null: it lies as it stood). Returns how much the carriage's
// front turned on its own.
float Hold(Stand& stand, char* unit, const Doing* doing);

}  // namespace uhc::towbend
```

### src/features/towstand.cpp

```cpp
#include "towstand.h"

#include <Windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <unordered_map>

#include "../generated/sites.h"
#include "../grannyhooks.h"
#include "../log.h"

namespace {

using uhc::towbend::Stand;

constexpr float kPi = 3.141592654f, kTwoPi = 2*kPi;
constexpr float kSwing = kPi/2/1000;  // a ms, once it moves on: the horse comes round at a trot

struct Transform {
  std::uint32_t flags;
  float position[3], rotation[4], scale[9];
};
struct Bones {
  int hold = -1, dome = -1;
};

using SourceFn = const char*(__stdcall*)(const void* instance);
using FindFn = int(__stdcall*)(const void* skeleton, const char* name, int* index);
using LocalFn = Transform*(__stdcall*)(void* pose, int bone);

SourceFn g_source = nullptr;
FindFn g_find = nullptr;
LocalFn g_local = nullptr;

std::unordered_map<const void*, Bones> g_bones;    // by skeleton
std::unordered_map<const void*, Stand*> g_active;  // by the model's instance, built again at every tick

template <class T>
T Field(const void* object, std::size_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(object) + offset);
}

int Find(const void* skeleton, const char* name) {
  int index = -1;
  if (!g_find(skeleton, name, &index) || index < 0 || index >= Field<int>(skeleton, 4)) return -1;
  // It also answers for a name the skeleton lacks: look at the bone's own (156 bytes a bone).
  const char* own = Field<const char*>(Field<const char*>(skeleton, 8), index*156u);
  return own && _stricmp(own, name) == 0 ? index : -1;
}

const Bones* BonesOf(const void* instance) {
  const char* model = g_source(instance);
  const auto* skeleton = model ? Field<const void*>(model, 4) : nullptr;
  if (!skeleton) return nullptr;
  const auto [it, added] = g_bones.try_emplace(skeleton);
  if (added) it->second = {Find(skeleton, "bone_hold"), Find(skeleton, "bone_dome")};
  const Bones& b = it->second;
  return b.hold >= 0 && b.dome >= 0 ? &b : nullptr;
}

float Yaw(const Transform& t) {
  return t.flags & 2 ? std::remainder(2*std::atan2(t.rotation[1], t.rotation[3]), kTwoPi) : 0.f;
}

void SetYaw(Transform& t, float yaw) {
  t.rotation[0] = t.rotation[2] = 0;
  t.rotation[1] = std::sin(yaw/2);
  t.rotation[3] = std::cos(yaw/2);
  t.flags |= 2;
}

// The clip's pose, before it is drawn or anything asks for a bone. The turret's own turn in the clip, from none (in tow)
// to half round (ready to fire), says how far it has gone from where it looked to the unit's target.
void Pose(void* instance, int first, int count, void* pose) {
  if (g_active.empty() || first != 0 || !pose) return;
  const auto it = g_active.find(instance);
  const Bones* b = it == g_active.end() ? nullptr : BonesOf(instance);
  if (!b || std::max(b->hold, b->dome) >= count) return;
  Stand& s = *it->second;
  Transform *hold = g_local(pose, b->hold), *dome = g_local(pose, b->dome);
  if (!hold || !dome) return;
  const float ready = std::clamp(std::abs(Yaw(*dome))/kPi, 0.f, 1.f), target = kPi - s.off;
  const float way = std::remainder(target-s.aim, kTwoPi);
  s.way = ready < .001f || ready > .999f ? way : s.way + std::remainder(way-s.way, kTwoPi);  // not across to the other way
  if (s.off != 0) SetYaw(*hold, s.off);
  SetYaw(*dome, s.aim + s.way*ready);
}

}  // namespace

namespace uhc::towbend {

bool PrepareStands() {
  constexpr char key[] = "towBend";
  g_source = reinterpret_cast<SourceFn>(GrannyExport("_GrannyGetSourceModel@4", key));
  g_find = reinterpret_cast<FindFn>(GrannyExport("_GrannyFindBoneByName@12", key));
  g_local = reinterpret_cast<LocalFn>(GrannyExport("_GrannyGetLocalPoseTransform@8", key));
  return g_source && g_find && g_local && AddGrannySampleObserver(&Pose, key);
}

void ClearStands(bool newWorld) {
  g_active.clear();
  if (newWorld) g_bones.clear();
}

float Hold(Stand& s, char* unit, const Doing* doing) {
  auto* visual = Field<char*>(unit, 0x60);
  const auto* node = visual ? Field<const char*>(visual, 0x1C) : nullptr;
  auto* instance = node && Field<std::uint32_t>(node, 0) == 0x00B964A0 ? Field<void*>(node, 0x24) : nullptr;
  s.has = instance && BonesOf(instance);
  if (!s.has) return 0;
  g_active[instance] = &s;
  if (!doing) return 0;
  const Doing& d = *doing;
  if (d.ms < 0) {
    s.off = 0;
    s.aim = d.hitched ? 0.f : kPi;
    s.placed = !d.hitched;
    return 0;
  }
  const float held = s.off;
  if (!d.hitched || d.changing) {
    s.placed = true;
  } else if (d.moves) {
    s.placed = false;
  }
  if (s.placed) {
    s.off = std::remainder(s.off-d.turn, kTwoPi);
  } else {
    const float swing = kSwing*float(d.ms);
    s.off -= std::clamp(s.off, -swing, swing);
  }
  if (!d.hitched && !d.changing) s.aim = std::remainder(kPi-s.off, kTwoPi);
  static bool told = false;
  if (!told && !d.hitched && std::abs(s.off) > .1f) {
    told = true;
    Log(L"towBend: the carriage of unit %d stays as it stopped", Field<int>(unit, 0x10));
  }
  return d.hitched ? s.off-held : 0.f;
}

}  // namespace uhc::towbend
```

## towTurn

Contract: [towTurn](../porting-to-another-dll.md#towturn).

Besides the core helpers, it needs: [`worldref.h`](helpers.md#which-match-it-is), [`worldtick.h`](helpers.md#world-tick).

Sites: `BStringFree` `0x4010CA` (31 B), `BStringFromWide` `0x401A12` (40 B), `TowTurnShowPart` `0x4264C3` (12 B), `UnitById` `0x44CC6D` (58 B), `TowTurnGroupWay` `0x480FC2` (32 B), `MoveStartShowAnim` `0x486E40` (13 B), `MoveStartWalkAnim` `0x4888D2` (12 B), `MoveStartResolveAnim` `0x49DCD4` (19 B), `TowTurnMemberPace` `0x4F9BCB` (12 B), `TowTurnPace` `0x4FA335` (10 B), `TowTurnWayLeft` `0x4FA8F8` (26 B), `TowTurnHold` `0x4FAAB5` (7 B), `TowTurnAheadPace` `0x6A9DC5` (12 B).

### src/features/towturn.cpp

```cpp
// towTurn: a team in tow turns as it goes, in a curve, instead of sliding sideways while it comes round.
//
// Stock: an order sends a unit at once at full speed along its new way, while its heading follows at the proto's
// TurnRate (3 radians a second for the Fahrpanzer). The team stands well ahead of the point the unit turns about, so in
// a turn of 90 degrees the horse goes 4 m sideways in half a second, and the piece slides sideways meanwhile.
//
// towTurn <proto> <degrees a second> <metres> [<left clip> <right clip>]: in tow, a member of a moving group steps along
// its own heading, which turns toward the way no faster than that and takes a moment to get going; it slows down a little for it, and as much
// as it must when it could not reach the end of the way in such a curve. It aims well ahead on the line its place in the
// group goes along, so it comes back to that line without weaving. Behind its place it runs to catch up, at up to one
// and a half times its pace as every unit of the game does, and nobody slows down for it: only when all of a group are
// behind, as after half a turn, do its places wait, which go on by themselves. The last metre is the game's own step.
// Standing, it turns no faster either. The walk is shown at the pace of the team, which goes round that many metres
// ahead. Hitched up again, the unit takes the heading its carriage kept while it was deployed, and turns from there.
// The two clips are of the pieces the unit carries (its team): one takes over from their walk, in the middle of a stride,
// while the shafts swing them sideways. They are only drawn.
// It changes the simulation: everything here comes from the unit's and its group's own state and the world's clock.
// Hooks: hooks/towturn_hooks.asm.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../memberstep.h"
#include "../patch.h"
#include "../worldref.h"
#include "../worldtick.h"
#include "hitchbehind.h"
#include "towbend.h"
#include "towturn.h"

extern "C" {
void UhcTowTurnHoldHook();
}

namespace {

constexpr float kTwoPi = 6.283185307f;
constexpr float kStarts = 180.f, kEnds = 150.f;  // ms until a turn has its full rate, and in which it ends
constexpr float kSlows = .25f, kWide = .785f;    // so much slower with this far to turn, or more (45 degrees)
constexpr float kBehind = 2.4f;                  // with this far to turn, or more, both sides are as good (137 degrees)
constexpr float kLeast = .15f;                   // of its pace, that a unit never goes under: it would lose its way
constexpr float kAhead = 4.5f, kNear = 1.f;       // metres: how far on along the line it aims, or as far as the line is; the game's own last step
constexpr float kLags = .5f, kStops = 3.5f;      // metres behind its place: the group begins to slow down, and stands
constexpr float kWaits = .15f;                   // of its pace, that a group always keeps
constexpr float kCatches = .5f, kLets = .3f;     // of its pace: so much faster at most behind its place, and slower ahead of it
constexpr float kPerMetre = .3f, kEases = .1f;  // and the change for each metre behind, and ahead
constexpr float kRuns = .35f;                    // with this far to turn, or more, it does not run (20 degrees)
constexpr float kLeastAhead = .4f;               // of its pace, when it is far ahead with little way left
constexpr std::uintptr_t kGame = 0x00C66234;     // game; +13Ch world, whose +104h is the update's time in s
constexpr std::uint8_t kChangesMode = 42;

struct Team {
  std::string proto;
  float rate;    // radians a ms
  float reach;   // metres from the point the unit turns about to its team
  std::wstring clips[2];             // what the team shows in a turn to the left and to the right, or none
  int anims[2] = {-1, -1};           // their numbers, in this game
};

struct State {
  int last = -1;
  float heading = 0;    // at the last tick
  float rate = 0;       // of the turn, now
  float side = 0;       // and which way it goes
  bool steered = false; // the step of this update chose where it looks
  float looks = 0;      // there
  bool rests = false;   // it is on its last metre, or stands at the end of its way
  float faces = 0;      // the way its group went there
  float x = 0, z = 0;
  float swing = 0, pace = 0;  // the team's own way, sideways and forward, metres a ms, evened
  int shown = 0;        // the clip of a turn: -1 to the left, 1 to the right
  bool tow = true;      // it was in tow then
  float stood = 0;      // the heading in which it was unhitched
  bool placed = false;  // and it was, in this game
};

using GroupWayFn = const float*(__thiscall*)(const char* group);
using WayLeftFn = float(__thiscall*)(const char* group);
using WalkAnimFn = std::int32_t(__thiscall*)(const char* unit);
using MemberPaceFn = float(__thiscall*)(const char* group, const char* unit);
using ResolveFn = std::int32_t(__thiscall*)(const void* unit, void* const* name);
using ShowPartFn = bool(__thiscall*)(char* visual, int animation, int variant, int repeats);
using StringFromFn = void*(__thiscall*)(void* str, const wchar_t* text);
using StringFreeFn = void(__thiscall*)(void* str);
const auto kResolve = reinterpret_cast<ResolveFn>(uhc::sites::kMoveStartResolveAnim.va);
const auto kShowPart = reinterpret_cast<ShowPartFn>(uhc::sites::kTowTurnShowPart.va);
const auto kStringFrom = reinterpret_cast<StringFromFn>(uhc::sites::kBStringFromWide.va);
const auto kStringFree = reinterpret_cast<StringFreeFn>(uhc::sites::kBStringFree.va);
const auto kGroupWay = reinterpret_cast<GroupWayFn>(uhc::sites::kTowTurnGroupWay.va);
const auto kMemberPace = reinterpret_cast<MemberPaceFn>(uhc::sites::kTowTurnMemberPace.va);
const auto kWalkAnim = reinterpret_cast<WalkAnimFn>(uhc::sites::kMoveStartWalkAnim.va);
const auto kWayLeft = reinterpret_cast<WayLeftFn>(uhc::sites::kTowTurnWayLeft.va);

std::vector<Team> g_teams;
const char* g_held = nullptr;  // the group whose members are stepping, and how far behind the first of them is
float g_lag = 0;
std::map<int, State> g_units;

template <class T>
T Field(const void* object, std::size_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(object) + offset);
}

Team* TeamOf(const char* unit) {
  const auto* proto = unit ? Field<const char*>(unit, 0x5C) : nullptr;
  const auto* name = proto ? Field<const char*>(proto, 0x10) : nullptr;
  for (Team& t : g_teams) {
    if (name && _stricmp(t.proto.c_str(), name) == 0) return &t;
  }
  return nullptr;
}

Team* TeamInTow(const char* unit) {
  Team* team = TeamOf(unit);
  const auto* mgr = team ? Field<const char*>(unit, 0x58) : nullptr;
  return mgr && uhc::towbend::InTow(unit, mgr) ? team : nullptr;
}

float Heading(const char* unit) { return std::atan2(Field<float>(unit, 0x20), Field<float>(unit, 0x28)); }

// The unit's forward and right about its up. What its mover wants to face stays: it goes on turning there.
void Turn(char* unit, float by) {
  const float c = std::cos(by), n = std::sin(by);
  for (const std::size_t at : {0x20u, 0x38u}) {
    auto* v = reinterpret_cast<float*>(unit + at);
    const float x = v[0], z = v[2];
    v[0] = x*c + z*n;
    v[2] = z*c - x*n;
  }
}

// The number of an animation of a piece's own file, -1 if it has none of that name. The game's function takes the unit
// and looks only at its visual (+60h).
int AnimOf(const char* piece, const std::wstring& clip) {
  char owner[0x64] = {};
  std::memcpy(owner+0x60, &piece, sizeof piece);
  void* name = nullptr;
  kStringFrom(&name, clip.c_str());
  const int animation = kResolve(owner, &name);
  kStringFree(&name);
  return animation;
}

// The pieces that walk with the unit take the clip of the turn, or go back to its walk, at the same moment of the stride:
// the three clips have the same beats and the game goes from one to the other in a quarter of a second.
void ShowTurn(const State& s, Team& team, char* unit) {
  auto* visual = Field<char*>(unit, 0x60);
  const auto* now = visual ? Field<const char*>(visual, 0) : nullptr;
  if (!now || team.clips[0].empty()) return;
  const int walk = Field<int>(now, 0x14), count = std::min(Field<int>(visual, 0x28), 16);
  char* const* pieces = Field<char* const*>(visual, 0x24);
  for (int i = 0; pieces && i < count; ++i) {
    const auto* shown = pieces[i] ? Field<const char*>(pieces[i], 0) : nullptr;
    if (!shown) continue;
    const int is = Field<int>(shown, 0x14);
    const bool turning = is >= 0 && (is == team.anims[0] || is == team.anims[1]);
    if (s.shown == 0 ? !turning : !turning && is != walk) continue;
    int want = walk;
    if (s.shown != 0) {
      int& known = team.anims[s.shown > 0];
      if (known < 0) known = AnimOf(pieces[i], team.clips[s.shown > 0]);
      want = known;
    }
    if (want < 0 || want == is) continue;
    const float clock = Field<float>(pieces[i], 8);
    const int repeats = Field<std::uint8_t>(pieces[i], 0x10);  // as its walk does: without it the clip stays at its end
    if (kShowPart(pieces[i], want, 0, repeats)) *reinterpret_cast<float*>(pieces[i] + 8) = clock;
  }
}

// Which clip: the turn's while the team goes more than some 18 degrees to one side of where its shafts point.
void ChooseTurn(State& s, Team& team, char* unit, float side, float on, float ms) {
  const float share = 1.f - std::exp(-ms/60.f);
  s.swing += (side-s.swing)*share;
  s.pace += (on-s.pace)*share;
  const float size = std::abs(s.swing), most = (s.shown != 0 ? .21f : .32f)*s.pace;
  const int to = s.swing > 0 ? 1 : -1;
  s.shown = size > most && size > .0003f && (s.shown == 0 || s.shown == to) ? to : 0;
  const auto* visual = Field<const char*>(unit, 0x60);
  const auto* now = visual ? Field<const char*>(visual, 0) : nullptr;
  if (now && Field<int>(now, 0x14) != kWalkAnim(unit)) s.shown = 0;  // it runs: that has other beats
  ShowTurn(s, team, unit);
}

// How far it turns in this update, from h toward another heading: the turn takes a moment to begin and to end.
float Toward(State& s, const Team& team, float h, float to, float ms) {
  float turn = std::remainder(to-h, kTwoPi);
  // In the middle of such a turn it goes on to the side it began. A small turn of before says nothing about the side.
  if (std::abs(turn) > kBehind && std::abs(s.side) > kBehind && turn*s.side < 0) turn += std::copysign(kTwoPi, s.side);
  const float size = std::abs(turn);
  if (turn*s.side < 0) s.rate = 0;
  s.side = turn;
  s.rate = std::min({s.rate + team.rate*ms/kStarts, team.rate, size/kEnds});
  return std::copysign(std::min(s.rate*ms, size), turn);
}

void Follow(State& s, Team& team, char* unit, const char* mgr, int now) {
  if (now == s.last) return;
  const bool next = s.last >= 0 && now > s.last && now-s.last <= 250;
  const auto* action = Field<const char*>(mgr, 0x24);
  const bool tow = uhc::towbend::InTow(unit, mgr) && !(action && Field<std::uint8_t>(action, 0x60) == kChangesMode);
  float h = Heading(unit);
  const float x = Field<float>(unit, 0x14), z = Field<float>(unit, 0x1C);
  float swings = 0, goes = 0;
  if (!next) {
    s.rate = 0;
  } else if (!tow) {
    if (s.tow) {
      s.stood = s.heading;
      s.placed = true;
    }
  } else if (!s.tow) {
    if (s.placed && !uhc::hitchbehind::Listed(unit)) {  // that key has set its heading
      Turn(unit, std::remainder(s.stood-h, kTwoPi));
      h = s.stood;
    }
    s.placed = false;
    s.rate = 0;
    s.rests = false;
  } else {
    const float ms = float(now-s.last);
    if (!s.steered && std::hypot(x-s.x, z-s.z) > .02f) s.rests = false;  // it goes somewhere, by another step than a group's
    if (s.steered) {  // the game's own turn comes after the step, and would take back most of it
      Turn(unit, std::remainder(s.looks-h, kTwoPi));
      h = s.looks;
    } else if (s.rests) {  // left alone it would turn to where the last few centimetres of its way went
      const float to = s.heading + Toward(s, team, s.heading, s.faces, ms);
      Turn(unit, std::remainder(to-h, kTwoPi));
      h = std::remainder(to, kTwoPi);
    }
    const bool ours = s.steered || s.rests;
    const float turn = std::remainder(h-s.heading, kTwoPi);
    if (std::abs(turn) < 1e-5f*ms && !ours) {
      s.rate = std::max(0.f, s.rate - team.rate*ms/kStarts);
    } else {
      if (!ours) s.rate = std::min(team.rate, s.rate + team.rate*ms/kStarts);
      const float most = s.rate*ms;
      if (!ours && std::abs(turn) > most) {
        const float by = std::copysign(most, turn);
        Turn(unit, by-turn);
        h = std::remainder(s.heading+by, kTwoPi);
      }
      // The walk's pace: the way the team goes, forward with the unit and sideways round it. The step has set it for the
      // way forward and for the walk, jog or run it is shown in.
      const float side = team.reach*std::remainder(h-s.heading, kTwoPi)/ms, on = std::hypot(x-s.x, z-s.z)/ms;
      swings = side;
      goes = on;
      const float walk = Field<float>(Field<const char*>(unit, 0x5C), 0x80)/1000.f;
      auto& shown = *reinterpret_cast<float*>(unit + 0xB0);
      const float goesAt = shown > 0 && on > 0 ? on/shown : walk;  // of the clip that is shown
      if (goesAt > 0) shown = std::max(shown, std::min(1.4f, std::hypot(side, on)/std::max(goesAt, walk)));
    }
  }
  if (next && tow && s.tow) {
    if (goes == 0) goes = std::hypot(x-s.x, z-s.z)/float(now-s.last);
    ChooseTurn(s, team, unit, swings, goes, float(now-s.last));
  } else {
    s.shown = 0;
    s.swing = s.pace = 0;
  }
  s.steered = false;
  s.last = now;
  s.heading = h;
  s.x = x;
  s.z = z;
  s.tow = tow;
}

void Tick(char* world, std::int32_t) {
  static uhc::WorldRef previous;
  static int scan = -1;
  const int now = Field<int>(world, 0x108);
  if (previous != world || now < scan) {
    g_units.clear();
    for (Team& t : g_teams) t.anims[0] = t.anims[1] = -1;
    previous = world;
    scan = -1;
  }
  const auto* units = Field<char* const*>(world, 0x0C);
  const int count = std::min(Field<int>(world, 0x10), 0x40000);
  if (!units) return;
  if (scan < 0 || now-scan >= 500) {
    scan = now;
    for (int i = 0; i < count; ++i) {
      if (TeamOf(units[i])) g_units.try_emplace(Field<int>(units[i], 0x10));
    }
  }
  for (auto it = g_units.begin(); it != g_units.end();) {
    const int slot = it->first & 0x3FFFF;
    char* unit = slot < count ? units[slot] : nullptr;
    Team* team = unit && Field<int>(unit, 0x10) == it->first ? TeamOf(unit) : nullptr;
    if (!team) {
      it = g_units.erase(it);
      continue;
    }
    const auto* mgr = Field<const char*>(unit, 0x58);
    if (!mgr || Field<int>(unit, 0x6C) != -1 || Field<float>(unit, 0x64) <= 0) {  // garrisoned, or dead
      it->second.last = -1;
    } else {
      Follow(it->second, *team, unit, mgr, now);
    }
    ++it;
  }
}

}  // namespace

// The step of a member of a moving group: the unit vector it goes along, its pace, and its entry in the group.
void TowTurnStep(const char* group, char* unit, float* way, float* pace, const char* place) {
  const Team* team = *pace > 0 ? TeamInTow(unit) : nullptr;  // deployed, it goes as the game has it
  if (!team) return;
  const auto* world = Field<const char*>(*reinterpret_cast<const char* const*>(kGame), 0x13C);
  const float ms = Field<float>(world, 0x104)*1000.f, left = kWayLeft(group);
  const float* on = kGroupWay(group);
  // its place seen along the group's way and across it, and what is left of that way to where its place will be
  const float toX = Field<float>(place, 0x18)-Field<float>(unit, 0x14), toZ = Field<float>(place, 0x20)-Field<float>(unit, 0x1C);
  const float away = std::hypot(toX, toZ), along = toX*on[0] + toZ*on[2], rest = std::max(0.f, along + left);
  const float sideX = toX - on[0]*along, sideZ = toZ - on[2]*along;
  const float ahead = std::min(std::max(kAhead, std::hypot(sideX, sideZ)), rest), x = sideX + on[0]*ahead, z = sideZ + on[2]*ahead;
  if (ms <= 0) return;
  g_lag = g_held == group ? std::min(g_lag, along) : along;
  g_held = group;
  State& s = g_units[Field<int>(unit, 0x10)];
  const float h = Heading(unit);
  s.steered = true;
  s.rests = std::hypot(x, z) < .05f || (left < kNear && away < kNear);
  if (s.rests) {  // the last metre is the game's step, to its very place; it only looks where the others look
    s.faces = std::atan2(on[0], on[2]);
    s.looks = std::remainder(h + Toward(s, *team, h, s.faces, ms), kTwoPi);
    return;
  }
  const float by = Toward(s, *team, h, std::atan2(x, z), ms), more = std::abs(s.side)-std::abs(by);
  s.looks = std::remainder(h+by, kTwoPi);
  way[0] = std::sin(h+by);
  way[1] = 0;
  way[2] = std::cos(h+by);
  const float wide = std::min(1.f, more/kWide), across = more < kTwoPi/4 ? std::sin(more) : 1.f;
  // Ahead of its place it slows down so as to come to the end of the way with it, and not to stand there and wait.
  const float hurry = 1.f + std::min(along*kPerMetre, kCatches)*std::max(0.f, 1.f - more/kRuns);
  const float early = std::min(left > 0 ? std::max(rest/left, kLeastAhead) : 1.f, 1.f + std::max(along*kEases, -kLets));
  const float own = kMemberPace(group, unit)*(along > 0 ? hurry : early);
  if (own <= 0) return;
  float share = 1.f - kSlows*wide*wide*(3.f-2.f*wide);
  if (across > .05f) share = std::min(share, team->rate*1000.f*.45f*std::hypot(sideX, sideZ, rest)/across / own);
  *pace = own*std::max(share, kLeast);
}

// The pace the group is about to ease toward, [group+80h], once its members have stepped.
extern "C" void __stdcall UhcTowTurnHold(char* group) {
  if (g_held == group) {
    const auto* world = Field<const char*>(*reinterpret_cast<const char* const*>(kGame), 0x13C);
    const auto* units = Field<const char* const*>(world, 0x0C);
    const auto* members = Field<const int*>(group, 0x98);
    bool all = true;  // with other units in it, those are in their places
    for (int i = 0; i < Field<int>(group, 0x9C) && all; ++i) {
      const int slot = members[i] & 0x3FFFF;
      all = slot >= Field<int>(world, 0x10) || !units[slot] || TeamInTow(units[slot]);
    }
    if (all) *reinterpret_cast<float*>(group + 0x80) *= std::clamp((kStops-g_lag)/(kStops-kLags), kWaits, 1.f);
  }
  g_held = nullptr;
}

namespace uhc {

float towturn::Reach(const char* unit) {
  const Team* team = TeamOf(unit);
  return team ? team->reach : 0.f;
}

Outcome ApplyTowTurn(const Config& config) {
  const auto* entries = config.All("towTurn");
  if (entries == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const auto& line : *entries) {
    const bool whole = line.size() == 3 || line.size() == 5;
    const float rate = whole ? std::strtof(line[1].c_str(), nullptr) : 0.f;
    const float reach = whole ? std::strtof(line[2].c_str(), nullptr) : 0.f;
    if (!(rate >= 5.f && rate <= 1000.f) || !(reach >= 0.f && reach <= 20.f) || line[0].empty()) {
      Log(L"towTurn: expected <proto> <degrees a second, 5 to 1000> <metres to the team, 0 to 20> [<left clip> <right clip>]");
      return Outcome::kFailed;
    }
    Team team{line[0], rate*kTwoPi/360.f/1000.f, reach};
    for (std::size_t i = 3; i < line.size(); ++i) team.clips[i-3].assign(line[i].begin(), line[i].end());
    g_teams.push_back(std::move(team));
  }
  if (!VerifyAll("towTurn", {&sites::kTowTurnGroupWay,
                             &sites::kTowTurnWayLeft, &sites::kTowTurnHold, &sites::kTowTurnMemberPace, &sites::kTowTurnShowPart,
                             &sites::kMoveStartResolveAnim, &sites::kMoveStartWalkAnim, &sites::kBStringFromWide,
                             &sites::kBStringFree}) || !AddWorldTick(&Tick) ||
      !AddMemberStep("towTurn", &TowTurnStep) ||
      !WriteJmp(sites::kTowTurnHold.va, reinterpret_cast<const void*>(&UhcTowTurnHoldHook), 7)) {
    return Outcome::kFailed;
  }
  for (const Team& t : g_teams) {
    Log(L"towTurn: %hs turns at %.0f degrees a second in tow, its team %.2f m ahead", t.proto.c_str(),
        double(t.rate*1000.f*360.f/kTwoPi), double(t.reach));
  }
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/towturn_hooks.asm

```asm
; The hook of towTurn in a group's update. Its step of a member goes through memberstep_hooks.asm. It is entered through a jmp written
; over the stock code and leaves through an explicit jmp to a verified continuation.
.686
.model flat, c
option casemap :none

include common.inc

UhcTowTurnHold PROTO STDCALL grp:DWORD

.data
holdNext    dd 004FAABCh    ; mov edx,[esi]
easePace    dd 004FAADFh    ; void thiscall(group): its pace [+84h] eases toward [+80h]

.code

; Replaces mov ecx,esi / call 4FAADFh (7 bytes) at 0x4FAAB5 in FUN_004FAA5D, the group's update: ESI = the group, whose
; members have stepped (0x4FAA73) and whose [+80h] holds the pace it is to have. EAX, ECX, EDX and the flags are dead.
UhcTowTurnHoldHook PROC
    push esi
    call UhcTowTurnHold
    mov ecx, esi                        ; stolen
    call easePace                       ; stolen
    jmp holdNext
UhcTowTurnHoldHook ENDP

END
```

### src/memberstep.cpp

```cpp
// The shared hook on the step of a group's member: see memberstep.h. The hooks: hooks/memberstep_hooks.asm.
#include "memberstep.h"

#include "generated/sites.h"
#include "patch.h"

extern "C" {
void UhcMemberStepHook();
void UhcMemberStepAheadHook();
}

namespace {

constexpr int kMost = 4;
uhc::MemberStep g_steps[kMost];
int g_count = 0;

}  // namespace

extern "C" void __stdcall UhcMemberStep(const char* group, char* unit, float* way, float* pace, const char* place) {
  for (int i = 0; i < g_count; ++i) {
    g_steps[i](group, unit, way, pace, place);
  }
}

namespace uhc {

bool AddMemberStep(const char* feature, MemberStep step) {
  if (g_count == kMost) {
    return false;
  }
  if (g_count == 0 &&
      (!VerifyAll(feature, {&sites::kTowTurnPace, &sites::kTowTurnAheadPace}) ||
       !WriteJmp(sites::kTowTurnPace.va, reinterpret_cast<const void*>(&UhcMemberStepHook), 6) ||
       !WriteJmp(sites::kTowTurnAheadPace.va, reinterpret_cast<const void*>(&UhcMemberStepAheadHook), 6))) {
    return false;
  }
  g_steps[g_count++] = step;
  return true;
}

}  // namespace uhc
```

### src/memberstep.h

```cpp
// The step of a member of a moving group, in FUN_004FA03B: at 0x4FA335, and at 0x6A9DC5 for a member ahead of its place.
// The game has chosen the way it goes and its pace; a key may change both. This is the simulation: decide from the
// state of the world alone, never from what is drawn.
#pragma once

namespace uhc {

// `way` is the unit vector it steps along (toward its place, or along the group's way when it is ahead of it), `pace` its
// speed in metres a second, `place` its entry in the group: the place is at +18h, +1Ch, +20h.
using MemberStep = void (*)(const char* group, char* unit, float* way, float* pace, const char* place);

// Writes both hooks the first time (after checking the stock bytes) and adds the key's step. They run in the order added.
bool AddMemberStep(const char* feature, MemberStep step);

}  // namespace uhc
```

### src/hooks/memberstep_hooks.asm

```asm
; The shared hooks on the step of a group's member (FUN_004FA03B): see memberstep.h. Each is entered through a jmp written
; over the stock code and leaves through an explicit jmp to a verified continuation.
.686
.model flat, c
option casemap :none

include common.inc

UhcMemberStep PROTO STDCALL grp:DWORD, unit:DWORD, way:DWORD, pace:DWORD, place:DWORD

.data
paceNext    dd 004FA33Bh    ; fld [esp+14h]
aheadNext   dd 006A9DCBh    ; fmul [edx+104h]

.code

; Replaces mov ebx,[0C66234h] (6 bytes) at 0x4FA335: ESI = the group, EBP = the member, [esp+14h] its pace,
; [esp+34h] its entry in the group (its place at +18h), [esp+38h] the unit vector it steps along. The x87 stack is empty; EAX, ECX, EDX and the flags are dead at 0x4FA33B.
UhcMemberStepHook PROC
    TRACE_ONCE "member step (0x4FA335)"
    lea eax, [esp+14h]
    lea ecx, [esp+38h]
    push dword ptr [esp+34h]            ; its place in the group
    push eax
    push ecx
    push ebp
    push esi
    call UhcMemberStep
    mov ebx, dword ptr ds:[0C66234h]    ; stolen
    jmp paceNext
UhcMemberStepHook ENDP

; Replaces mov edx,[ebx] / fld [esp+14h] (6 bytes) at 0x6A9DC5, the same for a member ahead of its slot, which
; steps along the group's way and not toward its place. EBX is kept by
; the call; EAX, ECX and the flags are dead at 0x6A9DCB.
UhcMemberStepAheadHook PROC
    lea eax, [esp+14h]
    lea ecx, [esp+38h]
    push dword ptr [esp+34h]            ; its place in the group
    push eax
    push ecx
    push ebp
    push esi
    call UhcMemberStep
    mov edx, dword ptr [ebx]            ; stolen
    fld dword ptr [esp+14h]             ; stolen
    jmp aheadNext
UhcMemberStepAheadHook ENDP

END
```

### src/features/towturn.h

```cpp
#pragma once

namespace uhc::towturn {

// How many metres ahead of the unit its team stands (towTurn's third value), 0 for a unit the key does not list.
float Reach(const char* unit);

}  // namespace uhc::towturn
```

### src/features/towbend.h

```cpp
#pragma once

#include "towstand.h"

namespace uhc::towbend {

// One unit in tow. Any key that bends a unit at the hitch keeps one of these per unit.
struct State {
  int last = -1;
  float heading = 0, yaw = 0, late = 0;  // the unit's turn so far, and as it was some 40 ms ago
  bool walk = false;                     // it is shown walking until the turn ends
  int still = 0;                         // ms since it last turned
  int anim = -1;                         // the walk last shown so
  float bend = 0;                        // how far the piece is behind the unit's turn, at the hitch
  float bendRate = 0;                    // and how fast it comes back, per ms
  bool rolls = false;                    // towBend: it rolls behind the hitch instead, from where that was
  bool hitched = true;                   // and only in tow: unhitched, it goes straight and stays so
  float x = 0, z = 0;
  Stand stand;                           // of a model whose turret alone turns to aim
};

// Once per world tick for a live unit in tow: bends it and keeps its team walking until the turn ends.
void Follow(State& state, int id, char* unit, const char* mgr, int now, const wchar_t* key);

// For a unit that is not in tow now.
void Rest(State& state);

// The unit was set elsewhere, with another heading: its piece is not bent by that (hitchBehind).
void Placed(int id, float heading);

// Takes back the walk that Follow has shown, for a unit that leaves the tow in the middle of a turn.
void TakeBack(State& state, const char* mgr);

// Whether the unit is in tow: in its tactic Limber, or in any if it has none of that name (a cart).
bool InTow(const char* unit, const char* mgr);

// Whether towBend bends this unit: another key that can leaves it to it.
bool Listed(const char* unit);

}  // namespace uhc::towbend
```

### src/features/towbend.cpp

```cpp
#include "towbend.h"

#include <Windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "../evenpace.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../worldref.h"
#include "../worldtick.h"

namespace {

constexpr float kTwoPi = 6.283185307f, kHalfPi = 1.570796327f;
constexpr std::uint8_t kIdle = 7, kChangesMode = 42;
constexpr std::uintptr_t kGame = 0x00C66234;

std::unordered_map<int, float> g_placed;  // units about to be set elsewhere, and the heading they will have

using UnitByIdFn = char*(__thiscall*)(char* world, std::int32_t id);
using ShowAnimFn = bool(__thiscall*)(char* unit, std::int32_t animation, std::int32_t variant, void* action);
using TacticAnimFn = std::int32_t(__thiscall*)(const char* unit);

const auto kUnitById = reinterpret_cast<UnitByIdFn>(uhc::sites::kUnitById.va);
const auto kShowAnim = reinterpret_cast<ShowAnimFn>(uhc::sites::kMoveStartShowAnim.va);
const auto kWalkAnim = reinterpret_cast<TacticAnimFn>(uhc::sites::kMoveStartWalkAnim.va);

template <class T>
T Field(const void* object, std::size_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(object) + offset);
}

// The unit's idle action, whose [78h] is the animation shown instead of its own while it is not -1.
char* IdleAction(const char* mgr) {
  char* action = Field<char*>(mgr, 0x24);
  return action != nullptr && Field<std::uint8_t>(action, 0x60) == kIdle ? action : nullptr;
}

// How far the piece bends at the hitch. The game keeps the direction the piece had ([visual+6Ch], a vector) and
// brings it 3 % nearer to the unit's at every update, so the angle goes by the frame rate. Here it goes by the
// world's clock, up to a right angle, or by the way the hitch has gone (towBend). Only the drawing reads it.
constexpr float kBendTime = 650.f;  // ms: a turn back on itself at 170 degrees a second bends it 90
constexpr float kStraightTime = 140.f, kStraightSpeed = .0045f;  // once it has turned: straight in half a second
constexpr float kNearer = .97f;
// A piece that rolls: its axle, this far behind the hitch, only goes where its wheels point, so the way the hitch
// goes turns it. The front wheels of a wagon do not turn further than this.
constexpr float kAxle = 1.7f, kMostRolling = 1.134f;  // metres; 65 degrees
constexpr float kJump = 1.5f;                         // metres in one tick: it was placed there, not driven
// Where it stops it comes round behind the team, no faster than the team turns, so that nobody ends beside their piece.
constexpr float kSettleTime = 220.f, kSettleSpeed = .0011f;  // ms; radians a ms, 63 degrees a second
constexpr float kStands = .0006f;                            // metres a ms: slower than this it begins to

void Bend(uhc::towbend::State& t, const char* unit, float heading, float turn, int ms, bool changing = false) {
  auto* visual = Field<char*>(unit, 0x60);
  if (!visual) return;
  auto* late = reinterpret_cast<float*>(visual + 0x6C);
  const float x = Field<float>(unit, 0x14), z = Field<float>(unit, 0x1C), dx = x-t.x, dz = z-t.z;
  t.x = x;
  t.z = z;
  if (ms < 0) {
    t.bend = late[0] == 0 && late[2] == 0 ? 0.f : std::remainder(heading-std::atan2(late[0], late[2]), kTwoPi);
  } else if (t.rolls && (!t.hitched || changing)) {
    const float back = std::min(std::abs(t.bend)*(1.f-std::exp(-float(ms)/kStraightTime)), kStraightSpeed*float(ms));
    t.bend -= std::copysign(back, t.bend);
  } else if (t.rolls) {
    t.bend += turn;
    const float piece = heading + t.stand.off - t.bend, way = std::hypot(dx, dz);
    if (way < kJump) t.bend -= (dx*std::cos(piece) - dz*std::sin(piece))/kAxle;
    const float stands = ms > 0 ? std::max(0.f, 1.f - way/(kStands*float(ms))) : 0.f;
    t.bendRate += (stands-t.bendRate)*(1.f-std::exp(-float(ms)/120.f));
    const float back = std::min(std::abs(t.bend)*(1.f-std::exp(-float(ms)/kSettleTime)), kSettleSpeed*float(ms));
    t.bend -= std::copysign(back*t.bendRate, t.bend);
  } else {
    // From one pace to the other over some 100 ms, so that the piece does not jerk as the turn ends.
    const float want = std::abs(turn) < .0005f*float(ms) ? 1.f/kStraightTime : 1.f/kBendTime;
    t.bendRate += (want-t.bendRate)*(1.f-std::exp(-float(ms)/60.f));
    t.bend += turn;
    const float back = std::min(std::abs(t.bend)*(1.f-std::exp(-t.bendRate*float(ms))), kStraightSpeed*float(ms));
    t.bend -= std::copysign(back, t.bend);
  }
  const float most = t.rolls ? kMostRolling : kHalfPi;
  t.bend = std::clamp(t.bend, -most, most);
  const float before = heading - t.bend/kNearer;
  late[0] = std::sin(before);
  late[1] = 0;
  late[2] = std::cos(before);
}

}  // namespace

namespace uhc::towbend {

// A unit that arrives before it has turned all the way is given its idle animation while the game goes on turning
// it, so its team glides round. They keep walking until the turn ends. The world's clock and the unit's heading
// decide it, for every player's units: the same on every machine.
void Follow(State& t, int id, char* unit, const char* mgr, int now, const wchar_t* key) {
  const float h = std::atan2(Field<float>(unit, 0x20), Field<float>(unit, 0x28));
  if (now == t.last) {
    if (t.rolls) Hold(t.stand, unit, nullptr);
    return Bend(t, unit, h, 0, 0);
  }
  const auto set = g_placed.find(id);
  const bool placed = set != g_placed.end() && std::abs(std::remainder(h-set->second, kTwoPi)) < kHalfPi;
  if (placed) {
    g_placed.erase(set);
    if (auto* visual = Field<char*>(unit, 0x60)) {
      *reinterpret_cast<float*>(visual + 0x6C) = std::sin(h);
      *reinterpret_cast<float*>(visual + 0x74) = std::cos(h);
    }
  }
  const bool next = !placed && t.last >= 0 && now > t.last && now-t.last <= 250;
  const float turn = next ? std::remainder(h-t.heading, kTwoPi) : 0.f;
  const int ms = next ? now-t.last : -1;
  const auto* action = Field<const char*>(mgr, 0x24);
  const bool changing = action && Field<std::uint8_t>(action, 0x60) == kChangesMode;
  float front = 0;
  if (t.rolls) {
    const bool moves = next && std::hypot(Field<float>(unit, 0x14)-t.x, Field<float>(unit, 0x1C)-t.z) > .0003f*float(ms);
    const Doing doing{t.hitched, changing, moves, turn, ms};
    front = Hold(t.stand, unit, &doing);
  }
  Bend(t, unit, h, turn+front, ms, changing);
  t.yaw += turn+front;  // the team's own turn
  t.late = next ? t.yaw - (t.yaw-t.late)*std::exp(-float(now-t.last)/40.f) : t.yaw;
  const bool turns = std::abs(turn+front) > .0003f*float(ms);  // 17 degrees a second
  t.still = turns || !next ? 0 : t.still+ms;
  t.heading = h;
  t.last = now;
  const auto* visual = Field<const char*>(unit, 0x60);
  const auto* model = visual ? Field<const char*>(visual, 0) : nullptr;
  auto* idle = IdleAction(mgr);
  if (!model || !idle || (t.stand.has && !t.hitched)) {  // an order has its own animation, and a turret turns alone
    t.walk = false;
    return;
  }
  auto& instead = *reinterpret_cast<int*>(idle + 0x78);
  if (t.walk) {
    if (t.still > 120) {  // the unit does not turn at every tick
      t.walk = false;
      if (instead == t.anim) instead = -1;  // and the game goes back to its own
    }
    return;
  }
  if (t.anim >= 0 && instead == t.anim) instead = -1;  // an order cut the last one short
  if (instead != -1 || std::abs(t.yaw-t.late) < .05f || !turns) return;  // 3 degrees
  const int walk = kWalkAnim(unit);
  if (Field<int>(model, 0x14) != walk && !kShowAnim(unit, walk, 0, nullptr)) return;
  *reinterpret_cast<float*>(unit + 0xB0) = 1.f;  // its pace: the game's own follows the unit's speed, now none
  instead = t.anim = walk;
  t.walk = true;
  static int told = 0;
  if (told < 12) {
    ++told;
    Log(L"%ls on unit %d at %d ms, walks until it has turned", key, id, now);
  }
}

void Placed(int id, float heading) { g_placed[id] = heading; }

void Rest(State& t) {
  t.last = -1;
  t.walk = false;
}

void TakeBack(State& t, const char* mgr) {
  if (t.anim < 0) return;
  if (auto* idle = IdleAction(mgr)) {
    if (Field<int>(idle, 0x78) == t.anim) *reinterpret_cast<int*>(idle + 0x78) = -1;
    t.anim = -1;
  }
}

// The number of the tactic name Limber, -1 if no tactics file has it. The names are read again in each game.
int LimberName() {
  static uhc::WorldRef previous;
  static int seen = -1, limber = -1;
  const auto* game = *reinterpret_cast<const char* const*>(kGame);
  const auto* world = game ? Field<const char*>(game, 0x13C) : nullptr;
  const auto* database = game ? Field<const char*>(game, 0x140) : nullptr;
  if (!world || !database) return -1;
  const int now = Field<int>(world, 0x108);
  if (world != previous || now < seen) {
    previous = world;
    limber = -1;
    const auto* names = Field<const wchar_t* const*>(database, 0x1FF0);
    for (int i = 0, count = Field<int>(database, 0x1FF4); names && i < count && limber < 0; ++i) {
      if (names[i] && _wcsicmp(names[i], L"Limber") == 0) limber = i;
    }
  }
  seen = now;
  return limber;
}

bool InTow(const char* unit, const char* mgr) {
  const auto* set = Field<const char*>(Field<const char*>(unit, 0x5C), 0x44);
  const auto* tactics = set ? Field<const char* const*>(set, 0x10) : nullptr;
  const int limber = LimberName(), now = Field<int>(mgr, 0xA8);
  bool any = false;
  for (int i = 0, count = tactics ? Field<int>(set, 0x14) : 0; i < count; ++i) {
    if (!tactics[i] || Field<int>(tactics[i], 8) != limber) continue;
    if (i == now) return true;
    any = true;
  }
  return !any;
}

}  // namespace uhc::towbend

namespace {

// Built once at startup, before the first tick.
std::vector<std::string> g_protos;
std::unordered_map<int, uhc::towbend::State> g_units;

bool Listed(const std::vector<std::string>& list, const char* name) {
  return std::any_of(list.begin(), list.end(), [name](const std::string& p) { return _stricmp(p.c_str(), name) == 0; });
}

bool Bends(const char* unit) {
  const auto* proto = unit ? Field<const char*>(unit, 0x5C) : nullptr;
  const auto* name = proto ? Field<const char*>(proto, 0x10) : nullptr;
  return name && Listed(g_protos, name);
}

void Tick(char* world, std::int32_t) {
  static uhc::WorldRef previous;
  static int scan = -1;
  const int now = Field<std::int32_t>(world, 0x108);
  const bool fresh = previous != world || now < scan;
  uhc::towbend::ClearStands(fresh);
  if (fresh) {
    g_units.clear();
    previous = world;
    scan = -1;
  }
  if (scan < 0 || now-scan >= 500) {
    scan = now;
    std::erase_if(g_units, [world](const auto& entry) { return !Bends(kUnitById(world, entry.first)); });
    const auto* units = Field<const char* const*>(world, 0x0C);
    const int count = std::min(Field<int>(world, 0x10), 0x40000);
    for (int i = 0; units && i < count; ++i) {
      if (Bends(units[i])) g_units[Field<int>(units[i], 0x10)].rolls = true;
    }
  }
  for (auto& [id, t] : g_units) {
    char* unit = kUnitById(world, id);
    const auto* mgr = Bends(unit) ? Field<const char*>(unit, 0x58) : nullptr;
    if (!mgr || Field<int>(unit, 0x6C) != -1) {
      uhc::towbend::Rest(t);
      continue;
    }
    if (Field<float>(unit, 0x64) <= 0) {  // it falls as bent as it was
      if (t.last >= 0) Bend(t, unit, std::atan2(Field<float>(unit, 0x20), Field<float>(unit, 0x28)), 0, 0);
      uhc::towbend::Hold(t.stand, unit, nullptr);
      continue;
    }
    static bool seen = false;
    if (!seen) {
      seen = true;
      uhc::Log(L"towBend: follows unit %d", id);
    }
    t.hitched = uhc::towbend::InTow(unit, mgr);
    uhc::towbend::Follow(t, id, unit, mgr, now, L"towBend:");
  }
}

}  // namespace

namespace uhc {

bool towbend::Listed(const char* unit) { return Bends(unit); }

Outcome ApplyTowBend(const Config& config) {
  const auto* entries = config.All("towBend");
  if (entries == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const auto& line : *entries) {
    if (line.empty() || std::any_of(line.begin(), line.end(), [](const std::string& name) { return name.empty(); })) {
      Log(L"towBend: expected <proto> [<proto> ...]");
      return Outcome::kFailed;
    }
    g_protos.insert(g_protos.end(), line.begin(), line.end());
  }
  if (!VerifyAll("towBend", {&sites::kUnitById, &sites::kMoveStartShowAnim, &sites::kMoveStartWalkAnim}) ||
      !towbend::PrepareStands() || !AddWorldTick(&Tick) || !AddEvenPace("towBend", &Bends)) {
    return Outcome::kFailed;
  }
  for (const auto& proto : g_protos) {
    Log(L"towBend: %hs", proto.c_str());
  }
  return Outcome::kApplied;
}

}  // namespace uhc
```

## transformChecks

Contract: [transformChecks](../porting-to-another-dll.md#transformchecks).

Sites: `BStringAppend` `0x443960` (16 B), `CostListCtor` `0x44717F` (9 B), `CostListDtor` `0x44C817` (11 B), `PlayerById` `0x44CB21` (30 B), `UnitById` `0x44CC6D` (58 B), `PlayerProtoEntry` `0x45311B` (8 B), `CurrentSelectionGroup` `0x453B28` (33 B), `NpButton` `0x462317` (13 B), `BStringFromId` `0x58EA52` (25 B), `ProtoByName` `0x5A2346` (32 B), `XformExecBody` `0x7D652D` (190 B), `XformPlaceTest` `0x7D65E3` (15 B), `XformRefuse` `0x7D6762` (9 B), `PayAffordCheck` `0x8D6BAE` (30 B), `PaySharedAffordCheck` `0x8D6C1B` (26 B).

### src/features/transformchecks.cpp

```cpp
// transformChecks [log]: transform buttons (uiTransformSelectedUnit) grey out with the reason when no selected unit
// can transform, and a transform respects the target's build limit.
//
// Stock: uiTransformSelectedUnit("Proto") (0x7E7193) sends a network command (type 17h) for the selection. Every
// machine runs its per-unit execute FUN_007D64F7 for each selected unit on its own: the player's copy of the target
// proto and its cost (0x480B1E); the unit alive and its owner the command's player; the world placement check PLACE
// (world vtable +14h, FUN_0050703D) with the target proto at the unit's position, which applies the target's
// PlacementFile rules (a distanceatmostfromtype from a kraal too) and its AllowedAge; the payment 0x8D946A (or the
// "not enough resources" message); the new unit, built, at the unit's place; the old unit removed. Nothing tests the
// target's BuildLimit, and a refused unit gives no sign: the button is always enabled, and a click that fails does
// nothing.
//
// The key:
// - in the simulation (hooks/transformchecks_hooks.asm, at 0x7D65E3 after PLACE succeeded): a target whose limit
//   (0x4C7B5F on the player's copy) the player's living units of that proto already reach is refused as PLACE
//   refuses it (0x7D6762), before the payment. The count walks the player's unit list [player+F8h] (count +FCh): the
//   same on every machine, and units transformed earlier in the same command count, since each is created at once;
// - in the command panel (the shared button hook, panelbuttons.h): a button whose command is
//   uiTransformSelectedUnit("Proto") (its click, or the record's command for a click commandResearch(ID, unit), the
//   form a command with an <associatedtech> takes) asks, for each of the local player's selected units, the checks
//   the command makes, in its order (PLACE with the same arguments, the build limit, the cost of that many units and
//   its affordability 0x8D6BAE / 0x8D6C1B). With no unit that passes, the button is disabled, its click and
//   shift-click emptied, and its rollover gets the reason in red: the failing placement rule's error string when PLACE
//   gives one, else "Other objects prevent you..." (25528) or the build limit (36198). When the cost is the only
//   reason (every refused unit passed PLACE and the limit), the button stays enabled with its click, and only the red
//   line "Not enough resources" (41543) is added: the click reaches the command, whose payment shows the stock
//   "can't pay" message and sound (0x8D271A, string 17064), as a Train button does (a commandResearch click is made the
//   transform command itself, so that a failed one does not use up the unit's one-shot command). With some that
//   pass, the rollover says how many. The answer is kept 250 ms per button (real time): the panel is interface only,
//   so nothing here reaches the game.
#include <windows.h>

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <map>
#include <string>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../panelbuttons.h"
#include "../patch.h"

extern "C" void UhcXformPlaceHook();

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +140h database, +3C0h the local player
constexpr DWORD kCacheMs = 250;
constexpr int kMaxLogLines = 200;

using PlayerByIdFn = char*(__thiscall*)(const char* world, std::int32_t id);
using UnitByIdFn = char*(__thiscall*)(const char* world, std::int32_t id);
using PlayerProtoFn = char*(__thiscall*)(const char* player, std::int32_t protoId);
using ProtoByNameFn = std::int32_t(__thiscall*)(const char* database, const char* name);
using BuildLimitFn = std::int32_t(__thiscall*)(const char* player, const char* proto);
using CostListFn = void(__thiscall*)(void* list);
using CostGetFn = bool(__thiscall*)(const char* player, std::int32_t protoId, void* cost, std::int32_t count);
using AffordFn = bool(__thiscall*)(const char* player, const void* cost);
using SelectionFn = const char*(__cdecl*)();
using AliveFn = bool(__thiscall*)(const char* unit);
using PlaceFn = bool(__thiscall*)(const char* world, std::int32_t protoId, std::int32_t playerId, const float* pos,
                                  const float* forward, const float* right, std::int32_t a5, std::int32_t flags,
                                  std::int32_t* reason, std::int32_t a8, std::int32_t a9, std::int32_t a10);
using BStringFromIdFn = void*(__thiscall*)(void* text, std::int32_t id);
using BStringFreeFn = void(__thiscall*)(void* text);
using AppendFn = void(__thiscall*)(void* text, const wchar_t* more, std::int32_t length, std::int32_t start);

const auto kPlayerById = reinterpret_cast<PlayerByIdFn>(0x0044CB21);
const auto kUnitById = reinterpret_cast<UnitByIdFn>(0x0044CC6D);
const auto kPlayerProto = reinterpret_cast<PlayerProtoFn>(0x0045311B);
const auto kProtoByName = reinterpret_cast<ProtoByNameFn>(0x005A2346);
const auto kBuildLimit = reinterpret_cast<BuildLimitFn>(0x004C7B5F);
const auto kCostCtor = reinterpret_cast<CostListFn>(0x0044717F);
const auto kCostDtor = reinterpret_cast<CostListFn>(0x0044C817);
const auto kCostGet = reinterpret_cast<CostGetFn>(0x00480B1E);
const auto kAfford = reinterpret_cast<AffordFn>(0x008D6BAE);
const auto kSharedAfford = reinterpret_cast<AffordFn>(0x008D6C1B);
const auto kSelection = reinterpret_cast<SelectionFn>(0x00453B28);
const auto kBStringFromId = reinterpret_cast<BStringFromIdFn>(0x0058EA52);
const auto kBStringFree = reinterpret_cast<BStringFreeFn>(0x004010CA);
const auto kAppend = reinterpret_cast<AppendFn>(0x00443960);

constexpr std::int32_t kStringObjects = 25528;      // "Other objects prevent you from placing this here."
constexpr std::int32_t kStringResources = 41543;    // "Not enough resources"
constexpr std::int32_t kStringBuildLimit = 36198;   // "You are at the build limit for the %s."
constexpr std::uint32_t kProtoDisplayName = 0x140;  // the proto's DisplayNameID (read in game)

bool g_log = false;
int g_logLines = 0;

template <typename T>
T Field(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

const char* Game() { return *reinterpret_cast<const char* const*>(kGameGlobal); }

bool Alive(const char* unit) {
  const auto alive = reinterpret_cast<AliveFn>(Field<const void* const*>(unit, 0)[0xA4 / 4]);
  return alive(unit);
}

void Note(const wchar_t* format, ...) {
  if (!g_log || g_logLines >= kMaxLogLines) {
    return;
  }
  ++g_logLines;
  wchar_t text[512];
  va_list args;
  va_start(args, format);
  _vsnwprintf_s(text, _TRUNCATE, format, args);
  va_end(args);
  uhc::Log(L"%ls", text);
}

// The player's living units of a proto ID: its unit list [player+F8h] (IDs, count +FCh).
std::int32_t CountLiving(const char* world, const char* player, std::int32_t protoId) {
  const auto* ids = Field<const std::int32_t*>(player, 0xF8);
  const std::int32_t count = Field<std::int32_t>(player, 0xFC);
  std::int32_t living = 0;
  for (std::int32_t i = 0; ids != nullptr && i < count; ++i) {
    const char* unit = kUnitById(world, ids[i]);
    const char* proto = unit == nullptr ? nullptr : Field<const char*>(unit, 0x5C);
    if (proto != nullptr && Field<std::int32_t>(proto, 8) == protoId && Alive(unit)) {
      ++living;
    }
  }
  return living;
}

// The limit left for the player's copy of a proto: -1 when it has none.
std::int32_t LimitLeft(const char* world, const char* player, const char* playerProto) {
  const std::int32_t limit = kBuildLimit(player, playerProto);
  if (limit < 0) {
    return -1;
  }
  const std::int32_t left = limit - CountLiving(world, player, Field<std::int32_t>(playerProto, 8));
  return left < 0 ? 0 : left;
}

std::wstring StringById(std::int32_t id) {
  struct BString {
    const wchar_t* text;
  } text{nullptr};
  kBStringFromId(&text, id);
  std::wstring copy = text.text == nullptr ? L"" : text.text;
  kBStringFree(&text);
  return copy;
}

// ---- The command panel --------------------------------------------------------------------------------------------

struct Verdict {
  std::int32_t total = 0;  // the local player's selected units
  std::int32_t pass = 0;   // those that would transform
  std::wstring reason;     // why the first refused one is refused
  bool costOnly = true;    // every refused unit passed PLACE and the limit, and only its cost failed
};

struct Cached {
  DWORD at = 0;
  std::string selection;  // the selection's player and IDs when it was asked
  Verdict verdict;
};
std::map<std::string, Cached> g_cache;  // by target name

std::string SelectionKey(const char* selection) {
  std::string key;
  if (selection == nullptr) {
    return key;
  }
  const std::int32_t count = Field<std::int32_t>(selection, 0x14);
  const auto* ids = Field<const std::int32_t*>(selection, 0x10);
  key.append(reinterpret_cast<const char*>(selection + 0x0C), 4);
  for (std::int32_t i = 0; ids != nullptr && i < count; ++i) {
    key.append(reinterpret_cast<const char*>(&ids[i]), 4);
  }
  return key;
}

Verdict Judge(const std::string& name) {
  Verdict verdict;
  const char* game = Game();
  const char* world = game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
  const char* db = game == nullptr ? nullptr : Field<const char*>(game, 0x140);
  const char* selection = kSelection();
  if (world == nullptr || db == nullptr || selection == nullptr) {
    return verdict;
  }
  const std::int32_t local = Field<std::int32_t>(game, 0x3C0);
  if (Field<std::int32_t>(selection, 0x0C) != local) {
    return verdict;
  }
  const char* player = kPlayerById(world, local);
  const std::int32_t protoId = kProtoByName(db, name.c_str());
  const char* playerProto = player == nullptr || protoId < 0 ? nullptr : kPlayerProto(player, protoId);
  if (playerProto == nullptr) {
    return verdict;
  }

  // The cost of one more unit: the units accepted so far pay first, as the command pays them in turn.
  const auto affordable = [&](std::int32_t units) {
    std::uint32_t cost[4] = {};
    kCostCtor(cost);
    bool ok = kCostGet(player, protoId, cost, units);
    if (ok) {
      ok = Field<std::uint8_t>(world, 0x6912) != 0 ? kSharedAfford(player, cost) : kAfford(player, cost);
    }
    kCostDtor(cost);
    return ok;
  };
  std::int32_t left = LimitLeft(world, player, playerProto);

  const std::int32_t count = Field<std::int32_t>(selection, 0x14);
  const auto* ids = Field<const std::int32_t*>(selection, 0x10);
  for (std::int32_t i = 0; ids != nullptr && i < count; ++i) {
    const char* unit = kUnitById(world, ids[i]);
    const char* owner = unit == nullptr ? nullptr : Field<const char*>(unit, 0x44);
    if (owner == nullptr || Field<std::int32_t>(owner, 0) != local || !Alive(unit)) {
      continue;
    }
    ++verdict.total;
    // The order of the command's own checks: PLACE, the build limit (the hook at 0x7D65E3), then the payment.
    std::int32_t reasonId = -1;
    std::int32_t placeReason = -1;
    const auto place = reinterpret_cast<PlaceFn>(Field<const void* const*>(world, 0)[0x14 / 4]);
    if (!place(world, protoId, local, reinterpret_cast<const float*>(unit + 0x14),
               reinterpret_cast<const float*>(unit + 0x20), reinterpret_cast<const float*>(unit + 0x38), 0, 2,
               &placeReason, 0, 0, 0)) {
      reasonId = placeReason > 0 ? placeReason : kStringObjects;
    } else if (left == 0) {
      reasonId = kStringBuildLimit;
    } else if (!affordable(verdict.pass + 1)) {
      reasonId = kStringResources;
    }
    if (reasonId >= 0 && reasonId != kStringResources) {
      verdict.costOnly = false;
    }
    if (reasonId < 0) {
      ++verdict.pass;
      if (left > 0) {
        --left;
      }
      continue;
    }
    if (verdict.reason.empty()) {
      verdict.reason = StringById(reasonId);
      if (reasonId == kStringBuildLimit) {
        wchar_t text[256];
        const std::wstring display = StringById(Field<std::int32_t>(playerProto, kProtoDisplayName));
        swprintf_s(text, verdict.reason.c_str(), display.c_str());
        verdict.reason = text;
      }
      if (verdict.reason.empty()) {
        verdict.reason = StringById(kStringObjects);
      }
    }
  }
  return verdict;
}

// "uiTransformSelectedUnit("Name")" -> Name; false for any other command.
bool TargetName(const std::string& command, std::string* name) {
  const char* click = command.c_str();
  static const char kPrefix[] = "uiTransformSelectedUnit(";
  if (_strnicmp(click, kPrefix, sizeof(kPrefix) - 1) != 0) {
    return false;
  }
  const char* open = std::strchr(click + sizeof(kPrefix) - 1, '"');
  const char* close = open == nullptr ? nullptr : std::strchr(open + 1, '"');
  if (close == nullptr || close == open + 1) {
    return false;
  }
  name->assign(open + 1, close);
  return true;
}

// The command a button runs: its click, or, for a command with an <associatedtech> (whose click is
// "commandResearch(<command ID>, <unit ID>)"), the <command> of its record in [db+2968h] (4Ch B each, count +296Ch;
// the record's first dword the wide text).
std::string ButtonCommand(const char* click) {
  static const char kPrefix[] = "commandResearch(";
  if (_strnicmp(click, kPrefix, sizeof(kPrefix) - 1) != 0) {
    return click;
  }
  const std::int32_t id = std::atoi(click + sizeof(kPrefix) - 1);
  const char* game = Game();
  const char* db = game == nullptr ? nullptr : Field<const char*>(game, 0x140);
  const char* records = db == nullptr ? nullptr : Field<const char*>(db, 0x2968);
  if (records == nullptr || id < 0 || id >= Field<std::int32_t>(db, 0x296C)) {
    return "";
  }
  const wchar_t* text = Field<const wchar_t*>(records + 0x4C * id, 0);
  std::string narrow;
  for (; text != nullptr && *text != 0 && narrow.size() < 256; ++text) {
    narrow.push_back(*text < 0x80 ? static_cast<char>(*text) : '?');
  }
  return narrow;
}

void TransformButton(const uhc::PanelButton& button) {
  std::string name;
  if (!TargetName(ButtonCommand(button.Click()), &name)) {
    return;
  }
  const DWORD now = GetTickCount();
  const std::string key = SelectionKey(kSelection());
  Cached& cached = g_cache[name];
  if (cached.at == 0 || now - cached.at >= kCacheMs || cached.selection != key) {
    Verdict fresh = Judge(name);
    if (fresh.pass != cached.verdict.pass || fresh.total != cached.verdict.total ||
        fresh.reason != cached.verdict.reason) {
      Note(L"transformChecks: button %hs: %d of %d selected unit(s) can transform%ls%ls", name.c_str(), fresh.pass,
           fresh.total, fresh.reason.empty() ? L"" : L"; ", fresh.reason.c_str());
    }
    cached.verdict = fresh;
    cached.at = now == 0 ? 1 : now;
    cached.selection = key;
  }
  const Verdict& verdict = cached.verdict;
  if (verdict.total == 0 || verdict.pass == verdict.total) {
    return;
  }
  std::wstring line;
  if (verdict.pass == 0 && verdict.costOnly) {
    // Only the cost stops them: the click goes through, and the command's own payment shows the stock "not enough
    // resources" message and sound (0x8D271A), as a Train button does. A click commandResearch(...) (a command with
    // an <associatedtech>) would run the command as a one-shot research of that unit, which removes the button from
    // it even when the transform then fails: it becomes the transform itself, the command it runs.
    if (_strnicmp(button.Click(), "commandResearch(", 16) == 0) {
      sprintf_s(button.Click(), 256, "uiTransformSelectedUnit(\"%s\")", name.c_str());
      sprintf_s(button.ShiftClick(), 256, "uiTransformSelectedUnit(\"%s\")", name.c_str());
    }
    line = L"\n<color=1, 0.35, 0.35>" + verdict.reason + L"</color>";
  } else if (verdict.pass == 0) {
    button.State() = 1;
    button.Click()[0] = 0;
    button.ShiftClick()[0] = 0;
    line = L"\n<color=1, 0.35, 0.35>" + verdict.reason + L"</color>";
  } else {
    wchar_t text[96];
    swprintf_s(text, L"\n<color=1, 0.8, 0.3>%d / %d: </color>", verdict.pass, verdict.total);
    line = text + verdict.reason;
  }
  kAppend(button.Rollover(), line.c_str(), -1, -1);
}

}  // namespace

extern "C" {

// From the hook at 0x7D65E3, after PLACE accepted the target at the unit's place: false refuses the transform as
// PLACE does. Simulation code: the same answer on every machine.
bool __stdcall UhcXformAllowed(const char* player, const char* playerProto, const char* unit) {
  const char* game = Game();
  const char* world = game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
  if (world == nullptr || player == nullptr || playerProto == nullptr) {
    return true;
  }
  const char* name = Field<const char*>(playerProto, 0x10);
  const std::int32_t unitId = unit == nullptr ? -1 : Field<std::int32_t>(unit, 0x10);
  if (LimitLeft(world, player, playerProto) != 0) {
    return true;
  }
  Note(L"transformChecks: unit %d of player %d refused: at the build limit of %hs (%d)", unitId,
       Field<std::int32_t>(player, 0), name == nullptr ? "?" : name, kBuildLimit(player, playerProto));
  return false;
}

}  // extern "C"

namespace uhc {

Outcome ApplyTransformChecks(const Config& config) {
  const Config::Args* args = config.First("transformChecks");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  bool log = false;
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      log = true;
    } else {
      Log(L"transformChecks: unknown argument %hs (expected: log); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  // The build limit 0x4C7B5F is only called, never written, and is not verified: sharedBuildLimit replaces its first
  // bytes with a jmp to its own entry, and a call through that hook gives the shared limit, which is the one to check.
  if (!VerifyAll("transformChecks",
                 {&sites::kXformExecBody, &sites::kXformPlaceTest, &sites::kXformRefuse, &sites::kCostListCtor,
                  &sites::kCostListDtor, &sites::kPlayerById, &sites::kUnitById, &sites::kPlayerProtoEntry,
                  &sites::kProtoByName, &sites::kPayAffordCheck,
                  &sites::kPaySharedAffordCheck, &sites::kCurrentSelectionGroup, &sites::kBStringFromId,
                  &sites::kBStringAppend})) {
    return Outcome::kFailed;
  }
  g_log = log;
  if (!WriteJmp(sites::kXformPlaceTest.va, reinterpret_cast<const void*>(&UhcXformPlaceHook), 8)) {
    return Outcome::kFailed;
  }
  if (!AddPanelButtonFilter(&TransformButton)) {
    Log(L"transformChecks: the command panel's buttons are taken; the build limit applies, the buttons stay as they "
        L"are");
  }
  Log(L"transformChecks: uiTransformSelectedUnit buttons grey out with the reason, and a transform respects the "
      L"target's build limit%ls (every player needs the same line)",
      log ? L", refusals logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/transformchecks_hooks.asm

```asm
; The hook of transformChecks in the transform command's per-unit execute FUN_007D64F7 (thiscall(cmd, unit),
; ret 4), which every machine runs inside the world update. Entered through a jmp written over the stock code, it
; leaves through an explicit jmp to a verified continuation.
.686
.model flat, c
option casemap :none

include common.inc

UhcXformAllowed PROTO STDCALL player:DWORD, playerProto:DWORD, unit:DWORD

.data
placeNext  dd 007D65EBh    ; cmp byte [esi+90h],0: the payment, then the new unit
placeFail  dd 007D6762h    ; the refusal: the cost list's destructor, AL = 0, ret 4

.code

; 0x7D65E3: test al,al / je 7D6762h (8 B), right after PLACE (world vtable +14h) returned in AL. ESI = the
; command, EBP = the unit, [esp+30h] the player, [esp+14h] the player's copy of the target proto. A refusal of
; PLACE goes to the refusal as in stock; an acceptance asks UhcXformAllowed (the build limit) and goes on to the
; payment only when it agrees. Every register but EAX is kept; EAX is not read before it is loaded again at
; either continuation (AL only fed the stolen test).
UhcXformPlaceHook PROC
    TRACE_ONCE "transformChecks placement result (0x7D65E3)"
    test al, al
    je refuse
    pushad
    push ebp                            ; the unit
    push dword ptr [esp+24h+14h]        ; the player's proto (pushad 20h + one push)
    push dword ptr [esp+28h+30h]        ; the player (pushad 20h + two pushes)
    call UhcXformAllowed
    mov dword ptr [esp+1Ch], eax        ; the EAX that popad restores
    popad
    test al, al
    je refuse
    jmp placeNext
refuse:
    jmp placeFail
UhcXformPlaceHook ENDP

END
```

### src/panelbuttons.cpp

```cpp
#include "panelbuttons.h"

#include <cstddef>

#include "generated/sites.h"
#include "log.h"
#include "patch.h"

extern "C" void UhcPanelButtonHook();

namespace {

constexpr std::size_t kMaxFilters = 8;
uhc::PanelButtonFilter g_filters[kMaxFilters] = {};
std::size_t g_count = 0;
uhc::PanelButtonLayout g_layout = nullptr;
bool g_installed = false;

bool Install() {
  if (!g_installed) {
    g_installed = uhc::VerifyAll("command panel buttons", {&uhc::sites::kNpButton}) &&
                  uhc::WriteJmp(uhc::sites::kNpButton.va, reinterpret_cast<const void*>(&UhcPanelButtonHook), 7);
  }
  return g_installed;
}

}  // namespace

// False: the button is left out.
extern "C" bool __stdcall UhcPanelButton(char* frame) {
  const uhc::PanelButton button{frame};
  for (std::size_t i = 0; i < g_count; ++i) {
    g_filters[i](button);
  }
  return g_layout == nullptr || g_layout(button);
}

namespace uhc {

bool AddPanelButtonFilter(PanelButtonFilter filter) {
  if (g_count == kMaxFilters) {
    Log(L"command panel buttons: no room for another filter");
    return false;
  }
  if (!Install()) {
    return false;
  }
  g_filters[g_count++] = filter;
  return true;
}

bool SetPanelButtonLayout(PanelButtonLayout layout) {
  if (g_layout != nullptr) {
    Log(L"command panel buttons: the layout already has an owner");
    return false;
  }
  if (!Install()) {
    return false;
  }
  g_layout = layout;
  return true;
}

}  // namespace uhc
```

### src/panelbuttons.h

```cpp
// One hook on each button the command panel lays out (FUN_0046188E at 0x462317, before the button's
// state and commands are applied), shared by every key that changes a button there (nativePreview,
// transformChecks) and by the one that places it (commandPages): a single jmp, whichever of those keys are
// on. Interface only: nothing here reaches the simulation.
#pragma once

#include <cstdint>

namespace uhc {

// The refresh's frame at 0x462317 (its ESP there). The fields a filter may read and write.
struct PanelButton {
  char* frame;

  // The panel's UI object: +308h the row, +1B4h the handles of the 6 x 6 cells.
  char* Ui() const { return *reinterpret_cast<char**>(frame + 0x14); }
  // The cell is chosen after the filters, from this column and [Ui()+308h]: the layout may write both.
  std::int32_t& Column() const { return *reinterpret_cast<std::int32_t*>(frame + 0x1C); }
  // 0 enabled, 1 disabled (grey), 2 red, 3.
  std::int32_t& State() const { return *reinterpret_cast<std::int32_t*>(frame + 0x24); }
  // The console commands of a click and of a shift-click (256-byte narrow buffers).
  char* Click() const { return frame + 0x1C0; }
  char* ShiftClick() const { return frame + 0x3C0; }
  // The text on the button (256-byte narrow buffer, the Buy buttons' price).
  char* Overlay() const { return frame + 0x2C0; }
  // The rollover, a BString (its first dword the wide text).
  void* Rollover() const { return frame + 0x18; }
  // Its picture, a texture ID; below 0 the button only takes up its cell.
  std::int32_t& Texture() const { return *reinterpret_cast<std::int32_t*>(frame + 0x3C); }
  // Its texture coordinates are its own (a sheet of pictures), not the whole picture.
  bool& PartOfTexture() const { return *reinterpret_cast<bool*>(frame + 0xE); }
  // The button's ID: a tech | 20000000h, a command | 30000000h, a proto.
  std::int32_t& Id() const { return *reinterpret_cast<std::int32_t*>(frame + 0x2C); }
  // The group (the entries' `page`) it belongs to, by its place among the unit's groups.
  std::int32_t Group() const { return *reinterpret_cast<const std::int32_t*>(frame + 0x40); }
  // Whether the button writes the name of its group ("Train") beside its row: the group's first one does.
  bool& NamesRow() const { return *reinterpret_cast<bool*>(frame + 0x45); }
  // Four columns, not six: the big buttons take the last two.
  bool BigButtons() const { return *reinterpret_cast<const bool*>(frame + 0xF); }
};

using PanelButtonFilter = void (*)(const PanelButton& button);

// Writes the jmp the first time (after checking the stock bytes) and adds the filter; filters run in the
// order they were added.
bool AddPanelButtonFilter(PanelButtonFilter filter);

// Says where a button goes: runs after every filter, may write its column and row, and returns false to leave
// the button out (the stock code goes on with the next entry). One owner, commandPages.
using PanelButtonLayout = bool (*)(const PanelButton& button);
bool SetPanelButtonLayout(PanelButtonLayout layout);

// Whether the grid shows its seventh column now (commandPages).
bool SeventhColumnShown();

}  // namespace uhc
```

### src/hooks/panelbuttons_hooks.asm

```asm
; The shared hook on each command panel button (panelbuttons.*), in the refresh FUN_0046188E. Entered
; through a jmp written over the stock code, it leaves through an explicit jmp to the verified
; continuation. Interface only: the filters change how a button looks and what a click on it sends.
.686
.model flat, c
option casemap :none

include common.inc

UhcPanelButton PROTO STDCALL frame:DWORD

.data
buttonNext dd 0046231Eh    ; jge 69700Dh: the grid is full
buttonSkip dd 0046268Ah    ; mov eax,[esp+68h]: the group's next entry

.code

; 0x462317: mov ebx,[esp+1Ch] / cmp ebx,6 (7 B, followed by the jge at 0x46231E), at the start of the
; layout of one button: [esp+24h] its state, [esp+1C0h] / [esp+3C0h] its click and shift-click
; commands, [esp+2C0h] its overlay text, [esp+18h] its rollover. The filters get the frame (ESP at the
; site); every register is kept, then the stock instructions run again and set the flags of the jge. When the layout
; leaves the button out, the loop goes on with the next entry at 0x46268A, as the stock code does with a button of
; another group (0x461E11, the same ESP): the column stays.
UhcPanelButtonHook PROC
    TRACE_ONCE "command panel button (0x462317)"
    pushad
    lea eax, [esp+20h]
    push eax
    call UhcPanelButton
    test al, al
    popad                       ; keeps the flags
    jz leaveOut
    mov ebx, dword ptr [esp+1Ch]
    cmp ebx, 6
    jmp buttonNext
leaveOut:
    jmp buttonSkip
UhcPanelButtonHook ENDP

END
```

## editorSearch

Contract: [editorSearch](../porting-to-another-dll.md#editorsearch).

Sites: `BStringFree` `0x4010CA` (31 B), `BStringFromId` `0x58EA52` (25 B), `EditorSetList` `0x5BECAA` (17 B), `EditorPaletteAddProto` `0x7F5371` (17 B), `EditorPaletteObjectsFill` `0x7F5C51` (10 B), `EditorTriggerListFill` `0x82481C` (74 B), `EditorTriggerListAdd` `0x8248A1` (57 B), `EditorTypeFillHead` `0x825757` (15 B), `EditorTypeListSet` `0x8258A0` (26 B), `EditorTriggerListClick` `0x825AE8` (16 B), `EditorTypeFillMode` `0x8264F0` (11 B), `EditorParamTechList` `0x8289C3` (23 B), `EditorParamProtoList` `0x828A13` (25 B), `EditorParamUnitTypeList` `0x828A3A` (25 B), `EditorParamPickText` `0x829E65` (36 B), `EditorProtoDisplayName` `0x8F7A89` (9 B), `EditorTriggerSetCurrent` `0x97B79B` (26 B), `EditorTriggerCurrent` `0x97B7C4` (30 B), `EditorForbidVtable` `0x9990CB` (6 B), `EditorFillAllowedUnits` `0x99912F` (11 B), `EditorForbidUnitAdd` `0x9991C7` (14 B), `EditorFillAllowedTechs` `0x999493` (10 B), `EditorForbidTechAdd` `0x999540` (12 B), `EditorForbidMode` `0x9996C6` (12 B), `EditorForbidRelayout` `0x9997C8` (19 B), `EditorForbidBind` `0x999B1F` (6 B), `EditorSetData` `0xAC19D9` (15 B), `EditorListSetData` `0xAC6CC0` (12 B), `EditorListAdd` `0xAC9228` (9 B), `EditorPaletteRefill` `0xACE8DF` (15 B), `EditorPaletteVtable` `0xACFBAA` (6 B), `EditorPaletteAdd` `0xAD0056` (11 B), `EditorPaletteRefresh` `0xAD01FD` (27 B), `EditorPaletteLayoutShow` `0xAD0262` (16 B), `EditorPaletteRefreshSlot` `0xB92788` (4 B).

### src/features/editorsearch.cpp

```cpp
// editorSearch: search fields in the scenario editor. A textField that the layout adds filters a stock list as
// the player types: the Objects palette (uieditorpalettes.xml, EditorProtoPalette, field EditorProtoPaletteSearch)
// the allowed list of the Forbidden Units/Techs dialog (uiforbiddenunitstechs.xml, field ForbiddenUnitsTechs_Search),
// and the trigger editor's Type list and its unit, unit type and tech parameter lists (uitriggereditor.xml, field
// trEdit-CondEffPanel-search in trEdit-CondEffPanel; there a list where nothing matches keeps all its entries, since
// one field serves them all), and the trigger editor's list of triggers (field trEdit-Trigger-search in trEditor;
// the trigger being edited always stays in it). The match is case-insensitive; every word of the text must appear in
// the text the list shows, or in a proto's internal or display name (techs: their internal name, which the list
// shows). An empty field is the stock list. A layout without the field is the stock dialog.
//
//   editorSearch [log]
//
// How: the fills of both lists add one entry per proto or tech through one call; that call is redirected
// (hooks/editorsearch_hooks.asm) and asks this file whether the entry matches. A typed character changes the text of
// the field's editBox and nothing else, so the text is read once a frame (the Direct3D Present observer: a string
// compare, nothing more unless the text changed) and a change, once the typing pauses for 250 ms, refills the
// list with the stock code: the palette's refresh slot (vtable +20h: it empties the entries, runs the fill
// FUN_007F501E and shows the buttons), and the dialog's fill of its display mode (FUN_0099912F units, FUN_00999493
// techs) followed by the list's layout, as the dialog's own refresh does. The trigger editor's lists are set from
// arrays (0x5BECAA, and 0xAC19D9 for the type list's entry data): those calls get filtered copies, and a change runs
// the panel's own fill FUN_00825757 again. The trigger list's fill FUN_0082481C adds each trigger of the current
// group through one call as well (0x8248C3) and gives each row the trigger's position in the group as its data, which
// is what a click reads (0x825AE8), never the row: a shorter list edits the trigger it shows. A change runs that fill
// again. The editor only: no simulation, nothing saved but the values picked, nothing sent.
#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cwctype>
#include <string>
#include <vector>

#include "../d3d9hooks.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../uigadgets.h"

extern "C" void UhcEditorPaletteAddHook();
extern "C" void UhcEditorForbidUnitHook();
extern "C" void UhcEditorForbidTechHook();
extern "C" void UhcEditorTriggerAddHook();
extern "C" void UhcEditorTypeFillHook();
extern "C" void UhcEditorParamListHook();

namespace uhc {
namespace {

constexpr std::uint32_t kPaletteVtable = 0x00B92768;
constexpr std::uint32_t kPaletteObjectsFill = 0x007F501E;  // [palette+17Ch] of EditorProtoPalette (0x7F5C51)
constexpr std::uint32_t kForbidVtable = 0x00B8D690;       // the Forbidden Units/Techs dialog (ctor 0x9990BE)

struct BString {
  wchar_t* text;
};

using RefreshFn = void(__fastcall*)(void* palette, void* edx);
using FillListFn = bool(__fastcall*)(void* dialog, void* edx, void* list);
using ListLayoutFn = void(__fastcall*)(void* list, void* edx);
using ListSelectFn = void(__fastcall*)(void* list, void* edx, std::int32_t index);

using BStringFromIdFn = BString*(__fastcall*)(BString* self, void* edx, std::int32_t id);
using BStringFreeFn = void(__fastcall*)(BString* self, void* edx);

const auto kListSelect = reinterpret_cast<ListSelectFn>(0x00AC8A43);

const auto kFillAllowedUnits = reinterpret_cast<FillListFn>(0x0099912F);
const auto kFillAllowedTechs = reinterpret_cast<FillListFn>(0x00999493);
const auto kBStringFromId = reinterpret_cast<BStringFromIdFn>(0x0058EA52);
const auto kBStringFree = reinterpret_cast<BStringFreeFn>(0x004010CA);

template <typename T>
T Read(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

// One search field and the list it filters.
struct Search {
  const char* what;       // for the log
  const char* fieldName;  // the textField the layout adds
  std::int32_t owner = 0;     // handle of the palette or the dialog, as the fill last saw it
  std::int32_t field = 0;     // handle of the field, 0 until found
  bool fieldMissing = false;  // looked for once for this owner and not there
  std::wstring raw;           // the field's text as last read
  std::vector<std::wstring> words;  // lower case: what the fills match
  std::vector<std::wstring> next;   // the words of the text typed, waiting for a pause in the typing
  bool pending = false;
  ULONGLONG changedAt = 0;
  int kept = 0, dropped = 0;  // the last fill
};

Search g_palette{"Objects palette", "EditorProtoPaletteSearch"};
Search g_forbid{"Forbidden Units/Techs", "ForbiddenUnitsTechs_Search"};
bool g_log = false;

std::vector<std::wstring> Words(const std::wstring& text) {
  std::vector<std::wstring> words;
  std::wstring word;
  for (wchar_t c : text) {
    if (std::iswspace(c)) {
      if (!word.empty()) {
        words.push_back(word);
        word.clear();
      }
    } else {
      word += static_cast<wchar_t>(std::towlower(c));
    }
  }
  if (!word.empty()) {
    words.push_back(word);
  }
  return words;
}

// Case-insensitive: `word` is lower case already.
template <typename Char>
bool Contains(const Char* text, const std::wstring& word) {
  if (text == nullptr) {
    return false;
  }
  for (const Char* start = text; *start != 0; ++start) {
    std::size_t i = 0;
    while (i < word.size() && start[i] != 0 &&
           static_cast<wchar_t>(std::towlower(static_cast<wchar_t>(static_cast<std::make_unsigned_t<Char>>(start[i])))) ==
               word[i]) {
      ++i;
    }
    if (i == word.size()) {
      return true;
    }
  }
  return false;
}

// A proto's display name ([proto+144h], the string ID FUN_008F7A89 reads), or empty.
std::wstring DisplayName(const char* proto) {
  const std::int32_t id = Read<std::int32_t>(proto, 0x144);
  if (id < 0) {
    return {};
  }
  BString text{nullptr};
  kBStringFromId(&text, nullptr, id);
  std::wstring name = text.text == nullptr ? L"" : text.text;
  kBStringFree(&text, nullptr);
  return name;
}

// Every word in one of the texts; a proto's display name is looked up only when a word is not found otherwise.
bool Matches(const std::vector<std::wstring>& words, const wchar_t* shown, const char* proto) {
  std::wstring display;
  bool displayRead = false;
  for (const std::wstring& word : words) {
    if (Contains(shown, word)) {
      continue;
    }
    if (proto != nullptr) {
      if (Contains(Read<const char*>(proto, 0x10), word)) {
        continue;
      }
      if (!displayRead) {
        display = DisplayName(proto);
        displayRead = true;
      }
      if (Contains(display.c_str(), word)) {
        continue;
      }
    }
    return false;
  }
  return true;
}

// The fill saw this owner: a new one (the editor or the dialog made again) starts with no field and no text.
void Seen(Search& search, std::int32_t owner) {
  if (owner != search.owner) {
    search.owner = owner;
    search.field = 0;
    search.fieldMissing = false;
    search.raw.clear();
    search.words.clear();
    search.next.clear();
    search.pending = false;
  }
}

void Count(Search& search, bool keep) { ++(keep ? search.kept : search.dropped); }

}  // namespace
}  // namespace uhc

// The Objects palette fill: one call per proto it would add.
extern "C" bool UhcEditorPaletteKeep(void* palette, const char* proto) {
  using namespace uhc;
  Seen(g_palette, ui::HandleOf(palette));
  const bool keep = g_palette.words.empty() || proto == nullptr || Matches(g_palette.words, nullptr, proto);
  Count(g_palette, keep);
  return keep;
}

// The allowed list fill of the Forbidden Units/Techs dialog: one call per proto (isTech 0, entry = the proto) or tech
// (isTech 1, entry = its index; its name is the shown text).
extern "C" bool UhcEditorForbidKeep(void* dialog, const uhc::BString* text, std::int32_t entry, std::int32_t isTech) {
  using namespace uhc;
  Seen(g_forbid, ui::HandleOf(dialog));
  const wchar_t* shown = text == nullptr ? nullptr : text->text;
  const char* proto = isTech != 0 ? nullptr : reinterpret_cast<const char*>(entry);
  const bool keep = g_forbid.words.empty() || Matches(g_forbid.words, shown, proto);
  Count(g_forbid, keep);
  return keep;
}

namespace uhc {
namespace {

// The trigger editor's lists: an array the game builds, {data, count, ...}, read by 0x5BECAA (BString entries) and
// 0xAC19D9 (int entry data).
struct GameArray {
  void* data;
  std::int32_t count;
  std::int32_t capacity;
};

using SetListFn = void(__fastcall*)(void* field, void* edx, const GameArray* names);
using SetDataFn = void(__fastcall*)(void* field, void* edx, const GameArray* data);
const auto kSetList = reinterpret_cast<SetListFn>(0x005BECAA);
const auto kSetData = reinterpret_cast<SetDataFn>(0x00AC19D9);

Search g_trigger{"trigger editor", "trEdit-CondEffPanel-search"};
std::uint32_t g_triggerVtable = 0;  // the editor object's, as its type fill saw it
Search g_triggers{"trigger list", "trEdit-Trigger-search"};
std::uint32_t g_triggersVtable = 0;  // the editor object's, as the trigger list fill saw it

// The indices of the names that hold every word; none when the text is empty or nothing matches, in which case the
// list keeps all its entries: one field serves the type list and the parameter lists, and a word meant for one of
// them must not empty the others.
std::vector<std::int32_t> Matching(const GameArray* names) {
  std::vector<std::int32_t> kept;
  if (g_trigger.words.empty() || names == nullptr || names->data == nullptr) {
    return kept;
  }
  const auto* entries = static_cast<wchar_t* const*>(names->data);
  for (std::int32_t i = 0; i < names->count; ++i) {
    if (Matches(g_trigger.words, entries[i], nullptr)) {
      kept.push_back(i);
    }
  }
  return kept;
}

}  // namespace
}  // namespace uhc

// The trigger list (FUN_0082481C, at 0x8248C3): one call per trigger of the current group, `pos` its position there
// (the data its row gets, what a click reads), `text` its name. The group's current trigger, [group+4] (0x97B7C4),
// always stays, so the list keeps showing the trigger the panels edit.
extern "C" bool UhcEditorTriggerKeep(void* editor, const char* group, std::int32_t pos, const uhc::BString* text) {
  using namespace uhc;
  Seen(g_triggers, ui::HandleOf(editor));
  g_triggersVtable = Read<std::uint32_t>(editor, 0);
  const bool keep = g_triggers.words.empty() || (group != nullptr && pos == Read<std::int32_t>(group, 4)) ||
                    Matches(g_triggers.words, text == nullptr ? nullptr : text->text, nullptr);
  Count(g_triggers, keep);
  return keep;
}

// The condition/effect type list (FUN_00825757, at 0x8258A0): the names and their entry data (the type's index), set
// together, filtered together.
extern "C" void UhcEditorTypeFill(void* editor, void* field, const uhc::GameArray* names,
                                  const uhc::GameArray* data) {
  using namespace uhc;
  Seen(g_trigger, ui::HandleOf(editor));
  g_triggerVtable = Read<std::uint32_t>(editor, 0);
  const std::vector<std::int32_t> kept =
      data != nullptr && names != nullptr && data->count == names->count ? Matching(names) : std::vector<std::int32_t>{};
  if (kept.empty()) {
    kSetList(field, nullptr, names);
    kSetData(field, nullptr, data);
    g_trigger.kept = names == nullptr ? 0 : names->count;
    g_trigger.dropped = 0;
    return;
  }
  std::vector<void*> keptNames;
  std::vector<std::int32_t> keptData;
  for (std::int32_t i : kept) {
    keptNames.push_back(static_cast<void* const*>(names->data)[i]);
    keptData.push_back(static_cast<const std::int32_t*>(data->data)[i]);
  }
  const auto n = static_cast<std::int32_t>(kept.size());
  const GameArray filteredNames{keptNames.data(), n, n};
  const GameArray filteredData{keptData.data(), n, n};
  kSetList(field, nullptr, &filteredNames);
  kSetData(field, nullptr, &filteredData);
  g_trigger.kept = n;
  g_trigger.dropped = names->count - n;
}

// A unit, unit type or tech parameter list (0x828A27, 0x828A4E, 0x8289D5): the array 0x5BECAA gets. The parameter
// takes the text of the entry picked (0x829E29, 0x829F2F), so a shorter list picks the same values. The entry of the
// parameter's current value stays in the list (its first value, [[def+8]], def = [param+13Ch], as 0x992D36(0) reads
// it), so the field keeps showing it.
extern "C" const uhc::GameArray* UhcEditorParamList(void* field, const uhc::GameArray* names, const char* param) {
  using namespace uhc;
  (void)field;
  static std::vector<void*> keptNames;
  static GameArray filtered{};
  std::vector<std::int32_t> kept = Matching(names);
  if (kept.empty()) {
    return names;
  }
  const char* def = param == nullptr ? nullptr : Read<const char*>(param, 0x13C);
  const wchar_t* value = nullptr;
  if (def != nullptr && Read<std::int32_t>(def, 0x0C) > 0 && Read<const wchar_t* const*>(def, 0x08) != nullptr) {
    value = Read<const wchar_t* const*>(def, 0x08)[0];
  }
  const auto* entries = static_cast<wchar_t* const*>(names->data);
  if (value != nullptr && value[0] != 0) {
    for (std::int32_t i = 0; i < names->count; ++i) {
      if (entries[i] != nullptr && _wcsicmp(entries[i], value) == 0) {
        if (std::find(kept.begin(), kept.end(), i) == kept.end()) {
          kept.insert(std::upper_bound(kept.begin(), kept.end(), i), i);
        }
        break;
      }
    }
  }
  keptNames.clear();
  for (std::int32_t i : kept) {
    keptNames.push_back(entries[i]);
  }
  filtered = GameArray{keptNames.data(), static_cast<std::int32_t>(keptNames.size()),
                       static_cast<std::int32_t>(keptNames.size())};
  if (g_log) {
    Log(L"editorSearch: trigger parameter list \"%ls\": %d of %d", g_trigger.raw.c_str(), filtered.count, names->count);
  }
  return &filtered;
}

namespace uhc {
namespace {

// Reads the field: a new text sets the words that wait for the next refill.
void ReadField(Search& search, void* owner) {
  void* field = ui::Gadget(search.field, ui::kTextField);
  if (field == nullptr) {
    if (search.fieldMissing) {
      return;
    }
    search.field = ui::FindChild(owner, search.fieldName);
    field = ui::Gadget(search.field, ui::kTextField);
    if (field == nullptr) {
      search.fieldMissing = true;
      if (g_log) {
        Log(L"editorSearch: the %hs has no textField %hs; its list stays stock", search.what, search.fieldName);
      }
      return;
    }
    if (g_log) {
      Log(L"editorSearch: %hs search field found", search.what);
    }
  }
  const wchar_t* text = ui::FieldText(field);
  if (search.raw == text) {
    return;
  }
  search.raw = text;
  search.next = Words(search.raw);
  search.pending = search.next != search.words;  // not when only spaces changed
  search.changedAt = GetTickCount64();
}

// A refill of the palette takes about 0.2 s (the stock fill of some 3,000 protos), so it waits for a pause of
// kSettleMs in the typing: a word typed at speed refills once.
constexpr ULONGLONG kSettleMs = 250;

// Reads the field; true when its words changed and the typing has paused since.
bool ReadyToRefill(Search& search, void* owner) {
  ReadField(search, owner);
  if (!search.pending || GetTickCount64() - search.changedAt < kSettleMs) {
    return false;
  }
  search.pending = false;
  search.words = search.next;
  return true;
}

double Ms(const LARGE_INTEGER& start) {
  LARGE_INTEGER now, frequency;
  QueryPerformanceCounter(&now);
  QueryPerformanceFrequency(&frequency);
  return 1000.0 * static_cast<double>(now.QuadPart - start.QuadPart) / static_cast<double>(frequency.QuadPart);
}

void LogFill(Search& search, const LARGE_INTEGER& start) {
  if (g_log) {
    Log(L"editorSearch: %hs \"%ls\": %d shown, %d hidden (%.1f ms)", search.what, search.raw.c_str(), search.kept,
        search.dropped, Ms(start));
  }
}

void PollPalette() {
  if (g_palette.owner == 0) {
    return;
  }
  void* palette = ui::Gadget(g_palette.owner, ui::kPalette);
  if (palette == nullptr) {
    Seen(g_palette, 0);  // the editor closed
    return;
  }
  if (!ReadyToRefill(g_palette, palette)) {
    return;
  }
  if (Read<std::uint32_t>(palette, 0) != kPaletteVtable || Read<std::uint32_t>(palette, 0x17C) != kPaletteObjectsFill) {
    return;
  }
  g_palette.kept = g_palette.dropped = 0;
  LARGE_INTEGER start;
  QueryPerformanceCounter(&start);
  // The palette's refresh slot (vtable +20h, FUN_00AD01FD, what "refreshonreal" runs when it is shown): it empties
  // the entries (0xAD0189), refills them (vtable +0F0h: the fill FUN_007F501E, through the redirected add), lays the
  // button list out and shows the buttons of the current category [+168h] (FUN_00ACF80E).
  const auto refresh = reinterpret_cast<RefreshFn>(Read<const std::uint32_t*>(palette, 0)[0x20 / 4]);
  refresh(palette, nullptr);
  LogFill(g_palette, start);
}

void PollForbid() {
  if (g_forbid.owner == 0) {
    return;
  }
  void* dialog = ui::Gadget(g_forbid.owner, ui::kAnyGadget);
  if (dialog == nullptr || Read<std::uint32_t>(dialog, 0) != kForbidVtable) {
    Seen(g_forbid, 0);
    return;
  }
  if (!ReadyToRefill(g_forbid, dialog)) {
    return;
  }
  void* list = ui::Gadget(Read<std::int32_t>(dialog, 0x144), ui::kList);
  if (list == nullptr) {
    return;
  }
  g_forbid.kept = g_forbid.dropped = 0;
  LARGE_INTEGER start;
  QueryPerformanceCounter(&start);
  // [dialog+160h]: the display mode the radio buttons set, 0 units, 1 techs (0x9996C6).
  (Read<std::int32_t>(dialog, 0x160) == 0 ? kFillAllowedUnits : kFillAllowedTechs)(dialog, nullptr, list);
  // Then what the dialog's refresh does after a fill (0x9997C8): the list's layout slot (vtable +100h), which shows
  // the new items, and the first item selected (0xAC8A43(0)).
  reinterpret_cast<ListLayoutFn>(Read<const std::uint32_t*>(list, 0)[0x100 / 4])(list, nullptr);
  kListSelect(list, nullptr, 0);
  LogFill(g_forbid, start);
}

using TypeFillFn = void(__fastcall*)(void* editor, void* edx);
const auto kTypeFill = reinterpret_cast<TypeFillFn>(0x00825757);

// The trigger editor: a new text runs its own fill of the condition/effect panel again (FUN_00825757, what the
// Triggers / Conditions / Effects buttons run after setting [editor+1C0h]): the type list through the hook above, then
// the list of the trigger's conditions or effects and the selected one's parameters (0x825D8F, or 0x824BDB and
// 0x824E04), whose unit, unit type and tech lists go through the parameter hook.
void PollTrigger() {
  if (g_trigger.owner == 0) {
    return;
  }
  void* editor = ui::Gadget(g_trigger.owner, ui::kAnyGadget);
  if (editor == nullptr || Read<std::uint32_t>(editor, 0) != g_triggerVtable) {
    Seen(g_trigger, 0);
    return;
  }
  if (!ReadyToRefill(g_trigger, editor)) {
    return;
  }
  const std::int32_t mode = Read<std::int32_t>(editor, 0x1C0);  // 1 conditions, 2 effects, 0 triggers
  if (mode != 1 && mode != 2) {
    return;
  }
  LARGE_INTEGER start;
  QueryPerformanceCounter(&start);
  kTypeFill(editor, nullptr);
  LogFill(g_trigger, start);
}

using TriggerListFillFn = void(__fastcall*)(void* editor, void* edx);
const auto kTriggerListFill = reinterpret_cast<TriggerListFillFn>(0x0082481C);

// The trigger list: a new text runs its fill FUN_0082481C again (what the group change, the panel fill and the
// editor's refresh 0x825CE8 run): the list emptied, each trigger of the group through the hook above, the current one
// selected, and its name, priority and Active / Loop / Run Immediately shown again, as they were. In any mode: the
// list shows beside the Triggers, Conditions and Effects panels alike.
void PollTriggerList() {
  if (g_triggers.owner == 0) {
    return;
  }
  void* editor = ui::Gadget(g_triggers.owner, ui::kAnyGadget);
  if (editor == nullptr || Read<std::uint32_t>(editor, 0) != g_triggersVtable) {
    Seen(g_triggers, 0);
    return;
  }
  if (!ReadyToRefill(g_triggers, editor)) {
    return;
  }
  g_triggers.kept = g_triggers.dropped = 0;
  LARGE_INTEGER start;
  QueryPerformanceCounter(&start);
  kTriggerListFill(editor, nullptr);
  LogFill(g_triggers, start);
}

// With `log`, the cost of the per-frame check while the editor's lists exist, every 5000 such frames (refills
// included).
int g_polls = 0;
double g_pollMs = 0;

void BeforePresent() {
  if (!g_log || (g_palette.owner == 0 && g_forbid.owner == 0 && g_trigger.owner == 0 && g_triggers.owner == 0)) {
    PollPalette();
    PollForbid();
    PollTrigger();
    PollTriggerList();
    return;
  }
  LARGE_INTEGER start;
  QueryPerformanceCounter(&start);
  PollPalette();
  PollForbid();
  PollTrigger();
  PollTriggerList();
  g_pollMs += Ms(start);
  if (++g_polls == 5000) {
    Log(L"editorSearch: the search fields' check took %.2f us a frame (5000 frames, refills included)",
        1000.0 * g_pollMs / g_polls);
    g_polls = 0;
    g_pollMs = 0;
  }
}

}  // namespace

Outcome ApplyEditorSearch(const Config& config) {
  const auto* args = config.First("editorSearch");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& word : *args) {
    if (_stricmp(word.c_str(), "log") == 0) {
      g_log = true;
    } else {
      Log(L"editorSearch: unknown argument \"%hs\" ignored (expected log)", word.c_str());
    }
  }
  if (!ui::VerifyUiGadgets("editorSearch") ||
      !VerifyAll("editorSearch",
                 {&sites::kEditorPaletteAddProto, &sites::kEditorPaletteAdd, &sites::kEditorPaletteObjectsFill,
                  &sites::kEditorPaletteVtable, &sites::kEditorPaletteRefreshSlot, &sites::kEditorPaletteRefresh, &sites::kEditorPaletteRefill,
                  &sites::kEditorPaletteLayoutShow,
                  &sites::kEditorForbidVtable, &sites::kEditorForbidBind, &sites::kEditorForbidMode, &sites::kEditorForbidRelayout,
                  &sites::kEditorForbidUnitAdd, &sites::kEditorForbidTechAdd, &sites::kEditorListAdd,
                  &sites::kEditorFillAllowedUnits, &sites::kEditorFillAllowedTechs, &sites::kEditorProtoDisplayName,
                  &sites::kBStringFromId, &sites::kBStringFree, &sites::kEditorTypeListSet,
                  &sites::kEditorTypeFillHead, &sites::kEditorTypeFillMode, &sites::kEditorParamTechList,
                  &sites::kEditorParamProtoList, &sites::kEditorParamUnitTypeList, &sites::kEditorSetList,
                  &sites::kEditorSetData, &sites::kEditorParamPickText, &sites::kEditorTriggerListFill,
                  &sites::kEditorTriggerListAdd, &sites::kEditorListSetData, &sites::kEditorTriggerListClick,
                  &sites::kEditorTriggerSetCurrent, &sites::kEditorTriggerCurrent})) {
    return Outcome::kFailed;
  }
  if (!AddD3D9Observer({nullptr, nullptr, &BeforePresent, nullptr}, "editorSearch")) {
    return Outcome::kFailed;
  }
  if (!WriteCall(0x007F537D, reinterpret_cast<const void*>(&UhcEditorPaletteAddHook)) ||
      !WriteCall(0x009991D0, reinterpret_cast<const void*>(&UhcEditorForbidUnitHook)) ||
      !WriteCall(0x00999547, reinterpret_cast<const void*>(&UhcEditorForbidTechHook)) ||
      !WriteJmp(0x008258A0, reinterpret_cast<const void*>(&UhcEditorTypeFillHook), 0x18) ||
      !WriteCall(0x008289D5, reinterpret_cast<const void*>(&UhcEditorParamListHook)) ||
      !WriteCall(0x00828A27, reinterpret_cast<const void*>(&UhcEditorParamListHook)) ||
      !WriteCall(0x00828A4E, reinterpret_cast<const void*>(&UhcEditorParamListHook)) ||
      !WriteCall(0x008248C3, reinterpret_cast<const void*>(&UhcEditorTriggerAddHook))) {
    return Outcome::kFailed;
  }
  Log(L"editorSearch: the Objects palette, the Forbidden Units/Techs dialog, the trigger editor and its trigger list "
      L"filter by their search fields (%hs, %hs, %hs, %hs)%ls",
      g_palette.fieldName, g_forbid.fieldName, g_trigger.fieldName, g_triggers.fieldName, g_log ? L"; log on" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/editorsearch_hooks.asm

```asm
; editorSearch (editorsearch.cpp): redirected calls of the scenario editor's list fills. Each asks the key
; whether the entry matches the search text and either goes on to the stock add (a jmp, so the stock routine returns
; to the fill as the original call did) or drops the entry with the add's own stack cleanup.
.686
.model flat, c
option casemap :none

include common.inc

UhcEditorPaletteKeep PROTO C pal:DWORD, unitProto:DWORD
UhcEditorForbidKeep PROTO C dlg:DWORD, entryText:DWORD, entry:DWORD, isTech:DWORD

UhcEditorTriggerKeep PROTO C editor:DWORD, trigGroup:DWORD, pos:DWORD, entryText:DWORD
UhcEditorTypeFill PROTO C editor:DWORD, typeField:DWORD, names:DWORD, entryData:DWORD
UhcEditorParamList PROTO C paramField:DWORD, names:DWORD, param:DWORD

.data
paletteAdd      dd 00AD0056h    ; the palette's add entry, thiscall(palette, entry*, categories*), ret 8
listAdd         dd 00AC9228h    ; the list's add item, thiscall(list, BString* text), ret 4
typeFillNext    dd 008258B8h    ; mov ecx,edi / call 8246E8h: after the type list's two sets
setList         dd 005BECAAh    ; a textField's dropdown names, thiscall(field, array*), ret 4

.code

; Replaces call 0AD0056h at 0x7F537D in the Objects palette fill FUN_007F501E. ECX = the palette, ESI = the
; player's proto of the entry, [esp+4] the entry, [esp+8] its category bits. After the call the fill reloads every
; register it reads (0x7F5382: mov ecx,[0C66234h]); EAX and EDX are not read.
UhcEditorPaletteAddHook PROC
    TRACE_ONCE "editorSearch: Objects palette entry (0x7F537D)"
    push ecx
    push esi
    push ecx
    call UhcEditorPaletteKeep
    add esp, 8
    pop ecx
    test al, al
    jz drop
    jmp dword ptr [paletteAdd]
drop:
    ret 8
UhcEditorPaletteAddHook ENDP

; Replaces call 0AC9228h at 0x9991D0 in the Forbidden Units/Techs dialog's allowed units fill FUN_0099912F.
; ECX = the allowed list, EBX = the dialog, ESI = the proto, [esp+4] the BString of the entry's text. After the call
; the fill frees that BString (0x9991D5) and reads no register the add sets.
UhcEditorForbidUnitHook PROC
    TRACE_ONCE "editorSearch: allowed units entry (0x9991D0)"
    push ecx
    push 0
    push esi
    push dword ptr [esp+10h]
    push ebx
    call UhcEditorForbidKeep
    add esp, 10h
    pop ecx
    test al, al
    jz drop
    jmp dword ptr [listAdd]
drop:
    ret 4
UhcEditorForbidUnitHook ENDP

; Replaces call 0AC9228h at 0x999547 in the allowed techs fill FUN_00999493. ECX = EBP = the allowed list, EDI = the
; dialog, ESI = the tech's index, [esp+4] the BString of its name. After the call: lea ecx,[esp+14h] / call free.
UhcEditorForbidTechHook PROC
    TRACE_ONCE "editorSearch: allowed techs entry (0x999547)"
    push ecx
    push 1
    push esi
    push dword ptr [esp+10h]
    push edi
    call UhcEditorForbidKeep
    add esp, 10h
    pop ecx
    test al, al
    jz drop
    jmp dword ptr [listAdd]
drop:
    ret 4
UhcEditorForbidTechHook ENDP

; Replaces call 0AC9228h at 0x8248C3 in the trigger list fill FUN_0082481C. ECX = ESI = trEdit-Trigger-list,
; EBP = the current group, EDI = the trigger's position in it, [esp+4] the BString of its name, [esp+1Ch] the editor
; (the fill keeps it at [esp+4] of its frame, under four pushes and the argument). The fill gives the row the add
; returns the position as its data (push eax / push edi / call 0AC6CC0h): a dropped entry returns -1, a row that
; call ignores. After that call the loop reads no register but EDI, EBP, EBX and ESI, which are kept.
UhcEditorTriggerAddHook PROC
    TRACE_ONCE "editorSearch: trigger list entry (0x8248C3)"
    push ecx
    push dword ptr [esp+8]
    push edi
    push ebp
    push dword ptr [esp+2Ch]
    call UhcEditorTriggerKeep
    add esp, 10h
    pop ecx
    test al, al
    jz drop
    jmp dword ptr [listAdd]
drop:
    or eax, -1
    ret 4
UhcEditorTriggerAddHook ENDP

; Replaces 0x8258A0..0x8258B7 in the trigger editor's type fill FUN_00825757: lea ecx,[esp+20h] / push ecx /
; mov ecx,ebx / call 5BECAAh (the names) and lea edx,[esp+2Ch] / push edx / mov ecx,ebx / call 0AC19D9h (each entry's
; type index). EBX = the "Type:" textField, EDI = the editor object, [esp+20h] and [esp+2Ch] the two arrays. Every
; register is kept; the continuation 0x8258B8 (mov ecx,edi) reads no flag. Nothing branches into the replaced bytes.
UhcEditorTypeFillHook PROC
    TRACE_ONCE "editorSearch: trigger type list (0x8258A0)"
    lea eax, [esp+20h]
    lea edx, [esp+2Ch]
    pushad
    push edx
    push eax
    push ebx
    push edi
    call UhcEditorTypeFill
    add esp, 10h
    popad
    jmp dword ptr [typeFillNext]
UhcEditorTypeFillHook ENDP

; Replaces call 5BECAAh at 0x8289D5 (tech), 0x828A27 (unit) and 0x828A4E (unit type) in the trigger parameter builder.
; ECX = the parameter's textField, ESI = the parameter (its definition at [esi+13Ch]), [esp+4] the array of names. The array to set comes back in EAX (the same one, or a
; filtered copy the key keeps); the stock setter then runs with the return address of the builder's call. After the
; call the builder jumps to 0x828B61 (or reads EDI, kept) and reads no register the setter sets.
UhcEditorParamListHook PROC
    TRACE_ONCE "editorSearch: trigger parameter list (0x828A27)"
    push ecx
    push esi
    push dword ptr [esp+0Ch]
    push ecx
    call UhcEditorParamList
    add esp, 0Ch
    pop ecx
    mov dword ptr [esp+4], eax
    jmp dword ptr [setList]
UhcEditorParamListHook ENDP

END
```

## editorAutosave

Contract: [editorAutosave](../porting-to-another-dll.md#editorautosave).

Sites: `BStringFree` `0x4010CA` (31 B), `BStringSet` `0x40196F` (36 B), `BStringFromWide` `0x401A12` (40 B), `EditorSaveDir` `0x517BAA` (6 B), `BStringFromId` `0x58EA52` (25 B), `EditorSaveThunk` `0x703ED3` (5 B), `EditorGate` `0x7D97AF` (20 B), `EditorSaveCall` `0x7D980E` (21 B), `EditorUndoManager` `0x7DA8B9` (20 B), `EditorSaveHead` `0x834583` (13 B), `EditorSaveSetsName` `0x8345D5` (46 B), `EditorMessageHide` `0x838CE8` (22 B), `EditorUndoCounts` `0x9BE4E2` (15 B), `EditorSaveSlot` `0xB886E8` (4 B), `EditorMessagePromptName` `0xC11254` (29 B).

### src/features/editorautosave.cpp

```cpp
// editorAutosave: the scenario editor saves the open scenario every few minutes to rotating files.
//
//   editorAutosave [minutes] [keep N] [log]
//
// Every `minutes` (default 5, 0.5 to 1440) of real time in the editor, the open scenario is saved as autosave-1,
// autosave-2, ... autosave-N (keep N, default 3, 1 to 20): the first missing one, else the one written longest ago,
// in the folder where the editor saves every scenario (Documents\My Games\<the game's folder>\Scenario).
//
// How (docs/engine-symbols.md, "Scenario editor save"): the save is the game's own, the one the console command
// saveScenario reaches through the game's vtable +0C0h (FUN_00834583, thiscall(game, dir [0xD6FDB4], BString* name,
// char flag)), called from the Direct3D Present observer (after a Present, on the main thread, between two frames).
// The command itself is not used: after the save it puts the name in the editor's recent scenarios list. The save
// makes the name the open scenario's ([game+958h], and the flag [game+95Ch]), so the next File > Save would write
// the autosave: both are put back right after. Overwriting a scenario leaves the old file as .bak; the autosave's
// .bak is deleted, so N autosaves are N files.
//
// When: the editor is open ([game+0B3Ah], the gate of the editor's console commands; 0 in a playtest) and no save is
// running ([game+0AB0h]). Nothing is saved while a mouse button is held (a drag, a brush stroke): it waits. Nothing
// is saved when nothing can have changed since the editor opened or the last autosave: the editor's undo list is the
// same (its manager [game+928h]: the undo count, the last undo entry, the redo count) and the game window got no
// keyboard or mouse input (GetLastInputInfo while it had the focus); then the next try is one interval later.
// The notice: "Autosaved: autosave-K" for 2 s in the editor's own message dialog, the one the save shows while it
// writes (the editor has no chat).
//
// Editor only: nothing runs outside it, nothing reaches a game.
#include <windows.h>
#include <shlobj.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <string>

#include "../d3d9hooks.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../uigadgets.h"

namespace uhc {
namespace {

struct BString {
  wchar_t* text;
};

using BStringFromWideFn = BString*(__thiscall*)(BString* self, const wchar_t* text);
using BStringFromIdFn = BString*(__thiscall*)(BString* self, std::int32_t id);
using BStringSetFn = void(__thiscall*)(BString* self, const BString* source);
using BStringFreeFn = void(__thiscall*)(BString* self);
const auto kBStringFromWide = reinterpret_cast<BStringFromWideFn>(0x00401A12);
const auto kBStringFromId = reinterpret_cast<BStringFromIdFn>(0x0058EA52);
const auto kBStringSet = reinterpret_cast<BStringSetFn>(0x0040196F);
const auto kBStringFree = reinterpret_cast<BStringFreeFn>(0x004010CA);

// The game's scenario save (vtable +0C0h, the thunk 0x703ED3 to FUN_00834583); ret 0Ch, true when written.
using SaveScenarioFn = bool(__thiscall*)(char* game, std::int32_t dir, BString* name, std::int32_t flag);
constexpr std::uint32_t kSaveThunk = 0x00703ED3;  // [0xB886E8], the slot +0C0h of the game's vtable 0xB88628
constexpr std::uint32_t kSaveDir = 0x00D6FDB4;  // what 0x517BAA returns: the directory the handler saves to

constexpr std::uint32_t kGameGlobal = 0x00C66234;
constexpr std::uint32_t kScenarioName = 0x958;   // game: the open scenario's name, a BString
constexpr std::uint32_t kScenarioFlag = 0x95C;   // game: a byte the save sets from its flag
constexpr std::uint32_t kSaving = 0xAB0;         // game: a save is running
constexpr std::uint32_t kEditorGate = 0xB3A;     // game: the editor is open (its commands test it)
constexpr std::uint32_t kUndoManager = 0x928;    // game: the editor's undo manager
constexpr std::int32_t kMyGamesFolderString = 42265;  // "My Games\<folder>": where the profile and Scenario live

// The notice: the editor's own message dialog, the one the save shows while it writes ("Saving '%s' ...",
// 0x83A2B8): its handle [editor+12Ch] (editor = [game+920h]), its text the child ingame-messagedialog3-prompt (set
// through the gadget's vtable +80h), shown and hidden as gadgetReal / gadgetUnreal do (0x838CE8 hides it so).
constexpr std::uint32_t kEditor = 0x920;
constexpr std::uint32_t kEditorMessageDialog = 0x12C;
constexpr char kMessagePrompt[] = "ingame-messagedialog3-prompt";
constexpr ULONGLONG kNoticeMs = 2000;

double g_minutes = 5;
int g_keep = 3;
bool g_log = false;

bool g_open = false;      // the editor was open at the last frame
bool g_busy = false;      // inside a save: the save draws a frame of its own
ULONGLONG g_due = 0;      // GetTickCount64 at which the next save is due
std::wstring g_folder;    // the Scenario folder, with a trailing backslash; empty until found

// The editor's undo list at the last autosave (or when the editor opened).
struct Snapshot {
  const void* undoManager = nullptr;
  std::int32_t undoCount = 0;
  const void* undoTop = nullptr;
  std::int32_t redoCount = 0;
  bool operator==(const Snapshot& o) const {
    return undoManager == o.undoManager && undoCount == o.undoCount && undoTop == o.undoTop &&
           redoCount == o.redoCount;
  }
};
Snapshot g_saved;
DWORD g_lastInput = 0;     // GetLastInputInfo's time as last seen
bool g_inputSince = false;  // keyboard or mouse input while the game had the focus, since the last autosave

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

char* Game() { return *reinterpret_cast<char* const*>(kGameGlobal); }

bool EditorOpen(const char* game) { return game != nullptr && Field<std::uint8_t>(game, kEditorGate) != 0; }

// The undo manager (0x9BE4E2): the undo entries {data [um+0], count [um+4]}, the redo entries {[um+0Ch], [um+10h]}.
Snapshot Take(const char* game) {
  Snapshot now;
  const char* um = Field<const char*>(game, kUndoManager);
  if (um != nullptr) {
    now.undoManager = um;
    now.undoCount = Field<std::int32_t>(um, 0x04);
    const void* const* undo = Field<const void* const*>(um, 0x00);
    if (undo != nullptr && now.undoCount > 0) {
      now.undoTop = undo[now.undoCount - 1];
    }
    now.redoCount = Field<std::int32_t>(um, 0x10);
  }
  return now;
}

// Notes input the game window got: the system's last input changed while a window of this process had the focus.
void WatchInput() {
  LASTINPUTINFO input{sizeof(input), 0};
  if (!GetLastInputInfo(&input) || input.dwTime == g_lastInput) {
    return;
  }
  g_lastInput = input.dwTime;
  DWORD pid = 0;
  const HWND foreground = GetForegroundWindow();
  if (foreground != nullptr && GetWindowThreadProcessId(foreground, &pid) != 0 && pid == GetCurrentProcessId()) {
    g_inputSince = true;
  }
}

// The Scenario folder: Documents\<string 42265>\Scenario\, where the editor writes its scenarios.
const std::wstring& Folder() {
  if (!g_folder.empty()) {
    return g_folder;
  }
  wchar_t documents[MAX_PATH];
  if (FAILED(SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT, documents))) {
    return g_folder;
  }
  BString games{nullptr};
  kBStringFromId(&games, kMyGamesFolderString);
  std::wstring sub = games.text == nullptr ? L"" : games.text;
  kBStringFree(&games);
  while (!sub.empty() && (sub.back() == L'\\' || sub.back() == L'/')) {
    sub.pop_back();
  }
  if (!sub.empty()) {
    g_folder = std::wstring(documents) + L"\\" + sub + L"\\Scenario\\";
  }
  return g_folder;
}

std::wstring SlotPath(int slot, const wchar_t* extension) {
  wchar_t name[40];
  swprintf_s(name, L"autosave-%d%ls", slot, extension);
  return Folder() + name;
}

// The slot to write: the first missing one, else the one written longest ago.
int NextSlot() {
  int oldest = 1;
  FILETIME oldestTime{0xFFFFFFFF, 0xFFFFFFFF};
  for (int slot = 1; slot <= g_keep; ++slot) {
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (!GetFileAttributesExW(SlotPath(slot, L".age3Yscn").c_str(), GetFileExInfoStandard, &data)) {
      return slot;
    }
    if (CompareFileTime(&data.ftLastWriteTime, &oldestTime) < 0) {
      oldestTime = data.ftLastWriteTime;
      oldest = slot;
    }
  }
  return oldest;
}

std::int32_t g_noticeDialog = 0;  // the message dialog shown by Notice, hidden at g_noticeEnd
ULONGLONG g_noticeEnd = 0;

// Shows `text` in the editor's message dialog for kNoticeMs.
void Notice(const char* game, const wchar_t* text) {
  const char* editor = Field<const char*>(game, kEditor);
  if (editor == nullptr) {
    return;
  }
  const std::int32_t dialog = Field<std::int32_t>(editor, kEditorMessageDialog);
  void* dialogGadget = ui::Gadget(dialog, ui::kAnyGadget);
  void* prompt = dialogGadget == nullptr ? nullptr : ui::Gadget(ui::FindChild(dialogGadget, kMessagePrompt), ui::kAnyGadget);
  if (prompt == nullptr) {
    return;
  }
  BString line{nullptr};
  kBStringFromWide(&line, text);
  using SetTextFn = void(__thiscall*)(void* gadget, const BString* text);
  reinterpret_cast<SetTextFn>((*reinterpret_cast<void* const* const*>(prompt))[0x80 / 4])(prompt, &line);
  kBStringFree(&line);
  ui::Show(dialog, true);
  g_noticeDialog = dialog;
  g_noticeEnd = GetTickCount64() + kNoticeMs;
}

void HideNotice() {
  if (g_noticeDialog != 0 && GetTickCount64() >= g_noticeEnd) {
    ui::Show(g_noticeDialog, false);  // nothing for a handle gone stale
    g_noticeDialog = 0;
  }
}

double Ms(const LARGE_INTEGER& start) {
  LARGE_INTEGER now, frequency;
  QueryPerformanceCounter(&now);
  QueryPerformanceFrequency(&frequency);
  return 1000.0 * static_cast<double>(now.QuadPart - start.QuadPart) / static_cast<double>(frequency.QuadPart);
}

void Save(char* game) {
  if (Folder().empty()) {
    Log(L"editorAutosave: no Scenario folder (string %d is empty); nothing saved", kMyGamesFolderString);
    return;
  }
  const int slot = NextSlot();
  BString* nameField = reinterpret_cast<BString*>(game + kScenarioName);
  const std::wstring name = nameField->text == nullptr ? L"" : nameField->text;
  const std::uint8_t flag = Field<std::uint8_t>(game, kScenarioFlag);

  wchar_t autosave[40];
  swprintf_s(autosave, L"autosave-%d", slot);
  BString target{nullptr};
  kBStringFromWide(&target, autosave);
  // The game object's own vtable +0C0h, which must be the stock thunk the verified slot holds.
  const auto save = reinterpret_cast<SaveScenarioFn>(Field<void* const*>(game, 0)[0xC0 / 4]);
  if (reinterpret_cast<std::uint32_t>(save) != kSaveThunk) {
    Log(L"editorAutosave: the game's save is not the stock one (0x%08X); nothing saved",
        reinterpret_cast<std::uint32_t>(save));
    kBStringFree(&target);
    return;
  }
  LARGE_INTEGER start;
  QueryPerformanceCounter(&start);
  g_busy = true;
  const bool ok = save(game, *reinterpret_cast<const std::int32_t*>(kSaveDir), &target, 1);
  g_busy = false;
  const double ms = Ms(start);
  kBStringFree(&target);

  // The open scenario keeps its name: File > Save writes the user's file, not the autosave.
  BString restored{nullptr};
  kBStringFromWide(&restored, name.c_str());
  kBStringSet(nameField, &restored);
  kBStringFree(&restored);
  *reinterpret_cast<std::uint8_t*>(game + kScenarioFlag) = flag;

  DeleteFileW(SlotPath(slot, L".bak").c_str());
  WIN32_FILE_ATTRIBUTE_DATA data{};
  const bool written =
      ok && GetFileAttributesExW(SlotPath(slot, L".age3Yscn").c_str(), GetFileExInfoStandard, &data) != 0;
  if (written) {
    wchar_t text[80];
    swprintf_s(text, L"Autosaved: %ls", autosave);
    Notice(game, text);
  }
  if (g_log || !written) {
    Log(L"editorAutosave: %ls %ls (%.0f ms%ls); the open scenario keeps its name \"%ls\"",
        written ? L"saved" : L"FAILED to save", autosave, ms,
        written ? (L", " + std::to_wstring(data.nFileSizeLow) + L" bytes").c_str() : L"", name.c_str());
  }
}

ULONGLONG IntervalMs() { return static_cast<ULONGLONG>(g_minutes * 60000.0); }

void AfterPresent(HRESULT) {
  if (g_busy) {
    return;  // the save's own frame
  }
  HideNotice();
  char* game = Game();
  if (!EditorOpen(game)) {
    if (g_open && g_log) {
      Log(L"editorAutosave: the editor closed");
    }
    g_open = false;
    return;
  }
  const ULONGLONG now = GetTickCount64();
  WatchInput();
  if (!g_open) {
    g_open = true;
    g_due = now + IntervalMs();  // the clock starts when the editor opens
    g_saved = Take(game);
    g_inputSince = false;
    if (g_log) {
      Log(L"editorAutosave: the editor is open; the first autosave in %.1f min", g_minutes);
    }
    return;
  }
  if (now < g_due) {
    return;
  }
  if (Field<std::uint8_t>(game, kSaving) != 0 ||
      ((GetAsyncKeyState(VK_LBUTTON) | GetAsyncKeyState(VK_RBUTTON) | GetAsyncKeyState(VK_MBUTTON)) & 0x8000) != 0) {
    return;  // a save of the game's own, or a mouse button held: tried again next frame
  }
  const Snapshot current = Take(game);
  g_due = now + IntervalMs();
  if (current == g_saved && !g_inputSince) {
    if (g_log) {
      Log(L"editorAutosave: nothing changed since the last autosave; skipped");
    }
    return;
  }
  Save(game);
  g_saved = Take(game);
  g_inputSince = false;
}

}  // namespace

Outcome ApplyEditorAutosave(const Config& config) {
  const auto* args = config.First("editorAutosave");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (std::size_t i = 0; i < args->size(); ++i) {
    const std::string& word = (*args)[i];
    char* end = nullptr;
    if (_stricmp(word.c_str(), "log") == 0) {
      g_log = true;
    } else if (_stricmp(word.c_str(), "keep") == 0 && i + 1 < args->size()) {
      const std::string& value = (*args)[++i];
      const long keep = std::strtol(value.c_str(), &end, 10);
      if (end == value.c_str() || *end != 0 || keep < 1 || keep > 20) {
        Log(L"editorAutosave: keep \"%hs\" ignored (1 to 20)", value.c_str());
      } else {
        g_keep = static_cast<int>(keep);
      }
    } else if (const double minutes = std::strtod(word.c_str(), &end); end != word.c_str() && *end == 0) {
      if (minutes < 0.5 || minutes > 1440) {
        Log(L"editorAutosave: %hs minutes ignored (0.5 to 1440)", word.c_str());
      } else {
        g_minutes = minutes;
      }
    } else {
      Log(L"editorAutosave: unknown argument \"%hs\" ignored (expected minutes, keep N, log)", word.c_str());
    }
  }
  if (!ui::VerifyUiGadgets("editorAutosave") || !ui::VerifyUiShow("editorAutosave") ||
      !VerifyAll("editorAutosave",
                 {&sites::kBStringFromWide, &sites::kBStringFromId, &sites::kBStringSet, &sites::kBStringFree,
                  &sites::kEditorGate, &sites::kEditorUndoManager, &sites::kEditorUndoCounts, &sites::kEditorSaveCall,
                  &sites::kEditorSaveSlot, &sites::kEditorSaveThunk, &sites::kEditorSaveHead,
                  &sites::kEditorSaveSetsName, &sites::kEditorSaveDir, &sites::kEditorMessageHide,
                  &sites::kEditorMessagePromptName})) {
    return Outcome::kFailed;
  }
  if (!AddD3D9Observer({nullptr, nullptr, nullptr, &AfterPresent}, "editorAutosave")) {
    return Outcome::kFailed;
  }
  Log(L"editorAutosave: every %.1f min in the editor, to autosave-1 ... autosave-%d%ls", g_minutes, g_keep,
      g_log ? L"; log on" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

## techGadgets

Contract: [techGadgets](../porting-to-another-dll.md#techgadgets).

Besides the core helpers, it needs: [`unittypes.h`](helpers.md#extra-abstract-unit-types), [`worldref.h`](helpers.md#which-match-it-is), [`worldtick.h`](helpers.md#world-tick).

Sites: `UiFindAnywhere` `0x433A2C` (14 B), `TechByName` `0x600BE1` (16 B), `TechActive` `0x94AF27` (51 B).

### src/features/techgadgets.cpp

```cpp
// techGadgets <tech> <gadgetAfter> [<gadgetBefore>] (repeatable), and techGadgets log: ties interface gadgets to a
// tech of the player the interface shows ([game+3C0h], the player {resource()} reads): once the tech is active
// (0x94AF27, thiscall([world+7Ch], player, tech)) gadgetAfter is shown and gadgetBefore hidden; before, the reverse.
// Nothing is written while there is no game; with the key off the layout's own defaults stay.
// - The tech state is read in the world update (worldtick.h), every 100 ms of game time, by tech ID (0x600BE1 on
//   the database [game+140h], again after each data load), and kept per rule with the world it belongs to.
// - The gadgets are set from Direct3D's Present (d3d9hooks.h), every frame: each is found by name in any panel
//   (0x433A2C, what gadgetReal / gadgetUnreal use), its handle kept until it goes stale (the handles carry a
//   generation, so a rebuilt interface resolves to no gadget and the name is looked up again, at most every 2 s
//   while missing). A gadget is shown or hidden (0x447F7B / 0x448F13) only when its flags [gadget+0A4h] say it is
//   in the other state, so an interface rebuilt while the game is paused, or a gadget the engine shows again, is
//   corrected on the next frame; with `log`, the latter is logged. Without the Present observer (another DLL took
//   the Direct3D import) the gadgets are set from the world update instead.
#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

#include "../d3d9hooks.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../uigadgets.h"
#include "../unittypes.h"
#include "../worldref.h"
#include "../worldtick.h"

namespace {

using TechByNameFn = std::int32_t(__thiscall*)(const char* database, const char* name);
using TechActiveFn = bool(__thiscall*)(const char* techStatus, std::int32_t playerId, std::int32_t techId);
const auto kTechByName = reinterpret_cast<TechByNameFn>(0x00600BE1);
const auto kTechActive = reinterpret_cast<TechActiveFn>(0x0094AF27);
constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +140h database, +3C0h the shown player
constexpr std::int32_t kTickMs = 100;
constexpr DWORD kRetryMs = 2000;
constexpr int kMaxLogLines = 300;

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

struct Slot {
  std::string name;  // empty: none
  std::int32_t handle = 0;
  DWORD lastLookup = 0;
  bool looked = false;
  bool missingLogged = false;
  int setTo = -1;  // what the key last set: 1 shown, 0 hidden, -1 nothing yet
};

struct Rule {
  std::string tech;
  std::int32_t techId = -1;
  int generation = -1;
  Slot after;
  Slot before;
  int active = -1;  // -1 unknown (no game yet), 0 before the tech, 1 after
};

std::vector<Rule> g_rules;
int g_generation = 0;
bool g_log = false;
int g_logLines = 0;
bool g_present = false;
uhc::WorldRef g_world;  // the world the rules' states belong to
std::int32_t g_player = -1;
std::int32_t g_elapsed = kTickMs;

void LogLine(const wchar_t* format, const char* a, const char* b = "") {
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    uhc::Log(format, a, b);
  }
}

const char* Game() { return *reinterpret_cast<const char* const*>(kGameGlobal); }

const char* CurrentWorld() {
  const char* game = Game();
  return game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
}

// Every game start and every load reads the data again: the states are read again in the next world update (a new
// game may get the old world's address).
void NewDatabase(char*) {
  ++g_generation;
  g_world = nullptr;
}

// The gadget's handle, looked up again when it went stale (at most every 2 s while missing); 0 if none.
std::int32_t Resolve(Slot& slot) {
  if (slot.name.empty()) {
    return 0;
  }
  if (slot.handle != 0 && uhc::ui::Gadget(slot.handle, uhc::ui::kAnyGadget) != nullptr) {
    return slot.handle;
  }
  const DWORD now = GetTickCount();
  if (slot.looked && slot.handle == 0 && now - slot.lastLookup < kRetryMs) {
    return 0;
  }
  slot.looked = true;
  slot.lastLookup = now;
  slot.handle = uhc::ui::FindAnywhere(slot.name.c_str());
  slot.setTo = -1;
  if (slot.handle == 0 && !slot.missingLogged) {
    slot.missingLogged = true;
    LogLine(L"techGadgets: no gadget named %hs yet (looked up again every 2 s)%hs", slot.name.c_str());
  } else if (slot.handle != 0) {
    slot.missingLogged = false;
    LogLine(L"techGadgets: gadget %hs found%hs", slot.name.c_str());
  }
  return slot.handle;
}

void Apply(Slot& slot, bool visible) {
  const std::int32_t handle = Resolve(slot);
  if (handle == 0) {
    return;
  }
  const int state = uhc::ui::ShownState(handle);
  const int want = visible ? 1 : 0;
  if (state == want) {
    slot.setTo = want;
    return;
  }
  if (slot.setTo == want) {
    LogLine(L"techGadgets: %hs was %hs by the game; set again", slot.name.c_str(), visible ? "hidden" : "shown");
  }
  uhc::ui::Show(handle, visible);
  slot.setTo = want;
}

// Sets every rule's gadgets from its last tech state, when that state belongs to the current world.
void ApplyAll() {
  const char* world = CurrentWorld();
  if (world == nullptr || world != g_world || uhc::ui::Manager() == nullptr) {
    return;
  }
  for (Rule& rule : g_rules) {
    if (rule.active < 0) {
      continue;
    }
    Apply(rule.after, rule.active == 1);
    Apply(rule.before, rule.active == 0);
  }
}

void BeforePresent() { ApplyAll(); }

// The world update: the tech states every 100 ms of game time, at once in a new world or for another player.
void Tick(char* world, std::int32_t deltaMs) {
  const char* game = Game();
  if (game == nullptr || world == nullptr) {
    return;
  }
  const std::int32_t player = Field<std::int32_t>(game, 0x3C0);
  const bool fresh = world != g_world || player != g_player;
  g_elapsed += deltaMs;
  if (!fresh && g_elapsed < kTickMs) {
    return;
  }
  g_elapsed = 0;
  if (fresh) {
    static bool reached = false;
    if (!reached) {
      reached = true;
      uhc::Log(L"techGadgets: first tech check (player %d)", player);
    }
    for (Rule& rule : g_rules) {
      rule.active = -1;
    }
    g_world = world;
    g_player = player;
  }
  const char* database = Field<const char*>(game, 0x140);
  const char* techStatus = Field<const char*>(world, 0x7C);
  if (database == nullptr || techStatus == nullptr || player < 0) {
    return;
  }
  for (Rule& rule : g_rules) {
    if (rule.generation != g_generation) {
      rule.generation = g_generation;
      rule.techId = kTechByName(database, rule.tech.c_str());
      if (rule.techId < 0) {
        uhc::Log(L"techGadgets: no tech named %hs; its gadgets are left as they are", rule.tech.c_str());
      }
    }
    if (rule.techId < 0) {
      continue;
    }
    const int active = kTechActive(techStatus, player, rule.techId) ? 1 : 0;
    if (active != rule.active) {
      if (g_log && g_logLines < kMaxLogLines) {
        ++g_logLines;
        uhc::Log(L"techGadgets: player %d, %hs %hs: %hs shown%hs%hs", player, rule.tech.c_str(),
                 active ? "active" : "not active", active ? rule.after.name.c_str() : rule.before.name.c_str(),
                 (active ? rule.before.name : rule.after.name).empty() ? "" : ", hidden: ",
                 active ? rule.before.name.c_str() : rule.after.name.c_str());
      }
      rule.active = active;
    }
  }
  if (!g_present) {
    ApplyAll();
  }
}

}  // namespace

namespace uhc {

Outcome ApplyTechGadgets(const Config& config) {
  const auto* lines = config.All("techGadgets");
  if (lines == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const Config::Args& args : *lines) {
    if (args.size() == 1 && _stricmp(args[0].c_str(), "log") == 0) {
      g_log = true;
      continue;
    }
    if (args.size() < 2 || args.size() > 3) {
      Log(L"techGadgets: a line needs <tech> <gadget shown after it> [<gadget shown before it>] (or log); "
          L"line with %u argument(s) ignored",
          static_cast<unsigned>(args.size()));
      continue;
    }
    Rule rule;
    rule.tech = args[0];
    rule.after.name = args[1];
    if (args.size() == 3) {
      rule.before.name = args[2];
    }
    g_rules.push_back(rule);
  }
  if (g_rules.empty()) {
    Log(L"techGadgets: no rule; not applied");
    return Outcome::kFailed;
  }
  if (!ui::VerifyUiGadgets("techGadgets") || !ui::VerifyUiShow("techGadgets") ||
      !VerifyAll("techGadgets", {&sites::kUiFindAnywhere, &sites::kTechActive, &sites::kTechByName})) {
    return Outcome::kFailed;
  }
  if (!OnDatabaseLoad(&NewDatabase) || !AddWorldTick(&Tick)) {
    return Outcome::kFailed;
  }
  g_present = AddD3D9Observer({nullptr, nullptr, &BeforePresent, nullptr}, "techGadgets");
  if (!g_present) {
    Log(L"techGadgets: no Present observer; the gadgets are set from the world update (not while paused)");
  }
  for (const Rule& rule : g_rules) {
    Log(L"techGadgets: with %hs active for the shown player: %hs shown%hs%hs", rule.tech.c_str(),
        rule.after.name.c_str(), rule.before.name.empty() ? "" : ", before it: ", rule.before.name.c_str());
  }
  Log(L"techGadgets: %u rule(s)%ls (interface only)", static_cast<unsigned>(g_rules.size()),
      g_log ? L", changes logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

## incomeRates

Contract: [incomeRates](../porting-to-another-dll.md#incomerates).

Besides the core helpers, it needs: [`datarefs.h`](helpers.md#data-refs), [`unittypes.h`](helpers.md#extra-abstract-unit-types), [`worldref.h`](helpers.md#which-match-it-is), [`worldtick.h`](helpers.md#world-tick).

Sites: `BStringAssign` `0x443BB8` (15 B), `ResourceByName` `0x44709C` (16 B), `PlayerIsAllyOrSelf` `0x4707EC` (25 B), `PlayerAddResource` `0x49A98A` (16 B), `IncomeAutoGatherCall` `0x4C3796` (7 B), `IncomeTrickleCall` `0x4E0CF8` (6 B), `GatherTickAddResource` `0x4ED1E1` (18 B).

### src/features/incomerates.cpp

```cpp
// incomeRates [<seconds>] [perMinute] [log]: the income rate of each resource, for the interface, as the
// formatText refs {uhcIncome(<resource>)}: what the player's gatherers, its units' AutoGather and its trickles
// brought in over the last <seconds> of game time (default 20, 1 to 60), per second with one decimal ("2.4"), or
// with perMinute per minute, whole ("144"). Gross income: costs, upkeep (a negative trickle), tributes, trades, shipments and treasures are
// not in it.
// - Counted at the single add 0x49A98A (hooks/incomerates_hooks.asm): its head reads the return address, and only
//   the global trickle (0x4E0CFE), unit AutoGather (0x4C379D) and the gather tick (0x4ED1F3) are counted, with a
//   positive amount (handicap included, as the add gets it). The keys that pay from the DLL through the same add
//   count their payments with CountIncome (income.h).
// - Kept per player and resource in buckets of one second of game time (the world update, worldtick.h); a new
//   world clears them, so after a load the rate builds up again over <seconds>.
// - The ref reads its argument as {resource()} does: a resource name (0x44709C), for the player the interface
//   shows ([game+3C0h]). With shared resources ([world+6912h]) {resource()} shows the team's total, so the rate is
//   the team's: every player the shown one counts as itself or an ally (0x4707EC).
#include <windows.h>

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cwchar>
#include <map>
#include <string>

#include "../datarefs.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../income.h"
#include "../log.h"
#include "../patch.h"
#include "../unittypes.h"
#include "../worldref.h"
#include "../worldtick.h"

extern "C" {
void UhcIncomeAddHook();
// Every add that passes the hook (the asm increments it), for `log`'s cost line.
std::uint32_t g_uhcIncomeAdds = 0;
}

namespace {

struct BString {
  wchar_t* text;
};

using ResourceByNameFn = std::int32_t(__thiscall*)(const char* database, const char* name);
using PlayerByIdFn = char*(__thiscall*)(const char* world, std::int32_t id);
using AllyOrSelfFn = bool(__thiscall*)(const char* player, std::int32_t id);
using BStringAssignFn = void(__thiscall*)(wchar_t** self, const BString* source, std::int32_t, std::int32_t);
const auto kResourceByName = reinterpret_cast<ResourceByNameFn>(0x0044709C);
const auto kPlayerById = reinterpret_cast<PlayerByIdFn>(0x0044CB21);
const auto kAllyOrSelf = reinterpret_cast<AllyOrSelfFn>(0x004707EC);
const auto kBStringAssign = reinterpret_cast<BStringAssignFn>(0x00443BB8);
using StockpileFn = float(__thiscall*)(const char* stockpiles, std::int32_t resource);
const auto kStockpile = reinterpret_cast<StockpileFn>(0x0044EFFF);  // [player+230h], the stockpile list
constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +140h database, +3C0h the shown player
constexpr std::uint32_t kRefArgument = 0x00C6DF7C;  // the BString* of {name(arg)} during a ref's call

constexpr int kPlayers = 16;
constexpr int kResources = 16;
constexpr int kMaxWindow = 60;
constexpr int kBuckets = kMaxWindow + 1;
constexpr std::int32_t kBucketMs = 1000;
constexpr int kMaxLogLines = 200;

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

bool g_on = false;
bool g_perSecond = true;
bool g_log = false;
int g_logLines = 0;
int g_window = 20;

// g_amount[b][player][resource]: what came in during bucket b. g_current is being filled (g_currentMs of it
// elapsed); g_full counts the complete buckets behind it, up to g_window.
float g_amount[kBuckets][kPlayers][kResources] = {};
int g_current = 0;
std::int32_t g_currentMs = 0;
int g_full = 0;
uhc::WorldRef g_world;
std::int32_t g_logMs = 0;

int g_generation = 0;
int g_namesGeneration = -1;
std::map<std::wstring, std::int32_t> g_names;  // lowercase resource name -> index, -1 if unknown

const char* Game() { return *reinterpret_cast<const char* const*>(kGameGlobal); }

void Clear() {
  for (auto& bucket : g_amount) {
    for (auto& player : bucket) {
      for (float& amount : player) {
        amount = 0.0f;
      }
    }
  }
  g_current = 0;
  g_currentMs = 0;
  g_full = 0;
}

// Every game start and every load reads the data again: a new game may get the old world's address, so the
// buckets are emptied here too.
void NewDatabase(char*) {
  ++g_generation;
  Clear();
  g_world = nullptr;
}

// The player's income of a resource per second over the window.
float Rate(int player, int resource) {
  const float seconds = static_cast<float>(g_full) + static_cast<float>(g_currentMs) / kBucketMs;
  if (seconds < 0.5f) {
    return 0.0f;
  }
  float sum = 0.0f;
  for (int i = 0; i <= g_full; ++i) {
    sum += g_amount[(g_current - i + kBuckets) % kBuckets][player][resource];
  }
  return sum / seconds;
}

// With `log`: the shown player's income since the last log line, by source, and its stockpiles then.
enum Source { kGather, kAutoGather, kTrickle, kDll, kSources };
float g_source[kSources][kResources] = {};
float g_stock[kResources] = {};
bool g_haveStock = false;
constexpr int kLoggedResources = 6;  // gold, wood, food, fame, skill points, XP

void Count(std::int32_t player, std::int32_t resource, float amount, Source source) {
  if (player >= 0 && player < kPlayers && resource >= 0 && resource < kResources && amount > 0.0f) {
    g_amount[g_current][player][resource] += amount;
    if (g_log) {
      const char* game = Game();
      if (game != nullptr && Field<std::int32_t>(game, 0x3C0) == player) {
        g_source[source][resource] += amount;
      }
    }
  }
}

// With `log`: what the counting cost since the last line (the time inside UhcIncomeCount, by the performance counter).
std::uint32_t g_counted = 0;
std::int64_t g_countTicks = 0;
std::uint32_t g_addsBefore = 0;

void LogCost() {
  if (g_logLines >= kMaxLogLines) {
    return;
  }
  LARGE_INTEGER frequency;
  QueryPerformanceFrequency(&frequency);
  ++g_logLines;
  uhc::Log(L"incomeRates: last 60 s of game time: %u adds through the hook, %u counted, %.0f us inside the count",
           g_uhcIncomeAdds - g_addsBefore, g_counted, 1e6 * static_cast<double>(g_countTicks) / frequency.QuadPart);
  g_addsBefore = g_uhcIncomeAdds;
  g_counted = 0;
  g_countTicks = 0;
}

// Every 60 s of game time: per resource, what was counted by source, the stockpile's change, and the rate shown.
void LogPeriod(const char* world) {
  const char* game = Game();
  const std::int32_t shown = game == nullptr ? -1 : Field<std::int32_t>(game, 0x3C0);
  const char* player = shown < 0 ? nullptr : kPlayerById(world, shown);
  if (player == nullptr || shown >= kPlayers) {
    return;
  }
  for (int r = 0; r < kLoggedResources && g_logLines < kMaxLogLines; ++r) {
    const float stock = kStockpile(player + 0x230, r);
    const float counted = g_source[kGather][r] + g_source[kAutoGather][r] + g_source[kTrickle][r] + g_source[kDll][r];
    if (g_haveStock && (counted > 0.0f || stock != g_stock[r])) {
      ++g_logLines;
      uhc::Log(L"incomeRates: player %d, resource %d, last 60 s: counted %.1f (gather %.1f, AutoGather %.1f, "
               L"trickle %.1f, DLL %.1f), stockpile %+.1f (%.1f -> %.1f); rate %.2f/s, %.1f/min",
               shown, r, counted, g_source[kGather][r], g_source[kAutoGather][r], g_source[kTrickle][r],
               g_source[kDll][r], stock - g_stock[r], g_stock[r], stock, static_cast<double>(Rate(shown, r)),
               60.0 * Rate(shown, r));
    }
    g_stock[r] = stock;
  }
  g_haveStock = true;
  for (auto& source : g_source) {
    for (float& amount : source) {
      amount = 0.0f;
    }
  }
}

void Tick(char* world, std::int32_t deltaMs) {
  if (world != g_world) {
    Clear();
    g_world = world;
    g_logMs = 0;
    g_haveStock = false;
  }
  g_currentMs += deltaMs;
  while (g_currentMs >= kBucketMs) {
    g_currentMs -= kBucketMs;
    g_current = (g_current + 1) % kBuckets;
    for (auto& player : g_amount[g_current]) {
      for (float& amount : player) {
        amount = 0.0f;
      }
    }
    if (g_full < g_window) {
      ++g_full;
    }
  }
  if (!g_log || g_logLines >= kMaxLogLines) {
    return;
  }
  // Logged on a bucket boundary, so with a 60 s window the rate shown covers the same 60 s as the counts.
  g_logMs += deltaMs;
  if (g_logMs >= 60000 && g_currentMs < deltaMs) {
    g_logMs = 0;
    LogPeriod(world);
    LogCost();
  }
}

// The resource index of the ref's argument, or -1.
std::int32_t ArgumentResource(const char* database) {
  const auto* arg = *reinterpret_cast<const BString* const*>(kRefArgument);
  if (arg == nullptr || arg->text == nullptr || arg->text[0] == L'\0') {
    return -1;
  }
  if (g_namesGeneration != g_generation) {
    g_namesGeneration = g_generation;
    g_names.clear();
  }
  // The argument holds the whole token, "{uhcincome(food)}": the name is what is between the first "(" and the next
  // ")", as the stock providers read it (0x453F8F).
  std::wstring key = arg->text;
  const std::size_t open = key.find(L'(');
  if (open != std::wstring::npos) {
    const std::size_t close = key.find(L')', open);
    key = key.substr(open + 1, close == std::wstring::npos ? std::wstring::npos : close - open - 1);
  }
  for (wchar_t& c : key) {
    c = static_cast<wchar_t>(towlower(c));
  }
  const auto found = g_names.find(key);
  if (found != g_names.end()) {
    return found->second;
  }
  std::string narrow;
  for (wchar_t c : key) {
    narrow.push_back(c < 0x80 ? static_cast<char>(c) : '?');
  }
  const std::int32_t index = kResourceByName(database, narrow.c_str());
  g_names[key] = index;
  if (index < 0) {
    uhc::Log(L"incomeRates: {uhcIncome(%ls)}: no resource of that name", key.c_str());
  }
  return index;
}

}  // namespace

// From the hook, with the add's return address: one of the three income callers.
extern "C" void __stdcall UhcIncomeCount(const char* player, std::int32_t resource, float amount,
                                         std::uint32_t caller) {
  if (player == nullptr) {
    return;
  }
  const Source source = caller == 0x004ED1F3 ? kGather : caller == 0x004C379D ? kAutoGather : kTrickle;
  if (!g_log) {
    Count(Field<std::int32_t>(player, 0), resource, amount, source);
    return;
  }
  LARGE_INTEGER start;
  LARGE_INTEGER end;
  QueryPerformanceCounter(&start);
  Count(Field<std::int32_t>(player, 0), resource, amount, source);
  QueryPerformanceCounter(&end);
  ++g_counted;
  g_countTicks += end.QuadPart - start.QuadPart;
}

namespace {

// {uhcIncome(<resource>)}, a string: the shown player's rate (its team's with shared resources).
bool __stdcall IncomeRef(uhc::DataRefValue* value) {
  if (value == nullptr || value->type != uhc::kDataRefString) {
    return false;
  }
  const char* game = Game();
  const char* world = game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
  const char* database = game == nullptr ? nullptr : Field<const char*>(game, 0x140);
  if (world == nullptr || database == nullptr) {
    return false;
  }
  if (world != g_world) {  // a game loaded and still paused: nothing counted yet in this world
    Clear();
    g_world = world;
    g_logMs = 0;
    g_haveStock = false;
  }
  const std::int32_t resource = ArgumentResource(database);
  const std::int32_t shown = Field<std::int32_t>(game, 0x3C0);
  if (resource < 0 || resource >= kResources || shown < 0 || shown >= kPlayers) {
    return false;
  }
  float rate = 0.0f;
  if (Field<std::uint8_t>(world, 0x6912) != 0) {
    const char* self = kPlayerById(world, shown);
    const std::int32_t count = Field<std::int32_t>(world, 0x5C);
    for (std::int32_t i = 0; self != nullptr && i < count && i < kPlayers; ++i) {
      if (kAllyOrSelf(self, i)) {
        rate += Rate(i, resource);
      }
    }
  } else {
    rate = Rate(shown, resource);
  }
  wchar_t text[32];
  if (g_perSecond) {
    swprintf_s(text, L"%.1f", static_cast<double>(rate));
  } else {
    swprintf_s(text, L"%d", static_cast<int>(std::lround(rate * 60.0f)));
  }
  const BString source{text};
  kBStringAssign(&value->text, &source, -1, -1);
  return true;
}

}  // namespace

namespace uhc {

void CountIncome(const char* player, std::int32_t resource, float amount) {
  if (g_on && player != nullptr) {
    Count(Field<std::int32_t>(player, 0), resource, amount, kDll);
  }
}

Outcome ApplyIncomeRates(const Config& config) {
  const Config::Args* args = config.First("incomeRates");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "perMinute") == 0) {
      g_perSecond = false;
    } else if (_stricmp(arg.c_str(), "perSecond") == 0) {
      g_perSecond = true;
    } else if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else {
      char* end = nullptr;
      const long seconds = std::strtol(arg.c_str(), &end, 10);
      if (end == arg.c_str() || *end != '\0' || seconds < 1 || seconds > kMaxWindow) {
        Log(L"incomeRates: unknown argument '%hs' (expected seconds 1 to %d, perMinute, log); not applied",
            arg.c_str(), kMaxWindow);
        return Outcome::kFailed;
      }
      g_window = static_cast<int>(seconds);
    }
  }
  if (!VerifyAll("incomeRates", {&sites::kPlayerAddResource, &sites::kIncomeTrickleCall,
                                 &sites::kIncomeAutoGatherCall, &sites::kGatherTickAddResource,
                                 &sites::kResourceByName, &sites::kPlayerIsAllyOrSelf, &sites::kBStringAssign})) {
    return Outcome::kFailed;
  }
  if (!AddDataRef(L"uhcIncome", kDataRefString, &IncomeRef) || !OnDatabaseLoad(&NewDatabase) ||
      !AddWorldTick(&Tick) ||
      !WriteJmp(sites::kPlayerAddResource.va, reinterpret_cast<const void*>(&UhcIncomeAddHook), 6)) {
    return Outcome::kFailed;
  }
  g_on = true;
  Log(L"incomeRates: {uhcIncome(<resource>)} = income %ls over the last %d s of game time (gathering, AutoGather, "
      L"trickles)%ls",
      g_perSecond ? L"per second" : L"per minute", g_window, g_log ? L", the shown player's logged every 60 s" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/incomerates_hooks.asm

```asm
; Hook for incomeRates. Entered through a jmp written over the stock code; leaves through an explicit jmp
; to the verified continuation (docs/engine-symbols.md, "Income rates").
.686
.model flat, c
option casemap :none

include common.inc

EXTERN g_uhcIncomeAdds:DWORD
UhcIncomeCount PROTO STDCALL player:DWORD, resource:DWORD, amount:DWORD, caller:DWORD

.data
addNext       dd 0049A990h    ; push ebp: the add goes on

.code

; Replaces the head of the add 0x49A98A (push ecx / mov eax,[0C66234h], 6 bytes), bool thiscall(player,
; resource, float amount, bool), ret 0Ch. ECX = the player; [esp] the return address, [esp+4] the resource,
; [esp+8] the amount. Only the three income callers are counted: the global trickle (returns to 0x4E0CFE),
; unit AutoGather (0x4C379D) and the gather tick (0x4ED1F3). EAX is free: the stolen mov writes it.
UhcIncomeAddHook PROC
    inc g_uhcIncomeAdds                 ; for `log`'s cost line (the flags are not read before the next cmp)
    mov eax, dword ptr [esp]
    cmp eax, 004ED1F3h
    je count
    cmp eax, 004C379Dh
    je count
    cmp eax, 004E0CFEh
    je count
stock:
    push ecx                            ; stolen 0x49A98A
    mov eax, dword ptr ds:[00C66234h]   ; stolen 0x49A98B
    jmp addNext
count:
    TRACE_ONCE "incomeRates add (0x49A98A)"
    pushad
    push eax                            ; the return address
    push dword ptr [esp+2Ch]            ; the amount ([esp+8] before pushad, one push later)
    push dword ptr [esp+2Ch]            ; the resource ([esp+4] before pushad, two pushes later)
    push ecx
    call UhcIncomeCount
    popad
    jmp stock
UhcIncomeAddHook ENDP

END
```

### src/income.h

```cpp
// incomeRates: what a key's own payment to a player adds to that player's income rate. The key counts the game's
// income at the add 0x49A98A by its callers (the gather tick, unit AutoGather, the global trickle); a key that pays
// a player through the same add from the DLL (unitResourceAuras, resourceBounty / killBountyTechs, pillageGold)
// calls this after the add, with the same player, resource and amount. Nothing when the key is off, for an amount
// of 0 or less, or out of range.
#pragma once

#include <cstdint>

namespace uhc {

void CountIncome(const char* player, std::int32_t resource, float amount);

}  // namespace uhc
```

## selectFattened

Contract: [selectFattened](../porting-to-another-dll.md#selectfattened).

Besides the core helpers, it needs: [`datarefs.h`](helpers.md#data-refs), [`worldref.h`](helpers.md#which-match-it-is), [`worldtick.h`](helpers.md#world-tick).

Sites: `SelectionOfGame` `0x4051B6` (14 B), `UiFindAnywhere` `0x433A2C` (14 B), `BStringAssign` `0x443BB8` (15 B), `IsAbstractIndex` `0x44CAC4` (70 B), `PlayerById` `0x44CB21` (30 B), `UnitById` `0x44CC6D` (58 B), `InventoryIsFull` `0x4DC520` (61 B), `SelectionAdd` `0x79F534` (13 B), `FindAllOfTypeLoop` `0x7E7B63` (114 B), `SelectionClear` `0x9301D3` (10 B), `SelectionAddCapped` `0x930245` (29 B).

### src/features/selectfattened.cpp

```cpp
// selectFattened [gadget <name>]... [log]: a button and a hotkey that select the local player's fattened herdables.
//
// - The UI syscall `uhcSelectFattened()` (a button's or a keymap entry's <command>) selects, on the whole map, the
//   herdables (abstract index 37h, 0x44CAC4) of the local player ([game+3C0h]) whose inventory is full: the engine's
//   own test 0x4DC520 (a resource held at or above its carry capacity), the "full" a fattened herdable stops at. It
//   repeats what the stock UI command uiFindAllOfType (0x7E7AB9) does: the selection 0x4051B6, emptied with 0x9301D3
//   (from 0), and per unit the same tests (state byte [unit+88h] from 8, the unit's vtable +0A4h, not inside another
//   unit: [unit+6Ch] < 0), then the add, the selection's vtable +4 (FUN_0079F534, checked before the call) with a
//   handle {0B9E444h, 0, unit ID}; it refuses a unit past the selection limit (the getter 0x4E0BEE, which
//   selectionLimit rewrites) or already in. Over that limit the key adds the herdables nearest the camera's line
//   of sight first (the screen centre: [game+148h], position +4, forward +10h). With none, the selection stays.
// - {uhcFattened}: their number, a text data ref (datarefs.h) for the button's label.
// - The count runs in the world update (worldtick.h) every 100 ms of game time, never per frame. The gadgets named on
//   the cfg line (default uhcFattened) are shown while it is above 0 and hidden at 0, from Direct3D's Present like
//   techGadgets (uigadgets.h), or from the world update without the Present observer.
// Interface only: the selection is the local player's, as a click; nothing goes to the network or the simulation.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "../d3d9hooks.h"
#include "../datarefs.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../syscalls.h"
#include "../uigadgets.h"
#include "../worldref.h"
#include "../worldtick.h"

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +148h camera, +3C0h the local player
constexpr std::uint32_t kHandleVtable = 0x00B9E444;
constexpr std::uint32_t kSelectionAdd = 0x0079F534;  // the selection's vtable +4 (vtable 0xB9F8C4)
constexpr std::uint32_t kSelectionCapGetter = 0x004E0BEE;  // mov eax,32h / ret (selectionLimit writes the imm32)
constexpr std::int32_t kHerdableIndex = 0x37;
constexpr std::int32_t kStockCap = 50;
constexpr std::int32_t kTickMs = 100;
constexpr std::int32_t kMaxUnits = 100000;  // sanity bound on the player's unit list
constexpr DWORD kRetryMs = 2000;
constexpr int kMaxLogLines = 300;

using SelectionOfGameFn = char*(__thiscall*)(const char* game);
using SelectionClearFn = void(__thiscall*)(char* selection, std::int32_t from);
using SelectionAddFn = void(__thiscall*)(char* selection, const void* handle);  // vtable +4, ret 4
using SelectableFn = bool(__thiscall*)(const char* unit);                      // the unit's vtable +0A4h
using UnitByIdFn = char*(__thiscall*)(const void* world, std::int32_t id);
using PlayerByIdFn = char*(__thiscall*)(const void* world, std::int32_t id);
using IsAbstractIndexFn = bool(__thiscall*)(const void* proto, std::int32_t index);
using IsFullFn = bool(__thiscall*)(const void* inventory);
using BStringAssignFn = void(__thiscall*)(wchar_t** self, const void* source, std::int32_t, std::int32_t);
const auto kSelectionOfGame = reinterpret_cast<SelectionOfGameFn>(0x004051B6);
const auto kSelectionClear = reinterpret_cast<SelectionClearFn>(0x009301D3);
const auto kUnitById = reinterpret_cast<UnitByIdFn>(0x0044CC6D);
const auto kPlayerById = reinterpret_cast<PlayerByIdFn>(0x0044CB21);
const auto kIsAbstractIndex = reinterpret_cast<IsAbstractIndexFn>(0x0044CAC4);
const auto kIsFull = reinterpret_cast<IsFullFn>(0x004DC520);
const auto kBStringAssign = reinterpret_cast<BStringAssignFn>(0x00443BB8);

// The stack handle the stock command passes to the selection's add.
struct UnitHandle {
  std::uint32_t vtable;
  std::int32_t zero;
  std::int32_t id;
};

struct BString {
  const wchar_t* text;
};

struct Slot {
  std::string name;
  std::int32_t handle = 0;
  DWORD lastLookup = 0;
  bool looked = false;
  bool missingLogged = false;
};

std::vector<Slot> g_slots;
bool g_log = false;
int g_logLines = 0;
bool g_present = false;
uhc::WorldRef g_world;  // the world g_count belongs to
std::int32_t g_player = -1;
std::int32_t g_count = -1;  // -1: not counted yet in this world
std::int32_t g_elapsed = kTickMs;

template <typename T>
T Field(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

const char* Game() { return *reinterpret_cast<const char* const*>(kGameGlobal); }

const char* World(const char* game) { return game == nullptr ? nullptr : Field<const char*>(game, 0x13C); }

void LogLine(const wchar_t* format, ...) {
  if (!g_log || g_logLines >= kMaxLogLines) {
    return;
  }
  ++g_logLines;
  wchar_t text[512];
  va_list args;
  va_start(args, format);
  _vsnwprintf_s(text, _TRUNCATE, format, args);
  va_end(args);
  uhc::Log(L"%ls", text);
}

// The tests of uiFindAllOfType's loop, then a herdable with a full inventory.
bool Fattened(const char* unit) {
  if (unit == nullptr || Field<std::uint8_t>(unit, 0x88) < 8 || Field<std::int32_t>(unit, 0x6C) >= 0) {
    return false;
  }
  const void* proto = Field<const void*>(unit, 0x5C);
  if (proto == nullptr || !kIsAbstractIndex(proto, kHerdableIndex)) {
    return false;
  }
  const char* data = Field<const char*>(unit, 0xB4);
  const void* inventory = data == nullptr ? nullptr : Field<const void*>(data, 0x94);
  if (inventory == nullptr || !kIsFull(inventory)) {
    return false;
  }
  const auto selectable = reinterpret_cast<SelectableFn>(Field<const void* const*>(unit, 0)[0xA4 / 4]);
  return selectable(unit);
}

// The local player's fattened herdables, by unit pointer.
void Collect(const char* game, std::vector<const char*>* out) {
  const char* world = World(game);
  if (world == nullptr) {
    return;
  }
  const std::int32_t playerId = Field<std::int32_t>(game, 0x3C0);
  const char* player = playerId < 0 ? nullptr : kPlayerById(world, playerId);
  if (player == nullptr) {
    return;
  }
  const std::int32_t* ids = Field<const std::int32_t*>(player, 0xF8);
  const std::int32_t count = Field<std::int32_t>(player, 0xFC);
  if (ids == nullptr || count <= 0 || count > kMaxUnits) {
    return;
  }
  for (std::int32_t i = 0; i < count; ++i) {
    const char* unit = ids[i] < 0 ? nullptr : kUnitById(world, ids[i]);
    if (Fattened(unit)) {
      out->push_back(unit);
    }
  }
}

std::int32_t SelectionCap() {
  const auto* code = reinterpret_cast<const std::uint8_t*>(kSelectionCapGetter);
  if (code[0] != 0xB8 || code[5] != 0xC3) {
    return kStockCap;
  }
  const std::int32_t cap = *reinterpret_cast<const std::int32_t*>(code + 1);
  return cap > 0 ? cap : kStockCap;
}

// Squared distance from the unit to the camera's line of sight, or 0 without a camera.
float AxisDistance2(const char* camera, const char* unit) {
  if (camera == nullptr) {
    return 0.0f;
  }
  const float* eye = reinterpret_cast<const float*>(camera + 0x04);
  const float* forward = reinterpret_cast<const float*>(camera + 0x10);
  const float* at = reinterpret_cast<const float*>(unit + 0x14);
  const float v[3] = {at[0] - eye[0], at[1] - eye[1], at[2] - eye[2]};
  const float ff = forward[0] * forward[0] + forward[1] * forward[1] + forward[2] * forward[2];
  if (!(ff > 1e-6f)) {
    return 0.0f;
  }
  const float t = (v[0] * forward[0] + v[1] * forward[1] + v[2] * forward[2]) / ff;
  const float d[3] = {v[0] - t * forward[0], v[1] - t * forward[1], v[2] - t * forward[2]};
  return d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
}

void __cdecl UhcSelectFattened() {
  static bool reached = false;
  const char* game = Game();
  char* selection = game == nullptr || World(game) == nullptr ? nullptr : kSelectionOfGame(game);
  if (selection == nullptr) {
    return;
  }
  std::vector<const char*> units;
  Collect(game, &units);
  const std::int32_t cap = SelectionCap();
  if (!reached) {
    reached = true;
    uhc::Log(L"hook reached: selectFattened uhcSelectFattened (player %d: %u fattened)",
             Field<std::int32_t>(game, 0x3C0), static_cast<unsigned>(units.size()));
  }
  if (units.empty()) {
    LogLine(L"selectFattened: no fattened herdable; the selection is left as it was");
    return;
  }
  const char* camera = Field<const char*>(game, 0x148);
  const auto found = static_cast<std::int32_t>(units.size());
  if (found > cap) {
    std::vector<std::pair<float, const char*>> byDistance;
    byDistance.reserve(units.size());
    for (const char* unit : units) {
      byDistance.emplace_back(AxisDistance2(camera, unit), unit);
    }
    std::stable_sort(byDistance.begin(), byDistance.end(),
                     [](const auto& a, const auto& b) { return a.first < b.first; });
    units.clear();
    for (std::int32_t i = 0; i < cap; ++i) {
      units.push_back(byDistance[static_cast<std::size_t>(i)].second);
    }
    LogLine(L"selectFattened: over the limit: the farthest kept is %.1f m from the screen centre's line, the nearest "
            L"left out %.1f m",
            std::sqrt(static_cast<double>(byDistance[static_cast<std::size_t>(cap) - 1].first)),
            std::sqrt(static_cast<double>(byDistance[static_cast<std::size_t>(cap)].first)));
  }
  const void* addSlot = Field<const void* const*>(selection, 0)[1];
  if (addSlot != reinterpret_cast<const void*>(kSelectionAdd)) {
    static bool warned = false;
    if (!warned) {
      warned = true;
      uhc::Log(L"selectFattened: the selection's add is 0x%08X, not the stock 0x%08X; nothing selected",
               reinterpret_cast<std::uint32_t>(addSlot), kSelectionAdd);
    }
    return;
  }
  kSelectionClear(selection, 0);
  const auto add = reinterpret_cast<SelectionAddFn>(addSlot);
  for (const char* unit : units) {
    const UnitHandle handle{kHandleVtable, 0, Field<std::int32_t>(unit, 0x10)};
    add(selection, &handle);
  }
  if (g_log && g_logLines < kMaxLogLines) {
    const float* eye = camera == nullptr ? nullptr : reinterpret_cast<const float*>(camera + 0x04);
    const float* forward = camera == nullptr ? nullptr : reinterpret_cast<const float*>(camera + 0x10);
    LogLine(L"selectFattened: player %d, %d fattened, %u selected (limit %d), selection now %d; camera (%.1f, %.1f, "
            L"%.1f) looking (%.2f, %.2f, %.2f)",
            Field<std::int32_t>(game, 0x3C0), found, static_cast<unsigned>(units.size()), cap,
            Field<std::int32_t>(selection, 0x08), eye ? eye[0] : 0.0f, eye ? eye[1] : 0.0f, eye ? eye[2] : 0.0f,
            forward ? forward[0] : 0.0f, forward ? forward[1] : 0.0f, forward ? forward[2] : 0.0f);
  }
}

// {uhcFattened}: the last count, as text.
bool __stdcall FattenedRef(uhc::DataRefValue* value) {
  if (value == nullptr || value->type != uhc::kDataRefString) {
    return false;
  }
  const char* world = World(Game());
  if (world == nullptr || world != g_world || g_count < 0) {
    return false;
  }
  wchar_t text[16];
  swprintf_s(text, L"%d", g_count);
  const BString source{text};
  kBStringAssign(&value->text, &source, -1, -1);
  return true;
}

std::int32_t Resolve(Slot& slot) {
  if (slot.handle != 0 && uhc::ui::Gadget(slot.handle, uhc::ui::kAnyGadget) != nullptr) {
    return slot.handle;
  }
  const DWORD now = GetTickCount();
  if (slot.looked && slot.handle == 0 && now - slot.lastLookup < kRetryMs) {
    return 0;
  }
  slot.looked = true;
  slot.lastLookup = now;
  slot.handle = uhc::ui::FindAnywhere(slot.name.c_str());
  if (slot.handle == 0 && !slot.missingLogged) {
    slot.missingLogged = true;
    LogLine(L"selectFattened: no gadget named %hs yet (looked up again every 2 s)", slot.name.c_str());
  } else if (slot.handle != 0) {
    slot.missingLogged = false;
    LogLine(L"selectFattened: gadget %hs found", slot.name.c_str());
  }
  return slot.handle;
}

void ApplyGadgets() {
  const char* world = World(Game());
  if (world == nullptr || world != g_world || g_count < 0 || uhc::ui::Manager() == nullptr) {
    return;
  }
  const bool visible = g_count > 0;
  for (Slot& slot : g_slots) {
    const std::int32_t handle = Resolve(slot);
    if (handle != 0 && uhc::ui::ShownState(handle) != (visible ? 1 : 0)) {
      uhc::ui::Show(handle, visible);
    }
  }
}

void BeforePresent() { ApplyGadgets(); }

void Tick(char* world, std::int32_t deltaMs) {
  const char* game = Game();
  if (game == nullptr || world == nullptr) {
    return;
  }
  const std::int32_t player = Field<std::int32_t>(game, 0x3C0);
  const bool fresh = world != g_world || player != g_player;
  g_elapsed += deltaMs;
  if (!fresh && g_elapsed < kTickMs) {
    return;
  }
  g_elapsed = 0;
  g_world = world;
  g_player = player;
  LARGE_INTEGER t0{}, t1{};
  if (g_log) {
    QueryPerformanceCounter(&t0);
  }
  std::vector<const char*> units;
  Collect(game, &units);
  const auto count = static_cast<std::int32_t>(units.size());
  if (g_log) {  // the count's cost, logged every 600 counts (a minute of game time)
    static LARGE_INTEGER frequency{};
    static double total = 0.0, worst = 0.0;
    static int counts = 0;
    QueryPerformanceCounter(&t1);
    if (frequency.QuadPart == 0) {
      QueryPerformanceFrequency(&frequency);
    }
    const double us = static_cast<double>(t1.QuadPart - t0.QuadPart) * 1e6 / static_cast<double>(frequency.QuadPart);
    total += us;
    worst = us > worst ? us : worst;
    if (++counts == 600) {
      const char* p = kPlayerById(world, player);
      LogLine(L"selectFattened: count over %d units: %.1f us on average, %.1f us at most (600 counts)",
              p == nullptr ? 0 : Field<std::int32_t>(p, 0xFC), total / counts, worst);
      total = worst = 0.0;
      counts = 0;
    }
  }
  if (count != g_count) {
    static bool first = true;
    if (first) {
      first = false;
      uhc::Log(L"selectFattened: first count (player %d: %d fattened)", player, count);
    }
    LogLine(L"selectFattened: player %d has %d fattened herdable(s)", player, count);
    g_count = count;
  }
  if (!g_present) {
    ApplyGadgets();
  }
}

}  // namespace

namespace uhc {

Outcome ApplySelectFattened(const Config& config) {
  const Config::Args* args = config.First("selectFattened");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (std::size_t i = 0; i < args->size(); ++i) {
    const std::string& arg = (*args)[i];
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else if (_stricmp(arg.c_str(), "gadget") == 0 && i + 1 < args->size()) {
      Slot slot;
      slot.name = (*args)[++i];
      g_slots.push_back(slot);
    } else {
      Log(L"selectFattened: bad argument %hs (expected [gadget <name>]... [log]); not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (g_slots.empty()) {
    Slot slot;
    slot.name = "uhcFattened";
    g_slots.push_back(slot);
  }
  if (!ui::VerifyUiGadgets("selectFattened") || !ui::VerifyUiShow("selectFattened") ||
      !VerifyAll("selectFattened", {&sites::kSelectionOfGame, &sites::kSelectionClear, &sites::kFindAllOfTypeLoop,
                                    &sites::kSelectionAdd, &sites::kSelectionAddCapped, &sites::kUnitById, &sites::kPlayerById, &sites::kIsAbstractIndex,
                                    &sites::kInventoryIsFull, &sites::kBStringAssign, &sites::kUiFindAnywhere})) {
    return Outcome::kFailed;
  }
  if (!InstallUiSyscallHook("selectFattened")) {
    return Outcome::kFailed;
  }
  SyscallDef def;
  def.group = SyscallGroup::kUi;
  def.retType = kSyscallVoid;
  def.name = "uhcSelectFattened";
  def.fn = reinterpret_cast<const void*>(&UhcSelectFattened);
  def.comment = "Selects the local player's herdables that are fully fattened.";
  def.source = "selectFattened";
  AddSyscall(std::move(def));
  if (!AddDataRef(L"uhcFattened", kDataRefString, &FattenedRef) || !AddWorldTick(&Tick)) {
    return Outcome::kFailed;
  }
  g_present = AddD3D9Observer({nullptr, nullptr, &BeforePresent, nullptr}, "selectFattened");
  std::string names;
  for (const Slot& slot : g_slots) {
    names += (names.empty() ? "" : ", ") + slot.name;
  }
  Log(L"selectFattened: UI syscall uhcSelectFattened() and {uhcFattened} added; gadget(s) %hs shown while the "
      L"local player has a fattened herdable%ls%ls (interface only)",
      names.c_str(), g_present ? L"" : L" (set from the world update: no Present observer)",
      g_log ? L"; presses and counts logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

## overlappingGroups

Contract: [overlappingGroups](../porting-to-another-dll.md#overlappinggroups).

Sites: `IdListAppend` `0x401F74` (18 B), `GroupTakeOut` `0x4716FC` (9 B), `GroupTakeOutLists` `0x4B8D92` (47 B), `GroupReplaceFind` `0x8EB82D` (30 B), `GroupReplaceAdd` `0x8EB8D0` (28 B), `GroupOfUnit` `0x92FC1A` (14 B), `GroupAddHead` `0x93197B` (12 B), `GroupAddGroupArg` `0x931A30` (11 B), `GroupAddTakeOut` `0x931A4D` (8 B).

### src/features/controlgroups.cpp

```cpp
// overlappingGroups [log]: a unit can be in several control groups at once (live switch of the options menu).
//
// The control groups are ten int lists of unit IDs of the local selection object, [selection+48h]: each player's own,
// on this PC only. Every reader (select, count, look at, the group buttons on screen, save and load) goes through one
// list, so nothing but the add keeps a unit to one group: 0x93197B takes the unit out of all ten lists (0x4716FC) and
// then appends it to its new one. Three calls are redirected:
// - 0x931A50, that take-out: with the switch on, it runs with the other nine lists set aside for its duration
//   ([selection+48h] points at an array of empty lists, but for the group's own). The stock code still sends the same
//   army commands to the simulation (the unit leaves the army of its last group and joins the new one's), so what
//   goes over the network is what the stock game sends, whether a player has the switch on or off;
// - 0x8EB846 and 0x8EB8E7, in the replacement of a unit by a new one of another type (FUN_008EB6F8): the stock code
//   asks the old unit's one group (that of its army) and adds the new unit to it. The first notes every list that has
//   the old unit, the second puts the new one in those too.
// The other take-outs stay stock: a dead or converted unit and "remove from any group" leave every group. A group
// made with the key's command starts empty (0x92FB76), as always. Nothing runs per frame: only when a unit is grouped
// or replaced. Switched off, the groups already made stay; a unit goes back to one group when it is next grouped.
#include <windows.h>

#include <cstdint>
#include <string>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../menuoptions.h"
#include "../patch.h"

extern "C" {
void UhcGroupAddTakeOutHook();
void UhcGroupReplaceFindHook();
void UhcGroupReplaceAddHook();
}

namespace {

constexpr int kGroups = 10;  // the stock loops count to 10; the hotkeys use 1..9
constexpr std::uint32_t kGroupLists = 0x48;  // [selection+48h]: kGroups pointers to IdList
constexpr int kMaxLogLines = 400;

struct IdList {
  std::int32_t* ids;
  std::int32_t count;
  std::int32_t room;
};

struct UnitHandle {  // what the selection's functions take
  std::uint32_t vtable;
  std::int32_t kind;  // 0: a unit
  std::int32_t id;
};

using TakeOutFn = void(__thiscall*)(char* selection, const UnitHandle* unit);
using GroupOfUnitFn = bool(__thiscall*)(char* selection, const UnitHandle* unit, std::int32_t* group, bool byArmy);
using AddToGroupFn = void(__thiscall*)(char* selection, const UnitHandle* unit, std::int32_t group);
using IdListAppendFn = std::int32_t(__thiscall*)(IdList* list, const std::int32_t* id);
const auto kTakeOut = reinterpret_cast<TakeOutFn>(0x004716FC);
const auto kGroupOfUnit = reinterpret_cast<GroupOfUnitFn>(0x0092FC1A);
const auto kAddToGroup = reinterpret_cast<AddToGroupFn>(0x0093197B);
const auto kIdListAppend = reinterpret_cast<IdListAppendFn>(0x00401F74);

// The player's switch in the options menu (menuOptions overlappingGroups). Always on when the key does not follow it.
bool g_enabled = true;
bool g_used = false;           // a unit was kept in another group since the game started
std::uint32_t g_replaced = 0;  // the groups (bits) of the unit being replaced
bool g_log = false;
int g_logLines = 0;

IdList**& Lists(char* selection) { return *reinterpret_cast<IdList***>(selection + kGroupLists); }

bool Has(const IdList* list, std::int32_t id) {
  for (std::int32_t i = 0; i < list->count; ++i) {
    if (list->ids[i] == id) {
      return true;
    }
  }
  return false;
}

// The groups (bits) that have the unit.
std::uint32_t GroupsOf(char* selection, std::int32_t id) {
  std::uint32_t groups = 0;
  for (int i = 0; i < kGroups; ++i) {
    if (Has(Lists(selection)[i], id)) {
      groups |= 1u << i;
    }
  }
  return groups;
}

std::string Names(std::uint32_t groups) {
  std::string names;
  for (int i = 0; i < kGroups; ++i) {
    if ((groups >> i & 1) != 0) {
      names += (names.empty() ? "" : ", ") + std::to_string(i);
    }
  }
  return names.empty() ? "none" : names;
}

bool Logs() { return g_log && g_logLines < kMaxLogLines && ++g_logLines != 0; }

// From the options menu's Apply, on the game's thread.
void OnMenuSwitch(bool on) {
  g_enabled = on;
  uhc::Log(L"overlappingGroups: %ls from the options menu", on ? L"on" : L"off");
}

}  // namespace

extern "C" {

// In place of the call 0x931A50: before the unit is added to `group`.
void __stdcall UhcGroupAddTakeOut(char* selection, const UnitHandle* unit, std::int32_t group) {
  if (!g_enabled || group < 0 || group >= kGroups) {
    kTakeOut(selection, unit);
    return;
  }
  IdList** const lists = Lists(selection);
  const std::uint32_t others = GroupsOf(selection, unit->id) & ~(1u << group);
  IdList empty{};
  IdList* aside[kGroups];
  for (int i = 0; i < kGroups; ++i) {
    aside[i] = i == group ? lists[i] : &empty;
  }
  Lists(selection) = aside;
  kTakeOut(selection, unit);
  Lists(selection) = lists;
  if (others != 0) {
    g_used = true;
    if (Logs()) {
      uhc::Log(L"overlappingGroups: unit %d added to group %d, still in %hs", unit->id, group, Names(others).c_str());
    }
  }
}

// In place of the call 0x8EB846: the group the new unit will get, before the old one leaves its groups.
bool __stdcall UhcGroupReplaceFind(char* selection, const UnitHandle* unit, std::int32_t* group, bool byArmy) {
  bool found = kGroupOfUnit(selection, unit, group, byArmy);
  g_replaced = GroupsOf(selection, unit->id);
  if (!found && g_used && g_replaced != 0) {
    // Its army's group was made again without it, and it stayed in this one.
    unsigned long first = 0;
    _BitScanForward(&first, g_replaced);
    *group = static_cast<std::int32_t>(first);
    found = true;
  }
  return found;
}

// In place of the call 0x8EB8E7: the new unit joins the old one's group, and the others that had it.
void __stdcall UhcGroupReplaceAdd(char* selection, const UnitHandle* unit, std::int32_t group) {
  kAddToGroup(selection, unit, group);
  const std::uint32_t others = g_replaced & ~(1u << (group & 31));
  g_replaced = 0;
  if (others == 0 || group < 0 || group >= kGroups || !Has(Lists(selection)[group], unit->id)) {
    return;  // in one group, or the stock add refused the new unit
  }
  for (int i = 0; i < kGroups; ++i) {
    if ((others >> i & 1) != 0 && !Has(Lists(selection)[i], unit->id)) {
      kIdListAppend(Lists(selection)[i], &unit->id);
    }
  }
  if (Logs()) {
    uhc::Log(L"overlappingGroups: replacement unit %d in group %d and in %hs", unit->id, group, Names(others).c_str());
  }
}
}

namespace uhc {

Outcome ApplyOverlappingGroups(const Config& config) {
  const Config::Args* args = config.First("overlappingGroups");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else {
      Log(L"overlappingGroups: unknown option %hs (expected [log]); not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll("overlappingGroups",
                 {&sites::kGroupAddHead, &sites::kGroupAddGroupArg, &sites::kGroupAddTakeOut, &sites::kGroupTakeOut,
                  &sites::kGroupTakeOutLists, &sites::kGroupOfUnit, &sites::kGroupReplaceFind,
                  &sites::kGroupReplaceAdd, &sites::kIdListAppend}) ||
      !WriteCall(sites::kGroupAddTakeOut.va + 3, reinterpret_cast<const void*>(&UhcGroupAddTakeOutHook)) ||
      !WriteCall(sites::kGroupReplaceFind.va + 0x19, reinterpret_cast<const void*>(&UhcGroupReplaceFindHook)) ||
      !WriteCall(sites::kGroupReplaceAdd.va + 0x17, reinterpret_cast<const void*>(&UhcGroupReplaceAddHook))) {
    return Outcome::kFailed;
  }
  const bool follows = FollowMenuSwitch("overlappingGroups", &OnMenuSwitch, &g_enabled);
  Log(L"overlappingGroups: a unit added to a control group stays in its other groups%ls%ls",
      !follows    ? L""
      : g_enabled ? L"; on in the options menu"
                  : L"; off in the options menu (one group per unit until it is on)",
      g_log ? L"; units kept in several groups logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/controlgroups_hooks.asm

```asm
; overlappingGroups (src/features/controlgroups.cpp): three calls of the control groups, redirected. Each hook passes
; the stock arguments on and returns as the function it stands for, which the C++ side calls.
.686
.model flat, c
option casemap :none

include common.inc

UhcGroupAddTakeOut PROTO STDCALL selectionArg:DWORD, unitArg:DWORD, groupArg:DWORD
UhcGroupReplaceFind PROTO STDCALL selectionArg:DWORD, unitArg:DWORD, groupArg:DWORD, byArmy:DWORD
UhcGroupReplaceAdd PROTO STDCALL selectionArg:DWORD, unitArg:DWORD, groupArg:DWORD

.code

; Call 0x931A50 of 0x4716FC, thiscall(selection, unit handle*), ret 4, in the add of a unit to a group 0x93197B. The
; group is that function's second argument: [esp+1Ch] at 0x931A30, so [esp+24h] here, after its push and this call.
UhcGroupAddTakeOutHook PROC
    TRACE_ONCE "overlappingGroups: a unit's other groups, as it joins one (0x931A50)"
    push dword ptr [esp+24h]
    push dword ptr [esp+8]
    push ecx
    call UhcGroupAddTakeOut
    ret 4
UhcGroupAddTakeOutHook ENDP

; Call 0x8EB846 of 0x92FC1A, bool thiscall(selection, unit handle*, int* group, bool byArmy), ret 0Ch.
UhcGroupReplaceFindHook PROC
    TRACE_ONCE "overlappingGroups: the groups of a unit being replaced (0x8EB846)"
    push dword ptr [esp+0Ch]
    push dword ptr [esp+0Ch]
    push dword ptr [esp+0Ch]
    push ecx
    call UhcGroupReplaceFind
    ret 0Ch
UhcGroupReplaceFindHook ENDP

; Call 0x8EB8E7 of 0x93197B, thiscall(selection, unit handle*, int group), ret 8.
UhcGroupReplaceAddHook PROC
    TRACE_ONCE "overlappingGroups: the unit that replaces it joins them (0x8EB8E7)"
    push dword ptr [esp+8]
    push dword ptr [esp+8]
    push ecx
    call UhcGroupReplaceAdd
    ret 8
UhcGroupReplaceAddHook ENDP

END
```

## filledDecals

Contract: [filledDecals](../porting-to-another-dll.md#filleddecals).

Besides the core helpers, it needs: [`unittypes.h`](helpers.md#extra-abstract-unit-types).

Sites: `IsA` `0x44D7FA` (105 B), `IsSelected` `0x44E641` (16 B), `DecalUpdateHead` `0x44F1CB` (19 B), `DecalDefinition` `0x44F23E` (11 B), `DecalPictureStore` `0x44F437` (22 B), `DecalLandSelected` `0x45D270` (15 B), `DecalPicture` `0x4BD18C` (19 B), `DecalWaterSelected` `0x4BD223` (15 B), `TextureByName` `0x58E3EB` (11 B).

### src/features/filleddecals.cpp

```cpp
// filledDecals [log]: the selection circle of every player's unit is always drawn, in its owner's colour, and a
// selected unit shows the same circle filled (live switch of the options menu).
//
// Each frame FUN_0045CF72 walks the units in view. For each one, 0x44F1CB brings its ground decal up to date and puts
// in it the picture of the selection ([[decal+84h]]: the anim file's <SelectedTexture> when the unit is selected, else
// none), then the walk asks again whether it is selected (0x44E641: 0x45D272 on land, 0x4BD225 on water) and, if so
// and the selection is being shown ([selection+38h]), adds the decal to its owner's list, drawn in the player's colour
// (0x45CF21). Both calls are redirected to one hook:
// - selected: the picture becomes its filled version, the file art\<picture>_filled.ddt;
// - not selected: the picture is the stock one and the answer is yes, so the stock code draws it.
// Only for a living unit of a player (never Gaia) whose proto can be selected and is of a type in kTypes: soldiers,
// villagers, ships, heroes and wagons, and livestock. Buildings, resources, crates and scenery stay as they are.
// A unit out of the local player's sight is not in the walk, so nothing hidden is given away.
// Only pictures change, on this PC: nothing of the simulation is read or written by the hook but the unit's owner,
// hit points and proto.
#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../menuoptions.h"
#include "../patch.h"
#include "../unittypes.h"

extern "C" {
void UhcFilledDecalsHook();
// Read by the hook: the player's switch. Always on when the key does not follow the options menu.
bool g_uhcFilledDecals = true;
}

namespace {

constexpr std::uint32_t kGraphicsGlobal = 0x00C66044;  // +6A8h the texture manager
constexpr std::uint32_t kTextureManager = 0x6A8;       // [manager+4]: its entries by handle; [entry+4] the name
constexpr std::int32_t kSelectableFlag = 0x0C;         // proto flag, on unless <Flag>NotSelectable</Flag>
constexpr const char* kTypes[] = {"UnitClass", "AbstractWagon", "Herdable"};
constexpr const wchar_t* kPlainPicture = L"shadows_selections\\selection_circle_64x64";
constexpr const wchar_t* kSuffix = L"_filled";

using IsSelectedFn = bool(__thiscall*)(const char* selection, const void* unit);
using TextureByNameFn = std::int32_t(__thiscall*)(const char* manager, const wchar_t* name, int, int, int);
using ProtoIsTypeFn = bool(__thiscall*)(const char* proto, std::int32_t typeId);
const auto kIsSelected = reinterpret_cast<IsSelectedFn>(0x0044E641);
const auto kTextureByName = reinterpret_cast<TextureByNameFn>(0x0058E3EB);
const auto kProtoIsType = reinterpret_cast<ProtoIsTypeFn>(0x0044D7FA);

std::int32_t g_types[sizeof(kTypes) / sizeof(kTypes[0])];  // unittype IDs, set on each database load
std::int32_t g_building = -1;
std::vector<std::uint8_t> g_protos;  // by proto ID: 0 not asked yet, 1 has a circle, 2 has not; +4 logged

struct Picture {
  const char* entry = nullptr;  // the manager's entry the answer is for
  std::int32_t filled = -1;     // the filled picture's handle, -1 without one
};
std::vector<Picture> g_pictures;  // by the stock picture's handle
std::wstring g_art;               // <game>\art\ .
bool g_log = false;

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

void NewDatabase(char*) { g_protos.clear(); }

bool HasFlag(const char* proto, std::int32_t flag) {
  return Field<std::int32_t>(proto, 0x54) > flag &&
         (Field<const std::uint8_t*>(proto, 0x50)[flag >> 3] >> (flag & 7) & 1) != 0;
}

bool AskProto(const char* proto) {
  if (!HasFlag(proto, kSelectableFlag) || (g_building >= 0 && kProtoIsType(proto, g_building))) {
    return false;
  }
  for (const std::int32_t type : g_types) {
    if (type >= 0 && kProtoIsType(proto, type)) {
      return true;
    }
  }
  return false;
}

// A living unit of a player whose proto has a circle.
bool HasCircle(const char* unit) {
  const char* proto = Field<const char*>(unit, 0x5C);
  const char* owner = Field<const char*>(unit, 0x44);
  if (proto == nullptr || owner == nullptr || *owner <= 0 || !(Field<float>(unit, 0x64) > 0.0f)) {
    return false;
  }
  const std::int32_t id = Field<std::int32_t>(proto, 0x04);
  if (id < 0) {
    return false;
  }
  if (static_cast<std::size_t>(id) >= g_protos.size()) {
    g_protos.resize(static_cast<std::size_t>(id) + 256, 0);
  }
  std::uint8_t& known = g_protos[id];
  if (known == 0) {
    known = AskProto(proto) ? 1 : 2;
  }
  return (known & 1) != 0;
}

// With "log", one line per proto of kTypes whose anim file gives no selection picture at its normal detail: the game
// draws none for it when it is selected either, and only the anim file can give it one.
void LogNoPicture(const char* unit) {
  const char* proto = Field<const char*>(unit, 0x5C);
  std::uint8_t& known = g_protos[Field<std::int32_t>(proto, 0x04)];
  if ((known & 4) == 0) {
    known |= 4;
    const char* name = Field<const char*>(proto, 0x10);
    uhc::Log(L"filledDecals: %hs has no <SelectedTexture> in the part of its anim file in use: no circle, as when it "
             L"is selected without this key", name == nullptr ? "?" : name);
  }
}

bool HasFile(const std::wstring& picture) {
  const DWORD attributes = GetFileAttributesW((g_art + picture + L".ddt").c_str());
  return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

// The filled version of a selection picture: its own file, else the plain circle's.
std::int32_t FindFilled(const char* manager, const char* entry) {
  const wchar_t* stock = Field<const wchar_t*>(entry, 0x04);
  std::wstring name = stock == nullptr ? L"" : stock;
  if (name.size() > 4 && _wcsicmp(name.c_str() + name.size() - 4, L".ddt") == 0) {
    name.resize(name.size() - 4);
  }
  std::wstring filled = name + kSuffix;
  const bool own = !name.empty() && HasFile(filled);
  if (!own) {
    filled = std::wstring(kPlainPicture) + kSuffix;
    if (!HasFile(filled)) {
      uhc::Log(L"filledDecals: no art\\%ls%ls.ddt nor the plain circle's; a selected unit keeps the empty picture",
               name.c_str(), kSuffix);
      return -1;
    }
  }
  const std::int32_t handle = kTextureByName(manager, filled.c_str(), 0, 0, -1);
  if (!own) {
    uhc::Log(L"filledDecals: no art\\%ls%ls.ddt; the plain filled circle is used", name.c_str(), kSuffix);
  } else if (g_log) {
    uhc::Log(L"filledDecals: %ls is filled with %ls", name.c_str(), filled.c_str());
  }
  return handle;
}

std::int32_t FilledOf(std::int32_t picture) {
  const char* graphics = *reinterpret_cast<const char* const*>(kGraphicsGlobal);
  if (picture < 0 || graphics == nullptr) {
    return -1;
  }
  const char* manager = graphics + kTextureManager;
  if (picture >= Field<std::int32_t>(manager, 0x08)) {
    return -1;
  }
  const char* entry = Field<const char* const*>(manager, 0x04)[picture];
  if (entry == nullptr) {
    return -1;
  }
  if (static_cast<std::size_t>(picture) >= g_pictures.size()) {
    g_pictures.resize(static_cast<std::size_t>(picture) + 256);
  }
  if (g_pictures[picture].entry != entry) {
    const std::int32_t filled = FindFilled(manager, entry);
    g_pictures[picture] = {entry, filled};
  }
  return g_pictures[picture].filled;
}

// The unit's own selection picture, from its anim file (def+18h): -1 without one.
std::int32_t StockPicture(const char* unit) {
  const char* visual = Field<const char*>(unit, 0x60);
  const char* anim = visual == nullptr ? nullptr : Field<const char*>(visual, 0xA8);
  const char* def = anim == nullptr ? nullptr : Field<const char*>(anim, 0x38);
  return def == nullptr ? -1 : Field<std::int32_t>(def, 0x18);
}

// From the options menu's Apply, on the game's thread.
void OnMenuSwitch(bool on) {
  g_uhcFilledDecals = on;
  uhc::Log(L"filledDecals: %ls from the options menu", on ? L"on" : L"off");
}

}  // namespace

// In place of the stock "is this unit selected?" of the walk: whether its decal is drawn, with its picture set.
extern "C" bool __stdcall UhcFilledDecal(const char* selection, const void* handle, const char* unit, char* decal) {
  const bool selected = kIsSelected(selection, handle);
  if (!HasCircle(unit)) {
    return selected;
  }
  const std::int32_t stock = StockPicture(unit);
  if (stock < 0) {
    if (g_log) {
      LogNoPicture(unit);
    }
    return selected;
  }
  const std::int32_t filled = selected ? FilledOf(stock) : -1;
  **reinterpret_cast<std::int32_t**>(decal + 0x84) = filled >= 0 ? filled : stock;
  return true;
}

namespace uhc {

Outcome ApplyFilledDecals(const Config& config) {
  const Config::Args* args = config.First("filledDecals");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else {
      Log(L"filledDecals: unknown option %hs (expected [log]); not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  wchar_t exe[MAX_PATH];
  const DWORD length = GetModuleFileNameW(nullptr, exe, MAX_PATH);
  g_art.assign(exe, length < MAX_PATH ? length : 0);
  g_art.resize(g_art.find_last_of(L'\\') + 1);
  g_art += L"art\\";
  if (!VerifyAll("filledDecals", {&sites::kDecalUpdateHead, &sites::kDecalDefinition, &sites::kDecalPicture,
                                  &sites::kDecalPictureStore, &sites::kDecalLandSelected, &sites::kDecalWaterSelected,
                                  &sites::kIsSelected, &sites::kTextureByName, &sites::kIsA})) {
    return Outcome::kFailed;
  }
  for (std::size_t i = 0; i < sizeof(kTypes) / sizeof(kTypes[0]); ++i) {
    g_types[i] = -1;
    if (!RequestAbstractUnitType(kTypes[i], &g_types[i])) {
      return Outcome::kFailed;
    }
  }
  if (!RequestAbstractUnitType("Building", &g_building) || !OnDatabaseLoad(&NewDatabase) ||
      !WriteCall(sites::kDecalLandSelected.va + 2, reinterpret_cast<const void*>(&UhcFilledDecalsHook)) ||
      !WriteCall(sites::kDecalWaterSelected.va + 2, reinterpret_cast<const void*>(&UhcFilledDecalsHook))) {
    return Outcome::kFailed;
  }
  const bool follows = FollowMenuSwitch("filledDecals", &OnMenuSwitch, &g_uhcFilledDecals);
  Log(L"filledDecals: the circle of every player's unit always shows, filled when it is selected%ls",
      !follows            ? L""
      : g_uhcFilledDecals ? L"; on in the options menu"
                          : L"; off in the options menu (circles of the selected units only, until it is on)");
  if (!HasFile(std::wstring(kPlainPicture) + kSuffix)) {
    Log(L"filledDecals: warning: %ls%ls%ls.ddt is missing: install the filled pictures", g_art.c_str(), kPlainPicture,
        kSuffix);
  }
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/filleddecals_hooks.asm

```asm
; filledDecals (src/features/filleddecals.cpp): the two calls of the decals' walk that ask whether a unit is selected.
.686
.model flat, c
option casemap :none

include common.inc

EXTERN g_uhcFilledDecals:BYTE
UhcFilledDecal PROTO STDCALL selectionArg:DWORD, handleArg:DWORD, unitArg:DWORD, decalArg:DWORD

.code

; Calls 0x45D272 (land) and 0x4BD225 (water) of 0x44E641, bool thiscall(selection, unit handle*), ret 4. EBP is the
; unit and EDI its decal at both; the stock code reads AL. With the switch off, the stock function runs alone.
UhcFilledDecalsHook PROC
    cmp g_uhcFilledDecals, 0
    je stock
    TRACE_ONCE "filledDecals: the circle of a unit in view (0x45D272, 0x4BD225)"
    push edi
    push ebp
    push dword ptr [esp+0Ch]
    push ecx
    call UhcFilledDecal
    ret 4
stock:
    push 0044E641h
    ret
UhcFilledDecalsHook ENDP

END
```

## cultureUI

Contract: [cultureUI](../porting-to-another-dll.md#cultureui).

Besides the core helpers, it needs: [`config.h`](helpers.md#cfg-reader), [`namelists.h`](helpers.md#name-lists), [`unittypes.h`](helpers.md#extra-abstract-unit-types), [`worldref.h`](helpers.md#which-match-it-is), [`worldtick.h`](helpers.md#world-tick).

Sites: `SettingsByName` `0x402C76` (19 B), `OptionBoolGetter` `0x402CE9` (58 B), `TextureBindHead` `0x407D27` (14 B), `PlayerById` `0x44CB21` (30 B), `TextureByName` `0x58E3EB` (11 B), `TechByName` `0x600BE1` (16 B), `HudBuildHead` `0x76166A` (8 B), `PlayerTeam` `0x88396E` (43 B), `TriggerByName` `0x90DFB0` (43 B), `TechActive` `0x94AF27` (51 B).

### src/features/cultureui.cpp

```cpp
// cultureUI [<file>]: the in-game interface takes other textures by the local player's civ, and others again once a
// tech is active (a stage, e.g. the Great War). Only textures change; the layouts stay as they are.
//
// - The data file (data\uhc\cultureui.xml by default, engine-ext\cultureui.xml in the dinput8 build) lists styles:
//   <Style suffix="as" civs="Chinese Indians ..."> with optional <Stage tech="GreatWarizeALL" suffix="as_gw"/>.
//   A style's variant of a texture ui\ingame\X is the loose file art\ui\ingame\X_<suffix>.ddt (or .tga), found once
//   at startup; a stage uses X_<stage suffix>, else the variant of an earlier stage, else the style's, else X.
// - How (docs/engine-symbols.md, "Culture UI: the style switch during a game"): every textured draw binds its texture
//   by handle through 0x407D27. A table handle -> handle, made for one world, replaces the handle there
//   (hooks/cultureui_hooks.asm); with no table it costs that hook one compare. The handles come from the texture
//   manager's lookup by name 0x58E3EB, which makes an entry for a new name without reading its file; the file is
//   read at its first draw, so only the variants drawn take memory.
// - When: at the head of the HUD build 0x76166A (each game start and each load, before any HUD gadget exists), and in
//   the world update every 100 ms of game time (a stage's tech becoming active, the minimised interface switched in
//   the options). The bind hook switches the table off itself once the game's world is another or none.
// - No style for an observer (a mod observer mode: a trigger named StartInsertion exists and the local player's ID is at or
//   above the first observer's, the slot 3, 5 or 7 where the team changes, else past the last player), with the
//   normal (not minimised) interface (option 49h), or for a civ in no style.
#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "../config.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../hostfiles.h"
#include "../log.h"
#include "../namelists.h"
#include "../patch.h"
#include "../unittypes.h"
#include "../worldref.h"
#include "../worldtick.h"
#include "../xmllist.h"

extern "C" {
void UhcCultureUiBindHook();
void UhcCultureUiHudHook();
void __stdcall UhcCultureUiHudBuild();
// Read by the bind hook: the table (handle -> handle), its size (0: no style) and the world it was made for.
std::int32_t* g_uhcCultureUiTable = nullptr;
std::uint32_t g_uhcCultureUiCount = 0;
const char* g_uhcCultureUiWorld = nullptr;
}

namespace {

using TextureByNameFn = std::int32_t(__thiscall*)(void* texMgr, const wchar_t* path, int, int, int);
using SettingsByNameFn = void*(__thiscall*)(void* settingsMgr, const wchar_t* name);
using BoolGetFn = bool(__thiscall*)(void* settings, std::int32_t id, bool* out);
using TriggerByNameFn = std::int32_t(__cdecl*)(const char* name);
using PlayerTeamFn = std::int32_t(__cdecl*)(std::int32_t player);
using PlayerByIdFn = char*(__thiscall*)(const char* world, std::int32_t id);
using TechByNameFn = std::int32_t(__thiscall*)(const char* database, const char* name);
using TechActiveFn = bool(__thiscall*)(const char* techStatus, std::int32_t playerId, std::int32_t techId);

const auto kTextureByName = reinterpret_cast<TextureByNameFn>(0x0058E3EB);
const auto kSettingsByName = reinterpret_cast<SettingsByNameFn>(0x00402C76);
const auto kBoolGet = reinterpret_cast<BoolGetFn>(0x00402CE9);
const auto kTriggerByName = reinterpret_cast<TriggerByNameFn>(0x0090DFB0);
const auto kPlayerTeam = reinterpret_cast<PlayerTeamFn>(0x0088396E);
const auto kPlayerById = reinterpret_cast<PlayerByIdFn>(0x0044CB21);
const auto kTechByName = reinterpret_cast<TechByNameFn>(0x00600BE1);
const auto kTechActive = reinterpret_cast<TechActiveFn>(0x0094AF27);

constexpr std::uint32_t kGameGlobal = 0x00C66234;     // +13Ch world, +140h database, +3C0h local player, +97Ch triggers
constexpr std::uint32_t kGraphicsGlobal = 0x00C66044;  // +6A8h the texture manager
constexpr std::uint32_t kSettingsManager = 0x00C66688;
constexpr std::uint32_t kGameOptionsName = 0x00C672BC;  // -> L"GameOptions"
constexpr std::int32_t kOptionMinimizedUi = 0x49;
constexpr std::int32_t kTickMs = 100;
constexpr const wchar_t* kPrefix = L"ui\\ingame\\";

struct Stage {
  std::string tech;
  std::wstring suffix;
  std::int32_t techId = -1;
};

struct Style {
  std::wstring suffix;
  uhc::CivIdList civs;
  std::vector<Stage> stages;
  // Per level (0 the style, k the k-th stage): (texture, variant) handles, made at the first use.
  std::vector<std::vector<std::pair<std::int32_t, std::int32_t>>> pairs;
  std::vector<bool> made;
  // Per level: (texture, variant) names.
  std::vector<std::vector<std::pair<std::wstring, std::wstring>>> names;
};

std::vector<Style> g_styles;
std::wstring g_dataFile;
int g_generation = 0;       // bumped by each data load: the stage techs are looked up again
int g_techGeneration = -1;  // the generation the tech IDs belong to
std::vector<std::int32_t> g_table;
uhc::WorldRef g_hudWorld;  // the world the last HUD build was for
// A multiplayer match builds its HUD for a first world, which runs one update at time 0, and then makes the world again
// without another HUD: a world that comes while the HUD's own has hardly run is the same match.
std::int32_t g_hudRan = 0;  // game time the HUD's world has run
constexpr std::int32_t kHudWorldMadeAgainMs = 1000;
std::int32_t g_elapsed = 0;
int g_style = -1;  // what the table holds now: style index, level (-1: no table)
int g_level = -1;
std::string g_why;  // the last decision without a table, for the log

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

const char* Game() { return *reinterpret_cast<const char* const*>(kGameGlobal); }

std::wstring Lower(std::wstring text) {
  for (wchar_t& c : text) {
    c = static_cast<wchar_t>(towlower(c));
  }
  return text;
}

std::wstring Widen(const std::string& text) {
  if (text.empty()) {
    return {};
  }
  const int length = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), nullptr, 0);
  std::wstring out(static_cast<size_t>(length), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), out.data(), length);
  return out;
}

// ---- The data file ----

std::string Trim(const std::string& text) {
  const size_t begin = text.find_first_not_of(" \t\r\n");
  return begin == std::string::npos ? std::string() : text.substr(begin, text.find_last_not_of(" \t\r\n") - begin + 1);
}

std::string LowerA(std::string text) {
  for (char& c : text) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return text;
}

// The attribute `name` of the tag text between '<' and '>', or empty.
std::string Attribute(const std::string& tag, const char* name) {
  const std::string lower = LowerA(tag);
  const std::string key = name;
  for (size_t at = lower.find(key); at != std::string::npos; at = lower.find(key, at + 1)) {
    if (at > 0 && !std::isspace(static_cast<unsigned char>(lower[at - 1]))) {
      continue;
    }
    size_t i = at + key.size();
    while (i < tag.size() && std::isspace(static_cast<unsigned char>(tag[i]))) {
      ++i;
    }
    if (i >= tag.size() || tag[i] != '=') {
      continue;
    }
    ++i;
    while (i < tag.size() && std::isspace(static_cast<unsigned char>(tag[i]))) {
      ++i;
    }
    if (i >= tag.size() || (tag[i] != '"' && tag[i] != '\'')) {
      return {};
    }
    const size_t close = tag.find(tag[i], i + 1);
    return close == std::string::npos ? std::string() : tag.substr(i + 1, close - i - 1);
  }
  return {};
}

bool ValidSuffix(const std::string& suffix) {
  return !suffix.empty() && suffix.size() <= 32 &&
         std::all_of(suffix.begin(), suffix.end(),
                     [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; });
}

std::string AsUtf8(const std::string& raw) {
  if (raw.size() >= 2 && static_cast<unsigned char>(raw[0]) == 0xFF && static_cast<unsigned char>(raw[1]) == 0xFE) {
    const wchar_t* wide = reinterpret_cast<const wchar_t*>(raw.data() + 2);
    const int count = static_cast<int>((raw.size() - 2) / 2);
    const int length = WideCharToMultiByte(CP_UTF8, 0, wide, count, nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(length), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide, count, out.data(), length, nullptr, nullptr);
    return out;
  }
  return raw.compare(0, 3, "\xEF\xBB\xBF") == 0 ? raw.substr(3) : raw;
}

// <Style suffix civs> ... <Stage tech suffix/> ... </Style>, comments skipped, tags in any case.
bool ParseData(const std::string& text) {
  Style* open = nullptr;
  size_t pos = 0;
  while ((pos = text.find('<', pos)) != std::string::npos) {
    if (text.compare(pos, 4, "<!--") == 0) {
      const size_t end = text.find("-->", pos + 4);
      if (end == std::string::npos) {
        return false;
      }
      pos = end + 3;
      continue;
    }
    const size_t gt = text.find('>', pos);
    if (gt == std::string::npos) {
      return false;
    }
    const std::string tag = text.substr(pos + 1, gt - pos - 1);
    pos = gt + 1;
    const std::string lower = LowerA(Trim(tag));
    if (lower.rfind("/style", 0) == 0) {
      open = nullptr;
    } else if (lower.rfind("style", 0) == 0 && (lower.size() == 5 || !std::isalnum(static_cast<unsigned char>(lower[5])))) {
      const std::string suffix = Trim(Attribute(tag, "suffix"));
      if (!ValidSuffix(suffix)) {
        uhc::Log(L"cultureUI: %ls: a Style needs a suffix of letters, digits and _ (got \"%hs\"); ignored",
                 g_dataFile.c_str(), suffix.c_str());
        open = nullptr;
        continue;
      }
      Style style;
      style.suffix = Lower(Widen(suffix));
      std::vector<std::string> civs;
      std::string word;
      for (char c : Attribute(tag, "civs") + " ") {
        if (std::isspace(static_cast<unsigned char>(c)) || c == ',') {
          if (!word.empty()) {
            civs.push_back(word);
          }
          word.clear();
        } else {
          word += c;
        }
      }
      if (civs.empty()) {
        uhc::Log(L"cultureUI: %ls: style %hs names no civ; ignored", g_dataFile.c_str(), suffix.c_str());
      }
      style.civs.Set("cultureUI", civs);
      g_styles.push_back(std::move(style));
      open = lower.back() == '/' ? nullptr : &g_styles.back();
    } else if (lower.rfind("stage", 0) == 0) {
      const std::string tech = Trim(Attribute(tag, "tech"));
      const std::string suffix = Trim(Attribute(tag, "suffix"));
      if (open == nullptr || tech.empty() || !ValidSuffix(suffix)) {
        uhc::Log(L"cultureUI: %ls: a Stage needs a tech and a suffix and sits in a Style (tech \"%hs\", suffix "
                 L"\"%hs\"); ignored",
                 g_dataFile.c_str(), tech.c_str(), suffix.c_str());
        continue;
      }
      open->stages.push_back({tech, Lower(Widen(suffix)), -1});
    }
  }
  return true;
}

// ---- The variants on disk ----

// Every loose .ddt or .tga under folder + relative (subfolders too), as its lowercase path from `folder` without the
// extension: "ui\ingame\<name>" for the art folder and relative "ui\ingame\".
void ListFiles(const std::wstring& folder, const std::wstring& relative, std::set<std::wstring>* out) {
  WIN32_FIND_DATAW found;
  HANDLE find = FindFirstFileW((folder + relative + L"*").c_str(), &found);
  if (find == INVALID_HANDLE_VALUE) {
    return;
  }
  do {
    const std::wstring name = found.cFileName;
    if (name == L"." || name == L"..") {
      continue;
    }
    if (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
      ListFiles(folder, relative + name + L"\\", out);
      continue;
    }
    const size_t dot = name.find_last_of(L'.');
    if (dot == std::wstring::npos) {
      continue;
    }
    const std::wstring extension = Lower(name.substr(dot));
    if (extension == L".ddt" || extension == L".tga") {
      out->insert(Lower(relative + name.substr(0, dot)));
    }
  } while (FindNextFileW(find, &found));
  FindClose(find);
}

bool EndsWith(const std::wstring& text, const std::wstring& end) {
  return text.size() > end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0;
}

// Per style and level, the textures it replaces and their variants.
void MatchVariants(const std::set<std::wstring>& files) {
  for (Style& style : g_styles) {
    std::vector<std::wstring> suffixes{L"_" + style.suffix};
    for (const Stage& stage : style.stages) {
      suffixes.push_back(L"_" + stage.suffix);
    }
    std::set<std::wstring> bases;
    for (const std::wstring& file : files) {
      for (const std::wstring& suffix : suffixes) {
        if (EndsWith(file, suffix)) {
          bases.insert(file.substr(0, file.size() - suffix.size()));
        }
      }
    }
    style.names.assign(suffixes.size(), {});
    style.pairs.assign(suffixes.size(), {});
    style.made.assign(suffixes.size(), false);
    for (const std::wstring& base : bases) {
      for (size_t level = 0; level < suffixes.size(); ++level) {
        for (size_t k = level + 1; k-- > 0;) {  // this level's variant, else an earlier one's
          if (files.count(base + suffixes[k]) != 0) {
            style.names[level].push_back({base, base + suffixes[k]});
            break;
          }
        }
      }
    }
    std::wstring counts;
    for (size_t level = 1; level < suffixes.size(); ++level) {
      counts += L", stage " + style.stages[level - 1].suffix + L" " + std::to_wstring(style.names[level].size());
    }
    uhc::Log(L"cultureUI: style %ls: %u texture(s) with a variant%ls", style.suffix.c_str(),
             static_cast<unsigned>(style.names[0].size()), counts.c_str());
  }
}

// ---- The decision ----

void* TextureManager() {
  const char* graphics = *reinterpret_cast<const char* const*>(kGraphicsGlobal);
  return graphics == nullptr ? nullptr : const_cast<char*>(graphics) + 0x6A8;
}

bool MinimizedUi() {
  const wchar_t* name = *reinterpret_cast<const wchar_t* const*>(kGameOptionsName);
  void* options = name == nullptr ? nullptr : kSettingsByName(reinterpret_cast<void*>(kSettingsManager), name);
  bool on = false;
  return options != nullptr && kBoolGet(options, kOptionMinimizedUi, &on) && on;
}

// An observer mode of a mod: its maps make a trigger named StartInsertion in observer mode, and the observers take the slots
// after the players, from where the team changes (3, 5 or 7), else past the last player.
bool LocalIsObserver(const char* game, const char* world, std::int32_t local) {
  if (Field<const char*>(game, 0x97C) == nullptr || kTriggerByName("StartInsertion") == -1) {
    return false;
  }
  std::int32_t first = Field<std::int32_t>(world, 0x5C);
  for (std::int32_t player = 1; player <= 3; ++player) {
    if (kPlayerTeam(player + 1) != kPlayerTeam(player)) {
      first = 2 * player + 1;
      break;
    }
  }
  return local >= first;
}

void NewDatabase(char*) { ++g_generation; }

void Deactivate(const char* why) {
  g_uhcCultureUiCount = 0;
  if (g_style != -1 || g_why != why) {
    uhc::Log(L"cultureUI: no style (%hs)", why);
  }
  g_style = -1;
  g_level = -1;
  g_why = why;
}

void Activate(const char* world, int styleIndex, int level) {
  Style& style = g_styles[styleIndex];
  if (!style.made[level]) {
    void* manager = TextureManager();
    if (manager == nullptr) {
      return;
    }
    style.made[level] = true;
    for (const auto& [base, variant] : style.names[level]) {
      const std::int32_t from = kTextureByName(manager, base.c_str(), 0, 0, -1);
      const std::int32_t to = kTextureByName(manager, variant.c_str(), 0, 0, -1);
      if (from >= 0 && to >= 0 && from != to) {
        style.pairs[level].push_back({from, to});
      }
    }
  }
  if (style.pairs[level].empty()) {
    const std::string why = "style " + std::string(style.suffix.begin(), style.suffix.end()) + " has no texture";
    Deactivate(why.c_str());
    g_style = styleIndex;  // decided: asked again only when the style, the stage or the world changes
    g_level = level;
    g_uhcCultureUiWorld = world;
    return;
  }
  std::int32_t size = 0;
  for (const auto& pair : style.pairs[level]) {
    size = std::max(size, pair.first + 1);
  }
  g_uhcCultureUiCount = 0;
  if (static_cast<std::int32_t>(g_table.size()) < size) {
    g_table.resize(static_cast<size_t>(size));
  }
  for (std::int32_t i = 0; i < size; ++i) {
    g_table[static_cast<size_t>(i)] = i;
  }
  for (const auto& [from, to] : style.pairs[level]) {
    g_table[static_cast<size_t>(from)] = to;
  }
  g_uhcCultureUiTable = g_table.data();
  g_uhcCultureUiWorld = world;
  g_uhcCultureUiCount = static_cast<std::uint32_t>(size);
  if (styleIndex != g_style || level != g_level) {
    uhc::Log(L"cultureUI: style %ls%ls%ls (%u texture(s))", style.suffix.c_str(), level == 0 ? L"" : L", stage ",
             level == 0 ? L"" : style.stages[level - 1].suffix.c_str(),
             static_cast<unsigned>(style.pairs[level].size()));
  }
  g_style = styleIndex;
  g_level = level;
  g_why.clear();
}

// Picks the style and stage for the local player of the HUD's world, and makes the table when they change.
void Evaluate() {
  const char* game = Game();
  const char* world = game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
  if (world == nullptr || world != g_hudWorld) {
    Deactivate("no game interface");
    return;
  }
  if (!MinimizedUi()) {
    Deactivate("the normal interface");
    return;
  }
  const std::int32_t local = Field<std::int32_t>(game, 0x3C0);
  if (local < 1 || local >= Field<std::int32_t>(world, 0x5C)) {
    Deactivate("no local player");
    return;
  }
  if (LocalIsObserver(game, world, local)) {
    Deactivate("observer");
    return;
  }
  const std::int32_t civ = uhc::FirstCivOfPlayer(kPlayerById(world, local));
  int styleIndex = -1;
  for (size_t i = 0; i < g_styles.size() && styleIndex < 0; ++i) {
    if (g_styles[i].civs.IndexOf(civ) >= 0) {
      styleIndex = static_cast<int>(i);
    }
  }
  if (styleIndex < 0) {
    Deactivate("a civ in no style");
    return;
  }
  Style& style = g_styles[static_cast<size_t>(styleIndex)];
  const char* database = Field<const char*>(game, 0x140);
  const char* techStatus = Field<const char*>(world, 0x7C);
  if (g_techGeneration != g_generation && database != nullptr) {
    g_techGeneration = g_generation;
    for (Style& each : g_styles) {
      for (Stage& stage : each.stages) {
        stage.techId = kTechByName(database, stage.tech.c_str());
        if (stage.techId < 0) {
          uhc::Log(L"cultureUI: no tech named %hs; its stage of style %ls is never reached", stage.tech.c_str(),
                   each.suffix.c_str());
        }
      }
    }
  }
  int level = 0;
  for (size_t k = style.stages.size(); k-- > 0 && level == 0;) {
    const std::int32_t tech = style.stages[k].techId;
    if (tech >= 0 && techStatus != nullptr && kTechActive(techStatus, local, tech)) {
      level = static_cast<int>(k) + 1;
    }
  }
  const bool lost = g_uhcCultureUiCount == 0 && !style.pairs[static_cast<size_t>(level)].empty();
  if (styleIndex != g_style || level != g_level || g_uhcCultureUiWorld != world || lost) {
    Activate(world, styleIndex, level);
  }
}

void Tick(char* world, std::int32_t deltaMs) {
  if (world == nullptr) {
    return;
  }
  if (world != g_hudWorld) {
    const char* game = Game();
    if (g_hudWorld == nullptr || g_hudRan >= kHudWorldMadeAgainMs || game == nullptr ||
        world != Field<const char*>(game, 0x13C)) {
      return;  // the scenario editor's world, or a game whose HUD was not built yet
    }
    g_hudWorld = world;
    g_elapsed = kTickMs;  // looked at in this update: the bind hook has switched the table off
  }
  g_hudRan = std::min(g_hudRan + deltaMs, kHudWorldMadeAgainMs);
  g_elapsed += deltaMs;
  if (g_elapsed < kTickMs) {
    return;
  }
  g_elapsed = 0;
  Evaluate();
}

}  // namespace

extern "C" void __stdcall UhcCultureUiHudBuild() {
  const char* game = Game();
  g_hudWorld = game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
  g_hudRan = 0;
  g_elapsed = 0;
  g_style = -1;
  g_level = -1;
  Evaluate();
}

namespace uhc {

Outcome ApplyCultureUi(const Config& config) {
  const Config::Args* args = config.First("cultureUI");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  std::string raw;
  if (!ReadDataListFile(args->empty() ? std::string() : args->front(), L"cultureui.xml", &g_dataFile, &raw)) {
    Log(L"cultureUI: cannot read %ls; not applied", g_dataFile.c_str());
    return Outcome::kFailed;
  }
  if (!ParseData(AsUtf8(raw))) {
    Log(L"cultureUI: %ls is not well-formed; not applied", g_dataFile.c_str());
    return Outcome::kFailed;
  }
  if (g_styles.empty()) {
    Log(L"cultureUI: %ls has no style; not applied", g_dataFile.c_str());
    return Outcome::kFailed;
  }
  wchar_t exe[MAX_PATH];
  const DWORD length = GetModuleFileNameW(nullptr, exe, MAX_PATH);
  std::wstring art(exe, length < MAX_PATH ? length : 0);
  art.resize(art.find_last_of(L'\\') + 1);
  art += L"art\\";
  std::set<std::wstring> files;
  ListFiles(art, kPrefix, &files);
  MatchVariants(files);
  if (!VerifyAll("cultureUI", {&sites::kTextureBindHead, &sites::kHudBuildHead, &sites::kTextureByName,
                               &sites::kSettingsByName, &sites::kOptionBoolGetter, &sites::kTriggerByName,
                               &sites::kPlayerTeam, &sites::kPlayerById, &sites::kTechByName, &sites::kTechActive})) {
    return Outcome::kFailed;
  }
  if (!OnDatabaseLoad(&NewDatabase) || !AddWorldTick(&Tick) ||
      !WriteJmp(sites::kTextureBindHead.va, reinterpret_cast<const void*>(&UhcCultureUiBindHook), 8) ||
      !WriteJmp(sites::kHudBuildHead.va, reinterpret_cast<const void*>(&UhcCultureUiHudHook), 5)) {
    return Outcome::kFailed;
  }
  Log(L"cultureUI: %u style(s) from %ls; variants read from %lsui\\ingame", static_cast<unsigned>(g_styles.size()),
      g_dataFile.c_str(), art.c_str());
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/cultureui_hooks.asm

```asm
; Hooks for cultureUI. Entered through a jmp written over the stock code; each leaves through an explicit jmp to the
; verified continuation (docs/engine-symbols.md, "Culture UI: the style switch during a game").
.686
.model flat, c
option casemap :none

include common.inc

EXTERN g_uhcCultureUiTable:DWORD
EXTERN g_uhcCultureUiCount:DWORD
EXTERN g_uhcCultureUiWorld:DWORD
UhcCultureUiHudBuild PROTO STDCALL

.data
bindNext dd 00407D2Fh       ; cmp ebp,[esi+30E0h]: the bind goes on
hudNext  dd 0076166Fh       ; sub esp,60h: the HUD build goes on

.code

; Replaces the head of the texture bind 0x407D27 (push ebp / mov ebp,[esp+8] / push esi / mov esi,ecx, 8 bytes),
; bool thiscall(texMgr, stage, handle), ret 8: [esp+4] the stage, [esp+8] the handle. With no style active this is
; one compare. With one, the handle is replaced by the style table's entry, as long as the game's world is the one
; the table was made for; a game that ended (another world, or none) switches the table off here.
UhcCultureUiBindHook PROC
    cmp g_uhcCultureUiCount, 0
    jne active
stock:
    push ebp
    mov ebp, dword ptr [esp+8]
    push esi
    mov esi, ecx
    jmp bindNext
active:
    push eax
    mov eax, dword ptr ds:[00C66234h]   ; the game
    test eax, eax
    jz off
    mov eax, dword ptr [eax+13Ch]       ; its world
    cmp eax, g_uhcCultureUiWorld
    jne off
    mov eax, dword ptr [esp+0Ch]        ; the handle ([esp+8] before the push)
    cmp eax, g_uhcCultureUiCount        ; unsigned: a negative handle is left alone too
    jae done
    push edx
    mov edx, g_uhcCultureUiTable
    mov edx, dword ptr [edx+eax*4]
    cmp edx, eax
    je same
    TRACE_ONCE "cultureUI texture bind (0x407D27)"
    mov dword ptr [esp+10h], edx        ; the handle, one push later
same:
    pop edx
done:
    pop eax
    jmp stock
off:
    mov g_uhcCultureUiCount, 0
    pop eax
    jmp stock
UhcCultureUiBindHook ENDP

; Replaces the head of the HUD build 0x76166A (mov eax,[0C672C0h], 5 bytes), thiscall(screen). The style is chosen
; before the HUD's gadgets exist, so the first frame of the game already draws it.
UhcCultureUiHudHook PROC
    TRACE_ONCE "cultureUI HUD build (0x76166A)"
    pushad
    call UhcCultureUiHudBuild
    popad
    mov eax, dword ptr ds:[00C672C0h]   ; stolen 0x76166A
    jmp hudNext
UhcCultureUiHudHook ENDP

END
```

## commandPages

Contract: [commandPages](../porting-to-another-dll.md#commandpages).

Besides the core helpers, it needs: [`worldref.h`](helpers.md#which-match-it-is).

Sites: `GadgetLookup` `0x40423C` (16 B), `UnitPanelsByHandle` `0x40439A` (12 B), `UiFindChild` `0x433812` (10 B), `BStringClear` `0x443910` (29 B), `BStringAppend` `0x443960` (16 B), `UiGadgetShowFlags` `0x447BBF` (20 B), `UiGadgetHideFlags` `0x447CFF` (10 B), `GadgetShow` `0x447F7B` (70 B), `GadgetSetRect` `0x4481BC` (46 B), `GadgetHide` `0x448F13` (57 B), `CurrentSelectionGroup` `0x453B28` (33 B), `PanelPeriod` `0x4545FD` (16 B), `PanelRefreshCall` `0x4614D9` (5 B), `PanelHideGrid` `0x46163F` (16 B), `PanelRefreshHead` `0x46188E` (12 B), `PanelGroupPage` `0x461DF6` (23 B), `NpButton` `0x462317` (13 B), `PanelNextEntry` `0x46268A` (23 B), `TextureByName` `0x58E3EB` (11 B), `UiEditBoxText` `0x5C2C54` (6 B), `UiFieldEditBox` `0x62BDD2` (9 B), `PanelAbilityCell` `0x696D04` (71 B), `PanelModesHead` `0x996A04` (6 B), `PanelModeCell` `0x996D0B` (7 B), `PanelModeNext` `0x996F67` (44 B), `UnitPanelsForced` `0x9BB269` (42 B).

### src/features/commandpages.cpp

```cpp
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
```

### src/hooks/commandpages_hooks.asm

```asm
; Hooks for commandPages (src/features/commandpages.cpp) in FUN_00996A04, which lays the modes of the selected unit out
; after the command panel's buttons, on the same grid. The buttons themselves go through the shared hook of
; panelbuttons.*. Interface only.
.686
.model flat, c
option casemap :none

include common.inc

UhcPagesModesStart PROTO STDCALL panel:DWORD
UhcPagesModeCell PROTO STDCALL frame:DWORD

.data
modesNext dd 00996A0Ah    ; mov eax,[0C66228h]
cellNext  dd 00996D12h    ; push eax: the cell's gadget is looked up
cellSkip  dd 00996F67h    ; mov eax,[esp+18h]: the next mode

.code

; 0x996A04, the head: sub esp,3A4h (6 B). ECX = the panel. The row it starts in is set here.
UhcPagesModesHook PROC
    TRACE_ONCE "commandPages unit modes (0x996A04)"
    pushad
    push ecx
    call UhcPagesModesStart
    popad
    sub esp, 3A4h
    jmp modesNext
UhcPagesModesHook ENDP

; 0x996D0B: mov eax,[ecx+edx*4+1B4h] (7 B), the handle of a mode's cell. [esp+1Ch] the panel, [esp+18h] the column. The
; C++ side returns the handle, or -1 to leave the mode out: the loop then goes on at 0x996F67 (the same ESP), which reads
; its registers again. EBX (the mode's state) and ESI are used further on.
UhcPagesModeCellHook PROC
    TRACE_ONCE "commandPages cell of a unit mode (0x996D0B)"
    push ebx
    push esi
    lea eax, [esp+8]
    push eax
    call UhcPagesModeCell
    pop esi
    pop ebx
    cmp eax, -1
    je leaveOut
    jmp cellNext
leaveOut:
    jmp cellSkip
UhcPagesModeCellHook ENDP

END
```

### src/panelbuttons.cpp

```cpp
#include "panelbuttons.h"

#include <cstddef>

#include "generated/sites.h"
#include "log.h"
#include "patch.h"

extern "C" void UhcPanelButtonHook();

namespace {

constexpr std::size_t kMaxFilters = 8;
uhc::PanelButtonFilter g_filters[kMaxFilters] = {};
std::size_t g_count = 0;
uhc::PanelButtonLayout g_layout = nullptr;
bool g_installed = false;

bool Install() {
  if (!g_installed) {
    g_installed = uhc::VerifyAll("command panel buttons", {&uhc::sites::kNpButton}) &&
                  uhc::WriteJmp(uhc::sites::kNpButton.va, reinterpret_cast<const void*>(&UhcPanelButtonHook), 7);
  }
  return g_installed;
}

}  // namespace

// False: the button is left out.
extern "C" bool __stdcall UhcPanelButton(char* frame) {
  const uhc::PanelButton button{frame};
  for (std::size_t i = 0; i < g_count; ++i) {
    g_filters[i](button);
  }
  return g_layout == nullptr || g_layout(button);
}

namespace uhc {

bool AddPanelButtonFilter(PanelButtonFilter filter) {
  if (g_count == kMaxFilters) {
    Log(L"command panel buttons: no room for another filter");
    return false;
  }
  if (!Install()) {
    return false;
  }
  g_filters[g_count++] = filter;
  return true;
}

bool SetPanelButtonLayout(PanelButtonLayout layout) {
  if (g_layout != nullptr) {
    Log(L"command panel buttons: the layout already has an owner");
    return false;
  }
  if (!Install()) {
    return false;
  }
  g_layout = layout;
  return true;
}

}  // namespace uhc
```

### src/panelbuttons.h

```cpp
// One hook on each button the command panel lays out (FUN_0046188E at 0x462317, before the button's
// state and commands are applied), shared by every key that changes a button there (nativePreview,
// transformChecks) and by the one that places it (commandPages): a single jmp, whichever of those keys are
// on. Interface only: nothing here reaches the simulation.
#pragma once

#include <cstdint>

namespace uhc {

// The refresh's frame at 0x462317 (its ESP there). The fields a filter may read and write.
struct PanelButton {
  char* frame;

  // The panel's UI object: +308h the row, +1B4h the handles of the 6 x 6 cells.
  char* Ui() const { return *reinterpret_cast<char**>(frame + 0x14); }
  // The cell is chosen after the filters, from this column and [Ui()+308h]: the layout may write both.
  std::int32_t& Column() const { return *reinterpret_cast<std::int32_t*>(frame + 0x1C); }
  // 0 enabled, 1 disabled (grey), 2 red, 3.
  std::int32_t& State() const { return *reinterpret_cast<std::int32_t*>(frame + 0x24); }
  // The console commands of a click and of a shift-click (256-byte narrow buffers).
  char* Click() const { return frame + 0x1C0; }
  char* ShiftClick() const { return frame + 0x3C0; }
  // The text on the button (256-byte narrow buffer, the Buy buttons' price).
  char* Overlay() const { return frame + 0x2C0; }
  // The rollover, a BString (its first dword the wide text).
  void* Rollover() const { return frame + 0x18; }
  // Its picture, a texture ID; below 0 the button only takes up its cell.
  std::int32_t& Texture() const { return *reinterpret_cast<std::int32_t*>(frame + 0x3C); }
  // Its texture coordinates are its own (a sheet of pictures), not the whole picture.
  bool& PartOfTexture() const { return *reinterpret_cast<bool*>(frame + 0xE); }
  // The button's ID: a tech | 20000000h, a command | 30000000h, a proto.
  std::int32_t& Id() const { return *reinterpret_cast<std::int32_t*>(frame + 0x2C); }
  // The group (the entries' `page`) it belongs to, by its place among the unit's groups.
  std::int32_t Group() const { return *reinterpret_cast<const std::int32_t*>(frame + 0x40); }
  // Whether the button writes the name of its group ("Train") beside its row: the group's first one does.
  bool& NamesRow() const { return *reinterpret_cast<bool*>(frame + 0x45); }
  // Four columns, not six: the big buttons take the last two.
  bool BigButtons() const { return *reinterpret_cast<const bool*>(frame + 0xF); }
};

using PanelButtonFilter = void (*)(const PanelButton& button);

// Writes the jmp the first time (after checking the stock bytes) and adds the filter; filters run in the
// order they were added.
bool AddPanelButtonFilter(PanelButtonFilter filter);

// Says where a button goes: runs after every filter, may write its column and row, and returns false to leave
// the button out (the stock code goes on with the next entry). One owner, commandPages.
using PanelButtonLayout = bool (*)(const PanelButton& button);
bool SetPanelButtonLayout(PanelButtonLayout layout);

// Whether the grid shows its seventh column now (commandPages).
bool SeventhColumnShown();

}  // namespace uhc
```

### src/hooks/panelbuttons_hooks.asm

```asm
; The shared hook on each command panel button (panelbuttons.*), in the refresh FUN_0046188E. Entered
; through a jmp written over the stock code, it leaves through an explicit jmp to the verified
; continuation. Interface only: the filters change how a button looks and what a click on it sends.
.686
.model flat, c
option casemap :none

include common.inc

UhcPanelButton PROTO STDCALL frame:DWORD

.data
buttonNext dd 0046231Eh    ; jge 69700Dh: the grid is full
buttonSkip dd 0046268Ah    ; mov eax,[esp+68h]: the group's next entry

.code

; 0x462317: mov ebx,[esp+1Ch] / cmp ebx,6 (7 B, followed by the jge at 0x46231E), at the start of the
; layout of one button: [esp+24h] its state, [esp+1C0h] / [esp+3C0h] its click and shift-click
; commands, [esp+2C0h] its overlay text, [esp+18h] its rollover. The filters get the frame (ESP at the
; site); every register is kept, then the stock instructions run again and set the flags of the jge. When the layout
; leaves the button out, the loop goes on with the next entry at 0x46268A, as the stock code does with a button of
; another group (0x461E11, the same ESP): the column stays.
UhcPanelButtonHook PROC
    TRACE_ONCE "command panel button (0x462317)"
    pushad
    lea eax, [esp+20h]
    push eax
    call UhcPanelButton
    test al, al
    popad                       ; keeps the flags
    jz leaveOut
    mov ebx, dword ptr [esp+1Ch]
    cmp ebx, 6
    jmp buttonNext
leaveOut:
    jmp buttonSkip
UhcPanelButtonHook ENDP

END
```

### src/uigadgets.cpp

```cpp
#include "uigadgets.h"

#include <cwchar>
#include <iterator>
#include <string>

#include "generated/sites.h"
#include "patch.h"

namespace uhc::ui {
namespace {

constexpr std::uint32_t kUiGlobal = 0x00C66244;  // [+44h] the gadget manager
constexpr std::uint32_t kNoGadget = 0x00C672C0;  // [..] the handle of "no gadget"

using LookupFn = void*(__fastcall*)(void* manager, void* edx, std::int32_t handle, std::int32_t type);
using FindChildFn = std::int32_t*(__fastcall*)(void* parent, void* edx, std::int32_t* out, const char* name,
                                               std::int32_t flag);

const auto kLookup = reinterpret_cast<LookupFn>(0x0040423C);
const auto kFindChild = reinterpret_cast<FindChildFn>(0x00433812);

using FindAnywhereFn = std::int32_t*(__fastcall*)(void* manager, void* edx, std::int32_t* out, const char* name);
using ShowFn = void(__fastcall*)(void* manager, void* edx, std::int32_t handle);
const auto kFindAnywhere = reinterpret_cast<FindAnywhereFn>(0x00433A2C);
const auto kShow = reinterpret_cast<ShowFn>(0x00447F7B);
const auto kHide = reinterpret_cast<ShowFn>(0x00448F13);

template <typename T>
T Read(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

bool g_verified = false;
bool g_showVerified = false;

}  // namespace

bool VerifyUiGadgets(const char* feature) {
  if (!g_verified) {
    g_verified = VerifyAll(feature, {&sites::kGadgetLookup, &sites::kUiFindChild, &sites::kUiFieldEditBox,
                                     &sites::kUiEditBoxText});
  }
  return g_verified;
}

void* Manager() {
  const char* ui = *reinterpret_cast<const char* const*>(kUiGlobal);
  return ui == nullptr ? nullptr : Read<void*>(ui, 0x44);
}

void* Gadget(std::int32_t handle, std::int32_t type) {
  void* manager = Manager();
  if (manager == nullptr || handle == 0 || handle == *reinterpret_cast<const std::int32_t*>(kNoGadget)) {
    return nullptr;
  }
  return kLookup(manager, nullptr, handle, type);
}

std::int32_t HandleOf(const void* gadget) { return gadget == nullptr ? 0 : Read<std::int32_t>(gadget, 0x0C); }

std::int32_t FindChild(void* parent, const char* name) {
  if (parent == nullptr) {
    return 0;
  }
  std::int32_t handle = 0;
  kFindChild(parent, nullptr, &handle, name, 1);
  return handle == *reinterpret_cast<const std::int32_t*>(kNoGadget) ? 0 : handle;
}

std::int32_t FindAnywhere(const char* name) {
  void* manager = Manager();
  if (manager == nullptr || name == nullptr) {
    return 0;
  }
  std::int32_t handle = 0;
  kFindAnywhere(manager, nullptr, &handle, name);
  return handle == *reinterpret_cast<const std::int32_t*>(kNoGadget) ? 0 : handle;
}

bool VerifyUiShow(const char* feature) {
  if (!g_showVerified) {
    g_showVerified = VerifyAll(feature, {&sites::kGadgetLookup, &sites::kGadgetShow, &sites::kGadgetHide,
                                         &sites::kUiGadgetShowFlags, &sites::kUiGadgetHideFlags});
  }
  return g_showVerified;
}

void Show(std::int32_t handle, bool visible) {
  void* manager = Manager();
  if (manager != nullptr && handle != 0) {
    (visible ? kShow : kHide)(manager, nullptr, handle);
  }
}

int ShownState(std::int32_t handle) {
  const void* gadget = Gadget(handle, kAnyGadget);
  if (gadget == nullptr) {
    return -1;
  }
  const std::uint8_t flags = Read<std::uint8_t>(gadget, 0xA4);
  if ((flags & 0x03) == 0x03 && (flags & 0x80) == 0) {
    return 1;
  }
  return (flags & 0x83) == 0 ? 0 : -1;
}

void SetRect(std::int32_t handle, std::int32_t left, std::int32_t top, std::int32_t right, std::int32_t bottom) {
  void* gadget = Gadget(handle, kAnyGadget);
  if (gadget == nullptr || (Read<std::int32_t>(gadget, 0x30) == left && Read<std::int32_t>(gadget, 0x34) == top &&
                            Read<std::int32_t>(gadget, 0x40) == right && Read<std::int32_t>(gadget, 0x44) == bottom)) {
    return;
  }
  struct Corner {
    float fx, fy;
    std::int32_t x, y;
  };
  const Corner corners[2] = {{0.0f, 0.0f, left, top}, {0.0f, 0.0f, right, bottom}};
  Read<void(__thiscall*)(void*, const void*)>(Read<const void*>(gadget, 0), 0x40)(gadget, corners);
}

bool SecondPlaces::Apply(bool on) {
  if (!on && !on_) {
    return false;
  }
  constexpr std::uint32_t kRect[4] = {0x30, 0x34, 0x40, 0x44};
  const void* container = Gadget(handle_, kAnyGadget);
  if (container == nullptr) {  // the first time, or a layout loaded again: its gadgets are in their own places
    on_ = false;
    places_.clear();
    void* panel = on ? Gadget(FindAnywhere(panel_), kAnyGadget) : nullptr;
    handle_ = panel == nullptr ? 0 : FindChild(panel, container_);
    container = Gadget(handle_, kAnyGadget);
    const std::int32_t count = container == nullptr ? 0 : Read<std::int32_t>(container, 0x20);  // its children: +1Ch, +20h
    constexpr wchar_t kPrefix[] = L"uhcSeventh-";
    constexpr std::size_t kPrefixLength = std::size(kPrefix) - 1;
    for (std::int32_t i = 0; i < count; ++i) {
      const std::int32_t place = Read<const std::int32_t*>(container, 0x1C)[i];
      const void* gadget = Gadget(place, kAnyGadget);
      const wchar_t* name = gadget == nullptr ? nullptr : Read<const wchar_t*>(gadget, 0x04);
      if (name == nullptr || wcsncmp(name, kPrefix, kPrefixLength) != 0) {
        continue;
      }
      std::string narrow;
      for (const wchar_t* c = name + kPrefixLength; *c != 0; ++c) {
        narrow += static_cast<char>(*c);
      }
      if (const std::int32_t handle = FindChild(panel, narrow.c_str())) {
        places_.push_back({handle, place, {}});
      }
    }
  }
  if (container == nullptr || on == on_) {
    return false;
  }
  on_ = on;
  const std::int32_t corner[2] = {Read<std::int32_t>(container, kRect[0]), Read<std::int32_t>(container, kRect[1])};
  for (Place& place : places_) {
    const void* gadget = Gadget(place.gadget, kAnyGadget);
    const void* there = Gadget(place.place, kAnyGadget);
    if (gadget == nullptr || there == nullptr) {
      continue;
    }
    std::int32_t now[4], to[4];
    for (int i = 0; i < 4; ++i) {
      now[i] = Read<std::int32_t>(gadget, kRect[i]);
      if (on) {
        place.home[i] = now[i] - corner[i % 2];
      }
      to[i] = on ? Read<std::int32_t>(there, kRect[i]) : place.home[i] + corner[i % 2];
    }
    if (to[3] - to[1] == now[3] - now[1]) {
      to[1] = now[1];
      to[3] = now[3];
    }
    SetRect(place.gadget, to[0], to[1], to[2], to[3]);
  }
  return !places_.empty();
}

const wchar_t* FieldText(const void* field) {
  const void* edit = field == nullptr ? nullptr : Gadget(Read<std::int32_t>(field, 0x160), kEditBox);
  const wchar_t* text = edit == nullptr ? nullptr : Read<const wchar_t*>(edit, 0x170);
  return text == nullptr ? L"" : text;
}

}  // namespace uhc::ui
```

### src/uigadgets.h

```cpp
// UI gadgets: the engine's gadget calls, in one place for every key that reads or changes the interface. Handles
// are the engine's: an int whose low 18 bits index the gadget manager's table, the rest a generation, so a stale
// handle resolves to no gadget (0x40423C returns null), never to another gadget.
//
// The addresses are verified once by VerifyUiGadgets (each key that uses this module calls it from its apply
// function and refuses to apply when it fails). Not thread-safe: the game's main thread only.
#pragma once

#include <cstdint>
#include <vector>

namespace uhc::ui {

// Gadget type masks for Gadget(): what 0x40423C asks the gadget's virtual +0CCh.
enum GadgetType : std::int32_t {
  kAnyGadget = 0,
  kList = 0x07,       // type="list" (vtable 0xB92378)
  kTextField = 0x0D,  // type="textField": an editable field with an optional dropdown (vtable 0xB91D60)
  kPalette = 0x18,    // type="palette" (vtable 0xB92768)
  kEditBox = 0x23,    // type="editBox", and the one a textField makes for its typed text (vtable 0xB91A38)
};

// True if the addresses below hold the stock code. `feature` names the caller in the log.
bool VerifyUiGadgets(const char* feature);

// The gadget manager [[0C66244h]+44h], or null before the UI exists.
void* Manager();

// The gadget of a handle when its type matches, else null (0 or a stale handle included). Takes no reference.
void* Gadget(std::int32_t handle, std::int32_t type);

// A gadget's own handle, [gadget+0Ch].
std::int32_t HandleOf(const void* gadget);

// The handle of a gadget named `name` among `parent`'s descendants (0x433812), or 0 if none.
std::int32_t FindChild(void* parent, const char* name);

// The text typed in a textField: the editBox it makes for it ([field+160h], 0x62BDD5) keeps it at [edit+170h], a
// BString (its set-text slot 0x5C2C20 and typing write it there). Empty when it has none. The pointer lives until
// the text changes; copy it.
const wchar_t* FieldText(const void* field);

// The handle of the first gadget named `name` in any of the manager's panels (0x433A2C, what the UI commands
// gadgetReal and gadgetUnreal use), or 0 if none or before the UI exists. Walks every panel: cache the handle.
std::int32_t FindAnywhere(const char* name);

// True if the show / hide addresses below hold the stock code (0x447F7B, 0x448F13 and the flags their bases test).
bool VerifyUiShow(const char* feature);

// Shows or hides a gadget (0x447F7B / 0x448F13, thiscall([[0C66244h]+44h], handle), what gadgetReal and
// gadgetUnreal run). Nothing for handle 0 or before the UI exists. Showing a hidden gadget puts it above its
// siblings; showing a shown one, or hiding a hidden one, does nothing.
void Show(std::int32_t handle, bool visible);

// The state the base show and hide test, from the flags [gadget+0A4h]: 1 shown (bits 0 and 1 set, bit 7 clear),
// 0 hidden (none of bits 0, 1, 7), -1 for anything in between or no gadget.
int ShownState(std::int32_t handle);

// Sets a gadget's rectangle in pixels (vtable +40h; what is inside it stays where it is). Check sites::kGadgetSetRect first.
void SetRect(std::int32_t handle, std::int32_t left, std::int32_t top, std::int32_t right, std::int32_t bottom);

// A second place for some gadgets of a panel, from the layout file: a hidden gadget `container` holds a gadget
// uhcSeventh-<name> for each one that has another rectangle while the command grid has its seventh column.
class SecondPlaces {
 public:
  // `panel`: the gadget that has them all inside, or is one of them.
  SecondPlaces(const char* container, const char* panel) : container_(container), panel_(panel) {}
  // Puts the gadgets there, or back. A gadget that something else moves up or down keeps that height. True when it moved them.
  bool Apply(bool on);

 private:
  struct Place {
    std::int32_t gadget, place;
    std::int32_t home[4];  // its own rectangle, from the container's corner: the whole panel may move in the meantime
  };
  const char* container_;
  const char* panel_;
  std::int32_t handle_ = 0;
  std::vector<Place> places_;
  bool on_ = false;
};

}  // namespace uhc::ui
```

## ageUpTitles

Contract: [ageUpTitles](../porting-to-another-dll.md#ageuptitles).

Besides the core helpers, it needs: [`config.h`](helpers.md#cfg-reader), [`namelists.h`](helpers.md#name-lists).

Sites: `BStringFree` `0x4010CA` (31 B), `BStringFromWide` `0x401A12` (40 B), `CivById` `0x405C2E` (24 B), `PlayerById` `0x44CB21` (30 B), `CivCultureStore` `0x52B735` (3 B), `BStringFromId` `0x58EA52` (25 B), `CultureByName` `0x602BAA` (24 B), `AgeUpTitleAsian` `0x818171` (14 B), `AgeUpTitleAsianSecond` `0x8181BE` (14 B), `AgeUpTitleEuropean` `0x81A3B6` (14 B), `AgeUpTitleNative` `0x81ACE6` (14 B), `AgeUpTitleNativeSecond` `0x81AD33` (14 B).

### src/features/ageuptitles.cpp

```cpp
// ageUpTitles [log] [<file.xml>]: the title of the age-up windows by the player's civ or culture.
//
// The data file (data\uhc\ageuptitles.xml by default, engine-ext\ageuptitles.xml in the dinput8 build) has a line per
// title:
//   <Title age="1" civs="British Dutch" string="430200"/>
//   <Title age="2 3" cultures="Iroquois" string="430201" second="430202"/>
//   <Title age="revolution" cultures="Mediterranean" text="Choose who leads the revolution"/>
//   - age: 1 to 4, the age the player goes to (1 the Colonial Age, as in civs.xml's Age1), or revolution (the
//     European window only: the other two show the age's list and title for it); several fit;
//   - civs: <name> of civs.xml; cultures: <culture> of civs.xml. A line that names the player's civ wins over one that
//     names its culture; between two of the same kind, the first in the file;
//   - string: an ID of the string table, so the title follows the language; text: the words themselves;
//   - second, secondText: the second line, which only the Asian and the native window have.
// One line is taken whole: what it does not give stays as in the game, and so does a player no line names.
//
// Where the titles are made (REA, docs/engine-symbols.md "Age-up window titles"): each window class has its own list
// builder at vtable +ECh, which runs each time the window opens: FUN_0081A2B8 (European, revolutions included),
// FUN_0081807A (Asian), FUN_0081ABFC (native). Each sets the title gadget [dlg+180h] from a string ID through 0x58EA52,
// and the last two a second line [dlg+184h]. The hooks take those five calls. A fourth builder, FUN_00818EE5, is the base
// class's, whose three heirs all replace it: no window runs it.
//
// The civ is that of the player the window is for, [dlg+13Ch], whoever looks at it. UI text only: nothing of the
// simulation changes.
#include <windows.h>

#include <cctype>
#include <cstdint>
#include <cwchar>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "../config.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../namelists.h"
#include "../patch.h"
#include "../xmllist.h"

extern "C" {
void UhcAgeUpTitleEuropeanHook();
void UhcAgeUpTitleAsianHook();
void UhcAgeUpTitleNativeHook();
void UhcAgeUpTitleSecondHook();
}

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game: +13Ch world, +140h database

using TextByIdFn = void*(__thiscall*)(void* out, std::int32_t id);           // makes out, returns it
using TextFromWideFn = void*(__thiscall*)(void* out, const wchar_t* text);   // makes out, returns it
using TextFreeFn = void(__thiscall*)(void* text);
using PlayerByIdFn = char*(__thiscall*)(const char* world, std::int32_t id);  // 0 out of range
using CivByIdFn = const char*(__thiscall*)(const char* database, std::int32_t civ);  // 0 out of range
using CultureByNameFn = std::int32_t(__thiscall*)(const char* database, const char* name);  // any case; -1 if none

const auto kTextById = reinterpret_cast<TextByIdFn>(0x0058EA52);
const auto kTextFromWide = reinterpret_cast<TextFromWideFn>(0x00401A12);
const auto kTextFree = reinterpret_cast<TextFreeFn>(0x004010CA);
const auto kPlayerById = reinterpret_cast<PlayerByIdFn>(0x0044CB21);
const auto kCivById = reinterpret_cast<CivByIdFn>(0x00405C2E);
const auto kCultureByName = reinterpret_cast<CultureByNameFn>(0x00602BAA);

constexpr int kRevolution = 0;  // bit 0 of a line's ages; bits 1 to 4 are the ages
constexpr int kLastAge = 4;
constexpr std::size_t kMaxText = 200;  // characters of a text="...": far more than a title has room for

// What a gadget gets: a string ID, or the words, or neither (the game's own).
struct Text {
  std::int32_t id = -1;
  std::wstring words;
  bool empty() const { return id < 0 && words.empty(); }
};

struct Line {
  int number = 0;  // its line in the file, for the log
  unsigned ages = 0;
  uhc::CivIdList civs;
  std::vector<std::string> cultures;
  Text title;
  Text second;
};

std::vector<Line> g_lines;
std::wstring g_file;
bool g_log = false;
std::set<std::string> g_warned;  // cultures and string IDs already reported

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

// ---- The data file ----

std::string Lower(std::string text) {
  for (char& c : text) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return text;
}

bool Space(char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; }

std::vector<std::string> Words(const std::string& text) {
  std::vector<std::string> words;
  std::string word;
  for (char c : text + " ") {
    if (!Space(c) && c != ',') {
      word += c;
    } else if (!word.empty()) {
      words.push_back(std::move(word));
      word.clear();
    }
  }
  return words;
}

std::wstring Widen(const std::string& text) {
  const int size = static_cast<int>(text.size());
  const int length = size == 0 ? 0 : MultiByteToWideChar(CP_UTF8, 0, text.data(), size, nullptr, 0);
  std::wstring out(static_cast<std::size_t>(length), L'\0');
  if (length > 0) {
    MultiByteToWideChar(CP_UTF8, 0, text.data(), size, out.data(), length);
  }
  return out;
}

// The file as UTF-8, from UTF-16 or UTF-8 with or without its mark.
std::string AsUtf8(const std::string& raw) {
  if (raw.size() >= 2 && raw[0] == '\xFF' && raw[1] == '\xFE') {
    std::wstring wide((raw.size() - 2) / 2, L'\0');
    memcpy(wide.data(), raw.data() + 2, wide.size() * 2);
    const int size = static_cast<int>(wide.size());
    const int length = size == 0 ? 0 : WideCharToMultiByte(CP_UTF8, 0, wide.data(), size, nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<std::size_t>(length), '\0');
    if (length > 0) {
      WideCharToMultiByte(CP_UTF8, 0, wide.data(), size, out.data(), length, nullptr, nullptr);
    }
    return out;
  }
  return raw.compare(0, 3, "\xEF\xBB\xBF") == 0 ? raw.substr(3) : raw;
}

// &amp; &lt; &gt; &quot; &apos; in an attribute's value; any other & stays.
std::string Unescape(const std::string& text) {
  static const std::pair<const char*, char> kEntities[] = {
      {"&amp;", '&'}, {"&lt;", '<'}, {"&gt;", '>'}, {"&quot;", '"'}, {"&apos;", '\''}};
  std::string out;
  for (std::size_t i = 0; i < text.size();) {
    bool found = false;
    for (const auto& [name, letter] : kEntities) {
      const std::size_t length = strlen(name);
      if (text.compare(i, length, name) == 0) {
        out += letter;
        i += length;
        found = true;
        break;
      }
    }
    if (!found) {
      out += text[i++];
    }
  }
  return out;
}

using Attributes = std::vector<std::pair<std::string, std::string>>;  // the name in lowercase, the value

// The attributes of a tag's text after its name. False when it is not name="value" all along.
bool ReadAttributes(const std::string& tag, std::size_t at, Attributes* out) {
  while (true) {
    while (at < tag.size() && (Space(tag[at]) || tag[at] == '/')) {
      ++at;
    }
    if (at >= tag.size()) {
      return true;
    }
    const std::size_t name = at;
    while (at < tag.size() && std::isalnum(static_cast<unsigned char>(tag[at]))) {
      ++at;
    }
    const std::size_t nameEnd = at;
    while (at < tag.size() && Space(tag[at])) {
      ++at;
    }
    if (nameEnd == name || at >= tag.size() || tag[at] != '=') {
      return false;
    }
    ++at;
    while (at < tag.size() && Space(tag[at])) {
      ++at;
    }
    if (at >= tag.size() || (tag[at] != '"' && tag[at] != '\'')) {
      return false;
    }
    const std::size_t close = tag.find(tag[at], at + 1);
    if (close == std::string::npos) {
      return false;
    }
    out->push_back({Lower(tag.substr(name, nameEnd - name)), Unescape(tag.substr(at + 1, close - at - 1))});
    at = close + 1;
  }
}

bool ReadAges(const std::string& value, unsigned* ages, std::string* wrong) {
  for (const std::string& word : Words(Lower(value))) {
    const std::string digits = word.rfind("age", 0) == 0 ? word.substr(3) : word;
    if (word == "revolution") {
      *ages |= 1u << kRevolution;
    } else if (digits.size() == 1 && digits[0] >= '1' && digits[0] <= '0' + kLastAge) {
      *ages |= 1u << (digits[0] - '0');
    } else {
      *wrong = "age \"" + word + "\" (1 to 4, or revolution)";
      return false;
    }
  }
  if (*ages == 0) {
    *wrong = "no age";
  }
  return *ages != 0;
}

bool ReadStringId(const std::string& value, std::int32_t* id) {
  const std::vector<std::string> words = Words(value);
  if (words.size() != 1 || words[0].size() > 9 ||
      words[0].find_first_not_of("0123456789") != std::string::npos) {
    return false;
  }
  *id = std::stoi(words[0]);
  return true;
}

// A <Title> into *line; false with the reason in *wrong.
bool ReadTitle(const Attributes& attributes, Line* line, std::string* wrong) {
  std::vector<std::string> civs;
  for (const auto& [name, value] : attributes) {
    if (name == "age" || name == "ages") {
      if (!ReadAges(value, &line->ages, wrong)) {
        return false;
      }
    } else if (name == "civ" || name == "civs") {
      civs = Words(value);
    } else if (name == "culture" || name == "cultures") {
      line->cultures = Words(value);
    } else if (name == "string" || name == "second") {
      if (!ReadStringId(value, name == "string" ? &line->title.id : &line->second.id)) {
        *wrong = name + " \"" + value + "\" is not a string ID; words go in " +
                 (name == "string" ? "text" : "secondText");
        return false;
      }
    } else if (name == "text" || name == "secondtext") {
      const std::wstring words = Widen(value);
      if (words.empty() || words.size() > kMaxText) {
        *wrong = name + " is empty or longer than 200 characters";
        return false;
      }
      (name == "text" ? line->title : line->second).words = words;
    } else {
      *wrong = "unknown attribute " + name;
      return false;
    }
  }
  if (line->ages == 0) {
    *wrong = "no age";
  } else if (civs.empty() && line->cultures.empty()) {
    *wrong = "no civs and no cultures";
  } else if (line->title.empty() && line->second.empty()) {
    *wrong = "no string and no text";
  } else if ((line->title.id >= 0 && !line->title.words.empty()) ||
             (line->second.id >= 0 && !line->second.words.empty())) {
    *wrong = "a string ID and a text for the same line of the title";
  } else {
    line->civs.Set("ageUpTitles", std::move(civs));
    return true;
  }
  return false;
}

// Reads every <Title> of the file. A bad one is logged with its line number and left out. The > that ends a tag is the
// first one outside quotes.
void ParseFile(const std::string& text) {
  int number = 1;
  std::size_t counted = 0;
  std::size_t at = 0;
  while ((at = text.find('<', at)) != std::string::npos) {
    for (; counted < at; ++counted) {
      number += text[counted] == '\n' ? 1 : 0;
    }
    if (text.compare(at, 4, "<!--") == 0) {
      const std::size_t end = text.find("-->", at + 4);
      if (end == std::string::npos) {
        uhc::Log(L"ageUpTitles: %ls line %d: a comment without its end; the rest of the file is ignored",
                 g_file.c_str(), number);
        return;
      }
      at = end + 3;
      continue;
    }
    char quote = 0;
    std::size_t end = at + 1;
    for (; end < text.size() && (quote != 0 || text[end] != '>'); ++end) {
      if (quote != 0) {
        quote = text[end] == quote ? 0 : quote;
      } else if (text[end] == '"' || text[end] == '\'') {
        quote = text[end];
      }
    }
    if (end >= text.size()) {
      uhc::Log(L"ageUpTitles: %ls line %d: a tag without its end; the rest of the file is ignored", g_file.c_str(),
               number);
      return;
    }
    const std::string tag = text.substr(at + 1, end - at - 1);
    at = end + 1;
    std::size_t nameEnd = 0;
    while (nameEnd < tag.size() && std::isalnum(static_cast<unsigned char>(tag[nameEnd]))) {
      ++nameEnd;
    }
    if (Lower(tag.substr(0, nameEnd)) != "title") {
      continue;
    }
    Line line;
    line.number = number;
    Attributes attributes;
    std::string wrong = "not written as name=\"value\"";
    if (ReadAttributes(tag, nameEnd, &attributes) && ReadTitle(attributes, &line, &wrong)) {
      g_lines.push_back(std::move(line));
    } else {
      uhc::Log(L"ageUpTitles: %ls line %d: %ls; ignored", g_file.c_str(), number, Widen(wrong).c_str());
    }
  }
}

// ---- The choice ----

bool HasCulture(const char* database, const Line& line, std::int32_t culture) {
  bool has = false;
  for (const std::string& name : line.cultures) {
    const std::int32_t id = kCultureByName(database, name.c_str());
    if (id < 0) {
      if (g_warned.insert(Lower(name)).second) {
        uhc::Log(L"ageUpTitles: %ls line %d: %hs is not a culture of the game's data; ignored", g_file.c_str(),
                 line.number, name.c_str());
      }
    } else if (id == culture) {
      has = true;
    }
  }
  return has;
}

// The line for this civ and age: the first that names the civ, else the first that names its culture.
const Line* Find(const char* database, std::int32_t civ, int age) {
  const char* data = kCivById(database, civ);
  if (data == nullptr) {
    return nullptr;
  }
  const std::int32_t culture = Field<std::int32_t>(data, 0x0C);
  const Line* byCulture = nullptr;
  for (Line& line : g_lines) {
    if ((line.ages & (1u << age)) == 0) {
      continue;
    }
    if (line.civs.IndexOf(civ) >= 0) {
      return &line;
    }
    if (byCulture == nullptr && HasCulture(database, line, culture)) {
      byCulture = &line;
    }
  }
  return byCulture;
}

// Makes `out` the text; false (with nothing made) for a string ID the string table does not have.
bool Make(void* out, const Text& text, const Line& line) {
  if (text.id < 0) {
    kTextFromWide(out, text.words.c_str());
    return true;
  }
  kTextById(out, text.id);
  const wchar_t* words = *static_cast<const wchar_t* const*>(out);
  if (words != nullptr && *words != L'\0') {
    return true;
  }
  kTextFree(out);
  if (g_warned.insert(std::to_string(text.id)).second) {
    uhc::Log(L"ageUpTitles: %ls line %d: the string table has no string %d, or it is empty; the game's title stays",
             g_file.c_str(), line.number, text.id);
  }
  return false;
}

}  // namespace

// From the hooks, instead of 0x58EA52(textOut, stringId). `which`: 0 the European window's title, 1 the first line and
// 2 the second line of the Asian and the native window.
extern "C" void* __stdcall UhcAgeUpTitle(void* textOut, std::int32_t stringId, const char* dialog, std::int32_t which) {
  const char* game = *reinterpret_cast<const char* const*>(kGameGlobal);
  const char* world = game == nullptr ? nullptr : Field<const char*>(game, 0x13C);
  const char* database = game == nullptr ? nullptr : Field<const char*>(game, 0x140);
  const std::int32_t playerId = Field<std::int32_t>(dialog, 0x13C);
  const char* player = world == nullptr ? nullptr : kPlayerById(world, playerId);
  if (player == nullptr || database == nullptr) {
    return kTextById(textOut, stringId);
  }
  // The age as the builders take it: the player's plus one. Only the European one looks at the revolution flag.
  const bool revolution = which == 0 && Field<std::uint8_t>(dialog, 0x144) != 0;
  const int age = revolution ? kRevolution : Field<std::int32_t>(player, 0x50) + 1;
  const std::int32_t civ = uhc::FirstCivOfPlayer(player);
  const Line* line = revolution || (age >= 1 && age <= kLastAge) ? Find(database, civ, age) : nullptr;
  bool made = false;
  if (line != nullptr) {
    const Text& text = which == 2 ? line->second : line->title;
    made = !text.empty() && Make(textOut, text, *line);
  }
  if (!made) {
    kTextById(textOut, stringId);
  }
  if (g_log) {
    const char* data = kCivById(database, civ);
    const wchar_t* words = *static_cast<const wchar_t* const*>(textOut);
    uhc::Log(L"ageUpTitles: player %d, civ %d, culture %d, %ls, %ls: \"%.200ls\" (%ls)", playerId, civ,
             data == nullptr ? -1 : Field<std::int32_t>(data, 0x0C),
             revolution ? L"revolution" : (L"age " + std::to_wstring(age)).c_str(),
             which == 2 ? L"second line" : L"title", words == nullptr ? L"" : words,
             made ? (L"line " + std::to_wstring(line->number)).c_str() : L"the game's");
  }
  return textOut;
}

namespace uhc {

Outcome ApplyAgeUpTitles(const Config& config) {
  const Config::Args* args = config.First("ageUpTitles");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  std::string file;
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else if (file.empty()) {
      file = arg;
    } else {
      Log(L"ageUpTitles: unexpected argument %hs (expected: [log] [<file.xml>]); not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  std::string raw;
  if (!ReadDataListFile(file, L"ageuptitles.xml", &g_file, &raw)) {
    Log(L"ageUpTitles: cannot read %ls; not applied", g_file.c_str());
    return Outcome::kFailed;
  }
  ParseFile(AsUtf8(raw));
  if (g_lines.empty()) {
    Log(L"ageUpTitles: %ls has no usable <Title>; not applied", g_file.c_str());
    return Outcome::kFailed;
  }
  if (!VerifyAll("ageUpTitles",
                 {&sites::kAgeUpTitleEuropean, &sites::kAgeUpTitleAsian, &sites::kAgeUpTitleAsianSecond,
                  &sites::kAgeUpTitleNative, &sites::kAgeUpTitleNativeSecond, &sites::kBStringFromId,
                  &sites::kBStringFromWide, &sites::kBStringFree, &sites::kPlayerById, &sites::kCivById,
                  &sites::kCultureByName, &sites::kCivCultureStore})) {
    return Outcome::kFailed;
  }
  // Each site starts with the call itself.
  if (!WriteCall(sites::kAgeUpTitleEuropean.va, reinterpret_cast<const void*>(&UhcAgeUpTitleEuropeanHook)) ||
      !WriteCall(sites::kAgeUpTitleAsian.va, reinterpret_cast<const void*>(&UhcAgeUpTitleAsianHook)) ||
      !WriteCall(sites::kAgeUpTitleAsianSecond.va, reinterpret_cast<const void*>(&UhcAgeUpTitleSecondHook)) ||
      !WriteCall(sites::kAgeUpTitleNative.va, reinterpret_cast<const void*>(&UhcAgeUpTitleNativeHook)) ||
      !WriteCall(sites::kAgeUpTitleNativeSecond.va, reinterpret_cast<const void*>(&UhcAgeUpTitleSecondHook))) {
    return Outcome::kFailed;
  }
  Log(L"ageUpTitles: %u title(s) from %ls%ls", static_cast<unsigned>(g_lines.size()), g_file.c_str(),
      g_log ? L", every title logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/ageuptitles_hooks.asm

```asm
; Hooks for ageUpTitles (src/features/ageuptitles.cpp): the texts of the title lines of the three age-up windows. Each
; one replaces the target of a stock call of 0x58EA52, thiscall(BString* out, string ID), ret 4, which makes `out` the
; string's text and returns it. ECX = out, [esp+4] = the string ID; the dialog is in EBX (European) or ESI (Asian,
; native). EAX, ECX and EDX are the stock call's own to change; the C++ side keeps the rest.
.686
.model flat, c
option casemap :none

include common.inc

UhcAgeUpTitle PROTO STDCALL textOut:DWORD, stringId:DWORD, dialog:DWORD, line:DWORD

.code

; 0x81A3B6 in FUN_0081A2B8, the European window: the title of an age-up or of a revolution ([dialog+144h]).
UhcAgeUpTitleEuropeanHook PROC
    TRACE_ONCE "ageUpTitles European window (0x81A3B6)"
    mov eax, [esp+4]
    invoke UhcAgeUpTitle, ecx, eax, ebx, 0
    ret 4
UhcAgeUpTitleEuropeanHook ENDP

; 0x818171 in FUN_0081807A, the Asian window: the first line.
UhcAgeUpTitleAsianHook PROC
    TRACE_ONCE "ageUpTitles Asian window (0x818171)"
    mov eax, [esp+4]
    invoke UhcAgeUpTitle, ecx, eax, esi, 1
    ret 4
UhcAgeUpTitleAsianHook ENDP

; 0x81ACE6 in FUN_0081ABFC, the native window: the first line.
UhcAgeUpTitleNativeHook PROC
    TRACE_ONCE "ageUpTitles native window (0x81ACE6)"
    mov eax, [esp+4]
    invoke UhcAgeUpTitle, ecx, eax, esi, 1
    ret 4
UhcAgeUpTitleNativeHook ENDP

; 0x8181BE (Asian window) and 0x81AD33 (native window): the second line.
UhcAgeUpTitleSecondHook PROC
    TRACE_ONCE "ageUpTitles second line (0x8181BE, 0x81AD33)"
    mov eax, [esp+4]
    invoke UhcAgeUpTitle, ecx, eax, esi, 2
    ret 4
UhcAgeUpTitleSecondHook ENDP

END
```
