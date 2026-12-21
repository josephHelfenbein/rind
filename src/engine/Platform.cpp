#include <engine/Platform.h>

#include <exception>
#include <iostream>

#if defined(_WIN32)
#include <windows.h>
#include <shellapi.h>
#elif defined(__APPLE__)
#include <sys/wait.h>
#include <unistd.h>
#else
#include <spawn.h>
#include <sys/types.h>

extern char** environ;
#endif

#if defined(__APPLE__)
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits.h>
#include <mach-o/dyld.h>
#include <string>
#include <system_error>
#include <vector>
#endif

namespace engine {
namespace Platform {

#if defined(__APPLE__)
	static void configureBundledVulkanIcd() {
		if (std::getenv("VK_ICD_FILENAMES") || std::getenv("VK_DRIVER_FILES")) {
			return;
		}

		uint32_t executablePathSize = PATH_MAX;
		std::vector<char> executablePath(executablePathSize + 1, '\0');
		if (_NSGetExecutablePath(executablePath.data(), &executablePathSize) != 0) {
			executablePath.assign(executablePathSize + 1, '\0');
			if (_NSGetExecutablePath(executablePath.data(), &executablePathSize) != 0) {
				return;
			}
		}

		std::error_code ec;
		std::filesystem::path resolvedExecutable = std::filesystem::weakly_canonical(std::filesystem::path(executablePath.data()), ec);
		if (ec) {
			return;
		}

		const std::filesystem::path bundledIcdPath = resolvedExecutable.parent_path() / "icd" / "MoltenVK_icd.json";
		if (!std::filesystem::exists(bundledIcdPath, ec) || ec) {
			return;
		}

		const std::string bundledIcdPathString = bundledIcdPath.string();
		setenv("VK_DRIVER_FILES", bundledIcdPathString.c_str(), 0);
		setenv("VK_ICD_FILENAMES", bundledIcdPathString.c_str(), 0);
	}
#endif

	void initialize() {
#if defined(__APPLE__)
		configureBundledVulkanIcd();
#endif
	}

#if !defined(__APPLE__)
	bool hasHdrDisplay(const std::vector<VkSurfaceFormatKHR>& surfaceFormats) {
		for (const auto& fmt : surfaceFormats) {
			if (fmt.colorSpace == VK_COLOR_SPACE_HDR10_ST2084_EXT ||
			    fmt.colorSpace == VK_COLOR_SPACE_EXTENDED_SRGB_LINEAR_EXT) {
				return true;
			}
		}
		return false;
	}
#endif

	bool openURL(const std::string& url) {
#if defined(_WIN32)
		const HINSTANCE result = ShellExecuteA(nullptr, "open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
		return reinterpret_cast<INT_PTR>(result) > 32;
#elif defined(__APPLE__)
		const pid_t pid = fork();
		if (pid < 0) {
			return false;
		}
		if (pid == 0) {
			execlp("open", "open", url.c_str(), static_cast<char*>(nullptr));
			_exit(127);
		}
		// open returns as soon as the browser has been handed the url
		int status = 0;
		if (waitpid(pid, &status, 0) < 0) {
			return false;
		}
		return WIFEXITED(status) && WEXITSTATUS(status) == 0;
#else
		posix_spawnattr_t attributes;
		if (posix_spawnattr_init(&attributes) != 0) {
			return false;
		}
		// own session, so ctrl-c in our terminal does not take the browser down too
		posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETSID);
		char* const args[] = { const_cast<char*>("xdg-open"), const_cast<char*>(url.c_str()), nullptr };
		pid_t pid;
		const int error = posix_spawnp(&pid, "xdg-open", nullptr, &attributes, args, environ);
		posix_spawnattr_destroy(&attributes);
		// never wait on it, xdg-open can live as long as the browser does
		// the child stays unreaped until we exit, so do not call this repeatedly
		return error == 0;
#endif
	}

	int runWithCrashReport(const std::function<void()>& body, const char* logName) {
		try {
			body();
		} catch (const std::exception& e) {
			std::cerr << "Fatal error: " << e.what() << "\n";
#if defined(__APPLE__)
			if (const char* home = std::getenv("HOME")) {
				std::ofstream log(std::string(home) + "/Library/Logs/" + logName, std::ios::app);
				if (log) log << "Fatal error: " << e.what() << "\n";
			}
#else
			(void)logName;
#endif
			return 1;
		}
		return 0;
	}

}
}
