# Code for WoL: Data and scripting

Generated from `src/` by `tools/porting_code.py`. Don't edit this page: change `src/` and run the
script. The code is under the [MIT license](../../LICENSE): keep the notice when you copy it.

Read the [porting guide](../porting-to-another-dll.md) first: it says what each hook expects and what it must preserve.
Every feature also needs the core [helpers](helpers.md): the site table, patching and the log.

Contents:
- [dataLint](#datalint)
- [customHotkeyContexts](#customhotkeycontexts)
- [showButtonHotkeys](#showbuttonhotkeys)
- [civSpecificTechText](#civspecifictechtext)
- [techRenameEffect](#techrenameeffect)
- [techAgeRequirement](#techagerequirement)
- [cardAge](#cardage)
- [techIcon](#techicon)

## dataLint

Contract: [dataLint](../porting-to-another-dll.md#datalint).

Besides the core helpers, it needs: [`actiontags.h`](helpers.md#action-tags), [`modifytypes.h`](helpers.md#modify-types), [`techsubtypes.h`](helpers.md#tech-subtypes), [`techtags.h`](helpers.md#tech-tags), [`unittypes.h`](helpers.md#extra-abstract-unit-types).

Sites: `LintProtoTagMiss` `0x5F62A2` (8 B), `LintProtoActionMiss` `0x5FA202` (6 B), `LintUnitTypeMiss` `0x5FCB61` (5 B), `LintTechLoadCall` `0x61FE4A` (5 B), `LintEffectDrop` `0x6205E9` (6 B), `LintEffectType` `0x65BC56` (5 B).

### src/features/datalint.cpp

```cpp
// dataLint [log] [file]: says what the data asks for and the game drops, while the data loads. Stock skips all of it
// without a word: a <UnitType> or a proto tag it does not know, an action tag, a Data subtype, a <ModifyType> with no
// stat, a <ProtoAction> whose action is not in the unit's tactics.
//
// Nothing here changes what the game does. The sources are the shared hooks (actiontags, modifytypes, techsubtypes)
// and three reads at the exe's own failure exits. Each name is kept once, with how many times it came and the first
// place, and all of it is written when the load ends: at most kMaxLines per kind in the log, or all of it with `log`,
// and with `file` the whole report in dataLint.txt, next to the log, with every deleted effect. After the load nothing
// runs, since the hooks are on code that only runs while the data loads.
//
// A new tag read by a key goes in kKnownTags too, or the key's own tag is reported as unknown.
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <map>
#include <string>
#include <vector>

#include "../actiontags.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../hostfiles.h"
#include "../log.h"
#include "../modifytypes.h"
#include "../patch.h"
#include "../techsubtypes.h"
#include "../techtags.h"
#include "../unittypes.h"

extern "C" {
void UhcLintUnitTypeHook();     // hooks/datalint_hooks.asm
void UhcLintProtoTagHook();
void UhcLintProtoActionHook();
void UhcLintDoneHook();
void UhcLintEffectHook();
void UhcLintEffectTypeHook();
extern const char* g_uhcSubtypeNode;  // techsubtypes.cpp: the <Effect> node of the last subtype read
}

namespace {

constexpr std::uint32_t kUnitTypeMiss = 0x005FCB61;    // the <UnitType> handler's failure: push 0EB4h
constexpr std::uint32_t kProtoTagMiss = 0x005F62A2;    // after the tag table's find: test al,al / je / mov edx
constexpr std::uint32_t kProtoActionMiss = 0x005FA202;  // je 5FC891h: no such action in the proto's set
constexpr std::uint32_t kTechLoadCall = 0x0061FE4A;    // the call of the tech parser, the last thing the data load reads
constexpr std::uint32_t kEffectDrop = 0x006205E9;      // je 621ECAh: setData was false
constexpr std::uint32_t kEffectType = 0x0065BC56;      // push 512h: no such effect type
constexpr int kMaxLines = 40;

enum Kind {
  kUnitType,
  kProtoTag,
  kActionTag,
  kSubtype,
  kEffect,
  kModifyType,
  kProtoAction,
  kKinds,
};

using XmlAttributeFn = bool(__thiscall*)(const void* node, const char* name, const void** out);
const auto kXmlAttribute = reinterpret_cast<XmlAttributeFn>(0x00598F37);
using XmlTextFn = const char*(__thiscall*)(const void* attribute);
const auto kXmlText = reinterpret_cast<XmlTextFn>(0x00402733);

constexpr const wchar_t* kKindText[kKinds] = {
    L"unknown <UnitType>",         L"unknown proto tag",
    L"unknown action tag",         L"unknown Data subtype",
    L"<Effect> the game deletes",  L"<ModifyType> with no stat",
    L"<ProtoAction> not in the tactics",
};

struct Seen {
  int count = 0;
  std::wstring first;
};

// What the keys read: with such a key on the tag is not a mistake, and with it off the line says so.
struct KnownTag {
  const wchar_t* name;
  const char* key;
};

constexpr KnownTag kKnownTags[] = {
    {L"NativePreview", "nativePreview"},
    {L"SnareFactor", "snareValues"},
    {L"SnareDuration", "snareValues"},
    {L"ForbidAbstractType", "auraStacking"},
    {L"AttachProtoUnit", "damageOverTime"},
    {L"AttachMaxStacks", "damageOverTime"},
    {L"AttachSnare", "damageOverTime"},
    {L"AttachTickText", "damageOverTime"},
    {L"MaxSpread", "spreadAnyAccuracy"},
    {L"DirectionalAttack", "directionalAttack"},
    {L"DirectionalFiringRange", "directionalAttack"},
    {L"DirectionalWidth", "directionalAttack"},
    {L"DirectionalDamageFactor", "directionalAttack"},
    {L"SpreadFactor", "spreadAnyAccuracy"},
    {L"ModifyAmount", "unitResourceAuras"},
    {L"ModifyTargetLimit", "unitResourceAuras"},
    {L"TargetGaia", "unitResourceAuras"},
    {L"IncludeGaia", "unitResourceAuras"},
    {L"SingleUnit", "unitResourceAuras"},
    {L"DoNotIgnoreDead", "unitResourceAuras"},
    {L"DeadExclusive", "unitResourceAuras"},
    {L"ForbidUnitType", "unitResourceAuras"},
    {L"ForceUpdateMode", "unitResourceAuras"},
    {L"ShowUnitResourceActionRates", "unitResourceAuras"},
    {L"PillageAmount", "pillageGold"},
    {L"GatherLinkedResource", "linkedResource"},
    {L"AutogatherFrom", "autoGatherFrom"},
    {L"LinkedResourceType", "linkedResource"},
    {L"LinkedResourceRange", "linkedResource"},
    {L"DetonationProtoAction", "detonationDeath"},
    {L"DetonationCommand", "detonationDeath"},
    {L"NumberOfShots", "numberOfShots"},
    {L"ShotInterval", "numberOfShots"},
    {L"BurstPose", "numberOfShots"},
    {L"MultiLaunchpoint", "multiLaunchpoint"},
    {L"RetargetInAction", "retargetInAction"},
    {L"BroadsideSoundSet", "broadsideSoundSet"},
    {L"BroadsideArc", "broadsideArc"},
    {L"BroadsideBothSides", "broadsideBothSides"},
    {L"DetonationHitpointThreshold", "detonationDeath"},
    {L"DetonationHitpointDecay", "detonationDeath"},
    {L"DetonationImpactEffect", "detonationDeath"},
    {L"DetonationOnKnockout", "detonationDeath"},
    {L"DisplayRange", "displayedRange"},
    {L"DisplayedRange", "displayedRange"},
    {L"AlwaysDisplayRange", "displayedRange"},
    {L"CanDodgeAttacks", "dodgeAnyUnit"},
    {L"DodgeChance", "dodgeAnyUnit"},
    {L"DoNotQueue", "doNotQueue"},
    {L"UseSharedBuildLimit", "sharedBuildLimit"},
    {L"SharedBuildLimitUnit", "sharedBuildLimit"},
    {L"SharedBuildLimitUnitType", "sharedBuildLimit"},
    {L"SharedBuildLimitUnitTypes", "sharedBuildLimit"},
    {L"SettlerBuildLimit", "sharedBuildLimit"},
    {L"AnnexOf", "annexFacing"},
    {L"AnnexRange", "annexFacing"},
    {L"TeamBuildLimit", "sharedBuildLimit"},
    {L"TrainBatchSize", "trainBatchSize"},
    {L"DontTrainInBatches", "trainBatchSize"},
    {L"ForceBatchTrain", "trainBatchSize"},
    {L"VeterancyBonus", "veterancyBonus"},
    {L"ResearchGrantInterval", "researchGrants"},
    {L"ResearchGrantMax", "researchGrants"},
    {L"ResearchGrantCost", "researchGrants"},
    {L"ResearchGrantTime", "researchGrants"},
    {L"ResearchGrantScope", "researchGrants"},
    {L"ResearchGrantMinCost", "researchGrants"},
    {L"WallPiece", "customWalls"},
    {L"RandomCost", "randomCost"},
    {L"PoliticianEnablesTech", "politicianEnablesTech"},
    {L"CanOverheal", "overhealSources"},
    {L"OverhealCap", "overhealSources"},
    {L"OverhealDecay", "overhealDecay"},
    {L"ResendEveryAge", "resendableCards"},
    {L"QuickArrival", "quickArrivalCards"},
    {L"NurseryFactorMax", "nurseryFactor"},
    {L"NurseryFactorInitial", "nurseryFactor"},
    {L"NurseryFactorInterval", "nurseryFactor"},
    {L"NurseryFactorStep", "nurseryFactor"},
    {L"NurseryFactorGrowth", "nurseryFactor"},
    {L"NurseryFactorGrowthBase", "nurseryFactor"},
    {L"NurseryFactorGarrisonUnit", "nurseryFactor"},
    {L"NurseryFactorCommand", "nurseryFactor"},
    {L"NurseryFactorTrickle", "nurseryFactor"},
    {L"NurseryFactorName", "nurseryFactor"},
    {L"NurseryFactorRolloverCount", "nurseryFactor"},
    {L"NurseryFactorRolloverRate", "nurseryFactor"},
    {L"GarrisonConvertTo", "garrisonConvert"},
    {L"CivPartisan", "partisans"},
    {L"DamagePropagation", "damagePropagation"},
    {L"PartisanFromNearby", "partisans"},
};

std::map<std::wstring, Seen> g_seen[kKinds];
std::vector<std::wstring> g_deleted;  // with `file`: each deleted effect, with its tech and what it names
bool g_on[sizeof(kKnownTags) / sizeof(kKnownTags[0])] = {};
bool g_done = false;  // the load ended: what comes now is written at once
const char* g_lastSubtypeNode = nullptr;  // an effect already named as an unknown subtype
bool g_all = false;
bool g_file = false;
const char* g_tech = nullptr;  // the <Tech> node being read (techtags.h)

template <typename T>
T Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(base + offset);
}

std::wstring Wide(const char* text) {
  std::wstring out;
  for (; text != nullptr && *text != 0; ++text) {
    out.push_back(static_cast<wchar_t>(static_cast<unsigned char>(*text)));
  }
  return out;
}

std::wstring ProtoName(const char* proto) {
  const char* name = proto == nullptr ? nullptr : Field<const char*>(proto, 0x10);
  return name == nullptr ? std::wstring() : L"proto " + Wide(name);
}

std::wstring Attribute(const char* node, const char* name) {
  const void* value = nullptr;
  if (node == nullptr || !kXmlAttribute(node, name, &value) || value == nullptr) {
    return {};
  }
  return Wide(kXmlText(value));
}

// What an effect names: its text, as a TechStatus's, or its first child's, as a <Target>.
std::wstring EffectTarget(const char* node) {
  const wchar_t* text = node == nullptr ? nullptr : Field<const wchar_t*>(node, 0x14);
  if ((text == nullptr || *text == 0) && node != nullptr && Field<std::int32_t>(node, 0x0C) > 0) {
    const char* child = Field<const char* const*>(node, 0x08)[0];
    text = child == nullptr ? nullptr : Field<const wchar_t*>(child, 0x14);
  }
  return text == nullptr ? std::wstring() : std::wstring(text);
}

std::wstring TechName() {
  const std::wstring name = Attribute(g_tech, "name");
  return name.empty() ? std::wstring() : L"tech " + name;
}

const KnownTag* Known(const wchar_t* name, bool* on) {
  for (std::size_t i = 0; i < sizeof(kKnownTags) / sizeof(kKnownTags[0]); ++i) {
    if (_wcsicmp(name, kKnownTags[i].name) == 0) {
      *on = g_on[i];
      return &kKnownTags[i];
    }
  }
  *on = false;
  return nullptr;
}

std::wstring Line(int kind, const std::wstring& name, const Seen& seen) {
  std::wstring line = L"dataLint: ";
  line += kKindText[kind];
  line += L" ";
  line += name;
  bool on = false;
  if (const KnownTag* known = (kind == kProtoTag || kind == kActionTag) ? Known(name.c_str(), &on) : nullptr) {
    line += L" (read by the key ";
    line += Wide(known->key);
    line += L", which is off)";
  }
  line += L": " + std::to_wstring(seen.count) + (seen.count == 1 ? L" time" : L" times");
  if (!seen.first.empty()) {
    line += L", first in " + seen.first;
  }
  return line;
}

void Note(Kind kind, const std::wstring& name, const std::wstring& where) {
  if (name.empty() || name[0] == L'#') {
    return;  // a comment node
  }
  Seen& seen = g_seen[kind][name];
  if (++seen.count == 1) {
    seen.first = where;
    if (g_done) {
      uhc::Log(L"%ls", Line(kind, name, seen).c_str());
    }
  }
}

std::wstring ReportPath() {
  wchar_t path[MAX_PATH];
  const DWORD len = GetModuleFileNameW(nullptr, path, MAX_PATH);
  if (len == 0 || len == MAX_PATH) {
    return {};
  }
  std::wstring out(path);
  out.resize(out.rfind(L'\\') + 1);
  out += uhc::kLogFile;
  const std::size_t slash = out.rfind(L'\\');
  out.resize(slash + 1);
  return out + L"dataLint.txt";
}

void WriteReport() {
  FILE* file = nullptr;
  const std::wstring path = ReportPath();
  if (path.empty() || _wfopen_s(&file, path.c_str(), L"w, ccs=UTF-8") != 0 || file == nullptr) {
    uhc::Log(L"dataLint: cannot write %ls", path.c_str());
    return;
  }
  for (int kind = 0; kind < kKinds; ++kind) {
    for (const auto& entry : g_seen[kind]) {
      std::fwprintf(file, L"%ls\n", Line(kind, entry.first, entry.second).c_str());
    }
  }
  for (const std::wstring& line : g_deleted) {
    std::fwprintf(file, L"dataLint: deleted effect %ls\n", line.c_str());
  }
  std::fclose(file);
  uhc::Log(L"dataLint: the whole report is in %ls", path.c_str());
}

void NewDatabase(char*) {
  for (auto& kind : g_seen) {
    kind.clear();
  }
  g_deleted.clear();
  g_done = false;
}

void ActionTagRead(const uhc::ActionTag& tag) {
  bool on = false;
  Known(tag.name, &on);
  if (!on) {
    Note(kActionTag, tag.name, ProtoName(tag.proto));
  }
}

void ModifyTypeRead(const wchar_t* name, const char* proto) { Note(kModifyType, name, ProtoName(proto)); }

void TechNode(const char* node) { g_tech = node; }

void SubtypeRead(const char* name) {
  g_lastSubtypeNode = g_uhcSubtypeNode;
  Note(kSubtype, Wide(name), TechName());
}

}  // namespace

extern "C" {

void __stdcall UhcLintUnitType(const char* name, const char* proto) {
  Note(kUnitType, Wide(name), ProtoName(proto));
}

// An effect the game deletes. One already named by its unknown subtype is left out.
void __stdcall UhcLintEffect(const char* node) {
  if (node == g_lastSubtypeNode) {
    return;
  }
  std::wstring name = L"type=" + Attribute(node, "type");
  const std::wstring subtype = Attribute(node, "subtype");
  if (!subtype.empty()) {
    name += L" subtype=" + subtype;
  }
  std::wstring where = TechName();
  const std::wstring target = EffectTarget(node);
  if (!target.empty()) {
    where += L", which names " + target;
  }
  if (g_file) {
    g_deleted.push_back(name + L" in " + where);
  }
  Note(kEffect, name, where);
}

void __stdcall UhcLintProtoTag(const char* name, const char* proto) { Note(kProtoTag, Wide(name), ProtoName(proto)); }

// `name` is the node's <Name> text, a BString.
void __stdcall UhcLintProtoAction(const wchar_t* const* name, const char* proto) {
  Note(kProtoAction, name == nullptr || *name == nullptr ? L"" : *name, ProtoName(proto));
}

// The load ended.
void __stdcall UhcLintDone() {
  if (g_done) {
    return;
  }
  g_done = true;
  std::wstring totals;
  int all = 0;
  for (int kind = 0; kind < kKinds; ++kind) {
    int line = 0;
    for (const auto& entry : g_seen[kind]) {
      if (g_all || line < kMaxLines) {
        uhc::Log(L"%ls", Line(kind, entry.first, entry.second).c_str());
      }
      ++line;
    }
    if (!g_all && line > kMaxLines) {
      uhc::Log(L"dataLint: %d more of %ls (`dataLint file` lists them)", line - kMaxLines, kKindText[kind]);
    }
    all += line;
    totals += L", " + std::to_wstring(line) + L" " + kKindText[kind];
  }
  uhc::Log(L"dataLint: the data load ended with %d names the game drops%ls", all, totals.c_str());
  if (g_file) {
    WriteReport();
  }
}
}

namespace uhc {

Outcome ApplyDataLint(const Config& config) {
  const Config::Args* args = config.First("dataLint");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_all = true;
    } else if (_stricmp(arg.c_str(), "file") == 0) {
      g_file = true;
    } else {
      Log(L"dataLint: unknown option %hs; feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  for (std::size_t i = 0; i < sizeof(kKnownTags) / sizeof(kKnownTags[0]); ++i) {
    g_on[i] = config.First(kKnownTags[i].key) != nullptr;
  }
  if (!VerifyAll("dataLint", {&sites::kLintUnitTypeMiss, &sites::kLintProtoTagMiss, &sites::kLintProtoActionMiss,
                              &sites::kLintTechLoadCall, &sites::kLintEffectDrop,
                              &sites::kLintEffectType}) ||
      !OnDatabaseLoad(&NewDatabase) || !WriteCall(kTechLoadCall, reinterpret_cast<const void*>(&UhcLintDoneHook)) ||
      !OnTechNode(&TechNode) ||
      !WriteJmp(kEffectDrop, reinterpret_cast<const void*>(&UhcLintEffectHook), 6) ||
      !WriteJmp(kEffectType, reinterpret_cast<const void*>(&UhcLintEffectTypeHook), 5) ||
      !WriteJmp(kUnitTypeMiss, reinterpret_cast<const void*>(&UhcLintUnitTypeHook), 5) ||
      !WriteJmp(kProtoTagMiss, reinterpret_cast<const void*>(&UhcLintProtoTagHook), 8) ||
      !WriteJmp(kProtoActionMiss, reinterpret_cast<const void*>(&UhcLintProtoActionHook), 6)) {
    return Outcome::kFailed;
  }
  // Each of these can fail beside another DLL that took its site, and the rest still works.
  int sources = 3;
  if (!AddActionTagHandler(&ActionTagRead)) {
    Log(L"dataLint: no action tags");
    --sources;
  }
  if (!OnUnknownModifyType(&ModifyTypeRead)) {
    Log(L"dataLint: no <ModifyType> names");
    --sources;
  }
  if (!OnUnknownTechSubtype(&SubtypeRead)) {
    Log(L"dataLint: no Data subtypes");
    --sources;
  }
  Log(L"dataLint: warns of what the data asks and the game drops, %d of 3 shared sources%ls", sources,
      g_all ? L", every name in the log" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/datalint_hooks.asm

```asm
; The hooks of dataLint (src/features/datalint.cpp). Each one reads a failure exit of the data load, does what the
; stock code there does, and leaves through an explicit jmp to a verified continuation.
.686
.model flat, c
option casemap :none

include common.inc

UhcLintUnitType PROTO STDCALL :DWORD, :DWORD
UhcLintProtoTag PROTO STDCALL :DWORD, :DWORD
UhcLintProtoAction PROTO STDCALL :DWORD, :DWORD
UhcLintDone PROTO STDCALL
UhcLintEffect PROTO STDCALL :DWORD

.data
unitTypeNext    dd 005FCB66h    ; mov ecx,0D5E620h: the handler's error, then its failure return
protoTagNext    dd 005F62AAh    ; mov eax,[edx+4]: the found handler's call
protoTagSkip    dd 005F62BCh    ; add ebp,1: the next child
protoActionNext dd 005FA208h    ; mov ecx,[edi+44h]: the action exists
protoActionMiss dd 005FC891h    ; the handler's failure
techLoad        dd 0061FD02h    ; the tech parser
effectNext      dd 006205EFh    ; mov eax,esi: the effect is good
effectDelete    dd 00621ECAh    ; setData was false: the effect is deleted
effectTypeNext  dd 0065BC5Bh    ; mov ecx,0D5E620h: the type's error
loadReturn      dd 0            ; where the database load's call goes back to

.code

; Replaces push 0EB4h at 0x5FCB61, the failure of the <UnitType> handler 0x5F62D4, cdecl(database, node, proto).
; EDI = the name, 0 for an empty node. [esp] and [esp+4] = the saved EDI and ESI, [esp+14h] = proto. Only EAX, ECX and
; EDX change, and the stock code overwrites them here.
UhcLintUnitTypeHook PROC
    TRACE_ONCE "dataLint unit type (0x5FCB61)"
    invoke UhcLintUnitType, edi, dword ptr [esp+14h]
    push 0EB4h
    jmp unitTypeNext
UhcLintUnitTypeHook ENDP

; Replaces test al,al / je 5F62BCh / mov edx,[esp+14h] at 0x5F62A2, after the find in the proto tag table, in the proto
; parser 0x5F611D. ESI = the child's name, EBX = the proto.
UhcLintProtoTagHook PROC
    test al, al
    jne found
    TRACE_ONCE "dataLint proto tag (0x5F62A2)"
    invoke UhcLintProtoTag, esi, ebx
    jmp protoTagSkip
found:
    mov edx, dword ptr [esp+14h]
    jmp protoTagNext
UhcLintProtoTagHook ENDP

; Replaces je 5FC891h at 0x5FA202 in the <ProtoAction> handler, after the look-up of the action by name. The flags are
; those of test eax,eax. ESI = the address of the <Name> text's BString, EDI = the proto. On the failure path the handler
; reads no register the call changes.
UhcLintProtoActionHook PROC
    jne found
    TRACE_ONCE "dataLint proto action (0x5FA202)"
    invoke UhcLintProtoAction, esi, edi
    jmp protoActionMiss
found:
    jmp protoActionNext
UhcLintProtoActionHook ENDP

; The call of the tech parser 0x61FD02 at 0x61FE4A, the last thing the data load reads. Its arguments stay on the
; stack, and it pops whatever it pops, so only the return address is swapped.
UhcLintDoneHook PROC
    TRACE_ONCE "dataLint load end (0x61FE4A)"
    pop loadReturn
    call techLoad
    push eax
    call UhcLintDone
    pop eax
    jmp loadReturn
UhcLintDoneHook ENDP

; Replaces je 621ECAh at 0x6205E9 in the effect parse 0x620572. The flags are those of test al,al. EDI = the node.
UhcLintEffectHook PROC
    jne good
    TRACE_ONCE "dataLint effect (0x6205E9)"
    invoke UhcLintEffect, edi
    jmp effectDelete
good:
    jmp effectNext
UhcLintEffectHook ENDP

; Replaces push 512h at 0x65BC56, the effect type's failure. EDI = the node.
UhcLintEffectTypeHook PROC
    TRACE_ONCE "dataLint effect type (0x65BC56)"
    invoke UhcLintEffect, edi
    push 512h
    jmp effectTypeNext
UhcLintEffectTypeHook ENDP

END
```

## customHotkeyContexts

Contract: [customHotkeyContexts](../porting-to-another-dll.md#customhotkeycontexts).

Sites: `HotkeyTipStringFree` `0x4010CA` (6 B), `HotkeyTipStringNew` `0x401A12` (6 B), `HotkeyTipStringNarrow` `0x402733` (6 B), `HotkeyTipListAdd` `0x467722` (6 B), `HotkeyFindContext` `0x5C16AB` (63 B), `HotkeyFindCall` `0x5C1778` (10 B), `HotkeyRegisterContext` `0x628FC0` (47 B), `HotkeyTrainerBuildFlag` `0x64A034` (7 B), `HotkeyTrainerQualified` `0x64A05A` (4 B), `HotkeyDeactivateLast` `0x79F1A5` (7 B), `HotkeyUnitContext` `0x79F897` (14 B), `HotkeyUnitActivate` `0x79F9BF` (38 B), `HotkeyTipBuildMiss` `0x8F90FC` (6 B), `HotkeyTipListDone` `0x8F9696` (6 B), `HotkeyDeactivateById` `0xAB397F` (14 B), `HotkeyTipLookup` `0xAB481D` (6 B).

### src/features/hotkeys.cpp

```cpp
// customHotkeyContexts: unit hotkeys for buildings (and other trainers) the exe does not know.
//
// Every <keymapdata> of DefaultKeyMapY.xml belongs to a named <context>. Stock knows a fixed list
// of 123 context names (FUN_005D7948; 35 of them are the unit contexts TownCenterAccel ..
// WonderAccel, at layer 5), and FUN_005C16EA drops every keymap entry whose context is not on
// that list. Which context a selected building turns on comes from a hardcoded proto table
// ([proto+178h], written by FUN_005C13C5); the selection code switches off only the 35 stock
// names (FUN_0079EF9C), and a selected non-building with a <Train> list only ever turns on
// BuildAccel (selection chunk 0x649FA4).
//
// With this key, a keymap context named <ProtoName>Accel that the exe does not know is registered
// while the keymap is applied (layer 5, like the stock unit contexts), so its entries are bound
// instead of dropped. Selecting a unit of that proto turns that context on instead of the stock
// one when the unit enters a hotkey context at all: a building with a <Train> list, a fire pit,
// a unit with the EnterHotkeyContext flag, or (through the hook at 0x64A034) a non-building with
// a <Train> list. Other units (a soldier, a hero) never enter one, so their context, although
// registered, stays off; give them EnterHotkeyContext. The selection code
// switches it off with the stock ones. A stock context is never redirected, so with the stock
// keymap nothing changes. UI only: a hotkey issues the same command as a click.
//
// The letter in a button's tooltip comes from FUN_008F8F5E, which looks tis("Proto") up in a list of
// names written in the exe (the 36 unit contexts and BuildAccel), and a building's trainInSelected or
// tis in BuildAccel only. An added context is on neither, so its entries worked with no letter
// showing. The two hooks there add them to the search. The hooks are in hooks/hotkey_hooks.asm.
#include <windows.h>

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"

namespace {

// Engine layout (docs/engine-symbols.md, "Hotkey contexts").
constexpr std::uint32_t kUiGlobal = 0x00C66244;  // [[ui+74h]+34h] = the context manager
constexpr std::int32_t kContextMissing = 3;      // 0x5C16AB: 0 found, 3 unknown name
constexpr std::int32_t kUnitContextLayer = 5;    // the layer of the 35 stock unit contexts
constexpr std::int32_t kContextLimit = 255;      // every context set is 255 bits: IDs 0..254
// Context IDs are dense ([manager+34h] is the next one) and the game registers some at run time
// too (0x5D3B1D, 0x62CB43; how many after the keymap pass is not measured): leave it this many,
// so that ours alone never push one of its IDs past the sets.
constexpr std::int32_t kReservedIds = 32;
constexpr char kSuffix[] = "Accel";
constexpr std::size_t kSuffixLength = sizeof(kSuffix) - 1;

// thiscall functions of the context manager, called as fastcall with an unused EDX.
using FindContextFn = std::int32_t(__fastcall*)(void* manager, void* unusedEdx, const void* name,
                                                std::int32_t* record);
using RegisterContextFn = std::int32_t(__fastcall*)(void* manager, void* unusedEdx, const char* name,
                                                    std::int32_t layer);
using DeactivateByNameFn = std::int32_t(__fastcall*)(void* manager, void* unusedEdx, const char* name,
                                                     std::int32_t flag);
using DeactivateByIdFn = std::int32_t(__fastcall*)(void* manager, void* unusedEdx, std::int32_t id,
                                                   std::int32_t flag);

// Find by BString name: writes {id, layer} to record; 0 found, 3 unknown (ret 8).
const auto kFindContext = reinterpret_cast<FindContextFn>(0x005C16AB);
// Register a name: its ID is [manager+34h]; 0 on success, 2 if the name exists (ret 8).
const auto kRegisterContext = reinterpret_cast<RegisterContextFn>(0x00628FC0);
// Switch a context off, by name or by ID (ret 8).
const auto kDeactivateByName = reinterpret_cast<DeactivateByNameFn>(0x004421F3);
const auto kDeactivateById = reinterpret_cast<DeactivateByIdFn>(0x00AB397F);

// The hotkey text of a tooltip: the two commands of a building, kept as BStrings by FUN_008F8F5E.
constexpr std::uint32_t kTipTrainCommand = 0x00D986C0;  // trainInSelected("Proto")
constexpr std::uint32_t kTipTisCommand = 0x00D986BC;    // tis("Proto")
constexpr std::uint32_t kTipKeys = 0x00D986C4;          // the list of keys found

using TipLookupFn = std::int32_t(__fastcall*)(void* manager, void* unusedEdx, const char* command,
                                              const char* context, void* keys, bool firstOnly);
using ListAddFn = std::int32_t(__fastcall*)(void* list, void* unusedEdx, const void* text);
using StringNewFn = void*(__fastcall*)(void* text, void* unusedEdx, const wchar_t* wide);
using StringFreeFn = void(__fastcall*)(void* text);
using StringNarrowFn = const char*(__fastcall*)(const void* text);
const auto kTipLookup = reinterpret_cast<TipLookupFn>(0x00AB481D);
const auto kListAdd = reinterpret_cast<ListAddFn>(0x00467722);
const auto kStringNew = reinterpret_cast<StringNewFn>(0x00401A12);
const auto kStringFree = reinterpret_cast<StringFreeFn>(0x004010CA);
const auto kStringNarrow = reinterpret_cast<StringNarrowFn>(0x00402733);

struct AddedContext {
  std::string proto;  // the context name without "Accel"
  std::string name;   // the context name as the keymap spells it
  std::wstring wide;  // the same, for the game's strings
  std::int32_t id;
  bool trainerLogged;  // "log": the non-building line was written for this proto
};

// Written only by the keymap hook and read by the selection hooks, all on the game's UI thread;
// reserved when the feature is applied, so a push_back never moves the entries.
std::vector<AddedContext> g_added;
std::vector<std::string> g_refused;  // names already logged as not registered
void* g_manager = nullptr;           // the context manager the IDs in g_added belong to
bool g_log = false;                  // "customHotkeyContexts log": log every switch
std::vector<std::wstring> g_tipContexts;  // AddTooltipKeyContext's names, searched after every other context
bool g_tipListHooked = false;             // the jmp at 0x8F9696 is written
std::int32_t g_lastUnit = -1;        // "log": the last unit and context logged
std::int32_t g_lastContext = -1;
const void* g_lastWorld = nullptr;   // "log": the game those two belong to
std::uint32_t g_lastStep = 0;

template <typename T>
T Field(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

void* ContextManager() {
  const void* ui = *reinterpret_cast<void* const*>(kUiGlobal);
  const void* inner = ui == nullptr ? nullptr : Field<const void*>(ui, 0x74);
  return inner == nullptr ? nullptr : Field<void*>(inner, 0x34);
}

// A keymap entry's context is a BString: its first field is the UTF-16 text. Narrowed with the
// ANSI code page, as the game's own conversion (0x402733) does.
std::string Narrow(const void* name) {
  const wchar_t* text = Field<const wchar_t*>(name, 0);
  if (text == nullptr || *text == L'\0') {
    return {};
  }
  const int size = WideCharToMultiByte(CP_ACP, 0, text, -1, nullptr, 0, nullptr, nullptr);
  if (size <= 1) {
    return {};
  }
  std::string narrow(static_cast<std::size_t>(size), '\0');
  if (WideCharToMultiByte(CP_ACP, 0, text, -1, narrow.data(), size, nullptr, nullptr) != size) {
    return {};
  }
  narrow.resize(static_cast<std::size_t>(size - 1));
  return narrow;
}

bool IsProtoContextName(const std::string& name) {
  return name.size() > kSuffixLength && _stricmp(name.c_str() + name.size() - kSuffixLength, kSuffix) == 0;
}

// True the first time a name is refused, so each refusal is logged once.
bool FirstRefusal(const std::string& name) {
  for (const std::string& refused : g_refused) {
    if (_stricmp(refused.c_str(), name.c_str()) == 0) {
      return false;
    }
  }
  g_refused.push_back(name);
  return true;
}

// The added context of a proto (database or player proto: the name is at +10h), or nullptr.
AddedContext* ContextOf(const void* proto) {
  if (proto == nullptr || g_added.empty() || ContextManager() != g_manager) {
    return nullptr;
  }
  const char* name = Field<const char*>(proto, 0x10);
  if (name == nullptr) {
    return nullptr;
  }
  for (AddedContext& added : g_added) {
    if (_stricmp(added.proto.c_str(), name) == 0) {
      return &added;
    }
  }
  return nullptr;
}

}  // namespace

extern "C" {

// Called instead of the find at 0x5C1778, for each keymap entry: the stock find, and, when the
// context is unknown and named <ProtoName>Accel, a registration and a second find, so the entry
// is bound instead of dropped. Same frame as the stock thiscall (ret 8).
std::int32_t __fastcall UhcHotkeyFindContext(void* manager, void*, const void* name, std::int32_t* record) {
  const std::int32_t found = kFindContext(manager, nullptr, name, record);
  if (found != kContextMissing || manager == nullptr || name == nullptr || record == nullptr) {
    return found;
  }
  const std::string context = Narrow(name);
  if (!IsProtoContextName(context)) {
    return found;  // stock: the entry is dropped
  }
  if (manager != g_manager) {
    g_added.clear();
    g_refused.clear();
    g_manager = manager;
  }
  const std::int32_t next = Field<std::int32_t>(manager, 0x34);
  if (next < 0 || next >= kContextLimit - kReservedIds) {
    if (FirstRefusal(context)) {
      uhc::Log(L"customHotkeyContexts: %d contexts are registered; keymap context %hs not registered, its "
               L"entries are dropped (the last %d of the 255 context IDs stay free for the game)",
               next, context.c_str(), kReservedIds);
    }
    return found;
  }
  if (kRegisterContext(manager, nullptr, context.c_str(), kUnitContextLayer) != 0) {
    if (FirstRefusal(context)) {
      uhc::Log(L"customHotkeyContexts: the game refused to register keymap context %hs; its entries are "
               L"dropped",
               context.c_str());
    }
    return found;
  }
  const std::int32_t again = kFindContext(manager, nullptr, name, record);
  if (again != 0 || record[0] != next) {
    uhc::Log(L"customHotkeyContexts: keymap context %hs was registered as %d but found as %d (result %d); "
             L"no unit enters it",
             context.c_str(), next, record[0], again);
    return again;
  }
  g_added.push_back({context.substr(0, context.size() - kSuffixLength), context,
                     std::wstring(Field<const wchar_t*>(name, 0)), next, false});
  uhc::Log(L"customHotkeyContexts: registered keymap context %hs as context %d", context.c_str(), next);
  return again;
}

// Called instead of the last deactivation at 0x79F1A5 (WonderAccel): the stock call, then every
// added context, with the same flag. Same frame as the stock thiscall (ret 8).
std::int32_t __fastcall UhcHotkeyDeactivateAll(void* manager, void*, const char* name, std::int32_t flag) {
  const std::int32_t result = kDeactivateByName(manager, nullptr, name, flag);
  if (manager != nullptr && manager == g_manager) {
    for (const AddedContext& added : g_added) {
      kDeactivateById(manager, nullptr, added.id, flag);
    }
  }
  return result;
}

// From the hook at 0x8F9696: the added contexts join the names a proto's tooltip key is looked up in, then the
// contexts another key asked for (AddTooltipKeyContext: showButtonHotkeys' "game").
void __stdcall UhcHotkeyTipAddContexts(void* list) {
  if (g_manager != nullptr && ContextManager() == g_manager) {
    for (const AddedContext& added : g_added) {
      void* text = nullptr;
      kStringNew(&text, nullptr, added.wide.c_str());
      kListAdd(list, nullptr, &text);
      kStringFree(&text);
    }
  }
  for (const std::wstring& name : g_tipContexts) {
    void* text = nullptr;
    kStringNew(&text, nullptr, name.c_str());
    kListAdd(list, nullptr, &text);
    kStringFree(&text);
  }
}

// From the hook at 0x8F90FC, a Building's key not found in BuildAccel: the same two commands in the
// added contexts. Above 0 when one was found, with the key in the list the stock code reads.
std::int32_t __stdcall UhcHotkeyTipFindBuild() {
  void* manager = ContextManager();
  if (manager == nullptr || manager != g_manager) {
    return 0;
  }
  void* keys = reinterpret_cast<void*>(kTipKeys);
  for (const AddedContext& added : g_added) {
    for (const std::uint32_t command : {kTipTrainCommand, kTipTisCommand}) {
      const char* text = kStringNarrow(reinterpret_cast<const void*>(command));
      const std::int32_t found = kTipLookup(manager, nullptr, text, added.name.c_str(), keys, true);
      if (found > 0) {
        return found;
      }
    }
  }
  return 0;
}

void* g_uhcHotkeyFindContext = reinterpret_cast<void*>(&UhcHotkeyFindContext);
void* g_uhcHotkeyDeactivateAll = reinterpret_cast<void*>(&UhcHotkeyDeactivateAll);

// From the hook at 0x79F897: the context the selected unit turns on, if its proto has an added
// one; -1 keeps the stock [proto+178h]. proto is the unit's database proto.
std::int32_t __stdcall UhcHotkeyContextFor(const char* proto, const char* unit) {
  const AddedContext* added = ContextOf(proto);
  if (added == nullptr) {
    return -1;
  }
  if (g_log && unit != nullptr) {
    // Unit IDs start again in every game: a new world, or a step count [world+F8h] that went
    // back, forgets the last line.
    const char* game = *reinterpret_cast<const char* const*>(0x00C66234);
    const void* world = game == nullptr ? nullptr : Field<const void*>(game, 0x13C);
    const std::uint32_t step = world == nullptr ? 0 : Field<std::uint32_t>(world, 0xF8);
    if (world != g_lastWorld || step < g_lastStep) {
      g_lastUnit = -1;
      g_lastContext = -1;
    }
    g_lastWorld = world;
    g_lastStep = step;
    const std::int32_t unitId = Field<std::int32_t>(unit, 0x10);
    if (unitId != g_lastUnit || added->id != g_lastContext) {
      g_lastUnit = unitId;
      g_lastContext = added->id;
      uhc::Log(L"customHotkeyContexts: unit %d (%hs) selected: hotkey context %hs (%d) instead of stock "
               L"context %d",
               unitId, added->proto.c_str(), added->name.c_str(), added->id, Field<std::int32_t>(proto, 0x178));
    }
  }
  return added->id;
}

// From the hook at 0x64A034, for a selected non-building with a <Train> list: true if its proto
// has an added context, so it enters that context like a building.
bool __stdcall UhcHotkeyTrainerHasContext(const char* unit) {
  AddedContext* added = unit == nullptr ? nullptr : ContextOf(Field<const char*>(unit, 0x5C));
  if (added == nullptr) {
    return false;
  }
  if (g_log && !added->trainerLogged) {
    added->trainerLogged = true;
    uhc::Log(L"customHotkeyContexts: unit %d (%hs) is not a building: units of this proto enter hotkey "
             L"context %hs (%d) instead of BuildAccel (logged once per proto)",
             Field<std::int32_t>(unit, 0x10), added->proto.c_str(), added->name.c_str(), added->id);
  }
  return true;
}

void UhcHotkeyFindContextHook();
void UhcHotkeyContextHook();
void UhcHotkeyDeactivateHook();
void UhcHotkeyTrainerHook();
void UhcHotkeyTipListHook();
void UhcHotkeyTipBuildHook();
}

namespace uhc {

Outcome ApplyCustomHotkeyContexts(const Config& config) {
  const Config::Args* args = config.First("customHotkeyContexts");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  bool log = false;
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      log = true;
    } else {
      Log(L"customHotkeyContexts: unexpected argument %hs (expected: [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll("customHotkeyContexts",
                 {&sites::kHotkeyFindCall, &sites::kHotkeyFindContext, &sites::kHotkeyRegisterContext,
                  &sites::kHotkeyUnitContext, &sites::kHotkeyUnitActivate, &sites::kHotkeyDeactivateLast,
                  &sites::kHotkeyDeactivateById, &sites::kHotkeyTrainerBuildFlag,
                  &sites::kHotkeyTrainerQualified, &sites::kHotkeyTipListDone, &sites::kHotkeyTipBuildMiss,
                  &sites::kHotkeyTipLookup, &sites::kHotkeyTipListAdd, &sites::kHotkeyTipStringNew,
                  &sites::kHotkeyTipStringFree, &sites::kHotkeyTipStringNarrow})) {
    return Outcome::kFailed;
  }
  g_log = log;
  g_added.reserve(kContextLimit);
  // Switch-off first and the trainer path last: if a later write failed, what is already written
  // still leaves every context consistent (registered but never on, or on and switched off).
  if (!WriteCall(sites::kHotkeyDeactivateLast.va, reinterpret_cast<const void*>(&UhcHotkeyDeactivateHook)) ||
      !WriteCall(sites::kHotkeyFindCall.va, reinterpret_cast<const void*>(&UhcHotkeyFindContextHook)) ||
      !WriteJmp(sites::kHotkeyUnitContext.va, reinterpret_cast<const void*>(&UhcHotkeyContextHook), 6) ||
      !WriteJmp(sites::kHotkeyTrainerBuildFlag.va, reinterpret_cast<const void*>(&UhcHotkeyTrainerHook), 5) ||
      !(g_tipListHooked || WriteJmp(sites::kHotkeyTipListDone.va, reinterpret_cast<const void*>(&UhcHotkeyTipListHook), 6)) ||
      !WriteJmp(sites::kHotkeyTipBuildMiss.va, reinterpret_cast<const void*>(&UhcHotkeyTipBuildHook), 6)) {
    return Outcome::kFailed;
  }
  g_tipListHooked = true;
  Log(L"customHotkeyContexts: a keymap context named <ProtoName>Accel that the game does not know becomes "
      L"that proto's hotkey context%ls",
      log ? L", every switch logged" : L"");
  return Outcome::kApplied;
}

bool AddTooltipKeyContext(const char* feature, const wchar_t* name) {
  if (!g_tipListHooked) {
    if (!VerifyAll(feature, {&sites::kHotkeyTipListDone, &sites::kHotkeyTipListAdd, &sites::kHotkeyTipStringNew,
                             &sites::kHotkeyTipStringFree}) ||
        !WriteJmp(sites::kHotkeyTipListDone.va, reinterpret_cast<const void*>(&UhcHotkeyTipListHook), 6)) {
      return false;
    }
    g_tipListHooked = true;
  }
  g_tipContexts.emplace_back(name);
  return true;
}

}  // namespace uhc
```

### src/hooks/hotkey_hooks.asm

```asm
; Hooks for customHotkeyContexts (features/hotkeys.cpp). Two replace a stock call (written as a
; call to the hook, which returns to the stock return address); two are entered through a jmp and
; leave through an explicit jmp to a verified continuation (docs/engine-symbols.md, "Hotkey
; contexts").
.686
.model flat, c
option casemap :none

include common.inc

UhcHotkeyContextFor PROTO STDCALL dbProto:DWORD, unit:DWORD
UhcHotkeyTrainerHasContext PROTO STDCALL unit:DWORD
UhcHotkeyTipAddContexts PROTO STDCALL list:DWORD
UhcHotkeyTipFindBuild PROTO STDCALL

EXTERNDEF g_uhcHotkeyFindContext:DWORD      ; int fastcall(manager, -, name, record), ret 8
EXTERNDEF g_uhcHotkeyDeactivateAll:DWORD    ; int fastcall(manager, -, name, flag), ret 8

.data
unitContextNext     dd 0079F89Dh    ; test edi,edi / jge 79F9BFh: turn context EDI on
trainerQualified    dd 0064A05Ah    ; mov bl,1 / mov edi,esi: the unit enters its own context
trainerNext         dd 0064A05Ch    ; mov edi,esi: the target of the stock jmp after the stolen mov
tipListNext         dd 008F969Ch    ; mov eax,[edx+74h]: the context list is done
tipBuildFound       dd 008F9102h    ; a key was found: its text goes out
tipBuildMissing     dd 008F96AFh    ; no key: return false

.code

; Called by the call at 0x5C1778 in FUN_005C16EA (applies DefaultKeyMapY.xml), which called
; 0x5C16AB: find the entry's context, thiscall(manager, &entry->Context, &record), ret 8. ECX =
; the manager and the arguments are in place, so the fastcall wrapper takes the frame as its own
; and returns to 0x5C177D (cmp eax,3 / je: 3 drops the entry). EAX, ECX and EDX are not preserved
; by the stock call either.
UhcHotkeyFindContextHook PROC
    TRACE_ONCE "customHotkeyContexts (0x5C1778)"
    jmp g_uhcHotkeyFindContext
UhcHotkeyFindContextHook ENDP

; Called by the call at 0x79F1A5 in FUN_0079EF9C (switches off the 35 stock unit contexts before a
; selection turns one on), which called 0x4421F3 for "WonderAccel": thiscall(manager, name, flag),
; ret 8. As above, the wrapper takes the frame and returns to 0x79F1AA (pop esi / ret); ESI is
; callee-saved in the wrapper.
UhcHotkeyDeactivateHook PROC
    TRACE_ONCE "customHotkeyContexts (0x79F1A5)"
    jmp g_uhcHotkeyDeactivateAll
UhcHotkeyDeactivateHook ENDP

; Replaces mov edi,[esi+178h] at 0x79F897 in FUN_0079F851, which turns on the selected unit's
; context. ESI = the unit's database proto ([proto+178h] = its context from the stock proto table,
; -1 = none), EBP = the unit; EDI was saved by the push just before. A proto with an added
; <ProtoName>Accel context gets that one instead. The continuation sets the flags it reads
; (test edi,edi), and EAX, ECX and EDX are reloaded on both of its paths.
UhcHotkeyContextHook PROC
    TRACE_ONCE "customHotkeyContexts (0x79F897)"
    push ebp
    push esi
    call UhcHotkeyContextFor        ; -> the added context's ID, or -1
    test eax, eax
    jl stock
    mov edi, eax
    jmp unitContextNext
stock:
    mov edi, dword ptr [esi+178h]   ; stolen 0x79F897
    jmp unitContextNext
UhcHotkeyContextHook ENDP

; Replaces mov byte ptr [esp+13h],1 at 0x64A034 in the selection chunk 0x649FA4. A selected unit
; with a <Train> list that is not a Building only sets that byte ("turn BuildAccel on") and never
; enters a context of its own; a Building takes 0x64A05A (BL = 1: call FUN_0079F851 with EDI =
; this unit). ESI = the unit. A unit whose proto has an added context takes the Building path
; (without BuildAccel); any other unit runs the stock code. Also reached from 0x64A027 (no proto),
; where the C++ test is false. EAX, ECX and EDX are reloaded after both continuations, and no flag
; is read before an instruction there sets it.
UhcHotkeyTrainerHook PROC
    TRACE_ONCE "customHotkeyContexts (0x64A034)"
    push esi
    call UhcHotkeyTrainerHasContext ; -> AL = 1 if its proto has an added context
    test al, al
    jne qualifies
    mov byte ptr [esp+13h], 1       ; stolen 0x64A034: turn BuildAccel on
    jmp trainerNext                 ; as the stock jmp 64A05Ch at 0x64A039
qualifies:
    jmp trainerQualified
UhcHotkeyTrainerHook ENDP

; Replaces mov edx,[0C66244h] at 0x8F9696 in FUN_008F8F5E, which writes the hotkey text of a proto's
; tooltip. The function builds a list of the 37 stock context names at [esp+18h] and looks the unit's
; tis("name") up in each. The added contexts join that list here, after the stock names, so a stock
; mapping is found first. EDX is what the stolen read loads, and nothing else is live but the
; callee-saved registers.
UhcHotkeyTipListHook PROC
    TRACE_ONCE "customHotkeyContexts tooltip (0x8F9696)"
    lea eax, [esp+18h]
    push eax
    call UhcHotkeyTipAddContexts
    mov edx, dword ptr ds:[0C66244h]    ; stolen 0x8F9696
    jmp tipListNext
UhcHotkeyTipListHook ENDP

; Replaces jle 8F96AFh at 0x8F90FC. A proto with the Building bit is looked up in BuildAccel only.
; With no key there, the added contexts are tried. The flags are those of the stock test eax,eax.
UhcHotkeyTipBuildHook PROC
    jg found
    TRACE_ONCE "customHotkeyContexts tooltip, building (0x8F90FC)"
    call UhcHotkeyTipFindBuild
    test eax, eax
    jg found
    jmp tipBuildMissing
found:
    jmp tipBuildFound
UhcHotkeyTipBuildHook ENDP

END
```

## showButtonHotkeys

Contract: [showButtonHotkeys](../porting-to-another-dll.md#showbuttonhotkeys).

Sites: `BStringFree` `0x4010CA` (31 B), `BStringFromWide` `0x401A12` (40 B), `HotkeyGadgetDraw` `0x443036` (13 B), `HotkeyCmdButton` `0x4625C4` (22 B), `HotkeyKeyText` `0x7F0224` (10 B), `HotkeyNativeButton` `0x9AE06E` (22 B), `HotkeyRouteButton` `0x9B7EB0` (22 B), `HotkeyButtonDrawSlot` `0xB90A40` (4 B).

### src/features/buttonhotkeys.cpp

```cpp
// showButtonHotkeys: the hotkey of each train and build button, in its top-left corner.
//
// The key is the one the button's tooltip shows: the game caches one key text per proto (FUN_007EF89E, filled by
// FUN_008F8F5E from the applied keymap, so the mod's DefaultKeyMapY.xml and the player's remaps, and reset when the
// keymap is applied again) and the train and build rollovers read it with 0x7F0224. The tooltip lookup searches a
// fixed list of contexts; the context "game" joins that list here (hotkeys.cpp, AddTooltipKeyContext), so
// a Settler key bound only there is found too, in the tooltip as on the button.
//
// Which buttons: the command panel FUN_0046188E (normal and minimised UI), the native panel FUN_009ACAF4 and the
// trade route panel FUN_009B687E each set a button's click command and then its shift-click; between the two (EDI
// the button, hooks/buttonhotkeys_hooks.asm) the click is read: trainInSelectedByID(<proto>, 1) or
// uiBuildMode(<proto>) gets that proto's key, anything else none.
//
// The drawing: a button gadget (type "button", vtable 0xB90A30) draws through its slot +10h, the gadget draw
// 0x443036 (its picture, then its text drawable [g+140h], then its children). The slot points here: the stock
// draw, then, for a button with a key, a text drawable of our own (one per button, made by the UI manager as the
// button makes its text) at the button's top-left corner [g+30h], [g+34h]. UI only.
#include <windows.h>

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <string>
#include <unordered_map>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game: +140h database
constexpr std::uint32_t kUiGlobal = 0x00C66244;    // [ui+44h] the gadget manager
constexpr std::uint32_t kFontGlobal = 0x00C66044;  // [x]+8DECh the font manager
constexpr std::uint32_t kStockDraw = 0x00443036;

using DrawFn = void(__fastcall*)(char* gadget, void* unusedEdx);
using KeyTextFn = void**(__fastcall*)(char* database, void* unusedEdx, std::int32_t protoId);
using StringNewFn = void*(__fastcall*)(void* text, void* unusedEdx, const wchar_t* wide);
using StringFreeFn = void(__fastcall*)(void* text);
using SetTextFn = void(__fastcall*)(void* drawable, void* unusedEdx, void* text);
using SetColourFn = void(__fastcall*)(void* drawable, void* unusedEdx, const float* rgb);
using FontFn = void*(__fastcall*)(void* fonts, void* unusedEdx, void* name, std::int32_t size);
// Virtual calls (thiscall through the vtable), as fastcall with an unused EDX.
using MakeFn = void*(__fastcall*)(void* manager, void* unusedEdx, std::int32_t kind);
using ReleaseFn = void(__fastcall*)(void* manager, void* unusedEdx, void* drawable);
using FlagFn = void(__fastcall*)(void* drawable, void* unusedEdx, std::int32_t flag);
using SizeFn = void(__fastcall*)(void* drawable, void* unusedEdx, const std::int32_t* size);
using PlaceFn = void(__fastcall*)(void* drawable, void* unusedEdx, const std::int32_t* point, std::int32_t layer,
                                  std::int32_t zero);

const auto kDraw = reinterpret_cast<DrawFn>(kStockDraw);
const auto kKeyText = reinterpret_cast<KeyTextFn>(0x007F0224);
const auto kStringNew = reinterpret_cast<StringNewFn>(0x00401A12);
const auto kStringFree = reinterpret_cast<StringFreeFn>(0x004010CA);
const auto kSetText = reinterpret_cast<SetTextFn>(0x00593DA0);
const auto kSetColour = reinterpret_cast<SetColourFn>(0x005BF372);
const auto kFont = reinterpret_cast<FontFn>(0x0058EBA5);

template <typename T>
T Field(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

template <typename Fn>
Fn Virtual(const void* object, std::uint32_t slot) {
  return reinterpret_cast<Fn>(Field<void*>(Field<const void*>(object, 0), slot));
}

struct Button {
  std::int32_t handle = 0;    // [gadget+0Ch] when the key was set: a new gadget at the same address differs
  std::wstring key;           // the text to show; empty: none
  void* drawable = nullptr;   // ours, made on the first draw
  std::wstring shown;         // the text the drawable holds
};

std::unordered_map<const char*, Button> g_buttons;  // by gadget; the game's main thread only
bool g_log = false;
bool g_loggedDraw = false;
bool g_loggedKey = false;
std::wstring g_fontName = L"Arial Outlined";
std::int32_t g_fontSize = 12;
void* g_font = nullptr;  // the font the drawables use (null: the drawable's own)
bool g_fontLooked = false;

void* Manager() {
  const char* ui = *reinterpret_cast<const char* const*>(kUiGlobal);
  return ui == nullptr ? nullptr : Field<void*>(ui, 0x44);
}

// "shift-control-a" -> "S-C-A"; "q" -> "Q"; "f1" -> "F1"; "-" -> "-".
std::wstring Format(const wchar_t* event) {
  std::wstring text = event;
  std::wstring prefix;
  for (;;) {
    std::size_t dash = text.find(L'-');
    if (dash == std::wstring::npos || dash == 0 || dash + 1 >= text.size()) {
      break;
    }
    const std::wstring head = text.substr(0, dash);
    if (_wcsicmp(head.c_str(), L"shift") == 0) {
      prefix += L"S-";
    } else if (_wcsicmp(head.c_str(), L"control") == 0 || _wcsicmp(head.c_str(), L"ctrl") == 0) {
      prefix += L"C-";
    } else if (_wcsicmp(head.c_str(), L"alt") == 0) {
      prefix += L"A-";
    } else {
      break;
    }
    text = text.substr(dash + 1);
  }
  if (text.size() > 3) {
    text.resize(3);  // a named key (space, numpad1): its first three letters
  }
  for (wchar_t& c : text) {
    c = static_cast<wchar_t>(std::towupper(c));
  }
  return prefix + text;
}

// The proto of a train or build command, or -1.
std::int32_t ProtoOf(const char* click) {
  static const char* const kCommands[] = {"trainInSelectedByID(", "uiBuildMode("};
  for (const char* command : kCommands) {
    const std::size_t length = std::strlen(command);
    if (std::strncmp(click, command, length) == 0) {
      char* end = nullptr;
      const long value = std::strtol(click + length, &end, 10);
      return end != click + length ? static_cast<std::int32_t>(value) : -1;
    }
  }
  return -1;
}

std::wstring KeyOf(std::int32_t proto) {
  char* game = *reinterpret_cast<char**>(kGameGlobal);
  char* database = game == nullptr ? nullptr : Field<char*>(game, 0x140);
  if (database == nullptr || proto < 0) {
    return {};
  }
  void** text = kKeyText(database, nullptr, proto);
  const wchar_t* event = text == nullptr ? nullptr : static_cast<const wchar_t*>(*text);
  return event == nullptr || *event == L'\0' ? std::wstring() : Format(event);
}

void Release(Button& button) {
  void* manager = Manager();
  if (button.drawable != nullptr && manager != nullptr) {
    Virtual<ReleaseFn>(manager, 0x18)(manager, nullptr, button.drawable);
  }
  button.drawable = nullptr;
  button.shown.clear();
}

void* Font() {
  if (!g_fontLooked) {
    g_fontLooked = true;
    const char* fonts = *reinterpret_cast<const char* const*>(kFontGlobal);
    if (fonts != nullptr) {
      void* name = nullptr;
      kStringNew(&name, nullptr, g_fontName.c_str());
      g_font = kFont(const_cast<char*>(fonts) + 0x8DEC, nullptr, &name, g_fontSize);
      kStringFree(&name);
    }
    uhc::Log(L"showButtonHotkeys: font %ls %d: %ls", g_fontName.c_str(), g_fontSize,
             g_font != nullptr ? L"found" : L"not found, the drawable's own font");
  }
  return g_font;
}

void Show(char* gadget, Button& button) {
  void* manager = Manager();
  if (manager == nullptr) {
    return;
  }
  if (button.drawable == nullptr) {
    button.drawable = Virtual<MakeFn>(manager, 0x14)(manager, nullptr, 1);
    if (button.drawable == nullptr) {
      return;
    }
    void* font = Font();
    if (font != nullptr) {
      *reinterpret_cast<void**>(static_cast<char*>(button.drawable) + 0x6C) = font;
    }
    static const float kWhite[3] = {1.0f, 1.0f, 1.0f};
    kSetColour(button.drawable, nullptr, kWhite);
    for (const std::int32_t flag : {0x06, 0x07, 0x0C, 0x0D, 0x23, 0x24}) {
      Virtual<FlagFn>(button.drawable, 0x2C)(button.drawable, nullptr, flag);  // no centring, no wrap
    }
  }
  const std::int32_t x0 = Field<std::int32_t>(gadget, 0x30);
  const std::int32_t y0 = Field<std::int32_t>(gadget, 0x34);
  const std::int32_t width = Field<std::int32_t>(gadget, 0x40) - x0;
  const std::int32_t height = Field<std::int32_t>(gadget, 0x44) - y0;
  // The drawable centres its text in its size, so the size is the text's own box: on a 58 x 43 px button
  // (1920 x 1080) about 10 px per character and 16 px high, placed 3 px from the left and 1 px from the top so that
  // the letter sits where the approved mock-up has it (5 and 3 px in).
  const std::int32_t boxWidth = (height * 10 * static_cast<std::int32_t>(button.key.size()) + height * 4 + 21) / 43;
  const std::int32_t boxHeight = (height * 16 + 21) / 43;
  if (button.shown != button.key) {
    void* text = nullptr;
    kStringNew(&text, nullptr, button.key.c_str());
    kSetText(button.drawable, nullptr, &text);
    kStringFree(&text);
    button.shown = button.key;
    const std::int32_t size[3] = {boxWidth, boxHeight, 0};
    Virtual<SizeFn>(button.drawable, 0x10)(button.drawable, nullptr, size);
  }
  const std::int32_t point[3] = {x0 + (width * 3 + 29) / 58, y0 + (height + 21) / 43, 0};
  Virtual<PlaceFn>(button.drawable, 0x18)(button.drawable, nullptr, point, Field<std::int32_t>(gadget, 0x110), 0);
}

}  // namespace

extern "C" void __stdcall UhcHotkeyButton(const char* gadget, const char* click) {
  if (gadget == nullptr || click == nullptr) {
    return;
  }
  const std::int32_t proto = ProtoOf(click);
  std::wstring key = proto >= 0 ? KeyOf(proto) : std::wstring();
  auto found = g_buttons.find(gadget);
  if (key.empty()) {
    if (g_log && proto >= 0 && (found == g_buttons.end() || !found->second.key.empty())) {
      uhc::Log(L"showButtonHotkeys: button %d, %hs: no key", Field<std::int32_t>(gadget, 0x0C), click);
    }
    if (found != g_buttons.end()) {
      found->second.key.clear();
    }
    return;
  }
  Button& button = found != g_buttons.end() ? found->second : g_buttons[gadget];
  const std::int32_t handle = Field<std::int32_t>(gadget, 0x0C);
  if (button.handle != handle) {
    button.handle = handle;
    button.drawable = nullptr;  // a gadget of a rebuilt panel: the old drawable went with the old UI
    button.shown.clear();
  }
  if (g_log && button.key != key) {
    uhc::Log(L"showButtonHotkeys: button %d, %hs: %ls", handle, click, key.c_str());
  }
  if (!g_loggedKey) {
    g_loggedKey = true;
    uhc::Log(L"showButtonHotkeys: first key: %hs -> %ls", click, key.c_str());
  }
  button.key = std::move(key);
}

// The button vtable's slot +10h: thiscall(gadget), no arguments.
extern "C" void __fastcall UhcHotkeyDraw(char* gadget, void* unusedEdx) {
  kDraw(gadget, unusedEdx);
  if (g_buttons.empty() || (Field<std::uint8_t>(gadget, 0xA4) & 2) == 0) {
    return;
  }
  const auto found = g_buttons.find(gadget);
  if (found == g_buttons.end() || found->second.key.empty() ||
      found->second.handle != Field<std::int32_t>(gadget, 0x0C)) {
    return;
  }
  if (!g_loggedDraw) {
    g_loggedDraw = true;
    uhc::Log(L"hook reached: showButtonHotkeys draw (vtable 0xB90A30 +10h)");
  }
  Show(gadget, found->second);
}

extern "C" void UhcHotkeyCmdHook();
extern "C" void UhcHotkeyNativeHook();
extern "C" void UhcHotkeyRouteHook();

namespace uhc {

Outcome ApplyShowButtonHotkeys(const Config& config) {
  const Config::Args* args = config.First("showButtonHotkeys");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      g_log = true;
    } else if (arg != "1") {
      Log(L"showButtonHotkeys: unexpected argument %hs (expected: [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll("showButtonHotkeys",
                 {&sites::kHotkeyCmdButton, &sites::kHotkeyNativeButton, &sites::kHotkeyRouteButton,
                  &sites::kHotkeyButtonDrawSlot, &sites::kHotkeyGadgetDraw, &sites::kHotkeyKeyText,
                  &sites::kBStringFromWide, &sites::kBStringFree})) {
    return Outcome::kFailed;
  }
  if (!AddTooltipKeyContext("showButtonHotkeys", L"game")) {
    return Outcome::kFailed;
  }
  if (!WriteDword(sites::kHotkeyButtonDrawSlot.va,
                  static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&UhcHotkeyDraw))) ||
      !WriteJmp(sites::kHotkeyCmdButton.va + 0x0F, reinterpret_cast<const void*>(&UhcHotkeyCmdHook), 7) ||
      !WriteJmp(sites::kHotkeyNativeButton.va + 0x0F, reinterpret_cast<const void*>(&UhcHotkeyNativeHook), 7) ||
      !WriteJmp(sites::kHotkeyRouteButton.va + 0x0F, reinterpret_cast<const void*>(&UhcHotkeyRouteHook), 7)) {
    return Outcome::kFailed;
  }
  Log(L"showButtonHotkeys: train and build buttons show their hotkey in the top-left corner%ls",
      g_log ? L", every key logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/buttonhotkeys_hooks.asm

```asm
; showButtonHotkeys: the three command panels' per-button points (each right after the button's click command is
; set on it, EDI the button gadget) and nothing else. Each hook re-executes the instruction it replaces and leaves
; through an explicit jmp to the verified continuation.
.686
.model flat, c
option casemap :none

include common.inc

UhcHotkeyButton PROTO STDCALL gadget:DWORD, click:DWORD

.data
cmdNext    dd 004625DAh    ; push edx / mov ecx,edi / call 4C555Dh (the shift-click command)
nativeNext dd 009AE084h    ; push ecx / mov ecx,edi / call 4C555Dh
routeNext  dd 009B7EC6h    ; push eax / mov ecx,edi / call 4C555Dh

.code

; 0x4625D3 in the command panel refresh FUN_0046188E (normal and minimised UI): lea edx,[esp+3C0h] (7 B). The click
; command is at [esp+1C0h], EDI the button.
UhcHotkeyCmdHook PROC
    TRACE_ONCE "showButtonHotkeys command panel (0x4625D3)"
    pushad
    lea eax, [esp+20h+1C0h]
    push eax
    push edi
    call UhcHotkeyButton
    popad
    lea edx, [esp+3C0h]
    jmp cmdNext
UhcHotkeyCmdHook ENDP

; 0x9AE07D in the native command panel FUN_009ACAF4 (a trading post on a native socket): lea ecx,[esp+348h] (7 B).
; The click command is at [esp+148h], EDI the button.
UhcHotkeyNativeHook PROC
    TRACE_ONCE "showButtonHotkeys native panel (0x9AE07D)"
    pushad
    lea eax, [esp+20h+148h]
    push eax
    push edi
    call UhcHotkeyButton
    popad
    lea ecx, [esp+348h]
    jmp nativeNext
UhcHotkeyNativeHook ENDP

; 0x9B7EBF in the trade route panel FUN_009B687E (a trading post on a trade route): lea eax,[esp+330h] (7 B). The
; click command is at [esp+130h], EDI the button.
UhcHotkeyRouteHook PROC
    TRACE_ONCE "showButtonHotkeys trade route panel (0x9B7EBF)"
    pushad
    lea eax, [esp+20h+130h]
    push eax
    push edi
    call UhcHotkeyButton
    popad
    lea eax, [esp+330h]
    jmp routeNext
UhcHotkeyRouteHook ENDP

END
```

## civSpecificTechText

Contract: [civSpecificTechText](../porting-to-another-dll.md#civspecifictechtext).

Besides the core helpers, it needs: [`rolloverciv.h`](helpers.md#rollover-civ).

Sites: `BStringFromWide` `0x401A12` (40 B), `CivById` `0x405C2E` (24 B), `LocalPlayerObject` `0x407E8A` (19 B), `CivTextTableCall` `0x447727` (5 B), `CivOfPlayer` `0x4539D3` (16 B), `CivTextResolver` `0x470446` (39 B), `CivTextTableCall2` `0xA3F479` (5 B).

### src/civtechtext.h

```cpp
// civSpecificTechText: the string IDs a tech's texts use. The key builds the set from the database's tech tree;
// a key that points a tech at other string IDs during a game (techRenameEffect) adds them here.
#pragma once

#include <cstdint>

namespace uhc {

// Adds a string ID to the set whose culture blocks are resolved (no effect when the key is off or id < 0).
void NoteTechTextId(std::int32_t id);

}  // namespace uhc
```

### src/features/civtechtext.cpp

```cpp
// civSpecificTechText: the culture blocks {K^...^} of a string (the civ's <key> in civs.xml, default E) work in a
// tech's name, rollover and long rollover, as they do in the texts of a proto with the flag CivSpecificText.
//
// The game resolves those blocks in 0x470446 (cdecl(BString* text, Proto* proto, int civ)), which each of its 12
// callers runs on a proto's text after loading it, and only for a proto with flag A2h. No tech text ever reaches
// it. Every reader of a text by ID goes through the string table getter 0x44767F, called at 0x447727 (inside
// 0x447719, the BString load by ID, 752 call sites) and at 0xA3F479 (inside the cdecl getter 0xA3F46F). Both calls
// come here: when the ID is one a tech uses and its text holds a block, the text is resolved by the game's own
// 0x470446 for the current civ, with a stand-in proto that has the flag, and the result is kept per (ID, civ). The
// caller then reads that copy instead of the table's entry.
//
// The civ: in a card's rollover, the civ of the home city it is built for; elsewhere in a game, the local player's
// (what the game uses for a unit's text); elsewhere outside a game the first civ whose key is E, so the E block shows.
// UI text only.
//
// The card rollovers and the home city tech rollover take the home city they are built for; rolloverciv.h keeps its
// civ while they run, so the menus' deck screens, where there is no player, show the home city's block too.
#include <windows.h>

#include <cstdint>
#include <cwchar>
#include <unordered_map>
#include <vector>

#include "../civtechtext.h"
#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../rolloverciv.h"

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game: +13Ch world, +140h database
constexpr std::uint32_t kStringTable = 0x00C66060;

using TableGetFn = void*(__fastcall*)(void* table, void* unusedEdx, std::int32_t id);  // BString* (thiscall)
using ResolveFn = void(__cdecl*)(void* text, const void* proto, std::int32_t civ);
using StringNewFn = void*(__fastcall*)(void* text, void* unusedEdx, const wchar_t* wide);
using LocalPlayerFn = char*(__fastcall*)(char* game, void* unusedEdx);
using CivOfPlayerFn = std::int32_t(__fastcall*)(char* player, void* unusedEdx);
using CivByIdFn = char*(__fastcall*)(char* database, void* unusedEdx, std::int32_t civ);

const auto kTableGet = reinterpret_cast<TableGetFn>(0x0044767F);
const auto kResolve = reinterpret_cast<ResolveFn>(0x00470446);
const auto kStringNew = reinterpret_cast<StringNewFn>(0x00401A12);
const auto kLocalPlayer = reinterpret_cast<LocalPlayerFn>(0x00407E8A);  // 0 without a world
const auto kCivOfPlayer = reinterpret_cast<CivOfPlayerFn>(0x004539D3);
const auto kCivById = reinterpret_cast<CivByIdFn>(0x00405C2E);          // 0 out of range

// The database's tech tree TT0 [db+5D9Ch]: [TT0+0] the NodeData array (34h each: +8 DisplayNameID, +0Ch
// RolloverTextID, +10h LongRolloverTextID), [TT0+4] their count.
constexpr std::uint32_t kTechTree = 0x5D9C;
constexpr std::uint32_t kNodeSize = 0x34;
constexpr std::uint32_t kTextFields[] = {0x08, 0x0C, 0x10};
constexpr std::int32_t kMaxId = 1 << 24;  // string IDs above this are not tracked

template <typename T>
T Field(const void* base, std::uint32_t offset) {
  return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
}

bool g_on = false;
bool g_log = false;
SRWLOCK g_lock = SRWLOCK_INIT;

std::vector<std::uint8_t> g_ids;  // bit set of the tech string IDs
const void* g_builtFrom = nullptr;  // the NodeData array the set was built from
std::int32_t g_builtCount = 0;
std::vector<std::int32_t> g_noted;  // IDs added by other keys (techRenameEffect), kept across rebuilds

// The stand-in proto: [+50h] the flag bytes, [+54h] their count; flag A2h (byte 14h, bit 2) set.
std::uint8_t g_flagBytes[0x20] = {};
alignas(4) std::uint8_t g_standIn[0x60] = {};

// Resolved texts by (ID, civ): each a game BString (a pointer to the text), never freed while the data lasts.
std::unordered_map<std::uint64_t, void**> g_cache;
std::int32_t g_eCiv = -2;  // the first civ whose key is E (-1 none), found once per database
const void* g_eCivDatabase = nullptr;
bool g_loggedFirst = false;

void SetBit(std::int32_t id) {
  if (id < 0 || id >= kMaxId) {
    return;
  }
  const std::size_t byte = static_cast<std::size_t>(id) >> 3;
  if (byte >= g_ids.size()) {
    g_ids.resize(byte + 1024, 0);
  }
  g_ids[byte] |= static_cast<std::uint8_t>(1u << (id & 7));
}

bool HasBit(std::int32_t id) {
  if (id < 0) {
    return false;
  }
  const std::size_t byte = static_cast<std::size_t>(id) >> 3;
  return byte < g_ids.size() && (g_ids[byte] & (1u << (id & 7))) != 0;
}

char* Database() {
  char* game = *reinterpret_cast<char**>(kGameGlobal);
  return game == nullptr ? nullptr : Field<char*>(game, 0x140);
}

const wchar_t* Text(void* entry) {
  return entry == nullptr ? nullptr : *static_cast<const wchar_t* const*>(entry);
}

bool HasBlock(const wchar_t* text) { return text != nullptr && std::wcsstr(text, L"^}") != nullptr; }

// Rebuilds the set when the tech tree is not the one it was built from (a new database, or one still loading).
void Refresh(void* table) {
  char* database = Database();
  const char* tree = database == nullptr ? nullptr : Field<const char*>(database, kTechTree);
  const void* nodes = tree == nullptr ? nullptr : Field<const void*>(tree, 0);
  const std::int32_t count = tree == nullptr ? 0 : Field<std::int32_t>(tree, 4);
  if (nodes == g_builtFrom && count == g_builtCount) {
    return;
  }
  g_builtFrom = nodes;
  g_builtCount = count;
  g_ids.assign(g_ids.size(), 0);
  for (auto& entry : g_cache) {
    delete entry.second;  // the BString's text is leaked: freeing it needs the game's allocator, and this is rare
  }
  g_cache.clear();
  if (nodes == nullptr || count <= 0 || count > 100000) {
    return;
  }
  std::int32_t blocks = 0;
  for (std::int32_t i = 0; i < count; ++i) {
    const char* node = static_cast<const char*>(nodes) + static_cast<std::size_t>(i) * kNodeSize;
    for (const std::uint32_t field : kTextFields) {
      const std::int32_t id = Field<std::int32_t>(node, field);
      if (id >= 0 && !HasBit(id)) {
        SetBit(id);
        if (g_log && HasBlock(Text(kTableGet(table, nullptr, id)))) {
          ++blocks;
        }
      }
    }
  }
  for (const std::int32_t id : g_noted) {
    SetBit(id);
  }
  if (g_log) {
    uhc::Log(L"civSpecificTechText: %d techs; %d of their string IDs hold culture blocks", count, blocks);
  }
}

std::int32_t FirstECiv(char* database) {
  if (database == g_eCivDatabase) {
    return g_eCiv;
  }
  g_eCivDatabase = database;
  g_eCiv = -1;
  const std::int32_t civs = Field<std::int32_t>(database, 0x28);
  for (std::int32_t civ = 0; civ < civs && civ < 1000; ++civ) {
    const char* data = kCivById(database, nullptr, civ);
    const wchar_t* key = data == nullptr ? nullptr : Field<const wchar_t*>(data, 0x214);
    if (key != nullptr && key[0] == L'E' && key[1] == L'\0') {
      g_eCiv = civ;
      break;
    }
  }
  return g_eCiv;
}

// The civ whose block shows: the home city's in a card rollover, else the local player's in a game, else the first
// civ keyed E.
std::int32_t CurrentCiv(char* database) {
  const std::int32_t homeCityCiv = uhc::RolloverHomeCityCiv();
  if (homeCityCiv >= 0 && kCivById(database, nullptr, homeCityCiv) != nullptr) {
    return homeCityCiv;
  }
  char* game = *reinterpret_cast<char**>(kGameGlobal);
  if (game != nullptr && Field<const void*>(game, 0x13C) != nullptr) {
    char* player = kLocalPlayer(game, nullptr);
    if (player != nullptr) {
      const std::int32_t civ = kCivOfPlayer(player, nullptr);
      if (civ >= 0) {
        return civ;
      }
    }
  }
  return FirstECiv(database);
}

}  // namespace

// Called instead of 0x44767F at 0x447727 and 0xA3F479: thiscall(table, id), ret 4.
extern "C" void* __fastcall UhcCivTechText(void* table, void* unusedEdx, std::int32_t id) {
  void* entry = kTableGet(table, unusedEdx, id);
  if (!g_on || table != reinterpret_cast<void*>(kStringTable)) {
    return entry;
  }
  if (!TryAcquireSRWLockExclusive(&g_lock)) {
    return entry;  // another thread, or a load from inside this one: the stock text
  }
  Refresh(table);
  void* result = entry;
  if (HasBit(id) && HasBlock(Text(entry))) {
    char* database = Database();
    const std::int32_t civ = database == nullptr ? -1 : CurrentCiv(database);
    if (civ >= 0) {
      const std::uint64_t key = (static_cast<std::uint64_t>(static_cast<std::uint32_t>(id)) << 32) |
                                static_cast<std::uint32_t>(civ);
      const auto found = g_cache.find(key);
      if (found != g_cache.end()) {
        result = found->second;
      } else {
        void** copy = new void*(nullptr);
        kStringNew(copy, nullptr, Text(entry));
        kResolve(copy, g_standIn, civ);
        g_cache.emplace(key, copy);
        result = copy;
        if (g_log || !g_loggedFirst) {
          g_loggedFirst = true;
          uhc::Log(L"civSpecificTechText: string %d for civ %d: \"%.80ls\"", id, civ,
                   Text(copy) == nullptr ? L"" : Text(copy));
        }
      }
    }
  }
  ReleaseSRWLockExclusive(&g_lock);
  return result;
}

namespace uhc {

void NoteTechTextId(std::int32_t id) {
  if (!g_on || id < 0) {
    return;
  }
  AcquireSRWLockExclusive(&g_lock);
  g_noted.push_back(id);
  SetBit(id);
  ReleaseSRWLockExclusive(&g_lock);
}

Outcome ApplyCivSpecificTechText(const Config& config) {
  const Config::Args* args = config.First("civSpecificTechText");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  bool log = false;
  for (const std::string& arg : *args) {
    if (_stricmp(arg.c_str(), "log") == 0) {
      log = true;
    } else if (arg != "1") {
      Log(L"civSpecificTechText: unexpected argument %hs (expected: [log]); feature not applied", arg.c_str());
      return Outcome::kFailed;
    }
  }
  if (!VerifyAll("civSpecificTechText", {&sites::kCivTextTableCall, &sites::kCivTextTableCall2,
                                         &sites::kCivTextResolver, &sites::kBStringFromWide,
                                         &sites::kLocalPlayerObject, &sites::kCivOfPlayer, &sites::kCivById})) {
    return Outcome::kFailed;
  }
  g_flagBytes[0x14] = 4;
  *reinterpret_cast<std::uint8_t**>(g_standIn + 0x50) = g_flagBytes;
  *reinterpret_cast<std::uint32_t*>(g_standIn + 0x54) = 0xA3;
  g_log = log;
  g_on = true;
  if (!WriteCall(sites::kCivTextTableCall.va, reinterpret_cast<const void*>(&UhcCivTechText)) ||
      !WriteCall(sites::kCivTextTableCall2.va, reinterpret_cast<const void*>(&UhcCivTechText))) {
    g_on = false;
    return Outcome::kFailed;
  }
  // The card rollovers follow their home city's civ. Without those sites (another DLL wrote one) the key still works,
  // with the local player's civ in a game and the E block in the menus.
  const bool cards = InstallRolloverCiv("civSpecificTechText", log);
  Log(L"civSpecificTechText: culture blocks {K^...^} resolved in tech names and rollovers%ls%ls",
      cards ? L"; card rollovers by their home city's civ" : L"; card rollovers NOT hooked (the E block in the menus)",
      log ? L", every text logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

## techRenameEffect

Contract: [techRenameEffect](../porting-to-another-dll.md#techrenameeffect).

Besides the core helpers, it needs: [`techdefcopy.h`](helpers.md#per-player-tech-definitions).

Sites: `TechRenameRegister` `0x524CAA` (28 B), `TechRenameTypeByName` `0x61FF1B` (16 B), `TechRenameFactoryHead` `0x620535` (15 B), `TechRenameEffectParse` `0x6205C7` (45 B), `TechRenameEffectCtor` `0x620B8F` (29 B), `TechRenameFactoryDefault` `0x62146F` (19 B), `TechRenameApplyCall` `0x7F80FD` (23 B), `TechRenameLocalTechNode` `0x8D0005` (39 B), `TechRenameEffectVtable` `0xB965C0` (68 B).

### src/features/techrename.cpp

```cpp
// techRenameEffect (also read as enableTechRenameEffect): the tech effect
// <Effect type='SetTechName' tech='T' newName='ID' newRolloverTextID='ID'
// [newLongRolloverTextID='ID']/> gives the tech T new string IDs for the players the effect
// reaches, and only for them.
//
// Stock keeps one BTechTreeNodeData per tech in the database's tech tree (TT0 = [db+5D9Ch],
// 34h bytes each: +0 tech ID, +8 DisplayNameID, +0Ch RolloverTextID, +10h LongRolloverTextID,
// +14h icon, then the prerequisite and effect arrays). Each player's BTechTreeNode (24h bytes,
// created on first use as a copy of the base node, 0x94CC2B) points at that shared NodeData
// through [node+0]; only status, cost and research points are per player. A global SetTechName
// would write the new IDs into the shared NodeData, so one civ's tech renames the tech for everyone.
//
// Here the effect's apply gives the player a private copy of the NodeData and points that
// player's node at it. The UI reads a tech's texts through the player's node (0x7103CE and its
// siblings), so the rename shows for that player only. The copy is shallow: the prerequisite and
// effect arrays and the icon stay shared, and research behaves as before.
//
// The effect type is registered as the 18th (ID 17) by a hook in the database init, and created
// by a hook in the effect factory's default case; the hooks are in hooks/techrename_hooks.asm.
// Everything else is a C++ BEffect: a DLL vtable whose methods mirror the stock SetName effect.
#include <windows.h>

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <map>
#include <string>
#include <utility>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../civtechtext.h"
#include "../techdefcopy.h"

namespace {

// Engine layout (docs/engine-symbols.md, "Tech tree and tech effects").
constexpr std::uint32_t kGameGlobal = 0x00C66234;      // game; +13Ch world, +140h database
constexpr std::uint32_t kStockEffectVtable = 0x00B965C0;  // BEffect, 17 slots
constexpr std::size_t kVtableSlots = 17;
constexpr std::int32_t kLastStockType = 0x10;          // Data2; the factory switches on 0..10h
const char kEffectName[] = "SetTechName";

// BEffect (0Ch bytes, ctor 0x620B8F) followed by SetTechName's fields.
struct TechRenameEffect {
  const void* vtable;
  std::int32_t base4;         // -1 (BEffect)
  std::uint8_t type;          // the effect type ID
  std::uint8_t flags;         // 28h: kind 8 (a "general" effect) | 20h (re-applied after a load)
  std::uint8_t pad[2];
  std::int32_t tech;          // the tech to rename
  std::int32_t name;          // new DisplayNameID, -1 = unchanged
  std::int32_t rollover;      // new RolloverTextID, -1 = unchanged
  std::int32_t longRollover;  // new LongRolloverTextID, -1 = unchanged
};
static_assert(offsetof(TechRenameEffect, type) == 0x08 && offsetof(TechRenameEffect, tech) == 0x0C &&
              offsetof(TechRenameEffect, longRollover) == 0x18 && sizeof(TechRenameEffect) == 0x1C);

// NodeData fields the effect writes.
constexpr std::uint32_t kDisplayName = 0x08;
constexpr std::uint32_t kRollover = 0x0C;
constexpr std::uint32_t kLongRollover = 0x10;

using NewFn = void*(__cdecl*)(std::size_t size);
using FreeFn = void(__cdecl*)(void* block);
using EffectTypeByNameFn = std::int32_t(__thiscall*)(char* database, const char* name);
using AddNameFn = std::int32_t(__thiscall*)(char* table, const char* name, const std::int32_t* id);
using TechByNameFn = std::int32_t(__thiscall*)(char* database, const char* name);
using EffectCtorFn = TechRenameEffect*(__thiscall*)(TechRenameEffect* effect, std::uint8_t type);
using EffectStreamFn = bool(__thiscall*)(TechRenameEffect* effect, void* stream, std::int32_t version);
using EffectCopyFn = void(__thiscall*)(TechRenameEffect* effect, const TechRenameEffect* other);
using WriteIntFn = std::int32_t(__thiscall*)(void* stream, std::int32_t value);
using ReadIntFn = std::int32_t(__thiscall*)(void* stream, std::int32_t* value);
using XmlAttributeFn = bool(__thiscall*)(const char* node, const char* name, void** value);
using LocalTechNodeFn = char*(__thiscall*)(char* player, std::int32_t techId);

const auto kNew = reinterpret_cast<NewFn>(0x00401398);
const auto kFree = reinterpret_cast<FreeFn>(0x00401548);
const auto kEffectTypeByName = reinterpret_cast<EffectTypeByNameFn>(0x0061FF1B);
const auto kAddName = reinterpret_cast<AddNameFn>(0x005375AC);
const auto kTechByName = reinterpret_cast<TechByNameFn>(0x00600BE1);
const auto kEffectCtor = reinterpret_cast<EffectCtorFn>(0x00620B8F);
const auto kEffectSave = reinterpret_cast<EffectStreamFn>(0x007F7DB3);
const auto kEffectLoad = reinterpret_cast<EffectStreamFn>(0x007F7E09);
const auto kEffectCopyFrom = reinterpret_cast<EffectCopyFn>(0x007F7E5F);
const auto kWriteInt = reinterpret_cast<WriteIntFn>(0x00A3FEB8);
const auto kReadInt = reinterpret_cast<ReadIntFn>(0x00599121);
const auto kXmlAttribute = reinterpret_cast<XmlAttributeFn>(0x00598F37);
const auto kLocalTechNode = reinterpret_cast<LocalTechNodeFn>(0x008D0005);

template <typename T>
T& Field(const char* base, std::uint32_t offset) {
  return *reinterpret_cast<T*>(const_cast<char*>(base) + offset);
}

char* Game() { return *reinterpret_cast<char**>(kGameGlobal); }
char* Database() { return Game() == nullptr ? nullptr : Field<char*>(Game(), 0x140); }

bool g_log = false;  // "techRenameEffect log": one line per effect read and per rename
bool g_loggedNoNode = false;

// SetTechName's vtable: the stock BEffect's, with slots 0-4 and 15 replaced (filled when the
// feature is applied, after the stock vtable is verified). Slot 16, generalUnapply, stays the
// stock no-op, as for the stock SetName: a tech that stops being active keeps its new name.
std::uintptr_t g_vtable[kVtableSlots];

// The tech names the data used, by tech ID, for the log lines.
std::map<std::int32_t, std::string> g_techNames;

// The NodeData copies are shared with techAgeRequirement (src/techdefcopy.h): one per (player ID, tech ID).

const char* TechName(std::int32_t tech) {
  const auto it = g_techNames.find(tech);
  return it == g_techNames.end() ? "?" : it->second.c_str();
}

std::string Narrow(const wchar_t* text) {
  const int size = WideCharToMultiByte(CP_ACP, 0, text, -1, nullptr, 0, nullptr, nullptr);
  if (size <= 1) {
    return {};
  }
  std::string out(static_cast<std::size_t>(size - 1), '\0');
  WideCharToMultiByte(CP_ACP, 0, text, -1, out.data(), size, nullptr, nullptr);
  return out;
}

// The text of an attribute of the <Effect> node: 0x598F37 hands back the attribute's string
// object, whose first field is its UTF-16 text. False if the attribute is absent.
bool ReadAttribute(const char* node, const char* attribute, const wchar_t** text) {
  void* value = nullptr;
  if (!kXmlAttribute(node, attribute, &value) || value == nullptr) {
    return false;
  }
  const wchar_t* chars = *static_cast<const wchar_t* const*>(value);
  *text = chars == nullptr ? L"" : chars;
  return true;
}

// An optional string ID: absent or -1 keeps the current text. Any other negative value is
// refused: the research message code (0x94D14A) skips a tech whose DisplayNameID is negative.
bool ReadStringId(const char* node, const char* attribute, const wchar_t* tech, std::int32_t* id) {
  *id = -1;
  const wchar_t* text = nullptr;
  if (!ReadAttribute(node, attribute, &text)) {
    return true;
  }
  wchar_t* end = nullptr;
  errno = 0;
  const long value = std::wcstol(text, &end, 10);
  while (end != nullptr && std::iswspace(*end)) {
    ++end;
  }
  if (end == text || end == nullptr || *end != L'\0' || errno == ERANGE || value < -1) {
    uhc::Log(L"techRenameEffect: SetTechName on %ls: %hs='%ls' is not a string ID (a number from 0, or -1 to "
             L"keep the text); this effect is dropped",
             tech, attribute, text);
    return false;
  }
  *id = static_cast<std::int32_t>(value);
  return true;
}

// [0] scalar deleting destructor, as the stock BEffect's (0x7F7E78): back to the base vtable,
// and free the block with the engine's allocator when bit 0 is set.
void* __fastcall EffectDtor(TechRenameEffect* self, void*, std::uint32_t flags) {
  self->vtable = reinterpret_cast<const void*>(kStockEffectVtable);
  if (flags & 1) {
    kFree(self);
  }
  return self;
}

// [1] setData(<Effect> node), from the parse 0x620572. False drops the effect without a message
// from the engine (0x621ECA), so every refusal is logged here.
bool __fastcall EffectSetData(TechRenameEffect* self, void*, const char* node) {
  const wchar_t* techText = nullptr;
  if (node == nullptr || !ReadAttribute(node, "tech", &techText) || *techText == L'\0') {
    uhc::Log(L"techRenameEffect: SetTechName without tech='...'; this effect is dropped");
    return false;
  }
  char* database = Database();
  const std::string techName = Narrow(techText);
  self->tech = (database == nullptr || techName.empty()) ? -1 : kTechByName(database, techName.c_str());
  if (self->tech < 0) {
    uhc::Log(L"techRenameEffect: SetTechName: unknown tech '%ls'; this effect is dropped", techText);
    return false;
  }
  if (!ReadStringId(node, "newName", techText, &self->name) ||
      !ReadStringId(node, "newRolloverTextID", techText, &self->rollover) ||
      !ReadStringId(node, "newLongRolloverTextID", techText, &self->longRollover)) {
    return false;
  }
  if (self->name < 0 && self->rollover < 0 && self->longRollover < 0) {
    uhc::Log(L"techRenameEffect: SetTechName on %ls sets none of newName, newRolloverTextID, "
             L"newLongRolloverTextID; this effect is dropped",
             techText);
    return false;
  }
  g_techNames[self->tech] = techName;
  if (g_log) {
    uhc::Log(L"techRenameEffect: read SetTechName on %hs (tech %d): newName %d, newRolloverTextID %d, "
             L"newLongRolloverTextID %d",
             techName.c_str(), self->tech, self->name, self->rollover, self->longRollover);
  }
  return true;
}

// [2] save and [3] load: the BEffect fields (0x7F7DB3 / 0x7F7E09), then ours, as the stock
// SetName does (0x7F8EC5 / 0x7F8F13).
bool __fastcall EffectSave(TechRenameEffect* self, void*, void* stream, std::int32_t version) {
  return kEffectSave(self, stream, version) && kWriteInt(stream, self->tech) != 0 &&
         kWriteInt(stream, self->name) != 0 && kWriteInt(stream, self->rollover) != 0 &&
         kWriteInt(stream, self->longRollover) != 0;
}

bool __fastcall EffectLoad(TechRenameEffect* self, void*, void* stream, std::int32_t version) {
  return kEffectLoad(self, stream, version) && kReadInt(stream, &self->tech) != 0 &&
         kReadInt(stream, &self->name) != 0 && kReadInt(stream, &self->rollover) != 0 &&
         kReadInt(stream, &self->longRollover) != 0;
}

// [4] copyFrom: the BEffect fields (0x7F7E5F), then ours when the source is a SetTechName too.
void __fastcall EffectCopyFrom(TechRenameEffect* self, void*, const TechRenameEffect* other) {
  if (other == nullptr) {
    return;
  }
  kEffectCopyFrom(self, other);
  if (other->vtable == g_vtable) {
    self->tech = other->tech;
    self->name = other->name;
    self->rollover = other->rollover;
    self->longRollover = other->longRollover;
  }
}

// [15] generalApply(player, source tech, unit, flags), from the dispatcher 0x7F7E97 (kind 8,
// call at 0x7F8111): when the source tech becomes active for a player (0x94DBE6, the whole team
// for a team tech) and again after a saved game is loaded (0x94DF10, effects with flag 20h).
// It reads and writes only data of that player's tech tree, so every machine does the same.
void __fastcall EffectApply(TechRenameEffect* self, void*, char* player, std::int32_t sourceTech, char*,
                            std::uint32_t) {
  char* game = Game();
  if (player == nullptr || game == nullptr || Field<char*>(game, 0x13C) == nullptr) {
    return;
  }
  // The player's node of the tech, created from the base node if it does not exist yet, as the
  // stock research code does (0x857801); 0 without a tech manager or for an unknown tech ID.
  char* node = kLocalTechNode(player, self->tech);
  char* const current = node == nullptr ? nullptr : Field<char*>(node, 0x00);
  const std::int32_t playerId = Field<std::int32_t>(player, 0x00);
  if (current == nullptr) {
    if (!g_loggedNoNode) {
      g_loggedNoNode = true;
      uhc::Log(L"techRenameEffect: player %d has no tech node for tech %d (%hs); not renamed", playerId, self->tech,
               TechName(self->tech));
    }
    return;
  }
  const std::int32_t oldName = Field<std::int32_t>(current, kDisplayName);
  const std::int32_t oldRollover = Field<std::int32_t>(current, kRollover);
  const std::int32_t oldLongRollover = Field<std::int32_t>(current, kLongRollover);
  // A node that does not point at the copy yet is new (first rename, another game, a loaded
  // game, a data reload): its NodeData is the database's, so the copy is rebuilt from it. This
  // also refreshes the shared array pointers after the tech tree was rebuilt.
  const uhc::TechDefinitionCopy shared = uhc::PrivateTechDefinition(playerId, self->tech, node);
  char* copy = shared.copy;
  if (self->name >= 0) {
    Field<std::int32_t>(copy, kDisplayName) = self->name;
  }
  if (self->rollover >= 0) {
    Field<std::int32_t>(copy, kRollover) = self->rollover;
  }
  if (self->longRollover >= 0) {
    Field<std::int32_t>(copy, kLongRollover) = self->longRollover;
  }
  uhc::NoteTechTextId(self->name);  // civSpecificTechText: the new IDs are a tech's texts too
  uhc::NoteTechTextId(self->rollover);
  uhc::NoteTechTextId(self->longRollover);
  uhc::CommitTechDefinition(node, shared);  // last, so a reader of the node sees a complete copy
  if (g_log) {
    uhc::Log(L"techRenameEffect: player %d: tech %d (%hs), from tech %d: name %d -> %d, rollover %d -> %d, long "
             L"rollover %d -> %d (node 0x%08X, NodeData 0x%08X -> copy 0x%08X)",
             playerId, self->tech, TechName(self->tech), sourceTech, oldName, Field<std::int32_t>(copy, kDisplayName),
             oldRollover, Field<std::int32_t>(copy, kRollover), oldLongRollover,
             Field<std::int32_t>(copy, kLongRollover), static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(node)),
             static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(current)),
             static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(copy)));
  }
}

}  // namespace

extern "C" {
std::int32_t g_uhcTechRenameType = -1;

void UhcTechRenameRegisterHook();
void UhcTechRenameFactoryHook();

// From the hook in the database init (FUN_0052277E), after the 17 stock effect types (0..16) are
// registered in the name table at [db+335Ch]; [db+3360h], its name count, is the next free ID.
void __stdcall UhcTechRenameRegister(char* database) {
  const std::int32_t existing = kEffectTypeByName(database, kEffectName);
  if (existing >= 0) {
    if (existing != g_uhcTechRenameType) {
      uhc::Log(L"techRenameEffect: the effect type %hs already exists (ID %d, from other code); SetTechName "
               L"effects are left to it",
               kEffectName, existing);
    }
    return;
  }
  std::int32_t id = Field<std::int32_t>(database, 0x3360);
  // The factory takes the type as a byte and handles 0..10h itself; only IDs above reach the
  // default case the factory hook replaces.
  if (id <= kLastStockType || id > 0xFF) {
    uhc::Log(L"techRenameEffect: the next effect type ID would be %d (expected 17); SetTechName not registered", id);
    return;
  }
  kAddName(database + 0x335C, kEffectName, &id);
  if (kEffectTypeByName(database, kEffectName) != id) {
    uhc::Log(L"techRenameEffect: registering the effect type %hs failed; SetTechName effects are dropped",
             kEffectName);
    return;
  }
  g_uhcTechRenameType = id;
  uhc::Log(L"techRenameEffect: effect type %hs -> %d", kEffectName, id);
}

// From the hook in the effect factory's default case, for our type: a new SetTechName effect,
// allocated like every stock effect (operator new 0x401398, freed by the destructor). 0 makes
// the parse drop the effect.
void* __stdcall UhcTechRenameCreate() {
  auto* effect = static_cast<TechRenameEffect*>(kNew(sizeof(TechRenameEffect)));
  if (effect == nullptr) {
    uhc::Log(L"techRenameEffect: out of memory for a SetTechName effect; dropped");
    return nullptr;
  }
  kEffectCtor(effect, static_cast<std::uint8_t>(g_uhcTechRenameType));
  effect->vtable = g_vtable;
  effect->tech = -1;
  effect->name = -1;
  effect->rollover = -1;
  effect->longRollover = -1;
  return effect;
}
}

namespace uhc {

Outcome ApplyTechRenameEffect(const Config& config) {
  const char* key = "techRenameEffect";
  const Config::Args* args = config.First(key);
  if (args == nullptr) {
    key = "enableTechRenameEffect";  // alias key
    args = config.First(key);
  }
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
  if (!VerifyAll("techRenameEffect",
                 {&sites::kTechRenameRegister, &sites::kTechRenameTypeByName, &sites::kTechRenameFactoryHead,
                  &sites::kTechRenameFactoryDefault, &sites::kTechRenameEffectParse, &sites::kTechRenameEffectCtor,
                  &sites::kTechRenameEffectVtable, &sites::kTechRenameApplyCall, &sites::kTechRenameLocalTechNode})) {
    return Outcome::kFailed;
  }

  std::memcpy(g_vtable, reinterpret_cast<const void*>(kStockEffectVtable), sizeof(g_vtable));
  g_vtable[0] = reinterpret_cast<std::uintptr_t>(&EffectDtor);
  g_vtable[1] = reinterpret_cast<std::uintptr_t>(&EffectSetData);
  g_vtable[2] = reinterpret_cast<std::uintptr_t>(&EffectSave);
  g_vtable[3] = reinterpret_cast<std::uintptr_t>(&EffectLoad);
  g_vtable[4] = reinterpret_cast<std::uintptr_t>(&EffectCopyFrom);
  g_vtable[15] = reinterpret_cast<std::uintptr_t>(&EffectApply);

  // 0x524CB5: cmp dword ptr [esi+3504h],0 (7 bytes), after the last stock effect type.
  // 0x62146F: push 51Fh (5 bytes), the factory's default case.
  if (!WriteJmp(0x00524CB5, reinterpret_cast<const void*>(&UhcTechRenameRegisterHook), 7) ||
      !WriteJmp(sites::kTechRenameFactoryDefault.va, reinterpret_cast<const void*>(&UhcTechRenameFactoryHook), 5)) {
    return Outcome::kFailed;
  }
  Log(L"%hs: the tech effect SetTechName (tech, newName, newRolloverTextID, newLongRolloverTextID) renames a "
      L"tech for the players it reaches%ls (multiplayer unverified)",
      key, g_log ? L", every rename logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

### src/hooks/techrename_hooks.asm

```asm
; Hooks for techRenameEffect (features/techrename.cpp). Each is entered through a jmp written over
; the stock code and leaves through an explicit jmp to a verified continuation, or, for a
; SetTechName effect, through the factory's own epilogue (docs/engine-symbols.md, "Tech tree and
; tech effects").
.686
.model flat, c
option casemap :none

include common.inc

EXTERNDEF g_uhcTechRenameType:SDWORD    ; SetTechName's effect type ID; -1 until registered

UhcTechRenameRegister PROTO STDCALL :DWORD
UhcTechRenameCreate PROTO STDCALL

.data
registerNext    dd 00524CBCh    ; mov dword ptr [esp+10h],0 / jne 524CDBh (the Data subtypes)
factoryUnknown  dd 00621474h    ; mov ecx,0D5E620h / call 59AD7Ah (error 51Fh) / return 0

.code

; Replaces cmp dword ptr [esi+3504h],0 at 0x524CB5 in FUN_0052277E (database init), right after
; the last stock effect type (Data2, ID 16) is registered. ESI = database. Registers SetTechName,
; then re-executes the cmp last: its flags feed the jne at 0x524CC4, and the mov at 0x524CBC
; between them does not change the flags.
UhcTechRenameRegisterHook PROC
    TRACE_ONCE "techRenameEffect register (0x524CB5)"
    pushad
    push esi
    call UhcTechRenameRegister
    popad
    cmp dword ptr [esi+3504h], 0    ; stolen 0x524CB5
    jmp registerNext
UhcTechRenameRegisterHook ENDP

; Replaces push 51Fh at 0x62146F, the default case of the effect factory FUN_00620535
; (BEffect* cdecl(uchar type)), which the ja at 0x62053E takes for every type above 10h.
; EAX = the type (movzx), [esp] = the ESI the factory pushed. SetTechName's type gets a new
; effect (or 0, which the parse drops at 0x6205D4) and returns like the stock cases, through
; pop esi / ret (0x621480); any other type takes the stock "unknown type" path.
UhcTechRenameFactoryHook PROC
    TRACE_ONCE "techRenameEffect factory (0x62146F)"
    cmp eax, g_uhcTechRenameType
    jne unknownType
    call UhcTechRenameCreate         ; -> the new effect, or 0
    pop esi
    ret
unknownType:
    push 51Fh                        ; stolen 0x62146F
    jmp factoryUnknown
UhcTechRenameFactoryHook ENDP

END
```

## techAgeRequirement

Contract: [techAgeRequirement](../porting-to-another-dll.md#techagerequirement).

Besides the core helpers, it needs: [`techdefcopy.h`](helpers.md#per-player-tech-definitions), [`techsubtypes.h`](helpers.md#tech-subtypes).

Sites: `TechAgeTableRead` `0x4C5E6A` (61 B), `TechTreeSetDirty` `0x506A41` (30 B), `TechTreeSetLastInLineDirty` `0x94AE8C` (30 B), `TechStatusPrereqVtable` `0xB9F3EC` (12 B).

### src/features/techagereq.cpp

```cpp
// techAgeRequirement [log]: a tech effect changes, for the player it reaches, the age another tech requires.
//
//   <Effect type="Data" subtype="AgeRequirement" amount="-1" relativity="Absolute"><Target type="Tech">X</Target>
//
// Absolute shifts X's age by `amount` ages; Assign sets it. The ages are those of ages.xml and kbGetAge, as the
// stock AllowedAge of a unit: 0 Discovery, 1 Colonial, 2 Fortress, 3 Industrial, 4 Imperial (5 a sixth age, when
// ages.xml has one); -1 (or 0) means no age requirement. subtype="AllowedAge" on a Tech target, which stock ignores, does
// the same. A card's own <age> in the deck is not this.
//
// A tech's age is a prerequisite <TechStatus status="Active">Colonialize</TechStatus>, the indicator tech of an age
// in ages.xml. Every civ's age-up activates those (European, Asian, native, African alike), and the engine turns a
// prerequisite into an age through the same table ([db+0], the indicator tech at +20h; 0x4C5DDA), so the key does
// too. The definition holding the prerequisites is shared by all players; the key gives the player's node of X a
// private copy (src/techdefcopy.h, shared with techRenameEffect) whose prerequisite array is the database's with the
// age prerequisites removed and, for an age above 0, one new TechStatus prerequisite on that age's indicator tech.
// Every reader takes the definition through the player's node: the research gate (0x5094D8), the command panel's
// age index and mark and the rollover's red line (0x4C5DDA, 0x4C737C), LastInLine (0x94BC1D).
//
// The value is recomputed from the database's age and the effects still applied, in order, each step clamped to the
// ages of ages.xml; a removed effect (the tech's effects removed by the game) takes its entry off. A tech with
// <Flag>OrPrereqs</Flag> is left alone (an age among OR prerequisites is "or that age"). After a change the
// player's tree is set dirty, so the next world update checks every tech of that player again.
//
// A loaded game rebuilds the nodes from the database; the effect runs again in the pass after the load (the shared
// tech subtype hook lets it through), which makes the copy again.
#include <windows.h>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../techdefcopy.h"
#include "../techsubtypes.h"

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +140h database
constexpr std::uint32_t kTechStatusVtable = 0x00B9F3EC;
constexpr std::size_t kPrereqs = 0x1C;      // in a definition: the prerequisite array, its length in the byte +20h
constexpr std::size_t kPrereqCount = 0x20;
constexpr std::uint8_t kPrereqTechStatus = 1;
constexpr std::uint8_t kStatusActive = 2;
constexpr std::uint8_t kRelAbsolute = 1;
constexpr std::uint8_t kRelAssign = 3;
constexpr std::uint32_t kOrPrereqsBit = 21;
constexpr int kMaxLogLines = 400;

// The stock TechStatus prerequisite (factory 0x62156C, type 1): 10h bytes.
struct TechStatusPrereq {
  std::uint32_t vtable;
  std::uint8_t op;      // +4, 0
  std::uint8_t type;    // +5, 1
  std::uint8_t pad[2];
  std::int32_t tech;    // +8
  std::uint8_t status;  // +0Ch, 2 = active
  std::uint8_t pad2[3];
};
static_assert(sizeof(TechStatusPrereq) == 0x10, "TechStatus prerequisite");

using SetDirtyFn = void(__thiscall*)(char* root, std::int32_t playerId, bool dirty);
const auto kSetDirty = reinterpret_cast<SetDirtyFn>(0x00506A41);            // [tree+10h]: check every tech again
const auto kSetLastInLineDirty = reinterpret_cast<SetDirtyFn>(0x0094AE8C);  // [tree+11h]: LastInLine again

struct State {
  std::uint32_t generation = 0;
  std::vector<std::pair<float, std::uint8_t>> effects;  // applied, in order
  std::vector<void*> prereqs;                           // the copy's prerequisite array
  std::unique_ptr<TechStatusPrereq> agePrereq;          // ours, in that array
};
std::map<std::pair<std::int32_t, std::int32_t>, State> g_states;

bool g_log = false;
int g_logLines = 0;
std::map<std::int32_t, bool> g_orLogged;

template <typename T>
T& Field(const char* base, std::size_t offset) {
  return *reinterpret_cast<T*>(const_cast<char*>(base) + offset);
}

char* Game() { return *reinterpret_cast<char**>(kGameGlobal); }

std::wstring TechName(const char* db, std::int32_t tech) {
  const auto* names = Field<const wchar_t* const*>(db, 0x3824);
  const std::int32_t count = Field<std::int32_t>(db, 0x3828);
  if (names == nullptr || tech < 0 || tech >= count || names[tech] == nullptr) {
    return L"?";
  }
  return names[tech];
}

// The ages table of ages.xml: [db+0] the ages, [db+4] their count, each age's indicator tech at +20h.
std::int32_t AgeCount(const char* db) { return Field<std::int32_t>(db, 4); }

std::int32_t Indicator(const char* db, std::int32_t age) {
  const char* const* ages = Field<const char* const*>(db, 0);
  if (ages == nullptr || age < 0 || age >= AgeCount(db) || ages[age] == nullptr) {
    return -1;
  }
  return Field<std::int32_t>(ages[age], 0x20);
}

// The age a prerequisite stands for, or -1 when it is not "TechStatus active <an age's indicator tech>".
std::int32_t PrereqAge(const char* db, const char* prereq) {
  if (prereq == nullptr || Field<std::uint8_t>(prereq, 5) != kPrereqTechStatus ||
      Field<std::uint8_t>(prereq, 0x0C) != kStatusActive) {
    return -1;
  }
  const std::int32_t tech = Field<std::int32_t>(prereq, 8);
  for (std::int32_t age = 1; age < AgeCount(db); ++age) {
    if (Indicator(db, age) == tech) {
      return age;
    }
  }
  return -1;
}

bool HasBit(const char* node, std::uint32_t bit) {
  const auto* bits = Field<const std::uint8_t*>(node, 4);
  return bits != nullptr && Field<std::uint32_t>(node, 8) > bit && (bits[bit / 8] & (1u << (bit % 8))) != 0;
}

std::int32_t Clamp(std::int32_t age, std::int32_t count) {
  if (age < 0) {
    return 0;
  }
  return age >= count ? count - 1 : age;
}

void OnAgeRequirement(char* player, char* node, float amount, std::uint8_t relativity, bool unapply) {
  char* game = Game();
  char* db = game == nullptr ? nullptr : Field<char*>(game, 0x140);
  char* world = game == nullptr ? nullptr : Field<char*>(game, 0x13C);
  const char* def = Field<const char*>(node, 0);
  if (db == nullptr || world == nullptr || def == nullptr || AgeCount(db) < 2) {
    return;
  }
  const std::int32_t playerId = Field<std::int32_t>(player, 0);
  const std::int32_t techId = Field<std::int32_t>(def, 0);
  if (HasBit(node, kOrPrereqsBit)) {
    if (!g_orLogged[techId]) {
      g_orLogged[techId] = true;
      uhc::Log(L"techAgeRequirement: %ls (tech %d) has OrPrereqs; its age requirement is left alone", TechName(db, techId).c_str(),
               techId);
    }
    return;
  }
  if (relativity != kRelAbsolute && relativity != kRelAssign) {
    uhc::Log(L"techAgeRequirement: an effect on %ls with relativity %u (only Absolute or Assign); ignored",
             TechName(db, techId).c_str(), relativity);
    return;
  }

  const uhc::TechDefinitionCopy copy = uhc::PrivateTechDefinition(playerId, techId, node);
  if (copy.copy == nullptr || copy.base == nullptr) {
    return;
  }
  State& state = g_states[{playerId, techId}];
  if (state.generation != copy.generation) {  // a new or loaded game: what was applied belongs to an older one
    state.generation = copy.generation;
    state.effects.clear();
  }
  if (unapply) {
    bool removed = false;
    for (auto it = state.effects.begin(); it != state.effects.end(); ++it) {
      if (it->first == amount && it->second == relativity) {
        state.effects.erase(it);
        removed = true;
        break;
      }
    }
    if (!removed) {
      return;  // nothing of it here (removed already, or applied in an older game)
    }
  } else {
    state.effects.emplace_back(amount, relativity);
  }

  // The database's prerequisites, without their age ones; the highest of those is the database's age.
  const auto* basePrereqs = Field<char* const*>(copy.base, kPrereqs);
  const std::uint8_t baseCount = Field<std::uint8_t>(copy.base, kPrereqCount);
  std::vector<void*> next;
  std::int32_t baseAge = 0;
  for (std::uint8_t i = 0; i < baseCount && basePrereqs != nullptr; ++i) {
    const std::int32_t age = PrereqAge(db, basePrereqs[i]);
    if (age < 0) {
      next.push_back(basePrereqs[i]);
    } else if (age > baseAge) {
      baseAge = age;
    }
  }
  const std::int32_t count = AgeCount(db);
  std::int32_t value = baseAge;
  for (const auto& effect : state.effects) {
    const auto n = static_cast<std::int32_t>(std::lround(effect.first));
    value = Clamp(effect.second == kRelAssign ? n : value + n, count);
  }

  const std::int32_t oldAge = [&] {
    const auto* prereqs = Field<char* const*>(copy.copy, kPrereqs);
    std::int32_t age = 0;
    for (std::uint8_t i = 0; i < Field<std::uint8_t>(copy.copy, kPrereqCount) && prereqs != nullptr; ++i) {
      const std::int32_t a = PrereqAge(db, prereqs[i]);
      age = a > age ? a : age;
    }
    return age;
  }();

  if (state.effects.empty()) {  // back to the database's prerequisites
    Field<char* const*>(copy.copy, kPrereqs) = basePrereqs;
    Field<std::uint8_t>(copy.copy, kPrereqCount) = baseCount;
    state.prereqs.clear();
  } else {
    if (value > 0) {
      if (!state.agePrereq) {
        state.agePrereq = std::make_unique<TechStatusPrereq>();
      }
      TechStatusPrereq& prereq = *state.agePrereq;
      std::memset(&prereq, 0, sizeof(prereq));
      prereq.vtable = kTechStatusVtable;
      prereq.type = kPrereqTechStatus;
      prereq.tech = Indicator(db, value);
      prereq.status = kStatusActive;
      next.push_back(&prereq);
    }
    if (next.size() > 0xFF) {
      uhc::Log(L"techAgeRequirement: %ls has too many prerequisites; left alone", TechName(db, techId).c_str());
      return;
    }
    Field<void**>(copy.copy, kPrereqs) = next.empty() ? nullptr : next.data();
    Field<std::uint8_t>(copy.copy, kPrereqCount) = static_cast<std::uint8_t>(next.size());
    state.prereqs.swap(next);  // the copy points at the new buffer; the old one goes with `next`
  }
  uhc::CommitTechDefinition(node, copy);

  char* root = Field<char*>(world, 0x7C);
  if (root != nullptr) {
    kSetDirty(root, playerId, true);
    kSetLastInLineDirty(root, playerId, true);
  }
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    uhc::Log(L"techAgeRequirement: player %d: %ls (tech %d) %ls %+d %ls: age %d -> %d (database %d, %u effect(s))",
             playerId, TechName(db, techId).c_str(), techId, unapply ? L"removed" : L"applied",
             static_cast<int>(std::lround(amount)), relativity == kRelAssign ? L"Assign" : L"Absolute", oldAge, value,
             baseAge, static_cast<unsigned>(state.effects.size()));
  }
}

}  // namespace

namespace uhc {

Outcome ApplyTechAgeRequirement(const Config& config) {
  const char* key = "techAgeRequirement";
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
  if (!VerifyAll(key, {&sites::kTechStatusPrereqVtable, &sites::kTechTreeSetDirty,
                       &sites::kTechTreeSetLastInLineDirty, &sites::kTechAgeTableRead}) ||
      !AddTechTechSubtype("AgeRequirement", &OnAgeRequirement, "AllowedAge")) {
    return Outcome::kFailed;
  }
  Log(L"%hs: the Data subtype AgeRequirement (and AllowedAge) on a Tech target changes that tech's age for the "
      L"player it reaches%ls (multiplayer unverified)",
      key, g_log ? L", every change logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

## cardAge

Contract: [cardAge](../porting-to-another-dll.md#cardage).

Besides the core helpers, it needs: [`techsubtypes.h`](helpers.md#tech-subtypes).

Sites: `HomeCityCardByTech` `0x8563EA` (38 B), `HomeCityDeckByIndex` `0x85674B` (30 B), `CardSendAgeCheck` `0x85A90A` (19 B).

### src/features/cardage.cpp

```cpp
// cardAge [log]: a tech effect changes, for the player it reaches, the age in which a home city card can be sent.
//
//   <Effect type="Data" subtype="CardAge" amount="-1" relativity="Absolute"><Target type="Tech">HCxxx</Target>
//
// Absolute shifts the card's age by `amount` ages; Assign sets it. The scale is 0-based (0 Age I / Discovery .. 3
// Age IV / Industrial, or 4 Age V / Imperial when ageFiveShipments is on). Each step is clamped to 0..3 (or 0..4
// with ageFiveShipments).
//
// Each player has their own home city (hc = [player+84h]), and each card's age ([card+18h]) lives in three copies:
// the master card list (hc+204h, count +208h), the in-game list (hc+228h, data +1Ch, count +20h), and each deck's
// card list ([hc+210h][i], count +214h). All three are updated for every card of the target tech, so the send gate,
// the shipment panel row and grey state, both card rollovers, "View All Cards" (including its By Age tabs) and the AI
// card functions all follow automatically. The shared card panel placement hooks (agefiveshipments.cpp /
// agefive_hooks.asm) move a card to its new age's row even though the game list cannot be re-sorted mid-game.
//
// Saved games already save the changed ages inside the home city, which loads before the tech tree replays its
// effects. In the post-load replay pass (loadPass = true), the handler records the effect without overwriting the
// saved age and recovers the base age if a later effect is applied or removed.
#include <windows.h>

#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../techsubtypes.h"

namespace {

constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +140h database
constexpr std::size_t kPlayerHomeCity = 0x84;
constexpr std::size_t kHcCards = 0x204;            // master cards array, count at +208h
constexpr std::size_t kHcDecks = 0x210;            // array of deck pointers, count at +214h
constexpr std::size_t kHcGameList = 0x228;         // embedded card list: data at +1Ch, count at +20h
constexpr std::size_t kListData = 0x1C;
constexpr std::size_t kListCount = 0x20;
constexpr std::size_t kCardSize = 0x28;
constexpr std::size_t kCardTech = 0x00;
constexpr std::size_t kCardAge = 0x18;
constexpr std::uint8_t kRelAbsolute = 1;
constexpr std::uint8_t kRelAssign = 3;
constexpr int kMaxLogLines = 400;

struct State {
  const char* hc = nullptr;
  const char* cards = nullptr;
  std::int32_t baseAge = 0;
  std::int32_t savedAge = 0;
  bool loadedFromSave = false;
  std::vector<std::pair<float, std::uint8_t>> effects;
};

std::map<std::pair<std::int32_t, std::int32_t>, State> g_states;
const char* g_lastWorld = nullptr;
std::uint32_t g_lastStep = 0;
bool g_inLoadPass = false;

bool g_log = false;
int g_logLines = 0;

template <typename T>
T& Field(const char* base, std::size_t offset) {
  return *reinterpret_cast<T*>(const_cast<char*>(base) + offset);
}

char* Game() { return *reinterpret_cast<char**>(kGameGlobal); }

std::wstring TechName(const char* db, std::int32_t tech) {
  if (db == nullptr) {
    return L"?";
  }
  const auto* names = Field<const wchar_t* const*>(db, 0x3824);
  const std::int32_t count = Field<std::int32_t>(db, 0x3828);
  if (names == nullptr || tech < 0 || tech >= count || names[tech] == nullptr) {
    return L"?";
  }
  return names[tech];
}

std::int32_t Clamp(std::int32_t age, std::int32_t maxAge) {
  if (age < 0) {
    return 0;
  }
  return age > maxAge ? maxAge : age;
}

std::int32_t Evaluate(std::int32_t baseAge, const std::vector<std::pair<float, std::uint8_t>>& effects,
                      std::int32_t maxAge) {
  std::int32_t value = baseAge;
  for (const auto& effect : effects) {
    const auto n = static_cast<std::int32_t>(std::lround(effect.first));
    value = Clamp(effect.second == kRelAssign ? n : value + n, maxAge);
  }
  return value;
}

// Recover the pre-effect base age that reproduces `savedAge` under the effects replayed from a saved game.
std::int32_t RecoverBaseAge(std::int32_t savedAge, const std::vector<std::pair<float, std::uint8_t>>& effects,
                            std::int32_t maxAge) {
  std::int32_t deltaSum = 0;
  for (const auto& effect : effects) {
    if (effect.second == kRelAbsolute) {
      deltaSum += static_cast<std::int32_t>(std::lround(effect.first));
    }
  }
  const std::int32_t guess = Clamp(savedAge - deltaSum, maxAge);
  if (Evaluate(guess, effects, maxAge) == savedAge) {
    return guess;
  }
  for (std::int32_t candidate = 0; candidate <= maxAge; ++candidate) {
    if (Evaluate(candidate, effects, maxAge) == savedAge) {
      return candidate;
    }
  }
  return Clamp(savedAge, maxAge);
}

// Finds the current age of the first card matching `techId` in the player's home city (master list, then game list,
// then decks). Returns false if the player's home city has no card for that tech.
bool FindCurrentCardAge(const char* hc, std::int32_t techId, std::int32_t* outAge) {
  const char* cards = Field<const char*>(hc, kHcCards);
  const std::int32_t count = Field<std::int32_t>(hc, kHcCards + 4);
  if (cards != nullptr && count > 0) {
    for (std::int32_t i = 0; i < count; ++i) {
      const char* card = cards + i * kCardSize;
      if (Field<std::int32_t>(card, kCardTech) == techId) {
        *outAge = Field<std::int32_t>(card, kCardAge);
        return true;
      }
    }
  }
  const char* gameList = hc + kHcGameList;
  const char* gameData = Field<const char*>(gameList, kListData);
  const std::int32_t gameCount = Field<std::int32_t>(gameList, kListCount);
  if (gameData != nullptr && gameCount > 0) {
    for (std::int32_t i = 0; i < gameCount; ++i) {
      const char* card = gameData + i * kCardSize;
      if (Field<std::int32_t>(card, kCardTech) == techId) {
        *outAge = Field<std::int32_t>(card, kCardAge);
        return true;
      }
    }
  }
  char* const* decks = Field<char* const*>(hc, kHcDecks);
  const std::int32_t deckCount = Field<std::int32_t>(hc, kHcDecks + 4);
  if (decks != nullptr && deckCount > 0) {
    for (std::int32_t d = 0; d < deckCount; ++d) {
      const char* deck = decks[d];
      if (deck == nullptr) {
        continue;
      }
      const char* data = Field<const char*>(deck, kListData);
      const std::int32_t n = Field<std::int32_t>(deck, kListCount);
      for (std::int32_t i = 0; i < n && data != nullptr; ++i) {
        const char* card = data + i * kCardSize;
        if (Field<std::int32_t>(card, kCardTech) == techId) {
          *outAge = Field<std::int32_t>(card, kCardAge);
          return true;
        }
      }
    }
  }
  return false;
}

int WriteCardAgeInArray(char* data, std::int32_t count, std::int32_t techId, std::int32_t newAge) {
  int updated = 0;
  if (data == nullptr || count <= 0) {
    return 0;
  }
  for (std::int32_t i = 0; i < count; ++i) {
    char* card = data + i * kCardSize;
    if (Field<std::int32_t>(card, kCardTech) == techId) {
      Field<std::int32_t>(card, kCardAge) = newAge;
      ++updated;
    }
  }
  return updated;
}

int WriteAllCardCopies(char* hc, std::int32_t techId, std::int32_t newAge) {
  int updated = 0;
  updated += WriteCardAgeInArray(Field<char*>(hc, kHcCards), Field<std::int32_t>(hc, kHcCards + 4), techId, newAge);
  char* gameList = hc + kHcGameList;
  updated += WriteCardAgeInArray(Field<char*>(gameList, kListData), Field<std::int32_t>(gameList, kListCount), techId,
                                 newAge);
  char* const* decks = Field<char* const*>(hc, kHcDecks);
  const std::int32_t deckCount = Field<std::int32_t>(hc, kHcDecks + 4);
  if (decks != nullptr && deckCount > 0) {
    for (std::int32_t d = 0; d < deckCount; ++d) {
      char* deck = decks[d];
      if (deck == nullptr) {
        continue;
      }
      updated +=
          WriteCardAgeInArray(Field<char*>(deck, kListData), Field<std::int32_t>(deck, kListCount), techId, newAge);
    }
  }
  return updated;
}

void OnCardAge(char* player, char* node, std::int32_t, float amount, std::uint8_t relativity, bool unapply,
               bool loadPass) {
  char* game = Game();
  char* db = game == nullptr ? nullptr : Field<char*>(game, 0x140);
  char* world = game == nullptr ? nullptr : Field<char*>(game, 0x13C);
  const char* def = Field<const char*>(node, 0);
  if (db == nullptr || world == nullptr || def == nullptr) {
    return;
  }
  const std::uint32_t step = Field<std::uint32_t>(world, 0xF8);
  if (loadPass) {
    if (!g_inLoadPass) {
      g_inLoadPass = true;
      g_states.clear();
      g_lastWorld = world;
    }
  } else {
    g_inLoadPass = false;
    if (world != g_lastWorld || step < g_lastStep) {
      g_states.clear();
      g_lastWorld = world;
    }
  }
  g_lastStep = step;

  const std::int32_t playerId = Field<std::int32_t>(player, 0);
  const std::int32_t techId = Field<std::int32_t>(def, 0);
  if (relativity != kRelAbsolute && relativity != kRelAssign) {
    uhc::Log(L"cardAge: an effect on %ls with relativity %u (only Absolute or Assign); ignored",
             TechName(db, techId).c_str(), relativity);
    return;
  }
  char* hc = Field<char*>(player, kPlayerHomeCity);
  if (hc == nullptr) {
    return;
  }
  std::int32_t currentAge = 0;
  if (!FindCurrentCardAge(hc, techId, &currentAge)) {
    return;  // this player's home city does not have a card for this tech
  }
  const std::int32_t maxAge = uhc::AgeFiveShipmentsActive() ? 4 : 3;
  const char* cardsPtr = Field<const char*>(hc, kHcCards);
  State& state = g_states[{playerId, techId}];
  if (state.hc != hc || state.cards != cardsPtr) {
    state.hc = hc;
    state.cards = cardsPtr;
    state.baseAge = currentAge;
    state.savedAge = currentAge;
    state.loadedFromSave = loadPass;
    state.effects.clear();
  }

  if (loadPass) {
    if (!unapply) {
      state.loadedFromSave = true;
      state.savedAge = currentAge;
      state.effects.emplace_back(amount, relativity);
      if (g_log && g_logLines < kMaxLogLines) {
        ++g_logLines;
        uhc::Log(L"cardAge: player %d: %ls (tech %d) replayed after load (%+d %ls): kept saved age %d (%u effect(s))",
                 playerId, TechName(db, techId).c_str(), techId, static_cast<int>(std::lround(amount)),
                 relativity == kRelAssign ? L"Assign" : L"Absolute", currentAge,
                 static_cast<unsigned>(state.effects.size()));
      }
    }
    return;
  }

  if (state.loadedFromSave) {
    state.baseAge = RecoverBaseAge(state.savedAge, state.effects, maxAge);
    state.loadedFromSave = false;
  }
  if (unapply) {
    bool removed = false;
    for (auto it = state.effects.begin(); it != state.effects.end(); ++it) {
      if (it->first == amount && it->second == relativity) {
        state.effects.erase(it);
        removed = true;
        break;
      }
    }
    if (!removed) {
      return;
    }
  } else {
    state.effects.emplace_back(amount, relativity);
  }

  const std::int32_t newAge = Evaluate(state.baseAge, state.effects, maxAge);
  const int updated = WriteAllCardCopies(hc, techId, newAge);
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    uhc::Log(L"cardAge: player %d: %ls (tech %d) %ls %+d %ls: age %d -> %d (base %d, clamp 0..%d, %d copies, "
             L"%u effect(s))",
             playerId, TechName(db, techId).c_str(), techId, unapply ? L"removed" : L"applied",
             static_cast<int>(std::lround(amount)), relativity == kRelAssign ? L"Assign" : L"Absolute", currentAge,
             newAge, state.baseAge, maxAge, updated, static_cast<unsigned>(state.effects.size()));
  }
}

}  // namespace

namespace uhc {

Outcome ApplyCardAge(const Config& config) {
  const char* key = "cardAge";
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
  if (!VerifyAll(key, {&sites::kHomeCityCardByTech, &sites::kHomeCityDeckByIndex, &sites::kCardSendAgeCheck}) ||
      !InstallCardPanelPlacement(key, false, true) ||
      !AddTechTechSubtype("CardAge", nullptr, &OnCardAge)) {
    return Outcome::kFailed;
  }
  Log(L"%hs: the Data subtype CardAge on a Tech target changes that home city card's sending age for the player it "
      L"reaches (clamped to 0..%d)%ls (multiplayer unverified)",
      key, AgeFiveShipmentsActive() ? 4 : 3, g_log ? L", every change logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```

## techIcon

Contract: [techIcon](../porting-to-another-dll.md#techicon).

Besides the core helpers, it needs: [`techdefcopy.h`](helpers.md#per-player-tech-definitions), [`techsubtypes.h`](helpers.md#tech-subtypes).

Sites: `TechTreeSetDirty` `0x506A41` (30 B), `TextureByName` `0x58E3EB` (11 B), `TechIconTagApply` `0x621143` (54 B).

### src/features/techicon.cpp

```cpp
// techIcon [log]: a tech effect changes, for the player it reaches, the icon of another tech (or home city card).
//
//   <Effect type="Data" subtype="TechIcon" icon="path\to\icon" amount="0" relativity="Assign">
//     <Target type="Tech">X</Target>
//   </Effect>
//
// A tech definition's icon ([def+14h]) is an ID in the texture manager's name table, set once from <Icon> while the
// techs load via FUN_0058E3EB([0xC66044]+6A8h, path, loadNow=0, 0, -1). Our parse callback resolves `icon="..."`
// through the same call at load time and stores the ID in effect+10h, which the tech apply/unapply routines pass on.
//
// Applying the effect gives the player a private copy of the target tech's definition (src/techdefcopy.h, shared with
// techRenameEffect and techAgeRequirement) and writes the new icon ID to [copy+14h]. Unapplying drops that entry and
// restores the previous applied icon or the database's original icon. After a change during a live game, the player's
// tech tree is marked dirty (0x506A41) so an already-open command panel refreshes on the next update.
//
// Every in-game screen that draws a tech icon reads [[entry]+14h] through the player's node of the tech, and each takes
// the OWNER's entry: the command panel (normal and minimised), the native and trade route panels, the selection
// panel's shipment and research queues, "trains and contains", and the home city deck panel FUN_009A5658, own or
// another player's (the player summary's "View HC" passes the viewed player, 0x9A5786; 0x511924 on it at 0x9A5A0F).
// So the owner and anyone viewing the owner's home city see the changed icon with no hook of this key. The help
// dialog (base node), "View All Cards", "Build a Deck" and the deck editor (the database's base node TT0, outside a
// game only: no player tech effect exists there) keep the database's icon.
#include <windows.h>

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../techdefcopy.h"
#include "../techsubtypes.h"

namespace {

constexpr std::uint32_t kAppGlobal = 0x00C66044;   // app; +6A8h texture manager
constexpr std::uint32_t kGameGlobal = 0x00C66234;  // game; +13Ch world, +140h database
constexpr std::size_t kTextureMgrOffset = 0x6A8;
constexpr std::size_t kEffectField = 0x10;
constexpr std::size_t kDefIconId = 0x14;
constexpr int kMaxLogLines = 400;

using XmlAttributeFn = bool(__thiscall*)(const void* node, const char* name, const void** out);
const auto kXmlAttribute = reinterpret_cast<XmlAttributeFn>(0x00598F37);
using TextureByNameFn = std::int32_t(__thiscall*)(void* mgr, const wchar_t* path, std::uint32_t loadNow,
                                                  std::uint32_t a3, std::int32_t a4);
const auto kTextureByName = reinterpret_cast<TextureByNameFn>(0x0058E3EB);
using SetDirtyFn = void(__thiscall*)(char* root, std::int32_t playerId, bool dirty);
const auto kSetDirty = reinterpret_cast<SetDirtyFn>(0x00506A41);

struct State {
  std::uint32_t generation = 0;
  std::vector<std::int32_t> icons;  // applied icon IDs, in order; last wins
};

std::map<std::pair<std::int32_t, std::int32_t>, State> g_states;
std::map<std::int32_t, std::wstring> g_iconPaths;

bool g_log = false;
int g_logLines = 0;

template <typename T>
T& Field(const char* base, std::size_t offset) {
  return *reinterpret_cast<T*>(const_cast<char*>(base) + offset);
}

char* Game() { return *reinterpret_cast<char**>(kGameGlobal); }

std::wstring TechName(const char* db, std::int32_t tech) {
  if (db == nullptr) {
    return L"?";
  }
  const auto* names = Field<const wchar_t* const*>(db, 0x3824);
  const std::int32_t count = Field<std::int32_t>(db, 0x3828);
  if (names == nullptr || tech < 0 || tech >= count || names[tech] == nullptr) {
    return L"?";
  }
  return names[tech];
}

const wchar_t* IconPath(std::int32_t id) {
  const auto it = g_iconPaths.find(id);
  return it == g_iconPaths.end() ? L"?" : it->second.c_str();
}

bool ParseTechIcon(void*, char* effect, const char* node) {
  if (effect == nullptr || node == nullptr) {
    return false;
  }
  const void* attribute = nullptr;
  if (!kXmlAttribute(node, "icon", &attribute) || attribute == nullptr) {
    uhc::Log(L"techIcon: a TechIcon effect has no icon='...' attribute; effect dropped");
    return false;
  }
  const wchar_t* path = *static_cast<const wchar_t* const*>(attribute);
  if (path == nullptr || *path == L'\0') {
    uhc::Log(L"techIcon: a TechIcon effect has an empty icon='...' attribute; effect dropped");
    return false;
  }
  char* app = *reinterpret_cast<char**>(kAppGlobal);
  if (app == nullptr) {
    uhc::Log(L"techIcon: texture manager unavailable while reading icon '%ls'; effect dropped", path);
    return false;
  }
  const std::int32_t iconId = kTextureByName(app + kTextureMgrOffset, path, 0, 0, -1);
  if (iconId < 0) {
    uhc::Log(L"techIcon: could not register icon '%ls'; effect dropped", path);
    return false;
  }
  Field<std::int32_t>(effect, kEffectField) = iconId;
  g_iconPaths[iconId] = path;
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    uhc::Log(L"techIcon: read TechIcon icon='%ls' -> texture ID %d", path, iconId);
  }
  return true;
}

void OnTechIcon(char* player, char* node, std::int32_t iconId, float, std::uint8_t, bool unapply, bool loadPass) {
  char* game = Game();
  char* db = game == nullptr ? nullptr : Field<char*>(game, 0x140);
  char* world = game == nullptr ? nullptr : Field<char*>(game, 0x13C);
  const char* def = Field<const char*>(node, 0);
  if (db == nullptr || world == nullptr || def == nullptr || iconId < 0) {
    return;
  }
  const std::int32_t playerId = Field<std::int32_t>(player, 0);
  const std::int32_t techId = Field<std::int32_t>(def, 0);

  const uhc::TechDefinitionCopy copy = uhc::PrivateTechDefinition(playerId, techId, node);
  if (copy.copy == nullptr || copy.base == nullptr) {
    return;
  }
  State& state = g_states[{playerId, techId}];
  if (state.generation != copy.generation) {
    state.generation = copy.generation;
    state.icons.clear();
  }
  const std::int32_t oldIconId = Field<std::int32_t>(copy.copy, kDefIconId);
  const std::int32_t baseIconId = Field<std::int32_t>(copy.base, kDefIconId);
  if (unapply) {
    bool removed = false;
    for (auto it = state.icons.rbegin(); it != state.icons.rend(); ++it) {
      if (*it == iconId) {
        state.icons.erase(std::next(it).base());
        removed = true;
        break;
      }
    }
    if (!removed) {
      return;
    }
  } else {
    state.icons.push_back(iconId);
  }

  const std::int32_t newIconId = state.icons.empty() ? baseIconId : state.icons.back();
  Field<std::int32_t>(copy.copy, kDefIconId) = newIconId;
  uhc::CommitTechDefinition(node, copy);

  if (!loadPass) {
    char* root = Field<char*>(world, 0x7C);
    if (root != nullptr) {
      kSetDirty(root, playerId, true);  // triggers 0x509618 -> 0x68FDC0 to refresh an open command panel
    }
  }
  if (g_log && g_logLines < kMaxLogLines) {
    ++g_logLines;
    uhc::Log(L"techIcon: player %d: %ls (tech %d) %ls icon %d (%ls): %d -> %d (base %d, %u effect(s))", playerId,
             TechName(db, techId).c_str(), techId, unapply ? L"removed" : L"applied", iconId, IconPath(iconId),
             oldIconId, newIconId, baseIconId, static_cast<unsigned>(state.icons.size()));
  }
}

}  // namespace

namespace uhc {

Outcome ApplyTechIcon(const Config& config) {
  const char* key = "techIcon";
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
  if (!VerifyAll(key, {&sites::kTextureByName, &sites::kTechIconTagApply, &sites::kTechTreeSetDirty}) ||
      !AddTechTechSubtype("TechIcon", &ParseTechIcon, &OnTechIcon)) {
    return Outcome::kFailed;
  }
  Log(L"%hs: the Data subtype TechIcon (icon='...') on a Tech target changes that tech's icon for the player it "
      L"reaches (the owner and every player viewing the owner's home city see it)%ls (multiplayer unverified)",
      key, g_log ? L", every change logged" : L"");
  return Outcome::kApplied;
}

}  // namespace uhc
```
