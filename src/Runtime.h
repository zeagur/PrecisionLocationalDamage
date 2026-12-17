#pragma once
#include "Rules.h"
#include <atomic>
#include <memory>

namespace RE
{
	class SpellItem;
	class BGSKeyword;
	class InputEvent;
}

namespace pld
{
	struct Binding
	{
		RE::SpellItem* spell{};
		std::vector<RE::BGSKeyword*> keywords;
	};

	// Initialized once at DataLoaded. Plans, discoveries and counters change after registration.
	struct Runtime
	{
		std::vector<Rule> rules;
		std::vector<Binding> bindings;
		std::filesystem::path directory;
		std::atomic<std::shared_ptr<const Plan>> current;
		Discoveries discoveries;
		std::atomic_uint64_t modified{}, casts{}, avoided{};
		std::size_t warnings{};
		bool registered{};

		std::shared_ptr<const Plan> prepare(const Profile& p) const
		{
			auto next = std::make_shared<Plan>();
			next->settings = p;
			next->index = compile(rules, p, &next->defaults);
			return next;
		}
	};
	Runtime& runtime();
	bool registerCombat();
	void registerMenu();
}
