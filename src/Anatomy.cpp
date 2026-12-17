#include "Rules.h"

namespace pld
{
	Region classify(std::string_view node)
	{
		// Match whole anatomical labels. Never guess from substrings like
		// HeadMagicNode, Footstep, SpineJiggle or a weapon attachment.
		if (node.empty() || node.size() > 255)
			return Region::Other;
		if (auto start = node.find('['); start != node.npos) {
			const auto tag = node.substr(start);
			const auto end = tag.find(']');
			if (end == tag.npos || tag.substr(end + 1).find_first_not_of("0123456789") != tag.npos)
				return Region::Other;
			// Facial attachments can share a head prefix with the skull.
			const auto label = tag.substr(0, end + 1);
			if (label != "[Head]" && label != "[Neck]" && label != "[body]" &&
				!label.starts_with("[Spn") && !label.starts_with("[Nek") && !label.starts_with("[Tal") &&
				!label.starts_with("[L") && !label.starts_with("[R") && label != "[COM ]" &&
				label.find_first_not_of("0123456789[]") != label.npos)
				return Region::Other;
		}
		std::string key;
		key.reserve(node.size());
		for (char c : node) {
			if (c == '[')
				break;
			if (c != ' ' && c != '_' && c != '-')
				key += static_cast<char>(c >= 'A' && c <= 'Z' ? c + 32 : c);
		}
		std::string_view s = key;
		if (s.starts_with("ragdoll"))
			s.remove_prefix(7);
		for (std::string_view prefix : { "npc", "bip01", "canine", "sabrecat", "dragon", "wolf", "bear" }) {
			if (s.starts_with(prefix)) {
				s.remove_prefix(prefix.size());
				break;
			}
		}
		while (!s.empty() && s.back() >= '0' && s.back() <= '9')
			s.remove_suffix(1);
		if (s == "head" || s == "skull")
			return node.find('[') == node.npos || node.ends_with("[Head]") ? Region::Head : Region::Other;
		if (s == "neck") return Region::Neck;
		if (s == "tail" || s == "tailbone") return Region::Tail;
		if (s == "spine" || s == "pelvis" || s == "chest" || s == "torso" || s == "com" ||
			s == "body" || s == "thorax" || s == "abdomen" || (s == "spider" && node.find("[body]") != node.npos))
			return Region::Torso;
		if (s.starts_with("spider"))
			s.remove_prefix(6);
		bool left{};
		if (s.starts_with("left") || s.starts_with("right")) {
			left = s.front() == 'l';
			s.remove_prefix(left ? 4 : 5);
		} else if (s.ends_with('l') || s.ends_with('r')) {
			left = s.back() == 'l';
			s.remove_suffix(1);
		} else if (s.starts_with('l') || s.starts_with('r')) {
			left = s.front() == 'l';
			s.remove_prefix(1);
		} else {
			return Region::Other;
		}
		if (s == "arm" || s == "upperarm" || s == "forearm" || s == "hand" || s == "armpalm" ||
			s == "frontleg" || s == "foreleg" || s == "frontlegpalm")
			return left ? Region::LeftArm : Region::RightArm;
		if (s == "leg" || s == "thigh" || s == "calf" || s == "foot" || s == "legankle" ||
			s == "legthigh" || s == "legcalf" || s == "legfoot" || s == "backleg" ||
			s == "hindleg" || s == "backlegpalm" || s == "backlegtoe")
			return left ? Region::LeftLeg : Region::RightLeg;
		return Region::Other;
	}

	Region Discoveries::observe(std::string_view race, std::string_view node, Region hint)
	{
		if (race.empty() || race.size() > 255 || node.empty() || node.size() > 255)
			return Region::Other;
		std::scoped_lock guard(lock);
		if (auto r = known.find(race); r != known.end())
			if (auto n = r->second.find(node); n != r->second.end())
				return n->second;
		const auto region = hint == Region::Other ? classify(node) : hint;
		if (count < limit) {
			known[std::string(race)].emplace(node, region);
			++count;
		}
		return region;
	}

	void Discoveries::refresh(Anatomy& out, std::size_t& seen)
	{
		std::scoped_lock guard(lock);
		if (seen != count) {
			out = known;
			seen = count;
		}
	}

	const Bucket* Plan::resolve(std::string_view race, std::string_view node, Region detected) const
	{
		const auto* exact = find(index, node);
		if (!settings.automatic || (exact && exact->addon))
			return exact;
		if (auto r = settings.mappings.find(race); r != settings.mappings.end()) {
			if (auto n = r->second.find(node); n != r->second.end()) {
				if (n->second == Region::Other)
					return nullptr;
				detected = n->second;
				exact = nullptr;
			}
		}
		if (exact || detected == Region::Other)
			return exact;
		const auto i = static_cast<std::size_t>(detected);
		const auto& base = defaults[i];
		const auto& zone = settings.zones[i];
		return base.damage || !base.effects.empty() || zone.overrideDamage || zone.armoredOverride ? &base : nullptr;
	}
}
