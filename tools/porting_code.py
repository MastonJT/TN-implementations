"""Writes docs/porting-code/*.md, the complete code of the features WoL's DLL does not have, from src/.

One page per theme of the modding guide, so that none is too large for GitHub to show (it stops
rendering a Markdown file at about 512 KB). The pages are generated: change src/ and run this script
in the commit, never edit them by hand.

    python -I tools/porting_code.py           writes the pages
    python -I tools/porting_code.py --check   exit code 1 if a page differs from src/
"""
import pathlib
import re
import sys

REPO = pathlib.Path(__file__).resolve().parents[1]
OUT = REPO / "docs" / "porting-code"
GUIDE = "../porting-to-another-dll.md"

# Page: (title, {section: [files]}). Section names are the headings of section 4 of the porting guide.
PAGES = {
    "helpers": ("Helpers", {
        "Site table": ["src/site.h", "src/generated/sites.h"],
        "Patching": ["src/patch.h", "src/patch.cpp"],
        "Log": ["src/log.h", "src/log.cpp", "src/hooks/common.inc"],
        "Cfg reader": ["src/config.h", "src/config.cpp"],
        "Results": ["src/features.h"],
        "Extra abstract unit types": ["src/unittypes.h", "src/unittypes.cpp", "src/hooks/unittype_hooks.asm"],
        "Which match it is": ["src/worldref.h"],
        "World tick": ["src/worldtick.h", "src/worldtick.cpp", "src/hooks/worldtick_hooks.asm"],
        "Even pace": ["src/evenpace.h", "src/evenpace.cpp", "src/hooks/evenpace_hooks.asm"],
        "Action tags": ["src/actiontags.h", "src/actiontags.cpp", "src/hooks/actiontag_hooks.asm"],
        "Transform calls": ["src/transformcalls.h", "src/transformcalls.cpp"],
        "Proto tags": ["src/prototags.h", "src/prototags.cpp", "src/hooks/prototag_hooks.asm"],
        "Tech tags": ["src/techtags.h", "src/techtags.cpp", "src/hooks/techtags_hooks.asm"],
        "Civ tags": ["src/civtags.h", "src/civtags.cpp", "src/hooks/civfirsttc_hooks.asm"],
        "Tech subtypes": ["src/techsubtypes.h", "src/techsubtypes.cpp", "src/hooks/techsubtype_hooks.asm"],
        "Per-player tech definitions": ["src/techdefcopy.h", "src/techdefcopy.cpp"],
        "Modify types": ["src/modifytypes.h", "src/modifytypes.cpp", "src/hooks/modifytype_hooks.asm"],
        "Floating text": ["src/floatingtext.h", "src/floatingtext.cpp"],
        "Death observers": ["src/deathobservers.h", "src/deathobservers.cpp"],
        "Placement ghost observers": ["src/ghostobservers.h", "src/ghostobservers.cpp", "src/hooks/ghostobservers_hooks.asm"],
        "Kill observers": ["src/killobservers.h", "src/killobservers.cpp", "src/hooks/killobservers_hooks.asm"],
        "Rollover civ": ["src/rolloverciv.h", "src/rolloverciv.cpp", "src/hooks/rolloverciv_hooks.asm"],
        "Modifier walk": ["src/modifiers.h"],
        "Unit panel row (the minimized interface)": ["src/unitpanel.h", "src/unitpanel.cpp", "src/hooks/unitpanelrow_hooks.asm"],
        "Data refs": ["src/datarefs.h", "src/datarefs.cpp", "src/hooks/datarefs_hooks.asm"],
        "Unit info for the panels": ["src/unitinfo.h"],
        "Name lists": ["src/namelists.h", "src/namelists.cpp"],
        "Models on a unit": ["src/unitmodels.h", "src/unitmodels.cpp"],
        "State kept for a saved game": ["src/savedmarkers.h"],
        "Direct3D hooks": ["src/d3d9hooks.h", "src/d3d9hooks.cpp"],
        "Research payment": ["src/researchpay.h", "src/researchpay.cpp", "src/hooks/researchpay_hooks.asm"],
        "Research end": ["src/researchend.h", "src/researchend.cpp"],
        "Can-research test": ["src/canresearch.h", "src/canresearch.cpp", "src/hooks/canresearch_hooks.asm"],
        "Tech rollover": ["src/techrollover.h", "src/techrollover.cpp", "src/hooks/techrollover_hooks.asm"],
        "Button corner texts": ["src/buttoncorners.h", "src/buttoncorners.cpp", "src/hooks/buttoncorners_hooks.asm"],
        "On/off switch of a passive ability": ["src/protoswitch.h"],
        "Aura filter": ["src/aurafilter.h", "src/aurafilter.cpp", "src/hooks/aurafilter_hooks.asm"],
        "Hit point losses": ["src/hploss.h", "src/features/overhealsources.cpp"],
        "ROF reads": ["src/rofreads.h", "src/rofreads.cpp", "src/hooks/rofreads_hooks.asm"],
        "Floating bars": ["src/floatingbars.h", "src/floatingbars.cpp", "src/hooks/floatingbars_hooks.asm"],
        "UI gadgets": ["src/uigadgets.h", "src/uigadgets.cpp"],
        "Progress pie": ["src/progresspie.h", "src/progresspie.cpp"],
        "Stat panel rows (the normal interface)": ["src/statpanelrows.h", "src/statpanelrows.cpp",
                                                  "src/hooks/statpanelrows_hooks.asm"],
        "Garrison entries": ["src/garrisonobservers.h", "src/garrisonobservers.cpp",
                             "src/hooks/garrisonobs_hooks.asm"],
    }),
    "game-files": ("Game files", {
        "bufferedFileReads": ["src/features/fileio.cpp"],
        "fastVertexFill": ["src/features/vertexfill.cpp", "src/hooks/clothfill_hooks.asm"],
        "fastLastInLine": ["src/features/lastinline.cpp", "src/hooks/lastinline_hooks.asm"],
        "rendererOption": ["src/features/renderer.cpp"],
        "modelCacheLimit": ["src/features/modelcache.cpp"],
        "dmgPartBoneFix": ["src/features/dmgpartbone.cpp", "src/hooks/dmgpartbone_hooks.asm"],
        "menuOptions": ["src/menuoptions.h", "src/menuoptions.cpp", "src/hooks/menuoptions_hooks.asm"],
        "xsErrorLog": ["src/features/xslog.cpp", "src/hooks/xslog_hooks.asm"],
        "lanAutoStart": ["src/features/lanautostart.cpp"],
    }),
    "population": ("Population", {
        "decimalPopulation": ["src/features/decimalpop.cpp", "src/hooks/decimalpop_hooks.asm",
                              "src/features/limits.cpp", "src/hooks/limit_hooks.asm",
                              "src/features/civdecksize.cpp", "src/hooks/civdeck_hooks.asm"],
    }),
    "data": ("Data and scripting", {
        "dataLint": ["src/features/datalint.cpp", "src/hooks/datalint_hooks.asm"],
        "customHotkeyContexts": ["src/features/hotkeys.cpp", "src/hooks/hotkey_hooks.asm"],
        "showButtonHotkeys": ["src/features/buttonhotkeys.cpp"],
        "civSpecificTechText": ["src/civtechtext.h", "src/features/civtechtext.cpp"],
        "techRenameEffect": ["src/features/techrename.cpp", "src/hooks/techrename_hooks.asm"],
        "techAgeRequirement": ["src/features/techagereq.cpp"],
        "cardAge": ["src/features/cardage.cpp"],
        "techIcon": ["src/features/techicon.cpp"],
    }),
    "civs": ("Civs", {
        "danceBonusCivs": ["src/features/dance.cpp", "src/hooks/dance_hooks.asm"],
        "startingTC": ["src/features/startingtc.cpp", "src/hooks/startingtc_hooks.asm"],
        "civFirstTC": ["src/features/civfirsttc.cpp", "src/hooks/civfirsttc_hooks.asm"],
        "scenarioCivs": ["src/features/scenariocivs.cpp", "src/hooks/scenariocivs_hooks.asm"],
        "ageUpBuildings": ["src/features/ageupbuildings.cpp", "src/hooks/ageup_hooks.asm"],
        "politicianPlacesFix": ["src/features/politicianplaces.cpp", "src/hooks/politicianplaces_hooks.asm"],
        "politicianEnablesTech": ["src/features/politicianenablestech.cpp"],
    }),
    "healing": ("Healing and hit points", {
        "healNonIdle": ["src/features/heal.cpp", "src/hooks/heal_hooks.asm"],
        "smartHealTargets": ["src/features/smartheal.cpp", "src/hooks/smartheal_hooks.asm"],
        "overhealHitpointBars": ["src/features/overheal.cpp", "src/hooks/overheal_hooks.asm"],
        "overhealSources": ["src/features/overhealsources.cpp", "src/hooks/overhealsources_hooks.asm"],
        "healHitpointBars": ["src/features/healbars.cpp", "src/hooks/healbar_hooks.asm"],
        "overhealDecay": ["src/features/overhealdecay.cpp"],
    }),
    "combat": ("Combat", {
        "dodgeAnyUnit, dodgeSoundSet and criticalSoundSet": ["src/features/dodge.cpp", "src/hooks/dodge_hooks.asm"],
        "damageOverTime": ["src/takedamage.h", "src/takedamage.cpp", "src/hooks/takedamage_hooks.asm",
                           "src/features/damageovertime.cpp"],
        "shieldAuras": ["src/features/shieldauras.cpp", "src/hooks/shieldauras_hooks.asm"],
        "damagePropagation": ["src/features/damagepropagation.cpp", "src/hooks/dmgprop_hooks.asm"],
        "spreadAnyAccuracy": ["src/features/spread.cpp", "src/hooks/spread_hooks.asm"],
        "desperateFight": ["src/features/desperatefight.cpp"],
        "containedUnitsROF": ["src/features/containedrof.cpp", "src/hooks/containedrof_hooks.asm"],
        "numberOfShots": ["src/launchhook.h", "src/launchhook.cpp", "src/hooks/launchhook_hooks.asm",
                          "src/features/shots.cpp", "src/hooks/shots_hooks.asm"],
        "multiLaunchpoint": ["src/features/multilaunchpoint.cpp", "src/hooks/multilaunchpoint_hooks.asm"],
        "retargetInAction": ["src/features/retarget.cpp", "src/hooks/retarget_hooks.asm"],
        "handReachCharge and handChargeRetarget": ["src/features/handcharge.cpp", "src/hooks/handcharge_hooks.asm"],
        "powerShots": ["src/features/powershots.cpp", "src/hooks/powershots_hooks.asm"],
        "attackTargetLock": ["src/features/targetlock.cpp", "src/hooks/targetlock_hooks.asm"],
        "returningProjectile": ["src/features/returnprojectile.cpp", "src/hooks/returnprojectile_hooks.asm"],
        "turretArc": ["src/attackactions.h", "src/grannyhooks.h", "src/grannyhooks.cpp", "src/turretunits.h",
                      "src/features/turretarc.cpp", "src/hooks/turretarc_hooks.asm"],
        "groupKeepsPace": ["src/features/groupkeepspace.cpp", "src/hooks/grouppace_hooks.asm", "src/features/towturn.h"],
        "hitchToMove": ["src/features/hitchtomove.cpp", "src/hooks/hitchtomove_hooks.asm"],
        "keepModeChange": ["src/features/keepmodechange.cpp", "src/hooks/keepmodechange_hooks.asm", "src/modechange.h",
                           "src/modechange.cpp", "src/hooks/modechange_hooks.asm"],
        "modeCheer": ["src/features/modecheer.cpp"],
        "hitchBehind": ["src/grannyhooks.h", "src/grannyhooks.cpp", "src/features/hitchbehind.h", "src/features/hitchbehind.cpp",
                        "src/features/towbend.h", "src/features/towbend.cpp", "src/modechange.h", "src/modechange.cpp",
                        "src/hooks/modechange_hooks.asm"],
        "fadeAttached": ["src/features/fadeattached.cpp", "src/hooks/fadeattached_hooks.asm"],
        "hideInactiveMode": ["src/features/hideinactivemode.cpp", "src/hooks/hideinactivemode_hooks.asm"],
        "accuracyTechs": ["src/features/accuracy.cpp"],
        "broadsideMuzzleLimit": ["src/features/broadside.cpp", "src/hooks/broadside_hooks.asm"],
        "broadsideSoundSet": ["src/features/broadsidesound.cpp", "src/hooks/broadsidesound_hooks.asm"],
        "broadsideMuzzleEffect": ["src/broadsideshots.h", "src/broadsideshots.cpp", "src/hooks/broadsideshots_hooks.asm",
                                  "src/features/broadsidemuzzle.cpp"],
        "broadsideAim": ["src/broadsideshots.h", "src/broadsideshots.cpp", "src/hooks/broadsideshots_hooks.asm",
                         "src/grannyhooks.h", "src/grannyhooks.cpp", "src/features/broadsideaim.cpp"],
        "broadsideArc and broadsideBothSides": ["src/features/broadsidearc.cpp", "src/hooks/broadsidearc_hooks.asm"],
        "landBroadside": ["src/features/landbroadside.cpp", "src/hooks/landbroadside_hooks.asm"],
        "snareOnlyHitUnit": ["src/features/snare.cpp", "src/hooks/snare_hooks.asm"],
        "cantBeSlowed": ["src/features/cantslow.cpp", "src/hooks/cantslow_hooks.asm"],
        "snareValues": ["src/features/snarevalues.cpp", "src/hooks/snarevalues_hooks.asm"],
        "stealthTargeting": ["src/features/stealthtarget.cpp", "src/hooks/stealthtarget_hooks.asm"],
        "attackOrderApproach": ["src/turretunits.h", "src/features/attackapproach.cpp"],
        "directionalAttack": ["src/features/directional.cpp", "src/hooks/directional_hooks.asm"],
        "killBountyTechs, resourceBounty and teamKillBounty": ["src/features/bounty.cpp", "src/hooks/bounty_hooks.asm"],
        "pillageGold": ["src/features/pillage.cpp", "src/hooks/pillage_hooks.asm"],
        "auraStacking": ["src/features/aurastacking.cpp", "src/aurastacking.h"],
        "veterancyBonus": ["src/features/veterancy.cpp"],
        "killSpawn": ["src/features/killspawn.cpp"],
        "partisans": ["src/features/partisans.cpp", "src/hooks/partisans_hooks.asm"],
        "lowHitpointHeal": ["src/features/lowhitpointheal.cpp"],
        "passiveAbilities": ["src/features/passiveabilities.cpp"],
        "movingAttack": ["src/features/movingattack.cpp"],
        "detonationDeath": ["src/features/detonation.cpp", "src/hooks/detonation_hooks.asm"],
        "impactBoneFix": ["src/features/impactbones.cpp", "src/hooks/impactbone_hooks.asm"],
        "customImpactTypes": ["src/features/impacttypes.cpp", "src/hooks/impacttype_hooks.asm"],
    }),
    "gathering": ("Gathering", {
        "showGatherRate": ["src/features/gatherrate.cpp", "src/hooks/gatherrate_hooks.asm"],
        "displayedRange": ["src/features/displayrange.cpp"],
        "workRateByAbstractType": ["src/features/workratetype.cpp", "src/hooks/workratetype_hooks.asm"],
        "cratePriority": ["src/features/cratepriority.cpp"],
        "autoGatherScaleByContained": ["src/features/gatherscale.cpp", "src/autogatherrate.h", "src/autogatherrate.cpp",
                                       "src/hooks/autogatherrate_hooks.asm"],
        "nurseryFactor": ["src/features/nurseryfactor.cpp", "src/hooks/nurserycmd_hooks.asm"],
        "unitResourceAuras": ["src/features/unitresource.cpp", "src/hooks/unitresource_hooks.asm"],
        "linkedResource": ["src/features/linkedresource.cpp", "src/hooks/linkedresource_hooks.asm"],
        "resourceGatherAuras": ["src/features/gatherauras.cpp", "src/hooks/gatherauras_hooks.asm"],
        "resourceDebt": ["src/features/resourcedebt.cpp", "src/hooks/resourcedebt_hooks.asm"],
        "truckAttackResourceFix": ["src/features/truckattack.cpp", "src/hooks/truckattack_hooks.asm"],
        "autoGatherFrom": ["src/features/autogatherfrom.cpp"],
        "buildingGather": ["src/features/buildinggather.cpp", "src/hooks/buildgather_hooks.asm"],
        "gatherBoth": ["src/features/gatherboth.cpp", "src/hooks/gatherboth_hooks.asm"],
        "herdWalkAwayFix": ["src/features/herdwalkaway.cpp"],
        "faithResource": ["src/features/faith.cpp", "src/hooks/faith_hooks.asm"],
        "deadReplacementAtZeroInventory": ["src/features/deadreplacement.cpp", "src/hooks/deadrepl_hooks.asm"],
    }),
    "buildings": ("Buildings and training", {
        "liveBuildingWorkRate": ["src/features/workrate.cpp", "src/hooks/workrate_hooks.asm"],
        "buildingWorkRateAuras": ["src/features/bwrauras.cpp", "src/hooks/bwraura_hooks.asm"],
        "costEscalationTechs": ["src/features/costescalation.cpp"],
        "randomCost": ["src/features/randomcost.cpp", "src/hooks/randomcost_hooks.asm"],
        "unitTypeTechs": ["src/features/unittypetechs.cpp"],
        "trainBatchSize": ["src/features/trainbatch.cpp", "src/hooks/trainbatch_hooks.asm"],
        "roundRobinTrain": ["src/features/roundrobintrain.cpp", "src/hooks/roundrobintrain_hooks.asm",
                            "src/trainqueue.cpp", "src/hooks/trainqueue_hooks.asm"],
        "increasingTrainBlocks": ["src/features/increasingblocks.cpp", "src/hooks/increasingblocks_hooks.asm",
                                  "src/trainqueue.cpp", "src/hooks/trainqueue_hooks.asm"],
        "trainTimeIncrease": ["src/features/traintimeincrease.cpp", "src/hooks/traintimeincrease_hooks.asm",
                              "src/trainqueue.cpp", "src/hooks/trainqueue_hooks.asm"],
        "levyMessages": ["src/features/levymessages.cpp", "src/hooks/levymessages_hooks.asm"],
        "popCapBuildMessage": ["src/features/popcapbuildmsg.cpp", "src/hooks/popcapbuildmsg_hooks.asm"],
        "researchInAllSelected": ["src/features/researchinallselected.cpp", "src/hooks/researchall_hooks.asm"],
        "timedTechs": ["src/features/timedtechs.cpp"],
        "civNotDeleteable": ["src/features/civnotdeleteable.cpp", "src/hooks/civnotdeleteable_hooks.asm"],
        "sharedBuildLimit": ["src/features/sharedlimit.cpp", "src/hooks/sharedlimit_hooks.asm"],
        "ifTechObtainableOverLimit": ["src/features/overlimitshipment.cpp", "src/hooks/overlimit_hooks.asm"],
        "doNotQueue": ["src/features/donotqueue.cpp"],
        "inventoryByHitpoints": ["src/features/inventorybyhp.cpp"],
        "researchOnTheMove": ["src/features/researchmove.cpp"],
        "nextResearchFree": ["src/features/freeresearch.cpp"],
        "nextBuildFree": ["src/features/nextbuildfree.cpp", "src/hooks/nextbuildfree_hooks.asm"],
        "researchGrants": ["src/features/researchgrants.cpp", "src/hooks/researchgrant_hooks.asm"],
        "shipTechLimit": ["src/features/shiptechlimit.cpp"],
        "homeCityTechsInUnits": ["src/features/hctechsinunits.cpp", "src/hooks/hctechsinunits_hooks.asm"],
        "maintainWaitForPop": ["src/features/maintain.cpp", "src/hooks/maintain_hooks.asm"],
        "noTrainNearEnemyTC": ["src/features/notrainneartc.cpp", "src/hooks/notrainneartc_hooks.asm"],
        "lifespanAfterConstruction": ["src/features/lifespan.cpp", "src/hooks/lifespan_hooks.asm"],
        "gaiaSocketsOnly": ["src/features/sockets.cpp", "src/hooks/socket_hooks.asm"],
        "hcShipmentPointFallback": ["src/features/shipments.cpp", "src/hooks/shipment_hooks.asm"],
        "annexFacing": ["src/features/annexfacing.cpp", "src/hooks/annexfacing_hooks.asm"],
        "customWalls": ["src/features/customwalls.cpp", "src/hooks/customwalls_hooks.asm"],
    }),
    "techs": ("Techs and transforms", {
        "hcTargetTechs": ["src/features/hctargets.cpp", "src/hooks/hctarget_hooks.asm"],
        "perCivEffects": ["src/features/percivfx.cpp", "src/hooks/percivfx_hooks.asm"],
        "techPrereqRecheck": ["src/features/techprereq.cpp", "src/hooks/techprereq_hooks.asm"],
        "orPrereqsQty": ["src/features/orprereqs.cpp", "src/hooks/orprereqs_hooks.asm"],
        "shipmentCounts": ["src/features/shipmentcounts.cpp", "src/hooks/shipmentcount_hooks.asm"],
        "freeUnitsPerBuilding": ["src/features/freeunitsperbuilding.cpp"],
        "ageFiveShipments": ["src/features/agefiveshipments.cpp", "src/hooks/agefive_hooks.asm"],
        "Tech flags": ["src/techflags.h", "src/techflags.cpp", "src/hooks/techflags_hooks.asm"],
        "Card tags": ["src/cardtags.h", "src/cardtags.cpp", "src/hooks/cardtags_hooks.asm"],
        "resendableCards": ["src/features/resendcards.cpp", "src/hooks/resendcards_hooks.asm"],
        "quickArrivalCards": ["src/features/quickarrival.cpp", "src/hooks/quickarrival_hooks.asm"],
        "ageUpBarTechs": ["src/features/ageupbar.cpp", "src/hooks/ageupbar_hooks.asm"],
        "researchLimit": ["src/features/researchlimit.cpp"],
        "kothTimer": ["src/features/kothtimer.cpp", "src/hooks/kothtimer_hooks.asm"],
        "kothBaseProtection": ["src/features/kothbaseprotection.cpp"],
        "transformUpdatesLOS": ["src/features/transform.cpp", "src/hooks/transform_hooks.asm"],
        "transformSpan": ["src/features/transformspan.cpp"],
        "transformInventory": ["src/features/transforminv.cpp", "src/hooks/transforminv_hooks.asm"],
        "garrisonConvert": ["src/features/garrisonconvert.cpp", "src/garrisonobservers.h", "src/garrisonobservers.cpp",
                            "src/hooks/garrisonobs_hooks.asm"],
    }),
    "interface": ("Interface", {
        "abilitySlots": ["src/features/abilityslots.cpp", "src/hooks/abilityslot_hooks.asm"],
        "wonderPanelSkipAuras": ["src/features/wonderpanel.cpp", "src/hooks/wonderpanel_hooks.asm"],
        "nativePreview": ["src/features/nativepreview.cpp", "src/hooks/nativepreview_hooks.asm"],
        "noCorpseDopples": ["src/features/dopples.cpp", "src/hooks/dopple_hooks.asm"],
        "steadyHitpointBars": ["src/features/steadybars.cpp", "src/hooks/steadybar_hooks.asm"],
        "inventoryBars": ["src/features/inventorybars.cpp", "src/hooks/inventorybars_hooks.asm"],
        "multiplierDecimals": ["src/features/multiplierdecimals.cpp"],
        "attackTypeIcons": ["src/features/attacktypeicons.cpp", "src/hooks/attacktypeicons_hooks.asm"],
        "minUIStats": ["src/features/minuistats.cpp", "src/hooks/minuistats_hooks.asm"],
        "minUILayout": ["src/features/minuilayout.cpp", "src/hooks/minuilayout_hooks.asm"],
        "legacyMinUI": ["src/features/minuilayout.cpp"],
        "playerIcon": ["src/features/playericon.cpp", "src/hooks/playericon_hooks.asm"],
        "cardCountBadges": ["src/features/cardcountbadges.cpp", "src/hooks/cardcountbadges_hooks.asm"],
        "sliderArt": ["src/features/sliderart.cpp", "src/hooks/sliderart_hooks.asm"],
        "wheelScrollsText": ["src/features/wheeltext.cpp", "src/hooks/wheeltext_hooks.asm"],
        "matchPortraitFix": ["src/features/matchportrait.cpp", "src/hooks/matchportrait_hooks.asm"],
        "randomMapPick": ["src/features/randommappick.cpp", "src/hooks/randommappick_hooks.asm"],
        "loadingScreenCount": ["src/features/loadingscreens.cpp"],
        "randomCivLobby": ["src/features/randomciv.cpp", "src/hooks/randomciv_hooks.asm"],
        "lobbyDecks": ["src/features/lobbydecks.cpp", "src/hooks/lobbydecks_hooks.asm"],
        "homeCityRename": ["src/features/homecityrename.cpp", "src/hooks/homecityrename_hooks.asm"],
        "autoScout": ["src/features/autoscout.cpp", "src/hooks/autoscout_hooks.asm"],
        "moveStartAnimation": ["src/grannyhooks.h", "src/grannyhooks.cpp", "src/features/movestart.cpp",
                               "src/hooks/movestart_hooks.asm", "src/features/towbend.h", "src/features/towbend.cpp",
                               "src/features/towstand.h", "src/features/towstand.cpp"],
        "towBend": ["src/grannyhooks.h", "src/grannyhooks.cpp", "src/features/towbend.h", "src/features/towbend.cpp",
                    "src/features/towstand.h", "src/features/towstand.cpp"],
        "towTurn": ["src/features/towturn.cpp", "src/hooks/towturn_hooks.asm", "src/memberstep.cpp", "src/memberstep.h",
                    "src/hooks/memberstep_hooks.asm", "src/features/towturn.h", "src/features/towbend.h",
                    "src/features/towbend.cpp"],
        "transformChecks": ["src/features/transformchecks.cpp", "src/hooks/transformchecks_hooks.asm",
                            "src/panelbuttons.cpp", "src/panelbuttons.h", "src/hooks/panelbuttons_hooks.asm"],
        "editorSearch": ["src/features/editorsearch.cpp", "src/hooks/editorsearch_hooks.asm"],
        "editorAutosave": ["src/features/editorautosave.cpp"],
        "techGadgets": ["src/features/techgadgets.cpp"],
        "incomeRates": ["src/features/incomerates.cpp", "src/hooks/incomerates_hooks.asm", "src/income.h"],
        "selectFattened": ["src/features/selectfattened.cpp"],
        "overlappingGroups": ["src/features/controlgroups.cpp", "src/hooks/controlgroups_hooks.asm"],
        "filledDecals": ["src/features/filleddecals.cpp", "src/hooks/filleddecals_hooks.asm"],
        "cultureUI": ["src/features/cultureui.cpp", "src/hooks/cultureui_hooks.asm"],
        "commandPages": ["src/features/commandpages.cpp", "src/hooks/commandpages_hooks.asm", "src/panelbuttons.cpp",
                         "src/panelbuttons.h", "src/hooks/panelbuttons_hooks.asm", "src/uigadgets.cpp", "src/uigadgets.h"],
        "ageUpTitles": ["src/features/ageuptitles.cpp", "src/hooks/ageuptitles_hooks.asm"],
    }),
}

