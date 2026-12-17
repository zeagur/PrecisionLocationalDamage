#include <SKSE/Impl/PCH.h>

#include <REL/IDDB.h>
#include <iostream>

// Standalone smoke check using CommonLib's fixture API. No game process or hooks.
int wmain(int argc, wchar_t** argv)
{
	if (argc != 2)
		return 2;
	for (auto version : { REL::Version{ 1, 6, 1170, 0 }, REL::Version{ 1, 7, 104, 0 } }) {
		const auto file = std::filesystem::path(argv[1]) / ("versionlib-" + version.string("-") + ".bin");
		if (!REL::Module::mock(version, REL::Module::Runtime::AE, L"SkyrimSE.exe", 0x1000) ||
			!REL::IDDB::inject(file.wstring(), version))
			return 1;
		const auto offset = REL::IDDB::get().id2offset(44001);
		std::cout << version.string() << " HitData::Populate offset " << offset << '\n';
		if (!offset)
			return 1;
		REL::IDDB::reset();
	}
}
