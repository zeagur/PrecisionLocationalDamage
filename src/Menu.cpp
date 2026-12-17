#include "Runtime.h"
#include <Windows.h>
#include <algorithm>
#include <format>
#include <set>
#include <spdlog/spdlog.h>

#include <SKSEMenuFramework.h>

namespace pld
{
	namespace
	{
		namespace ui = ImGuiMCP;

		struct Editor
		{
			Profile draft;
			std::set<std::string> sources;
			std::string message;
		};
		Editor editor;

		void line(const std::string& s) { ui::TextUnformatted(s.c_str()); }

		void apply()
		{
			auto& state = runtime();
			auto next = state.prepare(editor.draft);
			if (!state.directory.empty())
				saveProfile(state.directory / "Active.yaml", next->settings);
			state.current.store(std::move(next));
			editor.message = state.directory.empty() ? "Applied for this session only. No profile directory." :
			                                           "Applied and saved. Addon files were left unchanged.";
		}

		void general()
		{
			auto& p = editor.draft;
			ui::Checkbox("Enable locational damage and effects", &p.enabled);
			ui::Checkbox("Allow addon spells (including Wounds)", &p.spells);
			ui::Checkbox("Skip spells during dodge invincibility", &p.protectDodges);
			ui::Checkbox("Skip addon spells on blocked hits (baseline always skips)", &p.protectBlocks);
			ui::Separator();
			line("Targets   /   Scale multiplies the final damage for matching nodes.");
			for (std::size_t i = 0; i < targetNames.size(); ++i) {
				auto& t = p.targets[i];
				ui::PushID(targetNames[i]);
				ui::Checkbox(targetNames[i], &t.enabled);
				if (t.enabled) {
					ui::SameLine();
					ui::Checkbox("Spells", &t.spells);
					ui::SliderFloat("Scale", &t.scale, 0.f, 5.f, "%.2fx");
				}
				ui::PopID();
			}
		}

		void regions()
		{
			line("Overrides replace addon damage. Armor requires a rated item in a mapped slot.");
			line("Armored damage takes priority. Other covers custom nodes from addons.");
			for (std::size_t i = 0; i < regionNames.size(); ++i) {
				auto& z = editor.draft.zones[i];
				if (!ui::CollapsingHeader(regionNames[i]))
					continue;
				ui::PushID(regionNames[i]);
				ui::Checkbox("Override base damage", &z.overrideDamage);
				if (z.overrideDamage)
					ui::SliderFloat("Damage", &z.damage, 0.f, 10.f, "%.2fx");
				if (i != static_cast<std::size_t>(Region::Other)) {
					ui::Checkbox("Override when armored", &z.armoredOverride);
					if (z.armoredOverride)
						ui::SliderFloat("Armored", &z.armored, 0.f, 10.f, "%.2fx");
				}
				ui::Checkbox("Allow addon spells", &z.spells);
				ui::PopID();
			}
		}

		void weapons()
		{
			line("Allow addon spells by weapon type. Addon keyword requirements still apply.");
			line("Only Precision contacts count. Projectile hits are outside PLD.");
			for (std::size_t i = 0; i < weaponNames.size(); ++i)
				ui::Checkbox(weaponNames[i], &editor.draft.weaponSpells[i]);
		}

		void addons()
		{
			line("Uncheck an addon to silence its spells. Its damage rules still apply.");
			auto& muted = editor.draft.mutedSources;
			if (editor.sources.empty())
				line("No spell addons loaded.");
			for (const auto& source : editor.sources) {
				bool allowed = std::ranges::find(muted, source) == muted.end();
				if (ui::Checkbox(source.c_str(), &allowed)) {
					if (allowed)
						std::erase(muted, source);
					else
						muted.push_back(source);
				}
			}
			ui::Separator();
			line("Loaded rules in processing order");
			for (const auto& r : runtime().rules) {
				line(std::format("{}   /   {}   ({} nodes)", r.source, r.nodes.front(), r.nodes.size()));
				if (r.damage)
					line(std::format("    Damage {:.2f}x", *r.damage));
				if (r.spell)
					line(std::format("    {} | {:#x}{}{}   {} weapon keywords",
						r.spell->plugin, r.spell->id, r.power ? "   Power" : "",
						r.critical ? "   Critical" : "", r.keywords.size()));
			}
		}

