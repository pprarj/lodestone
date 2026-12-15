// Papyrus.cpp
// Lodestone - Shared SKSE framework
//
// Implementation of the native registration dispatcher.
//
// Phase 16 - Stage B.1 / B.2

#include "Papyrus.h"

#include "ActorPerks.h"
#include "AnimationEventTimes.h"
#include "BookFramework.h"
#include "CameraFOV.h"
#include "CastTime.h"
#include "CinematicCamera.h"
#include "ChordClaim.h"
#include "ChannelInfo.h"
#include "Detection.h"
#include "DetectionRead.h"
#include "EffectDescription.h"
#include "EquipVeto.h"
#include "Incapacitation.h"
#include "MagicScaling.h"
#include "MagicWrite.h"
#include "MenuPrompt.h"
#include "PerkPoints.h"
#include "PluginInfo.h"
#include "Portrait.h"
#include "SkillMessage.h"
#include "SpellRead.h"
#include "SpellTomes.h"
#include "Translation.h"
#include "WebUIBridge.h"

namespace Lodestone::Core::Papyrus
{
	bool Register(RE::BSScript::IVirtualMachine* a_vm)
	{
		if (!a_vm) {
			spdlog::error("Papyrus: null VM handed to Register - no natives available.");
			return false;
		}

		bool ok = true;

		// --- Module registration list ---
		// Stage C appends one line per module here:
		//   ok &= ActorValues::RegisterFuncs(a_vm);    // C.4 - actor values
		ok &= PluginInfo::RegisterFuncs(a_vm);
		ok &= CastTime::RegisterFuncs(a_vm);       // C.1/L0 - cast time
		ok &= BookFramework::RegisterFuncs(a_vm);  // C.2/L1 - book text
		ok &= SpellTomes::RegisterFuncs(a_vm);     // C.3/L2 - spell tomes
		ok &= MagicScaling::RegisterFuncs(a_vm);   // L3 - magic scaling
		ok &= Detection::RegisterFuncs(a_vm);      // L-A - detection scaling
		ok &= DetectionRead::RegisterFuncs(a_vm);  // L-B1/L-B1b - detection reading
		ok &= ChannelInfo::RegisterFuncs(a_vm);    // L0 - channel diagnostics
		ok &= Incapacitation::RegisterFuncs(a_vm); // Hook A - managed knockout
		ok &= EquipVeto::RegisterFuncs(a_vm);      // 1.16.0 - equip veto
		ok &= WebUIBridge::RegisterFuncs(a_vm);     // 1.17.0 - web UI bridge
		ok &= EffectDescription::RegisterFuncs(a_vm); // L-F2 - magic effect description
		ok &= SpellRead::RegisterFuncs(a_vm);         // L-F3 - spell batch readers
		ok &= MenuPrompt::RegisterFuncs(a_vm);        // L-U8 - on-screen player prompts
		ok &= Translation::RegisterFuncs(a_vm);       // L-T2 - translation key resolution
		ok &= ChordClaim::RegisterFuncs(a_vm);        // L-H1 - claimed key chords
		ok &= PerkPoints::RegisterFuncs(a_vm);        // L-P1 - perk points and trees
		ok &= ActorPerks::RegisterFuncs(a_vm);        // L-P2 - perks on an actor instance
		ok &= SkillMessage::RegisterFuncs(a_vm);      // L-N1 - skill increase HUD message
		ok &= MagicWrite::RegisterFuncs(a_vm);        // L-F5 - rewrite existing spells and effects
		ok &= CinematicCamera::RegisterFuncs(a_vm);   // L-C1 - cinematic camera approach
		ok &= Portrait::RegisterFuncs(a_vm);          // L-P4 - player portrait (latent)
		ok &= AnimationEventTimes::RegisterFuncs(a_vm); // L-W2 - player animation event times
		ok &= CameraFOV::RegisterFuncs(a_vm);           // L-C3 - camera field of view

		if (ok) {
			spdlog::info("Papyrus: all modules registered.");
		} else {
			spdlog::error("Papyrus: one or more modules failed to register.");
		}

		return ok;
	}
}
