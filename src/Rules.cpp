#include "Rules.h"
#include <algorithm>
#include <charconv>
#include <cmath>

namespace pld
{
	namespace
	{
		constexpr std::pair<std::string_view, Region> humanoid[]{
			{ "NPC Head [Head]", Region::Head }, { "NPC Neck [Neck]", Region::Neck },
			{ "NPC COM [COM ]", Region::Torso }, { "NPC Spine [Spn0]", Region::Torso },
			{ "NPC Spine1 [Spn1]", Region::Torso }, { "NPC Spine2 [Spn2]", Region::Torso },
			{ "NPC L UpperArm [LUar]", Region::LeftArm }, { "NPC L Forearm [LLar]", Region::LeftArm },
			{ "NPC L Hand [LHnd]", Region::LeftArm }, { "NPC R UpperArm [RUar]", Region::RightArm },
			{ "NPC R Forearm [RLar]", Region::RightArm }, { "NPC R Hand [RHnd]", Region::RightArm },
			{ "NPC L Thigh [LThg]", Region::LeftLeg }, { "NPC L Calf [LClf]", Region::LeftLeg },
			{ "NPC L Foot [Lft ]", Region::LeftLeg }, { "NPC R Thigh [RThg]", Region::RightLeg },
			{ "NPC R Calf [RClf]", Region::RightLeg }, { "NPC R Foot [Rft ]", Region::RightLeg },
			{ "TailBone01", Region::Tail }, { "TailBone02", Region::Tail }, { "TailBone03", Region::Tail },
			{ "TailBone04", Region::Tail }, { "TailBone05", Region::Tail }
		};
	}

	Profile balanced()
	{
		Profile p;
		constexpr std::array values{ 1.1f, 1.1f, 1.f, .9f, .9f, .9f, .9f, .85f };
		for (std::size_t i = 0; i < values.size(); ++i) {
			p.zones[i].overrideDamage = true;
			p.zones[i].damage = values[i];
		}
		return p;
	}

	Index compile(const std::vector<Rule>& rules, const Profile& settings, Defaults* defaults)
	{
		Index index;
		if (defaults) {
			*defaults = {};
			for (std::size_t i = 0; i < defaults->size(); ++i)
				(*defaults)[i].region = static_cast<Region>(i);
		}
		for (std::size_t i = 0; i < rules.size(); ++i) {
			const auto& rule = rules[i];
			// loadConfig appends the baseline last. Keep a separate template per
			// region so humanoid-only addons never leak into other skeletons.
			const bool baseline = rule.source == "Baseline.yaml";
			const bool active = rule.spell && std::ranges::find(settings.mutedSources, rule.source) == settings.mutedSources.end();
			for (const auto& node : rule.nodes) {
				auto& slot = index[node];
				if (!baseline)
					slot.addon = true;
				if (rule.damage && (!baseline || !slot.addon || !slot.damage))
					slot.damage = rule.damage;
				if (active && (!baseline || !slot.addon))
					slot.effects.push_back(i);
				if (baseline && defaults) {
					for (const auto& [name, region] : humanoid) {
						if (name != node)
							continue;
						auto& base = (*defaults)[static_cast<std::size_t>(region)];
						if (rule.damage)
							base.damage = rule.damage;
						if (active && (base.effects.empty() || base.effects.back() != i))
							base.effects.push_back(i);
					}
				}
			}
		}
		for (const auto& [name, region] : humanoid) {
			const auto& zone = settings.zones[static_cast<std::size_t>(region)];
			if (zone.overrideDamage || zone.armoredOverride)
				index.try_emplace(std::string(name));
			if (auto it = index.find(name); it != index.end())
				it->second.region = region;
		}
		return index;
	}

	const Bucket* find(const Index& index, std::string_view node)
	{
		if (node.empty())
			return nullptr;
		auto it = index.find(node);
		return it == index.end() ? nullptr : &it->second;
	}

	float multiplier(const Profile& p, const Bucket& b, Target target, bool armored)
	{
		const auto& audience = p.targets[static_cast<std::size_t>(target)];
		if (!p.enabled || !audience.enabled)
			return 1;
		const auto& zone = p.zones[static_cast<std::size_t>(b.region)];
		float mult = zone.overrideDamage ? zone.damage : b.damage.value_or(1);
		if (zone.armoredOverride && armored)
			mult = zone.armored;
		return mult * audience.scale;
	}

	bool eligible(const Profile& p, const Bucket& b, Target target, const Rule& rule, Hit h)
	{
		const auto& audience = p.targets[static_cast<std::size_t>(target)];
		return p.enabled && p.spells && h.weapon < p.weaponSpells.size() && p.weaponSpells[h.weapon] && audience.enabled && audience.spells &&
		       p.zones[static_cast<std::size_t>(b.region)].spells && rule.spell &&
		       !(p.protectDodges && h.dodging) && !(h.blocked && (p.protectBlocks || rule.source == "Baseline.yaml")) &&
		       (!rule.power || h.power) && (!rule.critical || h.critical) &&
		       (rule.keywords.empty() || h.keywordMatch);
	}

	// Read the numeric Duration field without allocating a JSON document during combat.
	bool inFrame(std::string_view text, float start, float time)
	{
		constexpr std::string_view prefix = "SpecialFrames_Invincible";
		if (time < start || !text.starts_with(prefix))
			return false;
		text.remove_prefix(prefix.size());
		const auto trim = [&] { text.remove_prefix(std::min(text.size(), text.find_first_not_of(" \r\n\t"))); };
		trim();
		if (!text.starts_with('{') || text.find('}') == text.npos)
			return false;
		constexpr std::string_view key = "\"Duration\"";
		const auto pos = text.find(key);
		if (pos == text.npos)
			return false;
		text.remove_prefix(pos + key.size());
		trim();
		if (!text.starts_with(':'))
			return false;
		text.remove_prefix(1);
		trim();
		float duration{};
		const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), duration);
		if (ec != std::errc{} || !std::isfinite(duration) || duration < 0)
			return false;
		text.remove_prefix(static_cast<std::size_t>(end - text.data()));
		trim();
		return (text.starts_with('}') || text.starts_with(',')) && time <= start + duration;
	}
}