		void profiles()
		{
			line("Presets replace the draft. Apply to activate it across saves.");
			if (ui::Button("Addon defaults"))
				editor.draft = {};
			ui::SameLine();
			if (ui::Button("Balanced humanoid"))
				editor.draft = balanced();
			line("Balanced sets head and neck to 1.1x, torso 1x, limbs 0.9x, tail 0.85x.");
			ui::Separator();
			if (runtime().directory.empty()) {
				line("Profile storage unavailable.");
				return;
			}
			line("Save overwrites the chosen slot. Load previews it before Apply.");
			for (int slot = 1; slot <= 3; ++slot) {
				const auto name = std::format("Profile {}", slot);
				auto file = runtime().directory / (name + ".yaml");
				line(name);
				ui::SameLine();
				if (ui::Button(("Save##" + name).c_str())) {
					saveProfile(file, editor.draft);
					editor.message = name + " saved.";
				}
				ui::SameLine();
				if (ui::Button(("Load##" + name).c_str())) {
					editor.draft = loadProfile(file);
					editor.message = name + " loaded into draft.";
				}
			}
			line(runtime().directory.string());
		}

		void diagnostics()
		{
			auto& state = runtime();
			ui::Checkbox("Collect combat counters", &editor.draft.diagnostics);
			line(std::format("{} rules   /   {} active nodes   /   {} warnings",
				state.rules.size(), state.current.load()->index.size(), state.warnings));
			line(std::format("{} damage changes   /   {} spell casts   /   {} dodges with effects skipped",
				state.modified.load(), state.casts.load(), state.avoided.load()));
			line("Counters cover this game session while collection is enabled.");
			line("See PrecisionLocationalDamage.log for rejected rules and missing forms.");
		}

		template <void (*Page)()>
		void __stdcall render() noexcept
		{
			try {
				if (!runtime().registered)
					line("Precision v4 unavailable. Combat changes are inactive.");
				if (ui::Button("Apply changes"))
					apply();
				ui::SameLine();
				if (ui::Button("Revert draft")) {
					editor.draft = runtime().current.load()->settings;
					editor.message.clear();
				}
				if (editor.draft != runtime().current.load()->settings) {
					ui::SameLine();
					line("Unsaved changes");
				}
				if (!editor.message.empty())
					line(editor.message);
				ui::Separator();
				Page();
			} catch (const std::exception& e) {
				editor.message = std::string("Settings error - ") + e.what();
			} catch (...) {
				editor.message = "Unable to edit settings.";
			}
		}
	}

	void registerMenu()
	{
		const auto dll = GetMenuFrameworkModule();
		if (!dll) {
			spdlog::info("Optional SKSE Menu Framework absent. Active profile or addon defaults in use.");
			return;
		}
		for (const auto* symbol : { "AddSectionItem", "igTextUnformatted", "igButton", "igSameLine",
				 "igSeparator", "igCheckbox", "igSliderFloat", "igPushID_Str", "igPopID", "igCollapsingHeader_TreeNodeFlags" }) {
			if (!GetProcAddress(dll, symbol)) {
				spdlog::warn("Menu disabled. Missing export {}", symbol);
				return;
			}
		}
		editor.draft = runtime().current.load()->settings;
		for (const auto& r : runtime().rules)
			if (r.spell)
				editor.sources.insert(r.source);
		SKSEMenuFramework::SetSection("Precision Locational Damage");
		SKSEMenuFramework::AddSectionItem("General", render<general>);
		SKSEMenuFramework::AddSectionItem("Body regions", render<regions>);
		SKSEMenuFramework::AddSectionItem("Weapons", render<weapons>);
		SKSEMenuFramework::AddSectionItem("Addons", render<addons>);
		SKSEMenuFramework::AddSectionItem("Profiles", render<profiles>);
		SKSEMenuFramework::AddSectionItem("Diagnostics", render<diagnostics>);
		spdlog::info("Registered SKSE Menu Framework pages");
	}
}
