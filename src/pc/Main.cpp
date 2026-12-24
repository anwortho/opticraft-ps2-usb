// Audio output is OpenAL-soft (etapa 2 of the 2026-10 migration); gamepad
// input is SDL3 (etapa 3) and desktop sockets are native Winsock/BSD.
// Window, GL context and keyboard/mouse events are GLFW's job.

#include <cctype>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

#include <GLFW/glfw3.h>

#include "client/Minecraft.h"
#include "net/minecraft/src/GameResources.h"
#include "net/minecraft/src/Tessellator.h"

#include "external/GlfwException.h"

#include "platform/Log.h"
#include "lwjgl/GLContext.h"
#include "pc/render/PcRenderBackend.h"

namespace
{
std::string trimUsername(std::string value)
{
	if (value.size() >= 3 &&
		static_cast<unsigned char>(value[0]) == 0xef &&
		static_cast<unsigned char>(value[1]) == 0xbb &&
		static_cast<unsigned char>(value[2]) == 0xbf)
	{
		value.erase(0, 3);
	}

	const auto first = value.find_first_not_of(" \t\r\n");
	if (first == std::string::npos)
		return "";
	const auto last = value.find_last_not_of(" \t\r\n");
	return value.substr(first, last - first + 1);
}

PcRenderBackendType loadRenderBackendPreference()
{
	const std::filesystem::path path =
		std::filesystem::path(GameResources::getExeDir()) / ".minecraft" / "options.txt";
	std::ifstream input(path);
	std::string line;
	while (input && std::getline(input, line))
	{
		if (line.rfind("renderBackend:", 0) != 0)
			continue;
		return pcRenderBackendFromString(line.substr(14));
	}
	return PcRenderBackendType::OpenGL;
}

int loadOptiFineAaLevel()
{
	const std::filesystem::path path =
		std::filesystem::path(GameResources::getExeDir()) / ".minecraft" / "options.txt";
	std::ifstream input(path);
	std::string line;
	while (input && std::getline(input, line))
	{
		if (line.rfind("ofAaLevel:", 0) != 0)
			continue;
		try
		{
			const int value = std::stoi(line.substr(10));
			switch (value)
			{
			case 2: case 4: case 8: case 16: return value;
			default: return 0;
			}
		}
		catch (...)
		{
			return 0;
		}
	}
	return 0;
}

std::string loadUsername()
{
	const std::filesystem::path path =
		std::filesystem::path(GameResources::getExeDir()) / "username.txt";
	std::ifstream input(path);
	std::string username;
	if (input && std::getline(input, username))
		username = trimUsername(username);

	if (!username.empty())
		return username;

	username = "Player";
	std::ofstream output(path, std::ios::trunc);
	if (output)
		output << username << '\n';
	return username;
}
}

int main(int argc, char *argv[])
{
	// GLFW owns the window, GL context and keyboard/mouse events. Audio is
	// OpenAL and sockets are native (no SDL init needed anywhere here).
	if (!glfwInit())
		throw GlfwException();

	PcRenderBackendType requestedBackend = loadRenderBackendPreference();
	bool backendOverridden = false;
	std::string parsedUsername;
	std::string parsedAuth;

	for (int i = 1; i < argc; ++i)
	{
		const char* rawArg = argv[i];
		if (rawArg == nullptr || rawArg[0] == '\0')
			continue;

		const std::string arg = rawArg;
		if (arg == "-gl" || arg == "--gl" || arg == "-opengl" || arg == "--opengl")
		{
			requestedBackend = PcRenderBackendType::OpenGL;
			backendOverridden = true;
		}
		else if (arg == "-d3d9" || arg == "--d3d9" || arg == "-dx9" || arg == "--dx9" || arg == "-directx9" || arg == "--directx9")
		{
			requestedBackend = PcRenderBackendType::Direct3D9;
			backendOverridden = true;
		}
		else if (arg == "-sw" || arg == "--sw" || arg == "-software" || arg == "--software" || arg == "-soft" || arg == "--soft")
		{
			requestedBackend = PcRenderBackendType::Software;
			backendOverridden = true;
		}
		else if ((arg == "-u" || arg == "--username" || arg == "--user") && i + 1 < argc && argv[i + 1] != nullptr)
		{
			parsedUsername = argv[++i];
		}
		else if ((arg == "-a" || arg == "--auth" || arg == "--session") && i + 1 < argc && argv[i + 1] != nullptr)
		{
			parsedAuth = argv[++i];
		}
		else if (arg == "-h" || arg == "--help")
		{
			std::printf("OptiCraft Heritage (PC)\n");
			std::printf("Usage: OptiCraft [options] [username] [auth-token]\n\n");
			std::printf("Rendering Flags:\n");
			std::printf("  -gl, --gl              Use OpenGL backend\n");
			std::printf("  -d3d9, --d3d9          Use Direct3D 9 backend (Windows only)\n");
			std::printf("  -sw, --software        Use Software renderer (CPU rasterizer)\n\n");
			return 0;
		}
		else if (arg[0] != '-' || arg == "-")
		{
			if (parsedUsername.empty() && arg != "-")
				parsedUsername = arg;
			else if (parsedAuth.empty())
				parsedAuth = arg;
		}
	}

	if (backendOverridden)
	{
		MC_LOG_INFO("pc", "Command-line render backend flag selected: %s",
		            pcRenderBackendDisplayName(requestedBackend));
	}

	pcRenderBackendSetRequested(requestedBackend);
	lwjgl::GLContext::setRequestedSamples(loadOptiFineAaLevel());
	lwjgl::GLContext::instantiate();
#if PLATFORM_PC
	Tessellator::convertQuadsToTriangles = !pcRenderBackendIsDirect3D9();
#endif

	jstring username = parsedUsername.empty() ? loadUsername() : parsedUsername;
	jstring auth = parsedAuth.empty() ? "-" : parsedAuth;

	Minecraft::start(&username, &auth);

	return 0;
}
