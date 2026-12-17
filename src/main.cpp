#include "Runtime.h"
#include <mutex>

namespace pld
{
	Runtime& runtime()
	{
		static Runtime state;
		return state;
	}

	namespace
	{
		template <class T>
		T* resolve(RE::TESDataHandler& data, const Form& form)
		{
			const auto* file = data.LookupModByName(form.plugin);
			if (!file || (file->IsLight() && form.id > 0xFFF))
				return nullptr;
			auto* value = data.LookupForm(form.id, form.plugin);
			return value ? value->As<T>() : nullptr;
		}

		void initialize()
		{
			auto& state = runtime();
			auto config = loadConfig("Data");
			for (const auto& warning : config.warnings) spdlog::warn("{}", warning);
			state.warnings = config.warnings.size();
			auto* data = RE::TESDataHandler::GetSingleton();
			if (!data) {
				spdlog::error("No data handler. PLD disabled.");
				return;
			}
			for (auto& rule : config.rules) {
				Binding binding;
				if (rule.spell) {
					binding.spell = resolve<RE::SpellItem>(*data, *rule.spell);
					for (const auto& ref : rule.keywords) {
						auto* keyword = resolve<RE::BGSKeyword>(*data, ref);
						if (!keyword) {
							spdlog::warn("{} invalid keyword {}|{:#x}", rule.source, ref.plugin, ref.id);
							binding.spell = nullptr;
							break;
						}
						binding.keywords.push_back(keyword);
					}
					if (!binding.spell) {
						spdlog::warn("{} disabled effect {}|{:#x}. Check plugin and local IDs.",
							rule.source, rule.spell->plugin, rule.spell->id);
						++state.warnings;
						rule.spell.reset();
					}
				}
				// Keep unresolved addon nodes reserved so they never inherit a different spell.
				state.rules.push_back(std::move(rule));
				state.bindings.push_back(std::move(binding));
			}

			Profile profile;
			try {
				if (const auto dir = SKSE::log::log_directory()) {
					const auto folder = *dir / "PrecisionLocationalDamage";
					std::filesystem::create_directories(folder);
					state.directory = folder;
					if (std::filesystem::exists(folder / "Active.yaml"))
						profile = loadProfile(folder / "Active.yaml");
				}
			} catch (const std::exception& e) {
				++state.warnings;
				spdlog::warn("Using addon defaults. Profile error: {}", e.what());
			}
			auto plan = state.prepare(profile);
			state.current.store(plan);
			spdlog::info("{} rules, {} nodes, {} warnings", state.rules.size(), plan->index.size(), state.warnings);
			if (plan->index.empty())
				spdlog::warn("No active nodes. Choose Balanced or install a *_PLD.yaml file.");
			state.registered = registerCombat();
			registerMenu();
		}

		void onMessage(SKSE::MessagingInterface::Message* message) noexcept
		{
			if (!message || message->type != SKSE::MessagingInterface::kDataLoaded)
				return;
			static std::once_flag once;
			std::call_once(once, [] {
				try {
					initialize();
				} catch (const std::exception& e) {
					spdlog::error("PLD initialization failed: {}", e.what());
				} catch (...) {
					spdlog::error("Unexpected PLD initialization failure");
				}
			});
		}
	}
}

SKSE_PLUGIN_LOAD(const SKSE::LoadInterface* skse)
{
	SKSE::Init(skse);
	spdlog::info("PLD {} on Skyrim {}", SKSE::GetPluginVersion().string(), REL::Module::get().version().string());
	auto* messages = SKSE::GetMessagingInterface();
	return messages && messages->RegisterListener(pld::onMessage);
}