# include name -> the section of the helpers page that has it
HELPER_OF = {
    "generated/sites.h": "site-table", "site.h": "site-table", "patch.h": "patching", "log.h": "log",
    "config.h": "cfg-reader", "features.h": "results", "unittypes.h": "extra-abstract-unit-types",
    "worldtick.h": "world-tick", "worldref.h": "which-match-it-is", "actiontags.h": "action-tags", "modifytypes.h": "modify-types", "techsubtypes.h": "tech-subtypes", "techdefcopy.h": "per-player-tech-definitions", "prototags.h": "proto-tags", "techtags.h": "tech-tags", "civtags.h": "civ-tags", "transformcalls.h": "transform-calls", "floatingtext.h": "floating-text",
    "deathobservers.h": "death-observers", "killobservers.h": "kill-observers", "ghostobservers.h": "placement-ghost-observers",
    "modifiers.h": "modifier-walk", "unitpanel.h": "unit-panel-row-the-minimized-interface", "datarefs.h": "data-refs", "unitinfo.h": "unit-info-for-the-panels",
    "namelists.h": "name-lists", "unitmodels.h": "models-on-a-unit",
    "savedmarkers.h": "state-kept-for-a-saved-game", "researchpay.h": "research-payment",
    "researchend.h": "research-end", "canresearch.h": "can-research-test", "techrollover.h": "tech-rollover", "buttoncorners.h": "button-corner-texts",
    "rofreads.h": "rof-reads", "floatingbars.h": "floating-bars", "progresspie.h": "progress-pie",
    "statpanelrows.h": "stat-panel-rows-the-normal-interface", "garrisonobservers.h": "garrison-entries",
    "rolloverciv.h": "rollover-civ", "hploss.h": "hit-point-losses", "protoswitch.h": "onoff-switch-of-a-passive-ability",
}
LANG = {".cpp": "cpp", ".h": "cpp", ".asm": "asm", ".inc": "asm"}


