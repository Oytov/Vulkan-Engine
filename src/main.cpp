#include "engine/engine.hpp"

#include <iostream>
#include <windows.h>

double pythonLikeTime(void) {
	FILETIME ft;
	ULARGE_INTEGER ull;

	GetSystemTimePreciseAsFileTime(&ft);
	ull.LowPart = ft.dwLowDateTime;
	ull.HighPart = ft.dwHighDateTime;

	return ull.QuadPart / 10000000.0 - 11644473600.0;		// Windows file time to unix time conversion
}

int main() {
	ove::Engine engine(800, 500, "Hello World", true, 3, 2, vk::PresentModeKHR::eFifo);
	ove::Window &win = engine.getWindow();
	ove::Swapchain &swapchain = engine.getSwapchain();

	int i = 0;
	while (!win.shouldClose()) {
		win.pollEvents();

		swapchain.beginRendering();
		swapchain.endRendering();
		

		i++;

		if (i == 180) {
			swapchain.changeMaximumFramesInFlight(3);
			std::cout << "Changed to 3 frames in fligh\n";
		}

		if (i == 360) {
			swapchain.changeMaximumFramesInFlight(2);
			std::cout << "Changed to 2 frames in fligh\n";
		}
	}

	return 0;
}