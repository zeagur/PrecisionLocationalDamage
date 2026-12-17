// Test-only menu host. Never install this DLL into Skyrim.
#include <atomic>
#include <filesystem>
#include <format>
#include <map>
#include <string>
namespace RE
{
	class InputEvent;
}
#include <SKSEMenuFramework.h>

namespace
{
	using Renderer = SKSEMenuFramework::Model::RenderFunction;
	std::map<std::string, Renderer> pages;
	std::string click;
	bool pressed(const char* label)
	{
		if (click != label)
			return false;
		click.clear();
		return true;
	}
}

extern "C"
{
	__declspec(dllexport) void AddSectionItem(const char* name, Renderer render) { pages[name] = render; }
	__declspec(dllexport) void igTextUnformatted(const char*, const char*) {}
	__declspec(dllexport) void igSameLine(float, float) {}
	__declspec(dllexport) void igSeparator() {}
	__declspec(dllexport) void igPushID_Str(const char*) {}
	__declspec(dllexport) void igPopID() {}
	__declspec(dllexport) bool igCollapsingHeader_TreeNodeFlags(const char*, int) { return true; }
	__declspec(dllexport) bool igSliderFloat(const char*, float*, float, float, const char*, int) { return false; }
	__declspec(dllexport) bool igButton(const char* label, ImGuiMCP::ImVec2) { return pressed(label); }
	__declspec(dllexport) bool igCheckbox(const char* label, bool* value)
	{
		if (!pressed(label))
			return false;
		*value = !*value;
		return true;
	}
	__declspec(dllexport) bool simulate(const char* page, const char* label)
	{
		click = label;
		const auto it = pages.find(std::string("Precision Locational Damage/") + page);
		if (it == pages.end())
			return false;
		it->second();
		return click.empty();
	}
}
