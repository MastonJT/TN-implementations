// customAbstractTypes [file]: registers every name of an abstract-types file as an extra abstract
// unit type (unittypes.h), so protoy.xml, techtrees, auras and XS (cUnitType<Name>) can use it
// like a built-in type. Stock drops any <UnitType> that is not on its compiled-in list.
//
// File format (default customabstracttypes.xml in the build's data folder, hostfiles.h):
//   <AbstractTypes>
//     <AbstractType stringId="430103">AbstractLightCavalry</AbstractType>  <!-- comment -->
//     <AbstractType>AbstractTrainLimitOne</AbstractType>
//   </AbstractTypes>
// Names are registered in file order, before the types other features request, so their IDs do
// not depend on which other keys are set.
//
// stringId is the type's name in the string table. The game names a unit type with FUN_0070420C, a
// chain of compares with the stock types; a type that is not on it has no name, and the rollover of
// a tech or card skips every effect that needs it (the target of "Infantry: Changes Hitpoints by
// 10%"). The hook at the chain's end names the types of the file; the stock names come first.
#include <windows.h>

#include <cctype>
#include <cstdint>
#include <deque>
#include <set>
#include <string>

#include "../features.h"
#include "../generated/sites.h"
#include "../log.h"
#include "../patch.h"
#include "../unittypes.h"
#include "../xmllist.h"

namespace {

struct BString {
  wchar_t* text;
};

struct Type {
  std::int32_t id = -1;  // written on every database load, -1 until then
  std::int32_t stringId = -1;
};

using BStringLoadIdFn = BString*(__thiscall*)(BString* self, std::int32_t id);
const auto kBStringLoadId = reinterpret_cast<BStringLoadIdFn>(0x00447719);

// RequestAbstractUnitType keeps a pointer to each ID: a deque never moves its elements.
std::deque<Type> g_types;

}  // namespace

extern "C" {
void UhcAbstractTypeNameHook();

// The name of a type the stock list does not have; false leaves it without one, as stock does.
bool __stdcall UhcAbstractTypeName(std::int32_t type, BString* out) {
  if (type < 0) {
    return false;
  }
  for (const Type& entry : g_types) {
    if (entry.id == type && entry.stringId >= 0) {
      kBStringLoadId(out, entry.stringId);
      return out->text != nullptr;
    }
  }
  return false;
}
}

namespace uhc {
namespace {

bool HookNames() {
  if (!VerifyAll("customAbstractTypes names", {&sites::kUnitTypeNameTail, &sites::kBStringLoadId})) {
    return false;
  }
  return WriteJmp(0x00704948, reinterpret_cast<const void*>(&UhcAbstractTypeNameHook), 5);
}

}  // namespace

Outcome ApplyCustomAbstractTypes(const Config& config) {
  const Config::Args* args = config.First("customAbstractTypes");
  if (args == nullptr) {
    return Outcome::kNotConfigured;
  }
  std::wstring path;
  std::string text;
  if (!ReadDataListFile(args->empty() ? std::string() : args->front(), L"customabstracttypes.xml", &path,
                        &text)) {
    Log(L"customAbstractTypes: cannot read %ls (error %lu)", path.c_str(), GetLastError());
    return Outcome::kFailed;
  }
  int bad = 0;
  const std::deque<XmlListEntry> entries = ParseXmlList(text, "abstracttype", &bad);
  if (entries.empty()) {
    Log(L"customAbstractTypes: no <AbstractType> name in %ls", path.c_str());
    return Outcome::kFailed;
  }
  std::set<std::string> seen;
  int withString = 0;
  for (const XmlListEntry& entry : entries) {
    std::string key = entry.name;
    for (char& c : key) {
      c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    if (!seen.insert(key).second) {
      Log(L"customAbstractTypes: %hs is listed twice; the second is ignored", entry.name.c_str());
      continue;
    }
    g_types.push_back({-1, entry.stringId});
    if (!RequestAbstractUnitType(entry.name.c_str(), &g_types.back().id)) {
      return Outcome::kFailed;
    }
    withString += entry.stringId >= 0 ? 1 : 0;
  }
  if (bad > 0) {
    Log(L"customAbstractTypes: %d entr%ls with an empty or invalid name (letters, digits, _) ignored", bad,
        bad == 1 ? L"y" : L"ies");
  }
  // The types work without their names, so a failed name hook does not fail the key.
  const wchar_t* names = withString == 0 ? L"" : HookNames() ? L", used as its name" : L", names FAILED";
  Log(L"customAbstractTypes: %zu abstract types from %ls (%d with a stringId%ls); IDs are "
      L"logged as `unit types:` on each data load",
      g_types.size(), path.c_str(), withString, names);
  return Outcome::kApplied;
}

}  // namespace uhc
