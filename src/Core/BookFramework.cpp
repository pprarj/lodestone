// BookFramework.cpp
// Lodestone - Shared SKSE framework
//
// Production implementation of the dynamic book-text capability (Stage C.2). See
// BookFramework.h for the contract, the design rationale, and the persistence and
// validation notes.
//
// This SUPERSEDES the Part 1.5 trace (a passive MenuOpenCloseEvent sink that only
// logged book opens). That trace answered where dynamic book text has to be
// injected - the display path, because the game's book-open function takes the
// page text as a raw BSString the record cannot hold. Its implementation is in git
// history. Production hooks that function directly.
//
// Text lookup, conversion and debug logging are guarded. Native forwarding stays
// outside that handler so an exception from the original cannot cause a retry.
//
// Phase L1 - Stage C.2

#include "BookFramework.h"

#include <safetyhook.hpp>

#include <cstddef>
#include <limits>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

namespace Lodestone::Core::BookFramework
{
	namespace
	{
		// -------------------------------------------------------------------
		// The text store - book FormID -> runtime text
		//
		// Written by the natives (on a Papyrus VM thread), read by the hook (on the
		// game thread), so it is guarded by a mutex. Book opens are infrequent
		// (nothing like the per-cast volume CastTime sees), so a lock on the open
		// path costs nothing that matters.
		//
		// Empty store / no entry for a book => passthrough, vanilla text. That is
		// the same silent degradation CastTime has: "no text set" reads like
		// "plugin not installed".
		//
		// Session-scoped: not serialized to the save. The consumer re-establishes a
		// book's text after load (see BookFramework.h - PERSISTENCE).
		// -------------------------------------------------------------------
		std::unordered_map<RE::FormID, std::string> g_bookText;
		std::mutex                                  g_bookTextLock;

		// Copies a book's stored text out under the lock. Returns false when the
		// book has none (the caller then leaves the vanilla text alone).
		bool LookupText(RE::FormID a_book, std::string& a_out)
		{
			std::lock_guard<std::mutex> lock(g_bookTextLock);
			auto it = g_bookText.find(a_book);
			if (it == g_bookText.end()) {
				return false;
			}
			a_out = it->second;
			return true;
		}

		// debug: per-open lines are absent from a Release build, since Log.cpp
		// caps the level at info when NDEBUG is defined.
		bool ShouldLogOpens()
		{
			auto* logger = spdlog::default_logger_raw();
			return logger && logger->should_log(spdlog::level::debug);
		}

		// The inline hook object owns the original; call it through this.
		SafetyHookInline g_openBookHook{};

		// -------------------------------------------------------------------
		// Hook: the game's book-open function (behind BookMenu::OpenMenu_Impl)
		//
		// The page text arrives as the first argument, a raw BSString. If the book
		// has stored text, we hand the original the stored string instead; otherwise
		// we pass the argument through unchanged. The original is called exactly
		// once on every path, so a book with no stored text - or any failure here -
		// opens exactly as vanilla would.
		//
		// The first eight arguments mirror BookMenu::OpenMenu_Impl. BSString caps at
		// 64 KB (its size field is 16-bit); that is the engine's own limit on book
		// text, not one this module adds. Reserve the terminator so BSString's 16-bit
		// length increment cannot wrap.
		//
		// VALIDATED IN GAME. Two things were unproven here, not one: the address
		// did not come from the shipped headers, and with eight arguments the
		// signature was itself a claim. Both were settled by a log-only pass:
		//
		//   OPEN '2920, First Seed, v3'   (0x0001ACE5) ref=0x00000000 10189 chars
		//                                 scale=0.44 defaultPos=false
		//   OPEN 'The Seed'               (0x0001ACFA) ref=0x00000000  6961 chars
		//                                 scale=0.59 defaultPos=false
		//   OPEN 'The Cabin in the Woods' (0x000EF638) ref=0x0300910A  3682 chars
		//                                 scale=1.00 defaultPos=true
		//
		// The description argument held real book markup ("[pagebreak]<p
		// align=\"center\">...") for every one, which is the first argument
		// confirming itself. The strongest evidence is the third: `ref` came back
		// null for both books opened from the inventory and populated for the one
		// opened from a world reference - so an argument in the middle of the list
		// behaves the way the header says it should. That is the whole signature
		// being confirmed, not just its first slot. That pass ran on SE/AE.
		//
		// VR: THE NINTH ARGUMENT. On VR the same function takes a ninth argument,
		// which the thunk receives as SceneArgs and forwards unchanged. This module
		// never reads or dereferences it, and nothing in the hook may.
		//
		// Settled by disassembly of SkyrimVR.exe 1.4.15 (the native at the VR
		// address of ID 50122): all three of its callers write the ninth stack
		// slot before the call, and the function loads it, takes a reference on
		// it, keeps it in a global until the next book opens (releasing the
		// previous one there), and when it is not null uses its world transform in
		// place of the position, rotation and scale arguments. The same function in
		// SE 1.6.1170 (ID 51053) is never passed a ninth slot by its callers and
		// never reads one. So on VR an eight-argument hook leaves the engine to
		// reference-count and later release whatever is left in that stack slot.
		//
		// Seen in play on SkyrimVR 1.4.15, with stored text on two vanilla books:
		// with the eight-argument hook no book opened from the inventory, one
		// opened once from the world, and after that none opened again, while the
		// page-turn prompt stayed on screen; with the ninth argument forwarded,
		// both books opened with their stored text from the inventory and from the
		// world. On SE 1.6.1170 this code was played again and books open with
		// stored and vanilla text as before.
		// -------------------------------------------------------------------
		struct OpenBookMenuHook
		{
			static constexpr std::size_t kMaxTextLength = (std::numeric_limits<RE::BSString::size_type>::max)() - 1;

