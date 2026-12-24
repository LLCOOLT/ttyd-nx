# Name provenance

Where the names in this repository come from, and which ones were invented here. A name you make up for a function or a global variable gets a row under [Invented names](#invented-names), in its area. Take the row out when the name goes, or when a better source turns up and the name changes. For types, members, enum values and file-local helpers, the comment at the declaration gives the evidence.

The tables give no address for a function: `data/functions.csv` has them all. Variables have theirs where it is known.

## Where the names come from

`data/functions.csv` names all 29,636 functions that count towards the progress figures:

| Source | Functions | How sure |
| --- | ---: | --- |
| [The C++ library and the compiler](#names-the-compiler-makes): `std::` templates, `std::function`, static initialisers, thunks | 9,715 | Exact |
| Constructors, destructors and operators: named by their class | 2,347 | As sure as the class name |
| [AngelScript](#angelscript) | 1,424 | Exact |
| [Nintendo's SDK](#nintendos-sdk), code compiled into the game | 251 | Mostly from general knowledge |
| [Script functions](#script-functions): the C++ function behind a script function | 6,802 | Exact name, the scope can be wrong |
| [Type names of lambdas](#type-names-of-lambdas), and overrides of the methods they name | 656 | Exact |
| [Named after a script function](#named-after-a-script-function) that does the same or calls it | 782 | Likely |
| [Other strings in the game](#other-strings-in-the-game) | 19 | Exact |
| [The GameCube game](#the-gamecube-game) | 239 | Likely |
| [Invented here](#invented-names) | 7,401 | A description, not the original name |

Of the 3,092 library functions that do not count (`L`), `main` exports the names of a few. The other names come from general knowledge of the libraries and can be wrong; many functions have none.

A name from the game stays as it is, also when it is misspelt or in another style than its neighbours.

## Names from the game

### Class names

The compiler left the names of all classes with virtual functions in `main` (`typeinfo` strings). `data/classes.csv` lists them, and these names are exact. Classes without virtual functions have no such record; their names are invented unless a script type, a lambda or a template argument shows them.

### Script functions

The game registers its functions, types and variables with the AngelScript engine under readable declarations, such as `void btl::unit::RestoreAttackCount(int)`. `python tools/setup.py --tables` lists all of them in `build/tables/script_api.csv`, with the address of the C++ function. Its `Name` column says which functions `tools/name_registrations.py` named; its `Notes` column says why the others were left out.

- A script function becomes a file-local function in the global namespace, because each of the 87 whose real name is known has that form. Functions in a script namespace that is also a class are static members of the class. Methods of script types become methods.
- Parameter types come from the declaration where the C++ type is certain: numbers, `string` (`as::string`), the registered value types and `chr::Handle` (`wld::chr::ChrHandle`).
- Two natives can have the same name in different files. The checks accept any function of that name.
- Script constructors and factories have no name of their own; see [Global namespace, scripts and maps](#global-namespace-scripts-and-maps).

### Type names of lambdas

A lambda kept in a `std::function` has a type name that contains the whole signature of the function around it. For example, `ZL24SetLightCastShadowEnableN3wld3chr9ChrHandleERKN2as6stringEbE3$_2` is a lambda in `SetLightCastShadowEnable(wld::chr::ChrHandle, const as::string&, bool)`. The 688 lambdas of this kind name 137 functions directly, each checked with the compiler.

Where the named function is virtual, the same method of the other classes has the name too: `draw`, `collect`, `_pickupCore` and so on. That gives 519 more.

### Named after a script function

These functions are not registered themselves. They have the name of a script function that does the same work, and in most cases calls them. A few do it for another kind of object than the script function; the last column shows its scope. Methods start with a small letter, as the methods with known names do.

**Global namespace, scripts and maps**

| Scope | Functions | Script scope |
| --- | --- | --- |
| (global) | `GetChrHandle` | `btl::unit` |
| (global) | `SetDisableMeshCollision` | `gmap` |
| (global) | `intplGetValue` | `math` |
| `badgeshop` | `BottakuruDec`, `BottakuruInc`, `BunnyTeresaDec`, `BunnyTeresaInc`, `GetSpecialZaikoCount`, `SpecialDec`, `SpecialInc`, `StarmaniacDec`, `StarmaniacInc`, `ThrowDec`, `ThrowInc` | `badgeshop` |
| `badgeshop` | `TeresaBadgeItemListInit` | `window` |
| `johoya` | `DataAlloc`, `GetKetiOldjohoLabel`, `MakeKetiNewjohoLabel` | `johoya` |
| `uranaisi` | `DataAlloc`, `GetNextCountRemain`, `GetStarpieceCountRemain`, `GetStarpieceLabel`, `GetSupercoinCountRemain`, `GetSupercoinLabel` | `uranaisi` |

**AngelScript binding (`as`)**

| Scope | Functions | Script scope |
| --- | --- | --- |
| `as::string` | `length`, `resize`, `substr` | `string` |

**Collision (`collision`)**

| Scope | Functions | Script scope |
| --- | --- | --- |
| `collision::Manager` | `searchSafetyZone` | `hit` |

**Debug (`dbg`)**

| Scope | Functions | Script scope |
| --- | --- | --- |
| `dbg::DebugWindow` | `AddEdit`, `AddUsage` | `dbg::DebugWindow` |
| `dbg::mobj` | `SetFlag`, `SetSwitch` | `mobj` |

**Effects (`eft`)**

| Scope | Functions | Script scope |
| --- | --- | --- |
| `eft` | `ClearBind`, `IsAnimeEnd`, `SetAnimeFrame`, `SetSoundSignal` | `eft` |
| `eft` | `CreatePointLight`, `CreateSpotLight` | `gfx` |
| `eft::Category` | `killSkip` | `eft` |
| `eft::Effect` | `setScale` | `btl::effect` |
| `eft::Emitter` | `setColor0`, `setColor1`, `setEmissionIntervalScale`, `setEmissionRatioScale`, `setParticleLifeScale`, `setVisible` | `eft` |
| `eft::Manager` | `entryByMap`, `hideGroup`, `hideOtherGroup`, `showGroup`, `showOtherGroup` | `eft` |
| `eft::NormalEmitter` | `setColor0`, `setColor1`, `setEmissionIntervalScale`, `setEmissionRatioScale`, `setParticleLifeScale`, `setVisible` | `eft` |

**Fades (`fade`)**

| Scope | Functions | Script scope |
| --- | --- | --- |
| `fade::Fade` | `setCenter` | `fade` |
| `fade::FadeStandard` | `isEnd`, `setCenter` | `fade` |
| `fade::FadeSubColor` | `isEnd`, `setCenter` | `fade` |
| `fade::FadeSubModel` | `isEnd`, `setCenter` | `fade` |
| `fade::Manager` | `isBright` | `fade` |
| `fade::SoundSignalTarget` | `getName` | `fade` |

**Files (`fs`)**

| Scope | Functions | Script scope |
| --- | --- | --- |
| `fs::Manager` | `preLoadFile`, `preLoadFileDecomped` | `fs` |

**Graphics (`gfx`)**

| Scope | Functions | Script scope |
| --- | --- | --- |
| `gfx::LightGroup` | `createPointLight`, `createSpotLight`, `destroyLight` | `gfx` |
| `gfx::Renderer` | `changeCharaParams`, `changeGridLightProbe`, `changeItemParams`, `changeSubRenderParams`, `changeSubRenderParamsByPlace`, `changeSubRenderParamsDirect`, `endOtherRenderParams`, `setSubSettingPlaceState` | `gfx` |
| `gfx::models::DefaultObj` | `setDepthWriteTranslucentOpacity` | `btl::unit` |
| `gfx::models::DefaultObj` | `replaceTexture`, `setTranslucentOpacity` | `chr` |
| `gfx::util` | `SetMaterialParam` | `chr` |

**Math (`math`)**

| Scope | Functions | Script scope |
| --- | --- | --- |
| `math` | `AngleABf`, `CalcDir`, `CompareAngle`, `CorrectDeg`, `MoveDir` | `math` |
| `math::Mtx43` | `Identity`, `LookAtRightHanded`, `LookToRightHanded`, `MakeRotation` | `math::Mtx43` |
| `math::Mtx44` | `PerspectiveFieldOfViewRightHanded` | `math::Mtx44` |
| `math::Quat` | `FromYawPitchRoll`, `Slerp`, `Squad` | `math::Quat` |
| `math::RoundedNonuniformSpline` | `getLength` | `math::bezier::Vec3EasingParam` |
| `math::bezier` | `Back`, `Bounce`, `Circular`, `Cubic`, `Elastic`, `Exponential`, `Quartic`, `Quintic`, `Sine` | `math::bezier` |

**Movies (`mov`)**

| Scope | Functions | Script scope |
| --- | --- | --- |
| `mov::Manager` | `addRenderingTarget`, `isReadyPreload`, `isReadyPreloadAll`, `removeRenderingTarget` | `mov` |

**Messages (`msg`)**

| Scope | Functions | Script scope |
| --- | --- | --- |
| `msg` | `ClearReadFlag`, `ClearSkipFlag`, `GetPageNum`, `GetReadFlag`, `IsSpace`, `SetReadFlag` | `msg` |
| `msg::Manager` | `loadMapSlot` | `msg` |
| `msg::Message` | `isFinish`, `isTextEnd`, `setChrAnime`, `setPosAuto` | `msg` |

**Inventory (`pouch`)**

| Scope | Functions | Script scope |
| --- | --- | --- |
| `pouch::PouchData` | `checkItem`, `equipCheckBadge`, `getEmptyHaveItemCount`, `getHammerLv`, `getHaveBadgeCount`, `getYoshiName`, `openMail`, `removeItem`, `removeItemIndex`, `removeItemNoEq`, `removeKeepItem`, `removeKeepItemIndex`, `reviseMarioParam`, `revisePartyParam`, `setYoshiName` | `pouch` |

**Sound (`snd`)**

| Scope | Functions | Script scope |
| --- | --- | --- |
| `snd` | `SoundTriggerSetString` | `chr` |
| `snd` | `CacheLoadBattle`, `CacheLoadCommon`, `CacheLoadField`, `CacheUnloadBattleFull`, `CacheUnloadCommonFull`, `CacheUnloadFieldFull`, `DisableCheckStopBGM`, `DisableCutSceneChangeVolCtrl`, `DisablePitchCtrlBGM`, `DisablePitchCtrlFF`, `DisablePitchCtrlSE`, `DoneSkip`, `EnableCheckStopBGM`, `EnableCutSceneChangeVolCtrl`, `EnablePitchCtrlBGM`, `EnablePitchCtrlFF`, `EnablePitchCtrlSE`, `ExitField`, `GetDefineFloat`, `GetDefineInt`, `GetListenerPos`, `GetSlotHandle`, `GetVoiceHandle`, `GroupCtrlPop`, `GroupCtrlPush`, `GroupCtrlPushCurrent`, `IsExistLabel`, `IsReadyCache`, `LoadData`, `PauseSkipPoint`, `ResetSeqVoice`, `ResumeSkipPoint`, `SilentCinemaIn`, `SilentHouseIn`, `StartSkipPoint` | `snd` |
| `snd::BGM` | `CleanStack`, `GetCurrentBGM`, `GetPitch`, `GetPlayTime`, `GetVolume`, `GetVolumeTimer`, `IsActive`, `IsActiveTimer`, `IsPrepared`, `Pause2`, `Pause`, `Play`, `PlayAdd`, `PlayAddSync`, `PlayBeat`, `PlaySync`, `PlayTimer`, `Prepare`, `PrepareBeat`, `ResumePause2`, `ResumePause`, `SetLPF`, `SetLPFEx`, `SetPan`, `SetPitch`, `SetSurroundPan`, `SetVolume`, `SetVolumeEx`, `SetVolumeTimer`, `Silent`, `Stop`, `StopTimer` | `snd::bgm` |
| `snd::Bus` | `Change` | `snd::bus` |
| `snd::Effect` | `Change` | `snd::effect` |
| `snd::Env` | `GetListenerPos` | `snd` |
| `snd::Env` | `Play`, `PlayElement`, `Resume`, `Stop`, `StopElement` | `snd::env` |
| `snd::EnvBGM` | `GetListenerPos` | `snd` |
| `snd::EnvBGM` | `Change`, `Mute`, `Pause`, `Play`, `PlayElement`, `ResumeMute`, `ResumePause`, `SetLPFElement`, `SetVolume`, `SetVolumeElement`, `Silent`, `Stop`, `StopElement` | `snd::envbgm` |
| `snd::FF` | `Play`, `PlayMuteBGM`, `PlayNoCtrlBGM`, `PlaySilentBGM`, `Stop` | `snd::ff` |
| `snd::FileStreamManager` | `CacheLoadBattle`, `CacheLoadCommon`, `CacheLoadField`, `CacheUnloadBattleFull`, `CacheUnloadCommonFull`, `CacheUnloadFieldFull` | `snd` |
| `snd::GogoS` | `ResumeWorldOut` | `snd` |
| `snd::GogoS` | `GetVolumeForCrossFade`, `SetVolumeForCrossFade` | `snd::bgm` |
| `snd::GogoS` | `SetMonoBgmEffectParam` | `snd::effect` |
| `snd::Manager` | `EnableListener` | `cam` |
| `snd::Manager` | `StopSoundSignal` | `chr` |
| `snd::Manager` | `GetSlotHandle`, `GetVoiceHandle`, `ResetSeqVoice`, `SetMasterVolume` | `snd` |
| `snd::Slot` | `Mute`, `Pause`, `ResumeMute`, `ResumePause`, `Silent` | `snd::slot` |
| `snd::Wind` | `Play`, `Stop` | `snd::wind` |
| `snd::bgm` | `_Mute`, `_ResumeMute`, `ChangeCtrlBGM`, `CleanStack`, `GetBeatCtrlBGM`, `GetBeatExCtrlBGM`, `GetCurrentBGM`, `GetHalfBeatCtrlBGM`, `GetHalfBeatExCtrlBGM`, `GetMeasureCtrlBGM`, `GetMeasureExCtrlBGM`, `GetPitch`, `GetPlayTime`, `GetTimeCtrlBGM`, `GetVolume`, `GetVolumeTimer`, `IsActive`, `IsActiveTimer`, `IsPrepared`, `Pause2`, `Pause`, `Play`, `PlayAdd`, `PlayAddSync`, `PlayBeat`, `PlayOrderCtrlBGM`, `PlayOrResume`, `PlaySync`, `PlaySyncCtrlBGM`, `PlayTimer`, `Prepare`, `PrepareBeat`, `ResumePause2`, `ResumePause`, `SetLPF`, `SetLPFEx`, `SetPan`, `SetPitch`, `SetSurroundPan`, `SetVolume`, `SetVolumeEx`, `SetVolumeTimer`, `Silent`, `Start`, `Stop`, `StopTimer` | `snd::bgm` |
| `snd::bus` | `Change` | `snd::bus` |
| `snd::dispos` | `PlayBGM`, `PlayEnv`, `PlayEnvBGM`, `PlayWind`, `SetupAuxBus`, `SetupEffect`, `SetupEvent`, `SetupGroup`, `SetupSurround` | `snd::dispos` |
| `snd::effect` | `Change` | `snd::effect` |
| `snd::env` | `ForceStopRequest`, `Play`, `PlayElement`, `PlaySub`, `Resume`, `Silent`, `Stop`, `StopElement` | `snd::env` |
| `snd::envbgm` | `Change`, `Mute`, `Pause`, `Play`, `PlayElement`, `ResetBGM`, `Resume`, `ResumeMute`, `ResumePause`, `SetLPFElement`, `SetVolume`, `SetVolumeElement`, `Silent`, `Stop`, `StopElement` | `snd::envbgm` |
| `snd::evt` | `GetEventValue`, `Run`, `SetEventValue` | `snd::evt` |
| `snd::evt::Manager` | `GetEventValue`, `Run`, `SetEventValue` | `snd::evt` |
| `snd::ff` | `IsActive`, `Play`, `PlayMuteBGM`, `PlayNoCtrlBGM`, `PlaySilentBGM`, `SetLPF`, `SetPan`, `SetSurroundPan`, `SetVolume`, `Stop` | `snd::ff` |
| `snd::se` | `GetPlayTime`, `GetPos`, `GetVolume`, `IsActive`, `IsPrepared`, `Kill`, `Mute`, `Pause`, `Play`, `PlayPos`, `Prepare`, `PreparePos`, `ResumeMute`, `ResumePause`, `SetBiquad`, `SetLpf`, `SetPan`, `SetPitch`, `SetPos`, `SetSpan`, `SetVolume`, `Silent`, `Start`, `Stop`, `StopAll`, `StopNoRelease` | `snd::se` |
| `snd::slot` | `GetVolume`, `GetVolumeEx`, `GetVolumeExEx`, `Mute`, `Pause`, `ResumeMute`, `ResumePause`, `SetHPF`, `SetLPF`, `SetSendAuxA`, `SetVolume`, `SetVolumeEx`, `SetVolumeExEx`, `Silent` | `snd::slot` |
| `snd::target::BaseNX` | `SetMasterVolume` | `snd` |
| `snd::wind` | `Play`, `Resume`, `Stop` | `snd::wind` |

**System (`sys`)**

| Scope | Functions | Script scope |
| --- | --- | --- |
| `sys` | `SetSystemFlag` | `sys` |

**User interface (`ui`)**

| Scope | Functions | Script scope |
| --- | --- | --- |
| `ui::Layer` | `setBillboard`, `setText` | `ui::model` |
| `ui::SoundSignalTarget` | `isAlive` | `btl::ui` |
| `ui::hud` | `StatusAPBlink`, `StatusWindowCheck` | `btl::ui` |
| `ui::hud` | `IsCompleteBadge`, `IsCompleteCooking`, `IsCompleteMonosiri`, `StatusFlash`, `StatusFlashCoin`, `StatusFlashStarPoint` | `ui::hud` |
| `ui::hud::KpaUI` | `keySettingGround`, `keySettingHide`, `keySettingPaper`, `keySettingPlane`, `keySettingRoll`, `keySettingSea` | `ui::kpa` |
| `ui::hud::Model` | `calcTextWidth`, `createLocator`, `getLocatorWorldPos`, `itemTextureReplace`, `setBindText`, `setText`, `setTextCursor`, `setTextDrawFlagLeft`, `setTextLineHeight`, `setupCoin` | `ui::model` |
| `ui::hud::Timer` | `setTime` | `ui::kpa` |

**World (`wld`)**

| Scope | Functions | Script scope |
| --- | --- | --- |
| `wld::GfxObj` | `beginOtherRenderParams`, `changeRenderParams`, `preLoadRenderParams` | `gfx` |
| `wld::base::Model` | `changeLightAnime`, `disableSoundSignal`, `enableSoundSignal` | `chr` |
| `wld::base::Model` | `changeAnime`, `setAnimeFrame` | `ui::model` |
| `wld::res::Manager` | `unloadCategory` | `eft` |

**Battle (`wld::btl`)**

| Scope | Functions | Script scope |
| --- | --- | --- |
| `wld::btl` | `MovePos` | `btl::util` |
| `wld::btl` | `ChoiceSamplingEnemy`, `SamplingEnemy` | `btl::weapon` |
| `wld::btl::AudienceWork` | `inviteApInfoReport` | `btl` |
| `wld::btl::AudienceWork` | `addNum`, `addTargetNum`, `changeStatus`, `detectPakkunEatTarget`, `itemOn`, `joyEnding`, `soundBingoOut`, `soundBingoStop`, `soundBooing`, `soundCheer`, `soundCrisis`, `soundEnter`, `soundEscape`, `soundFever`, `soundFeverStop`, `soundGreatCheers`, `soundGreatCheersEx`, `soundSpecial`, `soundSurprise` | `btl::audience` |
| `wld::btl::BattleCamera` | `setMode` | `btl::camera` |
| `wld::btl::BattleWork` | `changeParty` | `btl` |
| `wld::btl::BattleWork` | `getPartyId` | `btl::unit` |
| `wld::btl::CommandWork` | `sortPhaseMoveTable` | `btl` |
| `wld::btl::CommandWork` | `checkChangePositionEnable`, `checkConcluded` | `btl::seq` |
| `wld::btl::StageData` | `changeSubRenderParams` | `btl::stage` |
| `wld::btl::StageWork` | `dispellFogFromBomb`, `objectFallCheck` | `btl::stage` |
| `wld::btl::effect` | `Entry` | `btl::effect` |
| `wld::btl::effect::Effect` | `setAnimeFrame`, `setAnimeSpeed` | `btl::item` |
| `wld::btl::effect::Effect` | `createLocator` | `btl::mobj` |
| `wld::btl::effect::Effect` | `changeAnime`, `isReady` | `btl::model` |
| `wld::btl::effect::Effect` | `disableShadow`, `disableSoundSignal`, `enableSoundSignal`, `getLocatorRotate`, `getLocatorScale`, `getLocatorWorldPos`, `setLocatorRotate`, `setLocatorScale`, `setSoundSignalAddName` | `btl::unit` |
| `wld::btl::effect::Effect` | `setBoundingTypeDefault`, `setBoundingTypeDynamic` | `gmap` |
| `wld::btl::item::Manager` | `entryFall`, `entryFallGet` | `btl::item` |
| `wld::btl::map::Map` | `hideGrp`, `showGrp` | `btl::map` |
| `wld::btl::mobj::Mobj` | `getLocatorWorldPos`, `setBakeFade`, `setModelFadeModeToOriginalOpacity` | `btl::mobj` |
| `wld::btl::sac` | `BakuGameHeihoReturn`, `BakuGameMain` | `btl::sac` |
| `wld::btl::ui::Manager` | `isReady` | `btl::model` |
| `wld::btl::ui::UIBase` | `isReady` | `btl::model` |
| `wld::btl::ui::UIDamage` | `damageHP`, `healFP`, `healHP` | `btl::ui` |
| `wld::btl::ui::UILayer` | `setFollow` | `btl::unit` |
| `wld::btl::ui::UILayer` | `setText` | `ui::model` |
| `wld::btl::ui::UIModel` | `isReady` | `btl::model` |
| `wld::btl::ui::UIModel` | `disableShadow`, `disableSoundSignal`, `enableSoundSignal`, `getLocatorRotate`, `getLocatorScale`, `setLocatorScale`, `setSoundSignalAddName` | `btl::unit` |
| `wld::btl::ui::UIModel` | `replaceTexture` | `chr` |
| `wld::btl::ui::UIModel` | `setBoundingTypeDefault`, `setBoundingTypeDynamic` | `gmap` |
| `wld::btl::ui::UIModel` | `changeAnime`, `createLocator`, `getLocatorWorldPos`, `setAnimeFrame`, `setAnimeSpeed`, `setLocatorRotate` | `ui::model` |
| `wld::btl::unit::BTLUNIT` | `checkStatus`, `clearAllStatus`, `disableSoundSignal`, `enableSoundSignal`, `equipItem`, `getFp`, `getLandSound`, `getMaxFp`, `phaseEventStartDeclare`, `playSe`, `setStatus`, `startWaitEvent`, `startWaitSubEvent`, `unequipItem` | `btl::unit` |
| `wld::btl::unit::BTLUNIT` | `payWeaponCost` | `btl::weapon` |
| `wld::btl::unit::Model` | `setModelFadeModeToOriginalOpacity` | `btl::model` |
| `wld::btl::unit::Model` | `disableShadow` | `btl::unit` |
| `wld::btl::unit::UNITPARTS` | `createLocator` | `btl::mobj` |
| `wld::btl::unit::UNITPARTS` | `clearSoundSignalAddName`, `getLandSound`, `getLocatorPos`, `getLocatorRotate`, `getLocatorScale`, `playSe`, `setBakeFade`, `setSoundSignalAddName`, `stopSoundSignal` | `btl::unit` |
| `wld::btl::unit::boss` | `BattenSatelliteToInside`, `BattenSatelliteToOutside` | `btl::unit::boss` |
| `wld::btl::unit::enemy` | `BarriernSatelliteToInside`, `BarriernSatelliteToOutside` | `btl::unit::enemy` |

**Characters (`wld::chr`)**

| Scope | Functions | Script scope |
| --- | --- | --- |
| `wld::chr` | `GetHandle` | `chr` |
| `wld::chr::Chr` | `changeAnime`, `changeLightAnime`, `createAccess`, `disableBackFace`, `enableBackFace`, `forceHitMapFoot`, `getAnimeFrame`, `getId`, `getPos`, `getPosX`, `getPosY`, `getPosZ`, `isAnimeEnd`, `isFootstepsTiming`, `isPlayer`, `playSE`, `setAccessBalloonOffsHeight`, `setAccessBalloonOffsRate`, `setAccessBalloonType`, `setAccessLimit`, `setAnimeFrame`, `setCheckMapAdhere`, `setCheckMapWaterSurface`, `setFollow`, `setHitSize`, `setHouseOut`, `setModelFadeToDefault`, `setPos`, `startModelFadeIn`, `startModelFadeOut`, `stopSE` | `chr` |
| `wld::chr::Chr` | `getHammerHitOffsetPos`, `getHammerHitSize`, `setCheckToHitMap`, `setHammerHitOffsetPos`, `setHammerHitSize` | `npc` |
| `wld::chr::Chr` | `setCheckToHitMapUpper` | `party` |
| `wld::chr::Chr` | `setCheckToHitMapLower`, `setCheckToHitMapSide` | `player` |
| `wld::chr::Direction` | `setPeraType` | `chr` |
| `wld::chr::HitObj` | `setPos` | `chr` |
| `wld::chr::ModelCtrl` | `changeAnime`, `hasAnime`, `resizeCh`, `setFlat` | `chr` |
| `wld::chr::Param` | `getDirVec` | `chr` |
| `wld::chr::SlitModelCtrl` | `hasAnime` | `chr` |
| `wld::chr::SyncBones::Bone` | `setMatrix` | `chr` |
| `wld::chr::Target` | `getPos` | `chr` |
| `wld::chr::color` | `GetBadgeColor` | `chr` |

**Field (`wld::fld`)**

| Scope | Functions | Script scope |
| --- | --- | --- |
| `wld::fld::col::Manager` | `addBoundingBox`, `getBoundingShapePos`, `getBoundingShapeSize`, `isContainBoundingBox`, `isExistBoundingShape`, `setBoundingShapePos`, `setEnabledBoundingShape` | `gmap` |
| `wld::fld::data` | `GetStarpieceCount` | `uranaisi` |
| `wld::fld::gmap` | `GetHandle` | `gmap` |
| `wld::fld::gmap::Gmap` | `disableMeshCollision`, `enableMeshCollision`, `getScript`, `hideNode`, `isHideNode`, `isShowNode`, `setDisableMeshCollision`, `showNode` | `gmap` |
| `wld::fld::item` | `GetHandle`, `IsCollected` | `item` |
| `wld::fld::item::Item` | `getId`, `getItemManual`, `playGetEffect`, `runGetFuncForMobj` | `item` |
| `wld::fld::item::Manager` | `setUseEvent` | `item` |
| `wld::fld::maplink::Manager` | `selectSameLocateLink` | `gmap` |
| `wld::fld::mobj` | `GetHandle` | `mobj` |
| `wld::fld::mobj::Mobj` | `directReaction`, `getItemLct`, `incItemSetEntryCount`, `resetItemSetEntryCount`, `setMultimapTexture`, `setMultimapTextureDirect` | `mobj` |
| `wld::fld::nannpc` | `SetSize` | `nannpc` |
| `wld::fld::npc` | `GetHandle` | `npc` |
| `wld::fld::npc::Npc` | `beginEvent`, `changeStateExit`, `clearPreEntry`, `endEvent`, `exitChild`, `forceRunPreEntry`, `isPreEntry`, `periodActionPrevAnim`, `popActionPrev`, `pushActionFirst`, `pushActionPrev`, `resetSwitch`, `setBattleSetId`, `setCheckToHitMapLower`, `setCheckToHitMapSide`, `setCheckToHitMapUpper`, `setPreEntry`, `switchAll` | `npc` |
| `wld::fld::npc::DisposNpc` | `isDefeated`, `setDefeat` | `npc` |
| `wld::fld::party` | `GetHandle` | `party` |
| `wld::fld::party::Manager` | `addCloudWindTime`, `addParty`, `removeParty`, `startCloudWind` | `party` |
| `wld::fld::party::Manager` | `removeAll` | `util::notice::Manager` |
| `wld::fld::party::Party` | `setCheckToHitMap` | `npc` |
| `wld::fld::party::Party` | `cancelAction`, `damageElectric`, `damageFire`, `damageKnockBack`, `damageToge`, `damageWaterDeep`, `damageYoko`, `forceCancelAction`, `resetAction`, `setCheckToHitMapLower`, `setCheckToHitMapSide`, `setCheckToHitMapUpper`, `stopActionScript`, `switchAction` | `party` |
| `wld::fld::player` | `GetHandle` | `player` |
| `wld::fld::player::Player` | `setCheckToHitMap` | `npc` |
| `wld::fld::player::Player` | `setCheckToHitMapUpper` | `party` |
| `wld::fld::player::Player` | `beginVivianHide`, `damageOnlyHP`, `endVivianHide`, `exitDamageEvent`, `getKoopa2DLevel`, `getRecoverPos`, `getRunSpeed`, `getWalkSpeed`, `isBarrelLift`, `isDamageEvent`, `isEnableCallPartyHint`, `isJabaraJumpAll`, `isPlaneModeAll`, `isRollMode`, `isSlitMode`, `isSlitNarrowArea`, `isYoshiRide`, `playStampSE`, `setCheckToHitMapLower`, `setCheckToHitMapSide`, `setKoopa2DMode`, `setPeachSizeBig`, `setPeachSizeNormal`, `setPeachSizeSmall`, `toPlaneMode`, `toRollModeImmediate` | `player` |
| `wld::fld::player::PlayerParam` | `getFrontMobj` | `player` |

### Other strings in the game

- `wld::btl::weapon`: `weaponGetACOutputParam`, `weaponGetFPPowerDefault`, `weaponGetFPPowerFPHalf`, `weaponGetPowerDefault`, `weaponGetPowerFromGulliblePartyAttackLv`, `weaponGetPowerFromMarioHammerLv`, `weaponGetPowerFromMarioJumpLv`, `weaponGetPowerFromPartyAttackLv`, `weaponGetPowerHPHalf`, `weaponGetPowerHPHalf2`, `weaponGetPowerOverlapHammer1`, `weaponGetPowerOverlapJump1`, `weaponGetPowerSlotPoisonKinokoFP`, `weaponGetPowerSlotPoisonKinokoHP`, `weaponGetPowerTatsumaki`, `weaponGetPower_Deka`, `weaponGetPower_Gonbaba`, `weaponGetPower_Scissor`, `weaponGetPower_ZubaStar`. The weapon data names its power functions as text.
- The profiler's labels name the start-up's processes, such as `gfx->main`, `gfx->draw`, `gfx->postMain`, `dbg->main`, `g_Wld->main`, `g_Wld->debugMain` and `g_AS->postMain`. The `main` of each system follows them.
- The names of data tables, such as `snd::data::s_slotDataList` and `wld::fld::data::s_data`, are symbols the game looks up in its data modules.
- Error messages show some members (`m_SsrMaxTickness`), which is where the `m_` form comes from.

## Names from libraries

### Names the compiler makes

The names of the C++ library's templates, of `std::function`, of static initialisers (`_GLOBAL__sub_I_<file>`) and of thunks follow from the code. The file name in a static initialiser is ours.

### AngelScript

The game contains AngelScript 2.35.0 and its add-ons, with some changes. The names are those of its published source. The game's own additions are not in that source:

Named for what they do: `RegisterScriptPrint`; `CScriptAny::GetValueObject`; `CScriptBuilder::ExcludeCode`; `asCExprValue::SetConstantQW`; `asCMemoryMgr::FreeAllMemory`; `asCTypeInfo`: `DerivesFromEquivalent`, `ImplementsEquivalent`; `asCWriter::SListAdjuster::SetNextType`.

### Nintendo's SDK

`include/nn` is written for this project. It declares only what the game uses, and it has not been compared with Nintendo's own files. Its names have three sources:

- **From the game:** the functions `main` imports from `nnSdk`, and the class names it contains. These are exact.
- **From general knowledge of the SDK's naming:** most enum values and struct members, and the functions that `main` has inlined or contains without a symbol. The game does not show these names, so they can be wrong.
- **Invented** from what the code does. The comment at the declaration says so.

The file names under `include/nn` are this project's too. The `LMS_` functions of the message library belong to the second group.

| Names | Why |
| --- | --- |
| `nn::font::TagProcessorBase`: `CalculateRect`, `Process` | From the slots of nn::font::TagProcessorBase they override (NintendoSDK names) |
| `nn::g3d::ResBone::FindUserData`; `nn::g3d::ResMaterial`: `FindRenderInfo`, `FindUserData`; `nn::g3d::ResShaderAssign::FindShaderOption` | From the NintendoWare g3d API |

Functions whose names are guesses from what they do: `nn::atk::EffectCompressor`: `GetChannelIndices`, `GetEffectType`; `nn::atk::FxFFT`: `Analyze`, `ToDecibels`; `nn::atk::FxFinalMix::SetActive`; `nn::atk::FxFinalMix::BiQuad4::SetSampleRate`; `nn::atk::FxMSEQ::BiQuad4::SetSampleRate`; `nn::atk::FxMultiBridge`: `Add`, `Remove`; `nn::atk::FxSimpleLimiter`: `FxSimpleLimiter`, `Stop`; `nn::atk::FxSpeaker::GetLevel`; `nn::atk::FxSpeaker::BiQuad4::SetSampleRate`; `nn::atk::Sound3DEngine::UpdateAmbientParam`; `nn::font::Font::GetBaselinePos`; `nn::font::ResFontBase::IsBorderEffectEnabled`; `nn::font::TextWriterBase`: `Print`, `PrintImpl`; `nn::g3d`: `PlayPolicy_Loop`, `PlayPolicy_Onetime`; `nn::g3d::MaterialObj::FindShaderParamIndex`; `nn::g3d::ResModel::FindMaterialIndex`; `nn::g3d::ResSkeleton::FindBoneIndex`; `nn::g3d::SkeletalAnimBlender`: `ApplyToImpl`, `BlendImpl`, `SlerpImpl`; `nn::util::ResDic::FindIndex`.

## The GameCube game

Many functions of the battles, the menus and the Punies do the same thing step by step as in the 2004 game. Where the [GameCube decompilation](https://github.com/LLCOOLT/ttyd) has a function that matches, it has that name here. The spelling follows the class it is in, and prefixes such as `BtlUnit_` are dropped where the class says the same. `REL` is the GameCube module, `main` its main program.

A match of names is evidence for the work a function does. It does not prove that the 2024 source kept the name.

**Global namespace, scripts and maps**

| Here | GameCube name | REL |
| --- | --- | --- |
| `GetRegistStatus` | `_getRegistStatus` | main |
| `mri::puniAnimation` | `puniAnimation` | mri |
| `mri::puniFukki` | `puniFukki` | mri |
| `mri::puniMapBlk2Pos` | `puniMapBlk2Pos` | mri |
| `mri::puniMapFindbuff` | `puniMapFindbuff` | mri |
| `mri::puniMapPos2Blk` | `puniMapPos2Blk` | mri |
| `mri::puniModeAttack` | `puniModeAttack` | mri |
| `mri::puniModeAway` | `puniModeAway` | mri |
| `mri::puniModeAwayjump` | `puniModeAwayjump` | mri |
| `mri::puniModeChangeAttack` | `puniModeChangeAttack` | mri |
| `mri::puniModeChangeAway` | `puniModeChangeAway` | mri |
| `mri::puniModeDamage` | `puniModeDamage` | mri |
| `mri::puniModeDead` | `puniModeDead` | mri |
| `mri::puniModeEnter` | `puniModeEnter` | mri |
| `mri::puniModeEscape` | `puniModeEscape` | mri |
| `mri::puniModeExit` | `puniModeExit` | mri |
| `mri::puniModeFall` | `puniModeFall` | mri |
| `mri::puniModeMain` | `puniModeMain` | mri |
| `mri::puniModeMass` | `puniModeMass` | mri |
| `mri::puniModeNormal` | `puniModeNormal` | mri |
| `mri::puniModeParent` | `puniModeParent` | mri |
| `mri::puniModePiyori` | `puniModePiyori` | mri |
| `mri::puniModePreupdraft` | `puniModePreupdraft` | mri |
| `mri::puniModeRecover` | `puniModeRecover` | mri |
| `mri::puniModeSearch` | `puniModeSearch` | mri |
| `mri::puniModeUpdraft` | `puniModeUpdraft` | mri |
| `mri::puniModeWind` | `puniModeWind` | mri |
| `mri::puniModeWind_sub` | `puniModeWind_sub` | mri |
| `mri::puniMoveMain` | `puniMoveMain` | mri |
| `mri::puniParaAttack` | `puniParaAttack` | mri |
| `mri::puniSound` | `puniSound` | mri |
| `MsgCallback` | `msg_callback` | gra |
| `StartGame` | `start_game` | main |
| `tou_02::ext_fan_init` | `ext_fan_init` | tou |
| `tou_02::ext_fan_main` | `ext_fan_main` | tou |
| `WalkMain` | `walkMain` | main |

**Math (`math`)**

| Here | GameCube name | REL |
| --- | --- | --- |
| `math::bezier::EasingParam::GetValue` | `get_value` | main |

**Inventory (`pouch`)**

| Here | GameCube name | REL |
| --- | --- | --- |
| `pouch::GetPartyId` | `btlevtcmd_GetPartyId` | main |
| `pouch::PouchData::equipBadge` | `pouchEquipBadge` | main |
| `pouch::PouchData::equipBadgeIndex` | `pouchEquipBadgeIndex` | main |
| `pouch::PouchData::getItem` | `pouchGetItem` | main |
| `pouch::PouchData::unequipBadgeIndex` | `pouchUnEquipBadgeIndex` | main |

**User interface (`ui`)**

| Here | GameCube name | REL |
| --- | --- | --- |
| `ui::hud::HelpMain` | `help_main` | main |
| `ui::hud::itemUseDisp` | `itemUseDisp` | main |
| `ui::hud::itemUseDisp2` | `itemUseDisp2` | main |
| `ui::hud::SelectCompBteresa` | `select_comp_bteresa` | main |
| `ui::hud::SelectCompStarPiece` | `select_comp_starpiece` | main |
| `ui::hud::SelectCompType` | `select_comp_type` | main |
| `ui::hud::SelectDisp` | `select_disp` | main |
| `ui::hud::SelectMain` | `select_main` | main |
| `ui::hud::winBadgeDisp` | `winBadgeDisp` | main |
| `ui::hud::winBadgeInit` | `winBadgeInit` | main |
| `ui::hud::winBadgeMain` | `winBadgeMain` | main |
| `ui::hud::winItemDisp` | `winItemDisp` | main |
| `ui::hud::winItemInit` | `winItemInit` | main |
| `ui::hud::winItemMain` | `winItemMain` | main |
| `ui::hud::winLogExit` | `winLogExit` | main |
| `ui::hud::winLogInit` | `winLogInit` | main |
| `ui::hud::winLogMain` | `winLogMain` | main |
| `ui::hud::winLogMain2` | `winLogMain2` | main |
| `ui::hud::winMain` | `winMain` | main |
| `ui::hud::winMarioDisp` | `winMarioDisp` | main |
| `ui::hud::winMarioExit` | `winMarioExit` | main |
| `ui::hud::winMarioInit` | `winMarioInit` | main |
| `ui::hud::winPartyDisp` | `winPartyDisp` | main |
| `ui::hud::winPartyExit` | `winPartyExit` | main |
| `ui::hud::winPartyInit` | `winPartyInit` | main |
| `ui::hud::winPartyMain` | `winPartyMain` | main |
| `ui::hud::winReInit` | `winReInit` | main |
| `ui::hud::winRootDisp` | `winRootDisp` | main |
| `ui::hud::winRootMain` | `winRootMain` | main |
| `ui::hud::winSortEntry` | `winSortEntry` | main |
| `ui::hud::winSortMain` | `winSortMain` | main |

**World (`wld`)**

| Here | GameCube name | REL |
| --- | --- | --- |
| `wld::AngleABf` | `angleABf` | main |
| `wld::CountDownMain` | `countDownMain` | main |
| `wld::MakeKey` | `makeKey` | main |
| `wld::MovePos` | `movePos` | main |
| `wld::SinCosf` | `sincosf` | main |

**Battle (`wld::btl`)**

| Here | GameCube name | REL |
| --- | --- | --- |
| `wld::btl::_check_fp_recover_item` | `_check_fp_recover_item` | main |
| `wld::btl::_check_hp_recover_item` | `_check_hp_recover_item` | main |
| `wld::btl::_check_status_attack_item` | `_check_status_attack_item` | main |
| `wld::btl::_check_status_recover_item` | `_check_status_recover_item` | main |
| `wld::btl::_check_status_support_item` | `_check_status_support_item` | main |
| `wld::btl::AudienceWork::caseAppeal` | `BattleAudience_Case_Appeal` | main |
| `wld::btl::AudienceWork::checkReactionPerPhase` | `BattleAudience_CheckReactionPerPhase` | main |
| `wld::btl::AudienceWork::dispAudience` | `BattleAudienceDispAudience` | main |
| `wld::btl::AudienceWork::dispItem` | `BattleAudienceDispItem` | main |
| `wld::btl::AudienceWork::settingAudience` | `BattleAudienceSettingAudience` | main |
| `wld::btl::BattleAcHelpMain` | `BattleAcHelpMain` | main |
| `wld::btl::BattleAcrobatMain` | `BattleAcrobatMain` | main |
| `wld::btl::BattleActionCommandCheckDefence` | `BattleActionCommandCheckDefence` | main |
| `wld::btl::BattleActionCommandDeclareACResult` | `BattleActionCommandDeclareACResult` | main |
| `wld::btl::BattleAttackDeclare` | `BattleAttackDeclare` | main |
| `wld::btl::BattleAttackDeclareAll` | `BattleAttackDeclareAll` | main |
| `wld::btl::BattleBreakSlot_CheckReaction` | `BattleBreakSlot_CheckReaction` | main |
| `wld::btl::BattleBreakSlot_DecBreakTurn` | `BattleBreakSlot_DecBreakTurn` | main |
| `wld::btl::BattleBreakSlot_End` | `BattleBreakSlot_End` | main |
| `wld::btl::BattleBreakSlot_Init` | `BattleBreakSlot_Init` | main |
| `wld::btl::BattleBreakSlot_Main` | `BattleBreakSlot_Main` | main |
| `wld::btl::BattleBreakSlot_PointInc` | `BattleBreakSlot_PointInc` | main |
| `wld::btl::BattleCalculateDamage` | `BattleCalculateDamage` | main |
| `wld::btl::BattleCheckCounter` | `BattleCheckCounter` | main |
| `wld::btl::BattleCheckDamage` | `BattleCheckDamage` | main |
| `wld::btl::BattleDamageDirect` | `BattleDamageDirect` | main |
| `wld::btl::BattleEnemyUseItemCheck` | `BattleEnemyUseItemCheck` | main |
| `wld::btl::BattlePreCheckDamage` | `BattlePreCheckDamage` | main |
| `wld::btl::BattleSetStatusDamage` | `BattleSetStatusDamage` | main |
| `wld::btl::BattleSetStatusDamageFromWeapon` | `BattleSetStatusDamageFromWeapon` | main |
| `wld::btl::BattleStatusChangeInfoSetAnnouce` | `BattleStatusChangeInfoSetAnnouce` | main |
| `wld::btl::BattleStatusChangeMsgAdjust` | `BattleStatusChangeMsgAdjust` | main |
| `wld::btl::BattleStatusChangeMsgMain` | `BattleStatusChangeMsgMain` | main |
| `wld::btl::BattleStatusChangeMsgSetAnnouce` | `BattleStatusChangeMsgSetAnnouce` | main |
| `wld::btl::BattleStatusEffectDelete` | `BattleStatusEffectDelete` | main |
| `wld::btl::BattleStatusEffectMain` | `BattleStatusEffectMain` | main |
| `wld::btl::BattleTransID` | `BattleTransID` | main |
| `wld::btl::BattleWork::afterReactionMain` | `BattleAfterReactionMain` | main |
| `wld::btl::BSE_FreezeDelete` | `BSE_FreezeDelete` | main |
| `wld::btl::BSE_TurnFirstProcessEffectMain` | `BSE_TurnFirstProcessEffectMain` | main |
| `wld::btl::BtlActRec_JudgeRuleKeep` | `BtlActRec_JudgeRuleKeep` | main |
| `wld::btl::BtlActRec_JudgeTurnRuleKeep` | `BtlActRec_JudgeTurnRuleKeep` | main |
| `wld::btl::CheckDamageCodeEmergencyRevival` | `_checkDamageCode_EmergencyRevival` | main |
| `wld::btl::CheckWeaponTypeAttack` | `_check_weapon_type_attack` | main |
| `wld::btl::CommandWork::checkPinchStatus` | `BtlUnit_CheckPinchStatus` | main |
| `wld::btl::CommandWork::checkWeaponTargetNum` | `_btlcmd_CheckWeaponTargetNum` | main |
| `wld::btl::CommandWork::commandInput` | `BattleCommandInput` | main |
| `wld::btl::CommandWork::makeActClassTable` | `_btlcmd_MakeActClassTable` | main |
| `wld::btl::CommandWork::makeMultiItemTable` | `_btlcmd_MakeMultiItemTable` | main |
| `wld::btl::CommandWork::makeOperationTable` | `_btlcmd_MakeOperationTable` | main |
| `wld::btl::CommandWork::makePartyTable` | `_btlcmd_MakePartyTable` | main |
| `wld::btl::CommandWork::makeSelectWeaponTable` | `_btlcmd_MakeSelectWeaponTable` | main |
| `wld::btl::CommandWork::phaseFirstProcess` | `btlseqPhaseFirstProcess` | main |
| `wld::btl::CommandWork::selectWeaponDecide` | `_btlcmd_SelectWeaponDecide` | main |
| `wld::btl::CommandWork::seqInit` | `seqInit` | main |
| `wld::btl::CommandWork::seqMain` | `seqMain` | main |
| `wld::btl::CommandWork::setAttackEvent` | `_btlcmd_SetAttackEvent` | main |
| `wld::btl::CommandWork::updateSelectWeaponTable` | `_btlcmd_UpdateSelectWeaponTable` | main |
| `wld::btl::CommandWork::waitAllActiveEvtEnd` | `BattleWaitAllActiveEvtEnd` | main |
| `wld::btl::DisableEnemyUnitDisp` | `_disable_enemy_unit_disp` | main |
| `wld::btl::DispMain` | `btlDispMain` | main |
| `wld::btl::GetFirstAttackUnit` | `BattleGetFirstAttackUnit` | main |
| `wld::btl::GetFirstAttackWeapon` | `_GetFirstAttackWeapon` | main |
| `wld::btl::GetPartyIcon` | `_battleGetPartyIcon` | main |
| `wld::btl::IntplSub` | `intpl_sub` | main |
| `wld::btl::sac::bakuGameAudienceSurprise` | `bakuGameAudienceSurprise` | main |
| `wld::btl::sac::bakuGameAudienceSurpriseReset` | `bakuGameAudienceSurpriseReset` | main |
| `wld::btl::sac::bakuGameEnemySurprise` | `bakuGameEnemySurprise` | main |
| `wld::btl::sac::bakuGameEnemySurpriseReset` | `bakuGameEnemySurpriseReset` | main |
| `wld::btl::sac::bakuGameMarioSurprise` | `bakuGameMarioSurprise` | main |
| `wld::btl::sac::bakuGameMarioSurpriseReset` | `bakuGameMarioSurpriseReset` | main |
| `wld::btl::sac::bakuGamePartyExist` | `bakuGamePartyExist` | main |
| `wld::btl::sac::MainGenki` | `main_genki` | main |
| `wld::btl::sac::MainMuki` | `main_muki` | main |
| `wld::btl::sac::MainStar` | `main_star` | main |
| `wld::btl::sac::MainSuki` | `main_suki` | main |
| `wld::btl::sac::ScissorControl` | `scissor_control` | main |
| `wld::btl::sac::ScissorCross` | `scissor_cross` | main |
| `wld::btl::sac::ScissorDamage` | `scissor_damage` | main |
| `wld::btl::sac::ScissorEnd` | `scissor_end` | main |
| `wld::btl::sac::ScissorInit` | `scissor_init` | main |
| `wld::btl::sac::ScissorIntersection` | `scissor_intersection` | main |
| `wld::btl::sac::ScissorOffscreen` | `scissor_offscreen` | main |
| `wld::btl::sac::ScissorTimerMain` | `scissor_timer_main` | main |
| `wld::btl::sac::ZubaStarBomb` | `zubastar_bomb` | main |
| `wld::btl::sac::ZubaStarEnd` | `zubastar_end` | main |
| `wld::btl::sac::ZubaStarInit` | `zubastar_init` | main |
| `wld::btl::sac::ZubaStarMain` | `zubastar_main` | main |
| `wld::btl::SplineGetValue` | `spline_getvalue` | main |
| `wld::btl::SplineMakeTable` | `spline_maketable` | main |
| `wld::btl::StageWork::nozzleWorkCheck` | `BattleStage_NozzleWorkCheck` | main |
| `wld::btl::TransPartyId` | `BattleTransPartyId` | main |
| `wld::btl::ui::UIRingCommand::getRingCenter` | `GetRingCenter` | main |
| `wld::btl::unit::boss::DownCeil` | `down_ceil` | muj |
| `wld::btl::unit::boss::Moamoa1On` | `moamoa1_on` | rsh |
| `wld::btl::unit::boss::Moamoa2On` | `moamoa2_on` | rsh |
| `wld::btl::unit::boss::MoamoaBomb` | `moamoa_bomb` | rsh |
| `wld::btl::unit::boss::MoamoaGuruguru` | `moamoa_guruguru` | rsh |
| `wld::btl::unit::boss::MoamoaOn` | `moamoa_on` | rsh |
| `wld::btl::unit::boss::MoamoaSetBodyScale` | `MOAMOA_SET_BODYSCALE` | rsh |
| `wld::btl::unit::boss::PeachHand1000DarkDrag1Evt` | `peach_hand1000_dark_drag_1_evt` | las |
| `wld::btl::unit::boss::QueenHandSmall1000hand1Evt` | `queen_hand_small_1000hand_1_evt` | las |
| `wld::btl::unit::boss::QueenHandSmall1000hand2Evt` | `queen_hand_small_1000hand_2_evt` | las |
| `wld::btl::unit::boss::QueenHandSmallDeadEvt` | `queen_hand_small_dead_evt` | las |
| `wld::btl::unit::boss::QueenHandSmallDrag1Evt` | `queen_hand_small_drag_1_evt` | las |
| `wld::btl::unit::boss::QueenHandSmallDrag2Evt` | `queen_hand_small_drag_2_evt` | las |
| `wld::btl::unit::boss::QueenHandSmallDrag3Evt` | `queen_hand_small_drag_3_evt` | las |
| `wld::btl::unit::boss::QueenHandSmallEntryEvt` | `queen_hand_small_entry_evt` | las |
| `wld::btl::unit::boss::QueenHpDrain1Evt` | `queen_hp_drain_1_evt` | las |
| `wld::btl::unit::boss::QueenHpDrain2Evt` | `queen_hp_drain_2_evt` | las |
| `wld::btl::unit::boss::QueenHpDrain3Evt` | `queen_hp_drain_3_evt` | las |
| `wld::btl::unit::boss::QueenHpDrain5Evt` | `queen_hp_drain_5_evt` | las |
| `wld::btl::unit::boss::QueenKankyakuDeleteEvt` | `queen_kankyaku_delete_evt` | las |
| `wld::btl::unit::boss::UpCeil` | `up_ceil` | muj |
| `wld::btl::unit::boss::ZakogunAttack2` | `zakogun_attack2` | muj |
| `wld::btl::unit::boss::ZakogunAttack2Yusuri` | `zakogun_attack2_yusuri` | muj |
| `wld::btl::unit::boss::ZakogunAttack32` | `zakogun_attack3_2` | muj |
| `wld::btl::unit::boss::ZakogunDamagePoseCancel` | `zakogun_damage_pose_cancel` | muj |
| `wld::btl::unit::boss::ZakogunEscape1` | `zakogun_escape1` | muj |
| `wld::btl::unit::boss::ZakogunEscape2` | `zakogun_escape2` | muj |
| `wld::btl::unit::boss::ZakogunExtInit` | `zakogun_ext_init` | muj |
| `wld::btl::unit::boss::ZakogunExtInit1` | `zakogun_ext_init1` | muj |
| `wld::btl::unit::boss::ZakogunExtInit2` | `zakogun_ext_init2` | muj |
| `wld::btl::unit::boss::ZakogunExtInit3` | `zakogun_ext_init3` | muj |
| `wld::btl::unit::boss::ZakogunExtMain` | `zakogun_ext_main` | muj |
| `wld::btl::unit::boss::ZakogunExtMain2` | `zakogun_ext_main2` | muj |
| `wld::btl::unit::boss::ZakogunExtMain3` | `zakogun_ext_main3` | muj |
| `wld::btl::unit::boss::ZakogunStartSukima` | `zakogun_start_sukima` | muj |
| `wld::btl::unit::BTLUNIT::checkPinchStatus` | `BtlUnit_CheckPinchStatus` | main |
| `wld::btl::unit::BTLUNIT::getData` | `BtlUnit_GetData` | main |
| `wld::btl::unit::BTLUNIT::getHitPos` | `BtlUnit_GetHitPos` | main |
| `wld::btl::unit::BTLUNIT::getStatus` | `BtlUnit_GetStatus` | main |
| `wld::btl::unit::BTLUNIT::getWeaponCost` | `BtlUnit_GetWeaponCost` | main |
| `wld::btl::unit::BTLUNIT::hpGaugeMain` | `BtlUnit_HpGaugeMain` | main |
| `wld::btl::unit::BTLUNIT::reviseHpFp` | `BtlUnit_ReviseHpFp` | main |
| `wld::btl::unit::BTLUNIT::setParamFromPouch` | `BtlUnit_SetParamFromPouch` | main |
| `wld::btl::unit::BTLUNIT::setParamToPouch` | `BtlUnit_SetParamToPouch` | main |
| `wld::btl::unit::DispEntAnime` | `btlDispEntAnime` | main |
| `wld::btl::unit::enemy::BarriernSatelliteToInit` | `barriernSatelliteTo_Init` | aji |
| `wld::btl::unit::enemy::BarriernSatelliteToMain` | `barriernSatelliteTo_Main` | aji |
| `wld::btl::unit::enemy::ChorogunDiveTarget` | `chorogun_dive_target` | hei |
| `wld::btl::unit::enemy::ChorogunEscape` | `chorogun_escape` | hei |
| `wld::btl::unit::enemy::ChorogunExtInit` | `chorogun_ext_init` | hei |
| `wld::btl::unit::enemy::ChorogunExtMain` | `chorogun_ext_main` | hei |
| `wld::btl::unit::enemy::TeresaExtInit` | `teresa_ext_init` | jin |
| `wld::btl::unit::enemy::TeresaExtMain` | `teresa_ext_main` | jin |
| `wld::btl::unit::enemy::TeresaWaitBreath` | `teresa_wait_breath` | jin |
| `wld::btl::unit::enemy::TeresaWaitBreath2` | `teresa_wait_breath2` | jin |
| `wld::btl::unit::GetStatusPoseType` | `_GetStatusPoseType` | main |
| `wld::btl::unit::PartsBlurControl` | `_partsBlurControl` | main |
| `wld::btl::unit::party::ShotMove` | `_shot_move` | main |
| `wld::btl::unit::party::YoshiYoroyoroJumpCalcParam` | `btl_yoshi_yoroyoro_jump_calc_param` | main |
| `wld::btl::unit::party::YoshiYoroyoroJumpMove` | `btl_yoshi_yoroyoro_jump_move` | main |
| `wld::btl::unit::UNITPARTS::getPosition` | `BtlUnit_GetPartsWorldPos` | main |

**Cameras (`wld::cam`)**

| Here | GameCube name | REL |
| --- | --- | --- |
| `wld::cam::calcCamRoad` | `calcCamRoad` | main |
| `wld::cam::collisionTri_simple` | `collisionTri_simple` | main |
| `wld::cam::RoadData::collisionCurve` | `collisionCurve` | main |

**Field (`wld::fld`)**

| Here | GameCube name | REL |
| --- | --- | --- |
| `wld::fld::data::GetItemName` | `get_item_name` | gor |

## Invented names

These names are ours. Nothing in the game shows the original name.

Each area has up to three parts:

- **Names with something to go by:** a string, a native, a data name or the GameCube game suggested the name. The table says what.
- **Variables:** what each global holds.
- **Names that say what the function does:** nothing else supports them. The comment at the definition or declaration describes the function.

A virtual method is listed once, at the class that introduces it. The overrides have the same name.

### Global namespace, scripts and maps

Classes with functions here that have no type name in the game: `CFaceHitQuery`, `CollisionMap`, `CollisionMap::ObjTree`, `inn::InnInfo`, `mem::Manager`, `shop::GoodsInfo`, `shop::ObjInfo`, `shop::TradeGoodsInfo`.

| Names | Why |
| --- | --- |
| `(anonymous namespace)::lightSetting` | The type name of its lambda |
| `(anonymous namespace)`: `_StopWaitPlayer`, `_WeakStopWaitPlayer` | Named after `_StopPlayer` (its std::function symbols) for the natives that call them (StopWait*, WeakStopWait*) |
| `angleABf` | The GameCube game's name (`system.c`): the same angle, with the same table of 91 corrections |
| `ChangeAnimeCore`, `ChangeAnimeForceCore`, `ChangeAnimeXFadeCore`, `ChaseLoopCore`, `DbgEntryTestCore`, `EntryAccessCore`, `EntryAreaInCore`, `EntryAreaOutCore`, `EntryCallMenuCore`, `EntryCallPartyCore`, `EntryCrossCenterXCore`, `EntryHitBodyCore`, `EntryHitCore`, `EntryMapHitCore`, `EntryMapReleaseCore`, `EntryNpcOtherTalkCore`, `EntryPlayerCrushedCore`, `EntryPlayerPressedCore`, `EntryPushMsecCore`, `EntryReleaseCore`, `EntryVariableIsTrueCore`, `EntryVariableIsTrueGetterCore`, `EntryVariableIsTrueVariableCore`, `LookCore`, `PrintInsertCore`, `SpinLandCore`, `TrailCore`, `WalkCore`, `WalkDistanceCore`, `WalkDistanceMSecCore`, `WalkMSecCore` | The body that several script functions share; named after those functions |
| `CheckAllergyIcon`, `CheckBiribiriIcon`, `CheckGuruguruIcon`, `CheckMajinaiDefenseUpIcon`, `CheckMajinaiPowerUpIcon`, `CheckNoHammerIcon`, `CheckNoJumpIcon`, `CheckNoWazaIcon`, `CheckRegenerationIcon`, `CheckStatusIcon` | The checks in the table of status icons, one for each status |
| `CompareFieldDataId`, `GetParameter` | After the script parameter names of the natives that read them and the data symbols (s_data, s_sorted_id_list) |
| `Construct`, `ConstructChrHandle`, `ConstructChrHandleFromGmap`, `ConstructChrHandleFromItem`, `ConstructChrHandleFromMobj`, `ConstructChrHandleFromNpc`, `ConstructChrHandleFromParty`, `ConstructChrHandleFromPlayer`, `ConstructContextHandle`, `ConstructCopy`, `ConstructDictionaryStrS32`, `ConstructDictionaryStrS32Iterator`, `ConstructDictionaryStrU64`, `ConstructDictionaryStrU64Iterator`, `ConstructDisposData`, `ConstructEasingParam`, `ConstructEasingParamCurve`, `ConstructEasingParamExt`, `ConstructEasingParamTimeRate`, `ConstructEasingParamTimeRateExt`, `ConstructEasingParamValues`, `ConstructEffectHandle`, `ConstructGmapHandle`, `ConstructGmapHandleFromChr`, `ConstructGswEvent`, `ConstructHitCapsuleShape`, `ConstructHitCapsuleShapeCapsule`, `ConstructHitCapsuleShapeSphere`, `ConstructItemHandle`, `ConstructItemHandleFromChr`, `ConstructItemHandleIterator`, `ConstructMessageHandle`, `ConstructMobjHandle`, `ConstructMobjHandleFromChr`, `ConstructMobjHandleIterator`, `ConstructModelHandle`, `ConstructMtx43`, `ConstructMtx43FromArray`, `ConstructMtx43FromAxes`, `ConstructMtx43FromElements`, `ConstructMtx44`, `ConstructMtx44FromArray`, `ConstructMtx44FromAxes`, `ConstructMtx44FromElements`, `ConstructNamed`, `ConstructNpcHandle`, `ConstructNpcHandleFromChr`, `ConstructNpcHandleIterator`, `ConstructObjHandle`, `ConstructPartyHandle`, `ConstructPartyHandleFromChr`, `ConstructPartyHandleIterator`, `ConstructPlayerHandle`, `ConstructPlayerHandleFromChr`, `ConstructPointLight`, `ConstructQuat`, `ConstructQuatFromArray`, `ConstructQuatFromXYZW`, `ConstructRoundedNonuniformSpline`, `ConstructScriptHandle`, `ConstructSlotHandle`, `ConstructSpotLight`, `ConstructUIHandle`, `ConstructVariable`, `ConstructVariableAny`, `ConstructVariableBool`, `ConstructVariableCopy`, `ConstructVariableF32`, `ConstructVariableRef`, `ConstructVariableS16`, `ConstructVariableS32`, `ConstructVariableS8`, `ConstructVariableString`, `ConstructVariableU16`, `ConstructVariableU32`, `ConstructVariableU8`, `ConstructVec2`, `ConstructVec2EasingParam`, `ConstructVec2EasingParamCurve`, `ConstructVec2EasingParamExt`, `ConstructVec2EasingParamTimeRate`, `ConstructVec2EasingParamTimeRateExt`, `ConstructVec2EasingParamValues`, `ConstructVec2FromArray`, `ConstructVec2FromVec3`, `ConstructVec2FromXY`, `ConstructVec3`, `ConstructVec3EasingParam`, `ConstructVec3EasingParamCurve`, `ConstructVec3EasingParamExt`, `ConstructVec3EasingParamTimeRate`, `ConstructVec3EasingParamTimeRateExt`, `ConstructVec3EasingParamValues`, `ConstructVec3FromArray`, `ConstructVec3FromVec2`, `ConstructVec3FromXYZ`, `ConstructVec4`, `ConstructVec4FromArray`, `ConstructVec4FromXYZW`, `ConstructVoiceHandle`, `ConstructWithValue`, `CopyConstructChrHandle`, `CopyConstructEffectHandle`, `CopyConstructGmapHandle`, `CopyConstructItemHandle`, `CopyConstructMobjHandle`, `CopyConstructModelHandle`, `CopyConstructNpcHandle`, `CopyConstructPartyHandle`, `CopyConstructPlayerHandle`, `CopyConstructPointLight`, `CopyConstructSpotLight`, `CopyConstructUIHandle`, `Destruct`, `DestructChrHandle`, `DestructContextHandle`, `DestructDictionaryStrS32`, `DestructDictionaryStrS32Iterator`, `DestructDictionaryStrU64`, `DestructDictionaryStrU64Iterator`, `DestructDisposData`, `DestructEasingParam`, `DestructEffectHandle`, `DestructGmapHandle`, `DestructGswEvent`, `DestructHitCapsuleShape`, `DestructItemHandle`, `DestructItemHandleIterator`, `DestructMessageHandle`, `DestructMobjHandle`, `DestructMobjHandleIterator`, `DestructModelHandle`, `DestructMtx43`, `DestructMtx44`, `DestructNpcHandle`, `DestructNpcHandleIterator`, `DestructObjHandle`, `DestructPartyHandle`, `DestructPartyHandleIterator`, `DestructPlayerHandle`, `DestructPointLight`, `DestructQuat`, `DestructRoundedNonuniformSpline`, `DestructScriptHandle`, `DestructSpotLight`, `DestructUIHandle`, `DestructVariable`, `DestructVec2`, `DestructVec2EasingParam`, `DestructVec3`, `DestructVec3EasingParam`, `DestructVec4`, `HandleConstruct`, `HandleCopyConstruct`, `HandleDestruct` | Script constructors, copy constructors and destructors. They are registered without a name, so they are called after the script type and the arguments they take |
| `CreateGoodsInfo`, `CreateInnInfo`, `CreateInnInfoWith`, `CreateObjInfo`, `CreateShopperInfo`, `CreateTradeGoodsInfo` | Script factories: they allocate the object of the script type in the name |
| `g_ACHelpDisp` (0x71025c1848) | After the natives `HelpDispOn`/`HelpDispOff` |
| `g_BreakSlotBingoIn` (0x7100ee0b80) | After the btl::ui natives Show/HideAudienceWindow, the flash natives (their animation names), BreakSlotBingOut, Start/EndEnemyHP and IsBingoIn |
| `g_BreakSlotBreakTurn` (0x7100ee0980), `g_DispScale` (0x7100ece6c8) | After OnBreakSlotFlag/CheckBreakSlotFlag, BreakSlotGetBreakTurn, and the scale the damage natives apply to positions |
| `g_BtlPads` (0x7102557c50) | After the btl script constants `BTLPAD_*` (the key bits the record holds) and the natives `PadCHeckTrigger` (reads +0x48 of pad `id`, stride 0x7d4) and `PadCHeckNow` (reads +0x408) |
| `g_CollectedManager` (0x7102579ac8) | Named after the `dbg::mobj` native `Collected` |
| `g_EntryMgr` (0x710260b950), `g_Moamoa` | Named after the entrymgr, MoamoaGetStampPos and bom_disp natives |
| `g_FanWork`, `g_EntryFlag`, `g_TouchVib` | From the GameCube game's tou_02 (ext_fan_init, ext_fan_main, FanWork) |
| `g_Icon3dFile` | After the GameCube WinMgrDesc/WinMgrEntry and coinwin_se_wait; g_Icon3dFile holds the icons IconGetIndex looks up with "_3d" |
| `g_NameBuffer` (0x710255ab28) | Named after the nannpc natives that read or set them (`GetMaxNum`, `SetPos`, `SetScale*`, `SetRot*`, `SetBasePos*`, `SetSize`, `SetWork`, `SetDir`, `SetPaperReqRy`, `NFlagOn`, `PpFlagOn`, `WorkFlagOn`, `SetShadowPos`, `FixPeraDir`) |
| `g_PuniScriptWork` (0x7102611f40), `g_PuniDispInfoFreeze` (0x7102616540) | Named after Init (which clears them), the Kururin natives (which test the floor), FadeOn/FadeOff and SetDispInfoUpdate |
| `g_PuniMotionFrames` | After the GameCube game's PunidrvPose and animNames and the SE labels puniSound plays |
| `g_QueenHandEntries` | After the GameCube game's hand_init, hand_main (the hooks shadow_queen_1000 passes to nannpc::SetupWithCount), queen_hp_drain_2_evt (the native that calls it with its context counter) and HandElem, HandAnim, HandWork, hand_data |
| `g_Runners` (0x7102608770) | Named after the natives `setFanName` and `setRunner`, which store their arguments there |
| `g_Senkaron` (0x7102609a58) | Named after the senkaron natives that set and read them |
| `g_Seqs`, `g_EndProcNum`, `g_HaritukiNum`, `g_HuttobiNum`, `g_EventFlag`, `g_RotCenter`, `jin_07::g_OutBoxNum`, `tou_02::g_EndCount` | Named after the natives that return them (GetSeq, GetEndProcNum, GetRotCenter, evt_end_count ...) |
| `g_TogePos` | Named after the natives that set them (`Print*Callback`, `TogeSetPos`, `SetVoice`, `SettingSelectCloseSE`) |
| `g_Voice`, `g_SelectCloseSE`, `g_MessageIndices` | Named after the natives that set them (Print*Callback, TogeSetPos, SetVoice, SettingSelectCloseSE) |
| `g_WeaponTargetWork` (0x7102559ba0) | After the GameCube game's `weapon_targets_work` and the btl::unit detect natives that read it (`GetDetectId`, `GetDetectNext`, `SetSelectDetectTblNo`) |
| `g_Wld` (0x7102525038) | The start-up names the world's process `"g_Wld->main"`; RTTI names wld::Manager (std::bind of its members) and wld::GfxObj |
| `gon_03`: `initSenkaron`, `updateSenkaron`; `las_05`: `initSenkaron`, `updateSenkaron` | They set up and run the crowd of Dull Bones; the script functions around them are called `senkaronAttackStart`, `senkaronToEscape` and so on |
| `gor_Irai`: `GetProgressHintLevel`, `PrepareHintLevel`, `StartIrai`; `gor_Irai::g_Wrk00`, `g_Wrk11`, `g_Wrk12` | Named after the natives get_irai_wrk00/11/12, irai_start_func, prepare_hint_level and get_progress_hint_level that call them |
| `inn::InnInfo::AddRef`; `inn::g_Inn` (0x71025b2758) | Named after the script registration of InnInfo (its factory parameters and properties) and the Get* natives |
| `inn::InnInfo::Release`; `shop::GoodsInfo`: `AddRef`, `Release`; `shop::ObjInfo`: `AddRef`, `Release`; `shop::ShopperInfo`: `AddRef`, `Release`; `shop::TradeGoodsInfo`: `AddRef`, `Release` | The reference counting functions; AngelScript gives them these names |
| `ItemLctMain`, `ShopMain` | After the sys::proc processes UIStart/UIStartLayout create with them ("ShopMain", "ItemLctMain") |
| `johoya::GetFlag`; `johoya::(anonymous namespace)::MakeEntries` | After the GameCube game's evt_johoya.c (InformantInfo, InformantWork) |
| `mri::g_SwitchWork` | Named after `setPuniWeight`, `getSwitch` and what `moveSwitch` does with them |
| `g_IsMri01`, `g_IsMri03`, `g_IsMri05`, `g_IsMri06`, `g_IsMri08`, `g_IsMri11`, `g_IsMri12`, `g_IsMri14`, `g_IsMri16`, `g_IsMri17` | After the map whose name each is set for |
| `g_IsSystemStopped`, `g_IsNotMapChange`, `g_IsCinemaOut`, `g_IsTimeBombStop` | After the state the puni mode update stores in each |
| `mri::ReleasePuniSystem`; `g_PuniMotions`, `g_TogeMotions`, `g_PuniMaze06` | After the crowd models of the puni system, the motions of the puni and togedaruma models and the mazes SetMaze gives the maps |
| `mri`: `CreatePunis`, `GetLswData`, `InitPuniSystem`, `MakePuniTexBuf`, `SetLswData`, `UpdatePuniSystem` | Named after the natives that call them (MemInit, Main, Init, GetLSWIndex, SetLSWIndex, MakeTexBuf) |
| `mri`: `puniBubbleNpcEnd`, `puniModeBubble`, `puniModeBubbleBreak`, `puniModeBubbleDrift`, `puniModeBubbleFall`, `puniModeBubbleFloat`, `puniModeBubbleNpc` | After the GameCube puniMode* names, from the SE_EVT_mri_Bubble_* sounds and the Balloon_Break effect they play |
| `muj_00::g_ActionMode`, `g_Dai3Anime`, `g_Dai3AnimeOverride`, `g_SuifuAnimeOverride`, `g_AvoidCamera` | Named after the nannpc and tobikakaru natives that set them |
| `qqsortPointers` | The GameCube release's qqsort (system.c); `qqsort` sorts pointers to the elements with `qqsortPointers` and then moves the elements, and the pause menu's sorts inline it |
| `s_ItemSelectCreateItems` (0x71025b1aa0) | The items of the native `ItemSelect_Create`, in an array apart from `ItemSelect`'s (`s_ItemSelectItems`, 0x71025b19a0) |
| `s_Dai3FallAnime` (0x7100f000da), `s_SuifuGladAnime` (0x7100f000f0) | Named after the natives that install them (`nannpc_change_anime_dai3_fall`, `nannpc_change_anime_suifu_glad`) as the crowd's motion override |
| `s_SaveEffectOption` (0x71025796b0) | `StateExitField::update` appends live exit fibers to `sys::fiber::g_Manager->m_Fibers` and copies `m_ExitLink.m_Option` into `s_SaveEffectOption` for the exit fiber lambda (`__func::operator`) |
| `s_TogeFlags`, `s_VoicePan`, `s_SelectCursorDisable`, `s_SelectCursorDefault`, `s_SelectCancelPlusMinus`, `s_Index`, `s_SelectCoin0`, `s_SelectMonte0` | Named after the natives that set them |
| `s_Unused`, `s_Thread` | `s_Unused` is a `std::string` the static initialiser constructs and nothing reads; `s_Thread` is a thread holder E_StaffCredit's `exec` uses |
| `SetupDataCounts` | They read the tables of the world's data modules and count their entries (the symbols `wld::fld::data::s_*` and `k*Num`) |
| `shop::DispUnitPrice` | After the layout names they use (`Unit_Price`, `Lct_Info_Shop_01`/`02`/`03`) and the natives UIHide/ShowPrice and UIUpdate that call them |
| `shop`: `UpdateShopInfo1`, `UpdateShopInfo2`, `UpdateShopInfo3` | The shop's three information panels, `Lct_Info_Shop_01` to `Lct_Info_Shop_03` |

**Variables**

| Name | Address | What it holds |
| --- | --- | --- |
| `las_05::s_HitSounded` |  | Whether the first hammer hit of the frame has sounded |
| `s_OffsetPosX` |  | Where the button sits relative to the player (UITIMINGA_OFFSET_POS_X, _Y of the battle data) |
| `s_RowWeight` |  | How much an empty seat of each row and of each column weighs when a newcomer picks one: the front rows and the middle columns first |
| `s_Touched` |  | Two lists enter empties |
| `s_YoshiColorFiles` |  | Yoshi's model files by his colour (pouch PartyInfo::color): the body, the back and the dots |
| `s_YureCount` |  | Frames the camera has shaken so far |

Other variables, named for what the code does with them: `badgeshop::s_BalloonOffset`, `badgeshop::s_BalloonSize`, `data::g_NozzleDataRes`, `g_ACTable`, `g_ACTextSerial`, `g_ActionParam` (0x7100ed3ad0), `g_AIPattern`, `g_AIPatterns`, `g_AIShare`, `g_AudienceDataRes`, `g_AudienceKindParams` (0x7100ece6d0), `g_BattleDataTable` (0x7102573ca0), `g_BattleIconFile`, `g_BodyAttackCount` (0x710260ae88), `g_Bom` (0x710260c160), `g_BreakSlotScript`, `g_CaptionPlaces` (0x7100ef3500), `g_CollisionScene`, `g_CounterEntries` (0x7102604888), `g_CounterSEWait`, `g_CounterWork`, `g_Course`, `g_Data` (0x7102607e70), `g_DefenceAttrTable`, `g_DefenceTable`, `g_DisposArea`, `g_DisposCommonRes`, `g_DisposRes`, `g_DropDataRes`, `g_EntryUnitTable` (0x7102573c20), `g_ExPartyNames`, `g_FanPow`, `g_Fans`, `g_FollowRate`, `g_HammerBadges` (0x7100edd2f8), `g_HammerFaces`, `g_HammerHitCnt`, `g_HammerSePlayed`, `g_HammerSweep`, `g_HammerSweepReady`, `g_HandleCounts`, `g_HandleSlots`, `g_Heap`, `g_HintContext`, `g_HintTips` (0x7100f005a8), `g_IntoBasePoint`, `g_IsBootStarted` (0x7102545658), `g_ItemDataTable`, `g_JumpBadges` (0x7100edd2b8), `g_Karons`, `g_LeaveDistance` (0x710260ae90), `g_LinkId` (0x71025a0920), `g_MarioWeaponHammer`, `g_MarioWeaponJump`, `g_MassWork` (0x710255ab40), `g_MaterialNames` (0x7100ecce98), `g_MenuOpenRequest`, `g_MoamoaRootBone` (0x7100ecc1a8), `g_MonosiriPlaces` (0x7100ee0778), `g_MoveWork` (0x7100ee5180), `g_Moving`, `g_ParamDataRes`, `g_PoseTable`, `g_PoseTableDataRes`, `g_Prices` (0x7100f031d8), `g_PuniFrame`, `g_PuniMaze`, `g_PuniRetraceCount`, `g_RaceActors`, `g_Ranking` (0x710260a360), `g_ResourceDataRes`, `g_RoadBlendWeights`, `g_RoadProbeRadius`, `g_RoadStepLimits`, `g_RunnerSe`, `g_SceneEntries` (0x710251cac8), `g_SceneEntryCount` (0x710251cac0), `g_SceneNodes` (0x7102520578), `g_ScriptAllocator` (0x710254cb90), `g_ScriptHeap`, `g_ScriptNodes`, `g_ShineFlags`, `g_ShipGrids`, `g_ShopPointItems` (0x71025ae0c0), `g_ShopWork` (0x71025adf48), `g_Soldiers` (0x710260fd30), `g_StarpieceFlags`, `g_StatusWork` (0x7102604760), `g_SystemFlags`, `g_SystemFlagsIgnored`, `g_TaskManager`, `g_TobiWork` (0x710260b910), `g_TouchCount` (0x7102608788), `g_UnitFixDataTable`, `g_UnitItemListTable`, `g_UnitPartsFixDataTable` (0x7102573c00), `g_UsedSlots`, `g_VibrationGroup`, `g_Weapon2kaiItem`, `g_Weapon3kaiItem` (0x7100ecc258), `g_WeaponACTable`, `g_WeaponNormalCharge`, `g_WeaponSuperCharge`, `g_WinModel` (0x710255c5a0), `g_WinPartyEntries` (0x7100ed0bd8), `g_WinWork`, `g_WorkBlocks`, `g_WorkerPool` (0x710251c818), `gor_00::s_GundanEntries` (0x7100edb1c0), `gor_00::s_SuifuEntries` (0x7100edb508), `gor_Irai::g_Work` (0x710255aaf0), `gor_Irai::s_IraiClients`, `gor_Irai::s_IraiContents`, `gor_Irai::s_IraiTitles`, `jin_00::g_MoveTime`, `jin_00::s_AdhereVoice`, `jin_07::s_OkureCenter`, `jin_07::s_OkureGoal`, `jin_07::s_OkureStart`, `las_05::s_GroupEnds`, `maplink::g_Instance` (0x7102579b00), `mri::g_Punis`, `mri::g_PuniSystem`, `mri::s_AreaA`, `mri::s_AreaB`, `mri::s_Position1`, `mri::s_Position9`, `mri::s_Route`, `muj_20::g_BodyAttackHits`, `muj_20::g_Random`, `nn::atk::detail::g_IsCaptureEnabled`, `s_ActionTypeNames`, `s_BasePos`, `s_ColumnWeight`, `s_CoverFixData`, `s_DamageElement`, `s_Empty`, `s_Entry`, `s_Fighters`, `s_FightersLater`, `s_FloorFixData`, `s_Format`, `s_FormatArgs` (0x710251e328), `s_FormatSpec`, `s_IndexPos`, `s_KindAnimes`, `s_KindInfos`, `s_Kinds` (0x7100f02290), `s_Menu`, `s_NozzleFixData`, `s_OffsetPosY`, `s_Params`, `s_PlaneAtanFactor`, `s_PushSe` (0x7102610700), `s_PushTime` (0x7102610998), `s_Registrar`, `s_RowSeats`, `s_Rules` (0x7100efcfd8), `s_SpeakerFixData`, `s_SpotlightFixData`, `s_StageDataNames`, `s_TheaterSpeakerFixData`, `s_TobiAttackAnimes` (0x7100efecd0), `s_TobiDamageAnimes` (0x7100efed58), `s_TobiLandAnimes` (0x7100efedb8), `s_TobiLeapAnimes` (0x7100efedd0), `s_TouchedPrev`, `s_YoshiModels`, `shop::g_ShopMapName` (0x71025ae0b0), `yuu_03::g_Race` (0x7102608720), `yuu_03::g_RaceFinished` (0x7102608721), `yuu_03::g_RacePlaying` (0x7102608720), `yuu_03::g_RunnerData` (0x7102608740), `yuu_03::s_RaceEntries` (0x7100efb9d0).

**Names that say what the function does**

| Scope | Functions |
| --- | --- |
| (global) | `AddNodeArray`, `CalcTriangleNormal`, `CheckRecoverPos`, `CheckSegmentFiltered`, `CreateItemHandleList`, `CreateMobjHandleList`, `CreateNpcHandleList`, `CreatePartyHandleList`, `EntryAreaHit`, `EntryDispos`, `EntryPlayerAreaHit`, `EntryVariableIsTrueConst`, `EntryVariableIsTrueConstArg`, `FindHouseDoorData`, `FindLocator`, `FindShapesAt`, `FindTreeLeaf`, `FlattenPath`, `FollowLeader`, `FormatArgs`, `GetBonePos`, `GetGmapHandle`, `GetItemHandle`, `GetItemJingle`, `GetLottery`, `GetMobjHandle`, `GetNpcHandle`, `GetPartyHandle`, `GetPlayerHandle`, `HasVoidFunction`, `HitCapsuleTriangle`, `HitSegmentFaceList`, `HitSegmentFaces`, `HitSegmentMeshes`, `HitSphereTriangle`, `InitPuniSub`, `IntersectRayAABB`, `IntersectSegmentTriangle`, `IntersectSegmentTriangleTwoSided`, `IntplValue`, `IsActionName`, `IsInCollisionGroup`, `IsNotFloorFace`, `IsNotWallFace`, `IsUpwardFace`, `ListWinDisp`, `ListWinMain`, `MainLoop`, `MoamoaJumpSet`, `MoveOnCollision`, `MovePosByEasing`, `MovePosByEasingList`, `MovePosBySpline`, `MovePosByType`, `NameWinDisp`, `OpenNotification`, `PointWinDisp`, `PrintStart`, `PrintWait`, `PutBool`, `PutString`, `qqsort`, `SafeNormalize`, `ScriptPrintf`, `ScriptSprintf`, `SetChrVoice`, `SetDirToVec`, `SetLocatorVisible`, `SetMaskFromGfxFilterAllDispos`, `SetScriptFunc`, `SetupCase`, `SetupShopPointWindow`, `SetupTaru`, `SetupUzu`, `ShowSoftwareKeyboard`, `StatusMissEffectSet`, `suifu_update`, `TestAABBPlane`, `TestAABBTriangle`, `TurnInLine`, `UIEndLayout`, `UIStartLayout`, `updateSuifuWaitNpc`, `WaitMessage`, `WaitNotification`, `WalkRoute`, `WinJump` |
| `(anonymous namespace)` | `_StopPlayer`, `CheckName`, `name_disp_all`, `SetPriceText` |
| `(anonymous namespace)::SortOrderCameraBind` | `apply` |
| `CFaceHitQuery` | `HitCapsule` |
| `CollisionMap` | `addMesh`, `createYLimit`, `removeMesh`, `setTree` |
| `CollisionMap::ObjTree` | `entry` |
| `VerticalJumpParam` | `set` |
| `badgeshop` | `AddCount`, `CompareRank`, `GetBottakuruKinds`, `Init`, `UpdateBottakuruTable`, `UpdateSpecialTable` |
| `bom_01` | `Hop`, `JumpTo`, `prepareCrowd`, `prepareStayCrowd`, `updateCrowd` |
| `eki_00` | `initMoamoa`, `PlayFlyOffSe`, `StartJump`, `updateMoamoa` |
| `gor_00` | `updateGundanGatherNpc`, `updateGundanNpc`, `updateSuifuAwayNpc` |
| `gor_Irai` | `GetHintMsg`, `GetIraiClient` |
| `hei_10` | `prepareChorobons`, `updateChorobons` |
| `jin_00` | `initTeresa`, `updateTeresa` |
| `jin_07` | `initTeresa`, `updateTeresa` |
| `kpa::SortOrderCameraBind` | `apply` |
| `las_05` | `PlayFlyOffSe` |
| `mem::Manager` | `Alloc`, `Finalize`, `Initialize` |
| `mri` | `CountMapLinks`, `DispPuniNum`, `DrawPuniCallback`, `ExtDispOff`, `ExtDispOn`, `GetCloudWindRate`, `InitPuniCallback`, `InitPuniMemory`, `IsInCrossArea`, `MakeLswName`, `MovePuniDefault`, `puniCheckJoin`, `puniHagureFollows`, `puniMapCheck`, `puniModeDamagePose`, `puniModeHighJump`, `puniModeHop`, `puniModeJump`, `puniReturnHamari`, `puniShiftOrderAfter`, `ResetPuni`, `StartPuniMode`, `UpdatePuniCallback` |
| `muj_00` | `CollectShipCells`, `GetCrowdPos`, `GetJumpPos`, `PlaceCrowd`, `suifu_lag_update` |
| `muj_10` | `updateElmosAlpha`, `updateSteppingBack` |
| `muj_20` | `updateNpc` |
| `rsh_00` | `initMoamoa`, `updateMoamoa` |
| `rsh_05` | `PlayFlyOffSe`, `prepareCrowd`, `updateCrowd` |
| `rsh_06` | `PlayFlyOffSe`, `prepareCrowd`, `updateCrowd` |
| `shop` | `SetPriceText` |
| `sunlight::SunlightObj` | `apply` |
| `tou_main` | `GetArenaPhase`, `GetListFighterName`, `GetListFighterNo`, `GetListFighterSelectMsg`, `GetPlayerRank`, `UpdateRanking` |
| `uranaisi` | `GetStarpieceReadLabel`, `GetSupercoinReadLabel`, `MakeStarpieceTable`, `MakeSupercoinTable` |
| `usu_00` | `prepareCrowd`, `updateCrowd` |
| `void gfx::Manager::delayDelete(gfx::Camera*)::DelayT` | `delayDelete` |
| `void gfx::Manager::delayDelete(gfx::CharaEnvObj*)::DelayT` | `delayDelete` |
| `void gfx::Manager::delayDelete(gfx::DarknessFilter*)::DelayT` | `delayDelete` |
| `void gfx::Manager::delayDelete(gfx::DepthShadowObj*)::DelayT` | `delayDelete` |
| `void gfx::Manager::delayDelete(gfx::EffectDrawObj*)::DelayT` | `delayDelete` |
| `void gfx::Manager::delayDelete(gfx::EffectDrawObjFakeShadow*)::DelayT` | `delayDelete` |
| `void gfx::Manager::delayDelete(gfx::Env2dObj*)::DelayT` | `delayDelete` |
| `void gfx::Manager::delayDelete(gfx::EnvObj*)::DelayT` | `delayDelete` |
| `void gfx::Manager::delayDelete(gfx::GIVolumes*)::DelayT` | `delayDelete` |
| `void gfx::Manager::delayDelete(gfx::MemoryPoolSet*)::DelayT` | `delayDelete` |
| `void gfx::Manager::delayDelete(gfx::ModelObj*)::DelayT` | `delayDelete` |
| `void gfx::Manager::delayDelete(gfx::OmniShadow*)::DelayT` | `delayDelete` |
| `void gfx::Manager::delayDelete(gfx::PeraObjShadow*)::DelayT` | `delayDelete` |
| `void gfx::Manager::delayDelete(gfx::PlanarShadowReceiver*)::DelayT` | `delayDelete` |
| `void gfx::Manager::delayDelete(gfx::SceneObj*)::DelayT` | `delayDelete` |
| `void gfx::Manager::delayDelete(gfx::ScreenSpaceObj*)::DelayT` | `delayDelete` |
| `void gfx::Manager::delayDelete(gfx::ShadingCombineAlbedoScene*)::DelayT` | `delayDelete` |
| `void gfx::Manager::delayDelete(gfx::TileBasedObj*)::DelayT` | `delayDelete` |
| `yuu_03` | `initRace`, `playRunnerSe`, `resetRace`, `setupRunner`, `updateRace` |

### AngelScript binding (`as`)

Classes with functions here that have no type name in the game: `as::Executer`.

| Names | Why |
| --- | --- |
| `as::Executer::run` | The thread's name is "AS_Executer" |
| `as::g_HandleSerial` (0x71025451b8) | The counter as::HandlePtr's constructor increments and stores as the serial number of the table entry it takes (the same as snd::g_HandleSerial for the sound handles) |
| `as::Manager`: `beginConfigGroup`, `endConfigGroup`, `removeConfigGroup` | They call the AngelScript engine function of the same name |
| `as::Manager`: `createContext`, `findScript`, `stopChildren`, `stopContext`, `stopContextTree` | Named after the natives that call them (stop, stop_with_all_child, stop_my_all_child, run, update_run_ctrl, enable_thread_build) and what they do with their arguments |
| `as::MemoryStream`: `Read`, `Write` | The two functions of AngelScript's `asIBinaryStream`, which the class implements |
| `as::string::c_str_or_null` | Returns the characters, or null for an empty string |
| `as::string`: `c_str`, `empty`, `find`, `rfind`, `size` | The `std::string` member each one forwards to |

Variables, named for what the code does with them: `as::FastAlloc::s_ZeroVariable`, `as::g_Engine`, `as::g_FrameBuildCount`, `as::g_HandleTable`, `as::g_ManagerExists`, `as::g_ProxyAS`, `as::g_UpdateCount`, `as::s_Head`.

**Names that say what the function does**

| Scope | Functions |
| --- | --- |
| `as` | `Alloc`, `AllocString`, `BuildThread`, `FinalizePools`, `Free`, `FreeString`, `GetScriptName`, `InitializePools`, `MessageCallback`, `PoolAlloc`, `PoolFree`, `RegisterTypedefs`, `ScriptAlloc`, `ScriptFree`, `SetProxy` |
| `as::Context` | `finalize`, `initialize` |
| `as::File` | `getData`, `getSize`, `isReady`, `loadAsync`, `loadNow` |
| `as::Manager` | `bindScript`, `buildScript`, `compileScript`, `create`, `createMethodContext`, `createNamedContext`, `createNamedMethodContext`, `destroyContext`, `destroyScript`, `destroyScripts`, `executeInherited`, `finalize`, `findClassModule`, `findContext`, `findFunction`, `findMethod`, `findScriptByPath`, `initialize`, `loadPrecompiledScript`, `loadScript`, `loadScriptFile`, `openScript`, `openScriptNow`, `postMain`, `releaseScript`, `runExitFunction`, `setGlobalSearch`, `stopScript`, `stopScripts`, `update`, `updateEnd`, `updateThreaded` |
| `as::ProxyAS` | `GetCurrentContextData`, `GetMicroSeconds`, `GetMilliSeconds`, `GetThreadIndex`, `GetTick`, `Lock`, `Printf`, `SetFlags`, `Sleep`, `Unlock` |
| `as::Script` | `finalize`, `isLoaded` |
| `as::Variable` | `getHandle`, `refBool`, `refFloat`, `refInt`, `refPointer`, `refString`, `setHandle`, `setRef` |
| `as::util::notice::Manager` | `Construct`, `Destruct`, `NoticeInOrder` |

### Collision (`collision`)

Classes with functions here that have no type name in the game: `CCollisionScene::FaceLists`, `collision::hit::CollisionStep`, `collision::hit::HitContact`, `collision::hit::HitInfoList`, `collision::hit::RelayTable`, `collision::object::ShapeList`.

| Names | Why |
| --- | --- |
| `CCollisionScene::GetShapeName` | `GetShapeName` takes the scene and a pair of words: by the first (1, 2 or 3) it calls CBShapeData::GetAabb, GetObb or GetHull on the object at 0x08 with the second and copies the joined name into the returned string (empty for any other kind) |
| `CMeshT::GetName`; `collision::dbg::DebugFlag`: `GetGroup`, `GetName` | The two texts of a list of tuning values; both are empty here |
| `collision::hit::AABBCtrl`: `Attach`, `Move`, `Resize`; `collision::hit::AACylinderCtrl`: `Attach`, `Move`, `Resize`; `collision::hit::AAEllipseCtrl`: `Attach`, `Move`, `Resize`; `collision::hit::HammerCtrl`: `Attach`, `Move`, `Resize`; `collision::hit::NoShapeCtrl`: `Attach`, `Move`, `Resize`; `collision::hit::OBBCtrl`: `Attach`, `Move`, `Resize`; `collision::hit::SegmentCtrl`: `Attach`, `Move`, `Resize`; `collision::hit::SphereCtrl`: `Attach`, `Move`, `Resize`; `collision::hit::UndefinedCtrl`: `Attach`, `Move`, `Resize`; `collision::hit::YAOBBCtrl`: `Attach`, `Move`, `Resize` | The operations of a shape's controller, the same for every shape. The class names are in the game |
| `collision::hit`: `CheckHitMeshA`, `CheckHitMeshB`, `CheckHitMeshC`, `CheckHitMeshD`, `HitShapeObj`, `PlacePartA`, `PlacePartB`, `PlaceShapeObjA`, `PlaceShapeObjB` | One instance for each shape type, called through tables by shape type. The letters A to D only tell apart passes that do the same work at different places |
| `collision::Manager::main` | The step of the system that runs once per frame. The profiler's strings call it `main` for other systems (`gfx->main`, `dbg->main`) |

Variables, named for what the code does with them: `collision::hit::g_ShapeObjManager` (0x7102504c30).

**Names that say what the function does**

| Scope | Functions |
| --- | --- |
| `CBShapeData` | `CountAabbs`, `CountHulls`, `CountObbs`, `GetAabb`, `GetDefault`, `GetHull`, `GetObb`, `Load` |
| `CCollisionScene` | `BuildFaceLists`, `CreateFaceLists`, `DeleteFaceLists`, `GetGroupName` |
| `CCollisionScene::FaceLists` | `GetCell`, `GetCellIndex`, `GetEntries` |
| `CCollisionSceneWiiU` | `Load` |
| `CMeshT` | `Allocate`, `Free`, `GetWork`, `Load`, `SetName` |
| `CMeshWiiU` | `ApplyTranslate`, `GetNormalMatrix`, `SetBounds`, `SetMatrix` |
| `CModel` | `Allocate`, `CalcBounds`, `CalcCounts`, `GetMesh`, `Load`, `Reserved` |
| `CTreeOT` | `DeleteNode` |
| `CTreeWiiU` | `Load`, `ReadFaces`, `ReadNode` |
| `collision::Manager` | `checkFloor`, `checkSegment`, `checkShapes`, `unload`, `update` |
| `collision::hit` | `CalcShapeBounds`, `CheckBranch`, `CheckShapePairs`, `EntryHit`, `ForEachRelayPoint`, `GetRelayMeshAttribute`, `GetShapeCategory`, `GetShapeType` |
| `collision::hit::CheckCTree` | `_checkWaterSurface`, `checkSegmentScene`, `collectFaces`, `entryMeshHit` |
| `collision::hit::CollisionStep` | `checkMeshes`, `checkPair`, `checkShapes`, `entryResults`, `run`, `updatePositions` |
| `collision::hit::HitContact` | `getName` |
| `collision::hit::HitInfo` | `getMeshName`, `getType` |
| `collision::hit::HitInfoList` | `entry`, `find`, `update` |
| `collision::hit::RelayPoint` | `getObjType`, `getPath`, `isHit` |
| `collision::hit::RelayTable` | `find`, `findNext`, `findObjType`, `update` |
| `collision::hit::ShapeObj` | `isHitMap`, `isHitting` |
| `collision::hit::ShapeObjManager` | `cleanup`, `createObj`, `removeObj` |
| `collision::hit::YAOBBCtrl` | `Create` |
| `collision::mesh::MeshData` | `Create`, `CreateEmpty` |
| `collision::object::ObjRoot` | `addBox`, `addCylinder`, `addMesh`, `addSphere`, `FindShape`, `updateBounds` |
| `collision::object::ShapeList` | `AddShape`, `GetShape`, `RemoveShape` |
| `collision::shape` | `CalcPush`, `CalcPushCylinderAABB`, `CalcPushCylinderCylinder`, `CalcPushCylinderYAOBB`, `HitBoxBox`, `HitCylinderAABB`, `HitCylinderCylinder`, `HitCylinderOBB`, `HitCylinderYAOBB`, `HitSegmentBox`, `HitSegmentCylinder`, `HitSegmentSphere`, `HitSphereAABB`, `HitSphereBox`, `IsHit`, `RegisterHitTests` |

### Debug (`dbg`)

Classes with functions here that have no type name in the game: `dbg::DebugWindow`, `dbg::Getter`, `dbg::Graph`, `dbg::mobj::CollectedManager`.

| Names | Why |
| --- | --- |
| `dbg::DebugWindow`: `AddEditCore`, `AddFColorEditCore`, `AddRadioButtonCore`, `AddUsageCore`, `AddWatchCore` | The body that several script functions share; named after those functions |
| `dbg::DebugWindow`: `AddRef`, `Release`; `dbg::Graph`: `AddRef`, `Release` | The reference counting functions; AngelScript gives them these names |
| `dbg::Manager::main` | The step of the system that runs once per frame. The profiler's strings call it `main` for other systems (`gfx->main`, `dbg->main`) |
| `dbg::mobj`: `GetFlag`, `GetSwitch`; `dbg::mobj::CollectedManager::collect` | Named after the `dbg::mobj` natives CheckFlag, SetFlag, ResetFlag, CheckSwitch, SetSwitch, ResetSwitch and Collected that call them with the map ID, dispos ID and flag group ID strings (members `mapId`, `disposId`, `flagGroupId` are the natives' parameter names) |
| `dbg::text::Main` | From the process name "as::dbg::text::Main" StartGame gives it (CreateFunctionChild) |

Variables, named for what the code does with them: `dbg::g_Graphs`.

**Names that say what the function does**

| Scope | Functions |
| --- | --- |
| `dbg` | `_AddUsage`, `_AddWatch`, `CallWindowFunc`, `ClearEntries` |
| `dbg::DebugWindow` | `AddCallback`, `Create`, `Update` |
| `dbg::Getter` | `Call` |
| `dbg::Graph` | `Create` |
| `dbg::mobj` | `MakeFlagName`, `MakeSwitchName` |

### Effects (`eft`)

Classes with functions here that have no type name in the game: `eft::Category`, `eft::DataTable`, `eft::Effect`, `eft::Resource`, `eft::ResourceManager`.

| Names | Why |
| --- | --- |
| `eft::Manager::main` | The step of the system that runs once per frame. The profiler's strings call it `main` for other systems (`gfx->main`, `dbg->main`) |
| `eft::SoundSignalTarget`: `createEffectEmitter`, `destroyEffectEmitter`, `getAnimeEndFrame`, `getAnimeFrame`, `getAnimeName`, `getBonePosition`, `getLightAnimeEndFrame`, `getLightAnimeFrame`, `getName`, `getPosition`, `isAlive`, `isAnimeLooped`, `isDisp`, `isEffect`, `notifyVoice`, `updateBones` | The questions a sound signal asks its target. The targets of the effects, fades, windows and models have the same methods |

Variables, named for what the code does with them: `eft::g_DefaultEffectData` (0x7100eee9c8).

**Names that say what the function does**

| Scope | Functions |
| --- | --- |
| `eft` | `AddPointLight`, `AddSpotLight`, `CreateParticleLight`, `OnCustomShaderRenderStateSet`, `OnDrawPathRenderStateSet`, `OnEmitterPostCalcPointLight`, `OnEmitterPostCalcSpotLight`, `OnParticleCalcPointLight`, `OnParticleCalcSpotLight`, `OnParticleEmitNone`, `OnParticleEmitPointLight`, `OnParticleEmitSpotLight`, `OnParticleRemoveLight`, `RegisterTextureView`, `RequestResources`, `SetDrawViewFlag`, `SetSpotLightTarget`, `UnregisterTextureView` |
| `eft::(anonymous namespace)` | `CheckEmitterCulling`, `RegisterSampler` |
| `eft::Category` | `clear`, `killResource`, `reset` |
| `eft::DataTable` | `findCached`, `load` |
| `eft::Effect` | `createEmitter`, `createSubEmitter`, `initialize`, `setRotateY`, `setScaleX` |
| `eft::EffectSignal` | `create`, `destroy` |
| `eft::EffectTarget` | `fade`, `isAlive`, `kill`, `setPosition` |
| `eft::Emitter` | `calc`, `destroyLight`, `finalize`, `findSpotLight`, `isLoop`, `isVisible`, `kill`, `pause`, `resume`, `setStopCalc` |
| `eft::Manager` | `entry`, `fadeEffect`, `initialize`, `killEffect`, `popCategory`, `pushCategory`, `setCamera` |
| `eft::Resource` | `loadAsync`, `loadNow` |
| `eft::ResourceManager` | `clear`, `findModelFile`, `load`, `loadStartup`, `request`, `update`, `updateReload` |
| `eft::SoundSignalEffectEmitter` | `getChildParticleCount`, `getChildPosition`, `getParticleCount`, `getPosition` |
| `eft::Srt` | `bind`, `setTransform`, `updateBind` |
| `eft::SrtBind` | `bind`, `finalize`, `update` |
| `eft::VfxHeap` | `Alloc`, `Free` |

### Fades (`fade`)

| Names | Why |
| --- | --- |
| `fade::Manager::main` | The step of the system that runs once per frame. The profiler's strings call it `main` for other systems (`gfx->main`, `dbg->main`) |
| `fade::SoundSignalTarget`: `getAnimeEndFrame`, `getAnimeFrame`, `getAnimeName`, `getBonePosition`, `getLightAnimeEndFrame`, `getLightAnimeFrame`, `getPosition`, `isAlive`, `isAnimeLooped`, `isDisp`, `isEffect`, `updateBones` | The questions a sound signal asks its target. The targets of the effects, fades, windows and models have the same methods |

**Names that say what the function does**

| Scope | Functions |
| --- | --- |
| `fade::Fade` | `getSub`, `getTime`, `isLoop`, `skip` |
| `fade::FadeSubColor` | `finish`, `getFadeName`, `getFileName`, `getSceneName`, `getTime`, `isLoop`, `kill`, `start` |
| `fade::FadeSubModel` | `finish`, `getFadeName`, `getFileName`, `getSceneName`, `getTime`, `initModel`, `isLoop`, `kill`, `start`, `updateModel` |
| `fade::Manager` | `clear`, `run`, `runOrNext`, `setNextRun`, `startNowLoading` |

### Fonts (`font`)

| Names | Why |
| --- | --- |
| `font::Manager::main` | The step of the system that runs once per frame. The profiler's strings call it `main` for other systems (`gfx->main`, `dbg->main`) |

Variables, named for what the code does with them: `font::g_LanguageFonts`.

**Names that say what the function does**

| Scope | Functions |
| --- | --- |
| `font::(anonymous namespace)` | `AllocateMemory`, `FreeMemory`, `RegisterTextureView`, `UnregisterTextureView` |
| `font::BitmapFontFile` | `getFont`, `registerText`, `setBaselinePos`, `setCodeRange` |
| `font::Manager` | `getFont`, `load` |
| `font::ScalableFontFile` | `getFont`, `registerText`, `setBaselinePos`, `setCodeRange` |

### Files (`fs`)

Classes with functions here that have no type name in the game: `fs::ArchiveProperties::Property`, `fs::ArchiveProperties::Value`.

| Names | Why |
| --- | --- |
| `fs::ArchiveProperties::Property`: `add`, `get`, `pushPrefix`; `fs::ArchiveProperties::Value::set` | From the parser in `ArchivePropertyFile::_setupTask`: sets keyed by id, values keyed by name or by the CRC-32 of the name, a path prefix starting at "/" that `pushPrefix` extends with "<dir>/" |

Variables, named for what the code does with them: `fs::g_Memory` (0x7100ebffd8).

**Names that say what the function does**

| Scope | Functions |
| --- | --- |
| `fs` | `BackgroundLoadThreadMain`, `DecodeThreadMain`, `FsAllocate`, `FsDeallocate`, `LoadThreadMain`, `ZstdAlloc`, `ZstdFree` |
| `fs::Elf` | `getSymbol`, `load` |
| `fs::ElfFile` | `buildLookup` |
| `fs::File` | `_isGpuResource`, `_needsSetup`, `_reserveCache`, `_setupTask` |
| `fs::FileDeleter` | `exec` |
| `fs::LightResFile` | `findAnimIndex` |
| `fs::Manager` | `autoPreLoad`, `exists`, `getAlignment`, `open`, `openNow`, `release`, `updateSetup` |
| `fs::Memory` | `do_allocate`, `do_deallocate`, `do_is_equal` |

### Graphics (`gfx`)

Classes with functions here that have no type name in the game: `gfx::AnimTable`, `gfx::CameraController`, `gfx::CaptureParamTable`, `gfx::DarknessFilter::EventPlayer`, `gfx::DecalShader`, `gfx::EffectParamsSet`, `gfx::ExtraMaterials`, `gfx::GaussianFilter`, `gfx::GobjManager`, `gfx::GobjManager::ModelEntry`, `gfx::GpuMemory`, `gfx::LightAnimSet`, `gfx::ModelAnimSet`, `gfx::OmniShadowCasters`, `gfx::OwnedLight`, `gfx::ParamArchive`, `gfx::ParamTable`, `gfx::RenderParamsBlend`, `gfx::ShaderLibrary`, `gfx::ShaderSelector`, `gfx::ShaderVariations`, `gfx::Task`, `gfx::TaskManager`, `gfx::TextureLibrary`, `gfx::UniformBufferBase`, `gfx::WorkerPool`, `gfx::anim::SkeletalBlend`, `gfx::cam::Projection`, `gfx::cam::Shake`, `gfx::cam::View`, `gfx::element::List`, `gfx::lct::Manager`, `gfx::models::CalcViewArg`, `gfx::models::ModelMaterial`, `gfx::models::ShapeDraw`, `gfx::shadow::Shadow`, `gfx::util::VertexLayout`.

| Names | Why |
| --- | --- |
| `gfx::CaptureImage::setToModel`; `gfx::DepthShadowObj::changePreset` | Named after the gfx natives that set them and their parameters |
| `gfx::DecalComponent::changePass` | After the decal functions of the `chr` scripts |
| `gfx::FrameBuffer`: `clearDepthStencil`, `setRenderTarget`, `setRenderTargets`, `setViewport` | Named after the `nn::gfx` calls they make |
| `gfx::GIVolumes::applyProbeShadow` | The render object's name "ApplyProbeShadow" |
| `gfx::Handle::getRuntimeTypeInfo`; `gfx::HandlePtr::getRuntimeTypeInfo` | Returns the type information of the class. `main` exports functions of this name from Nintendo's SDK, and the game's classes have the same function |
| `gfx::lct::Manager::isBoneVisible` | After the script function `IsLctVisible`, which returns its result |
| `gfx::Manager::createColorBuffer` | createColorBuffer takes the name findColorBuffer later looks up, a size, a format and three std::functions (RTTI signatures); resize is the body of the colour buffers' resize lambdas |
| `gfx::Manager::main` | The step of the system that runs once per frame. The profiler's strings call it `main` for other systems (`gfx->main`, `dbg->main`) |
| `gfx::Renderer`: `saveRenderParams`, `loadRenderParams` | `changeRenderParams` hands the id to `loadRenderParams` and stores it in the string of the current scene; `beginOtherRenderParams` first calls `saveRenderParams`, which clears the renderer's other-parameter strings |
| `gfx::s_DarknessEventParamNames` (0x7102525120) | The texts it holds are the names of the darkness filter's event parameters; nothing reads it |

Variables, named for what the code does with them: `gfx::s_TypeInfo`.

**Names that say what the function does**

| Scope | Functions |
| --- | --- |
| `gfx` | `applyTrainEnvironment`, `CalcLightDirection`, `CompareAnimNames`, `DrawEffectsOfPath1`, `FindComponent`, `NvAllocate`, `NvFree`, `NvReallocate` |
| `gfx::(anonymous namespace)` | `AddFaceShape`, `AddForwardShape`, `AddPlaneShape`, `BlurShadowMap`, `MakeShadowTexRotate`, `SetFakeShadowRenderState`, `UpdateCameraLook` |
| `gfx::AfterReflectionComponent` | `addShape`, `attach`, `calc`, `isEnabled`, `isShapeDrawn` |
| `gfx::AnimTable` | `addAnim` |
| `gfx::AnisoCoatingComponent` | `addShape`, `calc` |
| `gfx::AuroraCoatingComponent` | `beginShape`, `calc`, `initialize` |
| `gfx::AuroraFilmComponent` | `beginShape`, `calc` |
| `gfx::AuroraSheetComponent` | `beginShape`, `calc` |
| `gfx::Camera` | `calc`, `setConstantBuffer` |
| `gfx::CameraController` | `setMode`, `update` |
| `gfx::CaptureFloor` | `findFloorMobjs`, `initializeTextures` |
| `gfx::CaptureImage` | `drawBlend` |
| `gfx::CaptureParamTable` | `load` |
| `gfx::ChangeIblComponent` | `addShape`, `beginShape`, `endShape` |
| `gfx::ChargeComponent` | `beginShape` |
| `gfx::ColorBuffer` | `createTargets`, `finalize` |
| `gfx::CombineAlbedoComponent` | `bindConstants`, `calc`, `setup` |
| `gfx::CombineAlbedoCore` | `copyResult` |
| `gfx::CombineAlbedoScene` | `_makeMipmap`, `drawShading` |
| `gfx::CommandBuffer` | `destroy`, `outOfCommandMemory`, `outOfControlMemory` |
| `gfx::DarknessFilter::EventPlayer` | `play` |
| `gfx::DarknessHandComponent` | `beginShape` |
| `gfx::DecalComponent` | `addShape`, `beginShape`, `calc`, `endShape`, `setApplyRateWithTag` |
| `gfx::DecalRenderer` | `bindGBuffer`, `drawDecal` |
| `gfx::DecalRendererOnShadow` | `drawShadow` |
| `gfx::DecalShader` | `load` |
| `gfx::DecalShieldComponent` | `addShape`, `getOpacity` |
| `gfx::DepthBuffer` | `createTargets`, `finalize` |
| `gfx::DepthShadowObj` | `drawCascades`, `isFullyDrawn`, `recordThread` |
| `gfx::DepthWriteTranslucentComponent` | `beginShape`, `calc`, `endShape` |
| `gfx::EffectDrawObj` | `SetBlendStateCallback`, `SetDepthStencilStateCallback`, `SetRenderStateCallback` |
| `gfx::EffectParamsSet` | `change` |
| `gfx::Env2dComponent` | `addShape`, `beginShape`, `endShape` |
| `gfx::Env2dObj` | `apply`, `setIblTexture`, `setTextures` |
| `gfx::EnvObj` | `apply`, `setIblTexture`, `setTextures` |
| `gfx::EventFilterComponent` | `beginShape` |
| `gfx::ExponentialFog` | `writeParams` |
| `gfx::ExtraEmissionComponent` | `calc` |
| `gfx::ExtraMaterials` | `add`, `update` |
| `gfx::FrameBuffer` | `initialize`, `resize`, `setDepthTarget` |
| `gfx::GaussianFilter` | `blur`, `updateParams` |
| `gfx::GerstnerWaveComponent` | `addShape`, `beginShape`, `calc` |
| `gfx::GobjInfluencerComponent` | `calc` |
| `gfx::GobjManager` | `createBatchObj`, `enterMap`, `exitMap`, `releaseMap`, `removeBatchObj` |
| `gfx::GobjManager::ModelEntry` | `crushInstance`, `restoreInstance` |
| `gfx::GpuMemory` | `destroy` |
| `gfx::GrassDrawObj` | `addInfluencer`, `drawGrass`, `drawShadowCaster` |
| `gfx::GridLightProbe` | `addSearchPath`, `findLevelTexture`, `findTexture`, `load`, `pop`, `push`, `reset` |
| `gfx::HighlightCoatingComponent` | `calc`, `initialize` |
| `gfx::HologramComponent` | `beginShape`, `calc` |
| `gfx::HouseDoorFilter` | `end`, `hideMapShapeNotCaptureMask`, `setBakeFadeModel`, `showBoneShapes`, `showMapAll` |
| `gfx::LasStarPlaneComponent` | `addShape`, `beginShape`, `calc`, `initialize` |
| `gfx::LdrCorrectionComponent` | `beginShape`, `calc` |
| `gfx::LightAnimSet` | `applyTo`, `bindAnim`, `calc`, `play`, `playDefault` |
| `gfx::LightBase` | `setMatrix` |
| `gfx::LightGroup` | `addLightAnim`, `removeLightAnim` |
| `gfx::LodChangeComponent` | `attach`, `beginShape`, `calc`, `isChanging` |
| `gfx::Manager` | `addCamera`, `addCommandBuffer`, `addGpuMemory`, `calc`, `calcPostRenderObjs`, `createGpuMemory`, `delayDelete`, `destroyCommandBuffer`, `findColorBuffer`, `findDepthBuffer`, `initialize`, `popMemoryOffsets`, `pushMemoryOffsets`, `registerImage`, `registerNvnSampler`, `registerSampler`, `registerTextureFile`, `registerTextureView`, `removeCamera`, `removeGpuMemory`, `resizeGeneralColorBuffers`, `resizeGeneralDepthBuffers`, `setDockedMode`, `setFrameBufferView`, `setHandheldMode`, `setSceneViewport`, `setScreenViewport`, `setSharedFrameBufferView`, `startup`, `unregisterTextureFile`, `unregisterTextureView` |
| `gfx::MapOpenComponent` | `calc` |
| `gfx::MemoryPoolSet` | `addPool`, `allocate` |
| `gfx::MeshFogComponent` | `addShape`, `calc` |
| `gfx::ModelAnimSet` | `calc`, `getCollectBox`, `hasAnime`, `hasCollectBox`, `play`, `setChannelCount` |
| `gfx::ModelFadeComponent` | `beginShape`, `calcFade` |
| `gfx::ModelObj` | `calcView`, `calcWorld`, `destroy`, `drawShapes`, `getAlpha`, `getTriangleCount`, `getG3dModel`, `getResFile`, `getShapeBoneName`, `getShapeBoundingSphere`, `getShapeCount`, `getShapeMatrix`, `isScenery`, `isShapeVisible` |
| `gfx::ModelReflectionComponent` | `attach`, `calc` |
| `gfx::ModelTranslucentComponent` | `attach`, `beginShape`, `bindUniforms`, `calc`, `drawTranslucent`, `isTranslucent`, `setTargetViewport` |
| `gfx::ModelTranslucentCtrl` | `addAlphaModifier`, `initialize` |
| `gfx::MonitorComponent` | `beginShape`, `calc`, `initialize` |
| `gfx::OffScreenShadowObj` | `_drawBlurPass` |
| `gfx::OffscreenComponent` | `beginShape`, `calc`, `forEachNodeShape`, `initialize`, `isShapeVisible`, `updateClip` |
| `gfx::OmniShadowCasters` | `add` |
| `gfx::OmniShadowRendererBase` | `blur`, `calc`, `deactivate` |
| `gfx::OverWriteColorComponent` | `beginShape`, `calc` |
| `gfx::OwnedLight` | `create` |
| `gfx::ParamArchive` | `exchange` |
| `gfx::ParamTable` | `findVector3`, `getHash`, `setString` |
| `gfx::PeraShadowComponent` | `beginShape`, `calc`, `calcShadowMtxs`, `calcShadowMtxsFromBounds`, `clampLightDirection` |
| `gfx::PointLightShadowRenderer` | `setLight` |
| `gfx::PreHUD` | `drawFilter` |
| `gfx::ProbeTranslateComponent` | `calc` |
| `gfx::ReflectionCoatingComponent` | `addCoating`, `beginShape` |
| `gfx::ReflectionMapComponent` | `addShape`, `calc`, `getCapturePoint` |
| `gfx::ReflectionObj` | `_drawStencilFilter`, `resetParams` |
| `gfx::RenderObj` | `calc`, `calcPost`, `destroy`, `drawHidden`, `drawPost`, `exchangeParams`, `onEvent`, `prepareDraw`, `reserved`, `waitUpdateTask` |
| `gfx::RenderParamsBlend` | `calc` |
| `gfx::Renderer` | `applyIblTextures`, `applyLightProbe`, `applyRenderParams`, `bindMaterialBlock`, `calc`, `clearDrawCache`, `createLightGroup`, `destroyLightGroup`, `exchangeEnvParams`, `findObj`, `initialize`, `isVisible`, `loadOptimization`, `reloadRenderParams`, `remove`, `sendEvent`, `setDrawPriority`, `startup` |
| `gfx::ReplaceAlbedoComponent` | `restoreTexture`, `setTexture` |
| `gfx::SceneObj` | `addModel`, `addUpdateObj`, `getHeight`, `getWidth`, `removeModel` |
| `gfx::SceneObjOffscreen` | `drawCaptureImage`, `findModelCaptureParams`, `loadCaptureParams` |
| `gfx::Shader` | `addOption`, `hasProgram`, `selectProgram` |
| `gfx::ShaderLibrary` | `find`, `load` |
| `gfx::ShaderSelector` | `initialize`, `select` |
| `gfx::ShaderVariations` | `addOption`, `build`, `setOptions` |
| `gfx::ShadowReceiver` | `loadShader` |
| `gfx::SparklyCoatingComponent` | `calc`, `initialize` |
| `gfx::SpotLightShadowRenderer` | `setLight` |
| `gfx::Srt` | `setWorldMatrix` |
| `gfx::SrtOrderModelObjBind` | `apply` |
| `gfx::SsaoObj` | `drawEx` |
| `gfx::SsrFaceComponent` | `addShape`, `beginShape` |
| `gfx::StarEffectComponent` | `calc` |
| `gfx::Task` | `set`, `setExclusive`, `setParallel` |
| `gfx::TaskManager` | `kick`, `push`, `startThreads`, `ThreadMain` |
| `gfx::TessellationComponent` | `beginShape`, `calc`, `endShape`, `setup` |
| `gfx::Texture` | `create`, `finalize`, `finalizeTargets`, `initializeTargets` |
| `gfx::TextureLibrary` | `find`, `findTexture`, `findTextureOrDefault`, `loadDispos`, `loadMap`, `loadStartup`, `update` |
| `gfx::TileBasedObj` | `drawEx` |
| `gfx::TracingPaperComponent` | `addLayerBounds`, `beginShape`, `calc`, `initialize` |
| `gfx::TracingPaperObj` | `_drawLayer`, `_drawLighting`, `_setShader` |
| `gfx::TwoPassTransparentComponent` | `initialize`, `setOpacity` |
| `gfx::UiGrayScaleComponent` | `calc`, `initialize`, `setMaterialRate` |
| `gfx::UniformBuffer` | `initialize` |
| `gfx::UniformBufferBase` | `fill` |
| `gfx::UpdateObj` | `setName` |
| `gfx::UseCombineAlbedoComponent` | `addShape`, `beginShape`, `calc`, `replaceName` |
| `gfx::VatComponent` | `attach`, `beginShape`, `calc` |
| `gfx::VirtualRenderComponent` | `beginShape`, `calc`, `calcBounds` |
| `gfx::WorkerPool` | `WorkerMain` |
| `gfx::anim::Anim` | `calc`, `unbind`, `unbindVisibleBones` |
| `gfx::anim::SkeletalBlend` | `applyTo`, `calculate` |
| `gfx::cam::Projection` | `calcZoom`, `setTypeToOrtho`, `setTypeToPerspective` |
| `gfx::cam::Shake` | `calc` |
| `gfx::cam::View` | `calcAim`, `calcLookAt`, `calcRotCam`, `calcTarget`, `calcTargetDeg`, `getExtLookAt`, `getEyeAndDir`, `setRotCamRad` |
| `gfx::cam::Viewproj` | `calcScreenPos`, `calcScreenPosForMessage`, `calcScreenPosNoEft`, `calcWorldPos`, `copyTo`, `lerp` |
| `gfx::element` | `SetupDepthStencilState` |
| `gfx::element::List` | `add`, `draw` |
| `gfx::element::Manager` | `add`, `applyStates`, `drawPicked`, `drawPickedParallel`, `drawTask`, `pickup`, `pickupAll` |
| `gfx::filters::Silhouette` | `addMaskId` |
| `gfx::grass::GrassModel` | `setMaterialTextures` |
| `gfx::lct` | `FindBoneIndex` |
| `gfx::lct::Locator` | `applyToBone`, `getShapeBounds`, `updateFromBone` |
| `gfx::lct::Manager` | `find`, `getBoneLocalMatrix` |
| `gfx::lct::Manager::WorldCallback` | `Exec` |
| `gfx::models` | `GetShapeAabb` |
| `gfx::models::BatchObj` | `addInstance`, `calc`, `setCullDistance`, `setGroupFlag` |
| `gfx::models::CalcViewArg` | `addBox`, `addShapeBox` |
| `gfx::models::DefaultObj` | `_createComponents`, `_createMaterials`, `addLocator`, `bindMaterial`, `bindTextures`, `calc`, `calcAnim`, `calcAttachments`, `calcLocators`, `calcModelWorld`, `castsPeraShadow`, `createLights`, `drawElement`, `drawShape`, `enablePeraShadow`, `findTexture`, `forEachLight`, `hasVisibleStencilShadow`, `isPeraChara`, `resolveShaderType`, `setBakeFade`, `setChangeIbl`, `setEmission`, `setEmissionAllMaterial`, `setFakeHighlightAnisoSpin`, `setMatrix`, `setOpacity`, `setParam0f`, `setTextureFile`, `setupShape`, `startFade`, `updateLightAnim`, `updateQueryResults`, `writeShapeParams` |
| `gfx::models::ExtObj` | `bindInstanceTextures`, `drawInstance`, `drawInstances`, `drawShapes` |
| `gfx::models::FillObj` | `calc` |
| `gfx::models::ModelMaterial` | `getDrawType`, `isBubbleBlower`, `isLayeredTracingPaper` |
| `gfx::models::PrimMaskObj` | `calc` |
| `gfx::models::PrimObj` | `addVertex`, `calc`, `updateMask` |
| `gfx::models::ScissorObj` | `calc` |
| `gfx::models::ShapeDraw` | `initializeParams`, `initializeQuery` |
| `gfx::shadow` | `AddPolygon`, `CalcLiSPSMMatrices`, `ClipBody`, `UnprojectCorners` |
| `gfx::shadow::Shadow` | `beginDraw`, `beginSecondDraw`, `bindMap`, `calcMatrices` |
| `gfx::util` | `AddChargeComponent`, `CalcModelAlpha`, `CalcModelBounds`, `CopyTextureMemory`, `DrawFullScreen`, `FinalizeResFileTextures`, `FinalizeTextureFile`, `FindNodeShapeIndex`, `ForEachNodeShape`, `ForEachNodeShapeIndex`, `InitializeBlendState`, `InitializeResFileTextures`, `InitializeTextureFile`, `SetBakeFadeDstTexture`, `SetBakeFadeSrcTexture`, `SetDetailTexture`, `SetNodeCategory`, `SetRenderTargets`, `SetTextureAndSampler`, `SetupBattleStageTextures` |
| `gfx::util::(anonymous namespace)` | `FindLocalizedTextureRef`, `FindTextureRef` |
| `gfx::util::TextureSet` | `initialize`, `setRenderTarget` |
| `gfx::util::VertexLayout` | `addAttribute`, `initialize` |

### Input (`hid`)

Classes with functions here that have no type name in the game: `hid::JoyVibration`, `hid::JoyVibration::Player`.

| Names | Why |
| --- | --- |
| `hid::Manager::main` | The step of the system that runs once per frame. The profiler's strings call it `main` for other systems (`gfx->main`, `dbg->main`) |

**Names that say what the function does**

| Scope | Functions |
| --- | --- |
| `hid::BasePad` | `update` |
| `hid::DebugInput` | `read` |
| `hid::DebugPad` | `read` |
| `hid::JoyPad` | `read` |
| `hid::JoyVibration` | `initialize`, `setNpad`, `setStrength`, `updateThread` |
| `hid::JoyVibration::Player` | `destroy` |

### Math (`math`)

Classes with functions here that have no type name in the game: `math::Mtx43`, `math::Quat`.

| Names | Why |
| --- | --- |
| `math::bezier`: `BackEaseIn`, `BackEaseInOut`, `BounceEaseIn`, `BounceEaseInOut`, `BounceEaseOut`, `CircularEaseIn`, `CircularEaseInOut`, `CircularEaseOut`, `CubicEaseIn`, `CubicEaseInOut`, `CubicEaseOut`, `ElasticEaseIn`, `ElasticEaseInOut`, `ElasticEaseOut`, `ExponentialEaseIn`, `ExponentialEaseInOut`, `ExponentialEaseOut`, `QuadraticEaseInOut`, `QuarticEaseIn`, `QuarticEaseInOut`, `QuarticEaseOut`, `QuinticEaseIn`, `QuinticEaseInOut`, `QuinticEaseOut`, `SineEaseIn`, `SineEaseInOut`, `SineEaseOut` | The curve is a script function (`math::bezier::Cubic`, `Quartic`, ...); the ending is the value of the script's `EaseType` the function stands for |

Variables, named for what the code does with them: `math::g_RandomDevice`, `math::g_RandomEngine`.

**Names that say what the function does**

| Scope | Functions |
| --- | --- |
| `math` | `Normalize`, `RandRange`, `TruncateToPow2`, `WrapDeg` |
| `math::Mtx43` | `SetRotateAxis` |
| `math::Quat` | `SetRotationArc` |
| `math::Vec3` | `Zero` |
| `math::bezier` | `BounceOut`, `Evaluate`, `EvaluateLoop` |
| `math::bezier::EasingParam` | `Clear`, `GetCount`, `SetVec2Param`, `SetVec3Param`, `UpdateLength` |

### Movies (`mov`)

Classes with functions here that have no type name in the game: `mov::Movie`, `mov::MovieAudioOut`, `mov::MovieAudioOutputHandler`.

**Names that say what the function does**

| Scope | Functions |
| --- | --- |
| `mov` | `MovieAllocate`, `MovieFree`, `MovieReallocate` |
| `mov::Manager` | `playback`, `preload`, `prepare`, `stop`, `stopForExit` |
| `mov::Movie` | `audioExtractorThread`, `eventThread`, `play`, `restart`, `stop`, `videoExtractorThread` |
| `mov::MovieAudioOut` | `appendBuffer`, `close`, `open` |
| `mov::MovieAudioOutputHandler` | `close`, `finalize`, `initialize`, `onOutputBufferAvailable`, `open`, `processOutput`, `start`, `stop`, `ThreadFunc` |

### Messages (`msg`)

Classes with functions here that have no type name in the game: `msg::Message::Lines`, `msg::Toge`.

| Names | Why |
| --- | --- |
| `msg::CalcWindow` | After the script functions `CalcWindowPos` and `CalcWindowSize` |
| `msg::Message::isEchoOrEnding` | It compares the style name with "Echo" and "Ending" |
| `msg::Message::isSmallTalk` | It compares the style name with "FaceSmallTalk", "SmallTalk" and others |
| `msg::Message`: `stateClose`, `stateCloseWait`, `stateCreate`, `stateFinish`, `stateIdle`, `stateKey`, `stateLoad`, `stateNextDelay`, `stateNextKey`, `stateNextPage`, `stateOpen`, `stateOpenWait`, `statePageDelay`, `statePageKey`, `statePageTimer`, `statePrint`, `stateReady`, `stateScroll`, `stateScrollDelay`, `stateScrollIn`, `stateScrollInWait`, `stateScrollKey`, `stateScrollOut`, `stateScrollOutWait`, `stateSelect`, `stateSelectWait`, `stateTextEnd` | The state of the message window that runs the function |
| `msg::pm2::g_CallbackFunc` | Named after the natives that set it (`Print*Callback`) |
| `msg::pm2`: `AddCore`, `AddInsertCore`, `PrintCore`, `SelectCore` | The body that several script functions share; named after those functions |

**Names that say what the function does**

| Scope | Functions |
| --- | --- |
| `msg` | `BaseLabel`, `CalcCharWidth`, `CalcLabelLinesWidth`, `PrintLabel`, `CalcLinesWidth`, `CalcPageWidth`, `CalcTextSize`, `CompareItemSortIndex`, `CompareItemSortIndexReverse`, `GetSkipFlag`, `IntersectPlaneVec`, `LmsFree`, `LmsMalloc`, `NextChar`, `RunCallback`, `SearchIconData`, `SetTextColorWhite`, `SetTextStyle` |
| `msg::Manager` | `copyCaseText`, `copyLabelCaseText`, `copyLabelText`, `copyText`, `getCharNum`, `getHolder`, `getSortIndex`, `getStyleData`, `getTextColor`, `getTextSize`, `getVoice`, `isTogeOverLimit`, `loadFile`, `update` |
| `msg::Message` | `addText`, `calcTextPos`, `isKeyWait`, `isNextPageWait`, `isPageKeyWait`, `isSelect`, `playVoice`, `setSpeaker`, `setTargetChr`, `startTalk`, `stopTalk`, `updateWindowPos` |
| `msg::Message::Lines` | `load` |
| `msg::Message::Star` | `stateIn`, `stateInWait`, `stateNone`, `stateOut`, `stateOutWait`, `stateSetup` |
| `msg::Toge` | `createTails`, `getTargetPos`, `setDir`, `updateFixed`, `updateFree` |
| `msg::pm2` | `ExpandText` |

### Inventory (`pouch`)

Classes with functions here that have no type name in the game: `pouch::BoundingShapePositions`, `pouch::PouchData`, `pouch::PouchData::YuugijouWork`, `pouch::PouchStatus`, `pouch::Switch`.

| Names | Why |
| --- | --- |
| `pouch::BoundingShapePositions`: `set`, `unset` | From their callers SetBoundingShapePosition and UnsetBoundingShapePosition |
| `pouch::s_GswEventNames` | The texts it holds are event names; `GswEvent::set_no` indexes them |

**Variables**

| Name | Address | What it holds |
| --- | --- | --- |
| `pouch::s_YoshiNameText` |  | Yoshi's default name, as text |

Other variables, named for what the code does with them: `pouch::detail::g_HeapBuffer`, `pouch::g_CoinOverflow`, `pouch::g_PouchData`, `pouch::g_PushedPouch`, `pouch::g_Switch`, `pouch::s_ExPartyNames`, `pouch::s_GswEventNumbers` (0x71025a5300), `pouch::s_GswEventTable` (0x71025a2cd0), `pouch::s_PartyLabels`, `pouch::s_PartyMaxHp`, `pouch::s_PartyNames`.

**Names that say what the function does**

| Scope | Functions |
| --- | --- |
| `pouch` | `AddItem`, `CompareKind`, `CompareKindReverse`, `CompareName`, `CompareNameReverse`, `CompareSortIndex`, `CompareSortIndexReverse`, `GetExPartyId`, `GetGswEventNo`, `HasItemRoom`, `SetGswEvent` |
| `pouch::GswEvent` | `CompareNo` |
| `pouch::PouchData` | `canGetItem`, `getMailState`, `getPartyCount`, `getPartyName`, `getYoshiNameText`, `initGame`, `initStatus`, `initWork`, `isGalleryArtAllOpen`, `isLWEmblemEquipped`, `isMailLook`, `isSlowGo`, `isWEmblemEquipped`, `lookMail`, `serialize`, `sortItems`, `unequipBadge`, `upgrade` |
| `pouch::PouchData::YuugijouWork` | `init`, `serialize` |
| `pouch::PouchStatus` | `serialize` |
| `pouch::Switch` | `clearGlobal`, `clearGroup`, `getGsw`, `getGswf`, `getLsw`, `getLswf`, `hasGsw`, `keepGlobal`, `restoreGlobal`, `setGsw`, `setGswf`, `setLsw`, `setLswf` |

### Saving (`save`)

Classes with functions here that have no type name in the game: `save::Storage`, `save::StorageTasks`, `save::data::JsonReader`, `save::data::JsonWriter`.

| Names | Why |
| --- | --- |
| `save::Manager::main` | The step of the system that runs once per frame. The profiler's strings call it `main` for other systems (`gfx->main`, `dbg->main`) |

Variables, named for what the code does with them: `save::g_MountName` (0x7100eef1d8).

**Names that say what the function does**

| Scope | Functions |
| --- | --- |
| `save::Storage` | `open`, `post`, `read`, `remove`, `write` |
| `save::StorageTasks` | `ThreadFunc` |
| `save::data::(anonymous namespace)` | `MakeFileName` |
| `save::data::Config` | `load`, `remove`, `save` |
| `save::data::JsonReader` | `load` |
| `save::data::JsonWriter` | `save`, `writeRoot` |
| `save::data::Pouch` | `check`, `checkTask`, `copy`, `copyTask`, `initSlot`, `readTask`, `remove`, `removeTask`, `revert`, `revertTemp`, `save`, `writeTask` |

### Scenes (`scene`)

Classes with functions here that have no type name in the game: `scene::Params`, `scene::StartupData`.

| Names | Why |
| --- | --- |
| `scene::scenes::A_Boot::Create`; `scene::scenes::A_Logo::Create`; `scene::scenes::B_Title::Create`; `scene::scenes::C_Load::Create`; `scene::scenes::D_GamePlay::Create`; `scene::scenes::E_StaffCredit::Create`; `scene::scenes::F_GameOver::Create` | It makes the scene object; the class names are in the game |

**Variables**

| Name | Address | What it holds |
| --- | --- | --- |
| `scene::g_IsStartupDone` | 0x7102545654 | Set once SetupThread has loaded the sound data |

Other variables, named for what the code does with them: `scene::g_StartupData`, `scene::scenes::g_MapId`.

**Names that say what the function does**

| Scope | Functions |
| --- | --- |
| `scene::Manager` | `findEntry` |
| `scene::Params` | `get`, `set` |
| `scene::StartupData` | `getProperty`, `hasProperty`, `IsLoaded`, `load`, `release` |
| `scene::scenes::A_Boot` | `Hook3`, `Hook4`, `Hook5` |
| `scene::scenes::C_Load` | `changeMode`, `moveCursor`, `openKeyGuide`, `openWindow`, `playArrowAnim`, `setupSlot` |

### Sound (`snd`)

Classes with functions here that have no type name in the game: `snd::Handle`, `snd::data::SlotBuffer`, `snd::fnd::ElfLoader`, `snd::fnd::FastAlloc::List`, `snd::fx::FFT`, `snd::target::AudioSystem`.

| Names | Why |
| --- | --- |
| `snd::Actor::GetRuntimeTypeInfo`; `snd::EffectSignal::GetRuntimeTypeInfo`; `snd::Listener::GetRuntimeTypeInfo`; `snd::VoiceBase::GetRuntimeTypeInfo`; `snd::fx::FxBase::GetRuntimeTypeInfo`; `snd::target::File::GetRuntimeTypeInfo`; `snd::target::FxBase::GetRuntimeTypeInfo` | Returns the type information of the class. `main` exports functions of this name from Nintendo's SDK, and the game's classes have the same function |
| `snd::bgm`: `DisableTrain`, `EnableTrain`, `IsDoneChangeCtrlBGM` | Named after the snd::bgm natives that call them, as for the other snd namespaces |
| `snd::CustomBGM::PlayMusicBox` | After the script function of the same kind |
| `snd::data`: `FinalizeCategoryData`, `FinalizeEffectSignalData`, `FinalizeReplaceFlagData`, `FinalizeSeqVoiceData`, `FinalizeSlotData`, `FinalizeSoundSignalData`, `FinalizeVibrationData`, `FinalizeVoiceData`, `FindFinalMixData`, `FindReplaceFlagData`, `FindVibrationData`, `FindVoiceData`, `GetActionData`, `GetActionSetData`, `GetAuxBusData`, `GetBattleData`, `GetCategoryData`, `GetCategoryDataNum`, `GetCtrlBgmData`, `GetDefineData`, `GetDisposData`, `GetEffectData`, `GetEffectSignalData`, `GetEffectSignalDataIndex`, `GetEnvBGMData`, `GetEnvData`, `GetEventData`, `GetEventDataNum`, `GetEventFlagData`, `GetEventFlagDataNum`, `GetFadeData`, `GetGroupData`, `GetSeqVoiceData`, `GetSeqVoiceDataIndex`, `GetSettingData`, `GetSlotData`, `GetSlotDataNum`, `GetSoundSignalData`, `GetSoundSignalDataIndex`, `GetSurroundData`, `GetTriggerData`, `GetTriggerSetData`, `GetUserGroupData`, `GetVibrationData`, `GetVibrationDataIndex`, `GetVoiceData`, `GetVoiceDataIndex`, `GetWindData`, `InitializeCategoryData`, `InitializeEffectSignalData`, `InitializeReplaceFlagData`, `InitializeSeqVoiceData`, `InitializeSlotData`, `InitializeSoundSignalData`, `InitializeTriggerData`, `InitializeVibrationData`, `InitializeVoiceData` | The data list each one reads. The game looks the lists up by name (`snd::data::s_slotDataList`, `s_voiceDataList`, `s_eventDataList`, ...) |
| `snd::dispos::IsReadyGroup`; `snd::effect::SetParam` | Named after the snd::dispos and snd::effect natives that call them; `IsReadyGroup` is what SetupGroup waits for; SetReturnGain is the only caller of `SetParam` seen (bus 0, parameter 11) |
| `snd::evt::IEventAlways::Check`; `snd::evt::IEventFlagChange::Check`; `snd::evt::IEventFlagSet::Check` | Tests the condition the class is named after |
| `snd::evt::ScriptFuncAdd`: `Execute`, `SetValue`, `SetVar`; `snd::evt::ScriptFuncBgmPause::Execute`; `snd::evt::ScriptFuncBgmPlay`: `Execute`, `SetName`; `snd::evt::ScriptFuncBgmResume::Execute`; `snd::evt::ScriptFuncBgmSilent::Execute`; `snd::evt::ScriptFuncBgmStop::Execute`; `snd::evt::ScriptFuncEvent`: `Execute`, `SetName`; `snd::evt::ScriptFuncIf`: `Execute`, `IsBlock`, `SetLhs`, `SetRhs`; `snd::evt::ScriptFuncLoop`: `Execute`, `IsBlock`, `SetCount`; `snd::evt::ScriptFuncPlay`: `Execute`, `IsReturn`, `SetName`; `snd::evt::ScriptFuncPrintMsg::Execute`; `snd::evt::ScriptFuncPrintVal::Execute`; `snd::evt::ScriptFuncReturn`: `Execute`, `IsBlock`, `IsReturn`; `snd::evt::ScriptFuncSet`: `Execute`, `SetValue`, `SetVar`; `snd::evt::ScriptFuncSlotLpf`: `Execute`, `SetName`; `snd::evt::ScriptFuncSlotVol`: `Execute`, `SetName`; `snd::evt::ScriptFuncSub`: `Execute`, `SetValue`, `SetVar`; `snd::evt::ScriptFuncWait`: `Execute`, `SetTime` | The class names are in the game, and so are the command words of the sound scripts (`bgm_play`, `slot_vol`, `wait`). `Execute` runs the command; the setters store its arguments |
| `snd::Game::SetupEffect`; `snd::GogoS::ChangeFxEQ` | Named after the snd::dispos and snd::effect natives that call them |
| `snd::GogoS::PrepareField` | It calls `snd::PrepareField` first |
| `snd::GroupCtrl::PushCurrent` | After the script function `snd::GroupCtrlPushCurrent`, which calls it |
| `snd::Manager::StopAllSE`; `snd::SoundSignal`: `SetAddName`, `SetCtrlNameNoPlay` | After the character natives that call each of them alone (`SetSoundSignalAddName`, `SetSoundSignalCtrlNameNoPlay`, `StopSoundSignal`, `StopSE`, `StopAllSE`, `SoundTriggerSetString`) |
| `snd::Manager`: `CreateAuxFxMultiBridge`, `CreateFinalMixFx`, `CreateFinalMixMultiBridge`, `CreateFinalMixSimpleLimiter`, `CreateFxCompressor`, `CreateFxCpuDelay`, `CreateFxCpuI3dl2Reverb`, `CreateFxCpuLimiter`, `CreateFxCpuReverb`, `CreateFxDelay`, `CreateFxEQ`, `CreateFxFFT`, `CreateFxI3dl2Reverb`, `CreateFxLightLimiter`, `CreateFxMS`, `CreateFxMSCtrl`, `CreateFxMSEQ`, `CreateFxMultiBridge`, `CreateFxMute`, `CreateFxNone`, `CreateFxReverb`, `CreateFxSpeaker`, `CreateFxSpectrum`, `CreateFxWaveform`; `snd::target::BaseNX`: `CreateFxCompressor`, `CreateFxCpuDelay`, `CreateFxCpuI3dl2Reverb`, `CreateFxCpuLightLimiter`, `CreateFxCpuLimiter`, `CreateFxCpuReverb`, `CreateFxDelay`, `CreateFxEQ`, `CreateFxFFT`, `CreateFxFinalMix`, `CreateFxI3dl2Reverb`, `CreateFxLFE`, `CreateFxLightLimiter`, `CreateFxMS`, `CreateFxMSCtrl`, `CreateFxMSEQ`, `CreateFxMultiBridge`, `CreateFxMute`, `CreateFxNone`, `CreateFxReverb`, `CreateFxSimpleLimiter`, `CreateFxSpeaker`, `CreateFxSpectrum`, `CreateFxSurround`, `CreateFxVib`, `CreateFxWaveform`, `DestroyFxCompressor`, `DestroyFxCpuDelay`, `DestroyFxCpuI3dl2Reverb`, `DestroyFxCpuLightLimiter`, `DestroyFxCpuLimiter`, `DestroyFxCpuReverb`, `DestroyFxDelay`, `DestroyFxEQ`, `DestroyFxFFT`, `DestroyFxFinalMix`, `DestroyFxI3dl2Reverb`, `DestroyFxLFE`, `DestroyFxLightLimiter`, `DestroyFxMS`, `DestroyFxMSCtrl`, `DestroyFxMSEQ`, `DestroyFxMultiBridge`, `DestroyFxMute`, `DestroyFxNone`, `DestroyFxReverb`, `DestroyFxSimpleLimiter`, `DestroyFxSpeaker`, `DestroyFxSpectrum`, `DestroyFxSurround`, `DestroyFxVib`, `DestroyFxWaveform` | The effect class it makes or frees; the class names are in the game |
| `snd::Name::GetName`; `snd::evt::ActionSet::GetGroup`; `snd::evt::EventFlag::GetName`; `snd::evt::IScriptParser::GetName` | The two texts of a list of tuning values; both are empty here |
| `snd::Name::SetName` | `SetName` copies the string into the library's memory; slot 3 returns it. `Obj` keeps the object it was created by at 0x10 and passes itself to it on release |
| `snd::Obj::Release`; `snd::evt::Action::Release`; `snd::evt::ActionSet::Release`; `snd::evt::Event::Release`; `snd::evt::Trigger::Release`; `snd::evt::TriggerSet::Release`; `snd::target::File::Release`; `snd::target::SoundVoice::Release` | The reference counting functions; AngelScript gives them these names |
| `snd::Param`: `CalcBiquad`, `CalcHpf`, `CalcLpf`, `CalcPan`, `CalcPitch`, `CalcSendAuxA`, `CalcSendAuxB`, `CalcSendAuxC`, `CalcSpan`, `CalcSubMixSendA`, `CalcSubMixSendB`, `CalcSubMixSendC`, `CalcSubMixSendD`, `CalcSubMixSendE`, `CalcSubMixSendF`, `CalcSubMixSendG`, `CalcSubMixSendH`, `CalcVolume`, `GetAngle`, `GetBiquad`, `GetDataVolume`, `GetDelay`, `GetDistanceLpf`, `GetDistanceVolume`, `GetElementVolume`, `GetEnvelope`, `GetEnvVolume`, `GetFadeVolume`, `GetHpf`, `GetLpf`, `GetLpfEx`, `GetMixVolume`, `GetMuteVolume`, `GetOffsetA`, `GetOffsetB`, `GetPan`, `GetPauseVolume`, `GetPitch`, `GetPlayFrames`, `GetPos`, `GetPriority`, `GetSendAuxA`, `GetSendAuxB`, `GetSendAuxBEx`, `GetSendAuxC`, `GetSilent`, `GetSpan`, `GetSubMixSendA`, `GetSubMixSendB`, `GetSubMixSendC`, `GetSubMixSendD`, `GetSubMixSendE`, `GetSubMixSendF`, `GetSubMixSendG`, `GetSubMixSendH`, `GetSurroundPos`, `GetTotalFrames`, `GetUserVolume`, `GetVolume`, `GetVolumeEx`, `GetVolumeExEx`, `IsEnvelopeDone`, `IsEnvelopeEnd`, `IsEnvelopeRelease`, `IsEnvelopeStopped`, `IsUseMixVolume`, `SetAngle`, `SetBaseVolume`, `SetBiquad`, `SetDataVolume`, `SetDelay`, `SetDistanceLpf`, `SetDistanceVolume`, `SetElementVolume`, `SetEnvelope`, `SetEnvVolume`, `SetFadeVolume`, `SetHpf`, `SetLpf`, `SetLpfEx`, `SetMixVolume`, `SetMuteVolume`, `SetOffsetA`, `SetOffsetB`, `SetPan`, `SetPauseVolume`, `SetPitch`, `SetPitchSwing`, `SetPlayFrames`, `SetPos`, `SetPriority`, `SetRandomDelay`, `SetRandomPan`, `SetRandomPitch`, `SetRandomSpan`, `SetRandomVolume`, `SetSendAuxA`, `SetSendAuxB`, `SetSendAuxBEx`, `SetSendAuxC`, `SetSpan`, `SetSpanSwing`, `SetSubMixSendA`, `SetSubMixSendB`, `SetSubMixSendC`, `SetSubMixSendD`, `SetSubMixSendE`, `SetSubMixSendF`, `SetSubMixSendG`, `SetSubMixSendH`, `SetSurroundPos`, `SetUseMixVolume`, `SetUserVolume`, `SetVolume`, `SetVolumeEx`, `SetVolumeExEx`, `SetVolumeRate`, `SetVolumeSwing`, `Silent`, `Update`, `UpdateAfterDelay`, `UpdateDelay`, `UpdateVolume` | Each value has a setter, a getter and, where parts are combined, a `Calc` function. The renderer call a value reaches shows what it is: volume, pan, pitch, filter or send |
| `snd::ProxySnd`: `GetActionDataList`, `GetActionSetDataList`, `GetAuxBusDataList`, `GetCategoryData`, `GetDefineDataList`, `GetEffectDataList`, `GetEventDataList`, `GetEventFlagDataList`, `GetFadeDataList`, `GetFinalMixDataList`, `GetReplaceFlagDataList`, `GetSeqVoiceDataList`, `GetSettingData`, `GetSlotDataList`, `GetSurroundDataList`, `GetTriggerDataList`, `GetTriggerSetDataList`, `GetVibrationDataList`, `GetVibrationGroupDataList`, `GetVoiceDataList` | From the symbol each looks up in the data modules (snd::data::s_slotDataList ...), matching BaseNX::FindDataList's string-to-slot dispatch |
| `snd::SetProxy`; `snd::g_Proxy` | The pointers through which the sound library reaches the game's `snd::IProxyMem` and `snd::IProxy` (RTTI class names), and the two 16-byte functions that store them; named like `as::g_Proxy`/`as::SetProxy` |
| `snd::target::SoundArchiveParametersHook`: `GetActorPlayerId`, `GetChannelPriority`, `GetDecodeMode`, `GetFrontBypass`, `GetItemId`, `GetItemLabel`, `GetLoopFlag`, `GetPanCurve`, `GetPanMode`, `GetPlayerId`, `GetPlayerPriority`, `GetRemoteFilter`, `GetSoundType`, `GetStartOffset`, `GetUserParam`, `GetVolume`, `IsTargetItem`, `ReadSound3DInfo`, `SetUserParam` | The parameter of a sound that it returns to Nintendo's `nn::atk` |

Variables, named for what the code does with them: `snd::g_Battle` (0x71025dbb90), `snd::g_FlagNames` (0x71024f4250), `snd::g_GogoS` (0x7102525030), `snd::g_HandleMutex`, `snd::g_ProxyMem`, `snd::g_RayVoice`, `snd::s_Instance` (0x71024f48d0).

**Names that say what the function does**

| Scope | Functions |
| --- | --- |
| `snd` | `ClearHandles`, `CreateSoundAction`, `CreateSoundTrigger`, `DestroySoundAction`, `DestroySoundTrigger`, `EnterField`, `ExitFieldSE`, `GetActorHandle`, `GetListenerAngle`, `HoldListener`, `Interpolate`, `IsGroupLoaded`, `PauseFieldSE`, `PrepareField`, `ReleaseActor`, `Reset`, `ResetField`, `ResumeFieldSE`, `ResumeListener`, `SetListener`, `SetListenerAngle`, `SetListenerPos`, `SetPlayerPos`, `SetProxyMem`, `SetSurround`, `SetSurroundCenter`, `Setup`, `SetupThread`, `Sprintf`, `StopAllSoundAction`, `SwitchListener` |
| `snd::Actor` | `ApplyScale`, `CalcLpf`, `CalcVolume`, `Detach`, `GetFlags`, `GetPos`, `GetSurroundPos`, `IsFlags`, `MovePos`, `OffFlags`, `OnFlags`, `SetFlags`, `SetPos`, `SetUserParam`, `UpdateActor`, `UpdateTarget`, `WarpPos` |
| `snd::Archive` | `Create`, `Finalize`, `Initialize`, `Open`, `Update`, `UpdateGroup` |
| `snd::BGM` | `CalcBeat`, `Clear`, `GetCurrentVolume`, `IsPlaying`, `Mute`, `MuteForFF`, `OnPlay`, `OnPrepare`, `PlayAddNew`, `PlayAddSyncNew`, `PlayCtrlBGM`, `PlaySyncNew`, `PrepareNew`, `PrepareReplace`, `ResumeMute`, `ResumeMuteForFF`, `SetMuteVolume`, `SetTrackVolume`, `SetVolumeExTimer`, `StopChannel`, `Update`, `UpdateCtrlBGM`, `UpdateTrain` |
| `snd::Battle` | `EnterBattle`, `Play`, `PlayFanfare`, `PlayVariant`, `PlayWinFanfare`, `PlayWinFanfarePartyDown`, `PrepareVariant`, `SetVolume`, `Stop`, `Update` |
| `snd::Bus` | `Create`, `Initialize` |
| `snd::CustomBGM` | `PauseForMusicBox`, `ResumeForMusicBox` |
| `snd::Effect` | `ApplyParam`, `Create`, `CreateFx`, `ReleaseData`, `ReleaseFx`, `ResetParams`, `SetData`, `SetParam`, `SetParamAll`, `Update` |
| `snd::EffectSignal` | `CreateEffect`, `EnableTrigger`, `SetAnimeFrame`, `StartAnime`, `StopAnime`, `UpdateChannels` |
| `snd::Env` | `AddElement`, `AddGroup`, `CalcCirclePos`, `CalcElementPos`, `CalcLinePos`, `ClearGroup`, `Kill`, `KillGroup`, `PlayGroup`, `RemoveAllGroups`, `RemoveGroup`, `StartGroup`, `StopGroup`, `Update`, `UpdateGroup` |
| `snd::EnvBGM` | `AddElement`, `AddGroup`, `CalcCirclePos`, `CalcElementPos`, `CalcLinePos`, `CalcMixRate`, `ClearGroup`, `GetActiveVolume`, `IsInside`, `Kill`, `KillGroup`, `MuteForFF`, `RemoveAllGroups`, `RemoveGroup`, `ResumeMuteForFF`, `SetMuteVolumeGroup`, `SilentGroup`, `StartGroup`, `StopGroup`, `Update`, `UpdateGroup` |
| `snd::FF` | `CheckStop`, `OnPlay`, `Update` |
| `snd::Fade` | `Assign`, `GetValue`, `Load`, `Set`, `Update` |
| `snd::Fade::CtrlTypeAHDSR` | `Set`, `SetRelease`, `SetValue`, `Start`, `Update` |
| `snd::Fade::CtrlTypePoint` | `SetValue`, `Start`, `Update` |
| `snd::Fade::CtrlTypeTime` | `GetValue`, `Reset`, `Set`, `SetValue`, `Start`, `Update` |
| `snd::FileManager` | `CloseFile`, `Create`, `Finalize`, `Initialize`, `OpenElfFile`, `OpenFile` |
| `snd::FileStreamManager` | `AddFile`, `CacheLoad`, `CacheUnloadFull`, `Create`, `IsReadyCache`, `IsStreamReady`, `OpenStream`, `Update` |
| `snd::Game` | `ChangeSurround`, `DoneSkip`, `ExitField`, `ExitFieldSE`, `Finalize`, `GetAmbSlotName`, `GetBGMSlotName`, `GetFFSlotName`, `GetPlaySpeed`, `GetSESlotName`, `KillFieldSounds`, `PauseFieldSE`, `PlayBGM`, `Reset`, `ResetField`, `RestoreEffect`, `RestoreSurround`, `ResumeFieldSE`, `SetInstance`, `SetListener`, `SetSurroundCenter`, `SetupAuxBus`, `SetupEvent`, `SetupSurround`, `StopAll`, `StopAllBattleSE`, `StopBattleSE`, `StopFieldSE`, `Update`, `UpdateEnv`, `UpdateMasterSlots` |
| `snd::Gobj` | `Clear`, `Crush`, `Prepare`, `Touch`, `Update` |
| `snd::GogoS` | `ChangeBadgeBGM`, `GetFxMS`, `GetFxMSEQ`, `MergeChannels`, `PauseMenuIn`, `PauseMusicBox`, `PauseWorldIn`, `RefreshBGMChannels`, `ReleaseMap`, `Reset`, `ResetBadgeBGM`, `ResumeMenuOut`, `ResumeMusicBox`, `SetFieldListener`, `SetMonoPeraEffectParam`, `SetTrackVolume`, `StopAfterSkip`, `StopMusicBox` |
| `snd::Group` | `Clear`, `Create`, `Finalize`, `Initialize`, `IsDone`, `LoadGroup`, `LoadItem`, `Pop`, `PopLevel`, `Push`, `PushLevel`, `Update` |
| `snd::GroupCtrl` | `Create`, `Destroy`, `Initialize`, `IsLoaded`, `LoadBoot`, `LoadCommon`, `LoadUserGroup`, `Pop`, `Push`, `UnloadBoot`, `UnloadCommon` |
| `snd::Handle` | `DynamicCast`, `GetPtr`, `Set` |
| `snd::HandlePtr` | `Register`, `Unregister` |
| `snd::Listener` | `Apply`, `Disable`, `Enable`, `GetDepthScale`, `GetHeightScale`, `GetInteriorSize`, `GetPos`, `GetUnitDistance`, `SetFront`, `SetPos`, `SetSurround`, `UpdateParam` |
| `snd::Manager` | `AddAddonArchive`, `AddArchive`, `AddAuxFx`, `AddFx`, `AddPlayHistory`, `Apply`, `CheckVoicePools`, `CountVoice`, `Create`, `CreateEffectSignal`, `CreateSoundSignal`, `DestroyActor`, `DestroyEffectSignal`, `DestroyIdleEffectSignal`, `DestroyIdleSoundSignal`, `DestroyReleasedActor`, `DestroySoundSignal`, `DestroyStoppedEffectSignal`, `DestroyStoppedSoundSignal`, `DisableListener`, `FindData`, `FindEffectSignalData`, `FindSlot`, `FindSoundSignalData`, `GetActorHandle`, `GetDummySurround`, `GetInstance`, `GetListener`, `GetListenerHandle`, `GetListenerOffset`, `GetMasterVolume`, `GetSurroundCenter`, `IdleEffectSignal`, `IdleSoundSignal`, `Initialize`, `IsActiveVoice`, `IsDisabled`, `IsListenerOffset`, `KillAllSE`, `KillVoice`, `LoadArchive`, `MakeEffectSignalName`, `MakeSoundSignalLoopName`, `MakeSoundSignalName`, `PlayEffectSignal`, `PlaySoundSignal`, `PlayVoice`, `PlayVoiceData`, `PlayVoiceIndex`, `PlayVoicePos`, `RegisterFx`, `ReleaseActor`, `ReleaseBusFx`, `ReleaseEffectSignal`, `ReleaseFinalMixFx`, `ReleaseFx`, `ReleaseFxList`, `ReleaseListener`, `ReleaseSlot`, `ReleaseSoundSignal`, `RemoveAddonArchive`, `RemoveArchive`, `ReplaceName`, `SetDummySurround`, `SetListenerFront`, `SetListenerOffset`, `SetListenerPos`, `SetSlotLpf`, `SetSlotSendAuxA`, `SetSlotVolume`, `SetSlotVolumeEx`, `SetSlotVolumeExEx`, `SetSound3DEngine`, `SetSurroundCenter`, `StopEffectSignal`, `StopVoice`, `Update`, `UpdateFixedPosition`, `UpdateObjects`, `UpdateParams`, `UpdateSlots`, `UpdateSurround` |
| `snd::Obj` | `Finalize`, `Update` |
| `snd::ProxyMemSnd` | `Alloc`, `Free`, `GetActionCount`, `GetActionSetCount`, `GetActorCount`, `GetEffectSignalCount`, `GetEventCount`, `GetEventFlagCount`, `GetFxCount`, `GetFxListCount`, `GetListenerCount`, `GetPlayListCount`, `GetScriptCount`, `GetSeqVoiceCount`, `GetSlotCount`, `GetSoundSignalCount`, `GetTriggerCount`, `GetTriggerSetCount`, `GetVibVoiceCount`, `GetVoiceCount` |
| `snd::ProxySnd` | `CreateElfFile`, `CreateFile`, `CreateVibration`, `DestroyFile`, `DestroyVibration`, `GetAddonArchiveCount`, `GetDataHeapSize`, `GetDefaultVoiceFlags`, `GetEffectCountMax`, `GetFrameMicroSeconds`, `GetFrameMilliSeconds`, `GetGroupDirectory`, `GetHardwareOpusDecoderCount`, `GetInitialOutputMode`, `GetLoadThreadCoreNumber`, `GetLoadThreadPriority`, `GetMemoryPoolSize`, `GetOpusDecoderCount`, `GetPlayLimit`, `GetPlayMode`, `GetPlaySpeed`, `GetPositionVolumeRange`, `GetRendererSampleRate`, `GetSoundDirectory`, `GetSoundHeapSize`, `GetSoundThreadCommandQueueCount`, `GetSoundThreadCoreNumber`, `GetSoundThreadPriority`, `GetStreamBufferKiloBytes`, `GetStreamCountMin`, `GetStreamDirectory`, `GetSubMixBusCount`, `GetSubMixChannelCount`, `GetSubMixCount`, `GetTaskThreadCommandQueueCount`, `GetTaskThreadCoreNumber`, `GetTaskThreadFsPriority`, `GetTaskThreadPriority`, `GetTvOutputMode`, `GetUnusedThreadCoreNumber`, `GetUnusedThreadPriority`, `GetUpdateThreadCoreNumber`, `GetUpdateThreadPriority`, `GetVibrationDirectory`, `GetVoiceCountMax`, `GetVoiceOcclusion`, `IsApplyOnThread`, `IsAudioOutEnabled`, `IsAuxBusEnabled`, `IsCaptureEnabled`, `IsCircularBufferEnabled`, `IsHeadphoneOutput`, `IsHeadphoneVolumeCombined`, `IsLateFrameSkipped`, `IsLoadThreadEnabled`, `IsObjectUpdateOnThread`, `IsPlayHistoryEnabled`, `IsPlayModeIgnored`, `IsPositionVolumeEnabled`, `IsRendererOutputEnabled`, `IsSlotUpdateOnThread`, `IsUpdateThreadEnabled`, `IsVoiceDropEnabled`, `OnVoiceStart`, `Print`, `PrintError`, `ProjectToScreen`, `SetupSubMix`, `UnusedFlag1`, `UnusedFlag2`, `UnusedFlag3` |
| `snd::RayVoice` | `Add`, `Trace`, `Update` |
| `snd::SeqVoice` | `CalcTotalPan`, `CalcTotalPitch`, `CalcVibrationVolume`, `CalcVolume`, `CountLabel`, `Initialize`, `IsOutOfRange`, `KillVoice`, `PlayChild`, `StopWithFade`, `StopWithTime`, `UpdateBlend`, `UpdateCycle`, `UpdateDistance`, `UpdateEvent`, `UpdateLayer`, `UpdateParallel`, `UpdateRandom`, `UpdateSelect`, `UpdateSequence`, `UpdateShuffle` |
| `snd::Slot` | `AddVoice`, `CalcBiquad`, `CalcHpf`, `CalcLpf`, `CalcPan`, `CalcPitch`, `CalcSendAuxA`, `CalcSendAuxB`, `CalcSendAuxC`, `CalcSpan`, `CalcVolume`, `CountVoice`, `FindVoice`, `GetDefaultData`, `Initialize`, `IsActiveFrom`, `IsFilterActive`, `IsPlayable`, `KillAll`, `KillAllFrom`, `ReleaseStoppedVoices`, `RemoveVoice`, `RequestUpdateVoices`, `StopAll`, `StopAllFrom`, `UpdateParam`, `UpdateSeqVoiceParam`, `UpdateSeqVoices`, `UpdateVibVoiceParam`, `UpdateVibVoices`, `UpdateVoiceParam`, `UpdateVoices` |
| `snd::SoundSignal` | `Clear`, `ClearPause`, `Destroy`, `GetDefaultData`, `KeepAlive`, `Pause`, `PlayEntry`, `Resume`, `SetActor`, `SetAnimeData`, `SetAnimeFrame`, `SetEffectAnimeData`, `SetLightAnimeData`, `SetTarget`, `SetVoiceAnime`, `SetVoiceAnimeData`, `Start`, `StartAnime`, `StartLightAnime`, `Stop`, `StopAnime`, `StopAnimeAll`, `StopEffectAnime`, `StopLightAnime`, `StopVoiceAnime`, `UpdateAnime`, `UpdateLightAnime`, `UpdateRangeVoices` |
| `snd::TargetVibration` | `Cancel`, `Finalize`, `IsPlaying`, `Load`, `Mute`, `Pause`, `Play`, `PlayLeft`, `PlayRight`, `Resume`, `SetCurrentPosition`, `SetCurrentPositions`, `SetFrequencyRate`, `SetLeftScale`, `SetLoop`, `SetRightScale`, `Stop`, `Unmute`, `UpdateAmplitude` |
| `snd::VibVoice` | `AutoStopOutOfRange`, `LoadVibration`, `Setup`, `StartVibration`, `StopFade`, `StopNow`, `StopRelease`, `UpdateVibration` |
| `snd::VibrationGroup` | `AddGroup`, `Create`, `FindVibration`, `Initialize`, `IsLoaded`, `LoadFile`, `Unload`, `Update` |
| `snd::Voice` | `ApplyLevels`, `ApplyMuteVolume`, `ApplyPauseVolume`, `ApplySilent`, `AutoStopOutOfRange`, `CalcBiquad`, `CalcDistance`, `CalcLevel`, `CalcLpf`, `CalcMaxDistance`, `CalcOutputScale`, `CalcOutputVolume0`, `CalcOutputVolume1`, `CalcOutputVolume2`, `CalcPan`, `CalcPitch`, `CalcSendAuxA`, `CalcSendAuxB`, `CalcSendAuxC`, `CalcSpan`, `CalcSubMixSendA`, `CalcSubMixSendB`, `CalcVolume`, `GetBiquadType`, `GetChildHandle`, `GetChildVolume`, `GetCurrentVolume`, `GetDataGroupIndex`, `GetDataNumber`, `GetFlags`, `GetMaxDistance`, `GetPlayTime`, `HasActionSet`, `HasLooped`, `HasTriggerSet`, `Initialize`, `IsActive`, `IsActiveFrom`, `IsAutoStop`, `IsFixedPosition`, `IsFlags`, `IsHalfParentVolume`, `IsHold`, `IsLoop`, `IsMuted`, `IsNoPlayList`, `IsOption`, `IsPaused`, `IsWaiting`, `IsPositionVolume`, `IsPrepared`, `IsSlotActive`, `IsStopped`, `HasStarted`, `IsSwitch0`, `IsSwitch1`, `IsSwitch2`, `IsSwitch3`, `IsSwitch4`, `HasSoundSignal`, `IsUseSwitch`, `IsWaitStart`, `Kill`, `KillFrom`, `Mute`, `MuteFrom`, `OffFlags`, `OnFlags`, `Pause`, `Pause2`, `Pause2From`, `PauseFrom`, `PrintStartError`, `ReleaseIfStopped`, `RequestUpdate`, `ResetLooped`, `ResumeMute`, `ResumeMuteFrom`, `ResumePause`, `ResumePause2`, `ResumePause2From`, `ResumePauseFrom`, `SetChildVolume`, `SetFlags`, `SetHold`, `SetOption`, `SetStopped`, `Start`, `StartSound`, `Stop`, `StopFade`, `StopFrom`, `StopNow`, `StopRelease`, `UpdateParam`, `UpdatePositionVolume`, `UpdateVoice`, `WaitStart` |
| `snd::Wind` | `AddElement`, `AddGroup`, `ClearGroup`, `Pause`, `RemoveAllGroups`, `RemoveGroup`, `ResumePause`, `Update`, `UpdateElement` |
| `snd::bgm` | `Create`, `Destroy`, `GetInstance`, `IsPaused`, `SetInstance`, `SetMuteVolume`, `SetVolumeExTimer` |
| `snd::coef::BiQuadCoef` | `SetType` |
| `snd::coef::BiQuadFilter` | `Calc`, `SetCoef` |
| `snd::data` | `LinkVoiceInfo`, `LoadCtrlBgmData`, `LoadDisposData`, `LoadEffectSignalFile`, `LoadEnvData`, `LoadGroupData`, `LoadSoundSignalFile`, `ResetSeqVoiceInfo`, `SetupSeqVoiceInfo`, `ShuffleOrder` |
| `snd::data::SeqVoiceBuffer` | `Set` |
| `snd::data::SlotBuffer` | `Set` |
| `snd::data::VoiceBuffer` | `Merge`, `SetDefaults`, `SetLabels` |
| `snd::effect` | `SetEnvLevel` |
| `snd::env` | `ClearKeepVoices`, `Create`, `Destroy` |
| `snd::envbgm` | `Create`, `Destroy`, `GetInstance`, `SetMuteVolume` |
| `snd::evt` | `RegisterScriptParsers` |
| `snd::evt::Action` | `Execute`, `GetId`, `SetActionSet`, `SetActor`, `SetData`, `SetPos`, `SetSlot`, `SetTag`, `SetVoice`, `Update`, `UpdateTime` |
| `snd::evt::ActionManager` | `Create`, `CreateAction`, `CreateActionSet`, `DestroyAction`, `DestroyActionSet`, `DestroyAllActions`, `DestroyAllActionSets`, `Initialize`, `RegisterTrigger`, `ReleaseAction`, `ReleaseActionSet`, `ResetExecuted`, `ResetParams`, `Update`, `UpdateTime` |
| `snd::evt::ActionSet` | `GetBiquad`, `GetGroupOwner`, `GetLpf`, `GetSendAuxA`, `GetVolume`, `IsVoiceValid`, `PlayVoice`, `PlayVoicePos`, `ResetParams`, `SetActor`, `SetData`, `SetGroupOwner`, `SetPos`, `SetSlot`, `SetTag`, `SetVoice`, `StopVoice`, `Update`, `UpdateTime` |
| `snd::evt::Event` | `CheckStart`, `SetActor`, `SetData`, `SetSlot`, `SetVoice`, `Update` |
| `snd::evt::EventFlag` | `SetName` |
| `snd::evt::IEventAlways` | `Execute`, `IsRepeat` |
| `snd::evt::IScriptParser` | `Parse` |
| `snd::evt::Manager` | `AddScriptParser`, `Create`, `CreateFlag`, `CreateScript`, `DestroyAllEvents`, `DestroyAllFlags`, `DestroyAllScripts`, `DestroyEvent`, `DestroyScript`, `FindScript`, `GetFlag`, `GetFlagIndex`, `GetInstance`, `Initialize`, `Update` |
| `snd::evt::Script` | `AddFunc`, `Assign`, `DestroyFuncs`, `GetLocal`, `GetVar`, `IsRunning`, `Parse`, `ParseArg`, `ParseLine`, `ReadArg`, `ReadToken`, `SetActor`, `SetSlot`, `SetVar`, `SetVoice`, `Start`, `Update` |
| `snd::evt::ScriptFuncIf` | `SetOp` |
| `snd::evt::Trigger` | `AttachAction`, `CleanActions`, `Fire`, `FireOnRelease`, `SetData`, `SetHeight`, `SetId`, `SetPos`, `SetRange`, `SetSlot`, `SetString`, `SetTriggerSet`, `SetVoice`, `Update` |
| `snd::evt::TriggerManager` | `AttachActionSet`, `Collect`, `Create`, `CreateTrigger`, `CreateTriggerSet`, `DestroyAllTriggers`, `DestroyAllTriggerSets`, `DestroyTrigger`, `DestroyTriggerSet`, `GetNearestDistance`, `GetNearestDistanceInBox`, `Initialize`, `ReleaseTrigger`, `ReleaseTriggerSet`, `Update` |
| `snd::evt::TriggerSet` | `AttachActionSet`, `Collect`, `FireOnRelease`, `SetData`, `SetHeight`, `SetId`, `SetPos`, `SetRange`, `SetSlot`, `SetString`, `SetVoice`, `Update` |
| `snd::ff` | `Create`, `Destroy`, `SetInstance` |
| `snd::fnd` | `AbortFull`, `AddPolar`, `Angle`, `CalcCrc32`, `Distance`, `NormalizeAngle`, `Rotate` |
| `snd::fnd::ElfLoader` | `FindQualifiedSymbol`, `FindSymbol`, `Load` |
| `snd::fnd::FastAlloc` | `Alloc`, `Create`, `FreeIndexFirst` |
| `snd::fnd::FastAlloc::List` | `Take` |
| `snd::fnd::StringFind` | `Search` |
| `snd::fx::FFT` | `GetMagnitude`, `Initialize`, `MakeWindow`, `Transform` |
| `snd::fx::FxBase` | `Apply`, `Disable`, `Enable`, `GetAuxBus`, `GetBus`, `GetChannel`, `GetTarget`, `GetType`, `IsAux`, `IsBypassed`, `IsRemovable`, `SetAuxBus`, `SetBus`, `SetBypass`, `UpdateTime` |
| `snd::fx::FxCompressor` | `SetParam` |
| `snd::fx::FxCpuDelay` | `SetParam` |
| `snd::fx::FxCpuI3dl2Reverb` | `SetParam` |
| `snd::fx::FxCpuLightLimiter` | `SetParam` |
| `snd::fx::FxCpuLimiter` | `SetParam` |
| `snd::fx::FxCpuReverb` | `SetParam` |
| `snd::fx::FxDelay` | `SetParam` |
| `snd::fx::FxEQ` | `SetData` |
| `snd::fx::FxFinalMix` | `SetData`, `Start`, `Stop` |
| `snd::fx::FxI3dl2Reverb` | `SetParam` |
| `snd::fx::FxLFE` | `GetCenterVolume`, `GetLfeVolume`, `ResetFilter`, `SetCenterVolume`, `SetFilterParam`, `SetLfeVolume`, `SetMuteOthers` |
| `snd::fx::FxLightLimiter` | `SetParam` |
| `snd::fx::FxMS` | `GetRate`, `ResetFilter`, `SetData`, `SetPeakingEQ`, `SetRate` |
| `snd::fx::FxMSCtrl` | `GetLevel`, `GetRate`, `GetThreshold`, `SetThreshold` |
| `snd::fx::FxMSEQ` | `GetRate`, `ResetFilter`, `SetData`, `SetPeakingEQ`, `SetRate` |
| `snd::fx::FxMultiBridge` | `Add`, `Remove` |
| `snd::fx::FxReverb` | `SetParam` |
| `snd::fx::FxSimpleLimiter` | `GetLevel`, `GetReduction`, `Start`, `Stop` |
| `snd::fx::FxSpeaker` | `GetLevel` |
| `snd::fx::FxSpectrum` | `AddSamples`, `Analyze`, `CalcLevels`, `GetLevels`, `Reset` |
| `snd::fx::FxSurround` | `GetCenterDelay`, `GetFrequency`, `GetFrontDelay`, `GetFrontGain`, `GetGain`, `GetMidGain`, `GetQ`, `GetRearDelay`, `GetRearGain`, `GetSideGain`, `SetCenterDelay`, `SetFrequency`, `SetFrontDelay`, `SetFrontGain`, `SetGain`, `SetMidGain`, `SetQ`, `SetRearDelay`, `SetRearGain`, `SetSideGain`, `Start`, `Stop` |
| `snd::fx::FxVib` | `GetFrequency`, `GetHighGain`, `GetHighLevel`, `GetLowGain`, `GetLowLevel`, `SetCallback`, `SetFilterParam`, `SetHighGain`, `SetLowGain` |
| `snd::fx::FxWaveform` | `ReadSamples` |
| `snd::se` | `KillAll`, `SetVolumeEx` |
| `snd::slot` | `GetLPF`, `SetLPFAll`, `SetLPFEx`, `SetSendAuxAAll`, `SetVolumeAll`, `SetVolumeExAll`, `SetVolumeExExAll` |
| `snd::target::AudioSystem` | `GetInstance` |
| `snd::target::BaseNX` | `AddAddonArchive`, `AddArchive`, `AddGroupFile`, `AllocDataBuffer`, `AllocFxBuffer`, `AppendEffect`, `AppendFinalMixEffect`, `AppendSubMixEffect`, `AttachParametersHook`, `ClearEffect`, `ClearFinalMixEffect`, `ClearSubMixEffect`, `Create`, `CreateSound3DActor`, `CreateSound3DListener`, `CreateSoundHandle`, `CreateSoundVoice`, `CreateStartInfo`, `Destroy`, `DestroySound3DActor`, `DestroySound3DListener`, `DestroySoundHandle`, `DestroySoundVoice`, `DestroyStartInfo`, `DetachParametersHook`, `Finalize`, `FindDataList`, `FreeDataBuffer`, `FreeFxBuffer`, `GetActiveVoiceCount`, `GetAddonArchiveName`, `GetArchiveCount`, `GetArchiveName`, `GetDataBufferFreeSize`, `GetDataBufferSize`, `GetFileAddress`, `GetFrameCount`, `GetFrameTime`, `GetFxBufferFreeSize`, `GetFxBufferSize`, `GetHeapLevel`, `GetInstance`, `GetItemId`, `GetItemIdArchive`, `GetOutputMode`, `GetReleasedMemoryPoolCount`, `GetMaxDistance`, `GetVolumeAt`, `GetSoundHeapFreeSize`, `GetSoundHeapSize`, `GetSwitch0`, `GetSwitch0Address`, `GetSwitch1`, `GetSwitch1Address`, `GetSwitch2`, `GetSwitch2Address`, `GetSwitch3`, `GetSwitch3Address`, `GetSwitch4`, `GetSwitch4Address`, `GetVoiceCountMax`, `HoldSound`, `InitializeSoundSystem`, `IsAddonArchiveOpen`, `IsArchiveOpen`, `IsLoaded`, `IsStreamSound`, `IsSubArchive`, `LoadData`, `LoadHeapLevel`, `LockSoundThread`, `OnPlayerHeapLoadFailed`, `OnSoundFrame`, `OpenArchive`, `PrepareSound`, `RemoveAddonArchive`, `RemoveArchive`, `RemoveEffect`, `RemoveFinalMixEffect`, `RemoveGroupFile`, `RemoveSubMixEffect`, `RunLoadThread`, `RunUpdateThread`, `SetBiquadFilterCallback`, `SetOutputMode`, `SetSonicVelocity`, `SetSound3DEngine`, `SetSwitch0`, `SetSwitch1`, `SetSwitch2`, `SetSwitch3`, `SetSwitch4`, `SetupArchive`, `Sleep`, `Start`, `StartSound`, `Stop`, `UnlockSoundThread`, `Update`, `UpdateFrameTime`, `UpdateVoice` |
| `snd::target::ElfFile` | `FindFunction`, `FindSymbol` |
| `snd::target::File` | `GetData`, `GetSize`, `IsLoaded`, `Load`, `LoadNow`, `Update` |
| `snd::target::FxEQNX` | `UpdateBands` |
| `snd::target::FxFFTNX` | `UpdateEQ` |
| `snd::target::Sound3DActorNX` | `GetPosition`, `GetVelocity`, `ResetPosition`, `SetPosition`, `SetUserParam`, `SetVelocity`, `StartSound` |
| `snd::target::Sound3DListenerNX` | `GetInteriorSize`, `GetMaxVolumeDistance`, `GetUnitDistance`, `SetInteriorSize`, `SetMaxBiquadFilterValue`, `SetMaxVolumeDistance`, `SetSonicVelocity`, `SetUnitDistance`, `UpdateMatrix` |
| `snd::target::SoundHandleNX` | `ApplyPriority`, `Detach`, `GetPlayPosition`, `GetPlayTime`, `HasLooped`, `IsAttached`, `IsHandleAttached`, `IsLoop`, `IsPrepared`, `Mute`, `Pause`, `ResetLooped`, `SetTrackVolume`, `StartPrepared`, `StartTimer`, `Stop`, `Update` |
| `snd::target::SoundVoice` | `Acquire`, `AllocBuffer`, `AppendWaveBuffer`, `FreeBuffer`, `GetPlayedSampleCount`, `GetReleasedWaveBuffer`, `GetWaveBufferCount`, `IsAcquired`, `IsPlaying`, `IsValid`, `Play`, `SetChannelPan`, `SetPan`, `SetVolume`, `Stop` |
| `snd::target::SoundVoiceNX` | `UpdateMixVolume` |
| `snd::target::StartInfoNX` | `AddFlags`, `GetActorPlayerId`, `GetPlayerId`, `GetStartOffset`, `GetUserParamCallback`, `ReadStreamParams`, `ResetFade`, `SetActorPlayerId`, `SetCachedStream`, `SetFlags`, `SetListener`, `SetPlayerId`, `SetStartOffset`, `SetStartOffsetType`, `SetStreamPath`, `SetUserCallback` |
| `snd::wind` | `Create`, `Destroy` |

### System (`sys`)

Classes with functions here that have no type name in the game: `sys::proc::Manager`, `sys::time::Timer`.

| Names | Why |
| --- | --- |
| `sys::fiber::Manager::main` | The step of the system that runs once per frame. The profiler's strings call it `main` for other systems (`gfx->main`, `dbg->main`) |

Variables, named for what the code does with them: `sys::g_Counter`, `sys::g_EmptyObject` (0x7102520580), `sys::g_EmptyObject2` (0x71025114f8), `sys::g_Language`, `sys::g_LanguageCode`, `sys::g_StartText` (0x710251c518), `sys::time::g_TimeManager`.

**Names that say what the function does**

| Scope | Functions |
| --- | --- |
| `sys` | `NotificationMessage`, `NotificationThread` |
| `sys::fiber::(anonymous namespace)` | `FiberMain` |
| `sys::fiber::Fiber` | `OnFinish` |
| `sys::proc::Manager` | `Alloc`, `CreateFunctionChild`, `exec`, `kill`, `release` |
| `sys::proc::Proc` | `exec` |
| `sys::time::Manager` | `Create`, `Update` |
| `sys::time::Timer` | `Update` |

### User interface (`ui`)

Classes with functions here that have no type name in the game: `ui::SceneNode`, `ui::hud::SelectWork`.

| Names | Why |
| --- | --- |
| `ui::hud::Explain::setTexts` | setTexts copies the three labels into the window's strings |
| `ui::hud::Manager::findBind` | findBind (after addBind, `addBind`) builds a std::string from its argument and looks it up in the std::map at Manager+0x100, returning the mapped pointer or null; ui::hud::StatusAPBlink sets bit 2 |
| `ui::hud::Manager::main` | The step of the system that runs once per frame. The profiler's strings call it `main` for other systems (`gfx->main`, `dbg->main`) |
| `ui::hud::Model`: `setCoinDigit`, `setupToFadeScene` | After the ui::model natives that use them (Create, CreateToFadeScene, GetLocatorWorldPos, SetupCoin, OffscreenClip_Translate, GetCaptionCourseName, ShowKeyboard) |
| `ui::hud::NotificationItem::setMessage`; `ui::hud::NotificationNews::setMessage` | After OpenNotification and the layouts "Info_GetItem"/"Info_GetKeyItem" |
| `ui::hud::SelectWork::updateCursorPos` | `s_UISelectWindowData` is the data module's symbol (0x68-byte entries) indexed by the tagged value at 0x9c8 (the battle UnitWork tags); `updateCursorPos` eases the cursor towards base + (offset, -(cursor - top) * 0x9c0) |
| `ui::hud::SetMarioLevel` | After the script function `window::SetMarioLevel` |
| `ui::hud::StatusFlashIsEnd` | After the btl::ui natives StatusFlashWait/StatusFlashIsBusy, StatusAPBlink, StatusWindowCheck |
| `ui::hud::StatusSetText` | After the GameCube winmgr/evt_window (winMgrMain, coin_disp, winMgrHelpMain, winMgrHelpDraw); StatusSetText sets a status bar text node once per new value |
| `ui::hud::StatusWindowMain`; `ui::hud::g_MarioSkillWeapons` (0x7100ecc288) | After the GameCube game's statusWinMain (StatusWindowCheck's sibling) |
| `ui::hud`: `CloseMessage`, `IsMessageClosed`; `ui::hud::s_PartyMessageSuffix`, `ui::hud::s_PartyMessage` | Named after the pm2 natives Close, IsClose, PrintPartyAuto and PrintAddPartyAuto that use them |
| `ui::hud`: `CounterDisp`, `CounterMain`, `HelpDraw`, `IconGetIndex` | After the GameCube winmgr/evt_window (winMgrMain, coin_disp, winMgrHelpMain, winMgrHelpDraw) |
| `ui::hud`: `GetSelectResult`, `PlaySelectDecideSE`, `SelectHelpMain`, `SelectMarioHelp`, `SelectMarioMain`, `SelectPartyHelp`, `SelectPartyMain`, `SelectTitleDisp`, `SetSelectItemHelp` | After the GameCube winmgr (select_comp_type, select_comp_starpiece, select_comp_bteresa, winMgrSelect, select_main, select_disp_party, select_disp_mario, select_disp2) |
| `ui::hud`: `StatusHpDefault`, `StatusHpMario`, `StatusHpParty` | After the animations they play ("Info_Status_HP_DefaultToMAR", "..._MARToParty", "..._PartyToDefault") and the mode each one leaves behind |
| `ui::hud`: `winCompKindBadge`, `winCompKindBadgeReverse`, `winCompKindItem`, `winCompKindItem2`, `winCompKindItemReverse`, `winCompKindItemReverse2`, `winCompMailName`, `winCompMailNameReverse`, `winCompMailOrder`, `winCompMailOrderReverse`, `winCompNameBadge`, `winCompNameBadgeReverse`, `winCompNameItem`, `winCompNameItem2`, `winCompNameItemReverse`, `winCompNameItemReverse2`, `winSortBadgeAiueo`, `winSortBadgeBp`, `winSortBadgeKind`, `winSortBadgeListAiueo`, `winSortBadgeListBp`, `winSortBadgeListKind`, `winSortItemAiueo`, `winSortItemKind`, `winSortKeyAiueo`, `winSortKeyKind`, `winSortLogBadgeAiueo`, `winSortLogBadgeBp`, `winSortLogBadgeKind`, `winSortLogEnemyAiueo`, `winSortLogEnemyNumber`, `winSortLogFoodAiueo`, `winSortLogFoodKind`, `winSortMailAiueo`, `winSortMailOrder` | The list and the order it sorts by |
| `ui::hud`: `winLogBadgeIsListed`, `winLogListCursorDown`, `winLogListSortOpen` | After GameCube win_log.c: the log pages' set-up, open and frame functions winLogListMake and winLogMain call, named by their pages' strings (crystal stars, "Lct_Zoom"/"Arrow_*" of the map, "GSWF_BTL_MONOSIRI_UNITKIND_ENEMY_%s" of the tattle log, "Unit_List_Icon_*" of the badge and recipe lists) |
| `ui::hud`: `winSettingBrightMain`, `winSettingBrightOpen`, `winSettingInit`, `winSettingMain`, `winSettingSetup`, `winSettingTitleBackMain`, `winSettingTitleBackOpen`, `winSettingVibeMain`, `winSettingVibeOpen`, `winSettingVibeTextSet` | After the GameCube win_* names: the settings page's state text, its three windows opened (the strings "Wdw_Setting_Vibe_State", "Wdw_Setting_Bright_State", "MainMenuLog_Setting_TitleBack_Confirm"), the frames winRootMain dispatches by WinWork::settingState, and its reset as the menu opens |
| `ui::SoundSignalTarget`: `createEffectEmitter`, `destroyEffectEmitter`, `getAnimeEndFrame`, `getAnimeFrame`, `getAnimeName`, `getBonePosition`, `getName`, `getPosition`, `isAnimeLooped`, `isDisp`, `isEffect`, `updateBones` | The questions a sound signal asks its target. The targets of the effects, fades, windows and models have the same methods |

Variables, named for what the code does with them: `ui::hud::Caption::s_KeyboardLanguage`, `ui::hud::g_CounterReady`, `ui::hud::g_WinPartyLocators`, `ui::hud::s_CounterDesc`, `ui::hud::s_TabMsgs` (0x7100ed0d78).

**Names that say what the function does**

| Scope | Functions |
| --- | --- |
| `ui` | `SetupTextUI` |
| `ui::Layer` | `attach`, `build`, `createModel`, `finalize`, `findLocator`, `findPartModel`, `findUI`, `getLocatorPos`, `getPartAnimName`, `hideLocator`, `isLoaded`, `isPartAnimEnd`, `load`, `playAnim`, `playPartAnim`, `printText`, `queueAnim`, `removeAnime`, `setAnimEnd`, `setAnimFrame`, `setOnLoaded`, `setPartAnimEnd`, `setPartAnimFrame`, `setPartAnimSpeed`, `setPartText`, `setScissor`, `setTextBox`, `show`, `showLocator`, `update` |
| `ui::Manager` | `findRoot` |
| `ui::SceneNode` | `addUIs` |
| `ui::UI` | `createTextPane` |
| `ui::hud` | `AddMessage`, `ButtonAnimeName`, `ClearMain`, `ContinueMessage`, `EntryMessage`, `EntryMessageWindow`, `FindMessageWindow`, `FindScene2d`, `GetMonosiriAreaIndex`, `GetMonosiriData`, `GetMonosiriDataIndex`, `GetMonosiriMapArea`, `GetMonosiriPlaceIndex`, `GetStatusValues`, `InitMessageWindows`, `IsMonosiriDone`, `MessageDelete`, `MessageMain`, `OpenCounter`, `OpenItemSelectIndexWindow`, `OpenItemSelectWindow`, `OpenSelectWindow`, `ReInitMessageWindows`, `RunItemSelectWindow`, `RunOpenedSelectWindow`, `RunSelectWindow`, `SetAcMasterFlag`, `setLayerText`, `SetMessageTalkPose`, `SetMessageVoice`, `SetMonosiriFlag`, `SetMonosiriPlaceIndex`, `SetPuniText`, `SetStayPose`, `SlotLocator`, `StatusCoinReset`, `StatusIsIdle`, `StatusMapChange`, `StatusPartyHpIconSet`, `StatusReset`, `UpdateMessageWindows`, `winArtChapterMain`, `winArtGalleryOpen`, `winArtGalleryScroll`, `winArtListMain`, `winArtListOpen`, `winArtSeenSet`, `winArtUnitsSet`, `winArtViewExit`, `winArtViewMain`, `winArtViewZoomMain`, `winBadgeBpGauge`, `winBadgeButtonsUpdate`, `winBadgeButtonsUpdateList`, `winBadgeCursorMove`, `winBadgeIsDisabled`, `winBadgeListDisp`, `winBadgeListMain`, `winBadgeListMake`, `winBadgeListRefresh`, `winBadgeOffSe`, `winBadgeOnSe`, `winBadgeUnitSet`, `winBadgeUnitsShow`, `winCalcTextWidth`, `winCanOpen`, `winExplainSet`, `winFadeThinOut`, `winGalleryCursorMove`, `winGetChapter`, `winGetGalleryChapter`, `winGetLocatorPos`, `winItemButtonsUpdate`, `winItemCursorMove`, `winItemCursorOutSe`, `winItemCursorSe`, `winItemGetId`, `winItemListCount`, `winItemListMake`, `winItemListRefresh`, `winItemNumUpdate`, `winItemPush`, `winItemScrollUpdate`, `winItemSlideSe`, `winItemSlideStopSe`, `winItemUnitSet`, `winItemUseClose`, `winItemUseOpen`, `winItemWindowClose`, `winItemWindowOpen`, `winLogArtOpen`, `winLogBadgeListMain`, `winLogBadgeListOpen`, `winLogBadgeListUpdate`, `winLogCursorMove`, `winLogEnemyCursorAnim`, `winLogEnemyCursorSe`, `winLogEnemyInfoUpdate`, `winLogEnemyListMain`, `winLogEnemyListMake`, `winLogEnemyListOpen`, `winLogEnemyListUpdate`, `winLogEnemyPageStart`, `winLogEnemyThumbSet`, `winLogFoodEnabled`, `winLogFoodListMain`, `winLogFoodListOpen`, `winLogFoodListUpdate`, `winLogListCursorAnim`, `winLogListMake`, `winLogListPreviewSet`, `winLogListPreviewShow`, `winLogListScroll`, `winLogListScrollBar`, `winLogListUnitsUpdate`, `winLogListUpdate`, `winLogMapExit`, `winLogMapHideLocator`, `winLogMapMain`, `winLogMapOpen`, `winLogMapScrollSet`, `winLogMapZoomMain`, `winLogMemoOpen`, `winLogMonosiriExit`, `winLogPagesHide`, `winLogSortSe`, `winLogSoundOpen`, `winLogStarStoneCursorUpdate`, `winLogStarStoneMain`, `winLogStarStoneMake`, `winLogStarStoneNameSet`, `winLogStarStoneOpen`, `winLogStarStonePlace`, `winLogStarStoneStart`, `winLogStarStoneVoice`, `winCursorPosSet`, `winLogVoicesStop`, `winLogWindowOut`, `winLugBookOpen`, `winMailClose`, `winMailListScroll`, `winMailListUpdate`, `winMailOpen`, `winMailScroll`, `winMailScrollMax`, `winMailStatesUpdate`, `winMailUnitSelect`, `winMailUnitsHide`, `winMailUnitsSet`, `winMailUnitsUpdate`, `winMailUnreadUpdate`, `winMarioCursorMove`, `winMarioSkillPush`, `winMarioSpAnim`, `winMemoCanScroll`, `winMemoDetailMain`, `winMemoListMain`, `winMemoMain`, `winMemoOpen`, `winMemoPageSet`, `winMemoPagesIn`, `winMemoPagesOut`, `winMemoPrintText`, `winMemoScrollBar`, `winMemoSetup`, `winMemoShineButtonsUpdate`, `winMemoShineChapterComplete`, `winMemoShineListScroll`, `winMemoShineSelect`, `winMemoStarPieceButtonsUpdate`, `winMemoStarPieceChapterComplete`, `winMemoStarPieceListScroll`, `winMemoStarPieceSelect`, `winMemoTextBox`, `winMemoTextHeight`, `winMenuIn`, `winMenuOut`, `winMenuScrollBar`, `winMenuSetText`, `winModelFinalize`, `winModelHide`, `winModelIsLoaded`, `winModelUpdate`, `winOpenFinalize`, `winPartyAcImgOut`, `winPartyChangeButtons`, `winPartyListMake`, `winPartySkillCursor`, `winPartySkillsReset`, `winPlayTypeAnim`, `winScrollBar`, `winSortButtonName`, `winSortCheck`, `winSortClose`, `winSortItemsDone`, `winSortLogEnemyPlace`, `winSoundButtonSelect`, `winSoundButtonsUpdate`, `winSoundChapterCursorMove`, `winSoundChapterMain`, `winSoundGalleryHasNew`, `winSoundGalleryScroll`, `winSoundIsLocked`, `winSoundListMain`, `winSoundListOpen`, `winSoundNewClear`, `winSoundPlayModeChange`, `winSoundTrackChange`, `winSoundTrackPlay`, `winTabInit`, `winTabNext`, `winTabPrev`, `winTabSelect` |
| `ui::hud::(anonymous namespace)` | `SetButtonNumber` |
| `ui::hud::Balloon` | `build`, `open`, `updatePosition` |
| `ui::hud::Caption` | `getCourseName`, `open`, `setMessage` |
| `ui::hud::Explain` | `out`, `updateTexts` |
| `ui::hud::Incoming` | `isBlocked`, `show` |
| `ui::hud::Item` | `close`, `getNotificationKind`, `onNoticeOpened`, `prepare` |
| `ui::hud::Keyboard` | `getInputWord`, `setupToOffScreen` |
| `ui::hud::KpaUI` | `setKey`, `show` |
| `ui::hud::Manager` | `bindTexture`, `clearBinds`, `findTexture`, `getIconTextureName`, `loadFiles`, `loadIconFile`, `openBadgeMenu`, `openItemMenu`, `openJournalMenu`, `openMenu`, `openPartyMenu`, `releaseFiles`, `removeBind`, `reset`, `setIconTexture` |
| `ui::hud::PartySelect` | `collectParty`, `open` |
| `ui::hud::PuniCounter` | `dispNum` |
| `ui::hud::SelectWindow` | `drawRow`, `getAnimName`, `getSeenFlag`, `getTitle`, `hideRows`, `playRowAnim`, `printTitle`, `setArgTitle`, `setSeenFlag`, `setSelectable`, `setSelectValue`, `updateRowSelect`, `updateScrollAnim`, `updateScrollBar` |
| `ui::hud::SelectWork` | `getWindowData` |
| `ui::hud::Selector` | `addRow`, `getButtonSize`, `getChoice`, `getChoiceIndex`, `getRowChoice`, `isButtonAnimEnd`, `playButtonAnim`, `playCancelSE`, `playDecideSE`, `readRow`, `setRowCoins`, `setRowMonte`, `setup`, `startOut`, `updateCursor`, `waitButtonsAnimEnd` |
| `ui::hud::Skip` | `on` |
| `ui::hud::Status` | `itemOn`, `monteOn`, `setupItem`, `shineOn`, `starPieceOn`, `updateTokenCount` |
| `ui::hud::UseItem` | `open`, `playSlotAnim`, `setPartyStatus` |
| `ui::staffcredit` | `StartProcess` |
| `ui::staffcredit::Manager` | `addCredit`, `advance`, `insert`, `load`, `reload`, `setCreditVisible` |

### Utilities (`util`)

Classes with functions here that have no type name in the game: `util::Color4f`, `util::Color4u8`, `util::FastAllocBase::Pool`.

| Names | Why |
| --- | --- |
| `util::TypeDispatcher`: `addfunc_both`, `addfunc_single`, `addtype` | `addfunc_both` is in the type names of its lambdas; `addfunc_single` registers one direction only |

Variables, named for what the code does with them: `util::s_DebugWindowHelp` (0x7102504d00).

**Names that say what the function does**

| Scope | Functions |
| --- | --- |
| `util` | `InitializeHandles`, `Split` |
| `util::Color4f` | `Construct`, `Destruct` |
| `util::Color4u8` | `Construct`, `Destruct` |
| `util::DynamicTuple::DynamicTupleCore` | `Clone`, `Equals`, `Find`, `Get`, `GetCount`, `GetTypeList` |
| `util::FastAllocBase::Pool` | `Initialize` |
| `util::HandleBase` | `set` |
| `util::type_traits::SpecialFunctionsTemplate` | `CopyAssign`, `CopyConstruct`, `Destruct`, `MoveAssign`, `MoveConstruct` |

### World (`wld`)

Classes with functions here that have no type name in the game: `wld::col::HammerHitCheck`, `wld::col::HammerKaitenHitCheck`, `wld::col::HammerSweep`.

| Names | Why |
| --- | --- |
| `wld::base::Model::destroyAnime` | Named after the gmap natives that call or read them (ChangeAnime, DestroyAnime, SetAnimeFrame, GetAnimeSpeed, GetTotalAnimeFrame, WaitAnimeEnd, SetBoundingTypeDynamic) |
| `wld::base::SoundSignalTarget`: `getAnimeEndFrame`, `getAnimeFrame`, `getAnimeName`, `getBonePosition`, `getLightAnimeEndFrame`, `getLightAnimeFrame`, `getName`, `getPosition`, `isAlive`, `isAnimeLooped`, `isDisp`, `isEffect`, `notifyVoice`, `setupPoints`, `updateBones` | The questions a sound signal asks its target. The targets of the effects, fades, windows and models have the same methods |
| `wld::base::State`: `enter`, `exit` | The state machine calls them when it enters and leaves a state. The class names are in the game |
| `wld::g_AtanTable` (0x7100ecbc68) | After the GameCube game's `angleABf`, which this copy of the angle code (own writable table, double-precision rounding) reproduces |
| `wld::GetCamDir` | After GameCube system.c/countdown.c (countDownMain, sincosf, movePos, irand, makeKey, seqGetSeq) whose bodies they match; GetCamDir is the camera's eye-to-target AngleABf (the GetcamDir native calls it) |
| `wld::GetSeq` | After GameCube system.c/countdown.c (countDownMain, sincosf, movePos, irand, makeKey, seqGetSeq) whose bodies they match; GetSeq maps the current scene name to the GameCube sequence numbers |
| `wld::GfxObj::copyCapture` | `initialize` is the RTTI name of the function holding the `$_1`-`$_37` lambdas; `createMemoryPoolSet(Category)` is named by its deleter lambda; the capture buffers' copy lambdas tail-call `copyCapture` |
| `wld::GfxObj::loadSettings` | Named after the gmap natives that call or set them (HideNode, ..., LoadSettings, Exit, ExitEvent, SelectSameLocateLink, GetEntryBeroName, and the Exit flags `disable_no_auto_cinema`, `disable_push_death_group_log`) |
| `wld::Manager::main` | The step of the system that runs once per frame. The profiler's strings call it `main` for other systems (`gfx->main`, `dbg->main`) |
| `wld`: `Atan2`, `CosRad`, `Irand` | After GameCube system.c/countdown.c (countDownMain, sincosf, movePos, irand, makeKey, seqGetSeq) whose bodies they match |

**Variables**

| Name | Address | What it holds |
| --- | --- | --- |
| `wld::g_Manager` | 0x710251c820 | g_Wld again, which nothing else reads |

Other variables, named for what the code does with them: `wld::g_GfxObj` (0x71025250c0), `wld::GfxObj::s_RenderObjNames` (0x71025250c8), `wld::res::g_ResManager` (0x71025250a0).

**Names that say what the function does**

| Scope | Functions |
| --- | --- |
| `wld` | `AddRenderObjName` |
| `wld::GfxObj` | `_refreshScene`, `beginBattle`, `endBattle`, `endFilter`, `finalize`, `resetScene`, `setupMapGfx` |
| `wld::Manager` | `debugMain`, `initialize`, `loadData`, `startGame`, `startStaffCredit` |
| `wld::base` | `InitializeNodeHeaps` |
| `wld::base::Model` | `addObj`, `calc`, `destroy`, `destroyAllAnime`, `getCameraAngle`, `updateShow` |
| `wld::base::StateManager` | `change` |
| `wld::col` | `HitHammerKaitenMesh`, `HitHammerMesh` |
| `wld::col::HammerHitCheck` | `checkScene`, `checkShapes`, `entryMeshHit`, `entryShapeHit`, `sweep` |
| `wld::col::HammerKaitenHitCheck` | `sweepStep` |
| `wld::col::HammerSweep` | `getFrame`, `init` |
| `wld::map::MapBase` | `load`, `loadBattle`, `updateLoad` |
| `wld::mobj::MobjBase` | `setupModel` |
| `wld::res::Manager` | `isLoaded`, `load`, `loadCommon`, `loadNow`, `release`, `unloadCommon` |
| `wld::res::ResElf` | `getType`, `isLoaded`, `load`, `loadNow`, `unload` |
| `wld::res::ResFile` | `getType`, `isLoaded`, `load`, `loadNow`, `unload` |
| `wld::res::ResHandle` | `getAs` |
| `wld::res::ResLight` | `getType`, `isLoaded`, `load`, `loadNow`, `unload` |
| `wld::res::ResModel` | `getType`, `isLoaded`, `load`, `loadNow`, `unload` |
| `wld::res::ResScript` | `getType`, `isLoaded`, `load`, `loadNow`, `unload` |
| `wld::res::ResTexture` | `getType`, `isLoaded`, `load`, `loadNow`, `unload` |

### Battle (`wld::btl`)

Classes with functions here that have no type name in the game: `wld::btl::AudienceItem`, `wld::btl::AudienceMember`, `wld::btl::AudienceWork`, `wld::btl::BattleCamera`, `wld::btl::BattleSetData`, `wld::btl::BattleWork`, `wld::btl::CommandWork`, `wld::btl::StageData`, `wld::btl::StageObject`, `wld::btl::StageWork`.

| Names | Why |
| --- | --- |
| `wld::btl::_check_other_attack_item` | In the style of the GameCube names of its neighbours, such as `_check_status_attack_item` |
| `wld::btl::ac`: `AirGaugeMain`, `AirGaugeResult`, `AirGaugeStop`, `ButtonDownMain`, `ButtonDownResult`, `ButtonDownStop`, `GaugeTiming2Main`, `GaugeTiming2Result`, `GaugeTiming2Stop`, `GaugeTimingMain`, `GaugeTimingResult`, `GaugeTimingStop`, `KeepLeftMain`, `KeepLeftResult`, `KeepLeftStop`, `MonosiriTargetMain`, `MonosiriTargetResult`, `MonosiriTargetStop`, `PendulumCraneTimingMain`, `PendulumCraneTimingResult`, `PendulumCraneTimingStop`, `PowerGaugeLv2Main`, `PowerGaugeLv2Result`, `PowerGaugeLv2Stop`, `PowerGaugeMain`, `PowerGaugeResult`, `PowerGaugeStop`, `RepeatDlyLvMain`, `RepeatDlyLvResult`, `RepeatDlyLvStop`, `RepeatDlyMain`, `RepeatDlyResult`, `RepeatDlyStop`, `ShotMain`, `ShotResult`, `ShotStop`, `ShotTargetMain`, `ShotTargetResult`, `ShotTargetStop`, `SignalTimingMain`, `SignalTimingResult`, `SignalTimingStop`, `TimingAMain`, `TimingAResult`, `TimingAStop`, `TimingWideMain`, `TimingWideResult`, `TimingWideStop` | The three parts of an action command: `Main` runs it, `Result` returns its outcome, `Stop` ends it. The command names are those of the display classes (`UIRepeatDly`, `UIKeepLeft`, ...) |
| `wld::btl::AudienceWork::main`; `wld::btl::BattleWork::main` | The step of the system that runs once per frame. The profiler's strings call it `main` for other systems (`gfx->main`, `dbg->main`) |
| `wld::btl::AudienceWork`: `end`, `findTargetEnemyEx`, `findTargetPlayerEx`, `init`, `perAct`, `pickEmptyCenterSeat` | After the GameCube game's battle_audience.c (BattleAudience_Init/End, BattleAudience_PerAct, BattleAudience_CheckReactionPerPhase, BattleAudienceItemOn, BattleAudience_NoUsedFCHaitiRandCenter |
| `wld::btl::AudienceWork`: `getPPAudienceNumHalf`, `initSound`, `requestTurnEvents`, `runMemberEvent`, `soundNoize`; `wld::btl::StageData::init` | After the GameCube game's battle_audience.c (BattleAudience_Case_Appeal, BattleAudience_GetPPAudienceNum_RL_Sub, BattleAudienceSettingAudience, BattleAudienceDispAudience and DispItem |
| `wld::btl::BattleCamera`: `main`, `moveTo` | After the GameCube game's battleCameraMain, battleCameraMoveTo (same argument order) and btl_camera_set_mode (the btl::camera SetMode native inlines it) |
| `wld::btl::CommandWork::chooseConfuseAct` | Guess: after `GetAndRunConfuseActEvent` |
| `wld::btl::item::state::Bound`: `enter`, `exit`; `wld::btl::item::state::Fall`: `enter`, `exit`; `wld::btl::item::state::Get`: `enter`, `exit`; `wld::btl::item::state::Idle`: `enter`, `exit`; `wld::btl::item::state::Init`: `enter`, `exit`; `wld::btl::item::state::Main`: `enter`, `exit`; `wld::btl::map::state::Idle`: `enter`, `exit`; `wld::btl::map::state::Init`: `enter`, `exit`; `wld::btl::map::state::Main`: `enter`, `exit`; `wld::btl::mobj::state::Idle`: `enter`, `exit`; `wld::btl::mobj::state::Init`: `enter`, `exit`; `wld::btl::mobj::state::Main`: `enter`, `exit`; `wld::btl::unit::state::Idle`: `enter`, `exit`; `wld::btl::unit::state::Init`: `enter`, `exit`; `wld::btl::unit::state::Main`: `enter`, `exit` | The state machine calls them when it enters and leaves a state. The class names are in the game |
| `wld::btl::sac`: `DekaCreateTiming`, `GenkiEnd`, `GenkiWeaponEntry`, `Tess` | After the GameCube game's sac_*.c (create_timing, main_genki, end_genki, weapon_entry, main_muki, tess, scissor_control, scissor_intersection, scissor_cross, main_suki, zubastar_main, zubastar_bomb) and the btl::sac natives that call them |
| `wld::btl::StageNozzleTurn` | After the stage and camera natives (`ClearNozzleTurnEvent`, `_fall_frame_clear`, `ObjectFallCheck`, `NozzleDirTurnCheck`, `SetMode`) |
| `wld::btl::StageWork`: `aftereffect`, `main` | After the GameCube game's BattleStage_NozzleWorkCheck and btlevtcmd_WeaponAftereffect (the Aftereffect native calls the second with the stage work), and BattleWork::main's call of the stage's frame |
| `wld::btl::StartNozzleTurn`; `wld::btl::StageWork`: `closeWall`, `endFog`, `turnFog` | After the script functions they start (`_close_wall_event`, `fog_p_end`/`fog_e_end`/`fog_pe_end`, `_nozzle_turn_event`, `_object_fall_event`) and the handles their results are stored in |
| `wld::btl::ui::g_BreakSlotFlags` (0x7100ee0970) | After OnBreakSlotFlag/CheckBreakSlotFlag, BreakSlotGetBreakTurn, and the scale the damage natives apply to positions |
| `wld::btl::ui::UIEnemyHP::end` | After the btl::ui natives Show/HideAudienceWindow, the flash natives (their animation names), BreakSlotBingOut, Start/EndEnemyHP and IsBingoIn |
| `wld::btl::ui::UIGaugeTiming::start`; `wld::btl::ui::UIGenki::open`; `wld::btl::ui::UIHelpAC::start`; `wld::btl::ui::UIKeepLeft::start`; `wld::btl::ui::UIMonosiriTarget::start`; `wld::btl::ui::UIRepeatDly::start` | After UITimingA::start, which the action command mains call the same way |
| `wld::btl::ui::UILayer`: `changeItemIcon`, `clearFollowAll`, `createScissor`; `wld::btl::ui::UIModel`: `deleteAnime`, `isAnimeLooped`, `isAnimeLoopTiming` | After the btl::ui natives that call them (ChangeAnimeUI, DeleteAnimeUI, IsLoopedAnimeUI, ...) |
| `wld::btl::ui::UILevelUp`: `isEntryCloseEnd`, `isEntryOpenEnd`, `startEntryClose`, `startEntryOpen`, `startSelectMove` | After the btl::seq natives that call them (_fade_entry_close, _lvup_object_select_move, CheckChangePositionEnable) |
| `wld::btl::ui::UIModel`: `enableLocator`, `getLocatorTranslate`, `getLocatorLocalPos`, `hideBone`, `isBoneVisible`, `isLocatorVisible`, `load`, `setLocatorTranslate`, `showBone` | Named by what each does with the locator or bone found by name, after the mapped slots beside them (`createLocator`, `showLocator`) |
| `wld::btl::ui::UIRingCommand::end` | After the natives HealHP, HealFP, DamageHP, AudienceAttackButtonStart/End, RingCommandEnd |
| `wld::btl::unit::boss::bossRampellLasAddData` | It registers data under names that start with `bossRampellLas_` |
| `wld::btl::unit::boss`: `MoamoaExtInit`, `MoamoaExtMain` | After the GameCube game's zakogun_ext_main2/3 (the group1 dispatcher calls them for formations 1 and 2), unit_boss_moamoa.c's moamoa_on, ext_moamoa_init/main and moamoa_set_bodyScale (the init and main are the hooks moamoa_on passes to nannpc::SetupWithCount), and unit_atmic_teresa.c's teresa_ext_init/main (teresa_entry's SetupWithCount hooks) and the bodies of the teresa_wait_breath natives that call them |
| `wld::btl::unit::boss`: `QueenHandInit`, `QueenHandMain` | After the GameCube game's hand_init, hand_main (the hooks shadow_queen_1000 passes to nannpc::SetupWithCount), queen_hp_drain_2_evt (the native that calls it with its context counter) and HandElem, HandAnim, HandWork, hand_data |
| `wld::btl::unit::BTLUNIT`: `getGuardKoura`, `getPrevStatus` | After the natives that use them (`SetRotate`, `GetRotDir`, `CheckPrevStatus`, `GetGuardKouraId`, `GetLandSound`, `GetTalkSound`, `GetDeadSound`, `GetPartsLandSound`) |
| `wld::btl::unit::ClearFollowTarget`; `wld::btl::unit::UNITPARTS`: `changeGroup`, `changePoseCh`, `deletePoseCh` | After the btl::unit natives that are their only callers (`StopSoundSignal`, `SetSoundSignalAddName`, `ClearSoundSignalAddName`, `AnimeChangeGroup`, `AnimeChangePoseCh`, `AnimeDeletePoseCh`, `ClearFollow`) |
| `wld::btl::unit::Model`: `setBakeFadeDstTexture`, `setBakeFadeSrcTexture`, `setDetailTexture`; `wld::btl::unit::UNITPARTS::isSetupReady` | After the btl::unit natives that call them (`WaitSetupReady`, `CheckSetupModel`, `Set*TextureForBattle`, `SetPeraTypeNothing`, `SetDepthWriteTranslucentOpacity`) |
| `wld::btl::unit::party::partyBarrelMakeWeaponTable` | After the other partners' data files and the data names `PARTY_BARREL_BASIC_PARAM`, `unitpartsdata_Party_Barrel` |
| `wld::btl::unit::party`: `partyChristineMakeWeaponTable`, `partyChuchurinaMakeWeaponTable`, `partyClaudaMakeWeaponTable`, `partyNokotarouMakeWeaponTable`, `partyVivianMakeWeaponTable`, `partyYoshiMakeWeaponTable` | They fill the command menu's list with the partner's attacks, like `makeSelectWeaponTable` |
| `wld::btl::unit::SetFollowTarget` | After the GameCube game's battle_disp.c (btlDispEntAnime, _GetStatusPoseType, btlUnitItemDisp, _partsBlurControl) and wld::fld::data::FindModel*; SetFollowTarget after ClearFollowTarget |
| `wld::btl::unit`: `FindModelBattle`, `UnitItemDisp` | After the GameCube game's battle_disp.c (btlDispEntAnime, _GetStatusPoseType, btlUnitItemDisp, _partsBlurControl) and wld::fld::data::FindModel* |
| `wld::btl`: `BtlPadUpdate`, `SearchPoseTable` | After the GameCube battle_pad.c, battle_disp.c, battle_sub.c and mapdrv functions they match: BtlPad_WorkUpdate, searchPoseTbl (33 entries, STATUS_NORMAL fallback), btlDispMain, btlMovePos, intpl_sub, spline_maketable, spline_getvalue |
| `wld::btl`: `GetParty`, `UnitSetup`; `wld::btl::BattleWork`: `checkMajinai`, `consumeReserveItems`, `drop`, `end`, `getPartyKind`, `start` | After the GameCube battle.c functions they match: BattleInit (StateBattle::update passes the pouch's field battle info), the turn-0 setup, BattleEnd (fld::EndBattle), Btl_UnitSetup, BattleGetPartyPtr, BattleTransPartyIdToUnitKind, BattleAfterReactionMain, BattleConsumeReserveItem, BattleMajinaiCheck |
| `wld::btl`: `IsNokotarou`, `MakePhaseEventTable`, `RunBattleEndEvents`, `RunKouraDeleteEvent`; `wld::btl::CommandWork`: `endCommandInput`, `seqEnd`, `seqTurn`, `startCommandInput` | After the GameCube game's battle_seq.c (BattleSequenceManager's stages 0, 1 and 3), the events and strings they run, and IsVivian's twin |

Variables, named for what the code does with them: `wld::btl::CommandWork::s_BonusCoinSoundLowered`, `wld::btl::CommandWork::s_FirstBonusCoin`, `wld::btl::CommandWork::s_LastBonusCoin`, `wld::btl::CommandWork::s_LvupMarioFpRecovered`, `wld::btl::CommandWork::s_LvupMarioHpRecovered`, `wld::btl::CommandWork::s_LvupPartyHpRecovered`, `wld::btl::CommandWork::s_LvupSpRecovered`, `wld::btl::data::g_RegistTable`, `wld::btl::data::g_UnitDataTable`, `wld::btl::data::g_WeaponTable`, `wld::btl::g_BattleWork`, `wld::btl::g_ItemWeaponCookingItem`, `wld::btl::g_PartsPool`, `wld::btl::g_StageScript`, `wld::btl::g_SuperActionWeapons`, `wld::btl::g_UnitPool`, `wld::btl::s_ArenaRuleMessagesLow`, `wld::btl::s_BattleWork` (0x7102555578), `wld::btl::s_NozzleEnemyEvent` (0x71025b3110), `wld::btl::s_NozzlePlayerEvent`, `wld::btl::s_WaitTime` (0x71025b3108), `wld::btl::unit::boss::g_MoamoaChainBones` (0x7100ecbdd8), `wld::btl::unit::boss::s_SatelliteInPath0`, `wld::btl::unit::boss::s_SatelliteOutPath0`, `wld::btl::unit::g_FrameStartTick` (0x7102557b40).

**Names that say what the function does**

| Scope | Functions |
| --- | --- |
| `wld::btl` | `AddAudienceForEnemyLevels`, `BattleACCheckGuardMash`, `BattleACResetGuardResult`, `BattleACResetGuardWait`, `BattleActionCommandGuardMain`, `BattleAttackEndAll`, `BattleDamageSound`, `BattleStatusChangeMsgCheck`, `DecideBattleRewards`, `Finalize`, `Initialize`, `IsVivian`, `MakeDamageSoundExtra`, `MakeDamageSoundName`, `MakeNoDamageSoundName`, `RegistEffectEntry`, `ResetSeqEndWork`, `SetupAudienceKindParams`, `SortVoiceMembers`, `StopCrisisVoices`, `Update` |
| `wld::btl::AudienceItem` | `clear` |
| `wld::btl::AudienceMember` | `clear` |
| `wld::btl::AudienceWork` | `changePhase`, `checkMemberOutOfScreen`, `clear`, `decideThrowItem`, `declareACBad`, `enterFew`, `entry`, `entryPuni`, `fallObject`, `findTargetEnemy`, `findTargetPlayer`, `joy`, `leaveBooing`, `leaveWithEvent`, `mainEvent`, `mainMember`, `mainMemberStatus`, `mainSound`, `pickEmptySeat`, `playVoice`, `refreshVoiceLoops`, `requestEvent`, `resetMember`, `setupMember`, `soundBingoIn`, `soundNoizeStop`, `stepTargetNum` |
| `wld::btl::BattleCamera` | `modeEntry`, `modeHomingParts`, `modeHomingParts2`, `modeHomingUnit`, `modeHomingUnit2`, `modeHomingUnitAudience`, `modeMoveTo`, `modeZoomUnit2` |
| `wld::btl::BattleSetData` | `clear` |
| `wld::btl::BattleWork` | `init`, `onEnterField`, `onExitField`, `updateStatusWindow` |
| `wld::btl::CommandWork` | `cancelWeaponList`, `cancelMultiItemList`, `cancelChangePartyList`, `changeFightingPose2`, `closeWeaponList`, `closeWeaponListAndRing`, `closeRing`, `closeChangePartyList`, `endChangePartyList`, `closeOperationListAndRing`, `endRing`, `endRingKeepAttack`, `isPhaseEnd`, `mainMonosiriList`, `mainWeaponList`, `mainRing`, `mainMultiItemList`, `mainChangePartyList`, `mainOperationList`, `makeACMasterActClassTable`, `makeMonosiriTable`, `openRing`, `openWeaponList`, `seqAct`, `seqFirstAct`, `seqMove`, `seqPhase`, `startAudienceAttack`, `startTargetSelect`, `startTurn`, `waitAllActiveEvtEndEx`, `waitCommandEvent` |
| `wld::btl::StageObject` | `clear` |
| `wld::btl::StageWork` | `end`, `findObject`, `init` |
| `wld::btl::ac` | `TimingASetup` |
| `wld::btl::data` | `AddBattleData`, `AddDefence`, `AddDefenceAttr`, `AddEntryUnit`, `AddMainUnitData`, `AddRegistStatus`, `AddUnitData`, `AddUnitPartsFixData`, `AddWeapon`, `AddWeaponAC`, `FindParamData`, `GetAudienceSetting`, `GetBattleStageData`, `GetDamageFunction`, `GetParamData`, `GetWeapon`, `LoadData`, `LoadDispos`, `LoadDisposForSetupTable`, `LoadMapDispos`, `LoadResources`, `PreloadDispos`, `SetupTables` |
| `wld::btl::effect::Effect` | `calcAnimNow`, `checkEnd`, `deleteAnime`, `destroy`, `disableUpdateOptimize`, `enableLocator`, `enableShadow`, `enableUpdateOptimize`, `findLocator`, `getAnimeEndFrame`, `getAnimeFrame`, `getAnimeName`, `getLocatorTranslate`, `getLocatorLocalPos`, `getType`, `hideBone`, `hideLocator`, `isAnimeLooped`, `isAnimeLoopTiming`, `isBoneVisible`, `isLocatorVisible`, `kill`, `resetUpdateOptimize`, `setAnimeAlpha`, `setDefaultRotateOrder`, `setDisplayTypeLayer`, `setDrawViewLayer`, `setFaceCamera`, `setFollowItem`, `setFollowMobj`, `setFollowParts`, `setFollowUnit`, `setLocatorTranslate`, `setOpaque`, `setShaderParam`, `showBone`, `showLocator`, `updateBehind` |
| `wld::btl::effect::Manager` | `find` |
| `wld::btl::item` | `SetOriginalOpacityFade` |
| `wld::btl::item::Item` | `setup`, `setupModel` |
| `wld::btl::item::Manager` | `entry`, `entryBound` |
| `wld::btl::map::Manager` | `entryStageMobjs` |
| `wld::btl::map::Map` | `init`, `load`, `loadScript`, `setupActions`, `setupScript` |
| `wld::btl::mobj::Manager` | `entry` |
| `wld::btl::mobj::Mobj` | `addOpenSound`, `init`, `setBakeFadeDstTexture`, `setBakeFadeDstTextureFromRes`, `setBakeFadeSrcTexture`, `setBakeFadeSrcTextureFromRes`, `setup` |
| `wld::btl::sac` | `BakuGameEnd`, `BakuGameInit`, `BomzouHide`, `BomzouShow`, `CreateStarModel`, `DekaMain`, `MainStarZubaStar`, `StarControlScissor`, `TankobuHide`, `TankobuShow` |
| `wld::btl::ui` | `DynamicCast` |
| `wld::btl::ui::Manager` | `clearWork`, `createUIs`, `deleteUIs`, `entry`, `getUI`, `release`, `update` |
| `wld::btl::ui::UIAC` | `getAttackText`, `showSuccess` |
| `wld::btl::ui::UIACEffect` | `playInput` |
| `wld::btl::ui::UIAirGauge` | `start` |
| `wld::btl::ui::UIArena` | `start` |
| `wld::btl::ui::UIBakugame` | `start` |
| `wld::btl::ui::UIBase` | `entry`, `getType`, `hide`, `isDeleteRequested`, `isEntried`, `isShow`, `release`, `removeChild`, `requestDelete`, `show` |
| `wld::btl::ui::UIBreakSlot` | `startBingo`, `startMiss` |
| `wld::btl::ui::UIButtonDown` | `start` |
| `wld::btl::ui::UICaption` | `startReceived` |
| `wld::btl::ui::UICommandList` | `end`, `open`, `openChangeParty`, `openChangePartyKeep`, `openMonosiri`, `openMultiItem`, `openOperation`, `updateButtons`, `updateChangeParty`, `updateMonosiri`, `updateMultiItem`, `updateOperation`, `updateScroll`, `updateWeapon` |
| `wld::btl::ui::UIDamage` | `damageFP`, `getFreeNumber` |
| `wld::btl::ui::UIDeka` | `start` |
| `wld::btl::ui::UIEnemyName` | `createLayouts`, `end`, `startSelect` |
| `wld::btl::ui::UIGaugeTiming2` | `start` |
| `wld::btl::ui::UIGuard` | `start` |
| `wld::btl::ui::UILayer` | `load`, `loadFront`, `loadModel`, `setFollowLocator`, `setTextLines`, `setTextUpTo` |
| `wld::btl::ui::UILevelUp` | `selectBP`, `selectFP`, `selectHP` |
| `wld::btl::ui::UIMessage` | `announce`, `isOpen` |
| `wld::btl::ui::UIModel` | `calcAnimNow`, `changeMaterialTexture`, `createModel`, `disableUpdateOptimize`, `enableShadow`, `enableUpdateOptimize`, `findLocator`, `getAnimeEndFrame`, `getAnimeFrame`, `getAnimeName`, `getModel`, `hideLocator`, `loadFront`, `loadLayout`, `setAnimeAlpha`, `setDefaultRotateOrder`, `setDisplayTypeLayer`, `setOpaque`, `setShaderParam`, `showLocator` |
| `wld::btl::ui::UIMonosiriView` | `open` |
| `wld::btl::ui::UIMuki` | `end`, `start` |
| `wld::btl::ui::UIPendulumCraneTiming` | `start` |
| `wld::btl::ui::UIPowerGauge` | `start` |
| `wld::btl::ui::UIPowerGaugeLv2` | `start` |
| `wld::btl::ui::UIRepeatDlyLv` | `start` |
| `wld::btl::ui::UIResultStarPoint` | `endBonus`, `endResult`, `startBonus`, `startResult`, `updateEnd`, `updateStars`, `updateState` |
| `wld::btl::ui::UIRingCommand` | `close`, `endKeepPinch`, `hidePinch`, `open`, `reopen`, `updateClose`, `updateOpen` |
| `wld::btl::ui::UIScissor` | `open` |
| `wld::btl::ui::UIShot` | `start` |
| `wld::btl::ui::UIShotTarget` | `start` |
| `wld::btl::ui::UISignalTiming` | `start` |
| `wld::btl::ui::UIStatusIcon` | `resetIcons`, `updateIcons` |
| `wld::btl::ui::UITimingA` | `start` |
| `wld::btl::ui::UITimingWide` | `start` |
| `wld::btl::ui::UIUpDown` | `entryMark` |
| `wld::btl::ui::UIZubastar` | `start` |
| `wld::btl::unit` | `BattleUnitDelete`, `BattleUnitEntry`, `ChangeStayPose`, `GetSoundSignalName`, `GetUsableItem`, `HasEventFunction`, `IsRunningEvent`, `KillEvent`, `LoadItemScript`, `LoadSubScript`, `ReleaseSubScript`, `RunEvent`, `RunRecoverFpEvent`, `RunRecoverHpEvent`, `RunUnitEvent`, `StopItemScript`, `StopSubScript` |
| `wld::btl::unit::BTLUNIT` | `changeDefaultPose`, `changePose`, `changePoseType`, `clearDispStatus`, `disp`, `equipItems`, `getDispStatus`, `isDispStatus`, `playSePos`, `resetMoveCount`, `runDamageEvent`, `setDispStatus`, `startDamageEvent`, `startPhaseEvent`, `stopAllEvents` |
| `wld::btl::unit::Model` | `enableShadow`, `init` |
| `wld::btl::unit::ModelManager` | `entry`, `find` |
| `wld::btl::unit::UNITPARTS` | `changePoseAutoBlend`, `changePoseType`, `changePoseTypeForce`, `changePoseTypeForceHold`, `changeTalkPose`, `playSePos`, `playSeVecPos`, `setBakeFadeDstTexture`, `setBakeFadeSrcTexture`, `setPoseSpeedRate`, `soundSignalMain` |
| `wld::btl::unit::boss` | `FindZakoGroup`, `QueenHandSmallRecoveryEvt`, `StartSatelliteMove`, `UpdateSatelliteMove`, `ZakogunExtInitCommon` |
| `wld::btl::unit::enemy` | `BarriernOutSplineTableSet`, `BorodoDropItem`, `FakerMarioLoadParam`, `FakerMarioSaveParam` |
| `wld::btl::unit::mario` | `MarioDictionary` |
| `wld::btl::unit::party` | `ChristineDictionary`, `ChristineGetTattle`, `ChuchurinaMonoCaptureEvent`, `ChuchurinaMonoOff`, `VivianHideEnd`, `VivianHideStart` |

### Cameras (`wld::cam`)

Classes with functions here that have no type name in the game: `wld::cam::CharacterBlend`, `wld::cam::Listener`, `wld::cam::RoadCamera`.

| Names | Why |
| --- | --- |
| `wld::cam::Manager`: `periodState`, `popState`, `pushState`, `revertState` | Named after the PushState_*, PopState_*, RevertState_* and PeriodState_* natives that call them, and after what the shared tail does |

**Names that say what the function does**

| Scope | Functions |
| --- | --- |
| `wld::cam` | `CalcSwingRate`, `collisionGroup`, `collisionPlayModels`, `GetDirRight`, `getParamValue` |
| `wld::cam::CharacterBlend` | `update` |
| `wld::cam::Listener` | `update` |
| `wld::cam::MainCamera` | `beginAnim`, `copyState`, `endAnim`, `reset` |
| `wld::cam::Manager` | `checkAnim`, `playAnim`, `reset`, `setChangeMove`, `updateAnim` |
| `wld::cam::RoadCamera` | `calc`, `copyState`, `reset` |
| `wld::cam::RoadData` | `forEachCurve`, `forEachPlayModel`, `hitCurve` |
| `wld::cam::Shift` | `calc`, `getValue`, `reset` |
| `wld::cam::StaticTarget` | `getChr`, `getOffsetY`, `getOffsetZ`, `getPos`, `getRaisedPos` |

### Characters (`wld::chr`)

Classes with functions here that have no type name in the game: `wld::chr::Access`, `wld::chr::ActionScripts`, `wld::chr::Bound`, `wld::chr::Direction`, `wld::chr::EmotionBalloon`, `wld::chr::Footprints`, `wld::chr::GroundRing`, `wld::chr::HitFaceBounds`, `wld::chr::HitFaceHitList`, `wld::chr::HitFaceSelection`, `wld::chr::HitObj`, `wld::chr::Jump`, `wld::chr::ModelSet`, `wld::chr::PrBase`, `wld::chr::ResSlot`, `wld::chr::Ride`, `wld::chr::RiderScope`, `wld::chr::ScriptFunc`, `wld::chr::SlitModelCtrl`, `wld::chr::StyleMode`, `wld::chr::SyncBones`, `wld::chr::SyncBones::Bone`, `wld::chr::Tail`, `wld::chr::TalkAnim`, `wld::chr::Wind`.

| Names | Why |
| --- | --- |
| `wld::chr::Chr`: `bikkuri`, `hatena` | After the natives `chr::Bikkuri*` and `Hatena*` that call them with a frame count and view type 0 to 3 (normal, upside down, deferred, front, after the native suffixes) and then play `SE_SYS_Exclamation` or `SE_SYS_Question` |

**Variables**

| Name | Address | What it holds |
| --- | --- | --- |
| `wld::chr::s_FlipSideAngle` |  | Direction::m_TargetAngle on each side, for the types that flip (calcNormal) |
| `wld::chr::s_TurnDir` |  | Which way the angle goes round from one side to another: 1 downward, -1 upward |

Other variables, named for what the code does with them: `wld::chr::g_KeyFieldHolder`, `wld::chr::s_FootprintsData`, `wld::chr::s_WindChara`, `wld::chr::s_WindNone`, `wld::chr::s_WindRotX`, `wld::chr::s_WindRotZ`.

**Names that say what the function does**

| Scope | Functions |
| --- | --- |
| `wld::chr` | `CheckWallSegments`, `CollectModelFaces`, `CollectSceneFaces`, `DynamicCast`, `EnablePeraShadow`, `FindModelName`, `FindTreeNode`, `ForEachModel`, `GetFieldHandle`, `GetManagerHandle`, `GetSlopeAngle`, `IsEqual`, `JoinName`, `PushOutOfWalls`, `ReplaceMapTexture`, `ResolveStep`, `ResolveWalls`, `SetFaceTriangle`, `SetupAfterReflection`, `SetupItemAfterReflection`, `SetupMapTextures`, `SweepProbeFaces`, `SweepProbes`, `TestBoxTriangle` |
| `wld::chr::Access` | `update` |
| `wld::chr::ActionScripts` | `releaseEnded`, `request`, `reset`, `run`, `start`, `stop` |
| `wld::chr::Bound` | `start`, `update` |
| `wld::chr::Chr` | `applyDir`, `applyRideMtx`, `applySystemFlag`, `changeMotion`, `checkHit`, `clearHouseOut`, `correctOverlap`, `correctOverlapParty`, `entryEffect`, `entryEffectAtPos`, `entryFootstepEffect`, `fitHitSizeToModel`, `forEachModelLoads`, `getAnimeEndFrame`, `getCameraAngle`, `getCameraSideVec`, `getCenterX`, `getCenterY`, `getCenterZ`, `getChrType`, `getCollisionMask`, `getFaceAngle`, `getFollowDepth`, `getHitOffsetY`, `getHitOffsetZ`, `getId`, `getKeyControl`, `getLocatorPos`, `getMainAnimeEndFrame`, `getMainAnimeLooped`, `getMotionAnimeName`, `getPos`, `getPosX`, `getPosY`, `getPosZ`, `hasTalkAnime`, `hide`, `isActive`, `isAnimeLoopTiming`, `isBeginSlitMode`, `isCheckMapAdhere`, `isCheckMapWaterSurface`, `isCheckToHitMap`, `isCheckToHitMapLower`, `isCheckToHitMapSide`, `isCheckToHitMapUpper`, `isEndSlitMode`, `isFalling`, `isGrounded`, `isHidden`, `isHouseOut`, `isModeDirLeft`, `isParty`, `isPlayer`, `isRollMode`, `isSeparateHammerHit`, `isSlitMode`, `isVisible`, `isWalkSpeed`, `onAnimeEvent`, `onEncount`, `onEvent`, `onPosSet`, `onUpdateAttached`, `onUpdateBegin`, `playInSE`, `playJumpSE`, `playLanding`, `playLandingSE`, `playMaterialEffect`, `playMaterialSE`, `playOutSE`, `refreshHitShape`, `remove`, `selectBackModel`, `selectNoBackModel`, `setDirFromCamera`, `setGroundPart`, `setHitSize`, `setSeparateHammerHit`, `setupAccessShape`, `setupHitObj`, `setWorkCount`, `show`, `startTalk`, `startTalkLoop`, `update`, `updateAnimeSignals`, `updateAttached`, `updateBefore`, `updateBomBreath`, `updateFollowChain`, `updateFootstepSE`, `updateHit`, `updateHitAfter`, `updateHitChr`, `updateHitShapeMtx`, `updateModel`, `updateModelPlacement`, `updateMove`, `updatePlayerActionCount`, `updatePosition`, `updateRide`, `updateSignalEffect` |
| `wld::chr::Direction` | `calc3D`, `calcFixFront`, `calcHaveBackModel`, `calcNoFlip`, `calcNormal`, `calcNothing`, `calcSide`, `isLeft`, `isPeraEnd`, `isTargetLeft`, `update`, `updateFlip` |
| `wld::chr::EmotionBalloon` | `start` |
| `wld::chr::Footprints` | `init`, `update`, `updateHit` |
| `wld::chr::GroundRing` | `check` |
| `wld::chr::HandleIterator` | `get` |
| `wld::chr::HandleList` | `addRef`, `release` |
| `wld::chr::HitFaceBounds` | `checkFace`, `testBox` |
| `wld::chr::HitFaceHitList` | `add`, `calcPush`, `sweepSphere` |
| `wld::chr::HitFaceSelection` | `selectFloors`, `selectWalls` |
| `wld::chr::HitObj` | `begin`, `checkHead`, `checkHeadBump`, `checkMeshPassThrough`, `collectNearFaces`, `resolveGround`, `updateProbes`, `updateRidePos`, `walk` |
| `wld::chr::Jump` | `calcHeight`, `skipTo` |
| `wld::chr::Manager` | `drawDebugName`, `drawDebugState`, `getChrList`, `isDebugDrawRange`, `isDebugDrawTarget`, `remove`, `updateBefore` |
| `wld::chr::ModelCtrl` | `changeObjAnime`, `changesObj`, `findAnime`, `hasAltBackModels`, `hasAltModel`, `hasBackModel`, `hasMotion`, `hasNoBackModel`, `reload`, `request`, `resetTexture`, `setFlip`, `setMotion`, `setup` |
| `wld::chr::ModelSet` | `applyTextures`, `build`, `copyExtraTextures`, `isDone`, `load`, `requestTexture` |
| `wld::chr::Param` | `addHitChr` |
| `wld::chr::PeraCalculator_DotMode` | `calc`, `getFlipDir`, `getFlipRate`, `getTurnRate` |
| `wld::chr::PeraCalculator_Hammer` | `calc`, `getAngle`, `getFlipDir`, `getFlipRate`, `getTurnRate` |
| `wld::chr::PeraCalculator_HaveBackModel` | `calc`, `getAngle`, `getFlipDir`, `getFlipRate`, `getSide`, `getTurnRate`, `reset` |
| `wld::chr::PeraCalculator_NoFlip` | `calc`, `getFlipDir`, `getFlipRate`, `getTurnRate` |
| `wld::chr::PeraCalculator_NoFlip_ForPeraDirCheck` | `calc`, `getFlipRate`, `getSide`, `getTurnRate` |
| `wld::chr::PeraCalculator_Normal` | `calc`, `getFlipDir`, `getFlipRate`, `getTurnRate` |
| `wld::chr::PeraCalculator_PaperMode` | `calc`, `getFlipRate`, `getTurnRate` |
| `wld::chr::PrBase` | `calc`, `entry` |
| `wld::chr::ResSlot` | `isReady` |
| `wld::chr::Ride` | `apply`, `attach`, `detach`, `getMtx`, `isFlipped`, `update` |
| `wld::chr::RiderScope` | `hasRiders`, `updateRiders` |
| `wld::chr::ScriptFunc` | `set` |
| `wld::chr::SlitModelCtrl` | `replayAnime`, `setAnime`, `setAnimeEnabled`, `setMode`, `update`, `useDotTexture` |
| `wld::chr::StyleMode` | `update` |
| `wld::chr::SyncBones` | `setup`, `update`, `updateVisible` |
| `wld::chr::SyncBones::Bone` | `calc` |
| `wld::chr::Tail` | `update` |
| `wld::chr::TalkAnim` | `cancel`, `start`, `startLoop`, `update` |
| `wld::chr::Target` | `getChr`, `getOffsetY`, `getOffsetZ`, `getRaisedPos` |
| `wld::chr::Wind` | `setRotType`, `update` |
| `wld::chr::pera_model` | `ForEachPeraChara` |

### Field (`wld::fld`)

Classes with functions here that have no type name in the game: `wld::fld::SystemEvent`, `wld::fld::item::Item::Vanish`, `wld::fld::party::Affect`, `wld::fld::party::Trace`, `wld::fld::player::Hammer`, `wld::fld::player::PlayerKey`, `wld::fld::player::PlayerParam`, `wld::fld::player::RollWork`, `wld::fld::player::StickSpin`, `wld::fld::player::StopWait`.

| Names | Why |
| --- | --- |
| `wld::fld::cases::any_unique::any_ptr::type` | The `type` of the standard `any`, which this class imitates |
| `wld::fld::cases::Check_Dokan`: `_checkDown`, `_checkSide`; `wld::fld::cases::ObjCheck::_checkAccess` | After the RTTI's `_isHit`: from the balloon calls and the pipe kinds ("土管：下", "土管：横") |
| `wld::fld::col::Manager::findHitShape` | findHitShape returns the name (string_view) of the map's OBB/AABB whose name holds the keyword and contains a point (the player's speed and stick code); addBoundingSphere is AddBoundingBox's sphere twin |
| `wld::fld::data::SetupData` | They read the tables of the world's data modules and count their entries (the symbols `wld::fld::data::s_*` and `k*Num`) |
| `wld::fld::gmap::GmapHandle::toChrHandle`; `wld::fld::item::ItemHandle::toChrHandle`; `wld::fld::mobj::MobjHandle::toChrHandle`; `wld::fld::npc::NpcHandle::toChrHandle`; `wld::fld::party::PartyHandle::toChrHandle`; `wld::fld::player::PlayerHandle::toChrHandle` | The same object as a character handle |
| `wld::fld::item::GetData` | Named after the item natives that read the record the lookup returns (`GetLabelName`, `GetPrice`, `GetMontePrice`, `IsStatField`, `GetNeedBP`) |
| `wld::fld::Manager`: `cacheLoad`, `getElf` | After the natives that use them: fs::DisableCpuBoost sets the byte |
| `wld::fld::maplink::Manager`: `exit`, `exitEvent` | Named after the gmap natives that call or set them (HideNode, ..., LoadSettings, Exit, ExitEvent, SelectSameLocateLink, GetEntryBeroName, and the Exit flags `disable_no_auto_cinema`, `disable_push_death_group_log`) |
| `wld::fld::mobj::Mobj::runExit` | The counterpart of runInit/runMain for the script function "exit" |
| `wld::fld::nannpc::SetupWithCount` | It does what the GameCube game's `extEntry` does |
| `wld::fld::npc::Npc::setBattleSetIdDirect` | Named after the npc natives that set or read them |
| `wld::fld::party::Party::restart` | party::Restart(Handle) and Restart(Handle, string) call it with the stop name ("#no_name" when unnamed) |
| `wld::fld::party::Party`: `callParty`, `startStayEvent` | Named after the script functions they run |
| `wld::fld::player::EdgeCross` | A copy of `math::Vec3::Cross` for the test of floor edges |
| `wld::fld::player::Manager::DebugInfo`: `GetGroup`, `GetName` | The two texts of a list of tuning values; both are empty here |
| `wld::fld::player::Player`: `startPartyBye`, `startPartyByeImmediate`, `startPartyHello`, `startStayEvent` | After the scripts they start: "player_stay", "party::system_party_hello", "party::system_party_bye" and "party::system_party_bye_immediate" |
| `wld::fld::player::Player`: `startPartyHelloImmediate`, `startTogeFall` | After the scripts they start: "party::system_party_hello_immediate" (which `damage` starts for a Paper-mode partner), and "damage::toge::callback_func" as the "<name>_fall" context of the system control's damage |
| `wld::fld::player::state::PlaneMode::Params`: `GetGroup`, `GetName` | After collision::dbg::DebugFlag's two util::Property slots |
| `wld::fld::player`: `StateNameAirDown`, `StateNameAirUp`, `StateNameBeginRollMode`, `StateNameBeginShipMode`, `StateNameBeginSlitMode`, `StateNameDamage`, `StateNameEndRollMode`, `StateNameEndShipMode`, `StateNameEndSlitMode`, `StateNameFall`, `StateNameHammer`, `StateNameHammerKaiten`, `StateNameHammerKaitenSwing`, `StateNameHipAttack`, `StateNameIdle`, `StateNameInit`, `StateNameJabaraGrab`, `StateNameJabaraHitFall`, `StateNameJabaraJump`, `StateNameJump`, `StateNameKnockBack`, `StateNameKoopaBreath`, `StateNameOtoto`, `StateNamePartyAbility`, `StateNamePlaneMode`, `StateNameRun`, `StateNameStay`, `StateNameStop`, `StateNameStyleChange`, `StateNameWalk`, `StateNameWaterDown`, `StateNameWaterUp`, `StateNameYoshiFlying` | The word after `StateName` is the string the function returns |
| `wld::fld::sentai::puni::g_FrameCount` | `m_GetFuncForMobjEvent` (0x1040) holds the `as::ContextHandle` created by `Item::runGetFuncForMobj`; `g_FrameCount` counts the frames of `mri::UpdatePuniCallback`; its low bit is the side `puni::Manager::move` tests |
| `wld::fld::StateIdle`: `enter`, `exit`; `wld::fld::gmap::state::Idle`: `enter`, `exit`; `wld::fld::gmap::state::Init`: `enter`, `exit`; `wld::fld::gmap::state::Main`: `enter`, `exit`; `wld::fld::gmap::state::Prepare`: `enter`, `exit` | The state machine calls them when it enters and leaves a state. The class names are in the game |

**Variables**

| Name | Address | What it holds |
| --- | --- | --- |
| `wld::fld::g_IsInBattle` | 0x7102545650 | Set for the length of a battle, from the moment the field enters it |
| `wld::fld::s_BattleNpcHandles` | 0x7102578e88 | Built by the static initializer and read by nothing that remains |

Other variables, named for what the code does with them: `wld::fld::g_ExitFiber` (0x7102578e80), `wld::fld::maplink::s_DebugLink` (0x7100ed6250), `wld::fld::nannpc::s_GundanWaitAnime`, `wld::fld::nannpc::s_SuifuBasePos`, `wld::fld::nannpc::s_SuifuWaitAnime`, `wld::fld::party::g_PartyNames`, `wld::fld::player::Player::s_HammerHeadPos`.

**Names that say what the function does**

| Scope | Functions |
| --- | --- |
| `wld::fld` | `ClearNpcGroup`, `EndBattle`, `LoadNpcModel` |
| `wld::fld::Manager` | `cacheLoadMapData`, `changeState`, `clearNpcGroups`, `clearSwitchGroups`, `disposEffects`, `disposMap`, `enterMap`, `exitMap`, `finalize`, `isBattle`, `isMapLoading`, `loadBattleSetup`, `loadMapData`, `loadMapMessage`, `loadModels`, `loadNextMap`, `loadScripts`, `pushDeathGroupLog`, `recordMapChange`, `releaseMap`, `releaseMapData`, `releaseMapModels`, `setup`, `setupMap`, `setupViewerMap`, `update`, `updateFade`, `updateLate` |
| `wld::fld::SystemEvent` | `run` |
| `wld::fld::cases::(anonymous namespace)` | `DefaultCallback` |
| `wld::fld::cases::Check_Access` | `check`, `onCancel`, `onEntry`, `onUncancel`, `run`, `ShowBalloon` |
| `wld::fld::cases::Check_Bero` | `check`, `onCancel`, `onEntry`, `onUncancel` |
| `wld::fld::cases::Check_CallMenu` | `check` |
| `wld::fld::cases::Check_CallParty` | `check` |
| `wld::fld::cases::Check_CrossObjCenterX` | `check`, `run` |
| `wld::fld::cases::Check_DbgTest` | `check` |
| `wld::fld::cases::Check_Dokan` | `check` |
| `wld::fld::cases::Check_Door` | `check`, `onEntry` |
| `wld::fld::cases::Check_HitObjAreaIn` | `check`, `onEntry` |
| `wld::fld::cases::Check_HitObjAreaOut` | `check`, `onEntry` |
| `wld::fld::cases::Check_HitObjPushMsec` | `check` |
| `wld::fld::cases::Check_HitObjRelease` | `check`, `run` |
| `wld::fld::cases::Check_HitObjTrigger` | `check`, `run` |
| `wld::fld::cases::Check_NpcOtherTalk` | `check` |
| `wld::fld::cases::Check_VariableIsTrue` | `check`, `run` |
| `wld::fld::cases::Check_VariableIsTrue::Param` | `setGetter` |
| `wld::fld::cases::Manager` | `cancel`, `checkPlayer`, `entry`, `initialize`, `uncancel` |
| `wld::fld::cases::Obj` | `checkChr`, `checkPlayer`, `reset`, `run` |
| `wld::fld::col::Manager` | `addBoundingSphere`, `clear`, `finalize`, `findAttribute` |
| `wld::fld::data` | `ClearShineFlags`, `ClearStarpieceFlags`, `FindAobjData`, `FindMobjData`, `FindModelGobj`, `FindModelItem`, `FindModelMobj`, `FindModelNpc`, `FindModelPlayer`, `FindNpcData`, `FindPartyData`, `GetAreaIndex`, `GetCurrentAreaIndex`, `GetDataNum`, `GetGalleryArt`, `GetGalleryArtCount`, `GetGallerySound`, `GetGallerySoundCount`, `GetIconFile`, `GetItemData`, `GetItemIndex`, `GetItemTable`, `GetMessageValue`, `GetShineCount`, `GetShineGotCount`, `GetShopItemCount`, `GetShopPrice`, `GetStarpieceGotCount`, `IsAcMasterOpen`, `IsShineAllGot`, `IsStarpieceAllGot` |
| `wld::fld::gmap` | `FindMapData` |
| `wld::fld::gmap::Gmap` | `getNodeWorldMtx`, `getNodeWorldPos`, `hideNodeTree`, `init`, `showNodeTree` |
| `wld::fld::gmap::Manager` | `create`, `find`, `getGmap` |
| `wld::fld::item` | `Find`, `GetCollectedFlag`, `GetItemType`, `GetType`, `MakeDisposGetFlag`, `SetCollected`, `UseItem` |
| `wld::fld::item::HandleList` | `getBack`, `getBackHandle`, `getFront`, `getFrontHandle` |
| `wld::fld::item::Item` | `changeState`, `getItem`, `moveEscapeBound`, `moveForward`, `runGetEvent`, `setBoundJump`, `setDirAwayFromPlayer`, `setEntryJump`, `setEscapeJump`, `setup` |
| `wld::fld::item::Item::Vanish` | `update` |
| `wld::fld::item::Manager` | `clearUseEvents`, `entry`, `getAction`, `isDisposGot` |
| `wld::fld::item::action::IconAction` | `canGet`, `hasGetEvent`, `isGettable`, `isHeld`, `onEntry`, `onGet`, `onGetFailed`, `onSetup`, `onUpdate`, `playGetSE`, `setupModel`, `setupStatus`, `startGet` |
| `wld::fld::item::action::KeyItemAction` | `canGet`, `isGettable`, `isHeld`, `onEntry`, `onGetFailed`, `startGet` |
| `wld::fld::item::action::PouchAction` | `canGet`, `isGettable`, `isHeld`, `onEntry`, `onGetFailed`, `playGetSE`, `startGet` |
| `wld::fld::maplink` | `FindMapLinks` |
| `wld::fld::maplink::LinkNode` | `clear`, `copy`, `getDirection`, `getTypeOutOfLine` |
| `wld::fld::maplink::Manager` | `disposPlayer`, `enterEvent`, `getExitFadeOut`, `getGoalPos`, `getLinkType`, `getNextFadeIn`, `getPos`, `load`, `loadCommon`, `loadScript`, `placePlayer`, `reset`, `setEnterLink`, `start`, `startExit`, `update` |
| `wld::fld::maplink::ctrl` | `ExitByCase` |
| `wld::fld::maplink::ctrl::CtrlBase` | `entry`, `setupEnter`, `setupExit` |
| `wld::fld::mobj` | `Find`, `HasFunction`, `RunFirstFunction` |
| `wld::fld::mobj::HandleList` | `getBack`, `getBackHandle`, `getFront`, `getFrontHandle` |
| `wld::fld::mobj::Manager` | `runExit` |
| `wld::fld::mobj::Mobj` | `addItemLct`, `canReact`, `drawDebugInfo`, `getItemSet`, `holdScripts`, `init`, `onActivate`, `onDeactivate`, `onSetup`, `releaseScripts`, `runAction`, `runInit`, `runMain` |
| `wld::fld::nannpc` | `AddNpc`, `CompareSort`, `GetEntryAnimeFrame`, `InitPoses`, `Main`, `ReleaseWithCount`, `ResetEntryAnime`, `Separate`, `SetAnimeTable`, `SetEntryAnimePlay`, `SetNFlag`, `Setup`, `Sort`, `Update`, `UpdateWithAnime` |
| `wld::fld::npc` | `AddHammerHitPart`, `CalcViewAngle`, `DrawArea`, `DrawView`, `IsAccessedByPlayer`, `IsFindPlayer`, `IsInsideArea`, `IsInsideView`, `IsLostPlayer`, `IsSameBattleSet`, `SetScriptFunc` |
| `wld::fld::npc::HandleList` | `getBack`, `getBackHandle`, `getFront`, `getFrontHandle` |
| `wld::fld::npc::Manager` | `entry`, `entryBattle`, `find`, `getNpcList`, `onBattleEnd`, `setBattleResult` |
| `wld::fld::npc::Npc` | `addChild`, `changeState`, `entry`, `getActionPrevInfo`, `nextProwlPoint`, `pauseMainAction`, `removeChild`, `resumeMainAction`, `runRangeActionEnter`, `runRangeActionLeave`, `selectBattleSet`, `setBattleGroup`, `setTalkEvent`, `stopActionsForTalk`, `switchDefault`, `updateFreeFall` |
| `wld::fld::party` | `CheckWallBetween`, `IsHintFlagSet`, `IsUnsafeGround`, `LoadHintData`, `SelectHint`, `StartHintCommand` |
| `wld::fld::party::Affect` | `start`, `stop`, `update` |
| `wld::fld::party::HandleList` | `getBack`, `getBackHandle`, `getFront`, `getFrontHandle` |
| `wld::fld::party::Manager` | `canStartAbility`, `checkCancelAction`, `create`, `entryPouchParty`, `find`, `getActivePartyList`, `isInCloudWind`, `isInCloudWindFix`, `updateLast` |
| `wld::fld::party::Party` | `canBeCalled`, `changeState`, `checkFollowJump`, `checkSlitMode`, `checkStep`, `getExtension`, `init`, `isFarFromTarget`, `isFallingWhileFollowing`, `isOutOfScreen`, `isStateReady`, `postCollisionCommon`, `resetFollow`, `returnToTarget`, `runAction`, `separateFrom`, `setup`, `startAction`, `stop`, `updateAbility` |
| `wld::fld::party::Trace` | `add`, `pop` |
| `wld::fld::player` | `CancelAccess`, `EmitGobjItem`, `FindLocator`, `GetRollSpeedParams`, `InitMoveWork`, `IsBadRecoverPos`, `IsInAccessShape`, `IsAccessHidden`, `PlayAttackFxSE` |
| `wld::fld::player::Hammer` | `reset` |
| `wld::fld::player::Manager` | `create`, `encountStop`, `entry`, `find`, `getPlayer` |
| `wld::fld::player::Player` | `applyEntryMode`, `canAct`, `checkEdge`, `checkEdgeGround`, `damage`, `endHammer`, `getDamageEvent`, `getHammerHeadPos`, `getMoveSpeedMax`, `getMoveStickAngle`, `init`, `isCountedFall`, `isEnableEncount`, `isEnableMenu`, `isEnablePartyAbility`, `isEnableQuickMenu`, `isEnableShortcut1`, `isEnableShortcut2`, `isEnableShortcut3`, `isEnableShortcut4`, `isEnableStatusShow`, `isFalling`, `isFree`, `isJabaraGrabAll`, `isLowPriorityStop`, `isMoonGravity`, `isOtotoEdge`, `isStartPartyAbility`, `playHammerHitEffect`, `setSlitEnterAnime`, `setSubModelAnime`, `setupStyle`, `startAbyssFall`, `startLavaFall`, `startWaterFall`, `updateHammerDir`, `updateHammerHit`, `updateKoopa2DHit`, `updatePosHistory` |
| `wld::fld::player::PlayerKey` | `update` |
| `wld::fld::player::PlayerParam` | `canAccess`, `cancelYAccess`, `entryAccess`, `hasAccess`, `isAccessHit`, `isActionBalloon`, `requestAccess`, `requestYAccess`, `reset`, `update`, `updateAccessWait`, `updateBalloon`, `updateYAccess` |
| `wld::fld::player::PlayerStateManager` | `canBeginSlitMode`, `canEndRollMode`, `canEndSlitMode`, `canHammerHitEffect`, `checkArea`, `checkGroundChange`, `checkModeChange`, `endHammerKaitenImmediate`, `endJabaraGrabImmediate`, `endJabaraJumpImmediate`, `endPlaneModeImmediate`, `endRollModeImmediate`, `endShipModeImmediate`, `endSlitModeImmediate`, `getStickLevel`, `isStartHammer`, `isStartHipAttack`, `isStartJump`, `postCollisionCommon`, `setStyleChange`, `setSwimJumpData`, `updateAirStick`, `updateGroundMove`, `updateHeight`, `updateJumpData`, `updateMoveLevel`, `updateMoveSpeed`, `updateStick`, `updateStickDir`, `updateStickMove` |
| `wld::fld::player::RollWork` | `finish`, `follow`, `isLeft`, `move`, `reset`, `setDir`, `updateEnd`, `updateLct`, `updateSpeed` |
| `wld::fld::player::StickSpin` | `update` |
| `wld::fld::player::StopWait` | `requestStop`, `restart`, `update` |
| `wld::fld::player::state::KoopaBreath` | `reset` |
| `wld::fld::sentai::puni::Manager` | `buildLines`, `checkFloor`, `checkHit`, `fall`, `findLevel`, `isOutsideQuad`, `move`, `RotateEuler`, `takeNearest`, `turn` |
