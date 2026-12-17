#include "Rules.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <yaml-cpp/yaml.h>
#ifdef _WIN32
#	define WIN32_LEAN_AND_MEAN
#	define NOMINMAX
#	include <windows.h>
#endif

namespace pld
{
	namespace fs = std::filesystem;
	namespace
	{
		using Error = std::runtime_error;

		float number(const YAML::Node& node, float max)
		{
			auto n = node.as<float>();
			if (!std::isfinite(n) || n < 0 || n > max)
				throw Error("multiplier outside supported range");
			return n;
		}

		Form reference(std::string_view s)
		{
			const auto bar = s.find('|');
			if (!bar || bar == s.npos)
				throw Error("expected plugin|localID");
			Form f{ std::string(s.substr(0, bar)) };
			s.remove_prefix(bar + 1);
			const bool hex = s.starts_with("0x") || s.starts_with("0X");
			if (hex)
				s.remove_prefix(2);
			const auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), f.id, hex ? 16 : 10);
			if (ec != std::errc{} || end != s.data() + s.size() || !f.id || f.id > 0xFFFFFF)
				throw Error("invalid local form ID");
			return f;
		}

		std::vector<std::string> list(const YAML::Node& node)
		{
			std::vector<std::string> result;
			auto add = [&](const YAML::Node& value) {
				if (!value.IsScalar())
					throw Error("expected a string");
				const auto& s = value.Scalar();
				if (s.find_first_not_of(" \t\n\r") == s.npos || s.find('\0') != s.npos)
					throw Error("invalid empty name");
				if (std::ranges::find(result, s) == result.end())
					result.push_back(s);
			};
			if (node.IsSequence()) {
				for (const auto& item : node) add(item);
			} else
				add(node);
			if (result.empty())
				throw Error("empty list");
			return result;
		}

		Rule parse(const YAML::Node& row, const std::string& source)
		{
			if (!row.IsMap())
				throw Error("expected rule mapping");
			Rule rule;
			rule.source = source;
			rule.nodes = list(row["nodeNames"]);
			if (row["damageMult"])
				rule.damage = number(row["damageMult"], 1000.f);
			if (row["spell"])
				rule.spell = reference(row["spell"].as<std::string>());
			if (!rule.damage && !rule.spell)
				throw Error("missing spell or damageMult");
			if (row["weaponKeywords"]) {
				for (const auto& s : list(row["weaponKeywords"])) rule.keywords.push_back(reference(s));
			}
			if (row["spellOnlyCriticalHits"])
				rule.critical = row["spellOnlyCriticalHits"].as<bool>();
			if (row["spellOnlyPowerAttacks"])
				rule.power = row["spellOnlyPowerAttacks"].as<bool>();
			return rule;
		}

		YAML::Node read(const fs::path& path)
		{
			std::ifstream input(path);
			if (!input)
				throw Error("cannot open file");
			return YAML::Load(input);
		}
	}

	Config loadConfig(const fs::path& folder)
	{
		Config cfg;
		std::vector<fs::path> files;
		for (const auto& item : fs::directory_iterator(folder)) {
			if (item.path().filename().native().ends_with(fs::path("_PLD.yaml").native()) && item.is_regular_file())
				files.push_back(item.path());
		}
		std::ranges::sort(files);
		const auto baseline = folder / "SKSE" / "Plugins" / "PrecisionLocationalDamage" / "Baseline.yaml";
		if (fs::is_regular_file(baseline))
			files.push_back(baseline);
		for (const auto& file : files) {
			const auto name = file.filename().string();
			try {
				const auto root = read(file);
				if (!root.IsSequence())
					throw Error("expected a YAML sequence");
				for (std::size_t i = 0; i < root.size(); ++i) {
					try {
						cfg.rules.push_back(parse(root[i], name));
					} catch (const std::exception& e) {
						cfg.warnings.push_back(name + " rule " + std::to_string(i + 1) + " - " + e.what());
					}
				}
			} catch (const std::exception& e) {
				cfg.warnings.push_back(name + " - " + e.what());
			}
		}
		return cfg;
	}

	Profile loadProfile(const fs::path& file)
	{
		const auto doc = read(file);
		if (doc["version"].as<int>() != 1)
			throw Error("unsupported profile version");
		Profile p;
		if (doc["automatic"])
			p.automatic = doc["automatic"].as<bool>();
		if (const auto entries = doc["mappings"]) {
			if (!entries.IsSequence() || entries.size() > Discoveries::limit)
				throw Error("invalid anatomy mappings");
			for (const auto& row : entries) {
				auto race = row["race"].as<std::string>();
				auto node = row["node"].as<std::string>();
				const auto region = row["region"].as<std::size_t>();
				if (race.empty() || node.empty() || region >= regionNames.size() ||
					!p.mappings[race].emplace(node, static_cast<Region>(region)).second)
					throw Error("invalid anatomy mapping");
			}
		}
		if (doc["weaponSpells"])
			p.weaponSpells = doc["weaponSpells"].as<decltype(p.weaponSpells)>();
		p.enabled = doc["enabled"].as<bool>();
		p.spells = doc["spells"].as<bool>();
		p.protectDodges = doc["protectDodges"].as<bool>();
		p.protectBlocks = doc["protectBlocks"].as<bool>();
		p.diagnostics = doc["diagnostics"].as<bool>();
		p.mutedSources = doc["mutedSources"].as<std::vector<std::string>>();
		for (std::size_t i = 0; i < p.targets.size(); ++i) {
			const auto item = doc["targets"][targetNames[i]];
			p.targets[i] = { item["enabled"].as<bool>(), number(item["scale"], 5), item["spells"].as<bool>() };
		}
		for (std::size_t i = 0; i < p.zones.size(); ++i) {
			const auto item = doc["zones"][regionNames[i]];
			p.zones[i] = { item["override"].as<bool>(), number(item["damage"], 10),
				item["armorOverride"].as<bool>(), number(item["armored"], 10), item["spells"].as<bool>() };
		}
		return p;
	}

	void saveProfile(const fs::path& file, const Profile& p)
	{
		YAML::Node doc;
		doc["version"] = 1;
		doc["automatic"] = p.automatic;
		for (const auto& [race, parts] : p.mappings) {
			for (const auto& [node, region] : parts) {
				YAML::Node entry;
				entry["race"] = race;
				entry["node"] = node;
				entry["region"] = static_cast<std::size_t>(region);
				doc["mappings"].push_back(entry);
			}
		}
		doc["weaponSpells"] = p.weaponSpells;
		doc["enabled"] = p.enabled;
		doc["spells"] = p.spells;
		doc["protectDodges"] = p.protectDodges;
		doc["protectBlocks"] = p.protectBlocks;
		doc["diagnostics"] = p.diagnostics;
		doc["mutedSources"] = p.mutedSources;
		for (std::size_t i = 0; i < p.targets.size(); ++i) {
			auto item = doc["targets"][targetNames[i]];
			const auto& t = p.targets[i];
			item["enabled"] = t.enabled;
			item["scale"] = t.scale;
			item["spells"] = t.spells;
		}
		for (std::size_t i = 0; i < p.zones.size(); ++i) {
			auto item = doc["zones"][regionNames[i]];
			const auto& z = p.zones[i];
			item["override"] = z.overrideDamage;
			item["damage"] = z.damage;
			item["armorOverride"] = z.armoredOverride;
			item["armored"] = z.armored;
			item["spells"] = z.spells;
		}
		auto temp = file;
		temp += ".tmp";
		std::ofstream out;
		out.exceptions(std::ios::failbit | std::ios::badbit);
		out.open(temp);
		out << doc << '\n';
		out.close();
		if (loadProfile(temp) != p)
			throw Error("profile validation failed");
#ifdef _WIN32
		if (!MoveFileExW(temp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
			throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "profile replace");
#else
		fs::rename(temp, file);
#endif
	}
}
