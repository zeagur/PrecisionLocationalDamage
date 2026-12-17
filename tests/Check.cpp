#include "Rules.h"
#include <algorithm>
#include <chrono>
#include <iostream>

int main(int argc, char** argv)
{
	if (argc != 2)
		return 2;
	const auto config = pld::loadConfig(argv[1]);
	for (const auto& warning : config.warnings) std::cerr << warning << '\n';
	const auto index = pld::compile(config.rules, {});
	std::cout << config.rules.size() << " rules, " << index.size() << " nodes\n";
	for (const auto& [name, b] : index)
		std::cout << name << " -> " << b.damage.value_or(1) << "x, " << b.effects.size() << " spell candidates\n";
	if (index.empty())
		return 1;

	std::vector<std::string_view> names{ "unmatched" };
	for (const auto& [name, bucket] : index) names.push_back(name);
	std::ranges::sort(names);
	auto measure = [&](auto lookup) {
		const auto start = std::chrono::steady_clock::now();
		double total{};
		constexpr int iterations = 1000000;
		for (int i = 0; i < iterations; ++i) total += lookup(names[i % names.size()]);
		const auto elapsed = std::chrono::steady_clock::now() - start;
		std::cout << std::chrono::duration<double, std::nano>(elapsed).count() / iterations << " ns/lookup  checksum " << total << '\n';
		return total;
	};
	std::cout << "Linear ";
	const auto linear = measure([&](std::string_view name) {
		float result = 1;
		for (const auto& r : config.rules)
			if (r.damage && std::ranges::find(r.nodes, name) != r.nodes.end())
				result = *r.damage;
		return result;
	});
	std::cout << "Indexed ";
	const auto indexed = measure([&](std::string_view name) {
		const auto* b = pld::find(index, name);
		return b ? b->damage.value_or(1) : 1;
	});
	return linear != indexed || !config.warnings.empty();
}