			template <class... SceneArgs>
			static void thunk(const RE::BSString& a_description, const RE::ExtraDataList* a_extraList,
				RE::TESObjectREFR* a_ref, RE::TESObjectBOOK* a_book, const RE::NiPoint3& a_pos,
				const RE::NiMatrix3& a_rot, float a_scale, bool a_useDefaultPos, SceneArgs... a_sceneArgs)
			{
				const RE::BSString* desc = &a_description;
				std::optional<RE::BSString> replacement;

				try {
					if (a_book) {
						std::string text;
						if (LookupText(a_book->GetFormID(), text)) {
							if (text.size() > kMaxTextLength) {
								spdlog::warn("BookFramework: stored text for 0x{:08X} exceeds {} bytes; using vanilla text.",
									a_book->GetFormID(), kMaxTextLength);
							} else {
								// Construct in place: BSString move assignment does not release its old buffer.
								desc = &replacement.emplace(std::string_view{ text });

								if (ShouldLogOpens()) {
									const char* name = a_book->GetName();
									spdlog::debug("BookFramework: serving stored text for '{}' (0x{:08X}), {} chars.",
										(name && *name) ? name : "<unnamed>",
										a_book->GetFormID(),
										text.size());
								}
							}
						}
					}
				} catch (...) {
					// Never take the game down over book text. Fall back to vanilla.
					desc = &a_description;
				}

				g_openBookHook.call<void, const RE::BSString&, const RE::ExtraDataList*, RE::TESObjectREFR*,
					RE::TESObjectBOOK*, const RE::NiPoint3&, const RE::NiMatrix3&, float, bool, SceneArgs...>(
					*desc, a_extraList, a_ref, a_book, a_pos, a_rot, a_scale, a_useDefaultPos, a_sceneArgs...);
			}
		};

		// -------------------------------------------------------------------
		// Natives
		//
		// Error convention (Stage B.3): failure by return value, never by throwing.
		// A null Book yields false (Bool) or "" (String).
		// -------------------------------------------------------------------

		// Lodestone.SetBookText(Book, String) -> Bool
		// Replaces the stored text for a book. Shown next time the book opens.
		bool SetBookText(RE::StaticFunctionTag*, RE::TESObjectBOOK* a_book, RE::BSFixedString a_text)
		{
			if (!a_book) {
				spdlog::warn("BookFramework: SetBookText got a None book - ignored.");
				return false;
			}

			std::lock_guard<std::mutex> lock(g_bookTextLock);
			g_bookText[a_book->GetFormID()] = a_text.c_str() ? a_text.c_str() : "";
			return true;
		}

