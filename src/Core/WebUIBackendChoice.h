// WebUIBackendChoice.h
// Lodestone - Shared SKSE framework
//
// Which web UI backend a session uses, as a function of two things only: what
// Lodestone.ini asked for, and which backends answered. WebUIBridge.cpp calls it
// once, from Resolve(), and writes the log line from what it returns.
//
// WHY A SEPARATE FILE. The choice is the one decision every consumer of the
// bridge inherits without asking, and a wrong answer turns a panel off for
// everyone with no error anywhere. Kept apart from the bridge, it has no engine
// header and no state, so the DEV bench compiles this file on its own and what
// it tests is exactly what the DLL runs.
//
// THE RULES, in the order they are applied:
//   - Empty or "auto" (any case): the first available backend in the order the
//     caller passes. The others that answered are reported as also present.
//   - A name the order knows (any case): that backend if it is available, and
//     nothing otherwise. A forced backend never falls through to another one -
//     "force this one" is not "prefer this one".
//   - "MeridianUI": Meridian UI support was removed in 1.64.0. The choice goes
//     back to automatic and the caller says why, in its own warning.
//   - Any other name: automatic, with a warning. A typo must not turn the
//     panel off.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace Lodestone::Core::WebUIBackendChoice
{
	// One backend as the chooser sees it: the name Lodestone.ini uses for it,
	// and whether it answered.
	struct Candidate
	{
		std::string_view name;
		bool             available = false;
	};

	enum class Mode : std::uint8_t
	{
		Auto,             // empty, "auto", or a name that fell back to auto
		Forced,           // a known name, honoured
		ForcedAbsent,     // a known name whose backend did not answer
	};

	enum class Note : std::uint8_t
	{
		None,
		UnknownName,      // fell back to auto: the name is not one this version knows
		RemovedName,      // fell back to auto: the name is MeridianUI
	};

	// What the chooser decided. Indices are into the order the caller passed.
	struct Result
	{
		// The chosen backend, or kNone.
		std::size_t chosen = kNone;
		Mode        mode   = Mode::Auto;
		Note        note   = Note::None;

		// Bit i set: backend i answered and was not chosen. Only filled in Auto
		// mode, where there was a contest to report; up to 32 backends.
		std::uint32_t alsoPresent = 0;

		static constexpr std::size_t kNone = static_cast<std::size_t>(-1);
	};

	// The name the removed backend went by in Lodestone.ini.
	inline constexpr std::string_view kRemovedName = "MeridianUI";

	// ASCII case-insensitive equality. Lodestone.ini values are ASCII.
	inline bool EqualsNoCase(std::string_view a_left, std::string_view a_right) noexcept
	{
		if (a_left.size() != a_right.size()) {
			return false;
		}
		for (std::size_t i = 0; i < a_left.size(); ++i) {
			auto l = static_cast<unsigned char>(a_left[i]);
			auto r = static_cast<unsigned char>(a_right[i]);
			if (l >= 'A' && l <= 'Z') {
				l = static_cast<unsigned char>(l - 'A' + 'a');
			}
			if (r >= 'A' && r <= 'Z') {
				r = static_cast<unsigned char>(r - 'A' + 'a');
			}
			if (l != r) {
				return false;
			}
		}
		return true;
	}

	// The choice. a_order is the walk order; a_count of them, at most 32.
	inline Result Choose(std::string_view a_requested, const Candidate* a_order, std::size_t a_count) noexcept
	{
		Result result;

		if (!a_requested.empty() && !EqualsNoCase(a_requested, "auto")) {
			for (std::size_t i = 0; i < a_count; ++i) {
				if (EqualsNoCase(a_requested, a_order[i].name)) {
					if (a_order[i].available) {
						result.chosen = i;
						result.mode   = Mode::Forced;
					} else {
						result.mode = Mode::ForcedAbsent;
					}
					return result;
				}
			}

			result.note = EqualsNoCase(a_requested, kRemovedName) ? Note::RemovedName : Note::UnknownName;
		}

		for (std::size_t i = 0; i < a_count && i < 32; ++i) {
			if (!a_order[i].available) {
				continue;
			}
			if (result.chosen == Result::kNone) {
				result.chosen = i;
			} else {
				result.alsoPresent |= (std::uint32_t{ 1 } << i);
			}
		}

		return result;
	}
}
