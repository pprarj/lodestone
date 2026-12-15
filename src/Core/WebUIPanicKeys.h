// WebUIPanicKeys.h
// Lodestone - Shared SKSE framework
//
// The reader for WebUIPanicKeys in Lodestone.ini - the chord that takes the mouse
// and keyboard back from a focused WebUI view.
//
// SHARED, AND ONLY THE READER IS. Both backends honour the same setting, with
// the same parser and the same default, so a player sets it once and it works
// whichever backend the session picked. What each backend DOES with the chord is
// its own and differs on purpose: Prisma watches for it with an input sink of
// Lodestone's, Magelight with a poll of the keyboard state, because no input
// sink sees a key while Magelight holds UI mode. Both only ever release. See the
// two backend files.
//
// It moved here in 1.27.0 from the backend that first had it, removed in 1.64.0
// with Meridian UI support. The owner name each caller passes is the prefix of
// the lines this writes.

#pragma once

#include <cstdint>

namespace Lodestone::Core::WebUIPanicKeys
{
	// Two RE::BSKeyboardDevice::Keys scan codes. Order does not matter: the chord
	// is complete when both are down, whichever went down first.
	struct Chord
	{
		std::uint32_t first;
		std::uint32_t second;
	};

	// The chord, read from Lodestone.ini on the first call and remembered after.
	//
	// GAME THREAD ONLY. Both callers are there already, and a lock would guard a
	// read that happens once per process.
	//
	// a_owner prefixes the lines this writes - "PrismaUIBackend" or
	// "MagelightUIBackend". Only one backend is active per session, so only one
	// owner ever asks, and the lines are written once, on the call that actually
	// reads.
	//
	// An absent value is the default Ctrl+Backspace and says nothing. An
	// unreadable one is the default too, and says so at warning level, because a
	// player who tried to set this and got the default needs to know.
	Chord Get(const char* a_owner);
}
