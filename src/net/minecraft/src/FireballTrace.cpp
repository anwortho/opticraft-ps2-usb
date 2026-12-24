#include "FireballTrace.h"

#if FIREBALL_TRACE

#include "Minecraft.h"
#include "java/File.h"
#include "platform/PlatformConfig.h"

#include <cstdarg>
#include <cstdio>
#include <string>

#if PLATFORM_PS2
#include "ps2/storage/assets/Ps2Assets.h"
#endif

namespace
{
FILE *s_traceFile = nullptr;
bool s_openAttempted = false;

FILE *openTraceFile(const std::string &directory)
{
	if (directory.empty())
		return nullptr;
	std::string path = directory;
	const char last = path.empty() ? '\0' : path[path.size() - 1];
	if (last != '/' && last != '\\' && last != ':')
		path += '/';
	path += "fireball.log";
	return std::fopen(path.c_str(), "a");
}
}

void fireballTrace(const char *format, ...)
{
	if (format == nullptr)
		return;
	if (s_traceFile == nullptr)
	{
		if (s_openAttempted)
			return;
		s_openAttempted = true;

#if PLATFORM_PS2
		s_traceFile = openTraceFile(Ps2Assets::installDir());
#endif
		if (s_traceFile == nullptr)
		{
			File *dataDir = Minecraft::getMinecraftDir();
			if (dataDir != nullptr)
				s_traceFile = openTraceFile(dataDir->toString());
		}
		if (s_traceFile == nullptr)
			return;
		std::fprintf(s_traceFile, "=== OptiCraft fireball trace ===\n");
	}

	va_list arguments;
	va_start(arguments, format);
	std::vfprintf(s_traceFile, format, arguments);
	va_end(arguments);
	std::fputc('\n', s_traceFile);
	std::fflush(s_traceFile);
}

#endif