		// Lodestone.AppendBookText(Book, String) -> Bool
		// Appends to the stored text for a book, starting a new entry if none yet.
		bool AppendBookText(RE::StaticFunctionTag*, RE::TESObjectBOOK* a_book, RE::BSFixedString a_text)
		{
			if (!a_book) {
				spdlog::warn("BookFramework: AppendBookText got a None book - ignored.");
				return false;
			}

			if (a_text.c_str()) {
				std::lock_guard<std::mutex> lock(g_bookTextLock);
				g_bookText[a_book->GetFormID()] += a_text.c_str();
			}
			return true;
		}

		// Lodestone.ClearBookText(Book) -> Bool
		// Drops the stored text for a book; it reverts to its record text.
		bool ClearBookText(RE::StaticFunctionTag*, RE::TESObjectBOOK* a_book)
		{
			if (!a_book) {
				spdlog::warn("BookFramework: ClearBookText got a None book - ignored.");
				return false;
			}

			std::lock_guard<std::mutex> lock(g_bookTextLock);
			g_bookText.erase(a_book->GetFormID());
			return true;
		}

		// Lodestone.GetBookText(Book) -> String
		// Reads back the stored text, or "" if the book has none. Session-scoped -
		// after a load, a book reads back "" until the consumer re-sets it.
		RE::BSFixedString GetBookText(RE::StaticFunctionTag*, RE::TESObjectBOOK* a_book)
		{
			if (!a_book) {
				return RE::BSFixedString("");
			}

			std::lock_guard<std::mutex> lock(g_bookTextLock);
			auto it = g_bookText.find(a_book->GetFormID());
			return RE::BSFixedString(it != g_bookText.end() ? it->second.c_str() : "");
		}
	}

	bool RegisterFuncs(RE::BSScript::IVirtualMachine* a_vm)
	{
		if (!a_vm) {
			spdlog::error("BookFramework: null VM, cannot register natives.");
			return false;
		}

		// Registered on the "Lodestone" script, so consumers call them as
		// Lodestone.SetBookText(book, text), etc.
		a_vm->RegisterFunction("SetBookText", "Lodestone", SetBookText);
		a_vm->RegisterFunction("AppendBookText", "Lodestone", AppendBookText);
		a_vm->RegisterFunction("ClearBookText", "Lodestone", ClearBookText);
		a_vm->RegisterFunction("GetBookText", "Lodestone", GetBookText);

		spdlog::info("BookFramework: natives registered (SetBookText, AppendBookText, ClearBookText, GetBookText).");
		return true;
	}

	void Install()
	{
		try {
			// The native function behind BookMenu::OpenMenu_Impl. The ID is not in the
			// shipped headers; it is taken from the CommonLibSSE-NG source and was
			// confirmed in game (see the hook comment above).
			REL::Relocation<std::uintptr_t> target{ REL::RelocationID(50122, 51053) };

			// The guard that used to stand here is gone, along with the branch hook
			// it protected. It refused to install because the first byte here is
			// 0x40 - a REX prefix, an ordinary function prologue - which is what
			// proved in game that this address is a function body and not a call
			// site. Trampoline::write_branch cannot detour a body.
			//
			// BookMenu::OpenBookMenu is a static function, so there is no vtable
			// slot to swap either. An inline hook is the right instrument:
			// SafetyHook relocates the displaced prologue and suspends other
			// threads while patching.
			//
			// Select the exact native signature before installing the inline hook:
			// nine arguments on VR, eight on SE/AE.
			auto* thunk = REL::Module::IsVR() ?
				reinterpret_cast<void*>(&OpenBookMenuHook::thunk<RE::NiAVObject*>) :
				reinterpret_cast<void*>(&OpenBookMenuHook::thunk<>);
			g_openBookHook = safetyhook::create_inline(
				reinterpret_cast<void*>(target.address()),
				thunk);

			if (!g_openBookHook) {
				spdlog::error("BookFramework: SafetyHook refused to hook the book-open target - "
							  "book text stays vanilla.");
				return;
			}

			spdlog::info("BookFramework: hook installed on the book-open function. "
						 "No text stored yet - passthrough until a consumer calls Lodestone.SetBookText.");
		} catch (const std::exception& e) {
			spdlog::error("BookFramework: failed to install: {} - book text will not be modified.", e.what());
		} catch (...) {
			spdlog::error("BookFramework: failed to install (unknown exception) - book text will not be modified.");
		}
	}
}
