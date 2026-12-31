// Feature registry: one entry per uhc.cfg key (or key group), applied in a fixed order.
#pragma once

#include <cstddef>
#include <cstdint>

#include "config.h"

namespace uhc {

enum class Outcome { kNotConfigured, kApplied, kFailed };

struct Feature {
  const char* name;
  Outcome (*apply)(const Config& config);
};

Outcome ApplyCustomAbstractTypes(const Config& config);
Outcome ApplyRemoveConversionRestriction(const Config& config);
Outcome ApplyIgnoreRegistryPath(const Config& config);
Outcome ApplyDeckCardCount(const Config& config);
Outcome ApplyCivDeckSize(const Config& config);
Outcome ApplyTrimDecks(const Config& config);
Outcome ApplyPopLimit(const Config& config);
Outcome ApplyDecimalPopulation(const Config& config);
Outcome ApplyNoAiLimit(const Config& config);
Outcome ApplyCustomRevolutionBanners(const Config& config);
Outcome ApplyRemoveFameRestriction(const Config& config);
Outcome ApplyHcShipmentPointFallback(const Config& config);
Outcome ApplyHealNonIdle(const Config& config);
Outcome ApplySmartHealTargets(const Config& config);
Outcome ApplyDamageOverTime(const Config& config);
Outcome ApplyDamagePropagation(const Config& config);
Outcome ApplyShieldAuras(const Config& config);
Outcome ApplyDodge(const Config& config);
Outcome ApplySpreadAnyAccuracy(const Config& config);
Outcome ApplyLiveBuildingWorkRate(const Config& config);
Outcome ApplyWorkRateByAbstractType(const Config& config);
Outcome ApplyAutoGatherScaleByContained(const Config& config);
Outcome ApplyContainedUnitsROF(const Config& config);
Outcome ApplyNumberOfShots(const Config& config);
Outcome ApplyMultiLaunchpoint(const Config& config);
Outcome ApplyRetargetInAction(const Config& config);
Outcome ApplyDesperateFight(const Config& config);
Outcome ApplyHandReachCharge(const Config& config);
Outcome ApplyHandChargeRetarget(const Config& config);
Outcome ApplyAttackOrderApproach(const Config& config);
Outcome ApplyPowerShots(const Config& config);
Outcome ApplyAttackTargetLock(const Config& config);
Outcome ApplyTurretArc(const Config& config);
Outcome ApplyUnitResourceAuras(const Config& config);
Outcome ApplyResourceGatherAuras(const Config& config);
Outcome ApplyResourceDebt(const Config& config);
Outcome ApplyCostEscalationTechs(const Config& config);
Outcome ApplyRandomCost(const Config& config);
Outcome ApplyTrainBatchSize(const Config& config);
Outcome ApplyRoundRobinTrain(const Config& config);
Outcome ApplyIncreasingTrainBlocks(const Config& config);
Outcome ApplyTrainTimeIncrease(const Config& config);
Outcome ApplyCivNotDeleteable(const Config& config);
Outcome ApplyLevyMessages(const Config& config);
Outcome ApplyPopCapBuildMessage(const Config& config);
Outcome ApplyResearchInAllSelected(const Config& config);
Outcome ApplyPillageGold(const Config& config);
Outcome ApplyTimedTechs(const Config& config);
Outcome ApplyVeterancyBonus(const Config& config);
Outcome ApplyKillSpawn(const Config& config);
Outcome ApplyHcTargetTechs(const Config& config);
Outcome ApplyPerCivEffects(const Config& config);
Outcome ApplyDetonationDeath(const Config& config);
Outcome ApplyLowHitpointHeal(const Config& config);
Outcome ApplyPassiveAbilities(const Config& config);
Outcome ApplyMovingAttack(const Config& config);
Outcome ApplyAnnexFacing(const Config& config);
Outcome ApplyDeadReplacementAtZeroInventory(const Config& config);
Outcome ApplyAccuracyTechs(const Config& config);
Outcome ApplyCratePriority(const Config& config);
Outcome ApplySharedBuildLimit(const Config& config);
Outcome ApplyDisplayedRange(const Config& config);
Outcome ApplyLinkedResource(const Config& config);
Outcome ApplyUnitTypeTechs(const Config& config);
Outcome ApplyAuraStacking(const Config& config);
Outcome ApplyDataLint(const Config& config);
Outcome ApplyDoNotQueue(const Config& config);
Outcome ApplyNextResearchFree(const Config& config);
Outcome ApplyNextBuildFree(const Config& config);
Outcome ApplyResearchGrants(const Config& config);
Outcome ApplyShipTechLimit(const Config& config);
Outcome ApplyResearchLimit(const Config& config);
Outcome ApplyResendableCards(const Config& config);
Outcome ApplyQuickArrivalCards(const Config& config);
Outcome ApplyAgeUpBarTechs(const Config& config);
Outcome ApplyHomeCityTechsInUnits(const Config& config);
Outcome ApplyKillBountyTechs(const Config& config);
Outcome ApplyTeamKillBounty(const Config& config);
Outcome ApplyResourceBounty(const Config& config);
Outcome ApplyCantBeSlowed(const Config& config);
Outcome ApplyStealthTargeting(const Config& config);
Outcome ApplyAutoScout(const Config& config);
Outcome ApplyMoveStart(const Config& config);
Outcome ApplyTowBend(const Config& config);
Outcome ApplyTowTurn(const Config& config);
Outcome ApplyHitchToMove(const Config& config);
Outcome ApplyKeepModeChange(const Config& config);
Outcome ApplyModeCheer(const Config& config);
Outcome ApplyHitchBehind(const Config& config);
Outcome ApplyHideInactiveMode(const Config& config);
Outcome ApplyFadeAttached(const Config& config);
Outcome ApplyGroupKeepsPace(const Config& config);
Outcome ApplyAutoGatherFrom(const Config& config);
Outcome ApplyBuildingGather(const Config& config);
Outcome ApplyHerdWalkAwayFix(const Config& config);
Outcome ApplyResearchOnTheMove(const Config& config);
Outcome ApplyTransformChecks(const Config& config);
Outcome ApplyInventoryByHitpoints(const Config& config);
Outcome ApplyCustomWalls(const Config& config);
Outcome ApplyDirectionalAttack(const Config& config);
Outcome ApplySnareValues(const Config& config);
Outcome ApplyTechPrereqRecheck(const Config& config);
Outcome ApplyOrPrereqsQty(const Config& config);
Outcome ApplyShipmentCounts(const Config& config);
Outcome ApplyFreeUnitsPerBuilding(const Config& config);
Outcome ApplyAgeFiveShipments(const Config& config);
// agefiveshipments.cpp: the shared card-panel row/column placement hooks at 0x9A5A22/0x9A5A7C, 0x9A0489/0x9A04B0,
// 0x9A77BE/0x9A77E5, shared by ageFiveShipments and cardAge.
bool AgeFiveShipmentsActive();
bool InstallCardPanelPlacement(const char* feature, bool ageFive, bool outOfOrder);
Outcome ApplyKothTimer(const Config& config);
Outcome ApplyKothBaseProtection(const Config& config);
Outcome ApplyMaintainWaitForPop(const Config& config);
Outcome ApplyTransformUpdatesLos(const Config& config);
Outcome ApplyBroadsideMuzzleLimit(const Config& config);
Outcome ApplyBroadsideSoundSet(const Config& config);
Outcome ApplyBroadsideMuzzleEffect(const Config& config);
Outcome ApplyBroadsideAim(const Config& config);
Outcome ApplyBroadsideArc(const Config& config);
Outcome ApplyBroadsideBothSides(const Config& config);
Outcome ApplyLandBroadside(const Config& config);
Outcome ApplyAbilitySlots(const Config& config);
Outcome ApplyWonderPanelSkipAuras(const Config& config);
Outcome ApplyNativePreview(const Config& config);
Outcome ApplyLifespanAfterConstruction(const Config& config);
Outcome ApplyGaiaSocketsOnly(const Config& config);
Outcome ApplyCustomHotkeyContexts(const Config& config);
Outcome ApplyShowButtonHotkeys(const Config& config);
Outcome ApplyCivSpecificTechText(const Config& config);

// hotkeys.cpp: a context name the tooltip key lookup FUN_008F8F5E also searches, after the stock ones and
// customHotkeyContexts' (writes that key's hook at 0x8F9696 if it is not on).
bool AddTooltipKeyContext(const char* feature, const wchar_t* name);
Outcome ApplySnareOnlyHitUnit(const Config& config);
Outcome ApplyTechRenameEffect(const Config& config);
Outcome ApplyTechAgeRequirement(const Config& config);
Outcome ApplyCardAge(const Config& config);
Outcome ApplyCardCountBadges(const Config& config);
Outcome ApplySliderArt(const Config& config);
Outcome ApplyWheelScrollsText(const Config& config);
Outcome ApplyTechIcon(const Config& config);
Outcome ApplyNoCorpseDopples(const Config& config);
Outcome ApplyDanceBonusCivs(const Config& config);
Outcome ApplyStartingTc(const Config& config);
Outcome ApplyCivFirstTc(const Config& config);
Outcome ApplyScenarioCivs(const Config& config);
Outcome ApplyTransformInventory(const Config& config);
Outcome ApplyTransformSpan(const Config& config);
Outcome ApplyNoTrainNearEnemyTc(const Config& config);
Outcome ApplyOverhealHitpointBars(const Config& config);
Outcome ApplyOverhealSources(const Config& config);
Outcome ApplyOverhealDecay(const Config& config);
Outcome ApplyHealHitpointBars(const Config& config);
Outcome ApplySteadyHitpointBars(const Config& config);
Outcome ApplyInventoryBars(const Config& config);
Outcome ApplyShowGatherRate(const Config& config);
Outcome ApplyMultiplierDecimals(const Config& config);
Outcome ApplyAttackTypeIcons(const Config& config);
Outcome ApplyMinUiStats(const Config& config);
Outcome ApplyMinUiLayout(const Config& config);
Outcome ApplyLegacyMinUi(const Config& config);
Outcome ApplyBuildingWorkRateAuras(const Config& config);
Outcome ApplyRendererOption(const Config& config);
Outcome ApplyPerfStats(const Config& config);
Outcome ApplyFileIo(const Config& config);
Outcome ApplyFastVertexFill(const Config& config);
// True once fastVertexFill replaced the cloth flags' fill loops in this run (applied, not `verify`). rendererOption
// reads it when the game calls Direct3DCreate9, after every key has applied.
bool FastVertexFillActive();
Outcome ApplyFastLastInLine(const Config& config);
Outcome ApplyXsErrorLog(const Config& config);
Outcome ApplyMultipleInstances(const Config& config);
Outcome ApplyLanAutoStart(const Config& config);
bool LanAutoStartAgain(const char* saved);  // tests only, through perfExecFile
Outcome ApplyHomeCitySpeed(const Config& config);
bool SetHomeCitySpeed(float factor);  // tests only, through perfExecFile; false when perfHomeCitySpeed is off
Outcome ApplyEditorSearch(const Config& config);
Outcome ApplyEditorAutosave(const Config& config);
Outcome ApplyPlayerIcon(const Config& config);
Outcome ApplyMatchPortraitFix(const Config& config);
Outcome ApplyRandomMapPick(const Config& config);
Outcome ApplyRandomCivLobby(const Config& config);
Outcome ApplyLobbyDecks(const Config& config);
Outcome ApplyHomeCityRename(const Config& config);
Outcome ApplyCivlessPlayerGuard(const Config& config);
Outcome ApplyPlugins(const Config& config);
Outcome ApplyAsianCivs(const Config& config);
Outcome ApplyTwoScoutCivs(const Config& config);
Outcome ApplyMarketUnits(const Config& config);
Outcome ApplyExplorerUnits(const Config& config);
Outcome ApplyNativeCivs(const Config& config);
Outcome ApplyBigButton(const Config& config);
Outcome ApplyAgeUpBuildings(const Config& config);
Outcome ApplyPoliticianPlacesFix(const Config& config);
Outcome ApplyPoliticianEnablesTech(const Config& config);
// politicianplaces.cpp: the European age-up dialog's hook at 0x81A45A, shared by politicianPlacesFix and
// politicianEnablesTech. The observer sees each politician the list builder accepts (the dialog, its tech status) and
// the place it is about to fill, before the builder fills it.
using PoliticianPlaceObserver = void (*)(char* dlg, const char* techStatus, int place);
bool InstallPoliticianPlaceHook(const char* feature);
bool AddPoliticianPlaceObserver(PoliticianPlaceObserver observer, const char* feature);
Outcome ApplyFarmAnim(const Config& config);
Outcome ApplyFarmingRadius(const Config& config);
Outcome ApplyWonderCivUnitType(const Config& config);
Outcome ApplyTrainSingleAbstractType(const Config& config);
Outcome ApplyKbUnitSyscalls(const Config& config);
Outcome ApplyCustomProtoUnitCommands(const Config& config);
Outcome ApplyMultiArmor(const Config& config);
Outcome ApplyBetterFreeDynamicUnit(const Config& config);
Outcome ApplyIfTechObtainableOverLimit(const Config& config);
Outcome ApplyNoWalkFarm(const Config& config);
Outcome ApplyRepairWallGlobal(const Config& config);
Outcome ApplyCompatMode(const Config& config);
Outcome ApplyGatherFix(const Config& config);
Outcome ApplyRofFix(const Config& config);
Outcome ApplyStunMovingTargetFix(const Config& config);
Outcome ApplyNoDamageOnUnbuiltFoundations(const Config& config);
Outcome ApplyTruckAttackResourceFix(const Config& config);
Outcome ApplyFallenHeroTacticsFix(const Config& config);
Outcome ApplyImpactBoneFix(const Config& config);
Outcome ApplyCustomImpactTypes(const Config& config);
Outcome ApplyReturningProjectile(const Config& config);
// dance.cpp: the four fire pit dance gates, shared by danceBonusCivs and nativeCivs.
bool InstallDanceGates(const char* feature);
bool AddDanceCivs(const std::vector<std::string>& names, const char* feature);
// Puts FirstTC first in hcShipmentPointFallback's list, and installs its hook if the key is off. For firstTC,
// which applies after that key.
bool AddFirstTcShipmentPoint();
Outcome ApplySelectionLimit(const Config& config);
Outcome ApplyLoadingScreenCount(const Config& config);
Outcome ApplyModelCacheLimit(const Config& config);
Outcome ApplyDmgPartBoneFix(const Config& config);
Outcome ApplyFaithResource(const Config& config);
Outcome ApplyEnableAllTeams(const Config& config);
Outcome ApplyTechGadgets(const Config& config);
Outcome ApplyCultureUi(const Config& config);
Outcome ApplyCommandPages(const Config& config);
Outcome ApplyAgeUpTitles(const Config& config);
Outcome ApplyIncomeRates(const Config& config);
Outcome ApplyGatherBoth(const Config& config);
// gatherauras.cpp: the resourceGatherAuras multiplier for a gatherer on targetProto for one resource (1.0 when off).
float GatherAuraFactorFor(const char* unit, const char* targetProto, std::int32_t resource);
// gatherboth.cpp: the live per-resource rates of a gatherer working a gatherBoth target; false when off or inactive.
bool GatherBothRates(const char* world, const char* unit, std::int32_t* resources, float* rates, std::int32_t maxCount,
                     std::int32_t* outCount, std::int32_t* outTarget = nullptr);
Outcome ApplySelectFattened(const Config& config);
Outcome ApplyOverlappingGroups(const Config& config);
Outcome ApplyFilledDecals(const Config& config);
Outcome ApplyProgressPieDemo(const Config& config);
Outcome ApplyNurseryFactor(const Config& config);
Outcome ApplyGarrisonConvert(const Config& config);
Outcome ApplyPartisans(const Config& config);
// garrisonConvert: the progress of a building's conversions, for the panels: false when nobody inside qualifies;
// else the share of the delay the unit in progress has spent (1 with no delay) and how many units qualify.
bool GarrisonConvertProgress(const char* building, float* fraction, std::int32_t* waiting);

// menuOptions is not in this list: ApplyFeatures applies it before the first key (menuoptions.h), since it decides
// which of the keys it names the list then sees.
inline constexpr Feature kFeatures[] = {
    // First: its types get their IDs before any other feature requests one.
    {"customAbstractTypes", ApplyCustomAbstractTypes},
    {"removeConversionRestriction", ApplyRemoveConversionRestriction},
    {"ignoreRegistryPath", ApplyIgnoreRegistryPath},
    {"deckCardCount", ApplyDeckCardCount},
    // Runs the stock body, so any order with deckCardCount works; the hook is on the head, outside its bytes.
    {"civDeckSize", ApplyCivDeckSize},
    // After civDeckSize: it cuts a deck to the limit that key lowers.
    {"trimDecks", ApplyTrimDecks},
    {"basePop/extraPop", ApplyPopLimit},
    // After basePop/extraPop: it scales their cap hook, and installs it when they did not.
    {"decimalPopulation", ApplyDecimalPopulation},
    {"noAILimit/noAILimitV2", ApplyNoAiLimit},
    {"customRevolutionBanners", ApplyCustomRevolutionBanners},
    {"removeFameRestriction", ApplyRemoveFameRestriction},
    {"hcShipmentPointFallback", ApplyHcShipmentPointFallback},
    {"healNonIdle", ApplyHealNonIdle},
    {"smartHealTargets", ApplySmartHealTargets},
    {"damageOverTime", ApplyDamageOverTime},
    // After damageOverTime: both go through the shared TakeDamage wrapper (takedamage.h), this one as its handler,
    // damageOverTime as its observer (the attach sees the whole shared hit).
    {"damagePropagation", ApplyDamagePropagation},
    // After damagePropagation: both are handlers of the shared TakeDamage wrapper and the first that answers deals the
    // hit, so a hit on a connected building is shared by that key only.
    {"shieldAuras", ApplyShieldAuras},
    {"dodgeAnyUnit/dodgeChance/dodgeSoundSet/criticalSoundSet", ApplyDodge},
    // After damageOverTime: both read action tags through the shared hook (actiontags.h), in this order.
    {"spreadAnyAccuracy", ApplySpreadAnyAccuracy},
    // After spreadAnyAccuracy: both read action tags through the shared hook (actiontags.h) and tick after each world
    // update (worldtick.h), in this order. Its own hook is the launch's unit creation call 0x49969B, which no other
    // key verifies.
    {"returningProjectile", ApplyReturningProjectile},
    {"liveBuildingWorkRate", ApplyLiveBuildingWorkRate},
    {"workRateByAbstractType", ApplyWorkRateByAbstractType},
    {"autoGatherScaleByContained", ApplyAutoGatherScaleByContained},
    {"containedUnitsROF", ApplyContainedUnitsROF},
    // After containedUnitsROF: its filter on the shared ROF reads (rofreads.h) runs on that key's result.
    {"numberOfShots", ApplyNumberOfShots},
    // After numberOfShots: shares the launch hook at 0x48F88D (launchhook.h) and reads its projectile count.
    {"multiLaunchpoint", ApplyMultiLaunchpoint},
    // After numberOfShots: it asks that key whether a burst has shots left, and its "log" ROF filter runs after it.
    {"retargetInAction", ApplyRetargetInAction},
    // After containedUnitsROF and numberOfShots: its filter on the shared ROF reads runs on their result.
    {"desperateFight", ApplyDesperateFight},
    // No order constraint: the only keys that write 0x4B2B89 and 0x48D8A6 (inside the attack update's state 0, apart from
    // turretArc's switch 0x48A65A and retargetInAction's 0x487838 / 0x48A359); they call 0x489ECC, stealthTargeting's
    // head, as a function and write nothing there. The two share the hook at 0x48D8A6 (handcharge.cpp installs it once).
    {"handReachCharge", ApplyHandReachCharge},
    {"handChargeRetarget", ApplyHandChargeRetarget},
    // No order constraint: the only key that writes the order plan's update slot 0xB866D8.
    {"attackOrderApproach", ApplyAttackOrderApproach},
    // No order constraint: the only key that writes 0x4B7766; it reads its tag through the shared action tag hook.
    {"powerShots", ApplyPowerShots},
    // No order constraint: the only key that writes 0x48A585 and 0x48A5CD (in the attack update, before turretArc's switch
    // 0x48A65A); it verifies 0x48BFC7, which no key writes, and reads its tag through the shared action tag hook.
    {"attackTargetLock", ApplyAttackTargetLock},
    // No order constraint: the only key that writes 0x48AA9F and 0x4995D5; it adds an observer to the shared Granny
    // sample slot (grannyhooks.h) and a world tick.
    {"turretArc", ApplyTurretArc},
    {"unitResourceAuras", ApplyUnitResourceAuras},
    {"displayedRange", ApplyDisplayedRange},
    {"costEscalationTechs", ApplyCostEscalationTechs},
    {"randomCost", ApplyRandomCost},
    {"shipmentCounts", ApplyShipmentCounts},
    // No order constraint: a Player subtype on the shared hook (techsubtypes.h); no write of its own.
    {"freeUnitsPerBuilding", ApplyFreeUnitsPerBuilding},
    {"ageFiveShipments", ApplyAgeFiveShipments},
    // No order constraint: the only keys that write 0x630017 (the shared card tag hook), 0x8D502F, 0x710804 and
    // 0x710909. quickArrivalCards reads its flag through the shared flag hook (0x620C2F); each handler there takes
    // only its own flag names, so its place relative to hcTargetTechs does not matter.
    {"resendableCards", ApplyResendableCards},
    {"quickArrivalCards", ApplyQuickArrivalCards},
    // No order constraint: the only key that writes 0x465D67; it reads its flag through the shared flag hook.
    {"ageUpBarTechs", ApplyAgeUpBarTechs},
    {"kothTimer", ApplyKothTimer},
    // No order constraint: a guard below the shared TakeDamage wrapper (takedamage.h), so it sees every key's hits.
    {"kothBaseProtection", ApplyKothBaseProtection},
    {"unitTypeTechs", ApplyUnitTypeTechs},
    {"trainBatchSize", ApplyTrainBatchSize},
    {"roundRobinTrain", ApplyRoundRobinTrain},
    {"increasingTrainBlocks", ApplyIncreasingTrainBlocks},
    // After roundRobinTrain and increasingTrainBlocks: its enqueue observer and points filter run after theirs, so it
    // scales the time they give (a block's whole time).
    {"trainTimeIncrease", ApplyTrainTimeIncrease},
    {"civNotDeleteable", ApplyCivNotDeleteable},
    // No order constraint: the only key that writes 0x7FBC8D, 0x94D120 and 0x9D5743.
    {"levyMessages", ApplyLevyMessages},
    // No order constraint: the only key that writes 0x7D7D72, 0x7D7DB4 and 0x7D7E89 (annexFacing hooks 0x7D7CF1, before them).
    {"popCapBuildMessage", ApplyPopCapBuildMessage},
    // No order constraint: the only key that writes 0x7DF3F9, 0x7DB932, 0x94C4A5 and 0x94C285; it reads its flag
    // through the shared flag hook.
    {"researchInAllSelected", ApplyResearchInAllSelected},
    // No order constraint: everything goes through shared hooks (the research end of researchend.h, the tech
    // tags, the can-research test, the world tick, the tech rollover and the unit panel's row).
    {"timedTechs", ApplyTimedTechs},
    {"pillageGold", ApplyPillageGold},
    {"veterancyBonus", ApplyVeterancyBonus},
    // After veterancyBonus: both observe the killing blows (killobservers.h), in this order.
    {"killSpawn", ApplyKillSpawn},
    {"hcTargetTechs", ApplyHcTargetTechs},
    {"accuracyTechs", ApplyAccuracyTechs},
    {"cratePriority", ApplyCratePriority},
    {"sharedBuildLimit", ApplySharedBuildLimit},
    {"doNotQueue", ApplyDoNotQueue},
    {"nextResearchFree", ApplyNextResearchFree},
    // After nextResearchFree: a research it makes free is not asked of this key (the shared payment, researchpay.h).
    {"researchGrants", ApplyResearchGrants},
    // After researchGrants: a payer of the shared research payment that claims nothing (it counts), and a line of
    // the shared tech rollover after the price.
    {"shipTechLimit", ApplyShipTechLimit},
    // No order constraint: a payer of the shared research payment that claims nothing, a filter of the shared
    // can-research test, a tech subtype (techsubtypes.h), a tech flag, and the shared button corner text with
    // showButtonHotkeys (research buttons; that key writes train and build ones).
    {"researchLimit", ApplyResearchLimit},
    // No order constraint: a Player Data subtype (techsubtypes.h), its own getter calls, refund slot and placement hook,
    // a world tick, and the shared button corners' top-right icon (buttoncorners.h).
    {"nextBuildFree", ApplyNextBuildFree},
    {"homeCityTechsInUnits", ApplyHomeCityTechsInUnits},
    {"killBountyTechs", ApplyKillBountyTechs},
    {"teamKillBounty", ApplyTeamKillBounty},
    {"resourceBounty", ApplyResourceBounty},
    {"techPrereqRecheck", ApplyTechPrereqRecheck},
    // After techPrereqRecheck, which verifies the stock bytes of the evaluator head this key writes.
    {"orPrereqsQty", ApplyOrPrereqsQty},
    // It verifies the call 0x6AB264: a key that needs that place hooks the callee, not the call.
    {"maintainWaitForPop", ApplyMaintainWaitForPop},
    {"transformUpdatesLOS", ApplyTransformUpdatesLos},
    {"broadsideMuzzleLimit", ApplyBroadsideMuzzleLimit},
    {"broadsideSoundSet", ApplyBroadsideSoundSet},
    // No order constraint: 0x4CEBA1 (FUN_004CEB37, before broadsideSoundSet's 0x4CECBD) belongs to broadsideshots.h, which
    // this key and broadsideAim share.
    {"broadsideMuzzleEffect", ApplyBroadsideMuzzleEffect},
    // Before stealthTargeting: it checks the head of 0x489ECC, which that key hooks, and calls it. Display only, through
    // broadsideshots.h, the world tick and the Granny sample observers. The root bone it turns while an attacking unit
    // turns on the spot is also hitchBehind's, but only for a gun being hitched up or laid down; the other observers
    // (turretArc, moveStartAnimation, towBend) turn other bones.
    {"broadsideAim", ApplyBroadsideAim},
    // No order constraint: the only keys that write 0x4CE9E3 and 0x4C139A. They share one tag handler and one reset on a
    // data load, which the first of the two to apply registers.
    {"broadsideArc", ApplyBroadsideArc},
    {"broadsideBothSides", ApplyBroadsideBothSides},
    // After broadsideMuzzleLimit, which verifies the stock bytes of the Ship test (BroadsideInitHead) this key writes.
    {"landBroadside", ApplyLandBroadside},
    {"abilitySlots", ApplyAbilitySlots},
    {"wonderPanelSkipAuras", ApplyWonderPanelSkipAuras},
    {"nativePreview", ApplyNativePreview},
    {"lifespanAfterConstruction", ApplyLifespanAfterConstruction},
    {"gaiaSocketsOnly", ApplyGaiaSocketsOnly},
    {"customHotkeyContexts", ApplyCustomHotkeyContexts},
    // After customHotkeyContexts, which verifies 0x8F9696 as stock bytes: this key adds the context "game" through
    // that key's hook there (AddTooltipKeyContext), writing it when that key is off.
    {"showButtonHotkeys", ApplyShowButtonHotkeys},
    // Its own sites: the two calls of the string table getter 0x44767F.
    {"civSpecificTechText", ApplyCivSpecificTechText},
    {"snareOnlyHitUnit", ApplySnareOnlyHitUnit},
    // After damageOverTime and snareOnlyHitUnit: both verify the stock bytes of the site it writes.
    {"cantBeSlowed", ApplyCantBeSlowed},
    // After cantBeSlowed: its hook continues at the push this key writes.
    {"snareValues", ApplySnareValues},
    {"stealthTargeting", ApplyStealthTargeting},
    {"autoScout", ApplyAutoScout},
    {"autoGatherFrom", ApplyAutoGatherFrom},
    // No order constraint: the only key that writes 0x4EC76B.
    {"buildingGather", ApplyBuildingGather},
    // No order constraint: the only key that writes 0x6A8C9C or verifies 0x4E3A37.
    {"herdWalkAwayFix", ApplyHerdWalkAwayFix},
    // No order constraint: the only key that writes 0x487E1B or verifies 0x487D8B.
    {"researchOnTheMove", ApplyResearchOnTheMove},
    {"transformChecks", ApplyTransformChecks},
    // No order constraint: the only key that writes 0x7D66D6, which no other key verifies.
    {"inventoryByHitpoints", ApplyInventoryByHitpoints},
    {"customWalls", ApplyCustomWalls},
    // No order constraint: what it verifies of the launch call ends before 0x4999B9, which returningProjectile replaces.
    {"directionalAttack", ApplyDirectionalAttack},
    {"techRenameEffect/enableTechRenameEffect", ApplyTechRenameEffect},
    // Its sites are its own (the shared AddTechTechSubtype hooks 0x94BC7A, 0x94BD53, 0x7F7FE0); it shares the
    // per-player tech definitions of src/techdefcopy.h with techRenameEffect, in either order.
    {"techAgeRequirement", ApplyTechAgeRequirement},
    // After ageFiveShipments: shares the card-panel row/column hooks (InstallCardPanelPlacement) and clamps to 0..4
    // when ageFiveShipments is active, else 0..3.
    {"cardAge", ApplyCardAge},
    // Three sites of its own in the card gadgets' fills; no other key writes or verifies them.
    {"cardCountBadges", ApplyCardCountBadges},
    // No order constraint: its one site, the head of the sliders' attribute reader, is its own.
    {"sliderArt", ApplySliderArt},
    // No order constraint: its one site, the UI's wheel case, is its own.
    {"wheelScrollsText", ApplyWheelScrollsText},
    // Shares AddTechTechSubtype and src/techdefcopy.h with techAgeRequirement / techRenameEffect, in either order; it
    // has no hook of its own.
    {"techIcon", ApplyTechIcon},
    // After techRenameEffect, which verifies the effect parse 0x6205C7..0x6205F3 as stock bytes; this key writes its
    // tail 0x6205EF. Its apply and removal heads (0x7F7E97, 0x7F8168) are called by hcTargetTechs' routines,
    // which it only filters, so its order with that key does not matter.
    {"perCivEffects", ApplyPerCivEffects},
    {"noCorpseDopples", ApplyNoCorpseDopples},
    {"danceBonusCivs", ApplyDanceBonusCivs},
    {"asianCivs", ApplyAsianCivs},
    {"twoScoutCivs", ApplyTwoScoutCivs},
    {"marketUnits", ApplyMarketUnits},
    {"explorerUnits", ApplyExplorerUnits},
    // After danceBonusCivs: it adds its civs to the dance gates that key installs.
    {"nativeCivs", ApplyNativeCivs},
    {"bigButtonCivs/noBigButtonBlds", ApplyBigButton},
    {"ageUpBuildings", ApplyAgeUpBuildings},
    {"politicianPlacesFix", ApplyPoliticianPlacesFix},
    // After politicianPlacesFix: its observer runs in that key's hook (0x81A45A), after the place check.
    {"politicianEnablesTech", ApplyPoliticianEnablesTech},
    {"enableFarmAnim/enableRectFarmAnim", ApplyFarmAnim},
    // After enableFarmAnim: its indices count that key's entries.
    {"farmingRadius", ApplyFarmingRadius},
    {"wonderCivUnitType", ApplyWonderCivUnitType},
    {"trainSingleAbstractType", ApplyTrainSingleAbstractType},
    {"kbUnitSyscalls", ApplyKbUnitSyscalls},
    {"customProtoUnitCommands", ApplyCustomProtoUnitCommands},
    {"multiarmor", ApplyMultiArmor},
    // No order constraint: it writes 0x8D8C88..0x8D8CBC, between the two blocks that shipmentCounts and
    // freeUnitsPerBuilding verify (0x8D8C62..0x8D8C6E and 0x8D8CBD..0x8D8D2C).
    {"betterfreedynamicunit", ApplyBetterFreeDynamicUnit},
    // No order constraint: the only key that writes 0x8D8E02 and 0x8D8F51; the head of 0x600BE1 is only verified, here
    // and by others. sharedBuildLimit hooks the limit test these calls reach, not the calls.
    {"ifTechObtainableOverLimit", ApplyIfTechObtainableOverLimit},
    {"nowalkfarm", ApplyNoWalkFarm},
    {"repairWallGlobal", ApplyRepairWallGlobal},
    {"compatMode", ApplyCompatMode},
    {"gatherFix", ApplyGatherFix},
    {"rofFix", ApplyRofFix},
    {"stunMovingTargetFix", ApplyStunMovingTargetFix},
    {"noDamageOnUnbuiltFoundations", ApplyNoDamageOnUnbuiltFoundations},
    {"truckAttackResourceFix", ApplyTruckAttackResourceFix},
    {"fallenHeroTacticsFix", ApplyFallenHeroTacticsFix},
    {"impactBoneFix", ApplyImpactBoneFix},
    {"customImpactTypes", ApplyCustomImpactTypes},
    {"selectionLimit", ApplySelectionLimit},
    // No order constraint: the only key that writes 0x538A3D, 0x538A57 and 0x648D4C.
    {"loadingScreenCount", ApplyLoadingScreenCount},
    {"modelCacheLimit", ApplyModelCacheLimit},
    {"dmgPartBoneFix", ApplyDmgPartBoneFix},
    {"faithResource", ApplyFaithResource},
    {"enableAllTeams", ApplyEnableAllTeams},
    {"startingTC", ApplyStartingTc},
    // After startingTC: both use the FirstTC proto hook at 0x506B3B, which the first one writes, and both read firstTC.
    // After hcShipmentPointFallback: firstTC adds FirstTC to its list (AddFirstTcShipmentPoint).
    {"civFirstTC", ApplyCivFirstTc},
    // No order constraint: the only key that writes 0x52B485. Its second walk of the civs.xml loader runs the civ tag
    // handlers of civtags.h too, whichever key installed them.
    {"scenarioCivs", ApplyScenarioCivs},
    {"transformInventory", ApplyTransformInventory},
    {"transformSpan", ApplyTransformSpan},
    // After liveBuildingWorkRate, which verifies the stock bytes of the site this one hooks.
    {"noTrainNearEnemyTC", ApplyNoTrainNearEnemyTc},
    {"overhealHitpointBars", ApplyOverhealHitpointBars},
    // After overhealHitpointBars, whose unit types and reference it uses.
    {"overhealSources", ApplyOverhealSources},
    // After overhealSources: they share the add-HP hook, which the first one writes.
    {"overhealDecay", ApplyOverhealDecay},
    // After overhealDecay: its threshold uses the same add-HP hook, and overhealSources verifies the
    // stock bytes of that entry.
    {"detonationDeath", ApplyDetonationDeath},
    // After overhealSources, which verifies the stock bytes of the shared add-HP hook, and after detonationDeath and
    // damageOverTime: its world tick runs after theirs, so it sees what they took in the step.
    {"lowHitpointHeal", ApplyLowHitpointHeal},
    // The same two reasons as lowHitpointHeal. No other key writes 0x49B146, the armor getter's call; multiarmor's hook
    // is inside the getter, after the head this key checks.
    {"passiveAbilities", ApplyPassiveAbilities},
    // No order constraint: it writes no site; the launch it calls (0x499422) is never hooked at its head.
    {"movingAttack", ApplyMovingAttack},
    // After overhealSources, whose HealTickAdd check covers the seven bytes this key replaces right after the tick's add.
    {"healHitpointBars", ApplyHealHitpointBars},
    // Shares the death observer (deathobservers.h) with detonationDeath; its observer runs after that one.
    {"annexFacing", ApplyAnnexFacing},
    {"deadReplacementAtZeroInventory", ApplyDeadReplacementAtZeroInventory},
    // No order constraint: the only key that writes 0x4B532F (the kill handler's guerrilla test); its tags and
    // subtypes go through the shared proto tag and tech subtype hooks.
    {"partisans", ApplyPartisans},
    {"steadyHitpointBars", ApplySteadyHitpointBars},
    // After overhealHitpointBars: both add bars through the shared floating bar hooks (floatingbars.h), the segment
    // first.
    {"inventoryBars", ApplyInventoryBars},
    {"showGatherRate", ApplyShowGatherRate},
    // Before minUIStats, which mirrors the attack rows these two write: the multipliers' decimals, and the icons of
    // the bonus types the panels have none for.
    {"multiplierDecimals", ApplyMultiplierDecimals},
    {"attackTypeIcons", ApplyAttackTypeIcons},
    // After showGatherRate and overhealHitpointBars, whose rows of the stat panel it mirrors into the minimized one.
    {"minUIStats", ApplyMinUiStats},
    // After showGatherRate, which verifies the bytes of the call this key redirects.
    {"resourceGatherAuras", ApplyResourceGatherAuras},
    // After showGatherRate: it writes 0x4ED03E, inside the bytes 0x4ED02A..0x4ED04F that key verifies.
    {"resourceDebt", ApplyResourceDebt},
    // After resourceDebt and the keys that verify the heads of the inventory add and the inventory recreate, which it
    // writes (unitResourceAuras, transformInventory).
    {"linkedResource", ApplyLinkedResource},
    // After resourceDebt, linkedResource, unitResourceAuras and pillageGold, which verify the stock bytes of the add
    // 0x49A98A whose head this key writes.
    {"incomeRates", ApplyIncomeRates},
    // After showGatherRate, resourceGatherAuras, resourceDebt, linkedResource and incomeRates: calls CountIncome,
    // GatherAuraFactorFor, and through 0x49A5E6 / 0x49A98A without verifying their hooked heads.
    {"gatherBoth", ApplyGatherBoth},
    // After autoGatherScaleByContained: its filter of the shared AutoGather rate getter (autogatherrate.h) is asked
    // after that key's; the owner's trickle it multiplies reaches incomeRates through the add that key counts.
    // After overhealHitpointBars too: its row of the shared stat panel hook (statpanelrows.h) comes after that key's.
    {"nurseryFactor", ApplyNurseryFactor},
    {"moveStartAnimation", ApplyMoveStart},
    // Before towBend: it sets the heading that key draws from, in the same tick.
    {"towTurn", ApplyTowTurn},
    // No order constraint with moveStartAnimation: its `blend` option leaves a unit that this key lists to it.
    {"towBend", ApplyTowBend},
    // No order constraint: its own site in the panel's loop over the modes; the button hook 0x996EE6 is farther on.
    {"hideInactiveMode", ApplyHideInactiveMode},
    // No order constraint: its own site, the call that draws a hung model.
    {"fadeAttached", ApplyFadeAttached},
    // No order constraint: its own sites in the group update and the formation; snareOnlyHitUnit's are others.
    {"groupKeepsPace", ApplyGroupKeepsPace},
    // No order constraint: its own site in the group update's member loop.
    {"hitchToMove", ApplyHitchToMove},
    // keepModeChange: 0x4F6D1D is its own, 0x4F7D0E the shared hook of modechange.h; turretArc's hook 0x4F6CDB lies between them and
    // is not touched.
    {"keepModeChange", ApplyKeepModeChange},
    // No order constraint: its own site, the call that ends a change of mode, and the shared hook where one starts, which picks
    // the clip before keepModeChange goes on with it, whatever their order here.
    {"hitchBehind", ApplyHitchBehind},
    // No order constraint: its own site, a call that only a celebrating unit makes.
    {"modeCheer", ApplyModeCheer},
    // After nurseryFactor: their observers of the shared garrison entries (garrisonobservers.h) run in that order.
    {"garrisonConvert", ApplyGarrisonConvert},
    // After shieldAuras: its aura filter (aurafilter.h) refuses a forbidden type among the allies that key accepts.
    {"auraStacking", ApplyAuraStacking},
    // Last of the new keys: it redirects the four calls of the BuildingWorkRate getter, which
    // liveBuildingWorkRate and noTrainNearEnemyTC verify as stock bytes. It shares g_uhcBwrTrainGetter with
    // noTrainNearEnemyTC.
    {"buildingWorkRateAuras", ApplyBuildingWorkRateAuras},
    // After the keys that verify the sites it writes as stock bytes; before the plugins, as a plugin may read its log.
    {"dataLint", ApplyDataLint},
    // Before perfStats: it replaces the Direct3DCreate9 the game gets (d3d9hooks.h), which perfStats then observes.
    {"rendererOption", ApplyRendererOption},
    {"perfStats/perfAutoExec", ApplyPerfStats},
    // No order constraint: the game's clock update, 0x405F65.
    {"perfHomeCitySpeed", ApplyHomeCitySpeed},
    {"bufferedFileReads/perfFileLog", ApplyFileIo},
    {"fastVertexFill", ApplyFastVertexFill},
    {"fastLastInLine", ApplyFastLastInLine},
    {"xsErrorLog", ApplyXsErrorLog},
    {"multipleInstances", ApplyMultipleInstances},
    // After rendererOption: it observes the Present of whichever Direct3DCreate9 the game gets (d3d9hooks.h).
    {"lanAutoStart", ApplyLanAutoStart},
    {"playerIcon", ApplyPlayerIcon},
    // No order constraint: the two avatar lookup calls at the start of a match, 0x7097DF and 0x70AA43.
    {"matchPortraitFix", ApplyMatchPortraitFix},
    // No order constraint: the draw of a map from a set, 0x833BA6.
    {"randomMapPick", ApplyRandomMapPick},
    // Its own hooks: the head of homeCitySelected 0x8B9752, the Ready setter 0x7736F0, the picker loader 0x712F4D and
    // the picker's row fill vtable slot 0xBF5C30.
    {"randomCivLobby", ApplyRandomCivLobby},
    // Its own hooks: the heads of the lobby page's message handler 0x8B9846, the slot refresh 0x77539F and
    // HomeCityUI's panel layout 0x867525, and the last case of the mode's home city 0x407547.
    {"lobbyDecks", ApplyLobbyDecks},
    // No order constraint: its own hooks, the heads of the skirmish home city options dialog's message handler
    // 0x9B50D1, key handler 0x9B5B98 and enable 0x9B5507.
    {"homeCityRename", ApplyHomeCityRename},
    // Its own hook: the head of the player civ setter 0x8D53EE (the game start's two calls only).
    {"civlessPlayerGuard", ApplyCivlessPlayerGuard},
    // After rendererOption: it reads its search fields from the Present of whichever Direct3DCreate9 the game gets.
    {"editorSearch", ApplyEditorSearch},
    // After rendererOption: its clock runs in the Present of whichever Direct3DCreate9 the game gets.
    {"editorAutosave", ApplyEditorAutosave},
    // After rendererOption: it sets its gadgets from the Present of whichever Direct3DCreate9 the game gets.
    {"techGadgets", ApplyTechGadgets},
    // After rendererOption: it sets its gadgets from the Present of whichever Direct3DCreate9 the game gets.
    {"minUILayout", ApplyMinUiLayout},
    // After minUILayout: it is that key's other arrangement, and needs it applied.
    {"legacyMinUI", ApplyLegacyMinUi},
    // Its own hooks: the head of the texture bind 0x407D27 and of the HUD build 0x76166A.
    {"cultureUI", ApplyCultureUi},
    // No order constraint: the only key that writes 0x4614D9, 0x996A04 and 0x996D0B; its layout of the shared button hook
    // (panelbuttons.h) runs after that hook's filters whatever the order here.
    {"commandPages", ApplyCommandPages},
    // No order constraint: the only key that writes the title calls 0x81A3B6, 0x818171, 0x8181BE, 0x81ACE6 and 0x81AD33.
    {"ageUpTitles", ApplyAgeUpTitles},
    // After rendererOption: it shows its button from the Present of whichever Direct3DCreate9 the game gets.
    {"selectFattened", ApplySelectFattened},
    // No order constraint: the only key that writes 0x931A50, 0x8EB846 and 0x8EB8E7.
    {"overlappingGroups", ApplyOverlappingGroups},
    // No order constraint: the only key that writes 0x45D272 and 0x4BD225.
    {"filledDecals", ApplyFilledDecals},
    // Dev key: the test bed of the shared progress pie (progresspie.h), an observer of the shared panel tail.
    {"progressPieDemo", ApplyProgressPieDemo},
    // Last: plugins load once every other hook is in place.
    {"customSyscalls/customCheats", ApplyPlugins},
};

// Lowercase cfg keys read by the features above; any other key is logged as not implemented.
inline constexpr const char* kHandledKeys[] = {
    "customabstracttypes",
    "agefiveshipments", "resendablecards", "quickarrivalcards", "freeunitsperbuilding",
    "removeconversionrestriction", "ignoreregistrypath", "deckcardcount", "civdecksize", "trimdecks", "basepop", "extrapop",
    "decimalpopulation",
    "noailimit", "noailimitv2", "customrevolutionbanners", "removefamerestriction", "hcshipmentpointfallback",
    "healnonidle", "smarthealtargets", "damageovertime", "damagepropagation", "dodgeanyunit", "dodgechance",
    "dodgesoundset", "criticalsoundset", "spreadanyaccuracy",
    "retargetinaction", "handreachcharge", "handchargeretarget", "attackorderapproach", "powershots", "attacktargetlock",
    "turretarc",
    "livebuildingworkrate", "workratebyabstracttype", "autogatherscalebycontained", "containedunitsrof", "numberofshots", "multilaunchpoint", "unitresourceauras", "shieldauras", "resourcegatherauras", "resourcedebt", "costescalationtechs", "randomcost", "trainbatchsize", "pillagegold", "accuracytechs", "cratepriority", "techprereqrecheck", "orprereqsqty", "shipmentcounts", "kothtimer", "kothbaseprotection", "maintainwaitforpop", "transformupdateslos", "sharedbuildlimit", "donotqueue", "nextresearchfree", "researchgrants", "shiptechlimit", "homecitytechsinunits", "killbountytechs", "teamkillbounty", "resourcebounty", "cantbeslowed", "snarevalues", "stealthtargeting", "autoscout", "autogatherfrom", "buildinggather", "herdwalkawayfix", "researchonthemove", "transformchecks", "customwalls", "directionalattack", "transformspan", "veterancybonus", "killspawn", "partisans", "hctargettechs", "perciveffects", "detonationdeath", "annexfacing", "unittypetechs", "desperatefight", "lowhitpointheal", "passiveabilities", "movingattack",
    "broadsidemuzzlelimit", "broadsidesoundset", "broadsidemuzzleeffect", "broadsideaim", "broadsidearc", "broadsidebothsides", "landbroadside", "abilityslots", "wonderpanelskipauras", "nativepreview", "lifespanafterconstruction",
    "gaiasocketsonly", "customhotkeycontexts", "snareonlyhitunit", "techrenameeffect", "techagerequirement", "cardage", "techicon",
    "displayedrange", "linkedresource", "aurastacking", "enabletechrenameeffect", "nocorpsedopples", "dancebonuscivs", "startingtc", "civfirsttc", "firsttc", "scenariocivs",
    "transforminventory", "notrainnearenemytc", "overhealhitpointbars", "overhealsources", "overhealdecay", "steadyhitpointbars", "healhitpointbars", "inventorybars", "showgatherrate", "multiplierdecimals", "attacktypeicons", "minuistats", "minuilayout", "legacyminui",
    "buildingworkrateauras", "xserrorlog", "datalint", "menuoptions", "rendereroption", "perfstats", "perfautoexec", "perfexecfile", "perfhomecityspeed", "bufferedfilereads", "fastvertexfill", "fastlastinline",
    "perffilelog", "multipleinstances", "lanautostart", "playericon", "matchportraitfix", "randommappick", "cardcountbadges", "sliderart", "wheelscrollstext", "randomcivlobby", "lobbydecks", "homecityrename", "civlessplayerguard", "editorsearch", "preloaddll", "customsyscalls", "customcheats", "asiancivs", "twoscoutcivs", "marketunits", "explorerunits", "nativecivs", "bigbuttoncivs", "nobigbuttonblds", "ageupbuildings", "politicianplacesfix", "politicianenablestech", "enablefarmanim", "enablerectfarmanim", "farmingradius", "wondercivunittype", "trainsingleabstracttype", "selectionlimit", "loadingscreencount", "enableallteams", "kbunitsyscalls", "customprotounitcommands", "multiarmor", "betterfreedynamicunit", "iftechobtainableoverlimit", "nowalkfarm", "repairwallglobal", "compatmode", "gatherfix", "roffix", "stunmovingtargetfix", "nodamageonunbuiltfoundations", "truckattackresourcefix", "fallenherotacticsfix", "impactbonefix", "customimpacttypes", "deadreplacementatzeroinventory", "modelcachelimit", "dmgpartbonefix", "faithresource",
    "techgadgets", "incomerates", "gatherboth", "editorautosave", "selectfattened", "overlappinggroups", "filleddecals", "nurseryfactor", "movestartanimation", "towbend", "towturn", "hitchtomove", "hitchbehind", "keepmodechange", "modecheer", "hideinactivemode", "fadeattached", "groupkeepspace", "progresspiedemo",
    "garrisonconvert", "cultureui", "commandpages", "ageuptitles", "showbuttonhotkeys", "civspecifictechtext", "roundrobintrain",
    "increasingtrainblocks", "traintimeincrease", "civnotdeleteable", "levymessages", "popcapbuildmessage", "researchinallselected", "timedtechs", "nextbuildfree", "ageupbartechs", "researchlimit", "returningprojectile", "inventorybyhitpoints",
};

}  // namespace uhc