def anchor(title):
    return re.sub(r"[^a-z0-9 -]", "", title.lower()).replace(" ", "-")


def read(rel):
    return re.sub(r"\r*\n", "\n", (REPO / rel).read_bytes().decode("utf-8")).rstrip()


def site_table():
    text = read("src/generated/sites.h")
    sizes = {}
    for m in re.finditer(r"(k\w+)\[\] = \{([^}]*)\}", text):
        sizes[m.group(1)] = m.group(2).count(",") + 1
    table = {}
    for m in re.finditer(r'Site (k\w+)\{"(\w+)", 0x([0-9A-Fa-f]+), (k\w+), sizeof', text):
        table[m.group(1)] = (int(m.group(3), 16), m.group(2), sizes[m.group(4)])
    return table


def helpers_used(files):
    found = set()
    for rel in files:
        if rel.endswith(".cpp"):
            for name in re.findall(r'#include "(?:\.\./)?([^"]+)"', read(rel)):
                if name in HELPER_OF and name not in ("site.h", "generated/sites.h", "patch.h", "log.h", "features.h"):
                    found.add(name)
    return sorted(found)


def sites_used(files, table):
    names = set()
    for rel in files:
        if rel.endswith(".cpp"):
            names |= set(re.findall(r"sites::(k\w+)", read(rel)))
    return sorted(table[n] for n in names if n in table)


