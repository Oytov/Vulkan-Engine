#ifndef ove_frameResources_hpp
#define ove_frameResources_hpp
#include "ove/allocator.hpp"
#include "ove/executionObjects.hpp"
#include "ove/resourceObjects.hpp"

#include <vulkan/vulkan.hpp>

namespace ove
{

namespace internal
{
	/**
	* @brief Stores in flight resources required by a single frame.
	*/
	class FrameResources {
	private:
		ove::CommandPool *pCommandPool = nullptr;
		ove::Allocator *pAllocator = nullptr;

		void transitionLayouts(void);

	public:
		ove::Fence inFlight;			///< In flight fence
		ove::Semaphore acquire;			///< Image acquire semaphore
		ove::CommandBuffer command;		///< Current command buffer
		Texture depthBuffer;			///< Depth buffer
		Texture renderTarget;			///< Render target

		FrameResources(
			ove::CommandPool &commandPool,
			ove::Allocator &allocator,
			vk::Extent2D renderTargetSize
		);
		~FrameResources();

		// Delete copy operators for RAII
		FrameResources(const FrameResources&) = delete;
		FrameResources& operator=(const FrameResources&) = delete;

		// Move constructor
		FrameResources(FrameResources&& other) noexcept;

		void changeRenderTargetSize(vk::Extent2D renderTargetSize);
	};

}

/**
 * @brief Class to handle in flight resources.
 */
class FrameResourceManager {
private:
	Allocator &allocator;
	uint32_t maxFramesInFlight, currentFrameIndex = 0;
	vk::Extent2D maxRenderTargetSize, renderTargetSize;

	ove::CommandPool commandPool;
	std::vector<internal::FrameResources> frameResources;

public:
	/**
	 * @brief Constructs an ove::FrameResourceManager.
	 *
	 * @param[in]	numFramesInFlight		Number of frames in flight
	 * @param[in]	graphicsQueueFamily		Family index of the graphics queue
	 */
	FrameResourceManager(
		Allocator &allocator,
		uint32_t numFramesInFlight,
		vk::Extent2D renderTargetSize,
		vk::Extent2D maximumRenderTargetSize
	);

	~FrameResourceManager() = default;

	// Delete copy operators for RAII
	FrameResourceManager(const FrameResourceManager&) = delete;
	FrameResourceManager& operator=(const FrameResourceManager&) = delete;

	void waitUntilIdle(void) const;

	const internal::FrameResources &acquireNextFrame(void);

	const internal::FrameResources &getCurrentFrame(void) const { return frameResources[currentFrameIndex]; }

	vk::Extent2D getRenderTargetSize(void) const { return renderTargetSize; }

	float getRenderTargetAspect(void) const {return static_cast<float>(renderTargetSize.width) / renderTargetSize.height;}

	/**
	 * @brief Changes the maximum number of frames in flight and manages resources.
	 *
	 * @param[in] numFramesInFlight New number of maximum frames in flight.
	 */
	void changeNumFramesInFlight(uint32_t numFramesInFlight);

	void changeRenderTargetSize(vk::Extent2D newSize);
};

}

#endif // ove_frameResources_hpp