#include "Rules.h"
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <fstream>

using namespace pld;
namespace fs = std::filesystem;
namespace
{
	struct Fixture
	{
		fs::path dir = fs::temp_directory_path() /
		               ("pld-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
		Fixture() { REQUIRE(fs::create_directory(dir)); }
		~Fixture()
		{
			std::error_code ec;
			fs::remove_all(dir, ec);
		}
		void write(const char* file, const char* text) { std::ofstream(dir / file) << text; }
	};
	constexpr auto head = "NPC Head [Head]";
	Rule effect()
	{
		Rule r;
		r.source = "Addon_PLD.yaml";
		r.nodes = { head };
		r.spell = Form{ "Addon.esp", 0x800 };
		return r;
	}
}

TEST_CASE_METHOD(Fixture, "Spell-only Wounds style rules preserve earlier damage and both effects")
{
	write("B_PLD.yaml", R"(
- nodeNames: ["NPC Head [Head]", "NPC Neck [Neck]", "NPC Head [Head]"]
  spell: "Example - More.esp|0x800"
)");
	write("A_PLD.yaml", R"(
- nodeNames: "NPC Head [Head]"
  damageMult: 1.1
  spell: "Example.esp|123"
  weaponKeywords: ["Skyrim.esm|0x123", "Skyrim.esm|0x234"]
  spellOnlyPowerAttacks: true
)");
	write("Ignored.yaml", "invalid");
	auto c = loadConfig(dir);
	REQUIRE(c.warnings.empty());
	REQUIRE(c.rules.size() == 2);
	CHECK(c.rules[0].spell->id == 123);
	CHECK(c.rules[0].keywords.size() == 2);
	CHECK(c.rules[1].spell->id == 0x800);
	CHECK_FALSE(c.rules[1].critical);
	CHECK_FALSE(c.rules[1].power);
	CHECK_FALSE(c.rules[1].damage);
	const auto index = compile(c.rules, {});
	REQUIRE(index.size() == 2);
	CHECK(index.at(head).damage == 1.1f);
	CHECK(index.at(head).effects.size() == 2);
	CHECK(index.at("NPC Neck [Neck]").region == Region::Neck);
	CHECK_FALSE(find(index, ""));
	CHECK_FALSE(find(index, "npc head [head]"));
}

TEST_CASE_METHOD(Fixture, "Invalid rows and broken files do not suppress later valid rows")
{
	write("Broken_PLD.yaml", "[broken");
	write("Example_PLD.yaml", R"(
- {nodeNames: Test, spell: missing}
- {nodeNames: Test, spell: "A.esl|0x1000000"}
- {nodeNames: Test, spell: "A.esl|0x123garbage"}
- {nodeNames: Test, damageMult: .nan}
- {nodeNames: Test, damageMult: -1}
- {nodeNames: [], damageMult: 0}
- {nodeNames: Test, damageMult: 2, spellOnlyPowerAttacks: sometimes}
- {nodeNames: Test, damageMult: 0}
)");
	const auto c = loadConfig(dir);
	REQUIRE(c.warnings.size() == 8);
	REQUIRE(c.rules.size() == 1);
	CHECK(c.rules[0].damage == 0);
	CHECK_FALSE(c.rules[0].spell);
}

TEST_CASE("Explicit multipliers win in order and muting spells preserves damage")
{
	auto a = effect(), b = a;
	a.damage = 2.f;
	b.damage = 1.f;
	Profile p;
	p.mutedSources.push_back(a.source);
	const auto index = compile({ a, b }, p);
	REQUIRE(index.at(head).damage == 1);
	CHECK(index.at(head).effects.empty());
}

TEST_CASE("Keyword filters reject bare hands, flags compose and invincibility wins")
{
	auto rule = effect();
	rule.critical = rule.power = true;
	rule.keywords.push_back({ "Skyrim.esm", 123 });
	Profile p;
	Hit h;
	const auto b = compile({ rule }, p).at(head);
	const auto passes = [&] { return eligible(p, b, Target::Player, rule, h); };
	h.critical = true;
	CHECK_FALSE(passes());
	h.power = true;
	CHECK_FALSE(passes());
	h.keywordMatch = true;
	CHECK(passes());
	p.weaponSpells[0] = false;
	CHECK_FALSE(passes());
	h.weapon = 4;
	CHECK(passes());
	h.dodging = true;
	CHECK_FALSE(passes());
	h.dodging = false;
	h.blocked = true;
	CHECK(passes());
	p.protectBlocks = true;
	CHECK_FALSE(passes());
	h.blocked = false;
	p.targets[0].enabled = false;
	CHECK_FALSE(passes());
	CHECK(eligible(p, b, Target::NPC, rule, h));
	p.zones[0].spells = false;
	CHECK_FALSE(eligible(p, b, Target::NPC, rule, h));
}

TEST_CASE("Fresh install supplies six distinct debuffs without a menu or external addons")
{
	const auto config = loadConfig(PLD_PACKAGE_DIR);
	REQUIRE(config.warnings.empty());
	REQUIRE(config.rules.size() == 6);
	const auto index = compile(config.rules, {});
	REQUIRE(index.size() == 23);
	constexpr std::array<unsigned, 6> ids{ 0xD62, 0x12C5, 0x12C9, 0x12CD, 0x12D0, 0x12D1 };
	for (std::size_t i = 0; i < ids.size(); ++i) {
		const auto& rule = config.rules[i];
		REQUIRE(rule.spell);
		CHECK(rule.spell->plugin == "PrecisionLocationalDamage.esp");
		CHECK(rule.spell->id == ids[i]);
		const auto& bucket = index.at(rule.nodes.front());
		CHECK(bucket.effects.size() == 1);
		Hit hit{};
		hit.keywordMatch = true;
		CHECK_FALSE(eligible({}, bucket, Target::NPC, rule, hit));
		hit.power = i != 2;
		hit.critical = i == 2;
		CHECK(eligible({}, bucket, Target::NPC, rule, hit));
		hit.blocked = true;
		CHECK_FALSE(eligible({}, bucket, Target::NPC, rule, hit));
	}
	CHECK(index.at(head).damage == 1.1f);
	CHECK(index.at("NPC L Hand [LHnd]").damage == .9f);
	CHECK(index.at("TailBone01").damage == .85f);
}

TEST_CASE_METHOD(Fixture, "Baseline never adds an effect to an addon-controlled node")
{
	fs::copy(fs::path(PLD_PACKAGE_DIR) / "SKSE", dir / "SKSE", fs::copy_options::recursive);
	write("Custom_PLD.yaml", R"(
- {nodeNames: "NPC Head [Head]", damageMult: 1.7}
- {nodeNames: "NPC L Hand [LHnd]", spell: "Example.esp|0x803"}
)");
	const auto cfg = loadConfig(dir);
	REQUIRE(cfg.warnings.empty());
	const auto index = compile(cfg.rules, {});
	CHECK(index.at(head).effects.empty());
	CHECK(index.at(head).damage == 1.7f);
	const auto& hand = index.at("NPC L Hand [LHnd]");
	REQUIRE(hand.effects.size() == 1);
	CHECK(cfg.rules.at(hand.effects.front()).source == "Custom_PLD.yaml");
	CHECK(hand.damage == .9f);
	CHECK(index.at("NPC R Hand [RHnd]").effects.size() == 1);
	Profile p;
	p.mutedSources.push_back("Custom_PLD.yaml");
	CHECK(compile(cfg.rules, p).at("NPC L Hand [LHnd]").effects.empty());
}

TEST_CASE("Invincibility annotation boundaries")
{
	constexpr auto marker = R"(SpecialFrames_Invincible{"Duration": 0.25})";
	CHECK_FALSE(inFrame(marker, 1, .99f));
	CHECK(inFrame(marker, 1, 1));
	CHECK(inFrame(marker, 1, 1.25f));
	CHECK_FALSE(inFrame(marker, 1, 1.26f));
	CHECK_FALSE(inFrame("SpecialFrames_Invincible{}", 1, 1));
	CHECK_FALSE(inFrame(R"(SpecialFrames_Invincible{"Duration":-1})", 1, 1));
	CHECK_FALSE(inFrame(R"(Other{"Duration":1})", 1, 1));
}

TEST_CASE("Balanced can work without addons, legacy defaults are neutral")
{
	CHECK(compile({}, {}).empty());
	Profile p = balanced();
	const auto index = compile({}, p);
	const auto& b = index.at(head);
	CHECK(multiplier(p, b, Target::Player, false) == 1.1f);
	p.zones[0].armoredOverride = true;
	p.zones[0].armored = 0.75f;
	p.targets[1].scale = 2;
	CHECK(multiplier(p, b, Target::Teammate, true) == 1.5f);
	CHECK(multiplier(p, b, Target::NPC, true) == 0.75f);
	p.enabled = false;
	CHECK(multiplier(p, b, Target::Player, false) == 1);
}

TEST_CASE("Creature collisions inherit baseline conditions without copying humanoid addons")
{
	auto config = loadConfig(PLD_PACKAGE_DIR);
	REQUIRE(config.warnings.empty());
	Plan plan;
	plan.index = compile(config.rules, plan.settings, &plan.defaults);
	const auto* human = plan.resolve("NordRace", head, Region::Head);
	const auto* wolf = plan.resolve("WolfRace", "Canine_Head", classify("Canine_Head"));
	REQUIRE(human);
	REQUIRE(wolf);
	CHECK(wolf->damage == human->damage);
	REQUIRE(wolf->effects == human->effects);
	REQUIRE(wolf->effects.size() == 1);
	const auto& rule = config.rules.at(wolf->effects.front());
	Hit hit;
	auto allowed = [&] { return eligible(plan.settings, *wolf, Target::NPC, rule, hit); };
	CHECK_FALSE(allowed());
	hit.power = true;
	CHECK_FALSE(allowed());
	hit.keywordMatch = true;
	CHECK(allowed());
	hit.blocked = true;
	CHECK_FALSE(allowed());
	hit.blocked = false;
	hit.dodging = true;
	CHECK_FALSE(allowed());

	auto custom = effect();
	custom.nodes = { head };
	custom.damage = 2.f;
	config.rules.insert(config.rules.begin(), custom);
	plan.index = compile(config.rules, plan.settings, &plan.defaults);
	CHECK(plan.index.at(head).damage == 2.f);
	CHECK(plan.defaults[0].damage == 1.1f);
	REQUIRE(plan.defaults[0].effects.size() == 1);
	CHECK(config.rules.at(plan.defaults[0].effects.front()).source == "Baseline.yaml");
	plan.settings.mutedSources = { "Baseline.yaml" };
	plan.index = compile(config.rules, plan.settings, &plan.defaults);
	CHECK(plan.defaults[0].effects.empty());
	CHECK(plan.defaults[0].damage == 1.1f);
}

TEST_CASE("Detection is conservative and saved corrections are scoped to the race")
{
	CHECK(classify("Ragdoll_Canine_Head") == Region::Head);
	CHECK(classify("Sabrecat_Head [Head]") == Region::Head);
	CHECK(classify("NPC Neck01") == Region::Neck);
	CHECK(classify("NPC RArm02") == Region::RightArm);
	CHECK(classify("Canine_LBackLeg1") == Region::LeftLeg);
	CHECK(classify("SpiderLeg_R[20]01") == Region::RightLeg);
	CHECK(classify("NPC Head MagicNode [Hmag]") == Region::Other);
	CHECK(classify("Sabrecat_Head [LEye]") == Region::Other);
	CHECK(classify("HeadJiggle") == Region::Other);
	Discoveries cache;
	CHECK(cache.observe("WolfRace", "Odd", Region::Head) == Region::Head);
	CHECK(cache.observe("WolfRace", "Odd") == Region::Head);
	CHECK(cache.observe("DogRace", "Odd") == Region::Other);
	Anatomy observed;
	std::size_t seen{};
	cache.refresh(observed, seen);
	CHECK(seen == 2);
	Plan plan;
	plan.settings = balanced();
	plan.index = compile({}, plan.settings, &plan.defaults);
	CHECK_FALSE(plan.resolve("DogRace", "Odd", Region::Other));
	plan.settings.mappings["DogRace"]["Odd"] = Region::Neck;
	plan.settings.mappings["WolfRace"]["Odd"] = Region::Other;
	CHECK_FALSE(plan.resolve("WolfRace", "Odd", Region::Head));
	const auto* dog = plan.resolve("DogRace", "Odd", Region::Other);
	REQUIRE(dog);
	CHECK(dog->region == Region::Neck);
	plan.settings.automatic = false;
	CHECK_FALSE(plan.resolve("DogRace", "Odd", Region::Other));
	CHECK(plan.resolve("NordRace", head, Region::Other));
}

TEST_CASE_METHOD(Fixture, "Profile round trip and rejected write preserve previous profile")
{
	const auto path = dir / "Active.yaml";
	saveProfile(path, {});
	CHECK(loadProfile(path) == Profile{});
	auto p = balanced();
	p.mutedSources.push_back("Test_PLD.yaml");
	p.weaponSpells[2] = false;
	p.targets[0].spells = false;
	saveProfile(path, p);
	CHECK(loadProfile(path) == p);
	auto bad = p;
	bad.zones[0].damage = 11;
	CHECK_THROWS(saveProfile(path, bad));
	CHECK(loadProfile(path) == p);
}
