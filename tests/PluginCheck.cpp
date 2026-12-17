#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <cstdint>
#include <cstring>
#include <iostream>

int wmain(int argc, wchar_t** argv)
{
	if (argc != 2)
		return 2;
	// Map this test build without running any game code or loading its imports.
	auto dll = LoadLibraryExW(argv[1], nullptr, DONT_RESOLVE_DLL_REFERENCES);
	if (!dll)
		return 1;
	const auto* data = reinterpret_cast<const unsigned char*>(GetProcAddress(dll, "SKSEPlugin_Version"));
	if (!data || !GetProcAddress(dll, "SKSEPlugin_Query") || !GetProcAddress(dll, "SKSEPlugin_Load"))
		return 1;
	auto word = [&](std::size_t offset) {
		std::uint32_t value;
		std::memcpy(&value, data + offset, sizeof value);
		return value;
	};
	constexpr unsigned version = (PLD_MAJOR << 24) | (PLD_MINOR << 16) | (PLD_PATCH << 4);
	std::cout << std::hex << "Version 0x" << word(4) << " flags " << word(0x304) << "/" << word(0x308) << '\n';
	const bool ok = word(0) == 1 && word(4) == version && (word(0x304) & 3) == 3 &&
	                (word(0x308) & 1) && std::strncmp(reinterpret_cast<const char*>(data + 8), "PrecisionLocationalDamage", 256) == 0;
	FreeLibrary(dll);
	return ok ? 0 : 1;
}
