// CameraFOV.h
// Lodestone - Shared SKSE framework
//
// Module: CameraFOV (Core)
// The two field of view numbers the player camera holds, read from the engine
// object, for a script that projects something onto the screen.
//
// WHY THIS EXISTS. The vanilla Camera.psc declares GetWorldFieldOfView and
// GetFirstPersonFieldOfView, but no SKSE build binds them, and the INI settings
// fDefaultWorldFOV:Display / fDefault1stPersonFOV:Display are what the game
// started with, not necessarily what the camera holds now.
//
// WHAT IS READ. PlayerCamera::worldFOV and PlayerCamera::firstPersonFOV,
// through CommonLib's per-runtime accessor (GetRuntimeData2: 0x13C on SE/AE,
// 0x158 on VR). Read only; nothing here writes a field of view.
//
// THE NATIVES DO NOT WAIT FOR A FRAME. Each reads one aligned float that the
// main thread writes; a read from the VM thread sees either the old or the new
// value, never a torn one. Registered callable from tasklets.
//
// Papyrus-facing script: Lodestone.psc
//
// Phase L-C3

#pragma once

namespace Lodestone::Core::CameraFOV
{
	// kPostLoadGame and kNewGame re-arm the one log line per native per load.
	// Call for every message.
	void HandleSKSEMessage(SKSE::MessagingInterface::Message* a_msg);

	// Registers GetFirstPersonFOV and GetWorldFOV on the "Lodestone" script.
	// Returns false if the VM is null.
	bool RegisterFuncs(RE::BSScript::IVirtualMachine* a_vm);
}
