#include "Runtime.h"
#include <catch2/catch_test_macros.hpp>
#include <chrono>

extern "C" __declspec(dllimport) bool simulate(const char*, const char*);
namespace pld
{
	Runtime& runtime()
	{
		static Runtime host;
		return host;
	}
}

TEST_CASE("Menu registers seven pages and stages edits until Apply")
{
	using namespace pld;
	auto& host = runtime();
	host.directory = std::filesystem::temp_directory_path() /
	                 ("pld-ui-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
	REQUIRE(std::filesystem::create_directory(host.directory));
	Rule r;
	r.source = "Test_PLD.yaml";
	r.spell = Form{ "Test.esp", 100 };
	r.nodes = { "NPC Head [Head]" };
	host.rules.push_back(r);
	host.current.store(host.prepare({}));
	host.registered = true;
	registerMenu();
	REQUIRE(simulate("Profiles", "Balanced humanoid"));
	REQUIRE(simulate("Body regions", ""));
	REQUIRE(host.discoveries.observe("WolfRace", "Canine_Head") == Region::Head);
	REQUIRE(simulate("Detected anatomy", "Ignore"));
	REQUIRE(simulate("General", "Player"));
	REQUIRE(simulate("Weapons", "Dagger"));
	REQUIRE(simulate("Addons", "Test_PLD.yaml"));
	REQUIRE(simulate("Diagnostics", "Collect combat counters"));
	CHECK(host.current.load()->settings == Profile{});
	REQUIRE(simulate("Profiles", "Save##Profile 1"));
	REQUIRE(simulate("General", "Revert draft"));
	REQUIRE(simulate("Profiles", "Load##Profile 1"));
	REQUIRE(simulate("General", "Apply changes"));
	const auto active = host.current.load();
	CHECK(active->settings.mappings.at("WolfRace").at("Canine_Head") == Region::Other);
	REQUIRE(simulate("Detected anatomy", "Reset to automatic"));
	REQUIRE(simulate("Detected anatomy", "Neck"));
	REQUIRE(simulate("Detected anatomy", "Apply changes"));
	CHECK(loadProfile(host.directory / "Active.yaml").mappings.at("WolfRace").at("Canine_Head") == Region::Neck);
	CHECK_FALSE(active->settings.targets[0].enabled);
	CHECK_FALSE(active->settings.weaponSpells[2]);
	CHECK(active->settings.diagnostics);
	CHECK(active->index.at("NPC Head [Head]").effects.empty());
	CHECK(active->index.size() == 23);
	CHECK(loadProfile(host.directory / "Active.yaml") == host.current.load()->settings);
	std::filesystem::remove_all(host.directory);
}
