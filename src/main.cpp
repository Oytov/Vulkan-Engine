#include "engine/engine.hpp"

int main() {
	ove::Engine engine(800, 500, "Hello World", true, 3, 2, vk::PresentModeKHR::eFifo);
	const ove::Window &win = engine.getWindow();

	while (!win.shouldClose()) {
		win.pollEvents();

		if (engine.beginRendering()) {
			engine.endRendering();
		}
	}

	return 0;
}