def section_text(page, title, files, table):
    out = [f"## {title}", ""]
    if page != "helpers":
        out += [f"Contract: [{title}]({GUIDE}#{anchor(title)}).", ""]
        needed = helpers_used(files)
        if needed:
            links = ", ".join(f"[`{n}`](helpers.md#{HELPER_OF[n]})" for n in needed)
            out += [f"Besides the core helpers, it needs: {links}.", ""]
        sites = sites_used(files, table)
        if sites:
            out += ["Sites: " + ", ".join(f"`{n}` `0x{va:X}` ({size} B)" for va, n, size in sites) + ".", ""]
    for rel in files:
        code = read(rel)
        fence = "````" if "```" in code else "```"
        out += [f"### {rel}", "", fence + LANG[pathlib.Path(rel).suffix], code, fence, ""]
    return out


def page_text(page, title, sections, table):
    out = [f"# Code for WoL: {title}", ""]
    out += ["Generated from `src/` by `tools/porting_code.py`. Don't edit this page: change `src/` and run the",
            "script. The code is under the [MIT license](../../LICENSE): keep the notice when you copy it.", ""]
    if page == "helpers":
        out += [f"What every feature uses. [The porting guide]({GUIDE}#helpers-you-need) says what each one maps to in",
                "WoL's DLL.", ""]
    else:
        out += [f"Read the [porting guide]({GUIDE}) first: it says what each hook expects and what it must preserve.",
                "Every feature also needs the core [helpers](helpers.md): the site table, patching and the log.", ""]
    if len(sections) > 1:
        out += ["Contents:"] + [f"- [{t}](#{anchor(t)})" for t in sections] + [""]
    for t, files in sections.items():
        out += section_text(page, t, files, table)
    return "\n".join(out).rstrip("\n") + "\n"


def build():
    table = site_table()
    return {f"{page}.md": page_text(page, title, sections, table) for page, (title, sections) in PAGES.items()}


def on_disk(name):
    """A page as it is now, with LF line ends; None if there is none."""
    path = OUT / name
    return path.read_bytes().decode("utf-8").replace("\r\n", "\n") if path.exists() else None


def main(argv):
    if argv not in ([], ["--check"]):
        sys.exit(__doc__)
    pages = build()
    if argv:
        bad = [n for n, text in pages.items() if on_disk(n) != text]
        extra = [p.name for p in OUT.glob("*.md") if p.name not in pages] if OUT.exists() else []
        if bad or extra:
            print("porting_code: out of date:", ", ".join(bad + extra))
            sys.exit(1)
        print(f"porting_code: {len(pages)} pages match src/")
        return
    OUT.mkdir(exist_ok=True)
    # Only the pages that change: one rewritten for its line ends alone shows up as modified in git.
    changed = [name for name, text in pages.items() if on_disk(name) != text]
    for name in changed:
        (OUT / name).write_bytes(pages[name].encode("utf-8"))
    print("porting_code: wrote", ", ".join(changed) or "nothing, every page matches src/")


if __name__ == "__main__":
    main(sys.argv[1:])
