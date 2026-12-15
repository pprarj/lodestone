// CameraFOV.cpp
// Lodestone - Shared SKSE framework
//
// Module: CameraFOV (Core) - see CameraFOV.h for why it exists.
//
// THE RANGE. A value outside 1-179 degrees, or no camera singleton yet, comes
// back as 0.0 so the caller falls back to its own source. The console command
// "fov" clamps to 160, so a value it set is always inside the range.
//
// THE LOG. One info line per native on its first call after each load of a
// save or new game, with the value and the runtime; never one per call, since
// a script may ask every frame it draws.
//
// Phase L-C3

#include "CameraFOV.h"

namespace Lodestone::Core::CameraFOV
{
	namespace
	{
		constexpr float kMin = 1.0f;
		constexpr float kMax = 179.0f;

		std::atomic<bool> g_loggedFirst{ false };
		std::atomic<bool> g_loggedWorld{ false };

		const char* RuntimeName()
		{
			return REL::Module::IsVR() ? "VR" : (REL::Module::IsAE() ? "AE" : "SE");
		}

		// a_first: true for firstPersonFOV, false for worldFOV.
		// a_raw receives what the member holds (NaN with no camera).
		float Read(bool a_first, float& a_raw)
		{
			a_raw = std::numeric_limits<float>::quiet_NaN();
			auto* cam = RE::PlayerCamera::GetSingleton();
			if (!cam) {
				return 0.0f;
			}
			const auto& data = cam->GetRuntimeData2();
			a_raw = a_first ? data.firstPersonFOV : data.worldFOV;
			if (!(a_raw >= kMin && a_raw <= kMax)) {
				return 0.0f;
			}
			return a_raw;
		}

		float Answer(bool a_first)
		{
			try {
				float      raw = 0.0f;
				const auto value = Read(a_first, raw);
				auto&      logged = a_first ? g_loggedFirst : g_loggedWorld;
				if (!logged.exchange(true, std::memory_order_acq_rel)) {
					const char* name = a_first ? "GetFirstPersonFOV" : "GetWorldFOV";
					if (std::isnan(raw)) {
						spdlog::info("CameraFOV: {} first call this load -> 0.0 (no PlayerCamera; runtime {}).", name,
							RuntimeName());
					} else if (value == 0.0f) {
						spdlog::info("CameraFOV: {} first call this load -> 0.0 (camera holds {:.3f}, outside 1-179; "
									 "runtime {}).",
							name, raw, RuntimeName());
					} else {
						spdlog::info("CameraFOV: {} first call this load -> {:.3f} (runtime {}).", name, value,
							RuntimeName());
					}
				}
				return value;
			} catch (...) {
				return 0.0f;
			}
		}

		// Lodestone.GetFirstPersonFOV() -> Float, degrees; 0.0 when unknown.
		float GetFirstPersonFOV(RE::StaticFunctionTag*)
		{
			return Answer(true);
		}

		// Lodestone.GetWorldFOV() -> Float, degrees; 0.0 when unknown.
		float GetWorldFOV(RE::StaticFunctionTag*)
		{
			return Answer(false);
		}
	}

	void HandleSKSEMessage(SKSE::MessagingInterface::Message* a_msg)
	{
		if (!a_msg) {
			return;
		}
		if (a_msg->type == SKSE::MessagingInterface::kPostLoadGame ||
			a_msg->type == SKSE::MessagingInterface::kNewGame) {
			g_loggedFirst.store(false, std::memory_order_release);
			g_loggedWorld.store(false, std::memory_order_release);
		}
	}

	bool RegisterFuncs(RE::BSScript::IVirtualMachine* a_vm)
	{
		if (!a_vm) {
			spdlog::error("CameraFOV: null VM, cannot register natives.");
			return false;
		}

		a_vm->RegisterFunction("GetFirstPersonFOV", "Lodestone", GetFirstPersonFOV, true);
		a_vm->RegisterFunction("GetWorldFOV", "Lodestone", GetWorldFOV, true);

		spdlog::info("CameraFOV: natives registered (GetFirstPersonFOV, GetWorldFOV).");
		return true;
	}
}
