#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <map>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace pld
{
	enum class Region
	{
		Head,
		Neck,
		Torso,
		LeftArm,
		RightArm,
		LeftLeg,
		RightLeg,
		Tail,
		Other
	};
	enum class Target
	{
		Player,
		Teammate,
		NPC
	};
	inline constexpr std::array regionNames{ "Head", "Neck", "Torso", "Left arm", "Right arm",
		"Left leg", "Right leg", "Tail", "Other" };
	inline constexpr std::array targetNames{ "Player", "Followers / teammates", "Other NPCs" };

	struct Form
	{
		std::string plugin;
		std::uint32_t id{};
	};
	struct Rule
	{
		std::string source;
		std::vector<std::string> nodes;
		std::optional<float> damage;
		std::optional<Form> spell;
		std::vector<Form> keywords;
		bool power{}, critical{};
	};
	struct Config
	{
		std::vector<Rule> rules;
		std::vector<std::string> warnings;
	};
	struct Zone
	{
		bool overrideDamage{};
		float damage{ 1 };
		bool armoredOverride{};
		float armored{ 1 };
		bool spells{ true };
		bool operator==(const Zone&) const = default;
	};
	struct Audience
	{
		bool enabled{ true };
		float scale{ 1 };
		bool spells{ true };
		bool operator==(const Audience&) const = default;
	};
	inline constexpr std::array weaponNames{ "Unarmed / no weapon", "Sword", "Dagger", "War axe", "Mace",
		"Greatsword", "Battleaxe / warhammer", "Bow", "Staff", "Crossbow", "Other" };
	using Parts = std::map<std::string, Region, std::less<>>;
	using Anatomy = std::map<std::string, Parts, std::less<>>;
	Region classify(std::string_view node);
	class Discoveries
	{
	public:
		static constexpr std::size_t limit = 2048;
		Region observe(std::string_view race, std::string_view node, Region hint = Region::Other);
		void refresh(Anatomy& out, std::size_t& seen);

	private:
		std::mutex lock;
		Anatomy known;
		std::size_t count{};
	};

	struct Profile
	{
		std::array<bool, weaponNames.size()> weaponSpells = [] {
			std::array<bool, weaponNames.size()> flags;
			flags.fill(true);
			return flags;
		}();
		bool enabled{ true }, protectDodges{ true }, protectBlocks{}, spells{ true };
		bool diagnostics{};
		bool automatic{ true };
		Anatomy mappings;
		std::array<Audience, targetNames.size()> targets{};
		std::array<Zone, regionNames.size()> zones{};
		std::vector<std::string> mutedSources;
		bool operator==(const Profile&) const = default;
	};
	struct Bucket
	{
		Region region{ Region::Other };
		std::optional<float> damage;
		std::vector<std::size_t> effects;
		bool addon{};
	};
	struct NodeHash
	{
		using is_transparent = void;
		std::size_t operator()(std::string_view key) const noexcept
		{
			return std::hash<std::string_view>{}(key);
		}
	};
	using Index = std::unordered_map<std::string, Bucket, NodeHash, std::equal_to<>>;
	struct Hit
	{
		bool dodging{}, blocked{}, critical{}, power{}, keywordMatch{};
		std::size_t weapon{};
	};
	using Defaults = std::array<Bucket, regionNames.size()>;
	struct Plan
	{
		Profile settings;
		Index index;
		Defaults defaults;
		const Bucket* resolve(std::string_view race, std::string_view node, Region detected) const;
	};

	Config loadConfig(const std::filesystem::path& folder);
	Profile loadProfile(const std::filesystem::path& file);
	void saveProfile(const std::filesystem::path& file, const Profile& profile);
	Profile balanced();
	Index compile(const std::vector<Rule>& rules, const Profile& settings, Defaults* defaults = nullptr);
	const Bucket* find(const Index& index, std::string_view node);
	float multiplier(const Profile&, const Bucket&, Target, bool armored);
	bool eligible(const Profile&, const Bucket&, Target, const Rule&, Hit);
	bool inFrame(std::string_view annotation, float start, float time);
}
